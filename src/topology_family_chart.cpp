#include "topology_family_conditional.hpp"
#include "topology_family_direct.hpp"
#include "topology_family_invariant.hpp"

#include <ogi/fnv1a.hpp>

namespace matsen::family {
namespace {

constexpr size_t max_units = 16;

// Each bit is one original character. Relabel its reference as state 0.
// Padding bits also carry state 0 on every tip, so they cost nothing.
struct lane {
  uint64_t bits[4]{};
};
struct cell {
  size_t begin{}, count{};
};
struct region {
  size_t begin{}, full{}, arity{};  // Nonzero arity denotes a proved free region.
};

// First compute costs only. A reverse pass marks and counts just the
// minimizing joins reachable from the root. Repeating them in forward
// order writes exact-size arrays without retaining any discarded families.
enum class pass { score, mark, emit, outside };

// Only the named tip masks widen. The region subset index, state lanes,
// score arithmetic and equality test are shared by both chart widths.
template <class Mask>
struct engine {
  static constexpr size_t max_tips = sizeof(Mask) * 8 - 1;
  struct profile {
    Mask mask{};
    uint64_t score{}, hash{};
    size_t ties{}, node{};
    bool live{};
  };
  topology_bound_input input;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  family_dag dag{memory};
  buffer<profile> entries{memory, true};
  buffer<lane> sets{memory, true}, candidate{memory, true};
  buffer<uint64_t> retire{memory, true};
  buffer<cell> cells{memory, true};
  buffer<size_t> index{memory, true};
  buffer<uint64_t> context{memory, true};
  uint64_t outside_joins{};
  region regions[max_tips]{};
  size_t levels{}, width{};
  Mask full{};
  uint64_t constant{};
  uint64_t upper{UINT64_MAX}, floor{};
  buffer<lane> palette{memory, true}, fixed{memory, true};
  uint64_t cheapest[max_units]{};
  direct_result* direct{};
  size_t active_sites{};
  buffer<size_t> pending{memory, true};
  buffer<uint64_t> invariant{memory, true};
  symbolic_masks forbidden{};
  buffer<uint8_t> excluded{memory, true};

  bool overflow(uint64_t at) noexcept {
    return fail(err, errc::overflow, at, "topology family chart extent or score overflows");
  }

  template <class T>
  bool append(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  static bool concrete(uint8_t m) noexcept { return m && m < 16 && !(m & (m - 1)); }

  bool leaves() noexcept {
    buffer<size_t> active{memory, true};
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      const auto& col = input.columns[s];
      if (!concrete(col.reference_mask) || col.size > input.leaves || (col.size && !col.deviations))
        return fail(err, errc::invalid_graph, s + 1, "invalid topology family column");
      if (!work.take(col.size)) return false;
      const auto ref = __builtin_ctz(unsigned(col.reference_mask));
      size_t counts[4]{};
      counts[ref] = size_t(input.leaves) + 1 - col.size;  // Includes the fixed UA.
      for (size_t j = 0; j < col.size; ++j) {
        const auto d = col.deviations[j];
        if (d.leaf >= input.leaves || !concrete(d.mask) || d.mask == col.reference_mask ||
            (j && col.deviations[j - 1].leaf >= d.leaf))
          return fail(err, errc::invalid_graph, s + 1, "invalid topology family observation");
        ++counts[__builtin_ctz(unsigned(d.mask))];
      }
      unsigned distinct{}, repeated{};
      for (auto n : counts) {
        distinct += n != 0;
        repeated += n > 1;
      }
      // Assign the only repeated state (or the UA if none repeats) to
      // all internal vertices. Every other state costs one incident edge.
      if (repeated <= 1) {
        if (!checked_add(constant, distinct - 1, constant)) return overflow(s);
      } else if (direct && invariant[s] != UINT64_MAX) {
        if (!checked_add(constant, invariant[s], constant)) return overflow(s);
        ++direct->retired_sites;
      } else if (!append(active, s))
        return false;
    }

    active_sites = active.size();
    if (direct) direct->active_sites = active_sites;
    width = active.size() / 64 + (active.size() % 64 != 0);
    if (width > SIZE_MAX / input.leaves) return overflow(width);
    const size_t n = width * input.leaves;
    if (!work.take(n) || !sets.resize(n, err) || !work.take(width) || !candidate.resize(width, err) ||
        !work.take(width) || !retire.resize(width, err) || !work.take(input.leaves) ||
        !entries.resize(input.leaves, err))
      return false;
    for (size_t i = 0; i < input.leaves; ++i) {
      entries[i].mask = Mask{1} << i;
      if (!work.take(width)) return false;
      for (size_t w = 0; w < width; ++w) sets[i * width + w].bits[0] = UINT64_MAX;
    }
    for (size_t i = 0; i < active.size(); ++i) {
      const auto& col = input.columns[active[i]];
      if (!work.take(1 + col.size)) return false;
      const auto ref = __builtin_ctz(unsigned(col.reference_mask));
      const auto bit = uint64_t{1} << (i % 64);
      for (size_t j = 0; j < col.size; ++j) {
        const auto d = col.deviations[j];
        auto& row = sets[d.leaf * width + i / 64];
        row.bits[0] &= ~bit;
        row.bits[ref ^ __builtin_ctz(unsigned(d.mask))] |= bit;
      }
    }
    return true;
  }

  // Once all exterior observations of a character match the UA, we
  // may settle its entire remaining cost on this one attachment. Replace
  // its response by the reference singleton for every later join.
  bool exterior(Mask mask) noexcept {
    if (!work.take(width)) return false;
    for (auto& bits : retire) bits = UINT64_MAX;
    for (auto outside = full ^ mask; outside && width; outside &= outside - 1) {
      if (!work.take(width)) return false;
      const auto base = size_t(__builtin_ctzg(outside)) * width;
      for (size_t w = 0; w < width; ++w) retire[w] &= sets[base + w].bits[0];
    }
    return true;
  }

  // Collapse each immediate child to an attachment. Only charge its
  // cheapest inside score. At each site demand a terminal state only
  // when *every* retained profile has the same singleton Fitch set.
  // Inductively every refinement within the bound still has a profile
  // of no higher cost in each child, so discarded profiles are immaterial.
  // A retired site has already paid the attachment and reports state 0,
  // which is already present at the UA.
  bool summarize(const cell* table, size_t units, Mask& outer) noexcept {
    const auto n = size_t(__builtin_popcountll(units)) * width;  // At most leaves * width.
    if (!work.take(n) || !fixed.resize(n, err) || !work.take(width) || !palette.resize(width, err))
      return false;
    outer = full;
    for (auto k = units; k; k &= k - 1) {
      const auto i = size_t(__builtin_ctzll(k));
      const auto unit = table[size_t{1} << i];
      outer ^= entries[unit.begin].mask;
      cheapest[i] = UINT64_MAX;
      if (!work.take(width)) return false;
      for (size_t w = 0; w < width; ++w) fixed[i * width + w] = {};
      for (size_t j = unit.begin; j < unit.begin + unit.count; ++j) {
        if (!work.take(1 + width)) return false;
        if (entries[j].score < cheapest[i]) cheapest[i] = entries[j].score;
        for (size_t w = 0; w < width; ++w)
          for (size_t s = 0; s < 4; ++s) fixed[i * width + w].bits[s] |= sets[j * width + w].bits[s];
      }
      if (!work.take(width)) return false;
      for (size_t w = 0; w < width; ++w) {
        auto& row = fixed[i * width + w];
        uint64_t seen{}, ambiguous{};
        for (auto x : row.bits) {
          ambiguous |= x & seen;
          seen |= x;
        }
        for (auto& x : row.bits) x &= ~ambiguous;
      }
    }
    return true;
  }

  // Relax the exterior to an arbitrary tree connecting the UA, all
  // observations outside this region, and the remaining attachments.
  // After paying their inside scores, each distinct non-reference state
  // in the resulting palette needs at least one transition.
  bool lower(size_t remaining, Mask outer) noexcept {
    floor = constant;
    if (!work.take(width)) return false;
    for (auto& row : palette) row = {{UINT64_MAX, 0, 0, 0}};
    for (; outer && width; outer &= outer - 1) {
      if (!work.take(width)) return false;
      const auto base = size_t(__builtin_ctzg(outer)) * width;
      for (size_t w = 0; w < width; ++w)
        for (size_t s = 1; s < 4; ++s) palette[w].bits[s] |= sets[base + w].bits[s];
    }
    for (; remaining; remaining &= remaining - 1) {
      if (!work.take(1 + width)) return false;
      const auto i = size_t(__builtin_ctzll(remaining));
      if (!checked_add(floor, cheapest[i], floor)) return overflow(i);
      for (size_t w = 0; w < width; ++w)
        for (size_t s = 1; s < 4; ++s) palette[w].bits[s] |= fixed[i * width + w].bits[s];
    }
    if (!work.take(width)) return false;
    for (const auto& row : palette)
      for (size_t s = 1; s < 4; ++s)
        if (!checked_add(floor, __builtin_popcountll(row.bits[s]), floor)) return overflow(remaining);
    return true;
  }

  // The merged subtree is one additional terminal, with a choice of
  // states from its Fitch set. Disjointness forces one more transition.
  bool within(uint64_t cost) const noexcept {
    if (floor > upper || cost > upper - floor) return false;
    auto slack = upper - floor - cost;
    for (size_t w = 0; w < width; ++w) {
      uint64_t shared{};
      for (size_t s = 0; s < 4; ++s) shared |= candidate[w].bits[s] & palette[w].bits[s];
      const auto extra = uint64_t(__builtin_popcountll(~shared));
      if (extra > slack) return false;
      slack -= extra;
    }
    return true;
  }

  bool merge(size_t a, size_t b, uint64_t& cost, uint64_t& hash) noexcept {
    if (!checked_add(entries[a].score, entries[b].score, cost)) return overflow(a);
    hash = ogi::fnv1a_init();
    if (width && !work.take(width)) return false;
    for (size_t w = 0; w < width; ++w) {
      const auto& x = sets[a * width + w];
      const auto& y = sets[b * width + w];
      auto& z = candidate[w];
      uint64_t shared{};
      for (size_t s = 0; s < 4; ++s) {
        z.bits[s] = x.bits[s] & y.bits[s];
        shared |= z.bits[s];
      }
      for (size_t s = 0; s < 4; ++s) z.bits[s] |= ~shared & (x.bits[s] | y.bits[s]);
      const auto changes = __builtin_popcountll(~shared) + __builtin_popcountll(retire[w] & ~z.bits[0]);
      if (!checked_add(cost, changes, cost)) return overflow(w);
      z.bits[0] |= retire[w];
      for (size_t s = 1; s < 4; ++s) z.bits[s] &= ~retire[w];
      for (auto bits : z.bits) hash = ogi::fnv1a_word_fold(hash, bits);
    }
    return true;
  }

  // The index belongs to just one subset. Hash collisions are resolved
  // using the complete vector of Fitch sets across all characters.
  bool reindex(cell range) noexcept {
    size_t n = 4;
    while (range.count >= n / 2) {
      if (n > SIZE_MAX / 2) return overflow(n);
      n *= 2;
    }
    index.clear();
    if (!work.take(n) || !index.resize(n, err) || !work.take(range.count)) return false;
    for (size_t i = range.begin; i < range.begin + range.count; ++i) {
      auto k = size_t(entries[i].hash) & (n - 1);
      while (index[k]) {
        if (!work.take()) return false;
        k = (k + 1) & (n - 1);
      }
      index[k] = i + 1;
    }
    return true;
  }

  bool find(uint64_t hash, size_t& slot) noexcept {
    slot = size_t(hash) & (index.size() - 1);
    while (index[slot]) {
      if (!work.take()) return false;
      const auto id = index[slot] - 1;
      if (entries[id].hash == hash) {
        if (!width) break;
        if (!work.take(width)) return false;
        if (!__builtin_memcmp(sets.data() + id * width, candidate.data(), width * sizeof(lane))) break;
      }
      slot = (slot + 1) & (index.size() - 1);
    }
    return true;
  }

  // x is the attachment state on the exterior side of the edge. For
  // any particular child profiles, the inside minimum has already been
  // paid. Connecting x and one minimizing state per child costs at least
  // the size of a hitting palette minus one. Conversely, label every
  // new internal vertex y and pay for children missing y and the edge
  // from x to y. Use the union of possible child responses in the lower
  // bound, and the intersection in the upper. Equality certifies every
  // resolution and every combination of retained child profiles.
  bool uniform_site(const cell* units, size_t arity, size_t w, uint64_t bit,
                    unsigned outside, bool& same) noexcept {
    unsigned possible[16]{}, votes[4]{};
    for (size_t i = 0; i < arity; ++i) {
      const auto [begin, count] = units[i];
      if (!work.take(count)) return false;
      unsigned any = 0, all = 15;
      for (size_t j = begin; j < begin + count; ++j) {
        const auto& row = sets[j * width + w];
        unsigned value{};
        for (size_t s = 0; s < 4; ++s) value |= unsigned((row.bits[s] & bit) != 0) << s;
        any |= value;
        all &= value;
      }
      ++possible[any];
      for (size_t s = 0; s < 4; ++s) votes[s] += (all >> s) & 1;
    }
    // A minimizing exterior state always occurs outside the region
    // (including the fixed UA). No other states can be needed to price
    // a graft. Keep the actual profile of a canonical binary witness.
    if (!work.take(16 * 16)) return false;
    size_t floor[4]{4, 4, 4, 4};
    for (unsigned palette = 1; palette < 16; ++palette) {
      bool hits = true;
      for (unsigned k = 1; k < 16; ++k)
        if (possible[k] && !(k & palette)) hits = false;
      if (!hits) continue;
      const size_t cost = __builtin_popcount(palette) - 1;
      for (size_t s = 0; s < 4; ++s)
        if ((palette & (1u << s)) && cost < floor[s]) floor[s] = cost;
    }
    for (unsigned x = 0; x < 4; ++x) {
      if (!(outside & (1u << x))) continue;
      size_t bound = arity + 1;
      for (unsigned y = 0; y < 4; ++y) {
        const auto charge = arity - votes[y] + (x != y);
        if (charge < bound) bound = charge;
      }
      if (bound != floor[x]) {
        same = false;
        break;
      }
    }
    return true;
  }

  Mask forbidden_mask(size_t i) const noexcept {
    if (input.leaves <= 64) return Mask(forbidden.data[i]);
    return Mask((__uint128_t(forbidden.data[2 * i + 1]) << 64) | forbidden.data[2 * i]);
  }

  bool validate_forbidden() noexcept {
    const size_t words = input.leaves > 64 ? 2 : 1;
    if (!forbidden.data || forbidden.count > SIZE_MAX / sizeof(uint64_t) / words)
      return fail(err, errc::invalid_graph, forbidden.count, "invalid forbidden clade array");
    for (size_t i = 0; i < forbidden.count; ++i) {
      if (!work.take(words)) return false;
      const auto x = forbidden_mask(i);
      if (!(x & (x - 1)) || x >= full)
        return fail(err, errc::invalid_graph, i, "expected a proper nontrivial forbidden clade");
    }
    return true;
  }

  // At this junction only unions of two or more complete child blocks can
  // appear as new clades. A ban inside a child is handled there. A ban
  // crossing a child is already impossible under the mandatory hierarchy.
  bool project_forbidden(Mask mask, const cell* units, size_t arity) noexcept {
    excluded.clear();
    for (size_t i = 0; i < forbidden.count; ++i) {
      if (!work.take(input.leaves > 64 ? 2 : 1)) return false;
      const auto ban = forbidden_mask(i);
      if (ban == mask)
        return fail(err, errc::invalid_graph, i, "required topology family clade is forbidden");
      if (arity < 3 || (ban & ~mask)) continue;
      if (!work.take(arity)) return false;
      Mask set{};
      for (size_t j = 0; j < arity; ++j) {
        const auto block = entries[units[j].begin].mask;
        if (!(ban & block)) continue;
        if (block & ~ban) {
          set = 0;
          break;
        }
        set |= Mask{1} << j;
      }
      if (!(set & (set - 1))) continue;
      if (arity > max_units)
        return fail(err, errc::resource_limit, mask, "restricted topology family region exceeds 16 units");
      const auto size = size_t{1} << arity;
      if (excluded.empty() && (!work.take(size) || !excluded.resize(size, err))) return false;
      excluded[size_t(set)] = 1;
    }
    return true;
  }

  bool free_region(Mask mask, cell* units, size_t arity, bool& same, cell& out) noexcept {
    same = true;
    if (!exterior(mask)) return false;
    // Test only informative sites. Padding lanes and invariant columns
    // have topology-independent scores by construction.
    for (size_t w = 0; w < width; ++w) {
      uint64_t states[4]{UINT64_MAX, 0, 0, 0};
      for (auto k = full ^ mask; k; k &= k - 1) {
        if (!work.take()) return false;
        const auto& row = sets[size_t(__builtin_ctzg(k)) * width + w];
        for (size_t s = 1; s < 4; ++s) states[s] |= row.bits[s];
      }
      for (size_t k = 0; k < 64 && 64 * w + k < active_sites; ++k) {
        const auto bit = uint64_t{1} << k;
        unsigned outside{};
        for (size_t s = 0; s < 4; ++s) outside |= unsigned((states[s] & bit) != 0) << s;
        if (!uniform_site(units, arity, w, bit, outside, same)) return false;
        if (!same) return true;
      }
    }

    // REFINE admits every binary arrangement and would reintroduce
    // excluded unions even when every arrangement has the same score.
    if (!excluded.empty()) {
      same = false;
      ++direct->bypassed_free;
      return true;
    }

    // Only the minimum inside costs can tie. Preserve *all* child
    // profiles at those costs. A left fold supplies the witness used
    // for exterior computations, with retirement only at the region.
    size_t best[max_tips]{};
    uint64_t cost{};
    for (size_t i = 0; i < arity; ++i) {
      const auto [begin, count] = units[i];
      if (!work.take(count)) return false;
      best[i] = begin;
      for (size_t j = begin + 1; j < begin + count; ++j)
        if (entries[j].score < entries[best[i]].score) best[i] = j;
      if (!checked_add(cost, entries[best[i]].score, cost)) return overflow(i);
    }
    for (size_t w = 0; w < width; ++w) {
      if (!work.take(arity)) return false;
      auto z = sets[best[0] * width + w];
      for (size_t i = 1; i < arity; ++i) {
        const auto& y = sets[best[i] * width + w];
        uint64_t common{};
        for (size_t s = 0; s < 4; ++s) common |= z.bits[s] & y.bits[s];
        for (size_t s = 0; s < 4; ++s)
          z.bits[s] = (z.bits[s] & y.bits[s]) | (~common & (z.bits[s] | y.bits[s]));
        if (!checked_add(cost, __builtin_popcountll(~common), cost)) return overflow(i);
      }
      if (!checked_add(cost, __builtin_popcountll(retire[w] & ~z.bits[0]), cost)) return overflow(w);
      z.bits[0] |= retire[w];
      for (size_t s = 1; s < 4; ++s) z.bits[s] &= ~retire[w];
      if (!append(sets, z)) return false;
    }
    out = {entries.size(), 1};
    if (!append(entries, {mask, cost, 0})) return false;
    regions[levels++] = {cells.size(), 0, arity};
    for (size_t i = 0; i < arity; ++i)
      if (!append(cells, units[i])) return false;
    if (!append(cells, out)) return false;
    ++direct->free_regions;
    if (arity > direct->max_free) direct->max_free = arity;
    return true;
  }

  bool node(grammar_op op, Mask mask, const size_t* ids, size_t n, size_t& id) noexcept {
    auto& g = direct->grammar;
    id = g.nodes.size();
    if (!append(g.nodes, {op, g.children.size(), n}) || !append(g.masks, uint64_t(mask)) ||
        (g.words == 2 && !append(g.masks, uint64_t(__uint128_t(mask) >> 64)))) return false;
    for (size_t i = 0; i < n; ++i)
      if (!append(g.children, ids[i])) return false;
    return true;
  }

  bool free_pass(region r, pass mode) noexcept {
    auto& out = entries[cells[r.begin + r.arity].begin];
    size_t children[max_tips]{};
    for (size_t i = 0; i < r.arity; ++i) {
      const auto [begin, count] = cells[r.begin + i];
      if (!work.take(2 * count)) return false;
      auto best = entries[begin].score;
      for (size_t j = begin + 1; j < begin + count; ++j)
        if (entries[j].score < best) best = entries[j].score;
      pending.clear();
      for (size_t j = begin; j < begin + count; ++j) {
        if (entries[j].score != best) continue;
        if (mode == pass::mark) entries[j].live = true;
        else if (!append(pending, entries[j].node)) return false;
      }
      if (mode == pass::emit) {
        if (pending.size() == 1) children[i] = pending[0];
        else if (!node(grammar_op::choice, entries[begin].mask, pending.data(), pending.size(),
                       children[i])) return false;
      }
    }
    return mode == pass::mark || node(grammar_op::refine, out.mask, children, r.arity, out.node);
  }

  // A subset may have several live joint profiles. Group ties in a
  // single temporary array for that subset. No global child-pair DAG.
  bool prepare_choices(cell out) noexcept {
    pending.clear();
    size_t total{};
    for (size_t i = out.begin; i < out.begin + out.count; ++i) {
      auto& p = entries[i];
      if (!p.live) continue;
      p.node = total;
      if (!p.ties || p.ties > SIZE_MAX - total) return overflow(i);
      total += p.ties;
    }
    return work.take(total) && pending.resize(total, err);
  }

  bool finish_choices(cell out) noexcept {
    size_t offset{};
    if (!work.take(out.count)) return false;
    for (size_t i = out.begin; i < out.begin + out.count; ++i) {
      auto& p = entries[i];
      if (!p.live) continue;
      if (p.node != offset + p.ties)
        return fail(err, errc::invalid_graph, i, "missing direct chart alternative");
      if (p.ties == 1) p.node = pending[offset];
      else if (!node(grammar_op::choice, p.mask, pending.data() + offset, p.ties, p.node)) return false;
      offset += p.ties;
    }
    return true;
  }

  bool join(cell& output, size_t a, size_t b, pass mode) noexcept {
    if (!work.take()) return false;
    if (mode == pass::emit && (!entries[a].live || !entries[b].live)) return true;
    if (mode == pass::score) {
      ++dag.joins;
      if (output.count >= index.size() / 2 && !reindex(output)) return false;
    }
    uint64_t cost{}, hash{};
    size_t slot{};
    if (!merge(a, b, cost, hash)) return false;
    if (upper != UINT64_MAX) {
      if (!work.take(width)) return false;
      if (!within(cost)) {
        if (mode == pass::score) ++dag.pruned;
        return true;
      }
    }
    if (!find(hash, slot)) return false;
    if (!index[slot]) {
      if (mode != pass::score) return fail(err, errc::invalid_graph, a, "missing topology family profile");
      const auto mask = entries[a].mask | entries[b].mask;
      if (!append(entries, {mask, cost, hash})) return false;
      for (const auto& row : candidate)
        if (!append(sets, row)) return false;
      index[slot] = entries.size();
      ++output.count;
      return true;
    }
    auto& p = entries[index[slot] - 1];
    if (mode == pass::score) {
      if (cost < p.score) p.score = cost;
    } else if (mode == pass::outside) {
      // The reaction to any exterior depends only on the joint profile.
      // For each child, pay the parent's exterior, the join fee and the
      // sibling's inside cost. Include even locally suboptimal joins, as
      // they may be the cheapest way to realize a particular clade.
      if (!work.take(2)) return false;
      ++outside_joins;
      if (!p.live) return fail(err, errc::invalid_graph, p.mask, "missing topology family exterior");
      uint64_t total{};
      if (!checked_add(context[index[slot] - 1], cost, total)) return overflow(p.mask);
      const auto relax = [&](size_t i) noexcept {
        const auto exterior_cost = total - entries[i].score;
        if (!entries[i].live || exterior_cost < context[i]) context[i] = exterior_cost;
        entries[i].live = true;
      };
      relax(a);
      relax(b);
    } else if (p.live && cost == p.score) {
      if (mode == pass::mark) {
        entries[a].live = entries[b].live = true;
        ++p.ties;
      } else if (direct) {
        if (p.node >= pending.size())
          return fail(err, errc::invalid_graph, p.node, "unexpected direct chart alternative");
        const size_t pair[]{entries[a].node, entries[b].node};
        if (!node(grammar_op::join, p.mask, pair, 2, pending[p.node++])) return false;
      } else {
        auto& node = dag.nodes[p.node];
        if (node.count >= p.ties)
          return fail(err, errc::invalid_graph, p.node, "unexpected topology family tie");
        const auto left = entries[a].node, right = entries[b].node;
        dag.choices[node.begin + node.count++] = left < right ? dag_pair{left, right} : dag_pair{right, left};
      }
    }
    return true;
  }

  bool visit(region r, pass mode) noexcept {
    if (r.arity) return free_pass(r, mode);
    auto* table = cells.data() + r.begin;
    Mask outer{};
    if (upper != UINT64_MAX && !summarize(table, r.full, outer)) return false;
    for (size_t i = 1; i <= r.full; ++i) {
      if (!work.take()) return false;
      const auto set = mode == pass::mark || mode == pass::outside ? r.full + 1 - i : i;
      const auto rest = set & (set - 1);
      if (!rest) continue;  // Immediate children alias earlier profiles.
      auto& out = table[set];
      if (mode == pass::score) {
        out.begin = entries.size();
        // The empty cell persists through mark and emit. Only scoring
        // consults the exclusion table, which is reused between regions.
        if (!excluded.empty() && excluded[set]) {
          ++direct->skipped_subsets;
          continue;
        }
      } else if (mode != pass::outside) {
        if (!work.take(out.count)) return false;
        bool live = false;
        for (size_t k = out.begin; k < out.begin + out.count; ++k) live |= entries[k].live;
        if (!live) continue;
      }
      Mask mask{};
      if (upper != UINT64_MAX || !table[rest].count) {
        // An intermediate subset may have lost every profile. Its mask
        // still exists as the union of the original units.
        if (!work.take(__builtin_popcountll(set))) return false;
        for (auto k = set; k; k &= k - 1) mask |= entries[table[k & -k].begin].mask;
        if (upper != UINT64_MAX && !lower(r.full ^ set, outer)) return false;
      } else {
        mask = entries[table[set ^ rest].begin].mask | entries[table[rest].begin].mask;
      }
      if (!reindex(out) || !exterior(mask)) return false;
      if (direct && mode == pass::emit && !prepare_choices(out)) return false;
      // The least unit always stays in the first child. Each unordered
      // split is visited once, and each child topology has one profile.
      for (auto side = rest; side; side = (side - 1) & rest) {
        const auto x = table[set ^ side], y = table[side];
        if (!x.count || !y.count) {
          if (!work.take()) return false;
          continue;
        }
        for (size_t a = x.begin; a < x.begin + x.count; ++a)
          for (size_t b = y.begin; b < y.begin + y.count; ++b)
            if (!join(out, a, b, mode)) return false;
      }
      if (direct && mode == pass::emit && !finish_choices(out)) return false;
    }
    return true;
  }

  bool hierarchy(const buffer<forced_clade>& required) noexcept {
    // A strict subset has a smaller integer mask than its parent.
    Mask order[max_tips]{};
    size_t n{};
    for (const auto& item : required) {
      const auto key = (__uint128_t(item.high) << 64) | item.mask;
      if (!work.take(n + 1)) return false;
      if (!(key & (key - 1)) || key >= full)
        return fail(err, errc::invalid_graph, item.mask, "invalid required topology family clade");
      const auto m = Mask(key);
      size_t j = n++;
      while (j && order[j - 1] > m) {
        order[j] = order[j - 1];
        --j;
      }
      order[j] = m;
    }
    order[n++] = full;
    cell frontier[max_tips]{};
    size_t count = input.leaves;
    for (size_t i = 0; i < count; ++i) frontier[i] = {i, 1};
    for (size_t k = 0; k < n; ++k) {
      const auto mask = order[k];
      if (!work.take(count)) return false;
      cell units[max_tips]{};
      size_t arity{}, next{};
      for (size_t i = 0; i < count; ++i) {
        const auto piece = frontier[i];
        const auto tips = entries[piece.begin].mask;
        if (!(tips & mask)) {
          frontier[next++] = piece;
          continue;
        }
        if (tips & ~mask) return fail(err, errc::invalid_graph, mask, "crossing topology family clades");
        units[arity++] = piece;
      }
      if (arity < 2) return fail(err, errc::invalid_graph, mask, "duplicate topology family clade");
      if (arity > dag.max_arity) dag.max_arity = arity;
      if (forbidden.count && !project_forbidden(mask, units, arity)) return false;
      if (direct && arity > 2) {
        bool same{};
        cell out{};
        if (!free_region(mask, units, arity, same, out)) return false;
        if (same) {
          frontier[next++] = out;
          count = next;
          continue;
        }
      }
      if (arity > max_units)
        return fail(err, errc::resource_limit, mask, "topology family region exceeds 16 units");
      const auto size = size_t{1} << arity;
      if (direct) {
        if (arity > direct->max_table) direct->max_table = arity;
        direct->cells += size;
      }
      const region r{cells.size(), size - 1};
      regions[levels++] = r;
      if (!work.take(size) || (r.begin + size > cells.capacity() && !work.take(r.begin)) ||
          !cells.resize(r.begin + size, err))
        return false;
      for (size_t i = 0; i < arity; ++i) cells[r.begin + (size_t{1} << i)] = units[i];
      if (!visit(r, pass::score)) return false;
      if (!cells[r.begin + r.full].count)
        return fail(err, errc::invalid_graph, mask, "no topology family refinement within upper bound");
      frontier[next++] = cells[r.begin + r.full];
      count = next;
    }
    return true;
  }

  bool inside(const buffer<forced_clade>& required) noexcept {
    if (!work.take(0)) return false;
    if (!input.leaves || (input.sites && !input.columns))
      return fail(err, errc::invalid_graph, input.leaves, "invalid topology family basis");
    if (input.leaves > max_tips)
      return fail(err, errc::unsupported, input.leaves, max_tips == 63
          ? "topology family masks support at most 63 leaves"
          : "wide topology family masks support at most 127 leaves");
    if (required.size() > (input.leaves > 1 ? input.leaves - 2 : 0))
      return fail(err, errc::invalid_graph, required.size(), "too many required topology family clades");
    full = (Mask{1} << input.leaves) - 1;
    if (forbidden.count && !validate_forbidden()) return false;
    if (!leaves()) return false;
    if (input.leaves == 1)
      dag.max_arity = 1;
    else if (!hierarchy(required))
      return false;
    // At the root all columns have retired against the fixed UA. There
    // is one joint profile, even if optimal root assignments differ.
    dag.profiles = entries.size();
    auto& root = entries[entries.size() - 1];
    if (!checked_add(root.score, constant, dag.score)) return overflow(full);
    root.live = true;
    return true;
  }

  bool solve(const buffer<forced_clade>& required) noexcept {
    if (!inside(required)) return false;
    if (dag.score > upper)
      return fail(err, errc::invalid_graph, dag.score, "topology family minimum exceeds upper bound");
    for (size_t i = levels; i; --i)
      if (!visit(regions[i - 1], pass::mark)) return false;
    if (direct) {
      auto& g = direct->grammar;
      g.tips = input.leaves;
      g.words = (g.tips + 63) / 64;
      for (size_t i = 0; i < g.tips; ++i)
        if (!node(grammar_op::leaf, entries[i].mask, nullptr, 0, entries[i].node)) return false;
      for (size_t i = 0; i < levels; ++i)
        if (!visit(regions[i], pass::emit)) return false;
      direct->score = dag.score;
      direct->profiles = dag.profiles;
      direct->joins = dag.joins;
      direct->max_arity = dag.max_arity;
      direct->pruned = dag.pruned;
      return work.take(0);
    }
    size_t pairs{};
    for (auto& p : entries) {
      if (!work.take()) return false;
      if (!p.live) continue;
      if (p.ties > SIZE_MAX - pairs) return overflow(pairs);
      p.node = dag.nodes.size();
      const auto high = uint64_t(__uint128_t(p.mask) >> 64);
      if (!append(dag.nodes, {uint64_t(p.mask), pairs, 0, high})) return false;
      pairs += p.ties;
    }
    if (!work.take(pairs) || !dag.choices.resize(pairs, err)) return false;
    for (size_t i = 0; i < levels; ++i)
      if (!visit(regions[i], pass::emit)) return false;
    for (const auto& p : entries) {
      if (!work.take()) return false;
      if (p.live && dag.nodes[p.node].count != p.ties)
        return fail(err, errc::invalid_graph, p.node, "missing topology family tie");
    }
    return work.take(0);
  }

  bool price_region(region r, uint64_t upper, conditional_report& report) noexcept {
    if (r.full == 3) return true;  // A binary region admits no extra clade.
    const auto arity = size_t(__builtin_popcountll(r.full));
    const auto first = report.bounds.size();

    // A refinement omits a proposed clade iff it contains a crossing
    // clade. Both clades are unions of immediate children of this region.
    // Index their costs by rooted triples to avoid testing every pair
    // of subsets. A triple (a,b | c) requires some clade covering a,b
    // but excluding c. Each argument below names its least set bit.
    buffer<uint64_t> triples{memory, true};
    const auto n = arity * arity * arity;  // arity <= max_units
    if (!work.take(n) || !triples.resize(n, err) || !work.take(n)) return false;
    for (auto& cost : triples) cost = UINT64_MAX;
    const auto triple = [&](size_t a, size_t b, size_t c) noexcept -> uint64_t& {
      const auto i = size_t(__builtin_ctzll(a)), j = size_t(__builtin_ctzll(b));
      const auto pair = i < j ? i * arity + j : j * arity + i;
      return triples[pair * arity + size_t(__builtin_ctzll(c))];
    };
    for (size_t set = 1; set < r.full; ++set) {
      if (!work.take()) return false;
      if (!(set & (set - 1))) continue;
      const auto group = cells[r.begin + set];
      uint64_t inclusion = UINT64_MAX;
      for (size_t i = group.begin; i < group.begin + group.count; ++i) {
        if (!work.take()) return false;
        if (!entries[i].live) return fail(err, errc::invalid_graph, i, "unpriced topology family clade");
        uint64_t score{};
        if (!checked_add(entries[i].score, context[i], score)) return overflow(i);
        if (score < inclusion) inclusion = score;
      }
      if (!append(report.bounds, {entries[group.begin].mask, inclusion, 0})) return false;
      for (auto a = set; a; a &= a - 1)
        for (auto b = a & (a - 1); b; b &= b - 1)
          for (auto c = r.full ^ set; c; c &= c - 1) {
            if (!work.take()) return false;
            auto& best = triple(a, b, c);
            if (inclusion < best) best = inclusion;
          }
    }

    // Fix one member of the proposed set. A crossing clade contains
    // some external unit and separates this member from another member
    // of the set. Either member can be on the side of the external unit.
    size_t cursor = first;
    for (size_t set = 1; set < r.full; ++set) {
      if (!work.take()) return false;
      const auto rest = set & (set - 1);
      if (!rest) continue;
      auto& bound = report.bounds[cursor++];
      bound.omission = UINT64_MAX;
      for (auto b = rest; b; b &= b - 1)
        for (auto c = r.full ^ set; c; c &= c - 1) {
          if (!work.take(2)) return false;
          const auto left = triple(set, c, b), right = triple(b, c, set);
          if (left < bound.omission) bound.omission = left;
          if (right < bound.omission) bound.omission = right;
        }
      const auto minimum = bound.omission < bound.inclusion ? bound.omission : bound.inclusion;
      if (minimum != dag.score)
        return fail(err, errc::invalid_graph, bound.mask, "inconsistent topology family conditional scores");
      ++report.attempted;
      report.tied += bound.omission == upper;
      report.proved += bound.omission > upper;
    }
    return true;
  }

  bool price(uint64_t upper, const buffer<forced_clade>& initial, conditional_report& report) noexcept {
    const auto start = work.used;
    if (!inside(initial)) return false;
    if (dag.score > upper)
      return fail(err, errc::invalid_graph, dag.score,
                  "topology family minimum exceeds the supplied witness");
    // The UA has already been charged at retirement. Only the invariant
    // site costs remain outside the root. Process all parent joins before
    // visiting a child, including joins outside the optimal family.
    if (!work.take(entries.size()) || !context.resize(entries.size(), err)) return false;
    context[entries.size() - 1] = constant;
    for (size_t i = levels; i; --i)
      if (!visit(regions[i - 1], pass::outside)) return false;
    for (size_t i = 0; i < levels; ++i)
      if (!price_region(regions[i], upper, report)) return false;
    report.minimum = dag.score;
    report.profiles = dag.profiles;
    report.joins = dag.joins;
    report.outside_joins = outside_joins;
    report.max_arity = dag.max_arity;
    report.work = work.used - start;
    return work.take(0);
  }
};

}  // namespace

bool chart(topology_bound_input input, const buffer<forced_clade>& required, memory_budget& memory,
           topology_bound_meter& work, family_dag& out, error& err) noexcept {
  return chart(input, UINT64_MAX, required, memory, work, out, err);
}

bool chart(topology_bound_input input, uint64_t upper, const buffer<forced_clade>& required,
           memory_budget& memory, topology_bound_meter& work, family_dag& out, error& err) noexcept {
  engine<uint64_t> run{input, memory, work, err};
  run.upper = upper;
  if (!run.solve(required)) return false;
  out = static_cast<family_dag&&>(run.dag);
  return true;
}

bool wide_chart(topology_bound_input input, uint64_t upper, const buffer<forced_clade>& required,
                memory_budget& memory, topology_bound_meter& work, family_dag& out, error& err) noexcept {
  engine<__uint128_t> run{input, memory, work, err};
  run.upper = upper;
  if (!run.solve(required)) return false;
  out = static_cast<family_dag&&>(run.dag);
  return true;
}

bool direct_chart(topology_bound_input input, uint64_t upper, const buffer<forced_clade>& required,
                  memory_budget& memory, topology_bound_meter& work, direct_result& out, error& err,
                  symbolic_masks forbidden) noexcept {
  engine<__uint128_t> run{input, memory, work, err};
  direct_result result{memory};
  run.upper = upper;
  run.direct = &result;
  run.forbidden = forbidden;
  if (!invariant_sites(input, required, memory, work, run.invariant, err) ||
      !run.solve(required)) return false;
  out = static_cast<direct_result&&>(result);
  return true;
}

bool conditional(topology_bound_input input, uint64_t upper, const buffer<forced_clade>& initial,
                 memory_budget& memory, topology_bound_meter& work, conditional_report& out,
                 error& err) noexcept {
  engine<uint64_t> run{input, memory, work, err};
  conditional_report report{memory};
  if (!run.price(upper, initial, report)) return false;
  out = static_cast<conditional_report&&>(report);
  return true;
}

}  // namespace matsen::family
