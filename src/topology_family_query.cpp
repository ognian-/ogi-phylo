#include "topology_family_query.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::family {
namespace {

// Intake interns clades in increasing numeric mask order. Sort the query
// in that order too, so duplicates are detected even for absent clades.
struct requirements {
  const buffer<uint64_t>& masks;
  size_t words;
  topology_bound_meter& work;

  const uint64_t* row(size_t i) const noexcept { return masks.data() + i * words; }

  bool compare(const uint64_t* a, const uint64_t* b, int& cmp) noexcept {
    cmp = 0;
    for (size_t w = words; w-- > 0;) {
      if (!work.take()) return false;
      if (a[w] == b[w]) continue;
      cmp = a[w] < b[w] ? -1 : 1;
      break;
    }
    return true;
  }

  bool index(const family_graph& graph, buffer<uint8_t>& wanted, memory_budget& memory, error& err) noexcept {
    const auto tips = graph.tips.size();
    if (!tips || words != (tips - 1) / 64 + 1 || graph.clades < tips + (tips > 1) ||
        graph.clades > SIZE_MAX / words || graph.masks.size() != graph.clades * words)
      return fail(err, errc::invalid_graph, tips, "invalid query tip mask layout");
    if (masks.size() % words)
      return fail(err, errc::malformed, masks.size(), "incomplete required clade mask");
    const size_t count = masks.size() / words;
    buffer<uint64_t> order{memory, true};
    if (!work.take(count) || !order.resize(count, err) || !work.take(graph.clades) ||
        !wanted.resize(graph.clades, err))
      return false;
    for (size_t i = 0; i < count; ++i) {
      const auto* key = row(i);
      if (!work.take(words)) return false;
      if (tips % 64 && (key[words - 1] >> (tips % 64)))
        return fail(err, errc::malformed, i, "required clade includes an unknown tip");
      size_t population{};
      for (size_t w = 0; w < words; ++w) population += __builtin_popcountll(key[w]);
      if (population < 2 || population >= tips)
        return fail(err, errc::malformed, i, "required clade must be proper and nontrivial");
      order[i] = i;
    }
    const auto less = [](void* data, uint64_t a, uint64_t b, int& cmp) noexcept {
      auto& r = *static_cast<requirements*>(data);
      return r.compare(r.row(a), r.row(b), cmp);
    };
    const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(data)->take();
    };
    if (count > 1 && !ogi::controlled_fallible_sort_u64(order.data(), count, less, this, {&work, swap}))
      return false;
    size_t cursor{};
    for (size_t i = 0; i < count; ++i) {
      int cmp{};
      const auto* key = row(order[i]);
      if (i && !compare(row(order[i - 1]), key, cmp)) return false;
      if (i && !cmp) return fail(err, errc::malformed, order[i], "duplicate required clade");
      while (cursor < graph.clades) {
        if (!compare(graph.masks.data() + cursor * words, key, cmp)) return false;
        if (cmp >= 0) {
          if (!cmp) wanted[cursor] = 1;
          break;
        }
        ++cursor;
      }
    }
    return true;
  }
};

constexpr unsigned left = 1, right = 2, both = left | right;
struct entry {
  size_t clade{SIZE_MAX}, hits{};
  unsigned choices{};  // Zero means no admissible derivation.
  bool live{};
  natural count{};
};

struct evaluator {
  const family_circuit& circuit;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<entry> table{memory, true};

  // Every proper clade occurs once in a displayed topology. Products
  // join disjoint tip sets, so hits add. Sums combine disjoint families,
  // so retain every maximum. A root maximum equal to the number requested
  // enforces their conjunction, including across multifurcations.
  bool select(const buffer<uint8_t>& wanted, size_t required, bool exact) noexcept {
    if (circuit.root > circuit.gates.size())
      return fail(err, errc::invalid_graph, circuit.root, "unknown query root gate");
    if (!work.take(circuit.gates.size() + 1) || !table.resize(circuit.gates.size() + 1, err)) return false;
    for (const auto& m : circuit.marks) {
      if (!work.take()) return false;
      if (!m.gate || m.gate >= table.size() || m.clade >= wanted.size() || table[m.gate].clade != SIZE_MAX)
        return fail(err, errc::invalid_graph, m.gate, "invalid completed clade mark");
      table[m.gate].clade = m.clade;
    }
    table[0].choices = both;  // Literal one.
    for (size_t k = 1; k < table.size(); ++k) {
      if (!work.take()) return false;
      const auto& g = circuit.gates[k - 1];
      if (g.left >= k || g.right >= k) return fail(err, errc::invalid_graph, k, "invalid query gate order");
      const auto& a = table[g.left];
      const auto& b = table[g.right];
      auto& v = table[k];
      const bool hit = v.clade != SIZE_MAX && wanted[v.clade];
      if (exact && v.clade != SIZE_MAX && !hit) continue;
      if (g.product) {
        if (!a.choices || !b.choices) continue;
        if (a.hits > required - b.hits)
          return fail(err, errc::invalid_graph, k, "overlapping query operands");
        v.hits = a.hits + b.hits;
        v.choices = both;
      } else {
        if (a.choices && (!b.choices || a.hits >= b.hits)) v.choices |= left;
        if (b.choices && (!a.choices || b.hits >= a.hits)) v.choices |= right;
        if (!v.choices) continue;
        v.hits = (v.choices & left) ? a.hits : b.hits;
      }
      if (hit && ++v.hits > required) return fail(err, errc::invalid_graph, k, "repeated query mark");
    }
    auto& root = table[circuit.root];
    root.live = root.choices && root.hits == required;
    return true;
  }

  // Discard losing gates before arithmetic. Their unconditional counts
  // can be much larger than the conditioned family and its limb budget.
  bool count() noexcept {
    for (size_t k = circuit.root; k; --k) {
      if (!work.take()) return false;
      if (!table[k].live) continue;
      const auto& g = circuit.gates[k - 1];
      if (table[k].choices & left) table[g.left].live = true;
      if (table[k].choices & right) table[g.right].live = true;
    }
    if (!math.one(table[0].count)) return false;
    for (size_t k = 1; k <= circuit.root; ++k) {
      if (!work.take()) return false;
      auto& v = table[k];
      if (!v.live) continue;
      const auto& g = circuit.gates[k - 1];
      const auto a = table[g.left].count, b = table[g.right].count;
      if (v.choices != both)
        v.count = v.choices == left ? a : b;
      else if (!(g.product ? math.mul(a, b, v.count) : math.add(a, b, v.count)))
        return false;
    }
    return true;
  }

  // A product draws independently from both child families. At a sum
  // choose among tied branches in proportion to their exact multiplicities.
  bool sample(const family_graph& graph, uint64_t draws, topology_sample emit, void* context) noexcept {
    buffer<size_t> pending{memory, true}, ids{memory, true};
    buffer<uint64_t> marked{memory, true};
    const auto words = (graph.clades - 1) / 64 + 1;
    if (!work.take(words) || !marked.resize(words, err) || !pending.reserve(graph.tips.size(), err) ||
        !ids.reserve(graph.tips.size(), err))
      return false;
    for (uint64_t i = 0; i < draws; ++i) {
      if (!work.take() || !pending.push(circuit.root, err)) return false;
      while (!pending.empty()) {
        size_t k = pending[pending.size() - 1];
        pending.pop();
        while (k) {
          if (!work.take()) return false;
          const auto& v = table[k];
          if (v.clade != SIZE_MAX) {
            const auto bit = uint64_t{1} << (v.clade % 64);
            auto& word = marked[v.clade / 64];
            if (word & bit) return fail(err, errc::invalid_graph, k, "duplicate sampled clade");
            word |= bit;
          }
          const auto& g = circuit.gates[k - 1];
          if (g.product) {
            if (g.right && !pending.push(g.right, err)) return false;
            k = g.left;
          } else if (v.choices != both) {
            k = v.choices == left ? g.left : g.right;
          } else {
            const auto checkpoint = math.checkpoint();
            natural draw{};
            int cmp{};
            if (!math.random_below(v.count, draw) || !math.compare(draw, table[g.left].count, cmp) ||
                !math.rewind(checkpoint))
              return false;
            k = cmp < 0 ? g.left : g.right;
          }
        }
      }
      ids.clear();
      if (!work.take(words)) return false;
      for (size_t w = 0; w < words; ++w) {
        for (auto bits = marked[w]; bits; bits &= bits - 1)
          if (!work.take() || !ids.push(64 * w + __builtin_ctzll(bits), err)) return false;
        marked[w] = 0;
      }
      if (!emit(context, ids)) {
        if (err.code == errc::none && work.stop == topology_bound_stop::none)
          return fail(err, errc::io, i, "topology sample callback failed");
        return false;
      }
    }
    return true;
  }
};

}  // namespace

bool query(const family_graph& graph, const family_circuit& circuit, const buffer<uint64_t>& required,
           bool exact, uint64_t samples, topology_sample emit, void* context, family_math& math,
           memory_budget& memory, topology_bound_meter& work, buffer<char>& decimal_count,
           error& err) noexcept {
  if (!work.take()) return false;
  if (samples && !emit) return fail(err, errc::malformed, samples, "missing topology sample callback");
  buffer<uint8_t> wanted{memory, true};
  requirements r{required, graph.words, work};
  if (!r.index(graph, wanted, memory, err)) return false;
  if (circuit.marks.empty() && graph.clades > graph.tips.size() + (graph.tips.size() > 1))
    return fail(err, errc::invalid_graph, circuit.root, "query requires completed clade marks");
  evaluator e{circuit, math, memory, work, err};
  if (!e.select(wanted, required.size() / graph.words, exact)) return false;
  const auto checkpoint = math.checkpoint();
  const auto& root = e.table[circuit.root];
  buffer<char> digits{memory};
  if ((root.live && !e.count()) || !math.decimal(root.count, digits) ||
      (root.live && samples && !e.sample(graph, samples, emit, context)) || !math.rewind(checkpoint) ||
      !work.take(0))
    return false;
  decimal_count = static_cast<buffer<char>&&>(digits);
  return true;
}

}  // namespace matsen::family
