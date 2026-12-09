#include "../../src/topology_certify_connector_chart.hpp"
#include "../../src/topology_certify_block_count.hpp"
#include "../../src/topology_certify_multiblock.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::topology_certify_detail;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "topology certification disjoint blocks at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

constexpr uint64_t full_work = 10'000'000;
constexpr uint64_t memory_bytes = uint64_t{1} << 20;

void exact_connector_chart() {
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  error problem{};
  topology_connector_chart_report report{};
  topology_connector_candidate candidates[]{{0, 1}, {1, 2}, {20, 2}, {21, 4}};

  // The optimistic graph has a chain through the middle contact mask.
  // Its two possible genomes provide opposite links, with no one genome
  // able to realize both links in a three-connector minimum cover.
  CHECK(prove_topology_connector_chart(candidates, 4, 7, 3, memory, work, report, problem));
  CHECK(report.complete && report.excluded && report.mask_connected == 1 && report.assignments);
  const auto sealed_work = report.work;
  CHECK(sealed_work > 1 && memory.current() == 0);

  topology_bound_meter capped{sealed_work - 1};
  CHECK(!prove_topology_connector_chart(candidates, 4, 7, 3, memory, capped, report, problem));
  CHECK(!report.complete && !report.excluded && capped.stop == topology_bound_stop::work_limit);
  CHECK(memory.current() == 0);

  // After moving the final contact, genomes 0–1–5 form a concrete chain.
  candidates[3].genome = 5;
  topology_bound_meter feasible{full_work};
  CHECK(prove_topology_connector_chart(candidates, 4, 7, 3, memory, feasible, report, problem));
  CHECK(report.complete && !report.excluded && report.mask_connected == 1 && report.assignments);
}

void bridge_composition() {
  constexpr size_t leaves = 4, sites = 5;
  constexpr char data[leaves][sites + 1]{"CACAA", "CCAAA", "AACCA", "AAAAT"};
  topology_bound_deviation rows[sites][leaves]{};
  topology_bound_column columns[sites]{};
  for (size_t site = 0; site < sites; ++site) {
    auto& column = columns[site];
    column.deviations = rows[site];
    column.reference_mask = 1;
    for (size_t leaf = 0; leaf < leaves; ++leaf) {
      const auto allele = data[leaf][site];
      if (allele == 'A') continue;
      rows[site][column.size++] = {leaf, uint8_t(allele == 'C' ? 2 : 8)};
    }
  }

  // Each projection is the observed unit path 0–1–5. In the first one,
  // deleting 0–1 separates the first two names. In the second one, that
  // edge separates names one and three. The two splits cross, including
  // the fixed UA on the side shared by the projected reference genomes.
  memory_budget memory{memory_bytes};
  buffer<topology_projected_block> supplied{memory};
  topology_bound_meter work{full_work};
  topology_multiblock_report report{};
  topology_multiblock_certificate proof{memory};
  error problem{};
  CHECK(supplied.push({{1, 2}, 2}, problem));
  CHECK(supplied.push({{3, 4}, 2}, problem));
  CHECK(prove_topology_multiblock({columns, sites, leaves}, 5, supplied, nullptr,
                                  topology_incumbent_kind::none, memory, work, proof, report, problem));
  CHECK(report.available && report.complete && report.lower == 6);
  CHECK(proof.blocks.size() == 2 && proof.pairs.size() == 1);
  for (const auto& block : proof.blocks) {
    CHECK(block.distinct == 3 && block.components == 1);
    CHECK(block.connectors == 0 && block.chart_gain == 0 && block.lower == 2);
  }
  const auto& pair = proof.pairs[0];
  CHECK(pair.left == 0 && pair.right == 1);
  CHECK((pair.left_first | pair.left_second) == 1 && (pair.right_first | pair.right_second) == 1);
}

void full_width_projection() {
  topology_bound_column columns[topology_projected_block::capacity]{};
  uint64_t coordinates[topology_projected_block::capacity]{};
  for (size_t site = 0; site < topology_projected_block::capacity; ++site) {
    columns[site].reference_mask = 1;
    coordinates[site] = site + 1;
  }
  const topology_bound_deviation end[]{{0, 8}};
  columns[topology_projected_block::capacity - 1] = {end, 1, 1};
  memory_budget memory{memory_bytes};
  topology_bound_meter work{full_work};
  topology_counted_block counted{memory};
  error problem{};
  CHECK(count_topology_block({columns, topology_projected_block::capacity, 1}, coordinates,
                             topology_projected_block::capacity, memory, work, counted, problem));
  CHECK(counted.components == 1 && counted.lower == 1);
  CHECK(counted.rows.size() == 2 && counted.rows[0] == 0 && counted.rows[1] == (uint64_t{3} << 62));
  CHECK(counted.names_to_row[0] == 1 && counted.names_to_row[1] == 0);
}

} // namespace

int main() {
  exact_connector_chart();
  bridge_composition();
  full_width_projection();
}
