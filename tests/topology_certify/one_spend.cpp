#include "../../src/topology_certify_one_spend.hpp"
#include "../../src/topology_certify_weighted.hpp"
#include "../../src/topology_certify_wide_connector.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::topology_certify_detail;

void check(bool passed, const char* text, int line) {
  if (passed) return;
  fprintf(stderr, "one-spend proof at line %d: %s\n", line, text);
  exit(1);
}
#define CHECK(value) check(bool(value), #value, __LINE__)

void wide_alleles() {
  const topology_wide_genome ancestral{};
  const auto changed = ancestral.with(30, 2).with(31, 1).with(32, 3).with(63, 1);
  CHECK(changed.allele(30) == 2 && changed.allele(31) == 1 && changed.allele(32) == 3);
  CHECK(changed.allele(33) == 0 && changed.allele(63) == 1);
  CHECK(topology_wide_hamming(ancestral, changed) == 4);
  CHECK(topology_wide_hamming(changed, changed.with(32, 1)) == 1);
  CHECK(ancestral.with(31, 3) < ancestral.with(32, 1));
}

void wide_catalogue() {
  topology_bound_deviation derived[]{{0, 2}, {1, 2}};
  topology_bound_column columns[33]{};
  uint64_t coordinates[33]{};
  for (size_t i = 0; i < 33; ++i) {
    columns[i].reference_mask = 1;
    coordinates[i] = i + 1;
  }
  columns[31] = columns[32] = {derived, 2, 1};
  const topology_bound_input input{columns, 33, 4};
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{1'000'000};
  error err{};
  topology_wide_catalogue catalogue{memory};
  CHECK(collect_topology_wide_catalogue(input, coordinates, 33, 2, {}, memory, work, catalogue, err));
  CHECK(catalogue.complete && catalogue.observed.size() == 2 && catalogue.names_to_row.size() == 5);
  CHECK(catalogue.components == 2 && catalogue.unseen == 1 && catalogue.supports.size() == 2);
  CHECK(catalogue.observed[1].allele(31) == 1 && catalogue.observed[1].allele(32) == 1);
  CHECK(catalogue.names_to_row[0] == 1 && catalogue.names_to_row[4] == 0);
  for (const auto& support : catalogue.supports)
    CHECK(topology_wide_hamming(support.latent[0], catalogue.observed[0]) == 1 &&
          topology_wide_hamming(support.latent[0], catalogue.observed[1]) == 1);

  const uint64_t original_split = 3, crossing_split = 5;
  const topology_reprice_scope absent{.forbidden = &original_split, .forbidden_count = 1};
  const topology_reprice_scope required{.required = &crossing_split, .required_count = 1};
  topology_wide_bridge_result proof;
  CHECK(check_topology_wide_bridges(catalogue, absent, 2, memory, work, proof, err));
  CHECK(proof.excluded && proof.exact_graphs == 2 && !proof.repeated_graphs);
  CHECK(check_topology_wide_bridges(catalogue, required, 3, memory, work, proof, err));
  CHECK(proof.excluded && !proof.exact_graphs && proof.repeated_graphs == 4);
  CHECK(check_topology_wide_bridges(catalogue, {}, 3, memory, work, proof, err) && !proof.excluded);

  topology_network_limits limits;
  limits.cases = 1;
  topology_wide_catalogue capped{memory};
  CHECK(collect_topology_wide_catalogue(input, coordinates, 33, 2, limits, memory, work, capped, err));
  CHECK(!capped.complete && capped.cap == topology_network_cap::cases && capped.supports.size() == 1);
  CHECK(check_topology_wide_bridges(capped, absent, 2, memory, work, proof, err));
  CHECK(!proof.excluded && !proof.exact_graphs);

  const uint64_t ua_mask = 17;
  const topology_reprice_scope wrong{.forbidden = &ua_mask, .forbidden_count = 1};
  CHECK(!check_topology_wide_bridges(catalogue, wrong, 2, memory, work, proof, err));
  CHECK(err.code == errc::invalid_graph && !proof.excluded);
}

void exhaustive_spends() {
  // At most one of these three crossing binary splits can be present.
  // Hence a weak prior lower of four is valid and each exclusive spend
  // at four forces an impossible pair of remaining cost-one columns.
  const topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{0, 2}, {3, 2}};
  const topology_bound_column columns[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  const topology_bound_input input{columns, 3, 4};
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{1'000'000};
  error err{};
  topology_weighted_bank bank{memory};
  CHECK(initialize_topology_weighted(input, bank, memory, work, err));
  const uint64_t site = 1;
  CHECK(append_topology_weighted_block(bank, &site, 1, 1, topology_weight_kind::intrinsic, 0, work, err));
  const topology_weight_selection selection{0, {1, 1}};
  topology_reprice_input request;
  request.original = input;
  request.cutoff = 4;
  request.bank = &bank;
  request.selection = &selection;
  request.selection_count = 1;
  topology_unit_owners owners{memory};
  CHECK(collect_topology_unit_owners(request, memory, work, owners, err));
  CHECK(owners.available && owners.floor == 3 && owners.owners.size() == 3);
  CHECK(owners.owners[0].weighted_row == 0 && owners.owners[1].weighted_row == SIZE_MAX);
  topology_one_spend_result proof;
  CHECK(prove_topology_one_spend(request, {}, 4, memory, work, proof, err));
  CHECK(proof.available && proof.complete && proof.excluded && proof.lower == 5);
  CHECK(proof.owners == 3 && proof.tested == 3 && proof.direct_excluded == 3 && !proof.open);
  CHECK(prove_topology_one_spend(request, {}, 3, memory, work, proof, err));
  CHECK(!proof.available && !proof.excluded && proof.lower == 3);
  const topology_weight_selection overlapping[]{selection, selection};
  request.selection = overlapping;
  request.selection_count = 2;
  topology_unit_owners declined{memory};
  CHECK(collect_topology_unit_owners(request, memory, work, declined, err) && !declined.available);
}

void component_tie() {
  const topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}};
  const topology_bound_column columns[]{{a, 2, 1}, {b, 2, 1}, {a, 2, 1}, {b, 2, 1}};
  const topology_bound_input input{columns, 4, 4};
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{1'000'000};
  error err{};
  topology_weighted_certificate proof{memory};
  CHECK(initialize_topology_weighted(input, proof.bank, memory, work, err));
  const topology_projected_block blocks[]{{{1}, 1}, {{2}, 1}, {{3}, 1}, {{4}, 1}};
  // The first valid clause overlaps both members of the exact smaller
  // slate. The search must discard it to preserve the entire charge.
  CHECK(append_topology_weighted_threshold(proof.bank, blocks[0], 1, 1, &blocks[3], 1, 1, 0, 3, work, err));
  CHECK(append_topology_weighted_threshold(proof.bank, blocks[0], 1, 1, &blocks[1], 1, 1, 0, 1, work, err));
  CHECK(append_topology_weighted_threshold(proof.bank, blocks[2], 1, 1, &blocks[3], 1, 1, 2, 3, work, err));
  const topology_weight_coordinate component[]{{1}, {2}, {3}, {4}};
  CHECK(append_topology_weighted(proof.bank, component, 4, {2, 1}, topology_weight_kind::component,
                                 0, 4, 0, work, err));
  CHECK(proof.selected.push({3, {1, 1}}, err));
  CHECK(proof.dual_prices.resize(4, err));
  proof.dual_prices[0] = proof.dual_prices[2] = {1, 1};
  topology_weighted_report report;
  CHECK(check_topology_weighted(proof.bank, {proof.selected.data(), proof.selected.size()},
                                 proof.dual_prices.data(), memory, work, report, err));
  CHECK(report.portfolio_optimal && report.lower == 6);
  CHECK(polish_topology_weighted(proof, report, memory, work, err));
  CHECK(report.portfolio_optimal && report.lower == 6 && proof.selected.size() == 2);
  CHECK(proof.selected[0].row == 1 && proof.selected[1].row == 2);
}
} // namespace

int main() {
  wide_alleles();
  wide_catalogue();
  exhaustive_spends();
  component_tie();
  puts("two-word connector and one-spend proofs passed");
}
