#include "topology_certify_complement.hpp"
#include "topology_certify_conflict.hpp"

namespace matsen::topology_certify_detail {
namespace {

template<class Visit>
bool neighbors(const conflict_basis& basis, size_t vertex, topology_bound_meter& work, const Visit& visit) noexcept {
  const auto words = basis.graph_words;
  if (!words) return true;
  if (!work.take(words)) return false;
  const auto* row = basis.conflicts.data() + vertex * words;
  for (size_t w = 0; w < words; ++w) {
    auto members = row[w];
    while (members) {
      if (!work.take() || !visit(w * 64 + size_t(__builtin_ctzll(members)))) return false;
      members &= members - 1;
    }
  }
  return true;
}

bool collect(const conflict_basis& basis, size_t root, const uint64_t* weights, buffer<uint8_t>& seen,
             buffer<size_t>& members, topology_bound_meter& work, error& err) noexcept {
  members.clear();
  if (!members.push(root, err)) return false;
  seen[root] = 1;
  for (size_t i = 0; i < members.size(); ++i) {
    if (!work.take() || !neighbors(basis, members[i], work, [&](size_t other) noexcept {
          if (seen[other] || (weights && !weights[other])) return true;
          seen[other] = 1;
          return members.push(other, err);
        })) return false;
  }
  return true;
}

bool peel_leaves(const conflict_basis& basis, buffer<uint64_t>& weights, uint64_t& cover,
                 memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  const auto count = basis.groups.size();
  buffer<size_t> degree{memory, true}, ready{memory, true};
  if (!work.take(count) || !degree.resize(count, err) || !ready.reserve(count, err)) return false;
  for (size_t vertex = 0; vertex < count; ++vertex) {
    if (!neighbors(basis, vertex, work, [&](size_t) noexcept { ++degree[vertex]; return true; })) return false;
    if (degree[vertex] <= 1 && !ready.push(vertex, err)) return false;
  }
  const auto retire = [&](size_t vertex) noexcept {
    weights[vertex] = 0;
    return neighbors(basis, vertex, work, [&](size_t other) noexcept {
      if (!weights[other]) return true;
      return --degree[other] != 1 || ready.push(other, err);
    });
  };
  for (size_t head = 0; head < ready.size(); ++head) {
    if (!work.take()) return false;
    const auto vertex = ready[head];
    if (!weights[vertex]) continue;
    if (!degree[vertex]) {
      weights[vertex] = 0;
      continue;
    }
    size_t other = count;
    if (!neighbors(basis, vertex, work, [&](size_t candidate) noexcept {
          if (weights[candidate]) other = candidate;
          return true;
        })) return false;
    if (other == count || degree[vertex] != 1)
      return fail(err, errc::invalid_graph, vertex, "complement cover leaf has inconsistent degree");
    // Any cover pays one endpoint of the leaf edge. The neighbor can pay
    // the rest with its weight discounted by this debit.
    const auto paid = weights[vertex] < weights[other] ? weights[vertex] : weights[other];
    if (!checked_add(cover, paid, cover)) return fail(err, errc::overflow, vertex, "complement cover overflows");
    weights[other] -= paid;
    if (!retire(vertex) || (!weights[other] && !retire(other))) return false;
  }
  return true;
}

bool residual_component(const conflict_basis& basis, const buffer<size_t>& members, const buffer<uint64_t>& weights,
                        buffer<size_t>& local, memory_budget& memory, topology_bound_meter& work,
                        uint64_t& cover, error& err) noexcept {
  conflict_basis compact{memory};
  const auto count = members.size();
  const auto words = count / 64 + size_t(count % 64 != 0);
  uint64_t cells{};
  if (!checked_mul(count, words, cells) || cells > SIZE_MAX / sizeof(uint64_t))
    return fail(err, errc::overflow, count, "complement cover component extent overflows");
  if (!work.take(cells) || !work.take(count) || !compact.groups.resize(count, err) ||
      !compact.capacities.resize(count, err) || !compact.conflicts.resize(size_t(cells), err)) return false;
  compact.leaves = basis.leaves;
  compact.state_words = basis.state_words;
  compact.graph_words = words;
  compact.groups_complete = compact.graph_complete = true;
  for (size_t i = 0; i < count; ++i) local[members[i]] = i;
  for (size_t i = 0; i < count; ++i) {
    const auto global = members[i];
    compact.groups[i] = basis.groups[global];
    compact.capacities[i] = weights[global];
    if (!neighbors(basis, global, work, [&](size_t other) noexcept {
          if (!weights[other]) return true;
          const auto j = local[other];
          compact.conflicts[i * words + j / 64] |= uint64_t{1} << (j % 64);
          compact.conflict_edges += i < j;
          return true;
        })) return false;
  }
  cover_result result{};
  if (!weighted_cover(compact, compact.capacities.data(), memory, work, result, err)) return false;
  if (!result.complete) return fail(err, errc::invalid_graph, count, "complement residual cover did not complete");
  return checked_add(cover, result.lower, cover) || fail(err, errc::overflow, count, "complement cover overflows");
}

bool exact_cover(const conflict_basis& basis, memory_budget& memory, topology_bound_meter& work,
                 uint64_t& cover, error& err) noexcept {
  if (!basis.conflict_edges) return true;
  const auto count = basis.groups.size();
  buffer<uint64_t> weights{memory, true};
  buffer<uint8_t> seen{memory, true};
  buffer<size_t> members{memory, true}, local{memory, true};
  if (!work.take(count) || !weights.resize(count, err) || !seen.resize(count, err) ||
      !local.resize(count, err) || !members.reserve(count, err)) return false;
  for (size_t i = 0; i < count; ++i) weights[i] = basis.capacities[i];
  if (!peel_leaves(basis, weights, cover, memory, work, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    if (weights[i] && !seen[i] &&
        (!collect(basis, i, weights.data(), seen, members, work, err) ||
         !residual_component(basis, members, weights, local, memory, work, cover, err))) return false;
  }
  return true;
}

bool small_cover(const conflict_basis& basis, const buffer<size_t>& members, uint64_t& cover,
                 topology_bound_meter& work) noexcept {
  constexpr auto capacity = topology_complement_component::capacity;
  unsigned adjacency[capacity]{};
  for (size_t i = 0; i < members.size(); ++i) {
    for (size_t j = i + 1; j < members.size(); ++j) {
      if (!work.take()) return false;
      const auto a = members[i], b = members[j];
      const auto word = basis.conflicts[a * basis.graph_words + b / 64];
      if (word & (uint64_t{1} << (b % 64))) adjacency[i] |= 1u << j;
    }
  }
  cover = capacity;
  for (unsigned selected = 0; selected < (1u << members.size()); ++selected) {
    if (!work.take(members.size())) return false;
    uint64_t cost{};
    bool covers = true;
    for (size_t i = 0; i < members.size(); ++i) {
      if (selected & (1u << i)) cost += basis.capacities[members[i]];
      else if (adjacency[i] & ~selected) covers = false;
    }
    if (covers && cost < cover) cover = cost;
  }
  return true;
}

constexpr auto projection_width = topology_complement_component::capacity;
constexpr auto alphabet_size = size_t{1} << (2 * projection_width);

struct projected_row {
  size_t component{}, last_shell{}, shell_count{};
  bool observed{};
};

class projection {
  const conflict_basis& basis_;
  buffer<uint64_t> intersections_;
  buffer<projected_row> rows_;
  buffer<size_t> pending_;
  const topology_bound_detail::partition* columns_[projection_width]{};

  bool observe(size_t count, size_t coordinate, size_t genome, const uint64_t* parent, uint64_t* scratch,
               topology_bound_meter& work, uint64_t& genotypes) noexcept {
    const auto words = basis_.state_words;
    const auto& column = *columns_[coordinate];
    for (unsigned allele = 0; allele < column.count; ++allele) {
      const auto* states = column.states + size_t(allele) * words;
      const auto key = genome | (size_t(allele) << (2 * coordinate));
      if (!parent) {
        if (!observe(count, coordinate + 1, key, states, scratch, work, genotypes)) return false;
      } else if (coordinate + 1 == count) {
        for (size_t w = 0; w < words; ++w) {
          if (!work.take()) return false;
          if (parent[w] & states[w]) {
            rows_[key].observed = true;
            ++genotypes;
            break;
          }
        }
      } else {
        if (!work.take(words)) return false;
        uint64_t nonempty{};
        for (size_t w = 0; w < words; ++w) {
          scratch[w] = parent[w] & states[w];
          nonempty |= scratch[w];
        }
        if (nonempty && !observe(count, coordinate + 1, key, scratch, scratch + words, work, genotypes)) return false;
      }
    }
    return true;
  }

  bool classify_components(topology_complement_component& result, topology_bound_meter& work, error& err) noexcept {
    for (size_t i = 0; i < rows_.size(); ++i) {
      if (!work.take()) return false;
      if (!rows_[i].observed || rows_[i].component) continue;
      const auto component = ++result.hamming_components;
      rows_[i].component = component;
      pending_.clear();
      if (!pending_.push(i, err)) return false;
      for (size_t p = 0; p < pending_.size(); ++p) {
        const auto genome = pending_[p];
        if (!work.take(3 * result.count)) return false;
        for (size_t coordinate = 0; coordinate < result.count; ++coordinate) {
          for (size_t change = 1; change != 4; ++change) {
            const auto key = genome ^ (change << (2 * coordinate));
            auto& candidate = rows_[key];
            if (candidate.observed && !candidate.component) {
              candidate.component = component;
              if (!pending_.push(key, err)) return false;
            } else if (!candidate.observed && candidate.last_shell != component) {
              candidate.last_shell = component;
              ++candidate.shell_count;
            }
          }
        }
      }
    }
    if (result.hamming_components > 1) {
      if (!work.take(rows_.size())) return false;
      for (const auto& row : rows_) result.one_connector |= row.shell_count == result.hamming_components;
    }
    // Any unit-edge realization for n observed genotypes needs at least
    // n-1 transitions. A single unseen genotype must reach every observed
    // component directly, even if an assigned genotype occurs repeatedly.
    const unsigned extra = result.hamming_components == 1 ? 0 : result.one_connector ? 1 : 2;
    result.connector_floor = result.genotypes - 1 + extra;
    return true;
  }

 public:
  projection(const conflict_basis& basis, memory_budget& memory) noexcept
      : basis_{basis}, intersections_{memory, true}, rows_{memory, true}, pending_{memory, true} {}

  bool evaluate(topology_complement_component& result, topology_bound_meter& work, error& err) noexcept {
    uint64_t scratch{};
    if (!checked_mul(result.count - 2, basis_.state_words, scratch) || scratch > SIZE_MAX / sizeof(uint64_t))
      return fail(err, errc::overflow, result.count, "complement projection scratch extent overflows");
    const auto extent = size_t{1} << (2 * result.count);
    rows_.clear();
    if (!work.take(scratch) || !work.take(extent) || !intersections_.resize(size_t(scratch), err) ||
        !rows_.resize(extent, err) || !pending_.reserve(extent, err)) return false;
    for (size_t i = 0; i < result.count; ++i) {
      columns_[i] = &basis_.groups[basis_.site_group[result.sites[i] - 1]];
      result.singleton_floor += columns_[i]->count - 1;
    }
    if (!observe(result.count, 0, 0, nullptr, intersections_.data(), work, result.genotypes)) return false;
    if (!result.genotypes) return fail(err, errc::invalid_graph, result.count, "complement projection has no observations");
    return classify_components(result, work, err);
  }
};

struct site_menu { uint64_t sites[projection_width]{}; size_t count{}; };

bool refine_components(const conflict_basis& basis, buffer<topology_complement_component>& rows,
                       topology_complement_report& result, memory_budget& memory, topology_bound_meter& work,
                       error& err) noexcept {
  const auto count = basis.groups.size();
  buffer<site_menu> menu{memory, true};
  buffer<uint8_t> seen{memory, true};
  buffer<size_t> members{memory, true};
  if (!work.take(count) || !menu.resize(count, err) || !seen.resize(count, err) || !members.reserve(count, err))
    return false;
  for (size_t i = 0; i < basis.site_group.size(); ++i) {
    if (!work.take()) return false;
    const auto group = basis.site_group[i];
    if (group == UINT64_MAX || basis.capacities[group] > projection_width) continue;
    auto& local = menu[group];
    local.sites[local.count++] = i + 1;
  }
  projection project{basis, memory};
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    if (seen[i]) continue;
    if (!collect(basis, i, nullptr, seen, members, work, err)) return false;
    ++result.components;
    topology_complement_component row{};
    size_t width{};
    for (const auto vertex : members) {
      const auto columns = basis.capacities[vertex];
      if (columns > projection_width - width) {
        width = projection_width + 1;
        break;
      }
      width += size_t(columns);
    }
    if (width < 2 || width > projection_width) continue;
    if (!work.take(width)) return false;
    for (const auto vertex : members) {
      const auto& local = menu[vertex];
      for (size_t j = 0; j < local.count; ++j) {
        const auto site = local.sites[j];
        size_t at = row.count++;
        while (at && row.sites[at - 1] > site) {
          row.sites[at] = row.sites[at - 1];
          --at;
        }
        row.sites[at] = site;
      }
    }
    if (row.count != width)
      return fail(err, errc::invalid_graph, i, "complement component original coordinate ownership differs");
    if (!small_cover(basis, members, row.local_cover, work) || !project.evaluate(row, work, err)) return false;
    ++result.checked_projections;
    const auto paid = row.singleton_floor + row.local_cover;
    if (row.connector_floor <= paid) continue;
    row.surplus = row.connector_floor - paid;
    if (!rows.push(row, err)) return false;
    if (!checked_add(result.surplus, row.surplus, result.surplus))
      return fail(err, errc::overflow, i, "complement connector surplus overflows");
  }
  return true;
}

} // namespace

bool prove_topology_complement_components(topology_bound_input input, const uint8_t* included, memory_budget& memory,
                                          topology_bound_meter& work, buffer<topology_complement_component>& rows,
                                          topology_complement_report& result, error& err) noexcept {
  result = {};
  rows.clear();
  conflict_basis basis{memory};
  if (!build_conflicts(input, included, basis, memory, work, err)) return false;
  result.singleton_floor = basis.distinct_floor;
  result.groups = basis.groups.size();
  result.conflict_edges = basis.conflict_edges;
  if (!exact_cover(basis, memory, work, result.cover_floor, err) ||
      !refine_components(basis, rows, result, memory, work, err)) return false;
  if (!checked_add(result.singleton_floor, result.cover_floor, result.lower) ||
      !checked_add(result.lower, result.surplus, result.lower))
    return fail(err, errc::overflow, 0, "complement component lower bound overflows");
  result.complete = true;
  return true;
}

} // namespace matsen::topology_certify_detail
