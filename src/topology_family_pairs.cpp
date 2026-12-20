#include "topology_family_pairs.hpp"
#include "topology_family_residual.hpp"

namespace matsen::family {
namespace {

struct site {
  uint64_t id;
  natural yes;
};

struct ranking {
  topology_bound_input input;
  symbolic_masks required, banned;
  natural total;
  size_t limit;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  pair_ranking& out;
  error& err;
  size_t words{(input.leaves - 1) / 64 + 1};
  buffer<site> binary{memory, true};
  buffer<uint64_t> masks{memory, true};

  bool condition(size_t count, natural& value) noexcept {
    const auto mark = math.checkpoint();
    symbolic_result tree{memory};
    if (!symbolic(input.leaves, &required, 1, {masks.data(), count}, math, memory, work, tree, err))
      return false;
    value = {};
    if (tree.total.count && !residual_count(tree, banned, math, memory, work, value, err)) return false;
    return math.retain(mark, value);
  }

  bool mask(uint64_t id, size_t slot) noexcept {
    const auto& c = input.columns[id - 1];
    if (!work.take(words) || !work.take(c.size)) return false;
    auto* p = masks.data() + slot * words;
    for (size_t w = 0; w < words; ++w) p[w] = 0;
    for (size_t k = 0; k < c.size; ++k) {
      const auto i = c.deviations[k].leaf;
      if (i >= input.leaves) return fail(err, errc::invalid_graph, id, "invalid binary tip");
      p[i / 64] |= uint64_t{1} << (i % 64);
    }
    return true;
  }

  // Minimize the worst surviving branch, then maximize the smallest.
  // Break all remaining ties by the pair of original site coordinates.
  bool before(const pair_mass& x, const pair_mass& y, bool& less) noexcept {
    int a{}, b{};
    if (!work.take() || !math.compare(x.largest, y.largest, a) ||
        (!a && !math.compare(x.smallest, y.smallest, b))) return false;
    less = a ? a < 0 : b ? b > 0 : x.pair.first != y.pair.first ? x.pair.first < y.pair.first
                                                               : x.pair.second < y.pair.second;
    return true;
  }

  bool insert(const pair_mass& row) noexcept {
    auto& rows = out.rows;
    size_t lo{}, hi = rows.size();
    while (lo < hi) {
      const auto mid = lo + (hi - lo) / 2;
      bool less{};
      if (!before(row, rows[mid], less)) return false;
      if (less) hi = mid;
      else lo = mid + 1;
    }
    if (lo == limit) return true;
    if (!work.take(rows.size() - lo + 1)) return false;
    if (rows.size() < limit &&
        ((rows.size() == rows.capacity() && !work.take(rows.size())) || !rows.push({}, err))) return false;
    for (size_t j = rows.size() - 1; j > lo; --j) rows[j] = rows[j - 1];
    rows[lo] = row;
    return true;
  }

  bool run(const joint_state& state) noexcept {
    if (!work.take(2 * words) || !masks.resize(2 * words, err) ||
        !work.take(state.unresolved.size()) || !binary.reserve(state.unresolved.size(), err)) return false;
    for (auto id : state.unresolved) {
      if (!id || id > input.sites) return fail(err, errc::invalid_graph, id, "unknown pair coordinate");
      const auto& c = input.columns[id - 1];
      if (!work.take(c.size)) return false;
      bool eligible = c.size > 1 && c.size < input.leaves;
      for (size_t k = 1; k < c.size; ++k)
        if (c.deviations[k].mask != c.deviations[0].mask) eligible = false;
      if (!eligible) continue;
      natural n{};
      if (!mask(id, 0) || !condition(1, n) || !binary.push({id, n}, err)) return false;
    }
    out.candidates = binary.size();
    for (size_t i = 0; i < binary.size(); ++i) {
      if (!mask(binary[i].id, 0)) return false;
      for (size_t j = i + 1; j < binary.size(); ++j) {
        const auto x = binary[i], y = binary[j];
        const auto a = x.id < y.id ? x : y, b = x.id < y.id ? y : x;
        if (a.id == b.id) return fail(err, errc::invalid_graph, a.id, "duplicate unresolved coordinate");
        pair_mass row{{a.id, b.id}};
        auto& m = row.branch;
        // Only the two-mask intersection requires a new count. The other
        // three cells follow by subtraction from the cached marginals.
        natural complement{};
        if (!mask(y.id, 1) || !condition(2, m[0]) ||
            !math.sub(a.yes, m[0], m[1]) || !math.sub(b.yes, m[0], m[2]) ||
            !math.sub(total, a.yes, complement) || !math.sub(complement, m[2], m[3])) return false;
        row.largest = row.smallest = m[0];
        for (size_t k = 1; k < 4; ++k) {
          int order{};
          if (!math.compare(m[k], row.largest, order)) return false;
          if (order > 0) row.largest = m[k];
          if (!math.compare(m[k], row.smallest, order)) return false;
          if (order < 0) row.smallest = m[k];
        }
        if (!insert(row)) return false;
      }
    }
    if (!work.take(out.rows.size()) || !out.selected.reserve(out.rows.size(), err)) return false;
    for (auto& row : out.rows)
      if (!out.selected.push(row.pair, err)) return false;
    return work.take(0);
  }
};

}  // namespace

bool rank_pairs(topology_bound_input input, const joint_state& state, symbolic_masks required,
                symbolic_masks banned, natural total, size_t limit, family_math& math,
                memory_budget& memory, topology_bound_meter& work, pair_ranking& out,
                error& err) noexcept {
  if (input.leaves < 2 || !limit || (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, input.leaves, "invalid pair ranking");
  ranking rank{input, required, banned, total, limit, math, memory, work, out, err};
  return rank.run(state);
}

}  // namespace matsen::family
