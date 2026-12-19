#include "topology_certify_complement_search.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_growth.hpp"
#include "topology_certify_paid.hpp"
#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {

// Bound the advisory panel, not the proof. A fresh pass rotates equally
// priced operands and challengers. Every published bonus is recomputed by
// the independent cycle/triple checker on the actual named observations.
constexpr size_t max_panel = 192, max_points = 8, max_tips = 4096;
constexpr double epsilon = 1e-7;
uint64_t mix(uint64_t a) noexcept {
  a ^= a >> 30;
  a *= 0xbf58476d1ce4e5b9ULL;
  a ^= a >> 27;
  a *= 0x94d049bb133111ebULL;
  return a ^ (a >> 31);
}

struct operand {
  uint64_t id{}, tie{};
  double slack{}, priority{};
  uint64_t residual[max_points]{};
  size_t classes{};
  bool violated{};
  unsigned negative{};
};
struct proposal {
  uint64_t a{}, b{}, c{UINT64_MAX}, bonus{};
  double merit{};
  unsigned mask{};
};

struct search {
  topology_bound_input input;
  const topology_weighted_bank& weights;
  const hybrid_repack& opt;
  const counter_points& points;
  wide_recipe& rows;
  uint64_t pass;
  size_t limit;
  complement_report& report;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  bool interacting{};
  width_report* widths{};
  buffer<uint64_t>* retained{};
  buffer<uint64_t> next_retained{memory, true};

  size_t tips{}, live{}, challengers[max_points]{};
  wide_recipe edits{memory};
  buffer<uint64_t> fingerprints{memory, true};
  buffer<operand> panel{memory, true};
  buffer<proposal> winners{memory, true};
  buffer<uint32_t> colors{memory, true}, forest{memory, true};
  buffer<uint64_t> seen{memory, true}, matrix{memory, true};
  buffer<uint32_t> pivot{memory, true};
  buffer<uint64_t> ranks{memory, true};
  size_t slots{}, stamp{}, ordinary{}, near{};

  // The reserve competes for the same mutation and interaction slots as
  // the ordinary priority queue. Keep at most one parent panel as scratch.
  struct choice {
    operand value;
    double rank;
  };
  buffer<choice> reserve{memory, true};
  // Consecutive IDs name both sides of one retained cycle. The scratch
  // view never owns weights or changes the paid closure.
  buffer<uint64_t> partners{memory, true};

  bool charge_reserve(uint64_t n) noexcept {
    const auto before = work.used;
    const bool ok = work.take(n);
    if (widths->bundle_slots) widths->bundle_work += work.used - before;
    else widths->reserve_work += work.used - before;
    return ok;
  }

  bool nominate(const operand& a, uint8_t role, uint64_t mask, size_t count) noexcept {
    const bool paid = role & 6;
    const unsigned degree = role >> 4;
    if (!charge_reserve(1)) return false;
    if (widths->reserve == 1 ? !paid : paid || !degree) return true;
    ++widths->reserve_candidates;
    const auto rank = operand_priority(a.slack, degree, unsigned(__builtin_popcountll(mask)),
                                       widths->reserve == 2);
    size_t i = reserve.size();
    while (i) {
      if (!charge_reserve(1)) return false;
      const auto& b = reserve[i - 1];
      if (b.rank < rank || (b.rank == rank && b.value.tie <= a.tie)) break;
      --i;
    }
    if (i == count) return true;
    if (reserve.size() < count && !reserve.push({}, err)) return false;
    if (!charge_reserve(reserve.size() - i)) return false;
    for (auto k = reserve.size() - 1; k > i; --k) reserve[k] = reserve[k - 1];
    reserve[i] = {a, rank};
    return true;
  }

  bool install_reserve(size_t count) noexcept {
    if (count > panel.size()) count = panel.size();
    // Keep the first three quarters of the ordinary parents in place.
    // Promote an existing operand without duplicating it in the pair
    // menu, or evict the last ordinary entry if it was outside the menu.
    size_t next = count - count / 4;
    for (const auto& candidate : reserve) {
      if (next == count) break;
      const auto id = candidate.value.id;
      if (!charge_reserve(next)) return false;
      bool duplicate{};
      for (size_t j = 0; j < next; ++j)
        if (fingerprints[id] == fingerprints[panel[j].id]) duplicate = true;
      // Collisions can only discard a nomination. The verifier still
      // reconstructs every retained operand from its actual coordinates.
      if (duplicate) continue;
      size_t pos = next;
      while (pos + 1 < panel.size() && panel[pos].id != id) ++pos;
      if (!charge_reserve(2 * (pos - next + 1))) return false;
      for (; pos > next; --pos) panel[pos] = panel[pos - 1];
      panel[next++] = candidate.value;
      ++widths->reserved_parents;
      widths->reserve_unpaid += widths->reserve != 1;
    }
    return true;
  }

  bool read(uint64_t id, uint64_t* sites, size_t& n, uint64_t& debit) noexcept {
    n = 0;
    if (id < weights.rows.size()) {
      if (!projection_anchor(weights, id, sites, n, debit, work, err))
        return false;
      const auto& w = weights.rows[id];
      // The cycle verifier requires canonical 1/1 coefficients.
      if (w.excess.denominator != 1)
        n = 0;
      if (!work.take(n))
        return false;
      for (size_t j = 0; j < n; ++j)
        if (weights.coordinates[w.first + j].factor.denominator != 1)
          n = 0;
      return true;
    }
    const auto k = id - weights.rows.size();
    const auto& owner = k < rows.primitives.size() ? rows : edits;
    const auto j = k < rows.primitives.size() ? k : k - rows.primitives.size();
    if (j >= owner.primitives.size() || !is_projection(owner.primitives[j].kind))
      return fail(err, errc::malformed, id, "unknown projection operand");
    const auto& p = owner.primitives[j];
    n = p.count;
    debit = p.index;
    if (!debit || n < 2 || n > topology_block_sites_max || p.first > owner.labels.size() ||
        n > owner.labels.size() - p.first)
      return fail(err, errc::malformed, id, "invalid projection operand extent");
    if (!work.take(n))
      return false;
    for (size_t j = 0; j < n; ++j) {
      const auto c = owner.labels[p.first + j];
      if (!c.block || c.block > input.sites || (j && c.block <= sites[j - 1]) || c.tip != 1)
        return fail(err, errc::malformed, id, "invalid projection operand site");
      sites[j] = c.block;
    }
    return true;
  }

  // Recover the dependencies of paid cuts and compositions even when
  // an operand is absent from the standalone search rows. IDs address
  // either the checked weight catalogue or an earlier native projection.
  bool index_operands(buffer<uint8_t>& paid, buffer<uint8_t>& roles) noexcept {
    const auto n = rows.primitives.size(), w = weights.rows.size();
    if (!work.take(n + w) || !roles.resize(n + w, err) ||
        !work.take(n + w) || !fingerprints.resize(n + w, err)) return false;
    for (const auto& s : rows.selection) {
      if (!work.take()) return false;
      if (s.row < n || !s.weight.numerator) continue;
      if (s.row - n >= rows.cuts.size())
        return fail(err, errc::malformed, s.row, "unknown composition cut");
      const auto& c = rows.cuts[s.row - n];
      if (c.first > rows.inputs.size() || c.count > rows.inputs.size() - c.first)
        return fail(err, errc::malformed, s.row, "invalid composition cut");
      if (!work.take(c.count)) return false;
      for (size_t j = 0; j < c.count; ++j) {
        const auto id = rows.inputs[c.first+j].row;
        if (id >= n) return fail(err, errc::malformed, id, "invalid composition ingredient");
        paid[id] = 1;
      }
    }
    if (!work.take(4 * n)) return false;
    const bool observe = widths && (widths->reserve || widths->bundle_slots);
    size_t epoch{};
    if (observe && !charge_reserve(2 * operand_history::capacity + 1)) return false;
    for (size_t i = 0; i < n; ++i) {
      const auto& p = rows.primitives[i];
      if (is_projection(p.kind)) roles[w + i] |= paid[i] ? 3 : 1;
      if (p.kind == hybrid_kind::weight) {
        if (p.index >= w) return fail(err, errc::malformed, i, "unknown projection index");
        roles[p.index] |= paid[i] ? 3 : 1;
      }
      if (widths && widths->bundle_slots && paid[i] &&
          (p.kind == hybrid_kind::center || p.kind == hybrid_kind::fiber ||
           p.kind == hybrid_kind::hidden || p.kind == hybrid_kind::paths)) {
        // The extra proof formats refer to immutable weights only.
        // Paths can append masks after their first terminal pair.
        if (!p.count || p.first > rows.labels.size() || p.count > rows.labels.size() - p.first)
          return fail(err, errc::malformed, i, "invalid paid bundle dependencies");
        if (!charge_reserve(p.count)) return false;
        const auto mark = [&](uint64_t id) noexcept {
          if (id >= w) return fail(err, errc::malformed, i, "unknown paid operand");
          roles[id] |= 5;
          return true;
        };
        for (size_t j = 0; j < p.count; ++j) {
          const auto x = rows.labels[p.first + j];
          if (p.kind == hybrid_kind::paths) {
            if (x.block >= 2) break;
            if (!x.block && !mark(x.tip)) return false;
          } else if (!mark(x.block) || (p.kind != hybrid_kind::hidden && !mark(x.tip))) return false;
        }
      }
      if (p.kind != hybrid_kind::cycle && p.kind != hybrid_kind::triple) continue;
      const bool triple = p.kind == hybrid_kind::triple;
      if (p.count != 1 + size_t(triple) || p.first > rows.labels.size() ||
          p.count > rows.labels.size() - p.first)
        return fail(err, errc::malformed, i, "bad operand labels");
      const auto ab = rows.labels[p.first], ac = triple ? rows.labels[p.first+1] : ab;
      if (ab.block >= ab.tip || (triple && (ac.block != ab.block || ab.tip >= ac.tip)) ||
          ac.tip >= w + i)
        return fail(err, errc::malformed, i, "bad operand references");
      const auto role = uint8_t(1 | (paid[i] ? 4 : 0) | (live && !triple ? 8 : 0));
      roles[ab.block] |= role;
      roles[ab.tip] |= role;
      if (triple) roles[ac.tip] |= role;
      if (observe) {
        if (!charge_reserve(triple ? 7 : 5)) return false;
        const auto& history = widths->history;
        while (epoch < history.count && i >= history.end[epoch]) ++epoch;
        // The high nibble counts incident interactions, clipped at 15.
        // Reuse the zeroed fingerprint cells as masks until ranking.
        const auto mark = [&](size_t id) noexcept {
          if (roles[id] < 240) roles[id] += 16;
          fingerprints[id] |= uint64_t{1} << epoch;
        };
        mark(ab.block);
        mark(ab.tip);
        if (triple) mark(ac.tip);
      }
    }
    if (observe) widths->history.observe(n);
    return true;
  }

  static uint64_t fingerprint(const uint64_t* sites, size_t width) noexcept {
    auto key = mix(width);
    for (size_t i = 0; i < width; ++i) key = mix(key ^ sites[i]);
    return key | 1;
  }

  // Select a bounded working set of physical supports. The verified bank
  // and its current payments stay intact. Aliases cost one slot only after
  // exact site comparison, including the mandatory dependencies of cuts.
  bool bundles(buffer<uint8_t>& roles, buffer<uint8_t>& allow, size_t cap) noexcept {
    struct support {
      uint64_t id{}, debit{}, epochs{};
      double slack{};
      unsigned degree{}, paid{};
      bool selected{}, prior{};
    };
    struct item {
      size_t id[3]{}, count{};
      double cost{};
    };
    auto& w = *widths;
    const auto n = roles.size();
    if (n > (SIZE_MAX - 1) / 2 || !w.bundle_slots || w.bundle_slots > 4096 || w.reserve)
      return fail(err, errc::malformed, n, "invalid interaction retention settings");
    const size_t count = 2 * n + 1;
    buffer<size_t> table{memory, true}, owners{memory, true};
    buffer<support> group{memory, true};
    if (!work.take(count) || !table.resize(count, err) ||
        !work.take(n) || !owners.resize(n, err) ||
        !work.take(n) || !group.reserve(n, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      if (!work.take()) return false;
      if (!roles[i]) continue;
      uint64_t sites[topology_block_sites_max]{}, debit{};
      size_t width{};
      if (!read(i, sites, width, debit)) return false;
      if (!width) continue;
      if (!work.take(2 * width)) return false;
      auto slot = fingerprint(sites, width) % count;
      while (table[slot]) {
        uint64_t other[topology_block_sites_max]{}, ignored{};
        size_t length{};
        if (!work.take(width + 1) || !read(group[table[slot] - 1].id, other, length, ignored))
          return false;
        if (width == length && !__builtin_memcmp(sites, other, width * sizeof(uint64_t))) break;
        if (++slot == count) slot = 0;
      }
      if (!table[slot]) {
        if (!group.push({}, err)) return false;
        table[slot] = group.size();
      }
      owners[i] = table[slot];
      auto& g = group[table[slot] - 1];
      g.paid |= roles[i] & 6;
      g.epochs |= fingerprints[i];
      if (g.degree < 15) g.degree += roles[i] >> 4;
      if (g.degree > 15) g.degree = 15;
      if (g.debit >= debit) continue;
      g.id = i;
      g.debit = debit;
      double price{};
      for (size_t j = 0; j < width; ++j) {
        const auto d = opt.dual[sites[j] - 1];
        if (d > 0) price += d;
      }
      g.slack = price > double(debit) ? price - double(debit) : 0;
    }
    if (retained) {
      if (!work.take(retained->size())) return false;
      for (auto id : *retained)
        if (id < n && owners[id]) group[owners[id] - 1].prior = true;
    }
    size_t mandatory{};
    if (!work.take(group.size())) return false;
    for (auto& g : group) mandatory += g.paid != 0;
    if (mandatory > w.bundle_paid_peak) w.bundle_paid_peak = mandatory;
    if (mandatory > w.bundle_slots) {
      // Never truncate the paid closure. Decline the entire advisory
      // restriction and run ordinary discovery on the same input.
      ++w.bundle_overfull;
      return true;
    }
    if (!work.take(n) || !allow.resize(n, err) ||
        !work.take(w.bundle_slots) || !next_retained.reserve(w.bundle_slots, err)) return false;
    size_t reused{}, pairs{}, triples{}, singles{};
    const auto keep = [&](support& g) noexcept {
      if (g.selected) return true;
      g.selected = true;
      reused += g.prior;
      allow[g.id] = 1;
      roles[g.id] |= uint8_t(g.paid);
      return next_retained.push(g.id, err);
    };
    if (!work.take(group.size())) return false;
    for (auto& g : group)
      if (g.paid && !keep(g)) return false;

    // Rank whole interactions by joint slack after crediting their
    // checked bonus. Condition on repeated participation and continuity
    // across calls. Keep part of the free budget for unseen partners.
    buffer<item> items{memory, true};
    buffer<uint64_t> order{memory, true};
    const auto capacity = rows.primitives.size() + group.size();
    if (!work.take(capacity) || !items.reserve(capacity, err) ||
        !work.take(capacity) || !order.reserve(capacity, err)) return false;
    const auto propose = [&](item a, double bonus) noexcept {
      double slack{}, credit{};
      bool dormant{};
      if (!work.take(2 * a.count + 1)) return false;
      for (size_t j = 0; j < a.count; ++j) {
        if (!a.id[j]) return true;
        const auto& g = group[--a.id[j]];
        if (!g.paid) dormant = true;
        slack += g.slack;
        credit -= operand_priority(0, g.degree, unsigned(__builtin_popcountll(g.epochs)), true);
        if (g.prior) credit += 0.125;
      }
      if (!dormant) return true;
      a.cost = (slack - bonus - 0.25 * credit) / double(a.count);
      return order.push(items.size(), err) && items.push(a, err);
    };
    if (!work.take(rows.primitives.size())) return false;
    for (const auto& p : rows.primitives) {
      if (p.kind != hybrid_kind::cycle && p.kind != hybrid_kind::triple) continue;
      // index_operands has already validated type, extent and ordinals.
      const auto a = rows.labels[p.first];
      const auto third = p.count == 2 ? owners[rows.labels[p.first + 1].tip] : 0;
      if (!propose({{owners[a.block], owners[a.tip], third}, p.count + 1}, double(p.index))) return false;
    }
    for (size_t i = 0; i < group.size(); ++i)
      if (!propose({{i + 1}, 1}, 0)) return false;
    struct ranking {
      topology_bound_meter& work;
      const item* data;
    } state{work, items.data()};
    const auto less = [](void* ptr, uint64_t i, uint64_t j, int& cmp) noexcept {
      auto& s = *static_cast<ranking*>(ptr);
      if (!s.work.take()) return false;
      const auto& a = s.data[i];
      const auto& b = s.data[j];
      const bool single = a.count == 1;
      if (single != (b.count == 1)) cmp = single ? 1 : -1;
      else if (a.cost != b.cost) cmp = a.cost < b.cost ? -1 : 1;
      else cmp = i < j ? -1 : int(i != j);
      return true;
    };
    const auto swap = [](void* p, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(p)->take();
    };
    if (order.size() > 1 && !ogi::controlled_fallible_sort_u64(
          order.data(), order.size(), less, &state, {&work, swap})) return false;
    const size_t bundle_end = w.bundle_slots - (w.bundle_slots - mandatory) / 4;
    size_t lead = cap / 32;
    for (auto index : order) {
      if (next_retained.size() == w.bundle_slots) break;
      const auto& a = items[index];
      if (!work.take(4 * a.count + 1)) return false;
      size_t extra{};
      for (size_t j = 0; j < a.count; ++j) {
        bool fresh = !group[a.id[j]].selected;
        for (size_t k = 0; k < j; ++k)
          if (a.id[k] == a.id[j]) fresh = false;
        extra += fresh;
      }
      if (!extra || (a.count > 1 && next_retained.size() + extra > bundle_end)) continue;
      const bool promote = a.count > 1 && a.count <= lead;
      for (size_t j = 0; j < a.count; ++j) {
        auto& g = group[a.id[j]];
        if (!keep(g)) return false;
        if (promote) allow[g.id] = 2;
      }
      if (promote) lead -= a.count;
      if (a.count == 1) ++singles;
      else if (a.count == 2) ++pairs;
      else ++triples;
    }
    ++w.bundle_rounds;
    w.bundle_paid += mandatory;
    w.bundle_kept += next_retained.size();
    if (w.bundle_peak < next_retained.size()) w.bundle_peak = next_retained.size();
    w.bundle_reused += reused;
    w.bundle_pairs += pairs;
    w.bundle_triples += triples;
    w.bundle_singles += singles;
    if (w.edited_partners) {
      // Pick pairs from exactly the same retained set as ordinary bundles.
      // Give near-tight pairs a turn even when both endpoint prices are
      // individually slack. Rotate ties and prohibit repeated parents.
      struct seed {
        size_t left{}, right{};
        double slack{};
        uint64_t tie{};
      };
      buffer<seed> seeds{memory, true};
      const auto limit_pairs = cap / 16;
      if (!work.take(rows.primitives.size() + 3 * limit_pairs) ||
          !seeds.reserve(limit_pairs, err) || !partners.reserve(2 * limit_pairs, err)) return false;
      for (const auto& p : rows.primitives) {
        if (p.kind != hybrid_kind::cycle) continue;
        const auto ab = rows.labels[p.first];
        if (!owners[ab.block] || !owners[ab.tip]) continue;
        const auto& a = group[owners[ab.block] - 1];
        const auto& b = group[owners[ab.tip] - 1];
        if (!a.selected || !b.selected || a.id == b.id) continue;
        const auto slack = a.slack + b.slack - double(p.index);
        if (slack > 1.0 + epsilon) continue;
        const seed candidate{a.id, b.id, slack, mix(a.id ^ mix(b.id ^ mix(pass)))};
        if (!work.take(3 * seeds.size() + 1)) return false;
        size_t at{};
        bool duplicate{};
        for (const auto& s : seeds) {
          if (s.left == a.id || s.right == a.id || s.left == b.id || s.right == b.id)
            duplicate = true;
          if (s.slack < slack || (s.slack == slack && s.tie < candidate.tie)) ++at;
        }
        if (duplicate || at == limit_pairs) continue;
        if (seeds.size() < limit_pairs && !seeds.push({}, err)) return false;
        for (size_t j = seeds.size() - 1; j > at; --j) seeds[j] = seeds[j - 1];
        seeds[at] = candidate;
      }
      for (const auto& s : seeds) {
        if (!partners.push(s.left, err) || !partners.push(s.right, err)) return false;
        allow[s.left] = allow[s.right] = 2;
      }
      w.partner_seeds += seeds.size();
    }
    return true;
  }

  bool evaluate(operand& a, const uint64_t* sites, size_t width, uint64_t debit) noexcept {
    a.slack = -double(debit);
    if (!work.take(width * (1 + live))) return false;
    for (size_t j = 0; j < width; ++j) {
      const auto col = sites[j] - 1;
      if (col >= input.sites)
        return fail(err, errc::malformed, a.id, "invalid projection coordinate");
      if (opt.dual[col] > 0) a.slack += opt.dual[col];
      for (size_t h = 0; h < live; ++h)
        a.residual[h] += points.coordinates[challengers[h] + col];
    }
    // A violated projection can separate on its own. Score only the
    // additional gain of the interaction above those single violations.
    a.violated = a.slack < -epsilon;
    if (a.slack < 0) a.slack = 0;
    a.priority = a.slack;
    for (size_t h = 0; h < live; ++h) {
      auto& value = a.residual[h];
      if (value < debit) a.negative |= 1U << h;
      value = value > debit ? value - debit : 0;
      if (double(value) < a.priority) a.priority = double(value);
    }
    return true;
  }

  bool mutate(size_t cap) noexcept {
    const auto count = panel.size() < cap / 8 ? panel.size() : cap / 8;
    if (!count) return true;
    if (partners.size() > count)
      return fail(err, errc::malformed, partners.size(), "inconsistent partner panel");
    wide_recipe parents{memory}, batch{memory};
    if (!work.take(count * (1 + topology_block_sites_max)) ||
        !parents.primitives.reserve(count, err) ||
        !parents.labels.reserve(count * topology_block_sites_max, err)) return false;
    size_t cursor{};
    for (size_t i = 0; i < count; ++i) {
      uint64_t id{};
      if (i < partners.size()) id = partners[i];
      else {
        bool used{};
        do {
          if (cursor >= panel.size())
            return fail(err, errc::malformed, i, "missing mutation parent");
          id = panel[cursor++].id;
          used = false;
          if (!partners.empty() && !work.take(partners.size())) return false;
          for (auto partner : partners) used |= id == partner;
        } while (used);
      }
      uint64_t sites[topology_block_sites_max]{}, debit{};
      size_t width{};
      if (!read(id, sites, width, debit) ||
          !parents.primitives.push({hybrid_kind::diversity, debit, parents.labels.size(), width}, err))
        return false;
      for (size_t j = 0; j < width; ++j)
        if (!parents.labels.push({sites[j], 1}, err)) return false;
    }
    report.parents = count;
    auto local = work;
    local.limit = local.used + (local.limit - local.used) / 3;
    const auto* target = live ? points.coordinates.data() + challengers[0] : nullptr;
    const bool ok = mutate_operands(input, opt.dual.data(), target, parents, pass, cap, memory,
                                    local, batch, report.mutations, err, widths, partners.size() / 2);
    if (widths) {
      ++widths->calls;
      widths->work += local.used - work.used;
    }
    work.used = local.used;
    work.next_clock_check = local.next_clock_check;
    // A local cap preserves the already completed projections. Orphan
    // labels of an interrupted candidate are never inspected.
    if (!ok && (local.stop != topology_bound_stop::work_limit || err.code != errc::none)) {
      work.stop = local.stop;
      return false;
    }
    const auto base = fingerprints.size();
    const auto keep = cap / 2;
    if (base > SIZE_MAX - keep)
      return fail(err, errc::overflow, base, "mutation index overflow");
    if (!work.take(base + keep) || !fingerprints.reserve(base + keep, err) ||
        !edits.primitives.reserve(keep, err) || !edits.labels.reserve(keep * topology_block_sites_max, err))
      return false;
    for (const auto& p : batch.primitives) {
      uint64_t sites[topology_block_sites_max]{};
      if (!work.take(3 * p.count + fingerprints.size())) return false;
      for (size_t j = 0; j < p.count; ++j) sites[j] = batch.labels[p.first + j].block;
      const auto hash = fingerprint(sites, p.count);
      bool duplicate{};
      for (size_t j = 0; j < fingerprints.size() && !duplicate; ++j) {
        if (hash != fingerprints[j]) continue;
        uint64_t prior[topology_block_sites_max]{}, debit{};
        size_t width{};
        if (!read(j, prior, width, debit) || !work.take(width)) return false;
        duplicate = width == p.count && debit >= p.index &&
                    !__builtin_memcmp(sites, prior, width * sizeof(uint64_t));
      }
      if (duplicate) continue;
      operand candidate{.id = fingerprints.size()};
      if (!evaluate(candidate, sites, p.count, p.index) ||
          !panel.push(candidate, err) || !fingerprints.push(hash, err) ||
          !edits.primitives.push({p.kind, p.index, edits.labels.size(), p.count}, err)) return false;
      near += !candidate.violated;
      for (size_t j = 0; j < p.count; ++j)
        if (!edits.labels.push({sites[j], 1}, err)) return false;
      if (edits.primitives.size() == keep) break;
    }
    return work.take(0);
  }

  bool collect() noexcept {
    if (points.count > 64 || (points.count && (points.stride < input.sites ||
                                               points.stride > points.coordinates.size() / points.count)))
      return fail(err, errc::malformed, points.count, "invalid complementary pricing points");
    if (!work.take(points.count + 1))
      return false;
    for (size_t i = 0; i < points.count && live < max_points; ++i) {
      const auto k = (pass % points.count + i) % points.count;
      if ((points.viable >> k) & 1)
        challengers[live++] = k * points.stride;
    }
    if (!work.take(input.sites))
      return false;
    for (size_t j = 0; j < input.sites; ++j)
      if (!__builtin_isfinite(opt.dual[j]))
        return fail(err, errc::malformed, j, "invalid complementary price");
    const size_t n = rows.primitives.size();
    if (n > SIZE_MAX - weights.rows.size())
      return fail(err, errc::overflow, n, "operand ordinal overflow");
    buffer<uint8_t> paid{memory, true};
    if (!work.take(n) || !paid.resize(n, err) || !work.take(rows.selection.size()))
      return false;
    for (const auto& s : rows.selection)
      if (s.row < n && s.weight.numerator)
        paid[s.row] = 1;
    const auto cap = tips > 1024 ? 40 : tips > 512 ? 80 : max_panel;
    buffer<uint8_t> roles{memory, true};
    if ((interacting && !index_operands(paid, roles)) || !panel.reserve(interacting ? cap + cap / 2 : cap, err))
      return false;
    const bool observe = interacting && widths && widths->reserve;
    const bool restricted = interacting && widths && widths->bundle_slots;
    buffer<uint8_t> allow{memory, true};
    if (restricted) {
      const auto before = work.used;
      const bool ok = bundles(roles, allow, cap);
      widths->bundle_work += work.used - before;
      if (!ok) return false;
    }
    if (observe && (!charge_reserve(cap / 8) || !reserve.reserve(cap / 8, err))) return false;
    for (size_t i = 0; i < (interacting ? roles.size() : n); ++i) {
      if (!work.take())
        return false;
      operand a{};
      if (interacting) {
        if (!roles[i]) continue;
        a.id = i;
      } else {
        const auto& p = rows.primitives[i];
        if (p.kind != hybrid_kind::weight && !is_projection(p.kind)) continue;
        if (p.kind == hybrid_kind::weight && p.index >= weights.rows.size())
          return fail(err, errc::malformed, i, "unknown projection index");
        a.id = is_projection(p.kind) ? weights.rows.size() + i : p.index;
      }
      uint64_t mask{};
      if (observe || restricted) {
        if (!charge_reserve(1)) return false;
        mask = fingerprints[i];
        fingerprints[i] = 0;
      }
      uint64_t sites[topology_block_sites_max]{}, debit{};
      size_t width{};
      if (!read(a.id, sites, width, debit))
        return false;
      if (!width)
        continue;
      if (interacting) {
        if (!work.take(width)) return false;
        fingerprints[i] = fingerprint(sites, width);
        // Existing rows outside the advisory reserve still participate
        // in exact duplicate checking and in every full-bank LP.
        if (!allow.empty() && !allow[i]) continue;
      }
      if (!evaluate(a, sites, width, debit)) return false;
      if (interacting) {
        // Paid interactions supply mutation seeds even when one member
        // alone has slack. Rotate the fringe as prices and points change.
        a.priority -= (roles[i] & 4) ? 1.25 : (roles[i] & 2) ? 0.25 : 0.0;
        if (roles[i] & 8) a.priority -= 0.5;
        a.priority -= double(width) * (pass % 3 ? 0.012 : 0.002);
        if (!allow.empty() && allow[i] == 2) a.priority = -4;
      } else if (!pass || pass % 3)
        a.priority -= paid[i] ? 0.125 : 0.0;
      a.tie = mix(a.id ^ mix(pass));
      if (observe && !nominate(a, roles[i], mask, cap / 8)) return false;
      size_t at = panel.size();
      while (at) {
        if (!work.take())
          return false;
        const auto& b = panel[at - 1];
        if (b.priority < a.priority || (b.priority == a.priority && b.tie <= a.tie))
          break;
        --at;
      }
      if (at == cap)
        continue;
      if (panel.size() < cap && !panel.push({}, err))
        return false;
      if (interacting && !work.take(panel.size() - 1 - at)) return false;
      for (auto k = panel.size() - 1; k > at; --k)
        panel[k] = panel[k - 1];
      panel[at] = a;
    }
    if (observe && !install_reserve(cap / 8)) return false;
    if (interacting && !mutate(cap)) return false;
    if (panel.size() < 2)
      return true;
    if (!work.take(panel.size() * tips) || !colors.resize(panel.size() * tips, err))
      return false;
    for (size_t i = 0; i < panel.size(); ++i) {
      uint64_t sites[topology_block_sites_max]{}, debit{};
      size_t width{};
      topology_counted_block obs{memory};
      if (!read(panel[i].id, sites, width, debit) ||
          !project_topology_components(input, sites, width, memory, work, obs, err))
        return false;
      if (obs.names_to_row.size() != tips || !obs.rows.size() || obs.rows.size() > tips)
        return fail(err, errc::invalid_graph, i, "inconsistent complementary observations");
      panel[i].classes = obs.rows.size();
      if (!work.take(tips))
        return false;
      for (size_t t = 0; t < tips; ++t)
        colors[i * tips + t] = uint32_t(obs.names_to_row[t]);
    }
    return true;
  }

  // Distinct tuple census. A duplicate taxon or duplicate reference gets
  // exactly one incidence column. A generation code avoids a full clear.
  bool fresh(uint64_t key, bool& distinct) noexcept {
    size_t i = mix(key) & (slots - 1);
    const auto tag = (uint64_t(stamp) << 40) | key;
    for (;;) {
      if (!work.take())
        return false;
      if (seen[i] == tag) {
        distinct = false;
        return true;
      }
      if (seen[i] >> 40 != stamp) {
        seen[i] = tag;
        distinct = true;
        return true;
      }
      i = (i + 1) & (slots - 1);
    }
  }

  // Counts the exact bipartite cycle rank, including cycles of length >4.
  bool pair(size_t i, size_t j, uint64_t& bonus) noexcept {
    ++stamp;
    ++report.pairs;
    const auto m = panel[i].classes;
    const auto width = m + panel[j].classes;
    if (!work.take(width + tips))
      return false;
    for (size_t r = 0; r < width; ++r)
      forest[r] = uint32_t(r);
    for (size_t t = 0; t < tips; ++t) {
      auto a = colors[i * tips + t], b = colors[j * tips + t];
      bool distinct{};
      if (!fresh(a * tips + b, distinct))
        return false;
      if (!distinct)
        continue;
      b += uint32_t(m);
      while (a != forest[a]) {
        if (!work.take())
          return false;
        a = forest[a] = forest[forest[a]];
      }
      while (b != forest[b]) {
        if (!work.take())
          return false;
        b = forest[b] = forest[forest[b]];
      }
      if (a == b)
        ++bonus;
      else
        forest[a] = b;
    }
    return true;
  }

  // Online GF(2) elimination of one-hot observed triples. The independent
  // verifier sorts and deduplicates before elimination. Here an exact
  // per-candidate dictionary admits each tuple immediately, in leaf order.
  bool triple(size_t i, size_t j, size_t k, uint64_t& bonus) noexcept {
    ++stamp;
    ++report.triples;
    const auto m = panel[i].classes, n = m + panel[j].classes, width = n + panel[k].classes;
    const auto words = (width + 63) / 64;
    if (!work.take(width + tips))
      return false;
    for (size_t r = 0; r < width; ++r)
      pivot[r] = 0;
    size_t used{};
    for (size_t t = 0; t < tips; ++t) {
      const auto a = colors[i * tips + t], b = colors[j * tips + t], c = colors[k * tips + t];
      bool distinct{};
      if (!fresh((a * tips + b) * tips + c, distinct))
        return false;
      if (!distinct)
        continue;
      auto* line = matrix.data() + used * words;
      if (!work.take(words + 3))
        return false;
      for (size_t w = 0; w < words; ++w)
        line[w] = 0;
      line[a / 64] |= uint64_t{1} << (a % 64);
      line[(m + b) / 64] |= uint64_t{1} << ((m + b) % 64);
      line[(n + c) / 64] |= uint64_t{1} << ((n + c) % 64);
      size_t w{};
      while (w < words) {
        if (!work.take())
          return false;
        if (!line[w]) {
          ++w;
          continue;
        }
        auto& slot = pivot[64 * w + unsigned(__builtin_ctzll(line[w]))];
        if (!slot) {
          slot = uint32_t(++used);
          break;
        }
        if (!work.take(words - w))
          return false;
        const auto* basis = matrix.data() + (slot - 1) * words;
        for (size_t u = w; u < words; ++u)
          line[u] ^= basis[u];
      }
      if (w == words)
        ++bonus;
    }
    return true;
  }

  bool offer(size_t i, size_t j, size_t k, uint64_t bonus) noexcept {
    const bool three = k < panel.size();
    const auto& a = panel[i];
    const auto& b = panel[j];
    const auto& c = panel[three ? k : i];
    const double gain = double(bonus) - a.slack - b.slack - (three ? c.slack : 0.0);
    proposal item{a.id, b.id, three ? c.id : UINT64_MAX, bonus};
    if (!work.take(live + 1))
      return false;
    for (size_t h = 0; h < live; ++h)
      if (bonus > a.residual[h] + b.residual[h] + (three ? c.residual[h] : 0))
        item.mask |= 1U << h;
    // Keep a narrow fringe of doubly edited pairs whose combined cost
    // is close to paying. Their priority remains below every violation.
    const bool fringe = !partners.empty() && !three &&
                        a.id >= ordinary && b.id >= ordinary && gain >= -0.25;
    if (!item.mask && gain <= epsilon && !fringe)
      return true;
    const auto order = [](uint64_t& x, uint64_t& y) noexcept {
      if (y < x) {
        const auto tmp = x;
        x = y;
        y = tmp;
      }
    };
    order(item.a, item.b);
    order(item.b, item.c);
    order(item.a, item.b);
    if (item.a == item.b || item.b == item.c)
      return true;
    // Keep survivor-only violations competitive even at a flat LP optimum.
    item.merit = (gain > 0 ? gain : 0) + double(__builtin_popcount(item.mask));
    const auto kind = three ? hybrid_kind::triple : hybrid_kind::cycle;
    if (!work.take(rows.primitives.size()))
      return false;
    for (const auto& p : rows.primitives) {
      if (p.kind != kind || p.index < bonus)
        continue;
      if (p.count != size_t(three) + 1 || p.first > rows.labels.size() ||
          p.count > rows.labels.size() - p.first)
        return fail(err, errc::malformed, p.first, "invalid saved composition");
      const auto ab = rows.labels[p.first];
      if (ab.block == item.a && ab.tip == item.b && (!three || rows.labels[p.first + 1].tip == item.c))
        return true;
    }
    size_t at = winners.size();
    if (!work.take(at + 1))
      return false;
    for (const auto& old : winners)
      if (old.a == item.a && old.b == item.b && old.c == item.c)
        return true;
    if (interacting && points.full && live && at == limit) {
      // Protect at least a third of a full slate for attacks on actual
      // assignments. Unused places go back to fractional separation.
      const auto quota = (limit + 2) / 3;
      if (!work.take(at * 2)) return false;
      size_t hits{};
      const auto targeted = [](const proposal& p) noexcept { return p.mask && p.c != UINT64_MAX; };
      size_t triples{};
      for (const auto& old : winners) {
        hits += old.mask != 0;
        triples += targeted(old);
      }
      size_t victim = at - 1;
      const auto protected_triples = widths && widths->refresh_challengers ? (quota + 1) / 2 : 0;
      const bool fill = (item.mask && hits < quota) || (targeted(item) && triples < protected_triples);
      const auto protect = [&](const proposal& p) noexcept {
        if (p.mask && (hits < quota || (!item.mask && hits == quota))) return true;
        return targeted(p) && (triples < protected_triples ||
                               (triples == protected_triples && !targeted(item)));
      };
      while (protect(winners[victim])) {
        if (!victim) return true;
        --victim;
      }
      if (!fill && item.merit <= winners[victim].merit) return true;
      for (size_t r = victim + 1; r < at; ++r) winners[r - 1] = winners[r];
      winners.pop();
      --at;
    }
    while (at && winners[at - 1].merit < item.merit)
      --at;
    if (at == limit)
      return true;
    if (winners.size() < limit && !winners.push({}, err))
      return false;
    for (auto r = winners.size() - 1; r > at; --r)
      winners[r] = winners[r - 1];
    winners[at] = item;
    return true;
  }

  bool wedges(uint64_t stop, size_t tries) noexcept {
    if (!live || !points.full) return true;
    const auto n = panel.size();
    buffer<size_t> leaves{memory, true};
    if (!leaves.reserve(n, err)) return false;
    const auto rank = [&](size_t i, size_t j) {
      return ranks[i > j ? i * n + j : j * n + i];
    };
    // Both positive cycle rows exhaust the same residual at their
    // center. A larger triple debit can exclude the point even if no
    // individual row or pair separates. Check the actual binary nullity.
    for (size_t h = 0; h < live; ++h) {
      for (size_t i = 0; i < n; ++i) {
        if (report.triples >= tries || work.used >= stop) return true;
        if (!work.take()) return false;
        const auto cost = panel[i].residual[h];
        if (!cost) continue;
        leaves.clear();
        if (!work.take(n)) return false;
        for (size_t j = 0; j < n; ++j) {
          if (i == j || panel[j].residual[h] || (panel[j].negative & (1U << h)) ||
              rank(i, j) != cost) continue;
          for (auto k : leaves) {
            if (report.triples >= tries || work.used >= stop) return true;
            if (!work.take()) return false;
            if (rank(j, k)) continue; // already excluded by the other pair
            ++report.survivor_wedges;
            uint64_t bonus{};
            if (!triple(i, j, k, bonus) || (bonus > cost && !offer(i, j, k, bonus))) return false;
          }
          if (!leaves.push(j, err)) return false;
        }
      }
    }
    return true;
  }

  bool run() noexcept {
    if (!work.take(0))
      return false;
    if (!input.columns || !input.sites || opt.dual.size() < input.sites || !limit || limit > 4096)
      return fail(err, errc::malformed, limit, "invalid complementary search request");
    // Imported projections are checked against the catalogue's site count.
    // Their coordinates must also index the current dual during bundle pricing.
    if (!weights.rows.empty() && weights.basis.sites != input.sites)
      return fail(err, errc::malformed, input.sites, "inconsistent complementary projection basis");
    if (input.leaves >= max_tips || !input.leaves)
      return true;
    tips = size_t(input.leaves) + 1;
    ordinary = weights.rows.size() + rows.primitives.size();
    if (!collect())
      return false;
    const auto n = panel.size();
    report.operands = n;
    if (n < 2) return publish();
    slots = 1;
    while (slots < 2 * tips)
      slots *= 2;
    const auto cells = tips * ((3 * tips + 63) / 64);
    if (!work.take(n * n + slots + 5 * tips + cells) || !forest.resize(2 * tips, err) ||
        !pivot.resize(3 * tips, err) || !matrix.resize(cells, err) || !seen.resize(slots, err) ||
        !ranks.resize(n * n, err) || !winners.reserve(limit, err))
      return false;
    const auto left = work.limit - work.used;
    const auto pair_end = work.used + left / 2;
    const auto triple_end = work.limit - left / 8;
    // Test the new endpoints against each other before the ordinary
    // triangle can consume the whole scan lease.
    const auto first_edit = n - edits.primitives.size();
    const bool paired = !partners.empty();
    if (paired) {
      for (size_t j = first_edit; j < n && work.used < pair_end; ++j)
        for (size_t i = first_edit; i < j && work.used < pair_end; ++i) {
          ++widths->partner_checks;
          auto& rank = ranks[j * n + i];
          if (!pair(i, j, rank) || (rank && !offer(i, j, n, rank))) return false;
        }
    }
    for (size_t j = 1; j < n && work.used < pair_end; ++j)
      for (size_t i = 0; i < j && work.used < pair_end; ++i) {
        if (paired && i >= first_edit) break;
        auto& rank = ranks[j * n + i];
        if (!pair(i, j, rank) || (rank && !offer(i, j, n, rank)))
          return false;
      }
    // Include a complete head and a rotating fringe in addition to wedges.
    const auto tries = tips > 1024 ? 128u : 2048u;
    if (interacting && !wedges(triple_end, tries / 2)) return false;
    for (size_t k = 2; k < n && report.triples < tries && work.used < triple_end; ++k)
      for (size_t j = 1; j < k && report.triples < tries && work.used < triple_end; ++j)
        for (size_t i = 0; i < j && report.triples < tries && work.used < triple_end; ++i) {
          if (!work.take())
            return false;
          const auto ab = ranks[j * n + i], ac = ranks[k * n + i], bc = ranks[k * n + j];
          if (k >= 14 && (bool(ab) + bool(ac) + bool(bc) < 2) && mix(pass ^ ((k * n + j) * n + i)) % 1024)
            continue;
          uint64_t rank{};
          if (!triple(i, j, k, rank))
            return false;
          if (rank > ab && rank > ac && rank > bc && !offer(i, j, k, rank))
            return false;
        }
    return publish();
  }

  bool publish() noexcept {
    if (winners.empty() && edits.primitives.empty())
      return work.take(0);
    const auto added = edits.primitives.size() + winners.size();
    const auto labels = edits.labels.size() + 2 * winners.size();
    if (rows.primitives.size() > SIZE_MAX - added || rows.labels.size() > SIZE_MAX - labels)
      return fail(err, errc::overflow, winners.size(), "complementary proposal count overflow");
    if (!work.take(rows.primitives.size()) || !work.take(rows.labels.size()) ||
        !work.take(added + labels) ||
        !rows.primitives.reserve(rows.primitives.size() + added, err) ||
        !rows.labels.reserve(rows.labels.size() + labels, err) || !work.take(0))
      return false;
    // Install validated projection recipes before any of their consumers.
    // No deferred mutation survives a failed reservation or work check.
    const auto start = rows.labels.size();
    for (auto label : edits.labels)
      if (!rows.labels.push(label, err)) return false;
    for (auto p : edits.primitives) {
      p.first += start;
      if (!rows.primitives.push(p, err)) return false;
      if (widths) {
        ++widths->kept_all;
        if (p.count >= 27) ++widths->kept[p.count - 27];
      }
    }
    report.near_kept = near;
    unsigned excluded{};
    for (const auto& p : winners) {
      const auto first = rows.labels.size();
      const bool three = p.c != UINT64_MAX;
      if (!rows.labels.push({p.a, p.b}, err) || (three && !rows.labels.push({p.a, p.c}, err)) ||
          !rows.primitives.push(
              {three ? hybrid_kind::triple : hybrid_kind::cycle, p.bonus, first, 1 + size_t(three)}, err))
        return false;
      if (three) {
        ++report.triples_kept;
        if (widths && widths->refresh_challengers && points.full && p.mask) ++widths->refresh_triples;
      } else {
        ++report.cycles_kept;
        if (p.b >= ordinary) ++report.edited_pairs;
        if (!partners.empty() && p.a >= ordinary) ++widths->partner_kept;
      }
      if (points.full && p.mask) ++report.integer_kept;
      excluded |= p.mask;
    }
    if (points.full)
      report.survivor_hits = unsigned(__builtin_popcount(excluded));
    return true;
  }
};
} // namespace

bool separate_complements(topology_bound_input input, const topology_weighted_bank& weights,
                          const hybrid_repack& opt, const counter_points& points, wide_recipe& rows,
                          uint64_t pass, size_t limit, complement_report& report, memory_budget& memory,
                          topology_bound_meter& work, error& err, bool interacting, width_report* widths,
                          buffer<uint64_t>* retained) noexcept {
  report = {};
  err = {};
  search s{input, weights, opt, points, rows, pass, limit, report, memory, work, err, interacting,
           widths, retained};
  if (!s.run()) return false;
  if (retained && interacting && widths && widths->bundle_slots)
    *retained = static_cast<buffer<uint64_t>&&>(s.next_retained);
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
