#include "topology_certify_continuation.hpp"

#include "topology_certify_arrangement_cuts.hpp"
#include "topology_certify_one_spend.hpp"
#include "topology_certify_pivot.hpp"
#include "topology_certify_refinement.hpp"
#include "topology_certify_structure.hpp"
#include "topology_certify_weighted.hpp"

namespace matsen::topology_certify_detail {
namespace {

struct named_scope {
  buffer<uint64_t> required, forbidden;
  size_t words{};
  bool inconsistent{};

  named_scope(size_t stride, memory_budget& memory) noexcept
      : required{memory, true}, forbidden{memory, true}, words{stride} {}

  topology_reprice_scope view() const noexcept {
    return {required.data(), required.size() / words, forbidden.data(), forbidden.size() / words};
  }
  topology_network_scope network() const noexcept {
    const auto scope = view();
    return {scope.required, scope.forbidden, scope.required_count, scope.forbidden_count};
  }

  bool copy(topology_reprice_scope scope, topology_bound_meter& work, error& err) noexcept {
    const auto copy_rows = [&](buffer<uint64_t>& out, const uint64_t* in, size_t count) noexcept {
      if (!work.take(count) || !out.resize(count, err)) return false;
      for (size_t i = 0; i < count; ++i) out[i] = in[i];
      return true;
    };
    return copy_rows(required, scope.required, scope.required_count * words) &&
           copy_rows(forbidden, scope.forbidden, scope.forbidden_count * words);
  }

  bool equal(const uint64_t* a, const uint64_t* b, topology_bound_meter& work, bool& same) const noexcept {
    if (!work.take(words)) return false;
    same = true;
    for (size_t i = 0; i < words; ++i) same &= a[i] == b[i];
    return true;
  }

  bool add(const uint64_t* cut, bool present, topology_bound_meter& work, error& err) noexcept {
    auto& same_side = present ? required : forbidden;
    auto& other_side = present ? forbidden : required;
    for (size_t i = 0; i < other_side.size(); i += words) {
      bool same{};
      if (!equal(cut, other_side.data() + i, work, same)) return false;
      if (same) { inconsistent = true; return true; }
    }
    for (size_t i = 0; i < same_side.size(); i += words) {
      bool same{}, crosses{};
      const auto* old = same_side.data() + i;
      if (!equal(cut, old, work, same) ||
          (present && !topology_structure_detail::cuts_cross(cut, old, words, work, crosses))) return false;
      if (crosses) { inconsistent = true; return true; }
      if (same) return true;
    }
    const auto old = same_side.size();
    if (old > SIZE_MAX - words) return fail(err, errc::overflow, old, "named scope overflows");
    if (!work.take(old + words) || !same_side.resize(old + words, err)) return false;
    for (size_t i = 0; i < words; ++i) same_side[old + i] = cut[i];
    return true;
  }
};

struct pinned_projection {
  topology_projected_block block{};
  uint64_t score{};
};

bool order_sites(topology_projected_block& block, topology_bound_meter& work) noexcept {
  for (size_t i = 1; i < block.count; ++i) {
    const auto site = block.sites[i];
    auto place = i;
    while (place && block.sites[place - 1] > site) {
      if (!work.take()) return false;
      block.sites[place] = block.sites[place - 1];
      --place;
    }
    if (!work.take()) return false;
    block.sites[place] = site;
  }
  return true;
}

bool add_pinned(buffer<pinned_projection>& groups, topology_projected_block block, uint64_t score,
                topology_bound_meter& work, error& err) noexcept {
  if (block.count < 2) return true;
  if (!order_sites(block, work)) return false;
  size_t place{};
  for (; place < groups.size(); ++place) {
    const auto& prior = groups[place].block;
    if (!work.take(block.count)) return false;
    if (block.count > prior.count) continue;
    if (block.count < prior.count) break;
    size_t i{};
    while (i < block.count && block.sites[i] == prior.sites[i]) ++i;
    if (i == block.count) return true;
    if (block.sites[i] < prior.sites[i]) break;
  }
  const auto old = groups.size();
  if (!work.take(old) || !groups.resize(old + 1, err)) return false;
  for (size_t i = old; i > place; --i) groups[i] = groups[i - 1];
  groups[place] = {block, score};
  return true;
}

bool pinned_groups(const topology_reprice_input& request, const topology_reprice_scoped_budget& budget,
                   buffer<pinned_projection>& groups, topology_bound_meter& work, error& err) noexcept {
  for (size_t i = 0; i < budget.blocks.size(); ++i) {
    if (!work.take()) return false;
    const auto& range = budget.blocks[i];
    if (range.minimum == range.maximum &&
        !add_pinned(groups, request.blocks[i].block, range.minimum, work, err)) return false;
  }
  for (size_t i = 0; i < budget.weighted.size(); ++i) {
    if (!work.take()) return false;
    const auto& range = budget.weighted[i];
    if (range.minimum != range.maximum) continue;
    const auto& row = request.bank->rows[request.selection[i].row];
    if (row.count > topology_projected_block::capacity) continue;
    topology_projected_block block{};
    block.count = uint8_t(row.count);
    if (!work.take(row.count)) return false;
    for (size_t j = 0; j < row.count; ++j) block.sites[j] = request.bank->coordinates[row.first + j].site;
    if (!add_pinned(groups, block, range.minimum, work, err)) return false;
  }
  return true;
}

bool price_branch(const topology_reprice_input& request, named_scope& scope,
                  const topology_reprice_equality& equality, memory_budget& memory,
                  topology_bound_meter& work, topology_reprice_scoped_budget& budget,
                  bool& excluded, error& err) noexcept {
  buffer<uint64_t> mask{memory, true};
  if (!work.take(scope.words) || !mask.resize(scope.words, err)) return false;
  for (size_t round = 0; round < 4; ++round) {
    budget.points.clear();
    budget.blocks.clear();
    budget.weighted.clear();
    uint64_t score{};
    if (scope.inconsistent) { excluded = true; return true; }
    if (!price_topology_cutoff_scope(request, scope.view(), &equality, 1, memory, work, score, err, &budget))
      return false;
    if (score > request.cutoff) { excluded = true; return true; }
    if (round == 3) break;
    const auto before = scope.required.size() + scope.forbidden.size();
    for (size_t i = 0; i < budget.points.size(); ++i) {
      if (!work.take()) return false;
      const auto& point = budget.points[i];
      if (point.maximum != 1 && point.minimum < 2) continue;
      const auto& column = request.original.columns[i];
      uint8_t states = column.reference_mask;
      size_t count{};
      if (!work.take(mask.size()) || !work.take(column.size)) return false;
      for (auto& word : mask) word = 0;
      for (size_t j = 0; j < column.size; ++j) {
        const auto& observation = column.deviations[j];
        if (observation.mask == column.reference_mask) continue;
        states |= observation.mask;
        ++count;
        mask[observation.leaf / 64] |= uint64_t{1} << (observation.leaf % 64);
      }
      if (__builtin_popcount(unsigned(states)) != 2 || count < 2 || count >= request.original.leaves) continue;
      if (!scope.add(mask.data(), point.maximum == 1, work, err)) return false;
      if (scope.inconsistent) { excluded = true; return true; }
    }
    if (scope.required.size() + scope.forbidden.size() == before) break;
  }
  return true;
}

bool build_cover(const topology_reprice_input& request, const topology_pivot_result& pivot,
                 const topology_reprice_equality& equality, const named_scope& scope,
                 const topology_reprice_scoped_budget& budget, memory_budget& memory,
                 topology_bound_meter& work, topology_arrangement_cover& cover,
                 topology_cutoff_continuation& report, bool& excluded, error& err) noexcept {
  buffer<pinned_projection> groups{memory, true};
  if (!pinned_groups(request, budget, groups, work, err)) return false;
  topology_arrangement_limits limits{};
  topology_near_floor_report geometry{};
  const auto& owner = request.blocks[pivot.block].block;
  if (equality.score == pivot.intrinsic &&
      !cover_topology_arrangements(pivot.counted, owner.count, pivot.intrinsic, equality.score,
                                   scope.network(), memory, work, cover, geometry, err, limits)) return false;
  size_t checked{};
  for (const auto& group : groups) {
    if (cover.complete && cover.cases.empty()) { excluded = true; return true; }
    const auto& block = group.block;
    if (!work.take(block.count)) return false;
    bool is_pivot = block.count == equality.count;
    for (size_t i = 0; is_pivot && i < block.count; ++i) is_pivot = block.sites[i] == equality.sites[i];
    if (is_pivot) continue;
    if (checked++ >= 32) break;
    topology_counted_block counted{memory};
    if (!count_topology_block(request.original, block.sites, block.count, memory, work, counted, err)) return false;
    if (group.score < counted.lower) { excluded = true; return true; }
    if (group.score - counted.lower > 1 || counted.rows.size() > 40) continue;
    topology_arrangement_cover local{memory};
    if (!cover_topology_arrangements(counted, block.count, counted.lower, group.score, scope.network(),
                                     memory, work, local, geometry, err, limits)) return false;
    if (!local.complete) continue;
    ++report.cover_groups;
    if (local.cases.empty()) { excluded = true; return true; }
    if (!cover.complete) {
      cover = static_cast<topology_arrangement_cover&&>(local);
      continue;
    }
    topology_arrangement_cover joined{memory};
    if (!join_topology_arrangements(cover, local, memory, work, joined, err, limits)) return false;
    if (joined.complete) cover = static_cast<topology_arrangement_cover&&>(joined);
  }
  excluded = cover.complete && cover.cases.empty();
  return true;
}

bool check_score_arm(const topology_reprice_input& request, const topology_pivot_result& pivot,
                     const topology_reprice_result& offered, uint64_t score, named_scope& scope,
                     memory_budget& memory, topology_bound_meter& work,
                     topology_cutoff_continuation& report, bool& excluded, error& err) noexcept {
  const auto& owner = request.blocks[pivot.block].block;
  auto sorted = owner;
  if (!order_sites(sorted, work)) return false;
  const topology_reprice_equality equality{sorted.sites, sorted.count, score};
  topology_reprice_scoped_budget budget{memory};
  topology_arrangement_cover cover{memory};
  for (size_t phase = 0; phase < 3; ++phase) {
    if (!price_branch(request, scope, equality, memory, work, budget, excluded, err)) return false;
    if (excluded) return true;
    if (!phase) {
      topology_reprice_branch_report paired{};
      if (!tighten_topology_cutoff_branch(request, equality, scope.required, scope.forbidden,
                                          memory, work, budget, paired, err)) return false;
      if (paired.excluded) { excluded = true; return true; }
    }
    cover = topology_arrangement_cover{memory};
    if (!build_cover(request, pivot, equality, scope, budget, memory, work, cover, report, excluded, err))
      return false;
    if (excluded) return true;
    if (!cover.complete || phase == 2) break;
    topology_arrangement_cuts consequences{memory};
    if (!derive_topology_arrangement_cuts(cover, scope.words, offered.cuts.data(),
                                          offered.cuts.size() / scope.words, work, consequences, err)) return false;
    if (!consequences.complete || (consequences.required.empty() && consequences.forbidden.empty())) break;
    for (size_t i = 0; i < consequences.required.size(); i += scope.words)
      if (!scope.add(consequences.required.data() + i, true, work, err)) return false;
    for (size_t i = 0; i < consequences.forbidden.size(); i += scope.words)
      if (!scope.add(consequences.forbidden.data() + i, false, work, err)) return false;
  }

  topology_near_floor_limits limits{};
  buffer<topology_network_scope> open{memory, true};
  buffer<topology_near_floor_outcome> outcomes{memory, true};
  if (cover.complete && cover.cases.size() <= limits.scopes) {
    report.cover_cases += cover.cases.size();
    for (size_t i = 0; i < cover.cases.size(); ++i) {
      const auto row = cover.scope(i);
      const topology_reprice_scope price_scope{row.required, row.required_count, row.forbidden, row.forbidden_count};
      uint64_t lower{};
      if (!price_topology_cutoff_scope(request, price_scope, &equality, 1, memory, work, lower, err))
        return false;
      if (lower <= request.cutoff && (!work.take() || !open.push(row, err))) return false;
    }
  } else if (!work.take() || !open.push(scope.network(), err)) {
    return false;
  }
  if (!open.empty()) {
    topology_near_floor_report geometry{};
    report.symbolic_cases += open.size();
    if (!work.take(open.size()) || !outcomes.resize(open.size(), err) ||
        !check_topology_near_floor(pivot.counted, owner.count, pivot.intrinsic, score, score,
                                  open.data(), open.size(), memory, work, geometry, outcomes.data(), err, limits))
      return false;
    size_t chart_checks{};
    for (size_t i = 0; i < outcomes.size(); ++i) {
      if (outcomes[i] == topology_near_floor_outcome::excluded) continue;
      if (++chart_checks > 4) return true;
      const auto row = open[i];
      const topology_refinement_scope region{row.required, row.required_count, row.forbidden,
                                             row.forbidden_count, scope.words};
      topology_refinement_report chart{};
      const auto ceiling = work.limit;
      constexpr uint64_t chart_slice = 25'000'000;
      const bool sliced = chart_slice < ceiling - work.used;
      if (sliced) work.limit = work.used + chart_slice;
      const auto checked = prove_topology_refinements(request.original, region, request.cutoff,
          memory, work, chart, err, topology_refinement_method::chart);
      work.limit = ceiling;
      if (!checked && sliced && work.stop == topology_bound_stop::work_limit && err.code == errc::none) {
        work.stop = topology_bound_stop::none;
        return true;
      }
      if (!checked) return false;
      if (!chart.target_excluded) return true;
    }
  }
  excluded = true;
  return true;
}

} // namespace

bool prove_topology_cutoff_continuation(const topology_reprice_input& request,
                                       const topology_reprice_result& current,
                                       const topology_reprice_result* previous, uint64_t checked_lower,
                                       memory_budget& memory, topology_bound_meter& work,
                                       topology_cutoff_continuation& out, error& err) noexcept {
  out.target = request.cutoff;
  if (current.excluded || current.cutoff != request.cutoff || !current.words ||
      checked_lower != request.cutoff || request.cutoff == UINT64_MAX) return true;
  const auto words = current.words;
  const topology_reprice_scope parent{current.required.data(), current.required.size() / words,
                                    current.forbidden.data(), current.forbidden.size() / words};
  topology_one_spend_result spend{};
  if (!prove_topology_one_spend(request, parent, checked_lower, memory, work, spend, err)) return false;
  if (spend.excluded) {
    out.method = topology_continuation_method::one_spend;
    out.lower = spend.lower;
    out.score_arms = spend.tested;
    return true;
  }
  if (!previous || !previous->excluded || request.original.leaves > 512) return true;
  topology_pivot_result pivot{memory};
  if (!discover_topology_pivot(request, current, *previous, memory, work, pivot, err)) return false;
  if (pivot.parent_excluded) {
    out.method = topology_continuation_method::scope;
    out.lower = out.target + 1;
    return true;
  }
  if (!pivot.available || pivot.maximum < pivot.minimum || pivot.minimum < pivot.intrinsic ||
      pivot.maximum - pivot.intrinsic > 1) return true;
  const auto rule = pivot.scope();
  const auto premises = rule.required_count + rule.forbidden_count;
  if (premises > 3) return true;
  out.pivot = pivot.block + 1;
  for (uint64_t score = pivot.minimum; score <= pivot.maximum; ++score) {
    ++out.score_arms;
    const size_t arms = size_t{1} << premises;
    for (size_t arm = 0; arm < arms; ++arm) {
      ++out.split_arms;
      // The certified rule excludes just its own premise assignment at
      // the intrinsic floor. At the lifted score every assignment is open.
      if (pivot.rule && score == pivot.intrinsic && arm == arms - 1) continue;
      named_scope scoped{words, memory};
      if (!scoped.copy(parent, work, err)) return false;
      for (size_t i = 0; i < premises; ++i) {
        const bool required = i < rule.required_count;
        const auto* cut = required ? rule.required + i * words :
                          rule.forbidden + (i - rule.required_count) * words;
        if (!scoped.add(cut, required == bool(arm & (size_t{1} << i)), work, err)) return false;
      }
      bool excluded{};
      if (!check_score_arm(request, pivot, current, score, scoped, memory, work, out, excluded, err)) return false;
      if (!excluded) return true;
    }
  }
  out.method = topology_continuation_method::pivot;
  out.lower = out.target + 1;
  return true;
}

} // namespace matsen::topology_certify_detail
