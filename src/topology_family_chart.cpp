#include "topology_family.hpp"

#include <ogi/fnv1a.hpp>

namespace matsen::family {
namespace {

constexpr size_t max_tips = 63, max_units = 16;

// Each bit is one original character. Relabel its reference as state 0.
// Padding bits also carry state 0 on every tip, so they cost nothing.
struct lane {
  uint64_t bits[4]{};
};
struct profile {
  uint64_t mask{}, score{}, hash{};
  size_t ties{}, node{};
  bool live{};
};
struct cell {
  size_t begin{}, count{};
};
struct region {
  size_t begin{}, full{};
};

// First compute costs only. A reverse pass marks and counts just the
// minimizing joins reachable from the root. Repeating them in forward
// order writes exact-size arrays without retaining any discarded families.
enum class pass { score, mark, emit };

struct engine {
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
  region regions[max_tips]{};
  size_t levels{}, width{};
  uint64_t full{}, constant{};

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
      } else if (!append(active, s))
        return false;
    }

    width = active.size() / 64 + (active.size() % 64 != 0);
    if (width > SIZE_MAX / input.leaves) return overflow(width);
    const size_t n = width * input.leaves;
    if (!work.take(n) || !sets.resize(n, err) || !work.take(width) || !candidate.resize(width, err) ||
        !work.take(width) || !retire.resize(width, err) || !work.take(input.leaves) ||
        !entries.resize(input.leaves, err))
      return false;
    for (size_t i = 0; i < input.leaves; ++i) {
      entries[i].mask = uint64_t{1} << i;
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
  bool exterior(uint64_t mask) noexcept {
    if (!work.take(width)) return false;
    for (auto& bits : retire) bits = UINT64_MAX;
    for (auto outside = full ^ mask; outside && width; outside &= outside - 1) {
      if (!work.take(width)) return false;
      const auto base = size_t(__builtin_ctzll(outside)) * width;
      for (size_t w = 0; w < width; ++w) retire[w] &= sets[base + w].bits[0];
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

  bool join(cell& output, size_t a, size_t b, pass mode) noexcept {
    if (!work.take()) return false;
    if (mode == pass::emit && (!entries[a].live || !entries[b].live)) return true;
    if (mode == pass::score) {
      ++dag.joins;
      if (output.count >= index.size() / 2 && !reindex(output)) return false;
    }
    uint64_t cost{}, hash{};
    size_t slot{};
    if (!merge(a, b, cost, hash) || !find(hash, slot)) return false;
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
    } else if (p.live && cost == p.score) {
      if (mode == pass::mark) {
        entries[a].live = entries[b].live = true;
        ++p.ties;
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
    auto* table = cells.data() + r.begin;
    for (size_t i = 1; i <= r.full; ++i) {
      if (!work.take()) return false;
      const auto set = mode == pass::mark ? r.full + 1 - i : i;
      const auto rest = set & (set - 1);
      if (!rest) continue;  // Immediate children alias earlier profiles.
      auto& out = table[set];
      if (mode == pass::score) {
        out.begin = entries.size();
      } else {
        if (!work.take(out.count)) return false;
        bool live = false;
        for (size_t k = out.begin; k < out.begin + out.count; ++k) live |= entries[k].live;
        if (!live) continue;
      }
      const auto mask = entries[table[set ^ rest].begin].mask | entries[table[rest].begin].mask;
      if (!reindex(out) || !exterior(mask)) return false;
      // The least unit always stays in the first child. Each unordered
      // split is visited once, and each child topology has one profile.
      for (auto side = rest; side; side = (side - 1) & rest) {
        const auto x = table[set ^ side], y = table[side];
        for (size_t a = x.begin; a < x.begin + x.count; ++a)
          for (size_t b = y.begin; b < y.begin + y.count; ++b)
            if (!join(out, a, b, mode)) return false;
      }
    }
    return true;
  }

  bool hierarchy(const buffer<forced_clade>& required) noexcept {
    // A strict subset has a smaller integer mask than its parent.
    uint64_t order[max_tips]{};
    size_t n{};
    for (const auto& item : required) {
      const auto m = item.mask;
      if (!work.take(n + 1)) return false;
      if (!(m & (m - 1)) || m >= full)
        return fail(err, errc::invalid_graph, m, "invalid required topology family clade");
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
      cell units[max_units]{};
      size_t arity{}, next{};
      for (size_t i = 0; i < count; ++i) {
        const auto piece = frontier[i];
        const auto tips = entries[piece.begin].mask;
        if (!(tips & mask)) {
          frontier[next++] = piece;
          continue;
        }
        if (tips & ~mask) return fail(err, errc::invalid_graph, mask, "crossing topology family clades");
        if (arity == max_units)
          return fail(err, errc::resource_limit, mask, "topology family region exceeds 16 units");
        units[arity++] = piece;
      }
      if (arity < 2) return fail(err, errc::invalid_graph, mask, "duplicate topology family clade");
      if (arity > dag.max_arity) dag.max_arity = arity;
      const auto size = size_t{1} << arity;
      const region r{cells.size(), size - 1};
      regions[levels++] = r;
      if (!work.take(size) || (r.begin + size > cells.capacity() && !work.take(r.begin)) ||
          !cells.resize(r.begin + size, err))
        return false;
      for (size_t i = 0; i < arity; ++i) cells[r.begin + (size_t{1} << i)] = units[i];
      if (!visit(r, pass::score)) return false;
      frontier[next++] = cells[r.begin + r.full];
      count = next;
    }
    return true;
  }

  bool solve(const buffer<forced_clade>& required) noexcept {
    if (!work.take(0)) return false;
    if (!input.leaves || (input.sites && !input.columns))
      return fail(err, errc::invalid_graph, input.leaves, "invalid topology family basis");
    if (input.leaves > max_tips)
      return fail(err, errc::unsupported, input.leaves, "topology family masks support at most 63 leaves");
    if (required.size() > (input.leaves > 1 ? input.leaves - 2 : 0))
      return fail(err, errc::invalid_graph, required.size(), "too many required topology family clades");
    full = (uint64_t{1} << input.leaves) - 1;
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
    for (size_t i = levels; i; --i)
      if (!visit(regions[i - 1], pass::mark)) return false;
    size_t pairs{};
    for (auto& p : entries) {
      if (!work.take()) return false;
      if (!p.live) continue;
      if (p.ties > SIZE_MAX - pairs) return overflow(pairs);
      p.node = dag.nodes.size();
      if (!append(dag.nodes, {p.mask, pairs, 0})) return false;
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
};

}  // namespace

bool chart(topology_bound_input input, const buffer<forced_clade>& required, memory_budget& memory,
           topology_bound_meter& work, family_dag& out, error& err) noexcept {
  engine run{input, memory, work, err};
  if (!run.solve(required)) return false;
  out = static_cast<family_dag&&>(run.dag);
  return true;
}

}  // namespace matsen::family
