#include "topology_certify_weighted_congruence.hpp"

namespace matsen {
namespace {

constexpr size_t word_bits = 64;

size_t word_count(size_t bits) noexcept {
  return bits / word_bits + size_t(bits % word_bits != 0);
}

bool grow_basis(buffer<uint64_t>& basis, size_t width, topology_bound_meter& work,
                error& err) noexcept {
  if (width > SIZE_MAX - basis.size())
    return fail(err, errc::overflow, width, "weighted parity basis extent overflows");
  const auto next = basis.size() + width;
  if (next > basis.capacity()) {
    const auto old = basis.capacity();
    const auto preferred = old <= SIZE_MAX / 2 ? old * 2 : next;
    if (!work.take(basis.size()) || !basis.reserve(preferred > next ? preferred : next, err)) return false;
  }
  return work.take(width) && basis.resize(next, err);
}

bool include_scale(uint64_t& scale, uint64_t denominator, topology_bound_meter& work) noexcept {
  auto a = scale, b = denominator;
  while (b) {
    if (!work.take()) return false;
    const auto next = a % b;
    a = b;
    b = next;
  }
  return checked_mul(scale / a, denominator, scale);
}

uint64_t scaled_parity(topology_weight_fraction value, uint64_t scale) noexcept {
  return (value.numerator & 1) & ((scale / value.denominator) & 1);
}

bool fill_equation(const topology_weighted_bank& bank, size_t row_index, const buffer<size_t>& indices,
                   buffer<uint64_t>& equation, topology_bound_meter& work, bool& usable) noexcept {
  usable = false;
  const auto& row = bank.rows[row_index];
  const auto* coordinates = bank.coordinates.data() + row.first;
  uint64_t scale{1};
  if (!include_scale(scale, row.excess.denominator, work)) return work.stop == topology_bound_stop::none;
  for (size_t i = 0; i < row.count; ++i)
    if (!include_scale(scale, coordinates[i].factor.denominator, work))
      return work.stop == topology_bound_stop::none;
  if (!work.take(row.count)) return false;
  for (size_t i = 0; i < row.count; ++i) {
    const auto& coordinate = coordinates[i];
    const auto bit = indices[size_t(coordinate.site - 1)];
    if (bit != SIZE_MAX && scaled_parity(coordinate.factor, scale))
      equation[bit / word_bits] |= uint64_t{1} << (bit % word_bits);
  }
  equation[equation.size() - 1] = scaled_parity(row.excess, scale);
  usable = true;
  return true;
}

bool collect_equations(const buffer<uint64_t>& equation, size_t lhs_words, const buffer<size_t>& rows,
                       buffer<topology_weight_congruence>& result, topology_bound_meter& work,
                       error& err) noexcept {
  if (!work.take(rows.size())) return false;
  size_t count{};
  for (size_t word = lhs_words; word + 1 < equation.size(); ++word)
    count += size_t(__builtin_popcountll(equation[word]));
  if (!result.reserve(count, err)) return false;
  for (size_t i = 0; i < rows.size(); ++i)
    if ((equation[lhs_words + i / word_bits] >> (i % word_bits)) & 1)
      if (!result.push({rows[i], 1}, err)) return false;
  return true;
}

bool unit(topology_weight_fraction value) noexcept {
  return value.denominator && value.numerator == value.denominator;
}

bool pair_sites(const topology_weighted_bank& bank, size_t index, uint64_t (&sites)[2]) noexcept {
  const auto& row = bank.rows[index];
  if (row.count != 2 || !unit(row.excess) || row.first > bank.coordinates.size() ||
      row.count > bank.coordinates.size() - row.first) return false;
  for (size_t i = 0; i < 2; ++i) {
    const auto& cell = bank.coordinates[row.first + i];
    if (!unit(cell.factor)) return false;
    sites[i] = cell.site;
  }
  return true;
}

struct pair_anchor {
  uint64_t sites[2]{};
  size_t pick{};
};

bool find_crossed_pair_anchors(const topology_weighted_certificate& proof, pair_anchor& first,
                               pair_anchor& second, memory_budget& memory, topology_bound_meter& work,
                               error& err) noexcept {
  constexpr size_t anchor_limit = 192;
  buffer<pair_anchor> anchors{memory, true};
  const auto capacity = proof.selected.size() < anchor_limit ? proof.selected.size() : anchor_limit;
  if (!work.take(proof.selected.size()) || !anchors.reserve(capacity, err)) return false;
  for (size_t i = 0; i < proof.selected.size() && anchors.size() < anchor_limit; ++i) {
    const auto& pick = proof.selected[i];
    pair_anchor anchor{{}, i};
    if (!unit(pick.weight) || !pair_sites(proof.bank, pick.row, anchor.sites)) continue;
    if (proof.bank.singleton[anchor.sites[0] - 1] != 1 ||
        proof.bank.singleton[anchor.sites[1] - 1] != 1) continue;
    if (!anchors.push(anchor, err)) return false;
  }
  for (size_t i = 0; i < anchors.size(); ++i) {
    for (size_t j = i + 1; j < anchors.size(); ++j) {
      bool complete = true;
      for (size_t a = 0; a < 2 && complete; ++a) {
        for (size_t b = 0; b < 2 && complete; ++b) {
          if (!work.take() || !cross_topology_weighted_binary(proof.bank, anchors[i].sites[a], anchors[j].sites[b],
                                              work, complete, err)) return false;
        }
      }
      if (complete) {
        first = anchors[i];
        second = anchors[j];
        return true;
      }
    }
  }
  return true;
}

bool locate_cross_row(topology_weighted_bank& bank, uint64_t a, uint64_t b, size_t& index,
                       topology_bound_meter& work, error& err) noexcept {
  const uint64_t sites[]{a < b ? a : b, a < b ? b : a};
  for (size_t i = 0; i < bank.rows.size(); ++i) {
    if (!work.take()) return false;
    uint64_t old[2]{};
    if (pair_sites(bank, i, old) && old[0] == sites[0] && old[1] == sites[1]) {
      index = i;
      return true;
    }
  }
  index = bank.rows.size();
  return append_topology_weighted_block(bank, sites, 2, 3, topology_weight_kind::projection, 0, work, err);
}

bool publish_parity(topology_weighted_certificate& proof, topology_weighted_report& report,
                    buffer<topology_weight_congruence>& equations, uint64_t excluded,
                    const topology_weight_slate_view* views, size_t view_count, memory_budget& memory,
                    topology_bound_meter& work, error& err) noexcept {
  if (excluded != report.lower)
    return fail(err, errc::invalid_graph, excluded, "weighted parity target differs from the sealed slate");
  uint64_t lower{};
  if (!checked_add(excluded, 1, lower))
    return fail(err, errc::overflow, excluded, "weighted parity lower overflows");
  buffer<topology_weight_selection> picks{memory};
  buffer<topology_weight_slate_range> slates{memory};
  size_t total{};
  for (size_t i = 0; i < view_count; ++i) {
    if (views[i].size > SIZE_MAX - total)
      return fail(err, errc::overflow, total, "weighted parity slate extent overflows");
    total += views[i].size;
  }
  if (!work.take(total) || !picks.reserve(total, err) || !slates.reserve(view_count, err)) return false;
  for (size_t i = 0; i < view_count; ++i) {
    if (!slates.push({picks.size(), views[i].size}, err)) return false;
    for (size_t j = 0; j < views[i].size; ++j)
      if (!picks.push(views[i].data[j], err)) return false;
  }
  proof.parity_picks = static_cast<buffer<topology_weight_selection>&&>(picks);
  proof.parity_slates = static_cast<buffer<topology_weight_slate_range>&&>(slates);
  proof.parity_equations = static_cast<buffer<topology_weight_congruence>&&>(equations);
  proof.parity_modulus = 2;
  proof.parity_target = excluded;
  report.lower = lower;
  ++report.parities;
  return true;
}

bool prove_crossed_pair_face(topology_weighted_certificate& proof, topology_weighted_report& report,
                             pair_anchor first, pair_anchor second, memory_budget& memory,
                             topology_bound_meter& work, error& err) noexcept {
  size_t cross[2][2]{};
  for (size_t a = 0; a < 2; ++a)
    for (size_t b = 0; b < 2; ++b)
      if (!locate_cross_row(proof.bank, first.sites[a], second.sites[b], cross[a][b], work, err)) return false;
  // All three perfect matchings charge exactly the same four original sites
  // once and earn two points. Their tight equations contain an odd triangle.
  buffer<topology_weight_selection> alternate{memory, true}, opposite{memory, true};
  const auto count = proof.selected.size();
  if (!work.take(count) || !work.take(count) || !alternate.reserve(count, err) ||
      !opposite.reserve(count, err)) return false;
  for (const auto& pick : proof.selected)
    if (!alternate.push(pick, err) || !opposite.push(pick, err)) return false;
  alternate[first.pick].row = cross[0][0];
  alternate[second.pick].row = cross[1][1];
  opposite[first.pick].row = cross[0][1];
  opposite[second.pick].row = cross[1][0];
  const topology_weight_slate_view views[]{{proof.selected.data(), count}, {alternate.data(), count},
                                           {opposite.data(), count}};
  buffer<topology_weight_congruence> equations{memory};
  if (!work.take(3) || !equations.push({proof.selected[first.pick].row, 1}, err) ||
      !equations.push({cross[0][0], 1}, err) || !equations.push({cross[1][0], 1}, err)) return false;
  uint64_t excluded{};
  return check_topology_weighted_parity(proof.bank, views, 3, equations.data(), equations.size(),
                                        2, memory, work, excluded, err) &&
         publish_parity(proof, report, equations, excluded, views, 3, memory, work, err);
}

} // namespace

bool find_topology_weighted_parity(const topology_weighted_bank& bank, const topology_weight_slate_view* slates,
                                  size_t slate_count, buffer<topology_weight_congruence>& equations,
                                  uint64_t& excluded, memory_budget& memory, topology_bound_meter& work,
                                  error& err) noexcept {
  if (!slates || !slate_count || !bank.initialized)
    return fail(err, errc::invalid_graph, 0, "missing weighted score face");
  buffer<uint8_t> live{memory, true}, tight{memory, true};
  if (!work.take(bank.singleton.size()) || !work.take(bank.rows.size()) ||
      !live.resize(bank.singleton.size(), err) || !tight.resize(bank.rows.size(), err)) return false;
  for (auto& site : live) site = 1;

  uint64_t score{};
  // At the exact score, selected rows must be equalities and unused site
  // capacity forces the corresponding nonnegative integer excess to zero.
  for (size_t i = 0; i < slate_count; ++i) {
    topology_weight_fraction total{};
    if (!inspect_topology_weighted_slate(bank, slates[i], live.data(), tight.data(), total, memory, work, err))
      return false;
    if (total.denominator != 1 || (i && total.numerator != score)) return true;
    score = total.numerator;
  }

  if (!work.take(tight.size()) || !work.take(live.size())) return false;
  size_t row_count{}, live_count{};
  for (const auto used : tight) row_count += used;
  for (const auto active : live) live_count += active;
  if (!row_count) return true;
  const auto lhs_words = word_count(live_count);
  const auto width = lhs_words + word_count(row_count) + 1;
  buffer<size_t> rows{memory, true}, indices{memory, true}, pivots{memory, true};
  buffer<uint64_t> equation{memory, true}, basis{memory, true};
  if (!work.take(width) || !work.take(row_count) || !work.take(live_count) ||
      !rows.reserve(row_count, err) || !indices.resize(live.size(), err) ||
      !pivots.resize(live_count, err) || !equation.resize(width, err)) return false;
  size_t live_index{};
  for (size_t site = 0; site < live.size(); ++site)
    indices[site] = live[site] ? live_index++ : SIZE_MAX;
  for (size_t row = 0; row < tight.size(); ++row)
    if (tight[row] && !rows.push(row, err)) return false;
  for (auto& pivot : pivots) pivot = SIZE_MAX;

  for (size_t row = 0; row < rows.size(); ++row) {
    if (!work.take(width)) return false;
    for (auto& word : equation) word = 0;
    bool usable{};
    if (!fill_equation(bank, rows[row], indices, equation, work, usable)) return false;
    if (!usable) continue;
    equation[lhs_words + row / word_bits] = uint64_t{1} << (row % word_bits);

    // Eliminating a pivot removes its least nonzero site, so columns already
    // consumed do not need to be reconsidered. The tail tracks input rows.
    size_t column{};
    bool independent{};
    while (column < lhs_words) {
      if (!work.take()) return false;
      const auto word = equation[column];
      if (!word) {
        ++column;
        continue;
      }
      const auto bit = column * word_bits + size_t(__builtin_ctzll(word));
      auto& pivot = pivots[bit];
      if (pivot == SIZE_MAX) {
        const auto start = basis.size();
        if (!grow_basis(basis, width, work, err) || !work.take(width)) return false;
        for (size_t i = column; i < width; ++i) basis[start + i] = equation[i];
        pivot = start;
        independent = true;
        break;
      }
      if (!work.take(width - column)) return false;
      for (size_t i = column; i < width; ++i) equation[i] ^= basis[pivot + i];
    }
    if (independent || !equation[width - 1]) continue;

    buffer<topology_weight_congruence> found{memory};
    uint64_t checked{};
    if (!collect_equations(equation, lhs_words, rows, found, work, err) ||
        !check_topology_weighted_parity(bank, slates, slate_count, found.data(), found.size(),
                                        2, memory, work, checked, err)) return false;
    equations = static_cast<buffer<topology_weight_congruence>&&>(found);
    excluded = checked;
    return true;
  }
  return true;
}

bool strengthen_topology_weighted_parity(topology_weighted_certificate& proof, topology_weighted_report& report,
                                        memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (!report.available || report.rational.denominator != 1 ||
      report.lower != report.rational.numerator || proof.selected.empty() || proof.parity_modulus) return true;
  const topology_weight_slate_view view{proof.selected.data(), proof.selected.size()};
  buffer<topology_weight_congruence> equations{memory};
  uint64_t excluded{};
  if (!find_topology_weighted_parity(proof.bank, &view, 1, equations, excluded, memory, work, err)) return false;
  if (!equations.empty()) return publish_parity(proof, report, equations, excluded, &view, 1, memory, work, err);

  constexpr uint64_t allowance = 2'000'000;
  const auto limit = work.limit;
  const bool sliced = work.used < limit && limit - work.used > allowance;
  if (sliced) work.limit = work.used + allowance;
  pair_anchor first{}, second{};
  const auto scanned = find_crossed_pair_anchors(proof, first, second, memory, work, err);
  work.limit = limit;
  if (!scanned) {
    if (!sliced || work.stop != topology_bound_stop::work_limit || err.code != errc::none) return false;
    work.stop = topology_bound_stop::none;
    return true;
  }
  if (!first.sites[0]) return true;

  auto& bank = proof.bank;
  const auto row_count = bank.rows.size(), coordinate_count = bank.coordinates.size();
  if (!prove_crossed_pair_face(proof, report, first, second, memory, work, err)) {
    bank.rows.resize(row_count, err);
    bank.coordinates.resize(coordinate_count, err);
    return false;
  }
  if (bank.rows.size() != row_count) {
    // The previously checked dual prices only covered the predecessor bank.
    proof.dual_prices.clear();
    report.dual = {};
    report.dual_available = report.portfolio_optimal = false;
  }
  return true;
}

} // namespace matsen
