#include "../../src/larch3_joint_guidance.hpp"
#include "../../src/larch3_topology_certify_combined.hpp"

#include <larch3/graph.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
using namespace matsen;
using namespace matsen::larch3;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "joint guidance test %d: %s\n", line, expression);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

// Site seven changes only at the fixed UA. Site eight is constant. Site six
// has three states, including the reference. Sites four and five conflict,
// but only site five repeats any change on this TREE.
void fixture(graph& g, memory_budget& memory, genome_mode mode) {
  const load_options options{.memory = &memory, .genomes = mode};
  error err{};
  CHECK(g.initialize({.nodes = 7, .edges = 6, .mutations = 16, .alleles = 16,
                      .strings = 13, .samples = 4}, options, err));
  for (size_t i = 0; i < 13; ++i) g.strings[i] = uint8_t("AAAAAAAArabcd"[i]);
  g.reference_sequence = {0, 8};
  g.reference_id = {8, 1};
  constexpr uint8_t states[][8]{
    {},
    {0,0,0,0,0,0,1},
    {0,0,0,1,0,0,1},
    {1,1,1,1,1,2,1},
    {1,1,0,1,0,3,1},
    {1,0,1,0,1,2,1},
    {0,1,1,0,0,0,1}
  };
  constexpr size_t parents[]{0,0,1,2,2,1,1};
  constexpr size_t clades[]{0,0,0,0,1,1,2};
  size_t offset{};
  for (size_t i = 1; i < 7; ++i) {
    auto& node = g.nodes[i];
    node.source_id = int64_t(i);
    if (i >= 3) {
      node.sample_count = 1;
      node.samples_begin = i - 3;
      g.samples[i - 3] = {i + 6, 1};
    }
    const auto p = parents[i];
    auto& edge = g.edges[i - 1];
    edge = {.source_id = int64_t(i), .parent = p, .child = i, .clade = clades[i], .mutation_begin = offset};
    for (size_t site = 0; site < 8; ++site) {
      if (states[p][site] == states[i][site]) continue;
      CHECK(offset < 16);
      g.mutations[offset] = {.position = int32_t(site + 1), .parent = states[p][site],
                             .has_reference = true, .alleles_begin = offset, .allele_count = 1};
      g.alleles[offset++] = states[i][site];
      ++edge.mutation_count;
    }
  }
  CHECK(offset == 16);
  CHECK(finalize_graph(g, options, err));
  CHECK(validate_semantics(g, options, err));
}

void prices(joint_guidance& guide) {
  constexpr uint64_t residual[]{0, 1, 2, 0, 3, UINT64_MAX, 0, 1};
  error err{};
  topology_bound_meter work{8};
  const auto reject = [&](const uint64_t* values, size_t count, uint64_t scale) {
    err = {};
    CHECK(!apply_joint_prices(guide, values, count, scale, work, err));
    CHECK(err.code == errc::malformed && !work.used && !guide.view().priority(4));
  };
  reject(nullptr, 8, 2);
  reject(residual, 8, 0);
  reject(residual, 7, 2);
  reject(residual, 9, 2);
  err = {};
  topology_bound_meter short_work{7};
  CHECK(!apply_joint_prices(guide, residual, 8, 2, short_work, err));
  CHECK(short_work.stop == topology_bound_stop::work_limit && !short_work.used);
  CHECK(err.code == errc::none && guide.view().priority(1) == 1366);
  CHECK(apply_joint_prices(guide, residual, 8, 2, work, err));
  constexpr uint32_t expected[]{683, 1025, 1366, 0, 1024, 1024, 0, 0};
  for (size_t i = 0; i < 8; ++i) CHECK(guide.view().priority(i + 1) == expected[i]);
  CHECK(work.used == 8 && guide.covered == 8 && guide.positive == 5 && guide.groups == 6);
  CHECK(!strcmp(guide.method, "structure"));

  memory_budget memory{1024};
  joint_guidance large{memory};
  constexpr uint32_t inputs[]{1, UINT32_MAX, UINT32_MAX, UINT32_MAX};
  constexpr uint64_t limits[]{0, 0, UINT64_MAX / 3, UINT64_MAX};
  constexpr uint32_t outputs[]{1, 2147483648u, 2863311530u, UINT32_MAX};
  for (auto v : inputs) CHECK(large.priorities.push(v, err));
  large.covered = large.positive = large.groups = 4;
  topology_bound_meter enough{4};
  CHECK(apply_joint_prices(large, limits, 4, UINT64_MAX, enough, err));
  for (size_t i = 0; i < 4; ++i) CHECK(large.view().priority(i + 1) == outputs[i]);
}

void exercise(genome_mode mode) {
  memory_budget memory{16 << 20}, scratch{1 << 20}, output{1 << 20};
  graph tree{};
  fixture(tree, memory, mode);
  topology_certify_combined combined{memory};
  topology_certify_certificate proof{memory};
  proof.combined = &combined;
  topology_certify_report report{};
  joint_guidance guide{output};
  error err{};
  const auto run = [&](uint64_t total = 16, uint64_t limit = 10'000'000) {
    err = {};
    topology_bound_meter work{limit};
    const bool success = build_joint_guidance(tree, total, proof, report, scratch, work, guide, err);
    CHECK(scratch.current() == 0);
    if (success) {
      CHECK(err.code == errc::none && work.stop == topology_bound_stop::none);
      CHECK(guide.covered == 8 && guide.view().sites == 8 && output.current() > 0);
      CHECK(!guide.view().priority(0) && !guide.view().priority(9));
      CHECK(!guide.view().priority(4) && !guide.view().priority(7) && !guide.view().priority(8));
    } else {
      CHECK(!guide.view().active() && !guide.covered && !guide.groups && !guide.positive);
      CHECK(!strcmp(guide.method, "none"));
      CHECK(err.code == errc::invalid_graph || work.stop == topology_bound_stop::work_limit);
    }
    return success ? work.used : uint64_t{};
  };
  const auto expect = [&](const char* method, size_t groups, uint32_t first, uint32_t fifth) {
    CHECK(run());
    CHECK(!strcmp(guide.method, method) && guide.groups == groups);
    CHECK(guide.positive == (fifth ? 5u : 4u));
    for (size_t site = 1; site <= 3; ++site) CHECK(guide.view().priority(site) == first);
    CHECK(guide.view().priority(5) == fifth && guide.view().priority(6) == 1024);
  };

  expect("singleton", 8, 2048, 1024);
  CHECK(proof.cheap.pairs.push({5, 4}, err));
  report.bracket.pair_count = 1;
  report.bracket.distinct_floor = 8;
  expect("pairs", 7, 2048, 0);

  const auto add_counted = [&](topology_projected_block block, uint64_t lower) {
    CHECK(proof.multiblock.blocks.push({.block = block, .lower = lower}, err));
  };
  add_counted({{1, 2, 3}, 3}, 5);
  add_counted({{4, 7}, 2}, 2);
  add_counted({{5, 8}, 2}, 1);
  CHECK(proof.multiblock.pairs.push({1, 2}, err));
  report.multiblock = {.lower = 11, .available = true};
  expect("multiblock", 4, 1366, 512);
  report.multiblock.available = false;

  for (size_t i = 1; i <= 5; ++i) CHECK(proof.complement_sites.push(i, err));
  report.retained = {.lower = 3, .available = true};
  report.complement = {.lower = 7, .available = true};
  report.partition_lower = 10;
  expect("complement", 2, 1463, 732);
  combined.complement_components_sealed = true;
  combined.complement_components = {.lower = 8, .complete = true};
  report.partition_lower = 11;
  expect("complement", 2, 1171, 586);

  // The competing shell uses a different complementary domain. Site six
  // belongs to no shell group and keeps its singleton priority.
  for (size_t i = 1; i <= 6; ++i) CHECK(combined.shell_sites.push(i, err));
  CHECK(combined.shell_groups.push({1, 2, 3}, err));
  CHECK(combined.shell_groups.push({4, 5}, err));
  combined.shell = {.retained_lower = 1, .singleton_floor = 7, .pairs = 1, .triangles = 1,
                    .complement_lower = 10, .lower = 11, .complete = true};
  expect("shells", 4, 1366, 0);
  combined.shell_groups[1].right = 7;
  CHECK(!run());
  combined.shell_groups[1].right = 5;
  CHECK(combined.shell_sites.push(7, err) && combined.shell_sites.push(8, err));
  combined.shell.retained_lower = 0;
  combined.shell.singleton_floor = 8;
  combined.shell.complement_lower = 11;
  expect("shells", 5, 1366, 0); // no empty owner for an empty projection

  auto& bank = combined.structure;
  const auto add = [&](topology_projected_block block, uint64_t lower) {
    CHECK(bank.blocks.push({block, lower}, err));
    bank.intrinsic += lower;
  };
  add({{1, 2, 3}, 3}, 5);
  add({{4}, 1}, 1);
  add({{5}, 1}, 1);
  add({{6}, 1}, 2);
  add({{7}, 1}, 1);
  bank.available = true;
  CHECK(bank.ranks.push({1, 2, 1}, err));
  combined.surplus.report = {.intrinsic = 10, .lower = 11, .available = true};
  combined.surplus_sealed = true;
  expect("shells", 5, 1366, 0); // unsealed block rows have no effect
  combined.structure_sealed = true;
  expect("structure", 6, 1366, 512);
  CHECK(bank.clauses.push({topology_structure_rule::bridge_crossing, 2, 1, 1, 1}, err));
  expect("structure", 6, 1366, 512); // repeated obligation is never added
  bank.ranks.clear();
  expect("structure", 6, 1366, 512);
  bank.clauses[0].left_debit = 2;
  CHECK(!run());
  bank.clauses.clear();
  expect("structure", 6, 1366, 1024);
  prices(guide);

  bank.blocks[1].block.sites[0] = 3;
  CHECK(!run());
  bank.blocks[1].block.sites[0] = 4;
  bank.blocks[1].lower = 2;
  CHECK(!run());
  bank.blocks[1].lower = 1;
  CHECK(!run(15));
  const auto work = run();
  CHECK(work && !run(16, work - 1) && run(16, work) == work);
  memory_budget tiny{1};
  topology_bound_meter meter{10'000'000};
  CHECK(!build_joint_guidance(tree, 16, proof, report, tiny, meter, guide, err));
  CHECK(err.code == errc::resource_limit && !guide.view().active() && !guide.covered);
  joint_guidance small{tiny};
  err = {};
  CHECK(!build_joint_guidance(tree, 16, proof, report, scratch, meter, small, err));
  CHECK(err.code == errc::resource_limit && !small.view().active() && !small.covered);
}

} // namespace

int main() {
  exercise(genome_mode::shared);
  exercise(genome_mode::copied);
}
