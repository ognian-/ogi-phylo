#include "topology_certify_weighted.hpp"

#include "topology_certify_block_count.hpp"
#include "topology_certify_reprice.hpp"
#include "topology_certify_structure.hpp"
#include <ogi/fallible_sort_u64.hpp>

namespace matsen {
namespace {

using fraction = topology_weight_fraction;
using wide = unsigned __int128;
constexpr fraction zero{}, one{1, 1};

int compare(fraction a, fraction b) noexcept {
  const auto left = wide{a.numerator} * b.denominator;
  const auto right = wide{b.numerator} * a.denominator;
  return left < right ? -1 : int(left != right);
}

bool valid(fraction a) noexcept { return a.denominator != 0; }

bool same_basis(const topology_weighted_bank& bank, topology_bound_input input) noexcept {
  return bank.initialized && bank.basis.columns == input.columns &&
         bank.basis.sites == input.sites && bank.basis.leaves == input.leaves;
}

class ratios {
  topology_bound_meter& work_;
  error& err_;

  bool reduce(wide numerator, wide denominator, fraction& value) noexcept {
    if (!denominator) return fail(err_, errc::invalid_graph, 0, "zero original-column coefficient denominator");
    if (!numerator) {
      value = zero;
      return true;
    }
    auto a = numerator, b = denominator;
    while (b) {
      if (!work_.take()) return false;
      const auto rest = a % b;
      a = b;
      b = rest;
    }
    numerator /= a;
    denominator /= a;
    if (numerator > UINT64_MAX || denominator > UINT64_MAX)
      return fail(err_, errc::overflow, 0, "original-column rational exceeds its exact representation");
    value = {uint64_t(numerator), uint64_t(denominator)};
    return true;
  }

 public:
  ratios(topology_bound_meter& work, error& err) noexcept : work_{work}, err_{err} {}

  bool add(fraction a, fraction b, fraction& value) noexcept {
    if (!work_.take()) return false;
    const auto left = wide{a.numerator} * b.denominator;
    const auto right = wide{b.numerator} * a.denominator;
    if (left > ~wide{0} - right)
      return fail(err_, errc::overflow, 0, "original-column rational addition overflows");
    return reduce(left + right, wide{a.denominator} * b.denominator, value);
  }

  bool subtract(fraction a, fraction b, fraction& value) noexcept {
    if (!work_.take()) return false;
    const auto left = wide{a.numerator} * b.denominator;
    const auto right = wide{b.numerator} * a.denominator;
    if (left < right)
      return fail(err_, errc::invalid_graph, 0, "negative original-column rational");
    return reduce(left - right, wide{a.denominator} * b.denominator, value);
  }

  bool multiply(fraction a, fraction b, fraction& value) noexcept {
    return work_.take() && reduce(wide{a.numerator} * b.numerator, wide{a.denominator} * b.denominator, value);
  }
};

uint64_t ceiling(fraction a) noexcept {
  return a.numerator / a.denominator + uint64_t(a.numerator % a.denominator != 0);
}

bool row_view(const topology_weighted_bank& bank, size_t index, const topology_weight_row*& row,
              error& err) noexcept {
  if (index >= bank.rows.size())
    return fail(err, errc::invalid_graph, index, "weighted selector references an unknown row");
  row = &bank.rows[index];
  if (!row->count || row->first > bank.coordinates.size() ||
      row->count > bank.coordinates.size() - row->first || !valid(row->excess))
    return fail(err, errc::invalid_graph, index, "malformed original-column inequality");
  return true;
}

bool row_valid(const topology_weighted_bank& bank, const topology_weight_row& row,
               topology_bound_meter& work, error& err) noexcept {
  uint64_t before{};
  for (size_t i = 0; i < row.count; ++i) {
    if (!work.take()) return false;
    const auto& cell = bank.coordinates[row.first + i];
    if (cell.site <= before || cell.site > bank.singleton.size() ||
        !valid(cell.factor) || !cell.factor.numerator)
      return fail(err, errc::invalid_graph, cell.site, "invalid original-column inequality coordinate");
    before = cell.site;
  }
  return true;
}

bool block_baseline(const topology_weighted_bank& bank, const uint64_t* sites, size_t count,
                    uint64_t& base, topology_bound_meter& work, error& err) noexcept {
  base = 0;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    if (!sites[i] || sites[i] > bank.singleton.size())
      return fail(err, errc::invalid_graph, sites[i], "weighted block coordinate outside the basis");
    if (!checked_add(base, bank.singleton[size_t(sites[i] - 1)], base))
      return fail(err, errc::overflow, sites[i], "weighted block baseline overflows");
  }
  return true;
}

bool block_excess(const topology_weighted_bank& bank, const uint64_t* sites, size_t count,
                  uint64_t lower, uint64_t& excess, topology_bound_meter& work, error& err) noexcept {
  uint64_t base{};
  if (!block_baseline(bank, sites, count, base, work, err)) return false;
  excess = lower > base ? lower - base : 0;
  return true;
}

template<class T>
bool grow_for(buffer<T>& values, size_t pending, topology_bound_meter& work, error& err) noexcept {
  if (pending > SIZE_MAX - values.size())
    return fail(err, errc::overflow, pending, "weighted portfolio extent overflows");
  const auto needed = values.size() + pending;
  if (needed <= values.capacity()) return true;
  const auto old = values.capacity();
  const auto preferred = old && old <= SIZE_MAX / 2 ? old * 2 : 16;
  return work.take(values.size()) && values.reserve(preferred >= needed ? preferred : needed, err);
}

bool sorted_insert(topology_weight_coordinate* coordinates, size_t& count, uint64_t site,
                   fraction factor, topology_bound_meter& work, error& err) noexcept {
  auto at = count;
  while (at) {
    if (!work.take()) return false;
    const auto prior = coordinates[at - 1].site;
    if (prior == site) return fail(err, errc::invalid_graph, site, "overlapping original proof domains");
    if (prior < site) break;
    coordinates[at] = coordinates[at - 1];
    --at;
  }
  coordinates[at] = {site, factor};
  ++count;
  return true;
}

bool add_block_sites(const uint64_t* sites, size_t size, fraction factor,
                     topology_weight_coordinate* out, size_t& count, topology_bound_meter& work,
                     error& err) noexcept {
  if (!sites || !size)
    return fail(err, errc::invalid_graph, 0, "empty weighted proof domain");
  for (size_t i = 0; i < size; ++i)
    if (!work.take() || !sorted_insert(out, count, sites[i], factor, work, err)) return false;
  return true;
}

bool site_floor(const topology_bound_column& column, uint64_t leaves, size_t site,
                topology_bound_meter& work, uint8_t& floor, error& err) noexcept {
  const auto concrete = [](uint8_t mask) noexcept { return mask && mask <= 8 && !(mask & (mask - 1)); };
  if (!work.take()) return false;
  auto states = column.reference_mask;
  if (!concrete(states) || (column.size && !column.deviations) || column.size > leaves)
    return fail(err, errc::invalid_graph, site, "invalid original weighted column");
  uint64_t last{};
  for (size_t j = 0; j < column.size; ++j) {
    if (!work.take()) return false;
    const auto& value = column.deviations[j];
    if (!concrete(value.mask) || value.mask == column.reference_mask || value.leaf >= leaves ||
        (j && value.leaf <= last))
      return fail(err, errc::invalid_graph, site, "invalid named weighted-column deviation");
    states |= value.mask;
    last = value.leaf;
  }
  floor = uint8_t(__builtin_popcount(unsigned(states)) - 1);
  return true;
}

class packing_check {
  const topology_weighted_bank& bank_;
  topology_bound_meter& work_;
  error& err_;
  ratios arithmetic_;
  buffer<fraction> loads_;
  buffer<uint8_t> selected_;
  fraction total_;

 public:
  packing_check(const topology_weighted_bank& bank, memory_budget& memory,
                topology_bound_meter& work, error& err) noexcept
      : bank_{bank}, work_{work}, err_{err}, arithmetic_{work, err}, loads_{memory, true},
        selected_{memory, true}, total_{bank.baseline, 1} {}

  bool evaluate(topology_weight_slate_view slate) noexcept {
    if (!bank_.initialized || slate.size > bank_.rows.size() || (slate.size && !slate.data))
      return fail(err_, errc::invalid_graph, 0, "invalid weighted slate extent");
    if (!work_.take(bank_.singleton.size()) || !work_.take(bank_.rows.size()) ||
        !loads_.resize(bank_.singleton.size(), err_) || !selected_.resize(bank_.rows.size(), err_))
      return false;
    for (size_t i = 0; i < slate.size; ++i) {
      if (!work_.take()) return false;
      const auto& item = slate.data[i];
      const topology_weight_row* row{};
      if (!row_view(bank_, item.row, row, err_) || !row_valid(bank_, *row, work_, err_)) return false;
      if (selected_[item.row] || !valid(item.weight) || !item.weight.numerator)
        return fail(err_, errc::invalid_graph, item.row, "invalid or repeated positive weighted selector");
      selected_[item.row] = 1;
      for (size_t j = 0; j < row->count; ++j) {
        const auto cell = bank_.coordinates[row->first + j];
        auto& load = loads_[size_t(cell.site - 1)];
        fraction extra{};
        if (!arithmetic_.multiply(cell.factor, item.weight, extra) || !arithmetic_.add(load, extra, load))
          return false;
        if (compare(load, one) > 0)
          return fail(err_, errc::invalid_graph, cell.site, "weighted proof overallocates an original coordinate");
      }
      fraction contribution{};
      if (!arithmetic_.multiply(row->excess, item.weight, contribution) ||
          !arithmetic_.add(total_, contribution, total_)) return false;
    }
    return true;
  }

  bool check_dual(const topology_weight_fraction* proposal, fraction& dual) noexcept {
    dual = {bank_.baseline, 1};
    for (size_t site = 0; site < bank_.singleton.size(); ++site) {
      if (!valid(proposal[site]))
        return fail(err_, errc::invalid_graph, site + 1, "invalid original-column dual price");
      if (!arithmetic_.add(dual, proposal[site], dual)) return false;
    }
    for (size_t i = 0; i < bank_.rows.size(); ++i) {
      const topology_weight_row* row{};
      if (!row_view(bank_, i, row, err_) || !row_valid(bank_, *row, work_, err_)) return false;
      fraction credit{};
      for (size_t j = 0; j < row->count; ++j) {
        const auto cell = bank_.coordinates[row->first + j];
        fraction contribution{};
        if (!arithmetic_.multiply(proposal[size_t(cell.site - 1)], cell.factor, contribution) ||
            !arithmetic_.add(credit, contribution, credit)) return false;
      }
      if (compare(credit, row->excess) < 0)
        return fail(err_, errc::invalid_graph, i, "original-column dual misses a portfolio row");
    }
    if (compare(dual, total_) < 0)
      return fail(err_, errc::invalid_graph, 0, "original-column dual contradicts the checked packing");
    return true;
  }

  fraction total() const noexcept { return total_; }
  bool full(size_t site) const noexcept { return compare(loads_[site], one) == 0; }
  bool tight(size_t row) const noexcept { return selected_[row] != 0; }
};

bool include_lcm(uint64_t& a, uint64_t b, topology_bound_meter& work, error& err) noexcept {
  auto x = a, y = b;
  while (y) {
    if (!work.take()) return false;
    const auto next = x % y;
    x = y;
    y = next;
  }
  if (!x || !checked_mul(a / x, b, a))
    return fail(err, errc::overflow, 0, "weighted congruence denominator exceeds its exact representation");
  return true;
}

uint64_t product_mod(uint64_t a, uint64_t b, uint64_t modulus) noexcept {
  return uint64_t((wide{a} * b) % modulus);
}

uint64_t residue(int64_t value, uint64_t modulus) noexcept {
  if (value >= 0) return uint64_t(value) % modulus;
  const auto magnitude = uint64_t(-(value + 1)) + 1;
  const auto reduced = magnitude % modulus;
  return reduced ? modulus - reduced : 0;
}

uint64_t add_mod(uint64_t a, uint64_t b, uint64_t modulus) noexcept {
  return uint64_t((wide{a} + b) % modulus);
}

uint64_t scaled_term(fraction value, uint64_t scale, uint64_t multiplier, uint64_t modulus) noexcept {
  const auto integral = product_mod(value.numerator, scale / value.denominator, modulus);
  return product_mod(integral, multiplier, modulus);
}

} // namespace

bool initialize_topology_weighted(topology_bound_input input, topology_weighted_bank& bank,
                                 memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if ((!input.columns && input.sites) || !input.leaves)
    return fail(err, errc::invalid_graph, 0, "invalid weighted original basis");
  if (bank.initialized)
    return fail(err, errc::invalid_graph, 0, "weighted bank already owns a basis");
  buffer<uint8_t> singleton{memory};
  if (!work.take(input.sites) || !singleton.resize(input.sites, err)) return false;
  uint64_t baseline{};
  for (size_t i = 0; i < input.sites; ++i) {
    if (!site_floor(input.columns[i], input.leaves, i + 1, work, singleton[i], err)) return false;
    if (!checked_add(baseline, singleton[i], baseline))
      return fail(err, errc::overflow, i + 1, "weighted original-site baseline overflows");
  }
  bank.singleton = static_cast<buffer<uint8_t>&&>(singleton);
  bank.basis = input;
  bank.baseline = baseline;
  bank.initialized = true;
  return true;
}

bool append_topology_weighted(topology_weighted_bank& bank, const topology_weight_coordinate* cells, size_t size,
                             fraction excess, topology_weight_kind kind, uint64_t left, uint64_t right,
                             uint64_t witness, topology_bound_meter& work, error& err) noexcept {
  if (!bank.initialized || !size || !cells || !valid(excess))
    return fail(err, errc::invalid_graph, 0, "invalid weighted inequality");
  uint64_t previous{};
  for (size_t i = 0; i < size; ++i) {
    if (!work.take()) return false;
    const auto& cell = cells[i];
    if (cell.site <= previous || cell.site > bank.singleton.size() ||
        !valid(cell.factor) || !cell.factor.numerator)
      return fail(err, errc::invalid_graph, cell.site, "invalid or repeated weighted original coordinate");
    previous = cell.site;
  }
  const auto offset = bank.coordinates.size();
  if (!work.take(size) || !grow_for(bank.rows, 1, work, err) ||
      !grow_for(bank.coordinates, size, work, err) ||
      !bank.coordinates.resize(offset + size, err)) return false;
  for (size_t i = 0; i < size; ++i) bank.coordinates[offset + i] = cells[i];
  return bank.rows.push({offset, size, excess, kind, left, right, witness}, err);
}

bool append_topology_weighted_block(topology_weighted_bank& bank, const uint64_t* sites, size_t size,
                                   uint64_t lower, topology_weight_kind kind, uint64_t left,
                                   topology_bound_meter& work, error& err) noexcept {
  if (size > topology_projected_block::capacity)
    return fail(err, errc::invalid_graph, size, "weighted projection exceeds packed width");
  topology_weight_coordinate coordinates[topology_projected_block::capacity];
  size_t count{};
  uint64_t extra{};
  return add_block_sites(sites, size, one, coordinates, count, work, err) &&
         block_excess(bank, sites, size, lower, extra, work, err) &&
         append_topology_weighted(bank, coordinates, count, {extra, 1}, kind, left, 0, 0, work, err);
}

bool append_topology_weighted_rank(topology_weighted_bank& bank, const topology_projected_block& a,
                                  uint64_t floor_a, const topology_projected_block& b, uint64_t floor_b,
                                  uint64_t rank, uint64_t left, uint64_t right,
                                  topology_bound_meter& work, error& err) noexcept {
  if (a.count > topology_projected_block::capacity || b.count > topology_projected_block::capacity)
    return fail(err, errc::invalid_graph, 0, "weighted incidence projection exceeds packed width");
  topology_weight_coordinate coordinates[2 * topology_projected_block::capacity];
  size_t count{};
  uint64_t first{}, second{}, total{};
  if (!add_block_sites(a.sites, a.count, one, coordinates, count, work, err) ||
      !add_block_sites(b.sites, b.count, one, coordinates, count, work, err) ||
      !block_excess(bank, a.sites, a.count, floor_a, first, work, err) ||
      !block_excess(bank, b.sites, b.count, floor_b, second, work, err)) return false;
  if (!checked_add(first, second, total) || !checked_add(total, rank, total))
    return fail(err, errc::overflow, 0, "weighted incidence inequality overflows");
  return append_topology_weighted(bank, coordinates, count, {total, 1}, topology_weight_kind::incidence,
                                  left, right, rank, work, err);
}

bool append_topology_weighted_threshold(topology_weighted_bank& bank, const topology_projected_block& a,
                                       uint64_t floor_a, uint64_t threshold,
                                       const topology_projected_block* b, uint64_t floor_b,
                                       uint64_t other_threshold, uint64_t left, uint64_t right,
                                       topology_bound_meter& work, error& err, uint64_t clause) noexcept {
  if (!threshold || a.count > topology_projected_block::capacity ||
      (b && (!other_threshold || b->count > topology_projected_block::capacity)))
    return fail(err, errc::invalid_graph, 0, "invalid weighted block threshold");
  topology_weight_coordinate coordinates[2 * topology_projected_block::capacity];
  size_t count{};
  uint64_t first{}, second{};
  fraction total{};
  ratios arithmetic{work, err};
  if (!add_block_sites(a.sites, a.count, {1, threshold}, coordinates, count, work, err) ||
      !block_excess(bank, a.sites, a.count, floor_a, first, work, err) ||
      !arithmetic.add(one, {first, threshold}, total)) return false;
  if (b && (!add_block_sites(b->sites, b->count, {1, other_threshold}, coordinates, count, work, err) ||
            !block_excess(bank, b->sites, b->count, floor_b, second, work, err) ||
            !arithmetic.add(total, {second, other_threshold}, total))) return false;
  return append_topology_weighted(bank, coordinates, count, total, topology_weight_kind::threshold,
                                  left, b ? right : UINT64_MAX, clause, work, err);
}

bool price_topology_weighted_projection(topology_bound_input input, const uint64_t* sites, size_t count,
                                       topology_weighted_bank& bank, memory_budget& memory,
                                       topology_bound_meter& work, error& err) noexcept {
  if (!same_basis(bank, input))
    return fail(err, errc::invalid_graph, 0, "weighted projection does not use the owned original basis");
  topology_counted_block computed{memory};
  if (!count_topology_block(input, sites, count, memory, work, computed, err)) return false;
  return append_topology_weighted_block(bank, sites, count, computed.lower, topology_weight_kind::projection,
                                       0, work, err);
}

namespace {

bool marker_mask(topology_bound_input input, uint64_t site, uint64_t* mask,
                 topology_bound_meter& work, error& err) noexcept {
  const auto& column = input.columns[size_t(site - 1)];
  if (column.size <= 1 || column.size >= input.leaves)
    return fail(err, errc::invalid_graph, site, "weighted marker does not identify a proper named cut");
  const auto words = size_t(input.leaves / 64) + 1;
  if (!work.take(words)) return false;
  for (size_t w = 0; w < words; ++w) mask[w] = 0;
  for (size_t i = 0; i < column.size; ++i) {
    if (!work.take()) return false;
    const auto rank = column.deviations[i].leaf;
    mask[size_t(rank / 64)] |= uint64_t{1} << (rank % 64);
  }
  return true;
}

bool masks_equal(const uint64_t* a, const uint64_t* b, size_t words) noexcept {
  for (size_t w = 0; w < words; ++w)
    if (a[w] != b[w]) return false;
  return true;
}

bool masks_cross(const uint64_t* a, const uint64_t* b, size_t words) noexcept {
  bool common{}, left{}, right{};
  for (size_t w = 0; w < words; ++w) {
    common |= (a[w] & b[w]) != 0;
    left |= (a[w] & ~b[w]) != 0;
    right |= (b[w] & ~a[w]) != 0;
  }
  return common && left && right;
}

void copy_mask(uint64_t* out, const uint64_t* in, size_t words) noexcept {
  for (size_t w = 0; w < words; ++w) out[w] = in[w];
}

} // namespace

bool price_topology_weighted_markers(topology_bound_input input, const topology_projected_block& anchor,
                                    uint64_t anchor_floor, const uint64_t* markers, size_t count,
                                    uint64_t anchor_id, topology_weighted_bank& bank, memory_budget& memory,
                                    topology_bound_meter& work, error& err, uint64_t goal) noexcept {
  if (!anchor.count || anchor.count > topology_projected_block::capacity || !markers || !count ||
      !same_basis(bank, input) || count > SIZE_MAX - anchor.count)
    return fail(err, errc::invalid_graph, count, "invalid original-coordinate marker group");
  topology_counted_block computed{memory};
  if (!count_topology_block(input, anchor.sites, anchor.count, memory, work, computed, err)) return false;
  if (computed.lower > anchor_floor) anchor_floor = computed.lower;
  uint64_t singletons{};
  if (!block_baseline(bank, anchor.sites, anchor.count, singletons, work, err)) return false;
  if (singletons > anchor_floor) anchor_floor = singletons;

  constexpr size_t max_masks = 3;
  const auto mask_words = size_t(input.leaves / 64) + 1;
  if (mask_words > SIZE_MAX / (max_masks * 2 + 1))
    return fail(err, errc::overflow, 0, "marker split mask extent overflows");
  buffer<uint64_t> masks{memory, true}, scope_masks{memory, true};
  buffer<topology_weight_coordinate> cells{memory, true};
  const auto domain = size_t(anchor.count) + count;
  if (!work.take(mask_words * (max_masks * 2 + 1)) || !work.take(domain) ||
      !masks.resize((max_masks + 1) * mask_words, err) ||
      !scope_masks.resize(max_masks * mask_words, err) || !cells.resize(domain, err)) return false;
  size_t used{}, mask_count{};
  uint64_t copies[max_masks]{};
  if (!add_block_sites(anchor.sites, anchor.count, one, cells.data(), used, work, err)) return false;
  auto* scratch = masks.data() + max_masks * mask_words;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    const auto site = markers[i];
    if (!site || site > input.sites || bank.singleton[size_t(site - 1)] != 1)
      return fail(err, errc::invalid_graph, site, "marker proof needs disjoint original binary coordinates");
    if (!sorted_insert(cells.data(), used, site, one, work, err) ||
        !marker_mask(input, site, scratch, work, err)) return false;
    size_t mask{};
    for (; mask < mask_count; ++mask) {
      if (!work.take(mask_words)) return false;
      if (masks_equal(scratch, masks.data() + mask * mask_words, mask_words)) break;
    }
    if (mask == mask_count) {
      if (mask_count == max_masks)
        return fail(err, errc::unsupported, site, "marker proof exceeds three distinct named cuts");
      if (!work.take(mask_words)) return false;
      copy_mask(masks.data() + (mask_count++) * mask_words, scratch, mask_words);
    }
    ++copies[mask];
  }

  uint64_t best = UINT64_MAX;
  for (unsigned present = 0; present < (1u << mask_count); ++present) {
    if (!work.take()) return false;
    bool compatible = true;
    for (size_t i = 0; compatible && i < mask_count; ++i) {
      if (!(present & (1u << i))) continue;
      for (size_t j = i + 1; compatible && j < mask_count; ++j) {
        if (!(present & (1u << j))) continue;
        if (!work.take(mask_words)) return false;
        compatible = !masks_cross(masks.data() + i * mask_words, masks.data() + j * mask_words, mask_words);
      }
    }
    if (!compatible) continue;

    size_t required{}, forbidden{};
    auto* const scope = scope_masks.data();
    uint64_t penalty{};
    for (size_t i = 0; i < mask_count; ++i) {
      if (!work.take(mask_words)) return false;
      if (present & (1u << i)) copy_mask(scope + required++ * mask_words, masks.data() + i * mask_words, mask_words);
      else {
        copy_mask(scope + (mask_count - 1 - forbidden++) * mask_words, masks.data() + i * mask_words, mask_words);
        penalty += copies[i];
      }
    }
    uint64_t floor{};
    const topology_certify_detail::topology_reprice_scope split_scope{
        scope, required, scope + required * mask_words, forbidden};
    if (!topology_certify_detail::price_topology_cutoff_block(input, computed, anchor.sites, anchor.count,
        anchor_floor, split_scope, memory, work, floor, err)) return false;
    const auto anchor_goal = goal > count ? goal - count : 0;
    if (anchor_goal > penalty && floor < anchor_goal - penalty) {
      // Reprice an expensive branch on each single-cut relaxation. Its
      // metric and connector floors remain valid under the full scope.
      const topology_structure_block block{anchor, anchor_floor};
      const topology_projected_observations projection{computed.rows.data(), computed.names_to_row.data(),
                                                       computed.rows.size(), computed.names_to_row.size()};
      for (size_t i = 0; i < mask_count && floor < anchor_goal - penalty; ++i) {
        uint64_t strengthened{};
        if (!topology_structure_detail::project_cut(input, block, projection, masks.data() + i * mask_words,
            bool(present & (1u << i)), false, memory, work, strengthened, err)) return false;
        if (strengthened > floor) floor = strengthened;
      }
    }
    if (!checked_add(floor, penalty, floor))
      return fail(err, errc::overflow, anchor_id, "marker-group conditional floor overflows");
    if (floor < best) best = floor;
  }
  const auto extra = best > singletons ? best - singletons : 0;
  const auto offset = bank.marker_sites.size();
  if (!work.take(count) || !grow_for(bank.marker_sites, count, work, err)) return false;
  if (!append_topology_weighted(bank, cells.data(), used, {extra, 1}, topology_weight_kind::markers,
                                anchor_id, offset, count, work, err)) return false;
  for (size_t i = 0; i < count; ++i)
    if (!bank.marker_sites.push(markers[i], err)) return false;
  return true;
}

bool check_topology_weighted(const topology_weighted_bank& bank, topology_weight_slate_view slate,
                            const topology_weight_fraction* dual, memory_budget& memory,
                            topology_bound_meter& work, topology_weighted_report& report,
                            error& err) noexcept {
  packing_check proof{bank, memory, work, err};
  if (!proof.evaluate(slate)) return false;
  fraction upper{};
  if (dual && !proof.check_dual(dual, upper)) return false;
  report.rational = proof.total();
  report.lower = ceiling(report.rational);
  report.dual = upper;
  report.available = true;
  report.dual_available = dual != nullptr;
  report.portfolio_optimal = dual && compare(report.rational, upper) == 0;
  return true;
}

bool check_topology_weighted_parity(const topology_weighted_bank& bank, const topology_weight_slate_view* slates,
                                   size_t slate_count, const topology_weight_congruence* equations,
                                   size_t equation_count, uint64_t modulus, memory_budget& memory,
                                   topology_bound_meter& work, uint64_t& excluded, error& err) noexcept {
  if (!slates || !slate_count || !equations || !equation_count || modulus < 2)
    return fail(err, errc::invalid_graph, 0, "invalid weighted congruence proof");
  buffer<uint8_t> live{memory, true}, tight{memory, true};
  buffer<uint64_t> left{memory, true};
  const auto site_count = bank.singleton.size();
  if (!work.take(site_count) || !work.take(bank.rows.size()) ||
      !live.resize(site_count, err) || !left.resize(site_count, err) ||
      !tight.resize(bank.rows.size(), err)) return false;
  for (auto& site : live) site = 1;
  uint64_t score{};
  for (size_t i = 0; i < slate_count; ++i) {
    packing_check proof{bank, memory, work, err};
    if (!proof.evaluate(slates[i])) return false;
    const auto total = proof.total();
    if (total.denominator != 1 || (i && total.numerator != score))
      return fail(err, errc::invalid_graph, i, "weighted congruence requires a common integer score");
    score = total.numerator;
    if (!work.take(site_count) || !work.take(tight.size())) return false;
    for (size_t site = 0; site < site_count; ++site) live[site] &= uint8_t(proof.full(site));
    for (size_t row = 0; row < tight.size(); ++row) tight[row] |= uint8_t(proof.tight(row));
  }
  uint64_t right{};
  for (size_t i = 0; i < equation_count; ++i) {
    const auto equation = equations[i];
    const topology_weight_row* row{};
    if (!row_view(bank, equation.row, row, err)) return false;
    if (!tight[equation.row] || !equation.multiplier)
      return fail(err, errc::invalid_graph, equation.row, "weighted congruence uses an unproved equality");
    uint64_t scale{1};
    if (!include_lcm(scale, row->excess.denominator, work, err)) return false;
    for (size_t at = 0; at < row->count; ++at)
      if (!include_lcm(scale, bank.coordinates[row->first + at].factor.denominator, work, err))
        return false;
    const auto multiplier = residue(equation.multiplier, modulus);
    for (size_t at = 0; at < row->count; ++at) {
      if (!work.take()) return false;
      const auto cell = bank.coordinates[row->first + at];
      const auto site = size_t(cell.site - 1);
      if (live[site]) left[site] = add_mod(left[site], scaled_term(cell.factor, scale, multiplier, modulus), modulus);
    }
    right = add_mod(right, scaled_term(row->excess, scale, multiplier, modulus), modulus);
  }
  if (!work.take(site_count)) return false;
  for (const auto rem : left)
    if (rem) return fail(err, errc::invalid_graph, 0, "weighted congruence left side is nonzero");
  if (!right) return fail(err, errc::invalid_graph, 0, "weighted congruence does not exclude its target");
  excluded = score;
  return true;
}

namespace {

bool charge_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

bool choose_slate(const topology_weighted_bank& bank, const buffer<uint64_t>& order, size_t starter,
                  memory_budget& memory, topology_bound_meter& work,
                  buffer<topology_weight_selection>& selected, error& err) noexcept {
  buffer<fraction> available{memory, true};
  if (!work.take(bank.singleton.size()) || !available.resize(bank.singleton.size(), err)) return false;
  for (auto& site : available) site = one;
  ratios arithmetic{work, err};
  const auto offer = [&](size_t index, bool half) noexcept {
    if (!work.take()) return false;
    const topology_weight_row* row{};
    if (!row_view(bank, index, row, err) || !row_valid(bank, *row, work, err)) return false;
    if (!row->excess.numerator) return true;
    fraction weight{};
    for (size_t j = 0; j < row->count; ++j) {
      const auto cell = bank.coordinates[row->first + j];
      fraction bound{};
      if (!arithmetic.multiply(available[size_t(cell.site - 1)],
                               {cell.factor.denominator, cell.factor.numerator}, bound)) return false;
      if (!j || compare(bound, weight) < 0) weight = bound;
      if (!weight.numerator) return true;
    }
    if (half && !arithmetic.multiply(weight, {1, 2}, weight)) return false;
    for (size_t j = 0; j < row->count; ++j) {
      const auto cell = bank.coordinates[row->first + j];
      auto& remaining = available[size_t(cell.site - 1)];
      fraction amount{};
      if (!arithmetic.multiply(cell.factor, weight, amount) ||
          !arithmetic.subtract(remaining, amount, remaining)) return false;
    }
    return grow_for(selected, 1, work, err) && selected.push({index, weight}, err);
  };
  if (starter != SIZE_MAX && !offer(starter, true)) return false;
  for (const auto i : order)
    if (i != starter && !offer(size_t(i), false)) return false;
  return true;
}

bool proper_binary(topology_bound_input input, const topology_weighted_bank& bank, size_t site) noexcept {
  return bank.singleton[site] == 1 && input.columns[site].size > 1 && input.columns[site].size < input.leaves;
}

bool build_weighted_seed(topology_bound_input input, const topology_projected_block* blocks, size_t count,
                         topology_weighted_bank& bank, memory_budget& memory, topology_bound_meter& work,
                         error& err) noexcept {
  if (count && !blocks)
    return fail(err, errc::invalid_graph, 0, "missing weighted seed projections");
  buffer<uint8_t> owned{memory, true};
  if (!work.take(input.sites) || !owned.resize(input.sites, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    const auto& block = blocks[i];
    if (!block.count || block.count > topology_projected_block::capacity)
      return fail(err, errc::invalid_graph, i, "invalid weighted seed projection width");
    for (size_t j = 0; j < block.count; ++j) {
      if (!work.take()) return false;
      const auto site = block.sites[j];
      if (!site || site > input.sites || owned[size_t(site - 1)])
        return fail(err, errc::invalid_graph, site, "weighted seed repeats an original coordinate");
      owned[size_t(site - 1)] = 1;
    }
    if (block.count > 1 &&
        !price_topology_weighted_projection(input, block.sites, block.count, bank, memory, work, err)) return false;
  }
  return true;
}

bool pair_excess(const topology_bound_column& a, const topology_bound_column& b,
                 topology_bound_meter& work, uint8_t& excess) noexcept {
  const auto aa = a.deviations[0].mask, bb = b.deviations[0].mask;
  const auto bit = [&](uint8_t first, uint8_t second) noexcept -> unsigned {
    return 1u << (unsigned(first == aa) * 2 + unsigned(second == bb));
  };
  unsigned seen = bit(a.reference_mask, b.reference_mask);
  size_t i{}, j{};
  while (seen != 15 && (i < a.size || j < b.size)) {
    if (!work.take()) return false;
    const auto left = i < a.size ? a.deviations[i].leaf : UINT64_MAX;
    const auto right = j < b.size ? b.deviations[j].leaf : UINT64_MAX;
    const auto state_a = left <= right ? a.deviations[i++].mask : a.reference_mask;
    const auto state_b = right <= left ? b.deviations[j++].mask : b.reference_mask;
    seen |= bit(state_a, state_b);
  }
  // Four distinct two-column genomes require three unit changes, against
  // one obligatory change per binary coordinate.
  excess = uint8_t(seen == 15);
  return true;
}

bool inherited_anchor_floor(const topology_weighted_bank& bank, const topology_projected_block& block,
                            size_t index, topology_bound_meter& work, uint64_t& floor, error& err) noexcept {
  for (const auto& row : bank.rows) {
    if (!work.take()) return false;
    if (row.kind != topology_weight_kind::intrinsic || row.left != index ||
        row.count != block.count || row.excess.denominator != 1) continue;
    bool same = true;
    uint64_t absolute = row.excess.numerator;
    for (size_t i = 0; i < block.count; ++i) {
      if (!work.take(block.count)) return false;
      const auto site = bank.coordinates[row.first + i].site;
      bool found = false;
      for (size_t j = 0; j < block.count; ++j) found |= block.sites[j] == site;
      same &= found;
      if (!checked_add(absolute, bank.singleton[size_t(site-1)], absolute))
        return fail(err, errc::overflow, site, "weighted anchor floor overflows");
    }
    if (same && absolute > floor) floor = absolute;
  }
  return true;
}

bool find_crossing_pairs(topology_bound_input input, topology_weighted_bank& bank,
                         const topology_projected_block* blocks, size_t block_count,
                         memory_budget& memory, topology_bound_meter& work,
                         topology_weighted_report& report, error& err) noexcept {
  constexpr size_t sample_limit = 72;
  constexpr size_t pair_limit = 576;
  constexpr size_t triangle_limit = 144;
  buffer<size_t> owner{memory, true};
  if (!work.take(input.sites) || !owner.resize(input.sites, err)) return false;
  for (auto& slot : owner) slot = SIZE_MAX;
  for (size_t i = 0; i < block_count; ++i) {
    if (!blocks[i].count || blocks[i].count > topology_projected_block::capacity)
      return fail(err, errc::invalid_graph, i, "invalid original partition for crossing candidates");
    for (size_t j = 0; j < blocks[i].count; ++j) {
      if (!work.take()) return false;
      const auto site = blocks[i].sites[j];
      if (!site || site > input.sites || owner[size_t(site - 1)] != SIZE_MAX)
        return fail(err, errc::invalid_graph, site, "weighted crossing partition overlaps");
      owner[size_t(site - 1)] = i;
    }
  }
  size_t eligible{};
  for (size_t i = 0; i < input.sites; ++i) {
    if (!work.take()) return false;
    eligible += size_t(proper_binary(input, bank, i));
  }
  const auto count = eligible < sample_limit ? eligible : sample_limit;
  if (count < 2) return true;
  size_t sample[sample_limit]{};
  size_t visited{}, used{};
  for (size_t i = 0; i < input.sites && used < count; ++i) {
    if (!work.take()) return false;
    if (!proper_binary(input, bank, i)) continue;
    if (visited++ == size_t((wide{used} * eligible) / count)) sample[used++] = i;
  }
  buffer<uint8_t> pairs{memory, true};
  if (!work.take(count * count) || !pairs.resize(count * count, err)) return false;
  size_t offered{};
  for (size_t a = 0; a < count; ++a) {
    for (size_t b = a + 1; b < count; ++b) {
      if (!work.take() ||
          !pair_excess(input.columns[sample[a]], input.columns[sample[b]], work, pairs[a * count + b]))
        return false;
      if (!pairs[a * count + b] || offered == pair_limit ||
          (owner[sample[a]] != SIZE_MAX && owner[sample[a]] == owner[sample[b]])) continue;
      const uint64_t sites[]{sample[a] + 1, sample[b] + 1};
      if (!append_topology_weighted_block(bank, sites, 2, 3, topology_weight_kind::projection, 0, work, err))
        return false;
      ++report.projected_groups;
      ++offered;
    }
  }

  offered = 0;
  for (size_t a = 0; a < count && offered < triangle_limit; ++a) {
    for (size_t b = a + 1; b < count && offered < triangle_limit; ++b) {
      if (!work.take()) return false;
      if (!pairs[a * count + b]) continue;
      for (size_t c = b + 1; c < count && offered < triangle_limit; ++c) {
        if (!work.take()) return false;
        if (!pairs[a * count + c] || !pairs[b * count + c]) continue;
        const auto first = owner[sample[a]];
        if (first != SIZE_MAX && first == owner[sample[b]] && first == owner[sample[c]]) continue;
        const uint64_t sites[]{sample[a] + 1, sample[b] + 1, sample[c] + 1};
        // The three pair inequalities give 2(x_a+x_b+x_c)>=3.
        // Original-site excesses are integers.
        if (!append_topology_weighted_block(bank, sites, 3, 5, topology_weight_kind::integral_triangle, 0, work, err))
          return false;
        ++report.parities;
        ++offered;
      }
    }
  }

  // Try a small number of crossing marker groups around disjoint anchors.
  // A marker can sit outside the packed width, and every arm is repriced
  // from the original observations before this term enters the bank.
  size_t anchors = 0;
  for (size_t i = 0; i < block_count && anchors < 6; ++i) {
    if (!work.take()) return false;
    const auto& block = blocks[i];
    if (block.count < 2) continue;
    uint64_t markers[3]{};
    uint8_t scores[3]{};
    size_t gathered{};
    for (size_t at = 0; at < count; ++at) {
      if (!work.take()) return false;
      const auto site = sample[at];
      if (owner[site] == i) continue;
      uint8_t crosses{};
      for (size_t c = 0; c < block.count; ++c) {
        if (!work.take()) return false;
        const auto anchor = size_t(block.sites[c] - 1);
        if (!proper_binary(input, bank, anchor)) continue;
        uint8_t pair{};
        if (!pair_excess(input.columns[anchor], input.columns[site], work, pair)) return false;
        crosses += pair;
      }
      if (!crosses) continue;
      auto insertion = gathered < 3 ? gathered : size_t{2};
      if (gathered == 3 && crosses <= scores[2]) continue;
      if (gathered < 3) ++gathered;
      while (insertion && scores[insertion - 1] < crosses) {
        scores[insertion] = scores[insertion - 1];
        markers[insertion] = markers[insertion - 1];
        --insertion;
      }
      scores[insertion] = crosses;
      markers[insertion] = site + 1;
    }
    if (!gathered) continue;
    ++anchors;
    for (size_t at = 1; at < gathered; ++at)
      for (size_t j = at; j && markers[j] < markers[j-1]; --j) {
        const auto swap = markers[j];
        markers[j] = markers[j-1];
        markers[j-1] = swap;
      }
    uint64_t floor{};
    if (!inherited_anchor_floor(bank, block, i, work, floor, err) ||
        !price_topology_weighted_markers(input, block, floor, markers, gathered, i, bank, memory, work, err))
      return false;
    ++report.projected_groups;
  }
  return true;
}

} // namespace

bool price_topology_weighted_triangle(topology_bound_input input, const uint64_t (&sites)[3],
                                     topology_weighted_bank& bank, topology_bound_meter& work,
                                     error& err) noexcept {
  if (!same_basis(bank, input) || !sites[0] || sites[0] >= sites[1] ||
      sites[1] >= sites[2] || sites[2] > input.sites)
    return fail(err, errc::invalid_graph, 0, "integer triangle uses invalid original coordinates");
  for (const auto site : sites)
    if (!proper_binary(input, bank, size_t(site - 1)))
      return fail(err, errc::invalid_graph, site, "integer triangle requires nontrivial binary columns");
  for (size_t a = 0; a < 3; ++a) {
    for (size_t b = a + 1; b < 3; ++b) {
      uint8_t extra{};
      if (!pair_excess(input.columns[sites[a] - 1], input.columns[sites[b] - 1], work, extra)) return false;
      if (!extra) return fail(err, errc::invalid_graph, sites[b], "integer triangle misses a pair inequality");
    }
  }
  return append_topology_weighted_block(bank, sites, 3, 5, topology_weight_kind::integral_triangle, 0, work, err);
}

bool extend_topology_weighted(topology_bound_input input, const topology_projected_block* blocks, size_t count,
                             topology_weighted_certificate& proof, topology_weighted_report& report,
                             memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (!proof.bank.initialized &&
      !initialize_topology_weighted(input, proof.bank, memory, work, err)) return false;
  if (!same_basis(proof.bank, input) || (count && !blocks))
    return fail(err, errc::invalid_graph, 0, "weighted discovery uses a different original basis");
  report.complete = false;
  return find_crossing_pairs(input, proof.bank, blocks, count, memory, work, report, err);
}

bool select_topology_weighted(topology_weighted_certificate& proof, topology_weighted_report& report,
                             memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  auto& bank = proof.bank;
  if (!bank.initialized)
    return fail(err, errc::invalid_graph, 0, "weighted selection has no checked basis");
  report.complete = false;
  if (!report.available) {
    report.available = true;
    report.rational = {bank.baseline, 1};
    report.lower = bank.baseline;
  }
  if (bank.rows.empty()) {
    report.complete = true;
    return true;
  }
  buffer<uint64_t> order{memory, true};
  buffer<fraction> grades{memory, true};
  if (!work.take(bank.rows.size()) ||
      !order.resize(bank.rows.size(), err) || !grades.resize(bank.rows.size(), err)) return false;
  ratios arithmetic{work, err};
  for (size_t i = 0; i < order.size(); ++i) {
    const topology_weight_row* row{};
    if (!row_view(bank, i, row, err) || !row_valid(bank, *row, work, err)) return false;
    if (!arithmetic.multiply(row->excess, {1, row->count}, grades[i])) return false;
    order[i] = i;
  }
  const auto attempt = [&](size_t starter) noexcept {
    buffer<topology_weight_selection> chosen{memory};
    if (!choose_slate(bank, order, starter, memory, work, chosen, err)) return false;
    topology_weighted_report checked{};
    if (!check_topology_weighted(bank, {chosen.data(), chosen.size()}, nullptr, memory, work, checked, err))
      return false;
    ++report.trials;
    if (compare(checked.rational, report.rational) > 0) {
      proof.selected = static_cast<buffer<topology_weight_selection>&&>(chosen);
      report.rational = checked.rational;
      report.lower = checked.lower;
      report.dual = {};
      report.dual_available = report.portfolio_optimal = false;
    }
    return true;
  };
  // Seed order preserves a complete disjoint slate. Density order can
  // replace it, and a few half-starts make fractional slates reachable.
  if (!attempt(SIZE_MAX)) return false;
  struct sort_context { const buffer<fraction>& grades; topology_bound_meter& work; } context{grades, work};
  const auto by_density = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
    const auto& state = *static_cast<const sort_context*>(raw);
    if (!state.work.take()) return false;
    cmp = compare(state.grades[size_t(b)], state.grades[size_t(a)]);
    if (!cmp) cmp = a < b ? -1 : int(a != b);
    return true;
  };
  if (order.size() > 1 && !ogi::controlled_fallible_sort_u64(order.data(), order.size(), by_density,
                                                           &context, {&work, charge_swap})) return false;
  if (!attempt(SIZE_MAX)) return false;
  const auto limit = order.size() < 4 ? order.size() : size_t{4};
  for (size_t i = 0; i < limit; ++i)
    if (!attempt(size_t(order[i]))) return false;
  report.complete = true;
  return true;
}

bool prove_topology_weighted(topology_bound_input input, const topology_projected_block* blocks, size_t count,
                            memory_budget& memory, topology_bound_meter& work,
                            topology_weighted_certificate& proof, topology_weighted_report& report,
                            error& err) noexcept {
  if (!initialize_topology_weighted(input, proof.bank, memory, work, err)) return false;
  if (!build_weighted_seed(input, blocks, count, proof.bank, memory, work, err)) return false;
  if (!select_topology_weighted(proof, report, memory, work, err)) return false;
  return extend_topology_weighted(input, blocks, count, proof, report, memory, work, err) &&
         select_topology_weighted(proof, report, memory, work, err);
}

} // namespace matsen
