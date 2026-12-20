#include "topology_family_dual.hpp"

namespace matsen::family {
namespace {

bool concrete(unsigned mask) noexcept { return mask && mask < 16 && !(mask & (mask - 1)); }

// Each binary column has one nonreference state. Its sorted sparse ranks
// therefore identify the support exactly, even across allele permutations.
bool collect(topology_bound_input input, const larch3::topology_site_prices& prices,
             buffer<dual_clade>& groups, topology_bound_meter& work, error& err) noexcept {
  for (size_t s = 0; s < input.sites; ++s) {
    if (!work.take()) return false;
    const auto& col = input.columns[s];
    if (!concrete(col.reference_mask) || col.size > input.leaves || (col.size && !col.deviations))
      return fail(err, errc::invalid_graph, s + 1, "invalid family dual column");
    if (prices.values[s] > prices.denominator)
      return fail(err, errc::invalid_graph, s + 1, "family residual exceeds site capacity");
    unsigned states{};
    if (!work.take(col.size)) return false;
    for (size_t j = 0; j < col.size; ++j) {
      const auto [tip, mask] = col.deviations[j];
      if (tip >= input.leaves || !concrete(mask) || mask == col.reference_mask ||
          (j && tip <= col.deviations[j - 1].leaf))
        return fail(err, errc::invalid_graph, s + 1, "invalid family dual observation");
      states |= mask;
    }
    if (col.size < 2 || col.size == input.leaves || !concrete(states)) continue;
    size_t i{};
    for (; i < groups.size(); ++i) {
      if (!work.take()) return false;
      const auto& other = input.columns[groups[i].site - 1];
      if (other.size != col.size) continue;
      size_t j{};
      for (; j < col.size; ++j) {
        if (!work.take()) return false;
        if (other.deviations[j].leaf != col.deviations[j].leaf) break;
      }
      if (j == col.size) break;
    }
    if (i == groups.size() &&
        ((i == groups.capacity() && !work.take(i)) || !groups.push({s + 1, 0, 0, 0}, err)))
      return false;
    auto& group = groups[i];
    ++group.weight;
    if (!checked_add(group.residual, prices.values[s], group.residual))
      return fail(err, errc::overflow, s + 1, "family group residual overflows");
  }
  return true;
}

bool masks(topology_bound_input input, dual_report& report, topology_bound_meter& work, error& err) noexcept {
  const auto words = input.leaves / 64 + (input.leaves % 64 != 0);
  uint64_t extent{};
  if (words > SIZE_MAX || !checked_mul(words, report.clades.size(), extent) || extent > SIZE_MAX)
    return fail(err, errc::overflow, words, "family dual mask extent overflows");
  report.words = size_t(words);
  if (!work.take(extent) || !report.masks.resize(size_t(extent), err) || !work.take(report.clades.size()) ||
      !report.sites.resize(report.clades.size(), err))
    return false;
  for (size_t i = 0; i < report.clades.size(); ++i) {
    const auto site = report.sites[i] = report.clades[i].site;
    const auto& col = input.columns[site - 1];
    auto* mask = report.masks.data() + i * report.words;
    if (!work.take(col.size)) return false;
    for (size_t j = 0; j < col.size; ++j) {
      const auto tip = col.deviations[j].leaf;
      mask[tip / 64] |= uint64_t{1} << (tip % 64);
    }
    // A verified feasible upper cannot force incompatible clades.
    for (size_t j = 0; j < i; ++j) {
      if (!work.take(words)) return false;
      const auto* other = report.masks.data() + j * report.words;
      uint64_t common{}, left{}, right{};
      for (size_t w = 0; w < words; ++w) {
        common |= mask[w] & other[w];
        left |= mask[w] & ~other[w];
        right |= other[w] & ~mask[w];
      }
      if (common && left && right)
        return fail(err, errc::invalid_graph, site, "crossing compulsory family dual supports");
    }
  }
  return true;
}

}  // namespace

bool dual(topology_bound_input input, uint64_t upper, const larch3::topology_site_prices& prices,
          memory_budget& memory, topology_bound_meter& work, dual_report& out, error& err) noexcept {
  const auto start = work.used;
  if (!work.take(0)) return false;
  if (input.leaves < 2 || (input.sites && (!input.columns || !prices.values)) ||
      prices.count != input.sites || !prices.denominator)
    return fail(err, errc::invalid_graph, input.sites, "missing or incompatible verified site prices");
  if (prices.numerator > __uint128_t(upper) * prices.denominator)
    return fail(err, errc::invalid_graph, upper, "family packing exceeds the supplied witness");
  buffer<dual_clade> groups{memory, true};
  if (!collect(input, prices, groups, work, err)) return false;
  dual_report report{memory};
  report.numerator = prices.numerator;
  report.denominator = prices.denominator;
  report.binary = groups.size();
  // The checked packing leaves nonnegative prices on site excesses and
  // all auxiliary variables. Omitting a binary support forces at least
  // one excess on EVERY copy of that column. Sum their residual prices
  // before rounding, without adding any separately proved residue bonus.
  for (auto group : groups) {
    if (!work.take()) return false;
    const auto total = __uint128_t(prices.numerator) + group.residual;
    const auto floor = (total + prices.denominator - 1) / prices.denominator;
    if (floor > UINT64_MAX) return fail(err, errc::overflow, group.site, "family omission bound overflows");
    group.omission = uint64_t(floor);
    report.tied += group.omission == upper;
    if (group.omission <= upper) continue;
    if ((report.clades.size() == report.clades.capacity() && !work.take(report.clades.size())) ||
        !report.clades.push(group, err))
      return false;
  }
  if (!masks(input, report, work, err) || !work.take(0)) return false;
  report.work = work.used - start;
  out = static_cast<dual_report&&>(report);
  return true;
}

}  // namespace matsen::family
