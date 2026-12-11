#include "topology_certify_reprice.hpp"

#include "topology_certify_block_count.hpp"
#include "topology_certify_conflict.hpp"
#include "topology_certify_network.hpp"
#include "topology_certify_structure.hpp"
#include "topology_certify_surplus.hpp"
#include "topology_certify_weighted.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::topology_certify_detail {
namespace {

constexpr auto absent = SIZE_MAX;

bool has_name(const uint64_t* cut, size_t rank) noexcept {
  return (cut[rank / 64] >> (rank % 64) & 1) != 0;
}

bool charge_swap(void* opaque, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(opaque)->take();
}

bool compare_rows(void* opaque, uint64_t a, uint64_t b, int& cmp) noexcept {
  if (!static_cast<topology_bound_meter*>(opaque)->take()) return false;
  cmp = a < b ? -1 : int(a != b);
  return true;
}

bool relate(const uint64_t* a, const uint64_t* b, size_t words, topology_bound_meter& work,
            bool& same, bool& crossing) noexcept {
  if (!work.take(words)) return false;
  bool common{}, a_only{}, b_only{};
  for (size_t w = 0; w < words; ++w) {
    common |= (a[w] & b[w]) != 0;
    a_only |= (a[w] & ~b[w]) != 0;
    b_only |= (b[w] & ~a[w]) != 0;
  }
  same = !a_only && !b_only;
  crossing = common && a_only && b_only;
  return true;
}

bool cut_size(const uint64_t* mask, size_t leaves, topology_bound_meter& work,
              size_t& count, error& err) noexcept {
  const auto words = leaves / 64 + 1;
  if (!work.take(words)) return false;
  count = 0;
  const uint64_t trailing = (uint64_t{1} << (leaves % 64)) - 1;
  if (mask[words - 1] & ~trailing)
    return fail(err, errc::invalid_graph, leaves, "topology cutoff mask includes the UA or foreign tips");
  for (size_t w = 0; w < words; ++w) count += unsigned(__builtin_popcountll(mask[w]));
  return true;
}

const uint64_t* binary_side(const conflict_basis& basis, size_t group) noexcept {
  const auto* states = basis.groups[group].states;
  return has_name(states, basis.leaves) ? states + basis.state_words : states;
}

bool original_columns(topology_bound_input input, conflict_basis& basis,
                      memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  topology_bound_report prepared{};
  buffer<topology_bound_detail::partition> active{memory, true};
  if (!prepare_conflict_partitions(input, nullptr, active, basis.masks, prepared, work, err) ||
      !work.take(input.sites) || !basis.site_group.resize(input.sites, err))
    return false;
  basis.leaves = size_t(input.leaves);
  basis.state_words = size_t(prepared.state_words);
  basis.distinct_floor = prepared.distinct_floor;
  for (auto& index : basis.site_group) index = UINT64_MAX;
  return group_conflict_partitions(active.data(), active.size(), basis, memory, work, err);
}

struct scope_cells {
  buffer<size_t> first;
  buffer<size_t> next;
  buffer<size_t> masks_sizes;

  explicit scope_cells(memory_budget& m) noexcept : first{m, true}, next{m, true}, masks_sizes{m, true} {}

  bool prepare(size_t leaves, const topology_reprice_scope& scope,
               topology_bound_meter& work, error& err) noexcept {
    const auto words = leaves / 64 + 1;
    if (scope.required_count == SIZE_MAX)
      return fail(err, errc::overflow, scope.required_count, "topology cutoff cell count overflow");
    if (!work.take(leaves + 1) ||
        !work.take(scope.required_count + 1) ||
        !first.resize(scope.required_count + 1, err) ||
        !next.resize(leaves + 1, err) || !masks_sizes.resize(scope.required_count, err))
      return false;
    for (auto& start : first) start = absent;
    for (size_t at = 0; at < scope.required_count; ++at) {
      if (!cut_size(scope.required + at * words, leaves, work, masks_sizes[at], err)) return false;
    }
    // Every required cut belongs to a verified laminar family. The
    // smallest containing cut identifies the direct cell of a tip.
    for (size_t name = 0; name <= leaves; ++name) {
      if (!work.take(scope.required_count) || !work.take()) return false;
      auto cell = scope.required_count;
      size_t smallest = leaves + 1;
      for (size_t at = 0; at < scope.required_count; ++at) {
        if (masks_sizes[at] < smallest && has_name(scope.required + at * words, name)) {
          cell = at;
          smallest = masks_sizes[at];
        }
      }
      next[name] = first[cell];
      first[cell] = name;
    }
    return true;
  }
};

struct group_price_scratch {
  buffer<size_t> seen;
  buffer<uint8_t> side;
  buffer<uint64_t> packed;
  buffer<uint64_t> sorted;

  explicit group_price_scratch(memory_budget& m) noexcept
      : seen{m, true}, side{m, true}, packed{m, true}, sorted{m, true} {}
};

bool debit_repeated(const uint64_t* labels, size_t distinct, size_t leaves,
                    const topology_reprice_scope& scope, const scope_cells& cells,
                    group_price_scratch& scratch, topology_bound_meter& work,
                    uint64_t& repeat, uint64_t& cell_floor, error& err) noexcept {
  cell_floor = distinct - 1;
  repeat = 0;
  if (!scope.required_count) return true;
  if (!work.take(distinct) || !scratch.seen.resize(distinct, err) || !scratch.side.resize(distinct, err))
    return false;
  for (auto& mark : scratch.seen) mark = absent;
  uint64_t occupied_cells{}, occurrences{};
  for (size_t cell = 0; cell < cells.first.size(); ++cell) {
    if (!work.take()) return false;
    if (cells.first[cell] == absent) continue;
    ++occupied_cells;
    for (auto name = cells.first[cell]; name != absent; name = cells.next[name]) {
      if (!work.take()) return false;
      const auto label = labels[name];
      if (label >= distinct) return fail(err, errc::invalid_graph, label, "topology cutoff foreign projected row");
      if (scratch.seen[label] != cell) {
        scratch.seen[label] = cell;
        ++occurrences;
      }
    }
  }
  if (occurrences - occupied_cells > cell_floor) cell_floor = occurrences - occupied_cells;
  const auto words = leaves / 64 + 1;
  uint64_t active_cuts = 0;
  for (size_t at = 0; at < scope.required_count; ++at) {
    if (!work.take(distinct) || !work.take(leaves + 1)) return false;
    for (auto& value : scratch.side) value = 0;
    uint64_t shared = 0;
    const auto* cut = scope.required + at * words;
    for (size_t name = 0; name <= leaves; ++name) {
      auto& flags = scratch.side[labels[name]];
      const auto before = flags;
      flags = uint8_t(flags | (has_name(cut, name) ? 1 : 2));
      shared += size_t(before != 3 && flags == 3);
    }
    active_cuts += size_t(shared != 0);
    if (shared && shared - 1 > repeat) repeat = shared - 1;
  }
  // Cutting the required edges displays every named cell. A zero edge
  // can join occurrences for at most one straddling genotype.
  const auto copies = occurrences - distinct;
  if (copies > active_cuts && copies - active_cuts > repeat) repeat = copies - active_cuts;
  return true;
}

bool price_site_groups(const conflict_basis& basis, const topology_reprice_scope& scope,
                       buffer<uint64_t>& price, buffer<uint8_t>& omitted, topology_bound_meter& work,
                       error& err) noexcept {
  if (!work.take(basis.groups.size()) || !price.resize(basis.groups.size(), err) ||
      !omitted.resize(basis.groups.size(), err))
    return false;
  const auto words = basis.state_words;
  for (size_t group = 0; group < basis.groups.size(); ++group) {
    const auto states = basis.groups[group].count;
    price[group] = states - 1;
    omitted[group] = 0;
    if (states != 2) continue;
    const auto* binary = binary_side(basis, group);
    bool paid = false;
    for (size_t f = 0; !paid && f < scope.forbidden_count; ++f) {
      bool same{}, crosses{};
      if (!relate(binary, scope.forbidden + f * words, words, work, same, crosses)) return false;
      paid = same;
    }
    for (size_t r = 0; !paid && r < scope.required_count; ++r) {
      bool same{}, crosses{};
      if (!relate(binary, scope.required + r * words, words, work, same, crosses)) return false;
      paid = crosses;
    }
    if (paid) {
      omitted[group] = 1;
      price[group] = 2;
    }
  }
  return true;
}

bool compare_known_cut(const uint64_t* cut, const topology_reprice_scope& scope, size_t words,
                       topology_bound_meter& work, bool& may_present, bool& may_omit) noexcept {
  may_present = may_omit = true;
  for (size_t r = 0; r < scope.required_count; ++r) {
    bool same{}, crosses{};
    if (!relate(cut, scope.required + r * words, words, work, same, crosses)) return false;
    may_present &= !crosses;
    may_omit &= !same;
  }
  for (size_t f = 0; may_present && f < scope.forbidden_count; ++f) {
    bool same{}, crosses{};
    if (!relate(cut, scope.forbidden + f * words, words, work, same, crosses)) return false;
    may_present &= !same;
  }
  return true;
}

uint64_t state_index(uint8_t mask) noexcept { return unsigned(__builtin_ctz(unsigned(mask))); }

bool fixed_allele(uint8_t mask) noexcept {
  return mask && mask <= 8 && (mask & (mask - 1)) == 0;
}

struct group_projections {
  buffer<uint64_t> all;
  buffer<uint8_t> states;
  buffer<uint64_t> transitions;

  explicit group_projections(memory_budget& m) noexcept : all{m, true}, states{m, true}, transitions{m, true} {}

  bool append(topology_bound_input input, const uint64_t* sites, size_t count,
              topology_bound_meter& work, size_t& offset, size_t& distinct, error& err) noexcept {
    const auto names = size_t(input.leaves) + 1;
    offset = all.size();
    if (names > SIZE_MAX - offset || names > SIZE_MAX / 4)
      return fail(err, errc::overflow, names, "topology cutoff projected labels overflow");
    if (!work.take(names) || (offset + names > all.capacity() && !work.take(offset)) ||
        !all.resize(offset + names, err) || !states.resize(names, err)) return false;
    distinct = 1;
    for (size_t at = 0; at < count; ++at) {
      const auto site = sites[at];
      if (!site || site > input.sites)
        return fail(err, errc::invalid_graph, site, "topology cutoff foreign original coordinate");
      const auto& column = input.columns[site - 1];
      if (!fixed_allele(column.reference_mask))
        return fail(err, errc::invalid_graph, site, "topology cutoff projection requires concrete states");
      if (!work.take(4 * distinct) || !work.take(names) || !work.take(names) ||
          !work.take(column.size) || !transitions.resize(4 * distinct, err))
        return false;
      for (auto& label : transitions) label = UINT64_MAX;
      for (auto& value : states) value = uint8_t(state_index(column.reference_mask));
      for (size_t i = 0; i < column.size; ++i) {
        const auto& entry = column.deviations[i];
        if (entry.leaf >= input.leaves || !fixed_allele(entry.mask))
          return fail(err, errc::invalid_graph, site, "topology cutoff invalid projected observation");
        states[entry.leaf] = uint8_t(state_index(entry.mask));
      }
      distinct = 0;
      for (size_t name = 0; name < names; ++name) {
        auto& current = all[offset + name];
        auto& label = transitions[current * 4 + states[name]];
        if (label == UINT64_MAX) label = distinct++;
        current = label;
      }
    }
    return true;
  }
};

uint64_t gcd(uint64_t a, uint64_t b) noexcept {
  while (b) {
    const auto next = a % b;
    a = b;
    b = next;
  }
  return a;
}

bool join_scale(uint64_t denominator, uint64_t& scale, error& err) noexcept {
  if (!denominator) return fail(err, errc::invalid_graph, 0, "topology cutoff zero weight denominator");
  if (!checked_mul(scale / gcd(scale, denominator), denominator, scale))
    return fail(err, errc::resource_limit, 0, "topology cutoff coefficient scale exceeds checked arithmetic");
  return true;
}

bool product(topology_weight_fraction a, topology_weight_fraction b, topology_weight_fraction& value,
             error& err) noexcept {
  if (!a.denominator || !b.denominator)
    return fail(err, errc::invalid_graph, 0, "topology cutoff zero rational denominator");
  const auto x = gcd(a.numerator, b.denominator), y = gcd(b.numerator, a.denominator);
  if (!checked_mul(a.numerator / x, b.numerator / y, value.numerator) ||
      !checked_mul(a.denominator / y, b.denominator / x, value.denominator))
    return fail(err, errc::resource_limit, 0, "topology cutoff coefficient product exceeds checked arithmetic");
  return true;
}

bool scaled(topology_weight_fraction fraction, uint64_t scale, uint64_t& value, error& err) noexcept {
  if (!fraction.denominator || scale % fraction.denominator)
    return fail(err, errc::invalid_graph, 0, "topology cutoff inconsistent rational scale");
  if (!checked_mul(fraction.numerator, scale / fraction.denominator, value))
    return fail(err, errc::resource_limit, 0, "topology cutoff scaled coefficient exceeds checked arithmetic");
  return true;
}

bool accumulate(uint64_t term, uint64_t coefficient, uint64_t& total, error& err) noexcept {
  uint64_t value{};
  if (!checked_mul(term, coefficient, value) || !checked_add(total, value, total))
    return fail(err, errc::resource_limit, 0, "topology cutoff weighted total exceeds checked arithmetic");
  return true;
}

struct priced_group {
  size_t sites{}, count{}, labels{}, distinct{};
  uint64_t floor{};
  uint64_t strengthened{};
  bool network_hint{};
};

struct selected_price {
  size_t first{}, group{absent};
  uint64_t scaled_anchor{}, group_weight{};
  bool use_block_prices{};
};

bool raw_binary_debit(topology_bound_input input, const topology_bound_column& column,
                      const topology_reprice_scope& scope, buffer<uint64_t>& cut,
                      topology_bound_meter& work, bool& paid, error& err) noexcept {
  paid = false;
  unsigned states = column.reference_mask;
  if (!fixed_allele(column.reference_mask))
    return fail(err, errc::invalid_graph, 0, "topology cutoff requires concrete reference states");
  for (size_t i = 0; i < column.size; ++i) {
    if (!work.take()) return false;
    if (column.deviations[i].leaf >= input.leaves || !fixed_allele(column.deviations[i].mask))
      return fail(err, errc::invalid_graph, i, "topology cutoff requires concrete named observations");
    states |= column.deviations[i].mask;
  }
  if (__builtin_popcount(states) != 2) return true;
  const auto words = size_t(input.leaves) / 64 + 1;
  if (!work.take(words) || !work.take(column.size) || !cut.resize(words, err)) return false;
  for (auto& word : cut) word = 0;
  for (size_t i = 0; i < column.size; ++i) {
    const auto& entry = column.deviations[i];
    if (entry.mask != column.reference_mask)
      cut[entry.leaf / 64] |= uint64_t{1} << (entry.leaf % 64);
  }
  bool may_omit{};
  if (!compare_known_cut(cut.data(), scope, words, work, paid, may_omit)) return false;
  paid = !paid;
  return true;
}

bool packed_residual(const topology_counted_block& block, uint64_t keep, size_t leaves,
                     const topology_reprice_scope& scope, const scope_cells& cells,
                     group_price_scratch& scratch, topology_bound_meter& work,
                     uint64_t& lower, error& err) noexcept {
  const auto names = leaves + 1;
  if (!work.take(names) || !work.take(names) ||
      !scratch.packed.resize(names, err) || !scratch.sorted.resize(names, err))
    return false;
  for (size_t name = 0; name < names; ++name) {
    scratch.packed[name] = block.rows[block.names_to_row[name]] & keep;
    scratch.sorted[name] = scratch.packed[name];
  }
  if (!ogi::controlled_fallible_sort_u64(scratch.sorted.data(), names, compare_rows, &work, {&work, charge_swap}))
    return false;
  size_t distinct = 1;
  for (size_t i = 1; i < names; ++i) {
    if (!work.take()) return false;
    if (scratch.sorted[i] != scratch.sorted[distinct - 1])
      scratch.sorted[distinct++] = scratch.sorted[i];
  }
  lower = distinct - 1;
  for (auto& genome : scratch.packed) {
    size_t left = 0, right = distinct;
    while (left < right) {
      if (!work.take()) return false;
      const auto mid = left + (right - left) / 2;
      if (scratch.sorted[mid] < genome) left = mid + 1;
      else right = mid;
    }
    genome = left;
  }
  uint64_t repeat{}, cell_floor{};
  if (!debit_repeated(scratch.packed.data(), distinct, leaves, scope, cells, scratch, work, repeat,
                      cell_floor, err)) return false;
  if (cell_floor > lower) lower = cell_floor;
  if (scope.required_count == 1) {
    bool shared{};
    for (size_t i = 0; i < distinct; ++i) {
      if (!work.take()) return false;
      shared |= scratch.side[i] == 3;
    }
    if (!shared) {
      // The minimum connecting walk includes two portions before it
      // reaches an observed row on each side. Those portions lie
      // beyond the distinct-row counts already paid inside the sides.
      uint64_t distance = 33;
      for (size_t a = 0; a < distinct && distance > 1; ++a) {
        if (scratch.side[a] != 1) continue;
        if (!work.take(distinct)) return false;
        for (size_t b = 0; b < distinct && distance > 1; ++b) {
          if (scratch.side[b] != 2) continue;
          const auto difference = scratch.sorted[a] ^ scratch.sorted[b];
          const auto value = unsigned(__builtin_popcountll((difference | difference >> 1) & UINT64_C(0x5555555555555555)));
          if (value < distance) distance = value;
        }
      }
      if (distance == 33)
        return fail(err, errc::invalid_graph, distinct, "topology cutoff split lacks a projected side");
      uint64_t separated{};
      if (!checked_add(distinct - 2, distance, separated))
        return fail(err, errc::overflow, distinct, "topology cutoff projected separation overflow");
      if (separated > lower) lower = separated;
    }
  }
  return true;
}

bool packed_cells_metric(const topology_counted_block& source, size_t width, uint64_t keep,
                          const scope_cells& cells, buffer<uint64_t>& rows, memory_budget& memory,
                          topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  lower = 0;
  if (!work.take(source.names_to_row.size()) || !rows.reserve(source.names_to_row.size(), err))
    return false;
  for (const auto first : cells.first) {
    if (!work.take()) return false;
    if (first == absent) continue;
    rows.clear();
    for (auto name = first; name != absent; name = cells.next[name]) {
      if (!work.take() || !rows.push(source.rows[source.names_to_row[name]] & keep, err)) return false;
    }
    if (rows.size() <= 1) continue;
    if (!ogi::controlled_fallible_sort_u64(rows.data(), rows.size(), compare_rows, &work, {&work, charge_swap}) ||
        !work.take(rows.size())) return false;
    size_t count = 0;
    for (uint64_t row : rows)
      if (!count || rows[count - 1] != row) rows[count++] = row;
    if (count <= 1) continue;
    topology_counted_block counted{memory};
    uint64_t metric{};
    if (!count_topology_packed_rows(rows.data(), count, width, memory, work, counted, err) ||
        !topology_structure_detail::metric_floor(counted, width, memory, work, metric, err))
      return false;
    const auto floor = counted.lower > metric ? counted.lower : metric;
    if (!checked_add(lower, floor, lower))
      return fail(err, errc::overflow, width, "topology cutoff disjoint-cell metric overflows");
  }
  return true;
}

} // namespace

bool price_topology_cutoff_block(topology_bound_input input, const topology_counted_block& block,
                                 const uint64_t* sites, size_t count, uint64_t intrinsic,
                                 const topology_reprice_scope& scope, memory_budget& memory,
                                 topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  lower = intrinsic;
  if (input.leaves >= SIZE_MAX || block.names_to_row.size() != input.leaves + 1 || block.rows.empty() ||
      !sites || !count || count > topology_block_sites_max || intrinsic < block.lower ||
      (scope.required_count && !scope.required) || (scope.forbidden_count && !scope.forbidden))
    return fail(err, errc::invalid_graph, count, "invalid projected topology cutoff block");
  const auto leaves = size_t(input.leaves);
  const auto words = leaves / 64 + 1;
  if (scope.required_count > SIZE_MAX / words || scope.forbidden_count > SIZE_MAX / words)
    return fail(err, errc::overflow, words, "topology cutoff scope extent overflows");
  for (const auto& row : block.names_to_row) {
    if (!work.take()) return false;
    if (row >= block.rows.size())
      return fail(err, errc::invalid_graph, row, "topology cutoff foreign projected row");
  }
  for (size_t i = 0; i < scope.required_count; ++i) {
    const auto* cut = scope.required + i * words;
    size_t size{};
    if (!cut_size(cut, leaves, work, size, err)) return false;
    if (size < 2 || size >= leaves)
      return fail(err, errc::invalid_graph, i, "topology cutoff requires a nontrivial split");
    const topology_reprice_scope previous{scope.required, i, scope.forbidden, scope.forbidden_count};
    bool present{}, omit{};
    if (!compare_known_cut(cut, previous, words, work, present, omit)) return false;
    if (!present) {
      lower = UINT64_MAX;
      return true;
    }
    if (!omit) return fail(err, errc::invalid_graph, i, "topology cutoff repeats a required split");
  }
  for (size_t i = 0; i < scope.forbidden_count; ++i) {
    size_t size{};
    if (!cut_size(scope.forbidden + i * words, leaves, work, size, err)) return false;
    if (size < 2 || size >= leaves)
      return fail(err, errc::invalid_graph, i, "topology cutoff forbids a trivial split");
  }
  buffer<uint64_t> cut{memory, true};
  uint64_t keep = UINT64_MAX, paid_sites = 0;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take(i + 1)) return false;
    if (!sites[i] || sites[i] > input.sites)
      return fail(err, errc::invalid_graph, sites[i], "topology cutoff foreign block coordinate");
    for (size_t j = 0; j < i; ++j) {
      if (sites[i] == sites[j])
        return fail(err, errc::invalid_graph, sites[i], "topology cutoff repeats a block coordinate");
    }
    bool paid{};
    if (!raw_binary_debit(input, input.columns[sites[i] - 1], scope, cut, work, paid, err)) return false;
    if (paid) {
      keep &= ~((uint64_t{3}) << (2 * i));
      ++paid_sites;
    }
  }
  if (!scope.required_count && !paid_sites) return true;
  scope_cells cells{memory};
  group_price_scratch scratch{memory};
  uint64_t repeats{}, cell_floor{}, repeated_floor{};
  if (!cells.prepare(leaves, scope, work, err) ||
      !debit_repeated(block.names_to_row.data(), block.rows.size(), leaves, scope, cells, scratch,
                      work, repeats, cell_floor, err))
    return false;
  if (!checked_add(intrinsic, repeats, repeated_floor))
    return fail(err, errc::overflow, intrinsic, "topology cutoff repeated-genotype floor overflow");
  uint64_t residual{}, paid_floor{};
  if (!packed_residual(block, keep, leaves, scope, cells, scratch, work, residual, err)) return false;
  if (!checked_add(residual, 2 * paid_sites, paid_floor))
    return fail(err, errc::overflow, intrinsic, "topology cutoff separated binary floor overflow");
  lower = repeated_floor > paid_floor ? repeated_floor : paid_floor;
  // The cheap floor remains valid if a cell metric search stops. A sum
  // contributes only after all cells have been independently priced.
  constexpr uint64_t metric_allowance = 400'000;
  const auto global = work.limit;
  const bool sliced = metric_allowance < global - work.used;
  if (sliced) work.limit = work.used + metric_allowance;
  const auto metrics = [&]() noexcept {
    uint64_t scoped{};
    if (!packed_cells_metric(block, count, UINT64_MAX, cells, scratch.sorted, memory, work, scoped, err))
      return false;
    if (scoped > lower) lower = scoped;
    if (!paid_sites) return true;
    if (!packed_cells_metric(block, count, keep, cells, scratch.sorted, memory, work, scoped, err))
      return false;
    if (!checked_add(scoped, 2 * paid_sites, scoped))
      return fail(err, errc::overflow, paid_sites, "topology cutoff residual cell metric overflows");
    if (scoped > lower) lower = scoped;
    return true;
  }();
  work.limit = global;
  if (!metrics) {
    if (sliced && work.stop == topology_bound_stop::work_limit && err.code == errc::none) {
      work.stop = topology_bound_stop::none;
      return true;
    }
    if (work.stop == topology_bound_stop::none && err.code == errc::resource_limit) {
      err = {};
      return true;
    }
    return false;
  }
  return true;
}

namespace {

bool append_words(buffer<uint64_t>& out, const uint64_t* values, size_t count,
                  topology_bound_meter& work, error& err) noexcept {
  const auto start = out.size();
  if (count > SIZE_MAX - start)
    return fail(err, errc::overflow, count, "topology cutoff mask storage overflows");
  if (!work.take(count)) return false;
  const auto wanted = start + count;
  if (wanted > out.capacity()) {
    const auto old = out.capacity();
    const auto growth = old < SIZE_MAX / 2 && 2 * old > wanted ? 2 * old : wanted;
    if (!work.take(start) || !out.reserve(growth, err)) return false;
  }
  if (!out.resize(wanted, err)) return false;
  for (size_t i = 0; i < count; ++i) out[start + i] = values[i];
  return true;
}

struct cut_probe {
  uint64_t weaker{}, stronger{};
};

class reprice_model {
  const topology_reprice_input& in_;
  memory_budget& memory_;
  topology_bound_meter& work_;
  topology_reprice_result& result_;
  error& err_;
  conflict_basis basis_;
  scope_cells cells_;
  group_price_scratch scratch_;
  group_projections projections_, residual_projection_;
  buffer<priced_group> blocks_, terms_;
  buffer<selected_price> weighted_;
  buffer<uint64_t> coordinates_, weights_, residual_, candidate_sites_, prices_, remaining_, block_prices_;
  buffer<cut_probe> probes_;
  buffer<uint64_t> order_;
  buffer<topology_surplus_rank> scoped_ranks_;
  buffer<topology_surplus_clause> scoped_clauses_;
  buffer<uint8_t> omitted_, uncovered_;
  uint64_t scale_{1};
  bool candidate_clipped_{}, automatic_{}, use_scoped_surplus_{};

  bool prepare_group(const uint64_t*, size_t, uint64_t, priced_group&) noexcept;
  bool prepare_partition() noexcept;
  bool prepare_selection() noexcept;
  bool prepare_block_parts(const topology_weight_row&, bool&) noexcept;
  bool add_candidate(uint64_t, const uint64_t*, size_t) noexcept;
  bool prepare_candidates(size_t) noexcept;
  bool projected_price(const priced_group&, const topology_reprice_scope&, uint64_t&) noexcept;
  bool price_partition(const topology_reprice_scope&, uint64_t&) noexcept;
  bool price_scoped_surplus(const topology_reprice_scope&, uint64_t partition, uint64_t&) noexcept;
  bool price_weighted(const topology_reprice_scope&, uint64_t&) noexcept;
  bool price_block_parts(const topology_weight_row&, const selected_price&, uint64_t&) noexcept;
  bool threshold_arms(const topology_structure_clause&, const topology_reprice_scope&,
                      bool& left, bool& right) noexcept;
  bool price_threshold(const topology_weight_row&, const selected_price&,
                       const topology_reprice_scope&, uint64_t&) noexcept;
  bool network_stage(bool& strengthened) noexcept;
  bool try_network(const priced_group&, const topology_reprice_scope&, size_t block, size_t weighted_row,
                   bool& strengthened) noexcept;
  bool apply_network_floor(const priced_group&, uint64_t) noexcept;
  bool price(uint64_t&, bool deep) noexcept;
  bool price_arm(const uint64_t*, bool present, uint64_t&, bool deep) noexcept;
  bool test_candidates(size_t, bool deep, bool& admitted, bool& exhausted) noexcept;
  bool order_candidates() noexcept;
  bool run_automatic(const topology_reprice_limits&) noexcept;

  topology_reprice_scope scope() const noexcept {
    return {result_.required.data(), result_.required.size() / result_.words,
            result_.forbidden.data(), result_.forbidden.size() / result_.words};
  }

  uint64_t site_price(uint64_t site) const noexcept {
    const auto group = basis_.site_group[site - 1];
    return group == UINT64_MAX ? 0 : prices_[group];
  }

 public:
  reprice_model(const topology_reprice_input& in, memory_budget& memory, topology_bound_meter& work,
                topology_reprice_result& result, error& err) noexcept
      : in_{in}, memory_{memory}, work_{work}, result_{result}, err_{err}, basis_{memory},
        cells_{memory}, scratch_{memory}, projections_{memory}, residual_projection_{memory},
        blocks_{memory, true}, terms_{memory, true}, weighted_{memory, true}, coordinates_{memory, true},
        weights_{memory, true}, residual_{memory, true}, candidate_sites_{memory, true}, prices_{memory, true},
        remaining_{memory, true}, block_prices_{memory, true}, probes_{memory, true}, order_{memory, true},
        scoped_ranks_{memory, true}, scoped_clauses_{memory, true}, omitted_{memory, true}, uncovered_{memory, true} {}

  bool run(const topology_reprice_limits&) noexcept;
};

bool reprice_model::prepare_group(const uint64_t* sites, size_t count, uint64_t floor, priced_group& row) noexcept {
  const auto coordinate_offset = coordinates_.size();
  if (!append_words(coordinates_, sites, count, work_, err_)) return false;
  row.sites = coordinate_offset;
  row.count = count;
  row.floor = row.strengthened = floor;
  return count < 2 || projections_.append(in_.original, sites, count, work_, row.labels, row.distinct, err_);
}

bool reprice_model::prepare_partition() noexcept {
  if (!work_.take(in_.block_count) || !blocks_.resize(in_.block_count, err_) ||
      !block_prices_.resize(in_.block_count, err_) || !work_.take(in_.original.sites) ||
      !uncovered_.resize(in_.original.sites, err_))
    return false;
  for (auto& site : uncovered_) site = 1;
  for (size_t at = 0; at < in_.block_count; ++at) {
    const auto& item = in_.blocks[at];
    if (!item.block.count || item.block.count > topology_projected_block::capacity)
      return fail(err_, errc::invalid_graph, at, "invalid topology cutoff block width");
    for (size_t i = 0; i < item.block.count; ++i) {
      if (!work_.take()) return false;
      const auto site = item.block.sites[i];
      if (!site || site > in_.original.sites || !uncovered_[site - 1])
        return fail(err_, errc::invalid_graph, site, "topology cutoff partition overlaps an original site");
      uncovered_[site - 1] = 0;
    }
    if (!prepare_group(item.block.sites, item.block.count, item.floor, blocks_[at])) return false;
  }
  return true;
}

bool reprice_model::prepare_block_parts(const topology_weight_row& row, bool& matched) noexcept {
  if ((row.kind != topology_weight_kind::markers && row.kind != topology_weight_kind::incidence) ||
      row.left >= blocks_.size()) return true;
  const auto& left = blocks_[row.left];
  const uint64_t* other{};
  size_t count{};
  if (row.kind == topology_weight_kind::markers) {
    const auto& markers = in_.bank->marker_sites;
    if (!row.witness || row.right > markers.size() || row.witness > markers.size() - row.right)
      return true;
    other = markers.data() + row.right;
    count = size_t(row.witness);
  } else {
    if (row.right == row.left || row.right >= blocks_.size()) return true;
    const auto& right = blocks_[row.right];
    other = coordinates_.data() + right.sites;
    count = right.count;
  }
  if (left.count > row.count || count != row.count - left.count) return true;
  for (size_t i = 0; i < row.count; ++i) {
    if (!work_.take(row.count)) return false;
    const auto site = in_.bank->coordinates[row.first + i].site;
    size_t owners = 0;
    for (size_t j = 0; j < left.count; ++j) owners += coordinates_[left.sites + j] == site;
    for (size_t j = 0; j < count; ++j) owners += other[j] == site;
    if (owners != 1) return true;
  }
  matched = true;
  return true;
}

bool reprice_model::prepare_selection() noexcept {
  if (!in_.selection_count) return true;
  const auto& bank = *in_.bank;
  if (bank.singleton.size() != in_.original.sites || bank.baseline != basis_.distinct_floor)
    return fail(err_, errc::invalid_graph, bank.baseline, "topology cutoff weighted basis does not match observations");
  if (!work_.take(in_.selection_count) || !weighted_.resize(in_.selection_count, err_) ||
      !work_.take(in_.original.sites) || !residual_.resize(in_.original.sites, err_))
    return false;
  for (size_t site = 0; site < in_.original.sites; ++site) {
    if (!work_.take()) return false;
    const auto group = basis_.site_group[site];
    if (bank.singleton[site] != (group == UINT64_MAX ? 0 : basis_.groups[group].count - 1))
      return fail(err_, errc::invalid_graph, site, "topology cutoff weighted singleton changed");
  }
  for (size_t at = 0; at < in_.selection_count; ++at) {
    const auto& item = in_.selection[at];
    if (!work_.take()) return false;
    if (item.row >= bank.rows.size() || !item.weight.numerator)
      return fail(err_, errc::invalid_graph, at, "invalid topology cutoff selected weighted row");
    const auto& row = bank.rows[item.row];
    if (!row.count || row.first > bank.coordinates.size() || row.count > bank.coordinates.size() - row.first)
      return fail(err_, errc::invalid_graph, at, "invalid topology cutoff weighted coordinate range");
    if (!join_scale(item.weight.denominator, scale_, err_)) return false;
    topology_weight_fraction term{};
    if (!product(item.weight, row.excess, term, err_) ||
        !join_scale(term.denominator, scale_, err_)) return false;
    for (size_t part = 0; part < row.count; ++part) {
      if (!work_.take()) return false;
      if (!product(item.weight, bank.coordinates[row.first + part].factor, term, err_) ||
          !join_scale(term.denominator, scale_, err_)) return false;
    }
  }
  for (auto& unused_weight : residual_) unused_weight = scale_;
  for (size_t at = 0; at < in_.selection_count; ++at) {
    const auto& item = in_.selection[at];
    const auto& row = bank.rows[item.row];
    auto& destination = weighted_[at];
    destination.first = weights_.size();
    topology_weight_fraction term{};
    if (!product(item.weight, row.excess, term, err_) ||
        !scaled(term, scale_, destination.scaled_anchor, err_) ||
        !scaled(item.weight, scale_, destination.group_weight, err_) ||
        !work_.take(row.count) || !remaining_.resize(row.count, err_))
      return false;
    bool unit = true;
    uint64_t intrinsic{}, prior_site{};
    for (size_t part = 0; part < row.count; ++part) {
      const auto& point = bank.coordinates[row.first + part];
      const auto site = point.site;
      if (!site || site > in_.original.sites || site <= prior_site || !point.factor.numerator)
        return fail(err_, errc::invalid_graph, site, "topology cutoff weighted ownership is invalid");
      prior_site = site;
      uint64_t amount{};
      if (!product(item.weight, point.factor, term, err_) || !scaled(term, scale_, amount, err_)) return false;
      if (amount > residual_[site - 1])
        return fail(err_, errc::invalid_graph, site, "topology cutoff weighted ownership exceeds one");
      residual_[site - 1] -= amount;
      if ((weights_.size() == weights_.capacity() && !work_.take(weights_.size())) ||
          !weights_.push(amount, err_) ||
          !accumulate(bank.singleton[site - 1], amount, destination.scaled_anchor, err_) ||
          !accumulate(bank.singleton[site - 1], 1, intrinsic, err_))
        return false;
      unit &= point.factor.numerator == point.factor.denominator;
      remaining_[part] = site;
    }
    if (unit) {
      const auto floor = row.excess.numerator / row.excess.denominator +
                         (row.excess.numerator % row.excess.denominator != 0);
      if (!checked_add(intrinsic, floor, intrinsic))
        return fail(err_, errc::overflow, at, "topology cutoff weighted group floor overflows");
      priced_group selected{};
      if (!prepare_group(remaining_.data(), row.count, intrinsic, selected)) return false;
      destination.group = terms_.size();
      if ((terms_.size() == terms_.capacity() && !work_.take(terms_.size())) ||
          !terms_.push(selected, err_)) return false;
      if (!prepare_block_parts(row, destination.use_block_prices)) return false;
    }
  }
  return true;
}

bool reprice_model::add_candidate(uint64_t site, const uint64_t* native_mask, size_t limit) noexcept {
  auto& words = result_.cuts;
  const auto stride = result_.words;
  size_t names{};
  if (!cut_size(native_mask, basis_.leaves, work_, names, err_)) return false;
  if (names < 2 || names == basis_.leaves) return true;
  for (size_t i = 0; i < candidate_sites_.size(); ++i) {
    bool same{}, crosses{};
    if (!relate(native_mask, words.data() + i * stride, stride, work_, same, crosses)) return false;
    if (same) return true;
  }
  if (candidate_sites_.size() >= limit) {
    candidate_clipped_ = true;
    return true;
  }
  if ((candidate_sites_.size() == candidate_sites_.capacity() && !work_.take(candidate_sites_.size())) ||
      !append_words(words, native_mask, stride, work_, err_) || !candidate_sites_.push(site, err_))
    return false;
  return true;
}

bool reprice_model::prepare_candidates(size_t limit) noexcept {
  if (in_.bank && (in_.prefer_selected_cuts || (!in_.candidate_count && !in_.mask_count))) {
    for (size_t i = 0; i < in_.selection_count && !candidate_clipped_; ++i) {
      if (!work_.take()) return false;
      const auto& row = in_.bank->rows[in_.selection[i].row];
      if (row.kind == topology_weight_kind::threshold && in_.structure &&
          row.witness < in_.structure->clauses.size()) {
        const auto& clause = in_.structure->clauses[row.witness];
        if (clause.rule == topology_structure_rule::split_opposite &&
            clause.left_cut < in_.structure->cuts.size() / result_.words) {
          if (!add_candidate(0, in_.structure->cuts.data() + clause.left_cut * result_.words, limit))
            return false;
        }
      }
      if (row.kind != topology_weight_kind::markers || row.right > in_.bank->marker_sites.size() ||
          row.witness > in_.bank->marker_sites.size() - row.right)
        continue;
      for (size_t at = 0; at < row.witness && !candidate_clipped_; ++at) {
        if (!work_.take()) return false;
        const auto site = in_.bank->marker_sites[row.right + at];
        if (!site || site > in_.original.sites)
          return fail(err_, errc::invalid_graph, site, "topology cutoff selected marker has a foreign coordinate");
        const auto group = basis_.site_group[site - 1];
        if (group == UINT64_MAX || basis_.groups[group].count != 2)
          return fail(err_, errc::invalid_graph, site, "topology cutoff selected marker is not binary");
        if (!add_candidate(site, binary_side(basis_, group), limit)) return false;
      }
    }
  }
  for (size_t i = 0; i < in_.candidate_count && !candidate_clipped_; ++i) {
    if (!work_.take()) return false;
    const auto site = in_.candidate_sites[i];
    if (!site || site > in_.original.sites)
      return fail(err_, errc::invalid_graph, site, "topology cutoff proposal uses a foreign site");
    const auto group = basis_.site_group[site - 1];
    if (group == UINT64_MAX || basis_.groups[group].count != 2)
      return fail(err_, errc::invalid_graph, site, "topology cutoff proposal is not an original binary column");
    if (!add_candidate(site, binary_side(basis_, group), limit)) return false;
  }
  if (in_.binding_ranges) {
    const auto& structure = *in_.structure;
    const auto cuts = structure.cuts.size() / result_.words;
    for (const auto& clause : structure.clauses) {
      if (candidate_clipped_) break;
      if (!work_.take()) return false;
      if (!clause.right_debit || clause.left_cut >= cuts || clause.right_cut >= cuts) continue;
      if (clause.left >= in_.block_count || clause.right >= in_.block_count)
        return fail(err_, errc::invalid_graph, clause.left, "topology cutoff binding leaves its partition");
      // When one side cannot pay its threshold at this cutoff, check the
      // associated split early. A hint never changes either priced arm.
      if (in_.binding_ranges[clause.left].maximum < clause.left_debit &&
          !add_candidate(0, structure.cuts.data() + clause.left_cut * result_.words, limit)) return false;
      if (in_.binding_ranges[clause.right].maximum < clause.right_debit &&
          !add_candidate(0, structure.cuts.data() + clause.right_cut * result_.words, limit)) return false;
    }
  }
  for (size_t at = 0; at < in_.mask_count && !candidate_clipped_; ++at) {
    if (!add_candidate(0, in_.candidate_masks + at * result_.words, limit)) return false;
  }
  if (!in_.candidate_count) {
    for (size_t group = 0; group < basis_.groups.size() && !candidate_clipped_; ++group) {
      if (!work_.take()) return false;
      if (basis_.groups[group].count == 2 &&
          !add_candidate(basis_.groups[group].site, binary_side(basis_, group), limit))
        return false;
    }
  }
  return true;
}

bool reprice_model::projected_price(const priced_group& group, const topology_reprice_scope& current,
                                   uint64_t& lower) noexcept {
  const auto* coordinates = coordinates_.data() + group.sites;
  if (!work_.take(group.count)) return false;
  uint64_t sum{};
  for (size_t i = 0; i < group.count; ++i) {
    if (!accumulate(site_price(coordinates[i]), 1, sum, err_)) return false;
  }
  lower = sum > group.strengthened ? sum : group.strengthened;
  if (group.count <= 1) return true;
  uint64_t copies{}, distinct{}, bound{};
  if (!debit_repeated(projections_.all.data() + group.labels, group.distinct, basis_.leaves,
                      current, cells_, scratch_, work_, copies, distinct, err_)) return false;
  if (!checked_add(group.floor, copies, bound))
    return fail(err_, errc::overflow, group.floor, "topology cutoff repeated-genotype floor overflow");
  if (bound > lower) lower = bound;
  if (distinct > lower) lower = distinct;
  if (!remaining_.resize(group.count, err_) || !work_.take(group.count)) return false;
  size_t keep{};
  for (size_t i = 0; i < group.count; ++i) {
    const auto site = coordinates[i];
    const auto id = basis_.site_group[site - 1];
    if (id == UINT64_MAX || !omitted_[id]) remaining_[keep++] = site;
  }
  if (keep == group.count) return true;
  residual_projection_.all.clear();
  size_t offset{}, count{};
  if (!residual_projection_.append(in_.original, remaining_.data(), keep, work_, offset, count, err_) ||
      !debit_repeated(residual_projection_.all.data() + offset, count, basis_.leaves, current,
                      cells_, scratch_, work_, copies, distinct, err_))
    return false;
  uint64_t paid{};
  if (!checked_mul(group.count - keep, 2, paid) || !checked_add(distinct, paid, bound))
    return fail(err_, errc::overflow, group.floor, "topology cutoff separated binary floor overflows");
  if (bound > lower) lower = bound;
  return true;
}

bool reprice_model::price_partition(const topology_reprice_scope& current, uint64_t& lower) noexcept {
  lower = 0;
  if (!work_.take(in_.original.sites)) return false;
  for (size_t site = 0; site < in_.original.sites; ++site) {
    if (uncovered_[site] && !accumulate(site_price(site + 1), 1, lower, err_)) return false;
  }
  for (size_t i = 0; i < blocks_.size(); ++i) {
    if (!projected_price(blocks_[i], current, block_prices_[i]) ||
        !accumulate(block_prices_[i], 1, lower, err_)) return false;
  }
  ++result_.partition_prices;
  return true;
}

bool reprice_model::threshold_arms(const topology_structure_clause& clause,
                                    const topology_reprice_scope& current,
                                    bool& left, bool& right) noexcept {
  left = true;
  right = clause.right_debit != 0;
  if (right && clause.rule == topology_structure_rule::split_opposite &&
      clause.left_cut < in_.structure->cuts.size() / result_.words) {
    // The checked left payment follows omission of an opposite split.
    return compare_known_cut(in_.structure->cuts.data() + clause.left_cut * result_.words,
                             current, result_.words, work_, right, left);
  }
  return true;
}

bool reprice_model::price_scoped_surplus(const topology_reprice_scope& current,
                                          uint64_t partition, uint64_t& lower) noexcept {
  if (!use_scoped_surplus_ || lower > in_.cutoff) return true;
  const auto& original = *in_.structure;
  const auto paid = [&](size_t block) noexcept { return block_prices_[block] - blocks_[block].floor; };
  const auto remaining = [](uint64_t total, uint64_t already) noexcept {
    return total > already ? total - already : 0;
  };
  scoped_ranks_.clear();
  scoped_clauses_.clear();
  if (!work_.take(original.ranks.size()) || !work_.take(original.clauses.size())) return false;
  for (const auto& rank : original.ranks) {
    if (rank.left >= rank.right || rank.right >= blocks_.size())
      return fail(err_, errc::invalid_graph, rank.right, "scoped topology rank leaves its original partition");
    const auto debit = remaining(remaining(rank.rank, paid(rank.left)), paid(rank.right));
    if (debit && !scoped_ranks_.push({rank.left, rank.right, debit}, err_)) return false;
  }
  for (const auto& clause : original.clauses) {
    if (clause.left >= blocks_.size() || (clause.right_debit && clause.right >= blocks_.size()))
      return fail(err_, errc::invalid_graph, clause.left, "scoped topology clause leaves its original partition");
    bool left{}, right{};
    if (!threshold_arms(clause, current, left, right)) return false;
    const auto a = left ? remaining(clause.left_debit, paid(clause.left)) : 0;
    const auto b = right ? remaining(clause.right_debit, paid(clause.right)) : 0;
    if ((left && !a) || (right && !b)) continue;
    if (a) {
      if (!scoped_clauses_.push({clause.left, a, clause.right, b}, err_)) return false;
    } else if (b && !scoped_clauses_.push({clause.right, b, 0, 0}, err_)) {
      return false;
    }
  }
  if (scoped_ranks_.empty() && scoped_clauses_.empty()) return true;
  const topology_surplus_input model{block_prices_.data(), blocks_.size(),
                                      scoped_ranks_.data(), scoped_ranks_.size(),
                                      scoped_clauses_.data(), scoped_clauses_.size()};
  topology_surplus_result priced{memory_};
  constexpr topology_surplus_limits limits{8, false};
  constexpr uint64_t work_slice = 80'000;
  const auto limit = work_.limit;
  const bool sliced = work_slice < limit - work_.used;
  if (sliced) work_.limit = work_.used + work_slice;
  const auto complete = solve_topology_surplus(model, limits, memory_, work_, priced, err_);
  work_.limit = limit;
  if (!complete) {
    if (sliced && work_.stop == topology_bound_stop::work_limit && err_.code == errc::none)
      work_.stop = topology_bound_stop::none;
    else if (work_.stop == topology_bound_stop::none && err_.code == errc::resource_limit)
      err_ = {};
    else return false;
  }
  if (!priced.report.available || priced.report.lower <= priced.report.intrinsic) return true;
  // The transformed model prices only the packed partition. The original
  // singleton contribution outside those blocks stays disjoint.
  if (!accumulate(priced.report.lower - priced.report.intrinsic, 1, partition, err_)) return false;
  if (partition > lower) lower = partition;
  return true;
}

bool reprice_model::price_weighted(const topology_reprice_scope& current, uint64_t& lower) noexcept {
  if (weighted_.empty()) return true;
  uint64_t total{};
  if (!work_.take(residual_.size())) return false;
  for (size_t site = 0; site < residual_.size(); ++site) {
    if (residual_[site] && !accumulate(site_price(site + 1), residual_[site], total, err_)) return false;
  }
  const auto& bank = *in_.bank;
  for (size_t at = 0; at < weighted_.size(); ++at) {
    const auto& selected = weighted_[at];
    const auto& row = bank.rows[in_.selection[at].row];
    uint64_t value{};
    if (selected.group != absent) {
      uint64_t price{};
      if (!projected_price(terms_[selected.group], current, price) ||
          !accumulate(price, selected.group_weight, value, err_)) return false;
    } else {
      if (!work_.take(row.count)) return false;
      for (size_t i = 0; i < row.count; ++i) {
        if (!accumulate(site_price(bank.coordinates[row.first + i].site),
                        weights_[selected.first + i], value, err_)) return false;
      }
    }
    if (selected.use_block_prices && !price_block_parts(row, selected, value)) return false;
    if (row.kind == topology_weight_kind::threshold &&
        !price_threshold(row, selected, current, value)) return false;
    if (!accumulate(value > selected.scaled_anchor ? value : selected.scaled_anchor, 1, total, err_))
      return false;
  }
  const auto ceiling = total / scale_ + (total % scale_ != 0);
  if (ceiling > lower) lower = ceiling;
  ++result_.weighted_prices;
  return true;
}

bool reprice_model::price_block_parts(const topology_weight_row& row, const selected_price& selected,
                                      uint64_t& lower) noexcept {
  uint64_t price = block_prices_[row.left];
  if (row.kind == topology_weight_kind::markers) {
    if (!work_.take(row.witness)) return false;
    for (size_t i = 0; i < row.witness; ++i) {
      if (!accumulate(site_price(in_.bank->marker_sites[row.right + i]), 1, price, err_)) return false;
    }
  } else if (!work_.take() || !accumulate(block_prices_[row.right], 1, price, err_)) return false;
  uint64_t scaled_price{};
  if (!accumulate(price, selected.group_weight, scaled_price, err_)) return false;
  if (scaled_price > lower) lower = scaled_price;
  return true;
}

bool reprice_model::price_threshold(const topology_weight_row& row, const selected_price& selected,
                                    const topology_reprice_scope& current, uint64_t& lower) noexcept {
  if (!in_.structure || row.witness >= in_.structure->clauses.size()) return true;
  const auto& clause = in_.structure->clauses[row.witness];
  if (!clause.right_debit) return true;
  const auto a = row.left, b = row.right;
  const bool direct = a == clause.left && b == clause.right;
  const bool reversed = a == clause.right && b == clause.left;
  if (!work_.take(row.count) || !work_.take()) return false;
  if ((!direct && !reversed) || a >= blocks_.size() || b >= blocks_.size() ||
      a >= in_.structure->blocks.size() || b >= in_.structure->blocks.size() || !clause.left_debit)
    return fail(err_, errc::invalid_graph, row.witness, "topology cutoff weighted clause does not match the structural proof");
  const auto& x = blocks_[a];
  const auto& y = blocks_[b];
  if (row.count != x.count + y.count || x.floor != in_.structure->blocks[a].lower ||
      y.floor != in_.structure->blocks[b].lower)
    return fail(err_, errc::invalid_graph, row.witness, "topology cutoff clause changes its coordinate domain");
  uint64_t weights[2]{};
  bool seen[2]{};
  for (size_t i = 0; i < row.count; ++i) {
    const auto site = in_.bank->coordinates[row.first + i].site;
    bool first = false, second = false;
    if (!work_.take(x.count) || !work_.take(y.count)) return false;
    for (size_t j = 0; j < x.count; ++j) first |= coordinates_[x.sites + j] == site;
    for (size_t j = 0; j < y.count; ++j) second |= coordinates_[y.sites + j] == site;
    const auto arm = first ? 0u : 1u;
    const auto coefficient = weights_[selected.first + i];
    if (first == second || (seen[arm] && weights[arm] != coefficient))
      return fail(err_, errc::invalid_graph, site, "topology cutoff clause coefficient has foreign ownership");
    seen[arm] = true;
    weights[arm] = coefficient;
  }
  bool left_may_pay{}, right_may_pay{};
  if (!threshold_arms(clause, current, left_may_pay, right_may_pay)) return false;
  if (!direct) {
    const bool saved = left_may_pay;
    left_may_pay = right_may_pay;
    right_may_pay = saved;
  }
  uint64_t force_left{}, force_right{};
  if (!checked_add(x.floor, direct ? clause.left_debit : clause.right_debit, force_left) ||
      !checked_add(y.floor, direct ? clause.right_debit : clause.left_debit, force_right))
    return fail(err_, errc::overflow, row.witness, "topology cutoff clause absolute price overflows");
  uint64_t best = UINT64_MAX;
  if (left_may_pay) {
    uint64_t total{};
    if (!accumulate(force_left > block_prices_[a] ? force_left : block_prices_[a], weights[0], total, err_) ||
        !accumulate(block_prices_[b], weights[1], total, err_))
      return false;
    best = total;
  }
  if (right_may_pay) {
    uint64_t total{};
    if (!accumulate(block_prices_[a], weights[0], total, err_) ||
        !accumulate(force_right > block_prices_[b] ? force_right : block_prices_[b], weights[1], total, err_))
      return false;
    if (total < best) best = total;
  }
  if (best != UINT64_MAX && best > lower) lower = best;
  return true;
}

bool reprice_model::apply_network_floor(const priced_group& group, uint64_t floor) noexcept {
  const auto lift = [&](buffer<priced_group>& groups) noexcept {
    for (auto& term : groups) {
      if (!work_.take()) return false;
      if (term.count != group.count || term.strengthened >= floor) continue;
      bool equal = true;
      for (size_t i = 0; i < group.count && equal; ++i) {
        if (!work_.take(term.count)) return false;
        bool present{};
        for (size_t j = 0; j < term.count; ++j)
          present |= coordinates_[group.sites + i] == coordinates_[term.sites + j];
        equal = present;
      }
      if (equal) term.strengthened = floor;
    }
    return true;
  };
  return lift(blocks_) && lift(terms_);
}

bool reprice_model::try_network(const priced_group& group, const topology_reprice_scope& checked,
                               size_t block, size_t weighted_row, bool& strengthened) noexcept {
  topology_counted_block counted{memory_};
  topology_network_family family{memory_};
  topology_network_scope_report report{};
  const auto* sites = coordinates_.data() + group.sites;
  const bool original = weighted_row == absent;
  const bool next_floor = original && (!in_.binding_ranges || in_.binding_ranges[block].maximum);
  // The graph checker leaves the next floor open when the exact floor
  // exclusion needed a coherent spanning-tree test.
  const auto scope_check = !next_floor || group.network_hint ? topology_network_scope_check::coherent
                                                           : topology_network_scope_check::independent;
  constexpr uint64_t allowance = 6'000'000;
  const auto global = work_.limit;
  const auto local = allowance < global - work_.used;
  if (local) work_.limit = work_.used + allowance;
  const auto tested = [&]() noexcept {
    if (!count_topology_block(in_.original, sites, group.count, memory_, work_, counted, err_)) return false;
    if (counted.lower > group.floor) return true;
    if (!enumerate_topology_networks(counted, group.count, group.floor, memory_, work_, family, err_))
      return false;
    if (!family.complete) return true;
    return check_topology_network_scope(counted, group.count, family,
      {checked.required, checked.forbidden, checked.required_count, checked.forbidden_count}, next_floor,
      memory_, work_, report, err_, {}, scope_check);
  }();
  work_.limit = global;
  ++result_.network_checks;
  result_.network_revisits += group.network_hint;
  if (!tested) {
    ++result_.network_capped;
    if (local && work_.stop == topology_bound_stop::work_limit && err_.code == errc::none) {
      work_.stop = topology_bound_stop::none;
    } else if (work_.stop == topology_bound_stop::none && err_.code == errc::resource_limit) {
      err_ = {};
    } else return false;
  } else if (family.cap != topology_network_cap::none || report.cap != topology_network_cap::none ||
             report.spanning_capped) {
    ++result_.network_capped;
  }
  if (report.exact_complete && report.exact_excluded && report.lower > group.strengthened) {
    if (!work_.take() || !result_.catalogues.reserve(result_.catalogues.size() + 1, err_) ||
        !apply_network_floor(group, report.lower) ||
        !result_.catalogues.push({block, checked.required_count, checked.forbidden_count,
                                  report.lower, report.exact_tested,
                                  report.repeat_tested + report.distinct_tested, weighted_row,
                                  report.spanning_excluded}, err_))
      return false;
    strengthened = true;
  }
  return true;
}

bool reprice_model::network_stage(bool& strengthened) noexcept {
  strengthened = false;
  const auto checked = scope();
  if (!checked.required_count && !checked.forbidden_count) return true;
  buffer<uint8_t> inspected{memory_, true};
  if (!work_.take(blocks_.size()) || !inspected.resize(blocks_.size(), err_)) return false;
  const topology_network_limits network_limits{};
  const auto tight = [&](size_t i) noexcept {
    const auto& group = blocks_[i];
    return in_.binding_ranges && !in_.binding_ranges[i].maximum && group.distinct &&
        group.floor >= group.distinct - 1 && group.floor - (group.distinct - 1) <= network_limits.unseen;
  };
  const auto priority = [&](size_t i) noexcept {
    return blocks_[i].network_hint ? 2 : int(tight(i));
  };
  // A checked zero-surplus binding needs only one extra change. Give cheap
  // complete catalogs more opportunities before opening the large groups.
  const size_t original_trials = in_.binding_ranges ? 12 : 4;
  for (size_t attempt = 0; attempt < original_trials; ++attempt) {
    size_t best = absent;
    int best_priority = -1;
    for (size_t i = 0; i < blocks_.size(); ++i) {
      if (!work_.take()) return false;
      if (inspected[i] || blocks_[i].count < 2 || blocks_[i].strengthened != blocks_[i].floor)
        continue;
      const auto rank = priority(i);
      if (rank > best_priority ||
          (rank == best_priority && (rank ? blocks_[i].distinct < blocks_[best].distinct
                                          : blocks_[i].floor > blocks_[best].floor))) {
        best = i;
        best_priority = rank;
      }
    }
    if (best == absent) break;
    inspected[best] = 1;
    if (!try_network(blocks_[best], checked, best, absent, strengthened)) return false;
    if (tight(best) && blocks_[best].strengthened > blocks_[best].floor) return true;
  }

  // Only unit-coordinate projections carry a parsimony score at this
  // interface. Borrow the selected ledger's capacity when repricing one.
  if (!automatic_ || weighted_.empty()) return true;
  inspected.clear();
  if (!work_.take(weighted_.size()) || !inspected.resize(weighted_.size(), err_)) return false;
  for (size_t attempt = 0; attempt < 4; ++attempt) {
    size_t best = absent;
    uint64_t best_unseen{};
    for (size_t i = 0; i < weighted_.size(); ++i) {
      if (!work_.take()) return false;
      const auto& selected = weighted_[i];
      if (inspected[i] || selected.group == absent) continue;
      const auto& group = terms_[selected.group];
      if (group.count < 2 || group.count > topology_projected_block::capacity || !group.distinct ||
          group.floor < group.distinct - 1 || group.strengthened != group.floor) continue;
      const auto unseen = group.floor - (group.distinct - 1);
      if (unseen > network_limits.unseen) continue;
      if (best != absent) {
        const auto& prior = weighted_[best];
        const auto& incumbent = terms_[prior.group];
        if (group.network_hint != incumbent.network_hint) {
          if (!group.network_hint) continue;
        } else if (selected.group_weight < prior.group_weight ||
                   (selected.group_weight == prior.group_weight &&
                    (unseen > best_unseen || (unseen == best_unseen && group.distinct >= incumbent.distinct)))) {
          continue;
        }
      }
      best = i;
      best_unseen = unseen;
    }
    if (best == absent) break;
    inspected[best] = 1;
    if (!try_network(terms_[weighted_[best].group], checked, absent, in_.selection[best].row, strengthened))
      return false;
  }
  return true;
}

bool reprice_model::price(uint64_t& lower, bool deep) noexcept {
  const auto current = scope();
  if (!cells_.prepare(basis_.leaves, current, work_, err_) ||
      !price_site_groups(basis_, current, prices_, omitted_, work_, err_))
    return false;
  if (deep && current.required_count) {
    if (!price_topology_cutoff_palettes(basis_, current, prices_, memory_, work_, err_)) return false;
    ++result_.palette_prices;
  }
  uint64_t partition{};
  if (!price_partition(current, partition)) return false;
  lower = partition;
  if (automatic_ && in_.binding_ranges && lower <= in_.cutoff) {
    if (!work_.take(blocks_.size())) return false;
    for (size_t i = 0; i < blocks_.size(); ++i) {
      // These ranges come from the verified optimum at this exact
      // cutoff. A conditional payment outside a range is impossible.
      if (block_prices_[i] - blocks_[i].floor > in_.binding_ranges[i].maximum) {
        lower = in_.cutoff + 1;
        return true;
      }
    }
  }
  return price_weighted(current, lower) && price_scoped_surplus(current, partition, lower);
}

bool reprice_model::price_arm(const uint64_t* mask, bool present, uint64_t& lower, bool deep) noexcept {
  auto& side = present ? result_.required : result_.forbidden;
  const auto prior = side.size();
  if (!append_words(side, mask, result_.words, work_, err_)) return false;
  const auto complete = price(lower, deep);
  side.resize(prior, err_);
  return complete;
}

bool reprice_model::test_candidates(size_t pair_cap, bool deep, bool& admitted, bool& exhausted) noexcept {
  const auto stride = result_.words;
  admitted = false;
  exhausted = true;
  for (size_t at = 0; at < candidate_sites_.size(); ++at) {
    const auto i = automatic_ ? size_t(order_[at]) : at;
    const auto* cut = result_.cuts.data() + i * stride;
    const auto current = scope();
    bool may_present{}, may_omit{};
    if (!compare_known_cut(cut, current, stride, work_, may_present, may_omit)) return false;
    if (!may_present || !may_omit) continue;
    if (result_.checks == pair_cap) {
      exhausted = false;
      return true;
    }
    uint64_t yes{}, no{};
    if (!price_arm(cut, true, yes, deep) || !price_arm(cut, false, no, deep)) return false;
    if (!work_.take()) return false;
    if (result_.cases.size() == result_.cases.capacity()) {
      const auto count = result_.cases.size();
      if (count > SIZE_MAX / 2)
        return fail(err_, errc::overflow, count, "topology cutoff case storage overflow");
      if (!work_.take(count) || !result_.cases.reserve(count ? count * 2 : 16, err_)) return false;
    }
    auto decision = topology_reprice_admission::neither;
    if (yes > in_.cutoff && no > in_.cutoff) {
      decision = topology_reprice_admission::excluded;
    } else if (yes > in_.cutoff) {
      if (!append_words(result_.forbidden, cut, stride, work_, err_)) return false;
      decision = topology_reprice_admission::forbidden;
    } else if (no > in_.cutoff) {
      if (!append_words(result_.required, cut, stride, work_, err_)) return false;
      decision = topology_reprice_admission::required;
    }
    if (!result_.cases.push({candidate_sites_[i], i * stride, yes, no, current.required_count,
                             current.forbidden_count, decision, deep, result_.catalogues.size()}, err_))
      return false;
    if (automatic_) probes_[i] = yes < no ? cut_probe{yes, no} : cut_probe{no, yes};
    ++result_.checks;
    admitted |= decision != topology_reprice_admission::neither;
    if (decision == topology_reprice_admission::excluded) {
      result_.lower = in_.cutoff + 1;
      result_.excluded = result_.complete = true;
      return true;
    }
  }
  return true;
}

bool reprice_model::order_candidates() noexcept {
  const auto compare = [](void* opaque, uint64_t a, uint64_t b, int& cmp) noexcept {
    const auto& model = *static_cast<const reprice_model*>(opaque);
    if (!model.work_.take()) return false;
    const auto x = model.probes_[a], y = model.probes_[b];
    if (x.weaker != y.weaker) cmp = x.weaker > y.weaker ? -1 : 1;
    else if (x.stronger != y.stronger) cmp = x.stronger > y.stronger ? -1 : 1;
    else cmp = a < b ? -1 : int(a != b);
    return true;
  };
  return order_.size() < 2 || ogi::controlled_fallible_sort_u64(order_.data(), order_.size(), compare,
                                                               this, {&work_, charge_swap});
}

bool reprice_model::run_automatic(const topology_reprice_limits& limits) noexcept {
  if (!work_.take(candidate_sites_.size()) || !order_.resize(candidate_sites_.size(), err_) ||
      !probes_.resize(candidate_sites_.size(), err_)) return false;
  for (size_t i = 0; i < order_.size(); ++i) order_[i] = i;
  if (use_scoped_surplus_ &&
      (!work_.take(in_.structure->ranks.size()) || !work_.take(in_.structure->clauses.size()) ||
       !scoped_ranks_.reserve(in_.structure->ranks.size(), err_) ||
       !scoped_clauses_.reserve(in_.structure->clauses.size(), err_))) return false;
  size_t network_required{}, network_forbidden{};
  bool tried_deep = false;
  for (size_t round = 0; round < limits.rounds; ++round) {
    const auto current = scope();
    const bool changed = current.required_count != network_required || current.forbidden_count != network_forbidden;
    bool strengthened{};
    if (limits.networks && changed) {
      // Price exact connector families as soon as propagation provides a
      // scope, before spending the remaining allowance on palette arms.
      if (!network_stage(strengthened)) return false;
      network_required = current.required_count;
      network_forbidden = current.forbidden_count;
    }
    const bool deep = limits.palettes && (round >= 2 || (round != 0 && !limits.networks));
    uint64_t parent_lower{};
    if (!price(parent_lower, deep)) return false;
    result_.scope_lower = parent_lower;
    if (parent_lower > in_.cutoff) {
      result_.lower = in_.cutoff + 1;
      result_.excluded = result_.complete = true;
      return true;
    }
    if (result_.checks == limits.pairs) return true;
    if (round && !order_candidates()) return false;
    bool admitted{}, exhausted{};
    const auto global = work_.limit;
    const auto remaining = global - work_.used;
    // Secure a later focused pass over the strongest observed arms even
    // when the first palette sweep is too expensive to finish.
    const auto portion = round < 2 ? remaining / 3 : remaining / 2;
    const auto sliced = round + 1 < limits.rounds && portion < remaining;
    if (sliced) work_.limit = work_.used + portion;
    const auto tested = test_candidates(limits.pairs, deep, admitted, exhausted);
    work_.limit = global;
    bool clipped = false;
    if (!tested) {
      if (!sliced || work_.stop != topology_bound_stop::work_limit || err_.code != errc::none)
        return false;
      work_.stop = topology_bound_stop::none;
      clipped = true;
    }
    ++result_.rounds;
    if (result_.excluded) return true;
    tried_deep |= deep && exhausted && !clipped;
    if (!admitted && !strengthened && !clipped && exhausted && (tried_deep || !limits.palettes)) {
      result_.complete = !candidate_clipped_ && !result_.network_capped;
      return true;
    }
  }
  return true;
}

bool reprice_model::run(const topology_reprice_limits& limits) noexcept {
  if (!original_columns(in_.original, basis_, memory_, work_, err_)) return false;
  result_.words = basis_.state_words;
  if (!result_.words)
    return fail(err_, errc::invalid_graph, 0, "topology cutoff cannot represent its named observations");
  if (!prepare_partition() || !prepare_selection() || !prepare_candidates(limits.cuts)) return false;
  automatic_ = limits.automatic_search;
  for (size_t i = 0; i < in_.network_hint_count; ++i) {
    if (!work_.take()) return false;
    const auto& hint = in_.network_hints[i];
    if (!hint.weighted) {
      if (hint.ordinal < blocks_.size()) blocks_[hint.ordinal].network_hint = true;
      continue;
    }
    for (size_t at = 0; at < weighted_.size(); ++at) {
      if (!work_.take()) return false;
      if (in_.selection[at].row == hint.ordinal && weighted_[at].group != absent) {
        terms_[weighted_[at].group].network_hint = true;
        break;
      }
    }
  }
  use_scoped_surplus_ = automatic_ && in_.structure && in_.structure->blocks.size() == blocks_.size() &&
      blocks_.size() <= 512 && in_.structure->ranks.size() <= 256 &&
      in_.structure->clauses.size() <= 256 &&
      (!in_.structure->ranks.empty() || !in_.structure->clauses.empty());
  if (use_scoped_surplus_ || (automatic_ && in_.binding_ranges)) {
    for (size_t i = 0; i < in_.block_count; ++i) {
      const auto& original = in_.structure->blocks[i];
      const auto& priced = in_.blocks[i];
      if (!work_.take(priced.block.count + 1)) return false;
      if (original.lower != priced.floor || original.block.count != priced.block.count)
        return fail(err_, errc::invalid_graph, i, "scoped topology surplus changes its original partition");
      for (size_t at = 0; at < priced.block.count; ++at) {
        if (original.block.sites[at] != priced.block.sites[at])
          return fail(err_, errc::invalid_graph, i, "scoped topology surplus changes its original coordinates");
      }
    }
  }
  if (automatic_) return run_automatic(limits);
  for (size_t round = 0; round < limits.rounds; ++round) {
    const bool deep = limits.palettes && round != 0;
    bool strengthened{};
    if (limits.networks && round >= (limits.palettes ? 2 : 1) &&
        !network_stage(strengthened)) return false;
    uint64_t parent_lower{};
    if (!price(parent_lower, deep)) return false;
    result_.scope_lower = parent_lower;
    if (parent_lower > in_.cutoff) {
      result_.lower = in_.cutoff + 1;
      result_.excluded = result_.complete = true;
      return true;
    }
    bool admitted{}, exhausted{};
    if (!test_candidates(limits.pairs, deep, admitted, exhausted)) return false;
    ++result_.rounds;
    if (result_.excluded) return true;
    if (!exhausted || (!admitted && !strengthened && (deep || !limits.palettes) &&
                       (!limits.networks || round >= (limits.palettes ? 2 : 1)))) {
      result_.complete = exhausted && !candidate_clipped_ && !result_.network_capped;
      return true;
    }
  }
  return true;
}

} // namespace

bool prove_topology_reprice(const topology_reprice_input& in, const topology_reprice_limits& limits,
                            memory_budget& memory, topology_bound_meter& work,
                            topology_reprice_result& result, error& err) noexcept {
  if (in.cutoff == UINT64_MAX || in.original.leaves >= SIZE_MAX ||
      (in.block_count && !in.blocks) || (in.candidate_count && !in.candidate_sites) ||
      (in.mask_count && !in.candidate_masks) || (in.selection_count && (!in.bank || !in.selection)) ||
      (in.network_hint_count && !in.network_hints) ||
      (in.binding_ranges && (!in.structure || in.structure->blocks.size() != in.block_count)) ||
      !result.cases.empty() || !result.cuts.empty() || !result.required.empty() || !result.forbidden.empty() ||
      !result.catalogues.empty())
    return fail(err, errc::invalid_graph, in.cutoff, "invalid topology cutoff repricing input or destination");
  const auto stride = size_t(in.original.leaves) / 64 + 1;
  if (in.mask_count > SIZE_MAX / stride)
    return fail(err, errc::overflow, in.mask_count, "topology cutoff mask proposals overflow");
  result.cutoff = in.cutoff;
  reprice_model run{in, memory, work, result, err};
  return run.run(limits);
}

} // namespace matsen::topology_certify_detail
