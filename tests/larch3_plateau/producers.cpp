#include "../native_dag_chart/region_oracle.hpp"
#include "../../src/larch3_plateau_pairs.hpp"
#include "../../src/larch3_plateau_pure.hpp"
#include "../../src/larch3_plateau_internal.hpp"
#include <ogi_phylo/native_witness.hpp>

namespace {
using namespace native_region_test;
using namespace ogi_phylo::plateau_detail;

constexpr uint64_t allowance = 1'000'000;

void checked(bool ok, const error& problem) {
  if (!ok) fprintf(stderr, "%s at %llu\n", problem.message,
                   static_cast<unsigned long long>(problem.offset));
  NC_CHECK(ok);
}

fixture paid_fixture() {
  // Opening (C,D) loses its original site-1 grouping. Alternative (B,D)
  // pays that one-change debit and saves a change at each of sites 2 and 3.
  fixture data{"paid-original-column-pair", "AAA", 7};
  add(data, 0, 1, 0);
  add(data, 1, 2, 0);
  add(data, 1, 3, 1);
  add(data, 1, 4, 2);
  add(data, 4, 5, 0);
  add(data, 4, 6, 1);
  data.names[2] = "A"; data.states[2] = "AAA";
  data.names[3] = "B"; data.states[3] = "ACC";
  data.names[5] = "C"; data.states[5] = "CAA";
  data.names[6] = "D"; data.states[6] = "CCC";
  return data;
}

fixture pure_fixture() {
  // The first two columns agree on the useful split. The third asks for a
  // crossing grouping, so the independently minimized floor of 4 cannot
  // be reached by this portfolio. The actual UA still costs one change.
  fixture data{"pure-laminar-original-columns", "AAA", 6};
  add(data, 0, 1, 0);
  const char* names[]{"a", "b", "c", "d"};
  const char* states[]{"ACA", "ACC", "CGA", "CGC"};
  for (size_t i = 0; i < 4; ++i) {
    add(data, 1, i + 2, i);
    data.names[i + 2] = names[i];
    data.states[i + 2] = states[i];
  }
  return data;
}

void expect_witness(const fixture& data, const graph& witness, region_score expected, error& problem) {
  exact_leaf_observations(data, witness, problem);
  NC_CHECK(witness.text_equal(witness.reference_id, {reinterpret_cast<const uint8_t*>("ref"), 3}));
  NC_CHECK(exact_score(data, model_of(data, witness)) == expected);
  NC_CHECK(endpoint_score(data, witness, problem) == expected);
  uint64_t literal{}, ua{};
  checked(native_tree_records(witness, literal, ua, problem), problem);
  NC_CHECK(literal == expected.total && ua == expected.ua);
}

void prepare(const fixture& data, graph& witness, memory_budget& owner, region_score expected, error& problem) {
  memory_budget raw_bytes{32 * mib}, query{32 * mib};
  graph raw;
  build_fixture(data, raw_bytes, raw, problem);
  tree_fitch assign;
  fitch_metrics receipt{};
  checked(assign.initialize(raw, options(query), problem), problem);
  checked(assign.reassign(witness, options(owner), {}, receipt, problem), problem);
  checked(assign.verify(witness, options(query), {}, problem), problem);
  expect_witness(data, witness, expected, problem);
}

void add_terminal_tape(const graph& checked_tree, graph& witness, memory_budget& owner, error& problem) {
  auto plan = checked_tree.plan;
  ++plan.mutations;
  ++plan.alleles;
  checked(witness.initialize(plan, options(owner), problem), problem);
  const auto copy = [](const auto& from, auto& to) {
    for (size_t i = 0; i < from.size(); ++i) to[i] = from[i];
  };
  copy(checked_tree.nodes, witness.nodes);
  copy(checked_tree.edges, witness.edges);
  copy(checked_tree.mutations, witness.mutations);
  copy(checked_tree.alleles, witness.alleles);
  copy(checked_tree.strings, witness.strings);
  copy(checked_tree.samples, witness.samples);
  copy(checked_tree.annotations, witness.annotations);
  witness.root = checked_tree.root;
  witness.reference_id = checked_tree.reference_id;
  witness.reference_sequence = checked_tree.reference_sequence;
  // The checked A tip inherits the reference. Its extra observation is a
  // legal no-op on the decoded endpoint, even though its edge has a record.
  bool added{};
  for (auto& edge : witness.edges) {
    if (!witness.text_equal(witness.nodes[edge.child].compat_sample, {reinterpret_cast<const uint8_t*>("A"), 1})) continue;
    NC_CHECK(!added && !edge.mutation_count);
    edge.mutation_begin = plan.mutations - 1;
    edge.mutation_count = 1;
    witness.mutations[edge.mutation_begin] = {.position = 1, .has_reference = true,
                                              .alleles_begin = plan.alleles - 1, .allele_count = 1};
    witness.alleles[plan.alleles - 1] = 0;
    added = true;
  }
  NC_CHECK(added);
  checked(finalize_graph(witness, options(owner), problem), problem);
  checked(validate_semantics(witness, options(owner), problem), problem);
}

void paid_controls() {
  const auto data = paid_fixture();
  memory_budget pristine_bytes{32 * mib}, owner{32 * mib}, scratch{32 * mib}, staging{32 * mib}, output{32 * mib};
  graph pristine, witness;
  error problem{};
  prepare(data, pristine, pristine_bytes, {5, 0}, problem);
  add_terminal_tape(pristine, witness, owner, problem);
  exact_leaf_observations(data, witness, problem);
  NC_CHECK((endpoint_score(data, witness, problem) == region_score{5, 0}));
  uint64_t records{}, ua_records{};
  checked(native_tree_records(witness, records, ua_records, problem), problem);
  NC_CHECK(records == 6 && !ua_records);
  const auto frozen = fingerprint(witness);
  const fitch_options algorithm{.genome_access = fitch_genome_access::stream_bulk};
  pair_policy policy{.deep = true, .search_work = allowance, .publication_work = allowance};
  for (int rung = 0; rung < 4; ++rung) {
    graph candidate;
    pair_report report{};
    policy.rung = rung;
    stage = "paid-positive-rungs";
    checked(produce_pairs(witness, candidate, options(output), scratch, staging, algorithm, policy, report, problem), problem);
    NC_CHECK(report.verified && !report.completed_menu && report.total == 4 && report.ua == 0 && report.delta == -1);
    NC_CHECK(report.incumbent == 5 && report.original_columns == 3 && report.named_observations == 4 && report.debit == 1);
    NC_CHECK(report.depth_count == 1 && report.depth == uint64_t(rung + 1));
    const auto& depth = report.depths[0];
    NC_CHECK(depth.index == report.depth && depth.inspected == 1 && depth.strict);
    if (rung < 3) {
      NC_CHECK(!strcmp(report.method, "original_column_pair"));
      NC_CHECK(report.first_original == 2 && report.second_original == 3 && depth.pair_quotes == 3);
    } else {
      NC_CHECK(!strcmp(report.method, "all_active_originals") && report.active_originals == 3);
      NC_CHECK(depth.all_original_scopes_started == 1 && depth.all_original_scopes_completed == 1);
      NC_CHECK(depth.all_original_shapes == 15 && !depth.all_original_scopes_deferred && !depth.pair_quotes);
    }
    expect_witness(data, candidate, {4, 0}, problem);
    NC_CHECK(!scratch.current() && !staging.current());
  }
  stage = "paid-budget-cannot-assert-a-plateau";
  {
    graph absent;
    pair_report report{};
    policy.rung = 0;
    policy.search_work = 1;
    NC_CHECK(!produce_pairs(witness, absent, options(output), scratch, staging, algorithm, policy, report, problem));
    NC_CHECK(problem.code == errc::resource_limit && !strcmp(report.stop, "work_cap"));
    NC_CHECK(!report.completed_menu && !report.verified && !absent.memory && report.work <= policy.search_work);
  }
  stage = "all-active-originals-scope-deferred-under-budget";
  {
    graph absent;
    pair_report report{};
    policy.rung = 3;
    policy.search_work = 1'000;
    checked(produce_pairs(witness, absent, options(output), scratch, staging, algorithm, policy, report, problem), problem);
    NC_CHECK(!report.completed_menu && !report.verified && !absent.memory);
    NC_CHECK(!strcmp(report.stop, "joint_work_cap") && report.depth_count == 1);
    NC_CHECK(report.depths[0].all_original_scopes_deferred == 1 && !report.depths[0].all_original_shapes);
  }
  stage = "paid-publication-budget-does-not-grant-an-offer";
  {
    graph absent;
    pair_report report{};
    policy.rung = 0;
    policy.search_work = allowance;
    policy.publication_work = 1;
    NC_CHECK(!produce_pairs(witness, absent, options(output), scratch, staging, algorithm, policy, report, problem));
    NC_CHECK(problem.code == errc::resource_limit && !strcmp(report.stop, "verification_resource_cap"));
    NC_CHECK(!report.completed_menu && !report.verified && !absent.memory && report.delta == -1);
  }
  NC_CHECK(fingerprint(witness) == frozen && !scratch.current() && !staging.current() && !output.current());
}

void pure_controls() {
  const auto data = pure_fixture();
  memory_budget owner{32 * mib}, scratch{32 * mib}, staging{32 * mib}, output{32 * mib}, unused{32 * mib};
  graph witness;
  error problem{};
  prepare(data, witness, owner, {7, 1}, problem);
  const auto frozen = fingerprint(witness);
  const fitch_options algorithm{.genome_access = fitch_genome_access::stream_bulk};
  {
    graph candidate;
    pure_report report{};
    meter search{.limit = allowance, .problem = problem};
    meter publish{.limit = allowance, .problem = problem};
    stage = "pure-checked-refinement";
    checked(produce_pure(witness, scratch, staging, options(output), algorithm, search, publish, candidate, report), problem);
    NC_CHECK(report.status == pure_status::offer && report.verification_complete);
    NC_CHECK(report.total == 7 && report.actual_ua == 1 && report.independent_lower == 4 && report.candidate_total == 5);
    NC_CHECK(report.original_columns == 3 && report.open_originals == 3 && report.traced_originals == 3);
    NC_CHECK(report.groups == 2 && report.chosen_originals.size() == 2);
    NC_CHECK(report.chosen_originals[0] == 1 && report.chosen_originals[1] == 2 && report.candidate_actual_ua == 1);
    expect_witness(data, candidate, {5, 1}, problem);

    graph absent;
    pure_report closed{};
    meter recheck{.limit = allowance, .problem = problem};
    meter deferred{.limit = allowance, .problem = problem};
    stage = "pure-checked-closed-floor";
    checked(produce_pure(candidate, scratch, staging, options(unused), algorithm, recheck, deferred, absent, closed), problem);
    NC_CHECK(closed.status == pure_status::flat && !closed.open_originals && closed.independent_lower == 5);
    NC_CHECK(!closed.verification_attempted && !absent.memory);
  }
  {
    graph absent;
    pure_report report{};
    meter search{.limit = 1, .problem = problem};
    meter publish{.limit = allowance, .problem = problem};
    stage = "pure-budget-cannot-assert-a-closed-floor";
    checked(produce_pure(witness, scratch, staging, options(output), algorithm, search, publish, absent, report), problem);
    NC_CHECK(report.status == pure_status::incomplete && !strcmp(report.stop, "work_cap"));
    NC_CHECK(!report.verification_attempted && !absent.memory);
  }
  NC_CHECK(fingerprint(witness) == frozen && !scratch.current() && !staging.current() && !output.current() && !unused.current());
}
} // namespace

int main() {
  using ogi_phylo::larch3::plateau::worker_seed;
  stage = "plateau-worker-seed-known-answers";
  NC_CHECK(worker_seed(799403361, 0, 0) == 799403361);
  NC_CHECK(worker_seed(799403361, 1, 1) == 12014839263904573976ULL);
  NC_CHECK(worker_seed(UINT64_MAX, UINT64_MAX, UINT64_MAX) == 18200940492892275858ULL);
  paid_controls();
  pure_controls();
  puts("plateau producer controls passed");
}
