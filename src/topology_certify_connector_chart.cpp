#include "topology_certify_connector_chart.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::topology_certify_detail {
namespace {

constexpr size_t component_limit = 64;

uint64_t differing_positions(uint64_t changes) noexcept {
  return (changes | (changes >> 1)) & UINT64_C(0x5555555555555555);
}

struct contact_group {
  uint64_t components{}, suffix{}, first_genome{}, varying_positions{};
  size_t begin{}, end{};
};

bool charge_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

struct connector_chart {
  const topology_connector_candidate* candidates;
  size_t count;
  uint64_t all_components;
  size_t minimum;
  topology_bound_meter& work;
  topology_connector_chart_report& report;
  buffer<uint64_t> order;
  buffer<contact_group> groups;
  size_t cover[component_limit]{};
  bool feasible{};

  connector_chart(const topology_connector_candidate* input, size_t size, uint64_t components,
                  size_t target, memory_budget& memory, topology_bound_meter& meter,
                  topology_connector_chart_report& result) noexcept
      : candidates{input}, count{size}, all_components{components}, minimum{target}, work{meter},
        report{result}, order{memory, true}, groups{memory, true} {}

  bool prepare(error& err) noexcept {
    if (!work.take(count) || !order.resize(count, err)) return false;
    uint64_t seen{};
    for (size_t i = 0; i < count; ++i) {
      const auto contacts = candidates[i].components;
      if (!contacts || (contacts & ~all_components))
        return fail(err, errc::invalid_graph, i, "invalid connector contact set");
      seen |= contacts;
      order[i] = i;
    }
    if (seen != all_components)
      return fail(err, errc::invalid_graph, 0, "connector catalog misses an observed component");

    const auto compare = [](void* context, uint64_t a, uint64_t b, int& result) noexcept {
      auto& chart = *static_cast<connector_chart*>(context);
      if (!chart.work.take()) return false;
      const auto left = chart.candidates[a].components;
      const auto right = chart.candidates[b].components;
      const auto lcount = __builtin_popcountll(left);
      const auto rcount = __builtin_popcountll(right);
      if (lcount != rcount) result = lcount > rcount ? -1 : 1;
      else if (left != right) result = left < right ? -1 : 1;
      else {
        const auto x = chart.candidates[a].genome;
        const auto y = chart.candidates[b].genome;
        result = x < y ? -1 : (x > y ? 1 : 0);
      }
      return true;
    };
    if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, this, {&work, charge_swap}))
      return false;

    size_t begin = 0;
    while (begin < count) {
      if (!work.take()) return false;
      const auto contacts = candidates[order[begin]].components;
      const auto first_genome = candidates[order[begin]].genome;
      uint64_t changes{};
      size_t end = begin + 1;
      while (end < count && candidates[order[end]].components == contacts) {
        if (!work.take()) return false;
        changes |= first_genome ^ candidates[order[end]].genome;
        ++end;
      }
      if (!groups.push({contacts, 0, first_genome, differing_positions(changes), begin, end}, err)) return false;
      begin = end;
    }
    uint64_t suffix{};
    for (size_t i = groups.size(); i; --i) {
      if (!work.take()) return false;
      auto& group = groups[i - 1];
      suffix |= group.components;
      group.suffix = suffix;
    }
    return true;
  }

  bool neighboring(uint64_t a, uint64_t b, bool& result) noexcept {
    if (!work.take()) return false;
    ++report.neighbor_tests;
    const auto positions = differing_positions(a ^ b);
    result = positions && !(positions & (positions - 1));
    return true;
  }

  bool find_neighbor(uint64_t genome, const contact_group& group, bool& result) noexcept {
    if (!work.take()) return false;
    ++report.neighbor_tests;
    result = false;
    if (genome < group.first_genome || genome > candidates[order[group.end - 1]].genome) return true;
    size_t low = group.begin, high = group.end;
    while (low < high) {
      if (!work.take()) return false;
      const auto middle = low + (high - low) / 2;
      const auto key = candidates[order[middle]].genome;
      if (key == genome) {
        result = true;
        return true;
      }
      if (key < genome) low = middle + 1;
      else high = middle;
    }
    return true;
  }

  bool can_touch(const contact_group& left, const contact_group& right, bool& result) noexcept {
    const auto fixed_mismatch = differing_positions(left.first_genome ^ right.first_genome) &
        ~(left.varying_positions | right.varying_positions);
    result = false;
    if (fixed_mismatch & (fixed_mismatch - 1)) return true;
    const auto left_width = left.end - left.begin;
    const auto right_width = right.end - right.begin;
    const auto& from = left_width <= right_width ? left : right;
    const auto& to = left_width <= right_width ? right : left;
    const auto to_width = to.end - to.begin;
    const auto probes = 3u * unsigned(__builtin_popcountll(to.varying_positions)) + 1u;
    const auto comparisons = 65u - unsigned(__builtin_clzll(to_width));
    if (to_width > probes * comparisons) {
      for (size_t i = from.begin; i < from.end; ++i) {
        if (!work.take()) return false;
        const auto genome = candidates[order[i]].genome;
        const auto required = differing_positions(genome ^ to.first_genome) & ~to.varying_positions;
        if (required & (required - 1)) continue;
        if (required) {
          const auto field = required | (required << 1);
          const auto neighbor = (genome & ~field) | (to.first_genome & field);
          if (!find_neighbor(neighbor, to, result)) return false;
          if (result) return true;
          continue;
        }
        auto positions = to.varying_positions;
        while (positions) {
          const auto shift = __builtin_ctzll(positions);
          positions &= positions - 1;
          for (uint64_t change = 1; change < 4; ++change) {
            if (!find_neighbor(genome ^ (change << shift), to, result)) return false;
            if (result) return true;
          }
        }
      }
      return true;
    }
    for (size_t i = left.begin; i < left.end; ++i) {
      const auto a = candidates[order[i]].genome;
      for (size_t j = right.begin; j < right.end; ++j) {
        if (!neighboring(a, candidates[order[j]].genome, result)) return false;
        if (result) return true;
      }
    }
    return true;
  }

  bool connected(const uint64_t* edges, bool& result) noexcept {
    uint64_t pending = minimum == component_limit ? UINT64_MAX : (uint64_t{1} << minimum) - 1;
    pending ^= 1;
    uint64_t frontier = 1;
    while (frontier && pending) {
      if (!work.take()) return false;
      const auto rank = __builtin_ctzll(frontier);
      frontier &= frontier - 1;
      const auto reached = edges[rank] & pending;
      frontier |= reached;
      pending ^= reached;
    }
    result = !pending;
    return true;
  }

  bool assign(size_t depth, const size_t* selected, uint64_t* genomes, uint64_t* edges) noexcept {
    const auto& group = groups[selected[depth]];
    const auto current = uint64_t{1} << depth;
    for (size_t candidate = group.begin; candidate < group.end; ++candidate) {
      if (!work.take()) return false;
      ++report.assignments;
      const auto genome = candidates[order[candidate]].genome;
      uint64_t removed{};
      auto earlier = edges[depth] & (current - 1);
      while (earlier) {
        if (!work.take()) return false;
        const auto rank = __builtin_ctzll(earlier);
        const auto bit = uint64_t{1} << rank;
        earlier ^= bit;
        if (group.components & groups[selected[rank]].components) continue;
        bool touch{};
        if (!neighboring(genome, genomes[rank], touch)) return false;
        if (touch) continue;
        edges[depth] ^= bit;
        edges[rank] ^= current;
        removed |= bit;
      }
      bool connected_now{};
      if (!connected(edges, connected_now)) return false;
      if (connected_now) {
        genomes[depth] = genome;
        if (depth + 1 == minimum) {
          feasible = true;
          return true;
        }
        if (!assign(depth + 1, selected, genomes, edges)) return false;
        if (feasible) return true;
      }
      edges[depth] |= removed;
      while (removed) {
        if (!work.take()) return false;
        const auto rank = __builtin_ctzll(removed);
        edges[rank] |= current;
        removed &= removed - 1;
      }
    }
    return true;
  }

  bool evaluate() noexcept {
    ++report.mask_covers;
    size_t selected[component_limit]{};
    for (size_t i = 0; i < minimum; ++i) {
      if (!work.take()) return false;
      const auto rank = cover[i];
      const auto width = groups[rank].end - groups[rank].begin;
      size_t at = i;
      while (at && width < groups[selected[at - 1]].end - groups[selected[at - 1]].begin) {
        if (!work.take()) return false;
        selected[at] = selected[at - 1];
        --at;
      }
      selected[at] = rank;
    }

    uint64_t edges[component_limit]{};
    for (size_t i = 0; i < minimum; ++i) {
      for (size_t j = 0; j < i; ++j) {
        if (!work.take()) return false;
        if (!(groups[selected[i]].components & groups[selected[j]].components)) continue;
        edges[i] |= uint64_t{1} << j;
        edges[j] |= uint64_t{1} << i;
      }
    }
    if (!connected(edges, feasible)) return false;
    if (feasible) {
      ++report.mask_connected;
      return true;
    }

    // Sharing a component joins any two selected genomes. Other edges are
    // possible when at least one pair of genomes touches. These possibilities
    // may use different genomes across edges and can only exclude a cover.
    for (size_t i = 0; i < minimum; ++i) {
      for (size_t j = 0; j < i; ++j) {
        if (!work.take()) return false;
        if (edges[i] & (uint64_t{1} << j)) continue;
        bool touch{};
        if (!can_touch(groups[selected[j]], groups[selected[i]], touch)) return false;
        if (!touch) continue;
        edges[i] |= uint64_t{1} << j;
        edges[j] |= uint64_t{1} << i;
      }
    }
    bool possible{};
    if (!connected(edges, possible)) return false;
    if (!possible) return true;
    ++report.mask_connected;
    uint64_t genomes[component_limit]{};
    return assign(0, selected, genomes, edges);
  }

  bool select(size_t depth, size_t first, uint64_t components) noexcept {
    if (depth == minimum) return components != all_components || evaluate();
    const auto remaining = minimum - depth;
    if (remaining > groups.size() - first || (components | groups[first].suffix) != all_components)
      return true;
    for (size_t i = first; i <= groups.size() - remaining; ++i) {
      if (!work.take()) return false;
      if ((components | groups[i].suffix) != all_components) break;
      const auto added = components | groups[i].components;
      // A repeated or redundant mask could be removed from a minimum cover.
      if (added == components) continue;
      cover[depth] = i;
      if (!select(depth + 1, i + 1, added)) return false;
      if (feasible) break;
    }
    return true;
  }
};

} // namespace

bool prove_topology_connector_chart(const topology_connector_candidate* candidates, size_t count,
                                    uint64_t all_components, uint64_t minimum, memory_budget& memory,
                                    topology_bound_meter& work, topology_connector_chart_report& report,
                                    error& err) noexcept {
  report = {};
  const auto components = uint64_t(__builtin_popcountll(all_components));
  if (!count || !candidates || components < 2 || !minimum || minimum > components)
    return fail(err, errc::invalid_graph, 0, "invalid connector chart extent");
  const auto before = work.used;
  connector_chart chart{candidates, count, all_components, size_t(minimum), memory, work, report};
  const bool finished = chart.prepare(err) && chart.select(0, 0, 0) && work.take(0);
  report.work = work.used - before;
  if (!finished) return false;
  if (!report.mask_covers)
    return fail(err, errc::invalid_graph, 0, "connector cutoff does not attain the proved contact cover");
  report.complete = true;
  report.excluded = !chart.feasible;
  return true;
}

} // namespace matsen::topology_certify_detail
