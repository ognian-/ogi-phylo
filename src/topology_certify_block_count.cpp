#include "topology_certify_block_count.hpp"
#include "topology_certify_edit_count.hpp"
#include "topology_certify_network_catalog.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen {
namespace {

using topology_certify_detail::topology_connector_candidate;
constexpr uint64_t no_component = UINT64_MAX;

bool concrete(uint8_t mask) noexcept {
  return mask && mask <= 8 && !(mask & (mask - 1));
}

uint64_t base(uint8_t mask) noexcept {
  return uint64_t(__builtin_ctz(unsigned(mask)));
}

bool charge_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

bool pack_rows(topology_bound_input input, const uint64_t* sites, size_t count,
               topology_bound_meter& work, buffer<uint64_t>& packed, error& err) noexcept {
  if (!input.leaves || input.leaves >= SIZE_MAX || count > topology_block_sites_max ||
      (count && (!sites || !input.columns)))
    return fail(err, errc::invalid_graph, 0, "invalid topology block projection extent");
  uint64_t reference = 0;
  for (size_t position = 0; position < count; ++position) {
    if (!work.take(position + 1)) return false;
    const auto site = sites[position];
    if (!site || site > input.sites)
      return fail(err, errc::invalid_graph, site, "topology block coordinate is outside the reference");
    for (size_t before = 0; before < position; ++before)
      if (sites[before] == site)
        return fail(err, errc::invalid_graph, site, "topology block coordinate is repeated");
    const auto& column = input.columns[site - 1];
    if (!concrete(column.reference_mask) || (column.size && !column.deviations) || column.size > input.leaves)
      return fail(err, errc::invalid_graph, site, "invalid topology block column");
    reference |= base(column.reference_mask) << (2 * position);
  }
  const auto terminals = size_t(input.leaves) + 1;
  if (!work.take(terminals) || !packed.resize(terminals, err)) return false;
  if (!work.take(terminals)) return false;
  for (auto& row : packed) row = reference;
  for (size_t position = 0; position < count; ++position) {
    const auto site = sites[position];
    const auto& column = input.columns[site - 1];
    const auto shift = position * 2;
    const auto keep = ~(uint64_t{3} << shift);
    uint64_t last = 0;
    for (size_t i = 0; i < column.size; ++i) {
      if (!work.take()) return false;
      const auto& deviation = column.deviations[i];
      if (deviation.leaf >= input.leaves || (i && deviation.leaf <= last) ||
          !concrete(deviation.mask) || deviation.mask == column.reference_mask)
        return fail(err, errc::invalid_graph, site, "invalid topology block allele deviation");
      auto& row = packed[size_t(deviation.leaf)];
      row = (row & keep) | (base(deviation.mask) << shift);
      last = deviation.leaf;
    }
  }
  return true;
}

bool locate(const buffer<uint64_t>& rows, uint64_t key, topology_bound_meter& work,
            size_t& found) noexcept {
  size_t lo = 0, hi = rows.size();
  while (lo < hi) {
    if (!work.take()) return false;
    const auto mid = lo + (hi - lo) / 2;
    if (rows[mid] < key) lo = mid + 1;
    else hi = mid;
  }
  found = lo < rows.size() && rows[lo] == key ? lo : rows.size();
  return true;
}

template<class Visit>
bool for_unit_neighbors(uint64_t row, size_t sites, topology_bound_meter& work, Visit visit) noexcept {
  for (size_t site = 0; site < sites; ++site) {
    for (uint64_t flip = 1; flip <= 3; ++flip) {
      if (!work.take()) return false;
      if (!visit(row ^ (flip << (2 * site)))) return false;
    }
  }
  return true;
}

bool census(size_t sites, memory_budget& memory, topology_bound_meter& work,
            topology_counted_block& out, error& err) noexcept {
  buffer<uint64_t> memberships{memory}, queue{memory, true};
  const auto rows = out.rows.size();
  if (!work.take(rows) || !memberships.resize(rows, err) || !queue.reserve(rows, err)) return false;
  if (!work.take(rows)) return false;
  for (auto& entry : memberships) entry = no_component;
  uint64_t components = 0, boundary = 0;
  for (size_t seed = 0; seed < rows; ++seed) {
    if (!work.take()) return false;
    if (memberships[seed] != no_component) continue;
    queue.clear();
    if (!queue.push(seed, err)) return false;
    memberships[seed] = components;
    for (size_t at = 0; at < queue.size(); ++at) {
      if (!work.take()) return false;
      if (!for_unit_neighbors(out.rows[size_t(queue[at])], sites, work, [&](uint64_t neighbor) noexcept {
            size_t rank{};
            if (!locate(out.rows, neighbor, work, rank)) return false;
            if (rank == rows) {
              if (!checked_add(boundary, 1, boundary))
                return fail(err, errc::overflow, 0, "topology block boundary census overflows");
              return true;
            }
            if (memberships[rank] != no_component) return true;
            if (!work.take() || !queue.push(rank, err)) return false;
            memberships[rank] = components;
            return true;
          })) return false;
    }
    ++components;
  }
  out.row_components = static_cast<buffer<uint64_t>&&>(memberships);
  out.components = components;
  out.boundary_incidences = boundary;
  return true;
}

struct contact_incidence { uint64_t genome{}, component{}; };

// Neighbors discovered more than once still contribute one contact to each
// component. The sorting key works even when there are more than 64 IDs.
bool contact_census(const topology_counted_block& block, size_t sites, memory_budget& memory,
                    topology_bound_meter& work, buffer<topology_connector_candidate>* catalog,
                    buffer<uint8_t>* masks, uint64_t& widest, error& err) noexcept {
  const auto count = block.rows.size();
  if (!count || sites > topology_block_sites_max || !block.components ||
      block.components > count || block.row_components.size() != count ||
      ((catalog || masks) && block.components > 64))
    return fail(err, errc::invalid_graph, 0, "invalid observed topology block components");
  buffer<contact_incidence> incidences{memory, true};
  if (block.boundary_incidences > SIZE_MAX)
    return fail(err, errc::overflow, 0, "topology block boundary incidence extent overflows");
  if (!incidences.reserve(size_t(block.boundary_incidences), err)) return false;
  for (size_t row = 0; row < count; ++row) {
    if (!work.take()) return false;
    const auto genome = block.rows[row];
    const auto component = block.row_components[row];
    if ((row && block.rows[row - 1] >= genome) || component >= block.components ||
        (sites < topology_block_sites_max && (genome >> (sites * 2))))
      return fail(err, errc::invalid_graph, row, "invalid packed topology block row");
    if (!for_unit_neighbors(genome, sites, work, [&](uint64_t neighbor) noexcept {
          size_t rank{};
          if (!locate(block.rows, neighbor, work, rank)) return false;
          return rank != count || (work.take() && incidences.push({neighbor, component}, err));
        })) return false;
  }
  if (incidences.size() != block.boundary_incidences)
    return fail(err, errc::invalid_graph, incidences.size(), "topology block boundary count does not replay");

  buffer<uint64_t> order{memory, true};
  if (!work.take(incidences.size()) || !order.resize(incidences.size(), err)) return false;
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  struct incidence_sort {
    const buffer<contact_incidence>& entries;
    topology_bound_meter& work;
  } sorted{incidences, work};
  const auto by_genome = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
    auto& context = *static_cast<incidence_sort*>(raw);
    if (!context.work.take()) return false;
    const auto& left = context.entries[size_t(a)];
    const auto& right = context.entries[size_t(b)];
    if (left.genome != right.genome) cmp = left.genome < right.genome ? -1 : 1;
    else cmp = left.component < right.component ? -1 : int(left.component != right.component);
    return true;
  };
  if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), by_genome, &sorted,
                                         {&work, charge_swap})) return false;
  size_t i = 0;
  while (i < order.size()) {
    const auto genome = incidences[size_t(order[i])].genome;
    uint64_t previous = no_component, touched = 0, mask = 0;
    do {
      if (!work.take()) return false;
      const auto component = incidences[size_t(order[i++])].component;
      if (component == previous) continue;
      previous = component;
      ++touched;
      if (catalog || masks) mask |= uint64_t{1} << component;
    } while (i < order.size() && incidences[size_t(order[i])].genome == genome);
    if (touched > widest) widest = touched;
    if (masks) (*masks)[size_t(mask)] = 1;
    if (catalog && (!work.take() || !catalog->push({genome, mask}, err))) return false;
  }
  if (block.components > 1 && (!widest || widest > sites))
    return fail(err, errc::invalid_graph, widest, "topology block has invalid boundary coverage");
  return true;
}

bool seal_connectors(topology_counted_block& out, uint64_t paid, bool exact, error& err) noexcept {
  uint64_t lower{};
  if (!checked_add(out.rows.size() - 1, paid, lower))
    return fail(err, errc::overflow, 0, "topology block connector floor overflows");
  out.connectors = paid;
  out.lower = lower < out.connectivity_floor ? out.connectivity_floor : lower;
  out.cover_exact = exact;
  return true;
}

constexpr size_t exact_components = 16;

// Althaus and Naujoks, Lemmas 6.2 and 6.3. In three columns two
// words are within distance two iff they share at least one letter.
// One representative per unit component projects injectively onto
// any two columns, so at most 16 bits are needed even with all 64 words.
bool three_site_floor(topology_counted_block& out, topology_bound_meter& work, error& err) noexcept {
  if (out.components > 16 || out.rows.size() > 64)
    return fail(err, errc::invalid_graph, out.components, "invalid three-site component census");
  if (!work.take(3 * out.rows.size() + 13 * out.components)) return false;
  unsigned letters[3][4]{};
  for (size_t i = 0; i < out.rows.size(); ++i)
    for (unsigned j = 0; j < 3; ++j)
      letters[j][(out.rows[i] >> (2*j)) & 3] |= 1u << out.row_components[i];

  // Different groups have disjoint alphabets in each column, contributing
  // three per join. Within a group of k observed components, h unseen
  // words can supply at most 3h edges after contracting observed components
  // (one per word per coordinate line). Thus k+h-1 <= 3h.
  unsigned remaining = (1u << out.components) - 1, groups = 0, hidden = 0;
  while (remaining) {
    unsigned pending = remaining & -remaining, reached = 0;
    while (pending) {
      const auto bit = pending & -pending;
      reached |= bit;
      for (const auto& site : letters)
        for (auto mask : site) if (mask & bit) pending |= mask;
      pending &= ~reached;
    }
    remaining &= ~reached;
    ++groups;
    hidden += unsigned(__builtin_popcount(reached)) / 2;
  }
  out.connectivity_floor = out.rows.size() - 1 + 2 * (groups - 1) + hidden;
  out.lower = out.connectivity_floor;
  return true;
}

bool solve_contact_cover(const buffer<uint8_t>& masks, memory_budget& memory,
                         topology_bound_meter& work, topology_counted_block& out, error& err) noexcept {
  const auto count = size_t(out.components);
  const auto full = masks.size() - 1;
  size_t offsets[exact_components + 1]{};
  for (size_t mask = 1; mask <= full; ++mask) {
    if (!work.take()) return false;
    if (!masks[mask]) continue;
    for (auto bits = mask; bits; bits &= bits - 1) {
      if (!work.take()) return false;
      ++offsets[__builtin_ctzll(bits) + 1];
    }
  }
  for (size_t i = 0; i < count; ++i) {
    if (!offsets[i + 1]) return fail(err, errc::invalid_graph, i, "topology component has no boundary vertex");
    offsets[i + 1] += offsets[i];
  }

  buffer<uint32_t> contacts{memory, true};
  buffer<uint8_t> costs{memory, true};
  const auto entries = offsets[count];
  const uint64_t flat_bytes = uint64_t(entries) * sizeof(uint32_t) + masks.size();
  if (flat_bytes > memory.limit() - memory.current()) return true;
  if (!work.take(entries) || !contacts.resize(entries, err) ||
      !work.take(masks.size()) || !costs.resize(masks.size(), err)) return false;
  size_t staged[exact_components]{};
  for (size_t mask = 1; mask <= full; ++mask) {
    if (!work.take()) return false;
    if (!masks[mask]) continue;
    for (auto bits = mask; bits; bits &= bits - 1) {
      if (!work.take()) return false;
      const auto position = unsigned(__builtin_ctzll(bits));
      contacts[offsets[position] + staged[position]++] = uint32_t(mask);
    }
  }

  const auto infinity = uint8_t(count + 1);
  if (!work.take(costs.size())) return false;
  for (auto& cost : costs) cost = infinity;
  costs[0] = 0;
  // Every remaining solution must cover the first uncovered component.
  // Adding a mask for it strictly increases the packed coverage index.
  for (size_t covered = 0; covered < full; ++covered) {
    if (!work.take()) return false;
    if (costs[covered] >= infinity) continue;
    const auto first = unsigned(__builtin_ctzll(full ^ covered));
    const auto next_cost = uint8_t(costs[covered] + 1);
    for (size_t i = offsets[first]; i < offsets[first + 1]; ++i) {
      if (!work.take()) return false;
      auto& next = costs[covered | contacts[i]];
      if (next_cost < next) next = next_cost;
    }
  }
  if (costs[full] >= infinity || costs[full] < out.connectors)
    return fail(err, errc::invalid_graph, full, "exact topology contact cover contradicts its floor");
  return seal_connectors(out, costs[full], true, err);
}

} // namespace

bool project_topology_block(topology_bound_input input, const uint64_t* sites, size_t count,
                            memory_budget& memory, topology_bound_meter& work, topology_counted_block& out,
                            error& err) noexcept {
  out.rows = buffer<uint64_t>{memory};
  out.names_to_row = buffer<uint64_t>{memory};
  out.row_components = buffer<uint64_t>{memory};
  out.components = out.connectors = out.connectivity_floor = out.lower = out.boundary_incidences = 0;
  out.cover_exact = false;
  buffer<uint64_t> packed{memory, true}, order{memory, true};
  if (!pack_rows(input, sites, count, work, packed, err)) return false;
  if (!work.take(packed.size()) || !order.resize(packed.size(), err)) return false;
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  struct row_sort {
    const buffer<uint64_t>& values;
    topology_bound_meter& work;
  } sorted{packed, work};
  const auto by_row = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
    auto& context = *static_cast<row_sort*>(raw);
    if (!context.work.take()) return false;
    const auto left = context.values[size_t(a)], right = context.values[size_t(b)];
    cmp = left < right ? -1 : (left > right ? 1 : 0);
    return true;
  };
  if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), by_row, &sorted,
                                         {&work, charge_swap})) return false;
  buffer<uint64_t> rows{memory}, names{memory};
  if (!work.take(packed.size()) || !names.resize(packed.size(), err)) return false;
  for (const auto rank : order) {
    if (!work.take()) return false;
    const auto value = packed[size_t(rank)];
    if ((rows.empty() || rows[rows.size() - 1] != value) && !rows.push(value, err)) return false;
    names[size_t(rank)] = rows.size() - 1;
  }
  out.rows = static_cast<buffer<uint64_t>&&>(rows);
  out.names_to_row = static_cast<buffer<uint64_t>&&>(names);
  out.lower = out.rows.size() - 1;
  return true;
}

bool collect_topology_block_contacts(const topology_counted_block& block, size_t sites, memory_budget& memory,
                                     topology_bound_meter& work, buffer<topology_connector_candidate>& output,
                                     error& err) noexcept {
  output.clear();
  uint64_t widest = 0;
  if (!contact_census(block, sites, memory, work, &output, nullptr, widest, err)) {
    output.clear();
    return false;
  }
  return true;
}

namespace {

bool count_projected(size_t count, memory_budget& memory, topology_bound_meter& work,
                     topology_counted_block& out, error& err) noexcept {
  if (!census(count, memory, work, out, err)) return false;
  if (count == 3 && !three_site_floor(out, work, err)) return false;
  if (out.components <= 1) return seal_connectors(out, 0, true, err);

  // Any unseen genome can reach only one observed component per coordinate:
  // two observed neighbors that change the same coordinate differ by one
  // step and hence belong to the same component. This survives an interrupted
  // catalog build without claiming completeness of the observed neighborhoods.
  const auto width_floor = out.components / count + uint64_t(out.components % count != 0);
  if (!seal_connectors(out, width_floor, false, err)) return false;

  // The completed component census already counted the boundary incidence
  // stream, so the two required arrays can be admitted before building it.
  uint64_t bytes{}, visits{};
  if (!checked_mul(out.boundary_incidences, sizeof(contact_incidence) + sizeof(uint64_t), bytes) ||
      !checked_mul(out.rows.size(), count * 3, visits) ||
      bytes > memory.limit() - memory.current() || visits > work.limit - work.used) return true;

  buffer<uint8_t> mask_flags{memory, true};
  const auto flags_size = out.components <= exact_components ? size_t{1} << out.components : 0;
  if (flags_size && flags_size <= memory.limit() - memory.current() - bytes &&
      flags_size <= work.limit - work.used - visits) {
    if (!work.take(flags_size) || !mask_flags.resize(flags_size, err)) return false;
  }
  uint64_t widest = 0;
  if (!contact_census(out, count, memory, work, nullptr, mask_flags.empty() ? nullptr : &mask_flags,
                      widest, err)) return false;
  const auto coverage_floor = out.components / widest + uint64_t(out.components % widest != 0);
  if (!seal_connectors(out, coverage_floor, widest == 1 || widest == out.components, err)) return false;
  if (out.cover_exact || mask_flags.empty()) return true;
  return solve_contact_cover(mask_flags, memory, work, out, err);
}

} // namespace

bool count_topology_block(topology_bound_input input, const uint64_t* sites, size_t count,
                          memory_budget& memory, topology_bound_meter& work, topology_counted_block& out,
                          error& err) noexcept {
  return project_topology_block(input, sites, count, memory, work, out, err) &&
         count_projected(count, memory, work, out, err);
}

bool project_topology_edit(topology_bound_input input, const uint64_t* sites, size_t count,
                           memory_budget& memory, topology_bound_meter& work, topology_counted_block& out,
                           error& err) noexcept {
  return project_topology_block(input, sites, count, memory, work, out, err);
}

bool count_topology_edit(topology_bound_input input, const uint64_t* sites, size_t count,
                         memory_budget& memory, topology_bound_meter& work, topology_counted_block& out,
                         error& err) noexcept {
  if (!project_topology_block(input, sites, count, memory, work, out, err)) return false;
  const auto n = out.rows.size();
  constexpr size_t limit = 128;
  if (n > limit || n > count * 8) return count_projected(count, memory, work, out, err);
  // For a small number of observed words it is cheaper to visit each
  // pair than to look up all 3*width possible neighbors of every word.
  buffer<uint64_t> labels{memory};
  if (!work.take(n * n + 4 * n) || !labels.resize(n, err)) return false;
  for (auto& i : labels) i = no_component;
  const auto changed = [](uint64_t diff) noexcept {
    return (diff | (diff >> 1)) & 0x5555555555555555ULL;
  };
  size_t queue[limit], components{}, boundary = n * 3 * count;
  for (size_t seed = 0; seed < n; ++seed) {
    if (labels[seed] != no_component) continue;
    queue[0] = seed;
    labels[seed] = components;
    size_t tail = 1;
    for (size_t k = 0; k < tail; ++k) {
      const auto x = out.rows[queue[k]];
      for (size_t j = 0; j < n; ++j) {
        const auto bits = changed(x ^ out.rows[j]);
        if (!bits || (bits & (bits - 1))) continue;
        --boundary;
        if (labels[j] != no_component) continue;
        labels[j] = components;
        queue[tail++] = j;
      }
    }
    ++components;
  }
  if (components > exact_components) return count_projected(count, memory, work, out, err);
  out.components = components;
  out.boundary_incidences = boundary;
  out.row_components = static_cast<buffer<uint64_t>&&>(labels);
  if (count == 3 && !three_site_floor(out, work, err)) return false;
  if (components == 1) return seal_connectors(out, 0, true, err);
  if (!seal_connectors(out, (components + count - 1) / count, false, err)) return false;

  // A contact shared by two different components has observed
  // neighbors exactly two coordinates apart. Both intermediates are
  // unobserved (otherwise the components would be connected). Union the
  // component masks of all such pairs through the same intermediate.
  struct contact { uint64_t word{}, touched{}; };
  size_t pairs{};
  const auto visit = [&](auto apply) noexcept {
    if (!work.take(n * n)) return false;
    for (size_t i = 1; i < n; ++i)
      for (size_t j = 0; j < i; ++j) {
        if (out.row_components[i] == out.row_components[j]) continue;
        const auto diff = out.rows[i] ^ out.rows[j];
        const auto bits = changed(diff);
        if (__builtin_popcountll(bits) == 2 && !apply(i, j, diff & (3 * (bits & -bits)))) return false;
      }
    return true;
  };
  if (!visit([&](size_t, size_t, uint64_t) noexcept { ++pairs; return true; })) return false;
  if (!pairs) return seal_connectors(out, components, true, err);
  const size_t slots = 4 * pairs + 1, states = size_t{1} << components;
  if (slots * sizeof(contact) + states > memory.limit() - memory.current()) return true;
  buffer<contact> table{memory, true};
  buffer<uint8_t> masks{memory, true};
  if (!work.take(slots + states) || !table.resize(slots, err) || !masks.resize(states, err)) return false;
  const auto add = [&](uint64_t word, uint64_t mask) noexcept {
    size_t slot = (word * 0x9e3779b97f4a7c15ULL) % slots;
    while (table[slot].touched && table[slot].word != word) {
      if (!work.take()) return false;
      if (++slot == slots) slot = 0;
    }
    table[slot].word = word;
    table[slot].touched |= mask;
    return work.take();
  };
  if (!visit([&](size_t i, size_t j, uint64_t change) noexcept {
        const auto mask = (uint64_t{1} << out.row_components[i]) | (uint64_t{1} << out.row_components[j]);
        return add(out.rows[i] ^ change, mask) && add(out.rows[j] ^ change, mask);
      }) || !work.take(slots + components)) return false;
  // Each component has some boundary contact. Allowing a singleton
  // even when a larger mask dominates it cannot change the minimum.
  for (size_t i = 0; i < components; ++i) masks[size_t{1} << i] = 1;
  size_t widest = 1;
  for (const auto& entry : table) {
    if (!entry.touched) continue;
    masks[entry.touched] = 1;
    const auto size = size_t(__builtin_popcountll(entry.touched));
    if (size > widest) widest = size;
  }
  if (!seal_connectors(out, (components + widest - 1) / widest, widest == components, err)) return false;
  return out.cover_exact || solve_contact_cover(masks, memory, work, out, err);
}

bool project_topology_components(topology_bound_input input, const uint64_t* sites, size_t count,
                                 memory_budget& memory, topology_bound_meter& work, topology_counted_block& out,
                                 error& err) noexcept {
  if (!project_topology_block(input, sites, count, memory, work, out, err)) return false;
  // On small projections a dense scan costs less than visiting every
  // one-step variant and binary-searching the packed terminals for it.
  constexpr size_t dense = 128;
  const auto n = out.rows.size();
  if (n > dense) return census(count, memory, work, out, err);
  buffer<uint64_t> labels{memory, true};
  if (!work.take(n) || !labels.resize(n, err)) return false;
  for (auto& x : labels) x = no_component;
  uint64_t m = 0, boundary = 3 * n * count;
  size_t queue[dense];
  for (size_t seed = 0; seed < n; ++seed) {
    if (labels[seed] != no_component) continue;
    queue[0] = seed;
    labels[seed] = m;
    size_t tail = 1;
    for (size_t head = 0; head < tail; ++head) {
      if (!work.take(n)) return false;
      const auto a = out.rows[queue[head]];
      for (size_t j = 0; j < n; ++j) {
        if (topology_network_detail::hamming(a, out.rows[j]) != 1) continue;
        --boundary;
        if (labels[j] != no_component) continue;
        labels[j] = m;
        queue[tail++] = j;
      }
    }
    ++m;
  }
  out.row_components = static_cast<buffer<uint64_t>&&>(labels);
  out.components = m;
  out.boundary_incidences = boundary;
  return true;
}

bool count_topology_packed_rows(const uint64_t* rows, size_t row_count, size_t width,
                                memory_budget& memory, topology_bound_meter& work,
                                topology_counted_block& out, error& err) noexcept {
  if (!rows || !row_count || width > topology_block_sites_max)
    return fail(err, errc::invalid_graph, width, "invalid sorted packed projection");
  topology_counted_block checked{memory};
  if (!work.take(row_count) || !checked.rows.resize(row_count, err)) return false;
  for (size_t i = 0; i < row_count; ++i) {
    if (!work.take()) return false;
    if ((i && rows[i - 1] >= rows[i]) ||
        (width < topology_block_sites_max && rows[i] >> (2 * width)))
      return fail(err, errc::invalid_graph, i, "unordered or invalid packed projection row");
    checked.rows[i] = rows[i];
  }
  checked.lower = row_count - 1;
  const bool complete = count_projected(width, memory, work, checked, err);
  out = static_cast<topology_counted_block&&>(checked);
  return complete;
}

} // namespace matsen
