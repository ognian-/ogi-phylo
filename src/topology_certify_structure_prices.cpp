#include "topology_certify_structure.hpp"

#include "topology_certify_block_count.hpp"
#include "topology_certify_block_splits.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen {
namespace topology_structure_detail {
namespace {

bool charge_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

bool ordered_set(buffer<uint64_t>& rows, topology_bound_meter& work, error& err) noexcept {
  const auto compare = [](void* context, uint64_t a, uint64_t b, int& cmp) noexcept {
    if (!static_cast<topology_bound_meter*>(context)->take()) return false;
    cmp = a < b ? -1 : int(a != b);
    return true;
  };
  if (!ogi::controlled_fallible_sort_u64(rows.data(), rows.size(), compare, &work, {&work, charge_swap}))
    return false;
  if (!work.take(rows.size())) return false;
  size_t used = 0;
  for (const auto row : rows)
    if (!used || rows[used - 1] != row) rows[used++] = row;
  return rows.resize(used, err);
}

uint64_t differing(uint64_t a, uint64_t b) noexcept {
  const auto bits = a ^ b;
  return (bits | (bits >> 1)) & UINT64_C(0x5555555555555555);
}

uint8_t distance(uint64_t a, uint64_t b) noexcept {
  return uint8_t(__builtin_popcountll(differing(a, b)));
}

bool contains(const uint64_t* cut, size_t rank) noexcept {
  return (cut[rank / 64] >> (rank % 64)) & 1;
}

struct profile { uint64_t mask[4]{}, score{}; };

bool tiny_floor(const buffer<uint64_t>& rows, size_t width, memory_budget& memory,
                topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  const auto count = rows.size();
  if (count < 2) {
    lower = 0;
    return true;
  }
  const auto full = (1u << count) - 1;
  const auto domain = width == 32 ? UINT64_MAX : (uint64_t{1} << (width * 2)) - 1;
  const auto sites = UINT64_C(0x5555555555555555) & domain;
  size_t offsets[33]{};
  buffer<profile> profiles{memory, true};
  lower = UINT64_MAX;
  // Up to five distinct terminal genomes. Each unordered first split
  // contributes the exact Fitch profiles of its two child subsets.
  for (unsigned subset = 1; subset <= full; ++subset) {
    if (!work.take()) return false;
    offsets[subset] = profiles.size();
    const auto first = subset & (~subset + 1);
    if (first == subset) {
      const auto row = rows[__builtin_ctz(subset)];
      const auto low = row & sites;
      const auto high = (row >> 1) & sites;
      const profile leaf{{sites ^ (low | high), low & ~high, high & ~low, low & high}, 0};
      if (!profiles.push(leaf, err)) return false;
      continue;
    }
    for (unsigned left = (subset - 1) & subset; left; left = (left - 1) & subset) {
      if (!work.take()) return false;
      if (!(left & first)) continue;
      const auto right = subset ^ left;
      for (size_t i = offsets[left]; i < offsets[left + 1]; ++i) {
        for (size_t j = offsets[right]; j < offsets[right + 1]; ++j) {
          if (!work.take()) return false;
          const auto& a = profiles[i];
          const auto& b = profiles[j];
          profile parent{};
          uint64_t shared = 0;
          for (size_t state = 0; state < 4; ++state) {
            parent.mask[state] = a.mask[state] & b.mask[state];
            shared |= parent.mask[state];
          }
          const auto missing = sites ^ shared;
          parent.score = a.score + b.score + uint64_t(__builtin_popcountll(missing));
          if (subset == full) {
            if (parent.score < lower) lower = parent.score;
          } else {
            for (size_t state = 0; state < 4; ++state)
              parent.mask[state] |= (a.mask[state] | b.mask[state]) & missing;
            if (!profiles.push(parent, err)) return false;
          }
        }
      }
    }
  }
  if (lower == UINT64_MAX)
    return fail(err, errc::invalid_graph, count, "empty exact projected profile");
  return true;
}

struct component_metric {
  struct shell { size_t component{}; uint8_t radius{}; };
  buffer<uint8_t> distances, radii;
  buffer<size_t> overlap, order, offsets, members;
  buffer<shell> retained;
  size_t count;
  uint64_t best{};

  component_metric(memory_budget& memory, size_t components) noexcept
      : distances{memory, true}, radii{memory, true}, overlap{memory, true}, order{memory, true},
        offsets{memory, true}, members{memory, true}, retained{memory, true}, count{components} {}

  uint8_t separation(size_t left, size_t right) const noexcept {
    return distances[left * count + right];
  }

  bool census(const topology_counted_block& counted, topology_bound_meter& work, error& err) noexcept {
    const auto rows = counted.rows.size();
    uint64_t entries{};
    if (!checked_mul(count, count, entries) || entries > SIZE_MAX)
      return fail(err, errc::resource_limit, count, "projected component distance matrix exceeds its extent");
    if (!work.take(entries) || !distances.resize(size_t(entries), err) ||
        !work.take(count) || !radii.resize(count, err) ||
        !work.take(count + 1) || !offsets.resize(count + 1, err) ||
        !work.take(rows) || !members.resize(rows, err)) return false;
    for (const auto component : counted.row_components) {
      if (!work.take()) return false;
      if (component >= count)
        return fail(err, errc::invalid_graph, component, "foreign projected component");
      ++offsets[component];
    }
    if (!work.take(count)) return false;
    for (size_t i = 1; i <= count; ++i) offsets[i] += offsets[i - 1];
    for (size_t i = rows; i; --i) {
      if (!work.take()) return false;
      members[--offsets[counted.row_components[i - 1]]] = i - 1;
    }
    for (auto& radius : radii) radius = 32;
    for (size_t a = 0; a < count; ++a) {
      for (size_t b = 0; b < a; ++b) {
        auto nearest = uint8_t(33);
        for (size_t i = offsets[a]; nearest > 2 && i < offsets[a + 1]; ++i) {
          for (size_t j = offsets[b]; j < offsets[b + 1]; ++j) {
            if (!work.take()) return false;
            const auto candidate = distance(counted.rows[members[i]], counted.rows[members[j]]);
            if (candidate < 2)
              return fail(err, errc::invalid_graph, members[i], "unit components contain adjacent projected rows");
            if (candidate < nearest) nearest = candidate;
            if (nearest == 2) break;
          }
        }
        distances[a*count+b] = distances[b*count+a] = nearest;
        const auto radius = uint8_t(nearest - 1);
        if (radius < radii[a]) radii[a] = radius;
        if (radius < radii[b]) radii[b] = radius;
      }
    }
    return true;
  }

  bool three(const topology_counted_block& counted, topology_bound_meter& work,
             uint64_t& lower) const noexcept {
    uint64_t pairs{}, triples{};
    if (!checked_mul(offsets[1], offsets[2] - offsets[1], pairs) ||
        !checked_mul(pairs, offsets[3] - offsets[2], triples) ||
        triples > 100'000 || triples > work.limit - work.used) return true;
    uint64_t cost = UINT64_MAX;
    for (size_t i = 0; i < 3; ++i) {
      const uint64_t candidate = uint64_t(separation(i, 0)) + separation(i, 1) + separation(i, 2);
      if (candidate < cost) cost = candidate;
    }
    for (size_t i = 0; i < offsets[1]; ++i) {
      const auto a = counted.rows[members[i]];
      for (size_t j = offsets[1]; j < offsets[2]; ++j) {
        const auto b = counted.rows[members[j]];
        const auto ab = differing(a, b);
        for (size_t k = offsets[2]; k < offsets[3]; ++k) {
          if (!work.take()) return false;
          const auto c = counted.rows[members[k]];
          const auto ac = differing(a, c);
          const auto bc = differing(b, c);
          const auto candidate = uint64_t(__builtin_popcountll(ab | ac | bc) +
                                           __builtin_popcountll(ab & ac & bc));
          if (candidate < cost) cost = candidate;
        }
      }
    }
    lower = uint64_t(counted.rows.size()) - 3 + cost;
    return true;
  }

  // Each earlier ball reserves as many distinct unseen vertices as its
  // radius. A later radius is kept strictly away from that ball.
  bool pack(size_t first, topology_bound_meter& work) noexcept {
    size_t kept = 0;
    uint64_t sum = 0;
    for (size_t i = 0; i <= count; ++i) {
      if (!work.take()) return false;
      const auto at = i ? size_t(order[i - 1]) : first;
      if (at == count || (i && at == first)) continue;
      auto radius = radii[at];
      for (size_t j = 0; j < kept && radius; ++j) {
        if (!work.take()) return false;
        const auto& earlier = retained[j];
        const auto gap = int(separation(at, earlier.component)) - earlier.radius - 1;
        if (gap < radius) radius = gap > 0 ? uint8_t(gap) : 0;
      }
      if (radius) {
        retained[kept++] = {at, radius};
        sum += radius;
      }
    }
    if (sum > best) best = sum;
    return true;
  }

  bool set_order(unsigned mode, topology_bound_meter& work) noexcept {
    for (size_t i = 0; i < count; ++i) {
      if (!work.take()) return false;
      size_t position = i;
      const auto before = [&](size_t j) noexcept {
        if (mode >= 2 && overlap[i] != overlap[j]) return overlap[i] < overlap[j];
        if (radii[i] != radii[j]) return (mode == 0 || mode == 2) ? radii[i] > radii[j] : radii[i] < radii[j];
        return mode == 1 || mode == 3;
      };
      while (position && before(order[position - 1])) {
        if (!work.take()) return false;
        order[position] = order[position - 1];
        --position;
      }
      order[position] = i;
    }
    return true;
  }

  bool shells(topology_bound_meter& work, error& err) noexcept {
    if (!work.take(count) || !overlap.resize(count, err) ||
        !order.resize(count, err) || !retained.resize(count, err)) return false;
    if (!work.take(count * count)) return false;
    for (size_t i = 0; i < count; ++i)
      for (size_t j = 0; j < count; ++j)
        overlap[i] += i != j && separation(i, j) <= radii[i] + radii[j];
    for (unsigned mode = 0; mode < 4; ++mode)
      if (!set_order(mode, work) || !pack(count, work)) return false;
    if (count <= 32) {
      if (!set_order(0, work)) return false;
      for (size_t first = 0; first < count; ++first)
        if (!pack(first, work)) return false;
    }
    return true;
  }
};

bool packed_floor(buffer<uint64_t>& rows, size_t width, memory_budget& memory,
                  topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  lower = 0;
  if (!ordered_set(rows, work, err)) return false;
  if (rows.size() < 2) return true;
  lower = rows.size() - 1;
  topology_counted_block counted{memory};
  const bool complete = count_topology_packed_rows(rows.data(), rows.size(), width, memory, work, counted, err);
  if (counted.lower > lower) lower = counted.lower;
  if (!complete) return false;
  uint64_t metric{};
  if (!metric_floor(counted, width, memory, work, metric, err)) return false;
  if (metric > lower) lower = metric;
  return true;
}

bool raise_case_floor(uint64_t floor, uint64_t separate, uint64_t& lower, error& err) noexcept {
  uint64_t scoped{};
  if (!checked_add(floor, separate, scoped))
    return fail(err, errc::overflow, 0, "split case floor overflows");
  if (scoped > lower) lower = scoped;
  return true;
}

bool binary_debit(topology_bound_input input, const topology_projected_block& block, const uint64_t* cut,
                  size_t cardinality, bool present, topology_bound_meter& work,
                  uint64_t& drop, uint64_t& debit) noexcept {
  drop = debit = 0;
  for (size_t i = 0; i < block.count; ++i) {
    const auto& column = input.columns[block.sites[i] - 1];
    if (!work.take()) return false;
    if (present ? column.size < 2 || column.size >= input.leaves : column.size != cardinality) continue;
    if (!work.take(column.size)) return false;
    const auto alternate = column.deviations[0].mask;
    bool binary = true;
    size_t common = 0;
    for (size_t j = 0; j < column.size; ++j) {
      binary &= column.deviations[j].mask == alternate;
      common += contains(cut, column.deviations[j].leaf);
    }
    const bool removed = present ? common && common < cardinality && common < column.size
                                 : common == cardinality && common == column.size;
    if (binary && removed) {
      drop |= uint64_t{3} << (2 * i);
      debit += 2;
    }
  }
  return true;
}

} // namespace

bool valid_cut(const uint64_t* mask, size_t named, topology_bound_meter& work,
               size_t& cardinality, error& err) noexcept {
  if (!mask || named < 3 || named == SIZE_MAX)
    return fail(err, errc::invalid_graph, named, "missing or invalid named split");
  const auto words = named / 64 + 1;
  const auto allowed_last = (uint64_t{1} << (named % 64)) - 1;
  if (mask[words - 1] & ~allowed_last)
    return fail(err, errc::invalid_graph, named, "split includes the reference or an out-of-domain rank");
  if (!work.take(words)) return false;
  cardinality = 0;
  for (size_t i = 0; i < words; ++i) cardinality += size_t(__builtin_popcountll(mask[i]));
  if (cardinality < 2 || cardinality >= named)
    return fail(err, errc::invalid_graph, cardinality, "split is trivial on its named domain");
  return true;
}

bool cuts_cross(const uint64_t* a, const uint64_t* b, size_t words,
                topology_bound_meter& work, bool& crossing) noexcept {
  bool common = false, first = false, second = false;
  crossing = false;
  for (size_t i = 0; i < words; ++i) {
    if (!work.take()) return false;
    common |= (a[i] & b[i]) != 0;
    first |= (a[i] & ~b[i]) != 0;
    second |= (~a[i] & b[i]) != 0;
    if (common && first && second) {
      crossing = true;
      return true;
    }
  }
  return true;
}

bool metric_floor(const topology_counted_block& counted, size_t width, memory_budget& memory,
                  topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  lower = counted.rows.size() ? counted.rows.size() - 1 : 0;
  if (counted.rows.size() <= 5) return tiny_floor(counted.rows, width, memory, work, lower, err);
  const auto count = counted.components;
  if (count <= 1) return true;
  component_metric metric{memory, size_t(count)};
  if (!metric.census(counted, work, err)) return false;
  if (count == 2) {
    lower = uint64_t(counted.rows.size()) - 2 + metric.separation(0, 1);
    return true;
  }
  if (count == 3) {
    if (!metric.three(counted, work, lower)) return false;
    if (lower > counted.rows.size() - 1) return true;
  }
  if (!metric.shells(work, err)) return false;
  const auto shells = uint64_t(counted.rows.size()) - 1 + metric.best;
  if (shells > lower) lower = shells;
  return true;
}

bool project_cut(topology_bound_input input, const topology_structure_block& checked,
                 topology_projected_observations projection, const uint64_t* cut,
                 bool present, bool mandatory_bridge, memory_budget& memory,
                 topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  size_t cardinality{};
  if (!valid_cut(cut, size_t(input.leaves), work, cardinality, err)) return false;
  const auto& block = checked.block;
  if (!projection.distinct || projection.names != input.leaves + 1 ||
      !projection.rows || !projection.names_to_row)
    return fail(err, errc::invalid_graph, projection.names, "invalid named projection in split case");
  lower = checked.lower;
  if (mandatory_bridge && !checked_add(lower, 1, lower))
    return fail(err, errc::overflow, 0, "mandatory split debit overflows");
  uint64_t drop{}, paid{};
  if (!binary_debit(input, block, cut, cardinality, present, work, drop, paid)) return false;
  if (!present && !drop) return true;
  buffer<uint64_t> all{memory, true}, a{memory, true}, b{memory, true};
  buffer<uint8_t> sides{memory, true};
  if (present) {
    if (!work.take(projection.distinct) || !sides.resize(projection.distinct, err) ||
        !a.reserve(projection.distinct, err) || !b.reserve(projection.distinct, err)) return false;
    if (!work.take(projection.names)) return false;
    for (size_t name = 0; name < projection.names; ++name) {
      const auto row = projection.names_to_row[name];
      if (row >= projection.distinct)
        return fail(err, errc::invalid_graph, name, "foreign projected rank in split case");
      sides[row] |= contains(cut, name) ? uint8_t{1} : uint8_t{2};
    }
  }
  if (drop && !all.reserve(projection.distinct, err)) return false;
  uint64_t repeated = 0;
  for (size_t i = 0; i < projection.distinct; ++i) {
    if (!work.take()) return false;
    const auto row = projection.rows[i];
    if (drop && !all.push(row & ~drop, err)) return false;
    if (!present) continue;
    repeated += sides[i] == 3;
    if ((sides[i] & 1) && !a.push(row, err)) return false;
    if ((sides[i] & 2) && !b.push(row, err)) return false;
  }
  if (repeated > 1) {
    uint64_t bound{};
    if (!checked_add(checked.lower, repeated - 1, bound))
      return fail(err, errc::overflow, 0, "repeated projected genotype debit overflows");
    if (bound > lower) lower = bound;
  }
  if (present && drop) {
    // The full original-coordinate cells and the binary-residual cells
    // are alternative proofs. Some binary conflicts can erase useful
    // within-cell distinctions when removed.
    uint64_t full_left{}, full_right{}, total{};
    const bool left = packed_floor(a, block.count, memory, work, full_left, err);
    if (full_left > lower) lower = full_left;
    if (!left) return false;
    const bool right = packed_floor(b, block.count, memory, work, full_right, err);
    if (!checked_add(full_left, full_right, total))
      return fail(err, errc::overflow, 0, "full original split case overflows");
    if (total > lower) lower = total;
    if (!right || !work.take(a.size()) || !work.take(b.size())) return false;
    for (auto& row : a) row &= ~drop;
    for (auto& row : b) row &= ~drop;
  }
  uint64_t all_floor{}, a_floor{}, b_floor{};
  if (drop) {
    const bool complete = packed_floor(all, block.count, memory, work, all_floor, err);
    if (!raise_case_floor(all_floor, paid, lower, err) || !complete) return false;
  }
  if (!present) return true;
  const bool left = packed_floor(a, block.count, memory, work, a_floor, err);
  if (!raise_case_floor(a_floor, paid, lower, err) || !left) return false;
  const bool right = packed_floor(b, block.count, memory, work, b_floor, err);
  uint64_t sides_floor{};
  if (!checked_add(a_floor, b_floor, sides_floor))
    return fail(err, errc::overflow, 0, "disjoint projected split floors overflow");
  if (!raise_case_floor(sides_floor, paid, lower, err) || !right) return false;
  {
    auto distance_min = uint8_t(33);
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
      if (!work.take()) return false;
      if (a[i] == b[j]) {
        distance_min = 0;
        break;
      }
      if (a[i] < b[j]) ++i;
      else ++j;
    }
    if (distance_min) {
      for (auto x : a) {
        for (auto y : b) {
          if (!work.take()) return false;
          const auto trial = distance(x, y);
          if (trial < distance_min) distance_min = trial;
          if (distance_min == 1) break;
        }
        if (distance_min == 1) break;
      }
    }
    uint64_t cross_distinct{}, cross_floor{};
    if (!checked_add(a.size() - 1, b.size() - 1, cross_distinct) ||
        !checked_add(cross_distinct, distance_min, cross_floor))
      return fail(err, errc::overflow, 0, "projected cut-distance floor overflows");
    if (cross_floor > sides_floor) sides_floor = cross_floor;
  }
  return raise_case_floor(sides_floor, paid, lower, err);
}

} // namespace topology_structure_detail

bool price_topology_structure_cut(topology_bound_input input, const topology_structure_block& block,
                                  const uint64_t* cut, bool present, memory_budget& memory,
                                  topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  using namespace topology_structure_detail;
  size_t cardinality{};
  if (input.leaves >= SIZE_MAX)
    return fail(err, errc::invalid_graph, input.leaves, "named split domain is unrepresentable");
  if (!valid_cut(cut, size_t(input.leaves), work, cardinality, err)) return false;
  topology_counted_block counted{memory};
  if (!count_topology_block(input, block.block.sites, block.block.count, memory, work, counted, err))
    return false;
  topology_block_split_index mandatory{memory};
  if (counted.components == 1 && block.lower == counted.rows.size() - 1 &&
      !append_topology_block_splits(0, block.block.count, counted, size_t(input.leaves),
                                    mandatory, memory, work, err)) return false;
  bool loses_bridge = false;
  const auto words = input.leaves / 64 + 1;
  for (const auto& bridge : mandatory.splits) {
    const auto* side = mandatory.masks.data() + bridge.side_offset;
    if (present) {
      if (!cuts_cross(side, cut, words, work, loses_bridge)) return false;
    } else {
      if (!work.take(words)) return false;
      loses_bridge = true;
      for (size_t i = 0; i < words; ++i) loses_bridge &= side[i] == cut[i];
    }
    if (loses_bridge) break;
  }
  const topology_projected_observations projection{counted.rows.data(), counted.names_to_row.data(),
                                                  counted.rows.size(), counted.names_to_row.size()};
  return project_cut(input, block, projection, cut, present, loses_bridge, memory, work, lower, err);
}

} // namespace matsen
