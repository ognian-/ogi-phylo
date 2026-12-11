#include "../../src/topology_certify_block_count.hpp"
#include "../../src/topology_certify_reprice.hpp"
#include "../../src/topology_certify_structure.hpp"
#include "../../src/topology_certify_surplus.hpp"
#include "../../src/topology_certify_weighted.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::topology_certify_detail;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "topology cutoff repricing at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

constexpr uint64_t full_work = 10'000'000, memory_bytes = uint64_t{4} << 20;

void crossing_columns() {
  constexpr topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}};
  const topology_bound_column columns[]{{a, 2, 1}, {b, 2, 1}};
  const topology_reprice_input input{{columns, 2, 4}, 2};
  topology_reprice_limits limits{};
  limits.networks = false;
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  topology_reprice_result proof{memory};
  error problem{};
  CHECK(prove_topology_reprice(input, limits, memory, work, proof, problem));
  CHECK(proof.excluded && proof.complete && proof.lower == 3 && proof.scope_lower == 2);
  CHECK(proof.cases.size() == 1 && proof.required.empty() && proof.forbidden.empty());
  const auto& row = proof.cases[0];
  CHECK(row.site == 1 && row.omitted_lower == 3 && row.present_lower == 3 &&
        row.admitted == topology_reprice_admission::excluded);

  memory_budget capped_memory{memory_bytes};
  topology_bound_meter capped{work.used - 1};
  topology_reprice_result open{capped_memory};
  CHECK(!prove_topology_reprice(input, limits, capped_memory, capped, open, problem));
  CHECK(!open.excluded && !open.lower && open.cases.empty() &&
        capped.stop == topology_bound_stop::work_limit && problem.code == errc::none);

  ogi::stop_source cancellation{};
  CHECK(cancellation.request_stop());
  topology_bound_meter cancelled{full_work, 0, cancellation.get_token()};
  topology_reprice_result interrupted{capped_memory};
  CHECK(!prove_topology_reprice(input, limits, capped_memory, cancelled, interrupted, problem));
  CHECK(cancelled.stop == topology_bound_stop::cancelled && cancelled.used == 0 &&
        interrupted.cases.empty() && !interrupted.excluded && !interrupted.lower);
}

void repeat_on_required_cut() {
  constexpr topology_bound_deviation a[]{{1, 2}, {4, 2}}, b[]{{2, 2}};
  const topology_bound_column columns[]{{a, 2, 1}, {b, 1, 1}};
  const topology_bound_input input{columns, 2, 5};
  constexpr uint64_t sites[]{1, 2};
  constexpr uint64_t required[]{3};
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  topology_counted_block counted{memory};
  error problem{};
  CHECK(count_topology_block(input, sites, 2, memory, work, counted, problem));
  CHECK(counted.lower == 2 && counted.rows.size() == 3);
  uint64_t lower{};
  CHECK(price_topology_cutoff_block(input, counted, sites, 2, counted.lower, {required, 1},
                                   memory, work, lower, problem));
  CHECK(lower == 3);
  constexpr uint64_t crossing[]{5};
  CHECK(price_topology_cutoff_block(input, counted, sites, 2, counted.lower, {required, 1, required, 1},
                                   memory, work, lower, problem));
  CHECK(lower == UINT64_MAX);
  CHECK(price_topology_cutoff_block(input, counted, sites, 2, counted.lower, {crossing, 1},
                                   memory, work, lower, problem));
  CHECK(lower >= 2);
}

void selected_cut_priority() {
  constexpr topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{3, 2}};
  const topology_bound_column columns[]{{a, 2, 1}, {b, 2, 1}, {c, 1, 1}};
  const topology_bound_input original{columns, 3, 4};
  constexpr topology_projected_block anchor{{3}, 1};
  constexpr uint64_t marker = 1, source_cut = 5;
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  error problem{};
  topology_weighted_bank bank{memory};
  CHECK(initialize_topology_weighted(original, bank, memory, work, problem));
  CHECK(price_topology_weighted_markers(original, anchor, 1, &marker, 1, 0, bank, memory, work, problem));
  const topology_weight_selection selection{0, {1, 1}};
  topology_reprice_input input{original, 3};
  input.bank = &bank;
  input.selection = &selection;
  input.selection_count = 1;
  input.candidate_masks = &source_cut;
  input.mask_count = 1;
  topology_reprice_limits limits{};
  limits.cuts = 1;
  constexpr bool priorities[]{false, true};
  for (const bool prefer_selected : priorities) {
    input.prefer_selected_cuts = prefer_selected;
    topology_reprice_result proof{memory};
    CHECK(prove_topology_reprice(input, limits, memory, work, proof, problem));
    CHECK(proof.excluded && proof.lower == 4 && proof.cases.size() == 1);
    const auto& row = proof.cases[0];
    CHECK(row.site == (prefer_selected ? marker : 0));
    CHECK(proof.cuts[row.cut_offset] == (prefer_selected ? 3 : source_cut));
  }
}

void surplus_binding_cut_priority() {
  constexpr topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}};
  const topology_bound_column columns[]{{a, 2, 1}, {b, 2, 1}};
  constexpr topology_reprice_block blocks[]{{{{1}, 1}, 1}, {{{2}, 1}, 1}};
  constexpr topology_surplus_range ranges[]{{0, 0}, {1, 1}};
  constexpr uint64_t source_cut = 5;
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  error problem{};
  topology_structure_bank structure{memory};
  CHECK(structure.blocks.push({blocks[0].block, 1}, problem));
  CHECK(structure.blocks.push({blocks[1].block, 1}, problem));
  CHECK(structure.cuts.push(3, problem) && structure.cuts.push(5, problem));
  CHECK(structure.clauses.push({topology_structure_rule::split_crossing, 0, 1, 1, 1, 0, 1}, problem));
  topology_reprice_input input{{columns, 2, 4}, 2, blocks, 2};
  input.structure = &structure;
  input.binding_ranges = ranges;
  input.candidate_masks = &source_cut;
  input.mask_count = 1;
  topology_reprice_limits limits{};
  limits.cuts = 1;
  topology_reprice_result proof{memory};
  CHECK(prove_topology_reprice(input, limits, memory, work, proof, problem));
  CHECK(proof.excluded && proof.lower == 3 && proof.cases.size() == 1 && proof.cuts[0] == 3);
}

void checked_scoped_surplus() {
  constexpr topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{0, 2}, {3, 2}};
  const topology_bound_column columns[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  constexpr topology_reprice_block blocks[]{{{{1}, 1}, 1}, {{{2}, 1}, 1}, {{{3}, 1}, 1}};
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  error problem{};
  topology_structure_bank structure{memory};
  for (const auto& block : blocks) CHECK(structure.blocks.push({block.block, block.floor}, problem));
  CHECK(structure.ranks.push({0, 1, 1}, problem));
  CHECK(structure.ranks.push({0, 2, 1}, problem));
  CHECK(structure.ranks.push({1, 2, 1}, problem));
  topology_reprice_input input{{columns, 3, 4}, 4, blocks, 3};
  input.structure = &structure;
  topology_reprice_limits limits{};
  limits.cuts = 0;
  limits.networks = false;
  limits.palettes = false;
  limits.automatic_search = true;
  topology_reprice_result proof{memory};
  CHECK(prove_topology_reprice(input, limits, memory, work, proof, problem));
  CHECK(proof.excluded && proof.scope_lower == 5 && proof.lower == 5 && proof.cases.empty());

  input.cutoff = 5;
  topology_reprice_result open{memory};
  CHECK(prove_topology_reprice(input, limits, memory, work, open, problem));
  CHECK(!open.excluded && open.scope_lower == 5 && open.lower == 0);

  // Keep only the first rank. At the exact model's floor of four,
  // block 2 must pay zero excess. Omitting its binary split rules out
  // that range, and presence itself makes both other blocks pay two.
  CHECK(structure.ranks.resize(1, problem));
  constexpr topology_surplus_range bindings[]{{0, 1}, {0, 1}, {0, 0}};
  constexpr uint64_t third = 3;
  input.cutoff = 4;
  input.binding_ranges = bindings;
  input.candidate_sites = &third;
  input.candidate_count = 1;
  limits.cuts = 1;
  topology_reprice_result bound{memory};
  CHECK(prove_topology_reprice(input, limits, memory, work, bound, problem));
  CHECK(bound.excluded && bound.scope_lower == 4 && bound.lower == 5 && bound.cases.size() == 1);
  CHECK(bound.cases[0].present_lower == 5 && bound.cases[0].omitted_lower == 5);
}

void selected_marker_uses_anchor_scope() {
  constexpr topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{1, 2}, {2, 2}};
  const topology_bound_column columns[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}, {a, 2, 1}, {b, 2, 1}};
  const topology_bound_input original{columns, 5, 4};
  constexpr topology_reprice_block anchor{{{1, 2}, 2}, 3};
  constexpr uint64_t marker = 3, independent[]{4, 5};
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  error problem{};
  topology_weighted_bank bank{memory};
  CHECK(initialize_topology_weighted(original, bank, memory, work, problem));
  CHECK(price_topology_weighted_markers(original, anchor.block, anchor.floor, &marker, 1,
                                       0, bank, memory, work, problem));
  // A proposal can retain a weaker valid marker row. Its constituents
  // still have their original checked prices in the current scope.
  bank.rows[0].excess = {0, 1};
  CHECK(append_topology_weighted_block(bank, independent, 2, 3, topology_weight_kind::projection,
                                      0, work, problem));
  constexpr topology_weight_selection selection[]{{0, {1, 1}}, {1, {1, 1}}};
  topology_reprice_input input{original, 6, &anchor, 1};
  input.bank = &bank;
  input.selection = selection;
  input.selection_count = 2;
  topology_reprice_limits limits{};
  limits.cuts = 0;
  topology_reprice_result proof{memory};
  CHECK(prove_topology_reprice(input, limits, memory, work, proof, problem));
  CHECK(proof.excluded && proof.lower == 7 && proof.scope_lower == 7 && proof.cases.empty());
}

void wide_paid_group() {
  constexpr topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}};
  constexpr size_t width = 34;
  topology_bound_column columns[width]{};
  topology_weight_coordinate sites[width]{};
  for (size_t i = 0; i < width; ++i) {
    columns[i] = {i % 2 ? a : b, 2, 1};
    sites[i].site = i + 1;
  }
  const topology_bound_input original{columns, width, 4};
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  error problem{};
  topology_weighted_bank bank{memory};
  CHECK(initialize_topology_weighted(original, bank, memory, work, problem));
  CHECK(append_topology_weighted(bank, sites, width, {0, 1}, topology_weight_kind::markers,
                                 0, 0, 0, work, problem));
  topology_weight_selection selection{0, {1, 2}};
  topology_reprice_input input{original, 50};
  input.bank = &bank;
  input.selection = &selection;
  input.selection_count = 1;
  topology_reprice_result proof{memory};
  CHECK(prove_topology_reprice(input, {}, memory, work, proof, problem));
  CHECK(proof.excluded && proof.lower == 51 && proof.weighted_prices > 0);

  topology_weight_selection excess[]{selection, {0, {3, 4}}};
  input.selection = excess;
  input.selection_count = 2;
  topology_reprice_result rejected{memory};
  CHECK(!prove_topology_reprice(input, {}, memory, work, rejected, problem));
  CHECK(problem.code == errc::invalid_graph && !rejected.excluded);
}

} // namespace

int main() {
  crossing_columns();
  repeat_on_required_cut();
  selected_cut_priority();
  surplus_binding_cut_priority();
  checked_scoped_surplus();
  selected_marker_uses_anchor_scope();
  wide_paid_group();
}
