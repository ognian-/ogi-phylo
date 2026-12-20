#include "topology_family_covers.hpp"
#include "topology_certify_conflict.hpp"

namespace matsen::family {
namespace {

struct vertex {
  const uint64_t* clade{};
  uint64_t residual{};
  size_t degree{};
  bool paid{};
};

struct frame {
  size_t pivot, start;
  uint64_t budget;
  bool excluded;
};

struct search {
  memory_budget& memory;
  topology_bound_meter& work;
  cover_report& result;
  error& err;
  topology_certify_detail::conflict_basis graph{memory};
  buffer<vertex> vertices{memory, true};
  buffer<size_t> trail{memory, true};
  buffer<frame> stack{memory, true};
  uint64_t remaining{};

  bool prepare(topology_bound_input input, uint64_t upper) noexcept {
    if (input.leaves < 2 || input.leaves >= SIZE_MAX)
      return fail(err, errc::unsupported, input.leaves, "tight covers need at least two named tips");
    if (!topology_certify_detail::build_conflicts(input, nullptr, graph, memory, work, err)) return false;
    if (graph.distinct_floor > upper)
      return fail(err, errc::invalid_graph, upper, "witness below the distinct-state floor");
    remaining = upper - graph.distinct_floor;
    result.baseline = graph.distinct_floor;
    result.edges = graph.conflict_edges;
    result.groups = graph.groups.size();
    result.words = (graph.leaves - 1) / 64 + 1;
    const auto n = graph.groups.size();
    if (!work.take(n) || !vertices.resize(n, err) || !trail.reserve(n, err) || !stack.reserve(n, err))
      return false;
    for (size_t i = 0; i < n; ++i) {
      const auto& g = graph.groups[i];
      unsigned repeated{};
      const uint64_t* opposite{};
      for (unsigned j = 0; j < g.count; ++j) {
        const auto* side = g.states + j * graph.state_words;
        if (!work.take(graph.state_words)) return false;
        size_t count{};
        for (size_t w = 0; w < graph.state_words; ++w) count += __builtin_popcountll(side[w]);
        repeated += count > 1;
        if (!(side[graph.leaves / 64] & (uint64_t{1} << (graph.leaves % 64)))) opposite = side;
      }
      // A repeated reference side includes at least one tip besides the
      // unary UA. Its complement therefore excludes the full root.
      if (repeated >= 2) {
        ++result.informative;
        if (g.count == 2) vertices[i].clade = opposite;
      }
    }
    return true;
  }

  template<class T>
  bool append(buffer<T>& values, T value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  bool record() noexcept {
    if (remaining)
      return fail(err, errc::unsupported, remaining, "conflict cover does not certify the witness score");
    cover_row row{result.sites.size(), 0, result.paid.size(), 0};
    for (size_t i = 0; i < vertices.size(); ++i) {
      if (!work.take()) return false;
      const auto& v = vertices[i];
      const auto site = graph.groups[i].site;
      if (v.paid) {
        if (!append(result.paid, site)) return false;
        ++row.paid_count;
      } else if (v.clade) {
        if (!append(result.sites, site)) return false;
        for (size_t w = 0; w < result.words; ++w)
          if (!append(result.masks, v.clade[w])) return false;
        ++row.count;
      }
    }
    return append(result.rows, row);
  }

  // Pack nonnegative integer weights on uncovered edges without exceeding
  // either endpoint's capacity. Every completion must pay at least their sum.
  // Choose a maximum-degree pivot during the same deterministic scan.
  bool choose(size_t& pivot, bool& feasible) noexcept {
    ++result.branches;
    if (!work.take(vertices.size())) return false;
    for (size_t i = 0; i < vertices.size(); ++i) {
      vertices[i].degree = 0;
      vertices[i].residual = graph.capacities[i];
    }
    size_t largest{};
    uint64_t room = remaining;
    for (size_t i = 0; i < vertices.size(); ++i) {
      auto& a = vertices[i];
      if (a.paid) continue;
      for (size_t w = i / 64; w < graph.graph_words; ++w) {
        if (!work.take()) return false;
        const auto word = graph.conflicts[i * graph.graph_words + w];
        for (auto bits = word; bits; bits &= bits - 1) {
          if (!work.take()) return false;
          const size_t j = w * 64 + __builtin_ctzll(bits);
          if (j <= i || vertices[j].paid) continue;
          auto& b = vertices[j];
          const auto debit = a.residual < b.residual ? a.residual : b.residual;
          if (debit > room) return true;
          room -= debit;
          a.residual -= debit;
          b.residual -= debit;
          ++a.degree;
          ++b.degree;
        }
      }
      if (a.degree > largest) {
        largest = a.degree;
        pivot = i;
      }
    }
    feasible = true;
    return true;
  }

  bool pay(size_t i) noexcept {
    remaining -= graph.capacities[i];
    vertices[i].paid = true;
    return trail.push(i, err);
  }

  // Either pay the pivot or exclude it and pay all its unpaid neighbors.
  // In the latter branch the pivot is isolated from every residual edge,
  // so it can never be selected later. This partitions the tight covers
  // even when an edge has both endpoints paid.
  bool advance() noexcept {
    while (!stack.empty()) {
      if (!work.take()) return false;
      auto& f = stack[stack.size() - 1];
      while (trail.size() > f.start) {
        if (!work.take()) return false;
        vertices[trail[trail.size() - 1]].paid = false;
        trail.pop();
      }
      remaining = f.budget;
      if (f.excluded) {
        stack.pop();
        continue;
      }
      f.excluded = true;
      bool fits = true;
      for (size_t w = 0; fits && w < graph.graph_words; ++w) {
        if (!work.take()) return false;
        const auto word = graph.conflicts[f.pivot * graph.graph_words + w];
        for (auto bits = word; bits; bits &= bits - 1) {
          if (!work.take()) return false;
          const size_t j = w * 64 + __builtin_ctzll(bits);
          if (vertices[j].paid) continue;
          if (graph.capacities[j] > remaining) {
            fits = false;
            break;
          }
          if (!pay(j)) return false;
        }
      }
      if (fits) return true;
    }
    return true;
  }

  bool enumerate() noexcept {
    do {
      if (!work.take()) return false;
      size_t pivot = SIZE_MAX;
      bool feasible{};
      if (!choose(pivot, feasible)) return false;
      if (feasible && pivot == SIZE_MAX) {
        if (!record()) return false;
      } else if (feasible) {
        if (!stack.push({pivot, trail.size(), remaining, false}, err)) return false;
        if (graph.capacities[pivot] <= remaining) {
          if (!pay(pivot)) return false;
          continue;
        }
      }
      if (!advance()) return false;
    } while (!stack.empty());
    return !result.rows.empty() ||
           fail(err, errc::invalid_graph, result.baseline, "no conflict cover fits the witness score");
  }
};

}  // namespace

bool covers(topology_bound_input input, uint64_t upper, memory_budget& memory, topology_bound_meter& work,
            cover_report& out, error& err) noexcept {
  cover_report result{memory};
  search s{memory, work, result, err};
  if (!s.prepare(input, upper) || !s.enumerate() || !work.take(0)) return false;
  out = static_cast<cover_report&&>(result);
  return true;
}

}  // namespace matsen::family
