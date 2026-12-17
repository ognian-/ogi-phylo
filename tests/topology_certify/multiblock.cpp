#include "../../src/topology_certify_connector_chart.hpp"
#include "../../src/topology_certify_block_count.hpp"
#include "../../src/topology_certify_block_partition.hpp"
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
  topology_width_candidates widths{};
  CHECK(prove_topology_multiblock({columns, sites, leaves}, 5, supplied, nullptr,
                                  topology_incumbent_kind::none, memory, work, proof, report, problem, &widths));
  CHECK(!widths.primary);
  for (const auto& entry : widths.by_width) CHECK(entry.blocks.empty());
  for (const auto& entry : widths.runners) CHECK(entry.blocks.empty());
  CHECK(report.available && report.complete && report.lower == 6);
  CHECK(proof.blocks.size() == 2 && proof.pairs.size() == 1);
  for (const auto& block : proof.blocks) {
    CHECK(block.distinct == 3 && block.components == 1);
    CHECK(block.connectors == 0 && block.chart_gain == 0 && block.lower == 2);
  }
  const auto& pair = proof.pairs[0];
  CHECK(pair.left == 0 && pair.right == 1);
  CHECK((pair.left_first | pair.left_second) == 1 && (pair.right_first | pair.right_second) == 1);

  topology_bound_meter replay{work.used};
  CHECK(prove_topology_multiblock({columns, sites, leaves}, 5, supplied, nullptr,
                                  topology_incumbent_kind::none, memory, replay, proof, report, problem, &widths,
                                  false, topology_starter::challenger));
  CHECK(replay.used == work.used && !widths.primary && report.trials == 1 && report.lower == 6);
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

void metric_width_reversal() {
  // Sparse binary panel where the best counted seed (width 20)
  // loses after metric pricing to two wider, lower-count seeds.
  constexpr size_t leaves = 96, sites = 64;
  topology_bound_deviation rows[sites][leaves]{};
  topology_bound_column columns[sites]{};
  uint32_t state = 1;
  for (size_t site = 0; site < sites; ++site) {
    auto& column = columns[site];
    column = {rows[site], 0, 1};
    for (size_t leaf = 0; leaf < leaves; ++leaf) {
      state = state * 1664525u + 1013904223u;
      if ((state >> 24) % 100 < 5 || leaf == site) rows[site][column.size++] = {leaf, 2};
    }
  }
  const topology_bound_input input{columns, sites, leaves};
  memory_budget memory{64 * memory_bytes};
  topology_bound_meter discovery{500'000'000};
  topology_width_candidates widths{};
  topology_multiblock_certificate proof{memory};
  topology_multiblock_report report{};
  buffer<topology_projected_block> empty{memory};
  error problem{};
  CHECK(prove_topology_multiblock(input, sites, empty, nullptr, topology_incumbent_kind::none,
                                  memory, discovery, proof, report, problem, &widths));
  CHECK(report.available && report.trials == 64 && report.lower == 236 && widths.primary == 20);
  CHECK(widths.by_width[24].counted == 218 && widths.by_width[32].counted == 229);
  CHECK(widths.runners[32].counted == 221);
  for (size_t width = 2; width <= topology_projected_block::capacity; ++width) {
    CHECK(widths.runners[width].counted <= widths.by_width[width].counted);
    uint64_t owned{};
    for (const auto& block : widths.by_width[width].blocks) {
      CHECK(block.count >= 2 && block.count <= width);
      for (size_t i = 0; i < block.count; ++i) {
        CHECK(block.sites[i] && block.sites[i] <= sites);
        const auto bit = uint64_t{1} << (block.sites[i] - 1);
        CHECK(!(owned & bit));
        owned |= bit;
      }
    }
  }

  // The counted winner prices at 240, width 32 at 249 and width 24
  // at 253. The width-32 runner-up also reaches 253. Ties keep the
  // first seed or a sealed incumbent. An interruption preserves both
  // the best full measurement and the original proof.
  topology_width_candidates::entry* selected{};
  topology_bound_meter pricing{100'000'000};
  CHECK(select_topology_width(input, widths, 240, memory, pricing, selected, problem));
  CHECK(selected == &widths.by_width[24]);
  topology_bound_meter tie{pricing.used};
  CHECK(select_topology_width(input, widths, 253, memory, tie, selected, problem));
  CHECK(!selected);
  topology_bound_meter partial{pricing.used - 1};
  CHECK(!select_topology_width(input, widths, 240, memory, partial, selected, problem));
  CHECK(partial.stop == topology_bound_stop::work_limit && selected == &widths.by_width[24]);
  topology_bound_meter empty_budget{0};
  CHECK(!select_topology_width(input, widths, 240, memory, empty_budget, selected, problem));
  CHECK(empty_budget.stop == topology_bound_stop::work_limit && !selected);
  widths.by_width[24].blocks.clear();
  topology_bound_meter runner{pricing.used};
  CHECK(select_topology_width(input, widths, 249, memory, runner, selected, problem));
  CHECK(selected == &widths.runners[32]);
  CHECK(report.lower == 236 && !proof.blocks.empty() && widths.primary == 20);

  // During startup the counted winner has not yet been checked through
  // the structural path. It must compete on the same metric as the rest.
  topology_width_candidates single{};
  single.primary = 20;
  single.by_width[20] = static_cast<topology_width_candidates::entry&&>(widths.by_width[20]);
  topology_bound_meter early{100'000'000};
  CHECK(select_topology_width(input, single, 236, memory, early, selected, problem));
  CHECK(!selected);
  CHECK(select_topology_width(input, single, 236, memory, early, selected, problem, true));
  CHECK(selected == &single.by_width[20]);
  CHECK(select_topology_width(input, single, 240, memory, early, selected, problem, true));
  CHECK(!selected);

  const auto compact = [&](topology_starter policy, uint64_t budget, uint64_t& used, bool complete,
                           uint64_t* owners, const uint64_t* scores = nullptr) {
    topology_bound_meter work{budget};
    topology_width_candidates shortlist{};
    topology_multiblock_certificate result{memory};
    topology_multiblock_report outcome{};
    CHECK(prove_topology_multiblock(input, sites, empty, scores, topology_incumbent_kind::none,
                                    memory, work, result, outcome, problem, &shortlist, false, policy) == complete);
    CHECK(outcome.available && !result.blocks.empty() && shortlist.primary);
    CHECK(outcome.trials <= 6 && work.used <= budget);
    if (complete) {
      CHECK(outcome.trials == 6 && shortlist.by_width[12].counted && shortlist.by_width[32].counted);
      CHECK(shortlist.runners[12].counted && shortlist.runners[32].counted);
      CHECK(bool(shortlist.by_width[20].counted) == (policy == topology_starter::challenger));
      for (const auto& entry : result.blocks) {
        uint64_t mask{};
        const auto& block = entry.block;
        for (size_t j = 0; j < block.count; ++j) mask |= uint64_t{1} << (block.sites[j] - 1);
        for (size_t j = 0; j < block.count; ++j) owners[block.sites[j] - 1] = mask;
      }
      if (scores) {
        CHECK(!shortlist.by_width[24].blocks.empty());
        for (const auto& block : shortlist.by_width[24].blocks)
          for (size_t j = 0; j < block.count; ++j) CHECK(scores[block.sites[j] - 1] > 1);
      }
    } else {
      CHECK(work.stop == topology_bound_stop::work_limit && !outcome.complete);
    }
    used = work.used;
    return outcome.lower;
  };
  uint64_t first{}, second{};
  uint64_t original[sites]{}, alternative[sites]{}, repeat[sites]{};
  const auto baseline = compact(topology_starter::early, 500'000'000, first, true, original);
  CHECK(compact(topology_starter::early, 500'000'000, second, true, original) == baseline && first == second);
  CHECK(compact(topology_starter::early, first / 2, second, false, nullptr) <= baseline);
  const auto alternate = compact(topology_starter::challenger, 500'000'000, first, true, alternative);
  CHECK(compact(topology_starter::challenger, first, second, true, repeat) == alternate && first == second);
  CHECK(compact(topology_starter::challenger, first / 2, second, false, nullptr) <= alternate);
  bool different = false;
  uint64_t scores[sites]{};
  for (size_t i = 0; i < sites; ++i) {
    CHECK(alternative[i] == repeat[i]);
    different |= original[i] != alternative[i];
    scores[i] = 1 + (i % 2);
  }
  CHECK(different);
  compact(topology_starter::challenger, 500'000'000, first, true, repeat, scores);
}

void repartition_ownership() {
  // Together the two binary coordinates have four distinct rows including
  // the reference. The merged block forces three changes, while the
  // singleton floors only charge two.
  static constexpr topology_bound_deviation left[]{{0, 2}, {2, 2}};
  static constexpr topology_bound_deviation right[]{{1, 2}, {2, 2}};
  static constexpr topology_bound_column columns[]{{left, 2, 1}, {right, 2, 1}};
  constexpr topology_bound_input input{columns, 2, 3};
  memory_budget memory{memory_bytes};
  buffer<topology_projected_block> blocks{memory};
  topology_bound_meter work{full_work};
  topology_repartition_report report{};
  error problem{};
  CHECK(refine_topology_partition(input, nullptr, memory, work, blocks, report, problem));
  CHECK(report.complete && report.available);
  CHECK(report.initial_lower == 2 && report.lower == 3 && report.merges == 1 && report.scored);
  CHECK(blocks.size() == 1 && blocks[0].count == 2);
  CHECK(blocks[0].sites[0] != blocks[0].sites[1] && (blocks[0].sites[0] | blocks[0].sites[1]) == 3);

  const auto sealed = blocks[0];
  topology_bound_meter cap{0};
  CHECK(!refine_topology_partition(input, nullptr, memory, cap, blocks, report, problem));
  CHECK(cap.stop == topology_bound_stop::work_limit && !report.available && !report.complete);
  CHECK(blocks.size() == 1 && blocks[0].count == 2 &&
        blocks[0].sites[0] == sealed.sites[0] && blocks[0].sites[1] == sealed.sites[1]);

  CHECK(blocks.push(sealed, problem));
  topology_bound_meter duplicate{full_work};
  CHECK(!refine_topology_partition(input, nullptr, memory, duplicate, blocks, report, problem));
  CHECK(problem.code == errc::invalid_graph && !report.available && blocks.size() == 2);
}

void three_block_repartition() {
  // The three pairs start at seven. Every single swap and block merge
  // stays at or below seven. Cycling one coordinate through all three
  // pairs reaches eight.
  constexpr size_t leaves = 3, sites = 6;
  constexpr char data[leaves][sites + 1]{"CCACCC", "CCCACA", "CACCAA"};
  topology_bound_deviation rows[sites][leaves]{};
  topology_bound_column columns[sites]{};
  for (size_t site = 0; site < sites; ++site) {
    auto& column = columns[site];
    column.deviations = rows[site];
    column.reference_mask = 1;
    for (size_t leaf = 0; leaf < leaves; ++leaf)
      if (data[leaf][site] == 'C') rows[site][column.size++] = {leaf, 2};
  }
  memory_budget memory{memory_bytes};
  buffer<topology_projected_block> blocks{memory};
  error problem{};
  CHECK(blocks.push({{1, 2}, 2}, problem));
  CHECK(blocks.push({{3, 4}, 2}, problem));
  CHECK(blocks.push({{5, 6}, 2}, problem));
  topology_bound_meter work{full_work};
  topology_repartition_report report{};
  CHECK(refine_topology_partition({columns, sites, leaves}, nullptr, memory, work, blocks, report, problem));
  CHECK(report.complete && report.available && report.initial_lower == 7 && report.lower >= 8 && report.cycles);
  unsigned owned{};
  for (const auto& block : blocks) {
    for (size_t i = 0; i < block.count; ++i) {
      const auto site = block.sites[i];
      CHECK(site >= 1 && site <= sites && !(owned & (1u << (site - 1))));
      owned |= 1u << (site - 1);
    }
  }
  CHECK(owned == (1u << sites) - 1);
}

} // namespace

int main() {
  using policy = topology_starter;
  CHECK(resolve_topology_starter(policy::automatic, true) == policy::early);
  CHECK(resolve_topology_starter(policy::early, true) == policy::early);
  CHECK(resolve_topology_starter(policy::classic, true) == policy::classic);
  CHECK(resolve_topology_starter(policy::challenger, true) == policy::challenger);
  CHECK(resolve_topology_starter(policy::automatic, false) == policy::classic);
  CHECK(resolve_topology_starter(policy::early, false) == policy::classic);
  CHECK(resolve_topology_starter(policy::challenger, false) == policy::classic);
  CHECK(topology_structure_starter(256, 2000, 2'000'000'000));
  CHECK(!topology_structure_starter(256, 2000, 1'999'999'999));
  CHECK(!topology_structure_starter(256, 512, 6'000'000'000));
  CHECK(!topology_structure_starter(64, 2000, 6'000'000'000));
  CHECK(!topology_structure_starter(2048, 2000, 6'000'000'000));
  exact_connector_chart();
  bridge_composition();
  full_width_projection();
  metric_width_reversal();
  repartition_ownership();
  three_block_repartition();
}
