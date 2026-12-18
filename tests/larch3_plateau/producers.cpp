#include "../native_dag_chart/region_oracle.hpp"
#include "../../src/larch3_plateau_pairs.hpp"
#include "../../src/larch3_plateau_pure.hpp"
#include "../../src/larch3_plateau_internal.hpp"
#include <larch3/input.hpp>
#include <larch3/native_witness.hpp>
#include <larch3/save_native.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <inttypes.h>

namespace {
using namespace native_region_test;
using namespace matsen::plateau_detail;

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
  stage = "publication admits measured passes and rejects one cell less";
  {
    const auto attempt = [&](fitch_emission emission, uint64_t limit, bool accepted) {
      auto config = algorithm;
      config.emission = emission;
      pair_policy arm{.deep = true, .rung = 0, .search_work = allowance, .publication_work = limit};
      pair_report report{};
      graph candidate;
      error local{};
      const bool ok = produce_pairs(witness, candidate, options(output), scratch, staging, config, arm, report, local);
      NC_CHECK(ok == accepted && report.verified == accepted && report.publication_work <= limit);
      if (accepted) expect_witness(data, candidate, {4, 0}, local);
      else NC_CHECK(local.code == errc::resource_limit && !strcmp(report.stop, "verification_resource_cap"));
      return report.publication_work;
    };
    uint64_t previous{};
    const fitch_emission modes[]{fitch_emission::two_pass, fitch_emission::transition_journal};
    for (auto mode : modes) {
      const auto exact = attempt(mode, allowance, true);
      NC_CHECK(exact > 1 && (!previous || previous > exact));
      NC_CHECK(attempt(mode, exact, true) == exact);
      attempt(mode, exact - 1, false);
      previous = exact;
    }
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

fixture singleton_fixture() {
  // The only active column is a crossing split. No pair can nominate it.
  fixture f{"single-original", "AA", 6};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0); add(f, 1, 3, 1);
  add(f, 3, 4, 0); add(f, 3, 5, 1);
  f.names[2] = "a"; f.states[2] = "CC";
  f.names[4] = "b"; f.states[4] = "CC";
  f.names[5] = "c"; f.states[5] = "AC";
  return f;
}

fixture restore_fixture() {
  // A clade grouping a,b,c protects column 1. Column 2 needs a with the
  // ambiguous d,e atom. Extend the old clade by d,e to recover column 1.
  fixture f{"restore-crossing", "AA", 10};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0); add(f, 1, 3, 1); add(f, 1, 4, 2);
  add(f, 2, 5, 0); add(f, 2, 6, 1); add(f, 2, 7, 2);
  add(f, 4, 8, 0); add(f, 4, 9, 1);
  f.names[3] = "outside"; f.states[3] = "AA";
  f.names[5] = "a"; f.states[5] = "CC";
  f.names[6] = "b"; f.states[6] = "CA";
  f.names[7] = "c"; f.states[7] = "CA";
  f.names[8] = "d"; f.states[8] = "AC";
  f.names[9] = "e"; f.states[9] = "CC";
  return f;
}

fixture disjoint_fixture() {
  // Both edits recover the same change in column 1. Each also recovers
  // a private change. Two individual gains of two give a joint gain of three.
  fixture f{"disjoint-connectors", "GAA", 12};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0); add(f, 1, 3, 1);
  add(f, 2, 4, 0); add(f, 2, 5, 1);
  add(f, 3, 6, 0); add(f, 3, 7, 1);
  add(f, 5, 8, 0); add(f, 5, 9, 1);
  add(f, 7, 10, 0); add(f, 7, 11, 1);
  f.names[4] = "a"; f.states[4] = "ACA";
  f.names[8] = "b"; f.states[8] = "ACA";
  f.names[9] = "c"; f.states[9] = "CAA";
  f.names[6] = "d"; f.states[6] = "CAC";
  f.names[10] = "e"; f.states[10] = "CAC";
  f.names[11] = "f"; f.states[11] = "AAA";
  return f;
}

fixture wide_fixture() {
  // Four varying rows on nineteen intact atoms. The last atom has a
  // two-state mask on the third row. Flattening the two nested releases
  // costs 20. A size-balanced completion alone fails to improve the tree.
  fixture f{"nested-resolution", "GCGC", 25};
  add(f, 0, 1, 0); add(f, 1, 2, 0); add(f, 2, 3, 0);
  for (size_t i = 0; i < 5; ++i) add(f, 3, 4 + i, i);
  for (size_t i = 5; i < 11; ++i) add(f, 2, 4 + i, i - 4);
  for (size_t i = 11; i < 19; ++i) add(f, 1, 4 + i, i - 10);
  add(f, 22, 23, 0); add(f, 22, 24, 1);
  const char* names[]{"a","b","c","d","e","f","g","h","i","j","k","l","m","n","o","p","q","r","s","t"};
  const char* words[]{"TTTC","TCTC","TTTC","TTTT","TTTC","TTGC","TTGC","TTGT","TTGC","TTGC","TTGC",
                      "GCGC","GCGC","GCGC","GCGC","GCGC","GCGC","GCTC","GCGC","GCTC"};
  for (size_t i = 0; i < 20; ++i) {
    const auto tip = i < 18 ? 4 + i : 5 + i;
    f.names[tip] = names[i];
    f.states[tip] = words[i];
  }
  return f;
}

void replacement_controls() {
  memory_budget owner{32 * mib}, scratch{32 * mib}, staging{32 * mib}, output{32 * mib};
  const fitch_options algorithm{.genome_access = fitch_genome_access::stream_bulk};
  error problem{};
  pair_policy policy{.deep = true, .rung = 2, .search_work = allowance, .publication_work = allowance};
  const auto run = [&](const graph& witness, graph& candidate, pair_report& report) {
    checked(produce_pairs(witness, candidate, options(output), scratch, staging, algorithm, policy, report, problem), problem);
    NC_CHECK(!scratch.current() && !staging.current());
    NC_CHECK(report.repair_work <= report.work && report.work <= policy.search_work);
  };
  {
    stage = "single-original-before-empty-pair-menu";
    const auto data = singleton_fixture();
    graph witness, candidate;
    pair_report report{};
    prepare(data, witness, owner, {3, 2}, problem);
    const auto before = fingerprint(witness);
    run(witness, candidate, report);
    NC_CHECK(report.completed_menu && !report.verified && !report.depths[0].pair_quotes);
    policy.replacement = true;
    policy.repair_limit = 1;
    run(witness, candidate, report);
    NC_CHECK(report.repair_open && !report.completed_menu && !report.verified && !candidate.memory);
    NC_CHECK(!strcmp(report.stop, "repair_work_cap") && report.repair_work <= policy.repair_limit);
    policy.repair_limit = allowance;
    run(witness, candidate, report);
    NC_CHECK(report.verified && !report.completed_menu && !strcmp(report.method, "replacement_direct"));
    NC_CHECK(report.repair_scopes == 1 && report.repair_quotes == 1 && report.repair_strict == 1);
    NC_CHECK(report.depths[0].eligible_scopes == 1 && !report.depths[0].eligible);
    NC_CHECK(report.first_original == 1 && !report.second_original && !report.debit && !report.depths[0].pair_quotes);
    expect_witness(data, candidate, {2, 1}, problem);
    NC_CHECK(fingerprint(witness) == before);
  }
  {
    stage = "replacement-cap-preserves-paid-pairs-and-tiny-enumeration";
    const auto data = paid_fixture();
    graph witness;
    prepare(data, witness, owner, {5, 0}, problem);
    policy.repair_limit = 1;
    for (int rung = 2; rung <= 3; ++rung) {
      graph candidate;
      pair_report report{};
      policy.rung = rung;
      run(witness, candidate, report);
      NC_CHECK(report.verified && !report.completed_menu && !report.repair_quotes);
      if (rung == 2) {
        NC_CHECK(report.repair_open == 1 && !strcmp(report.repair_stop, "repair_work_cap"));
        NC_CHECK(!strcmp(report.method, "original_column_pair"));
      } else {
        NC_CHECK(!report.repair_open && !report.repair_scopes);
        NC_CHECK(!strcmp(report.method, "all_active_originals"));
      }
      expect_witness(data, candidate, {4, 0}, problem);
    }
    // The live repair job that follows the exact job must not claim
    // another tiny solution, even if the exact job had a strict winner.
    policy.repair_only = policy.skip_tiny = true;
    graph followup;
    pair_report extra{};
    run(witness, followup, extra);
    NC_CHECK(extra.completed_menu && !extra.verified && !extra.repair_scopes);
    NC_CHECK(!extra.depths[0].all_original_scopes_started && !extra.depths[0].pair_quotes);
    policy.repair_only = policy.skip_tiny = false;
    policy.repair_limit = allowance;
    policy.rung = 2;
  }
  {
    stage = "combine-checked-disjoint-releases";
    const auto data = disjoint_fixture();
    graph witness, single, joint;
    pair_report report{};
    prepare(data, witness, owner, {8, 1}, problem);
    policy.repair_only = true;
    run(witness, single, report);
    NC_CHECK(report.verified && report.repair_strict == 2 && !report.portfolio_members);
    expect_witness(data, single, {6, 1}, problem);
    policy.portfolio = true;
    run(witness, joint, report);
    NC_CHECK(report.verified && report.portfolio_members == 2 && report.portfolio_work);
    NC_CHECK(report.delta == -3 && report.portfolio_delta == -3 && !strcmp(report.method, "replacement_portfolio"));
    expect_witness(data, joint, {5, 1}, problem);
    policy.portfolio = false;
  }
  {
    stage = "restore-displaced-original";
    const auto data = restore_fixture();
    graph witness, candidate;
    pair_report report{};
    prepare(data, witness, owner, {4, 0}, problem);
    policy.repair_only = true;
    run(witness, candidate, report);
    NC_CHECK(report.verified && report.repair_restored && !strcmp(report.method, "replacement_restore"));
    expect_witness(data, candidate, {3, 0}, problem);
  }
  {
    stage = "wide-nested-resolve-and-debit-controls";
    const auto data = wide_fixture();
    graph witness;
    prepare(data, witness, owner, {8, 0}, problem);
    const auto before = fingerprint(witness);
    policy.rung = 3;
    policy.repair_only = false;
    constexpr bool flags[]{false, true};
    for (bool wide : flags) {
      for (bool replacement : flags) {
        graph candidate;
        pair_report report{};
        policy.wide = policy.chains = wide;
        policy.replacement = replacement;
        run(witness, candidate, report);
        if (!wide || !replacement) {
          NC_CHECK(report.completed_menu && !report.verified && !candidate.memory);
          continue;
        }
        NC_CHECK(report.verified && !report.completed_menu && report.debit == 20);
        NC_CHECK(report.repair_seed_pairs && report.repair_resolved && !strcmp(report.method, "replacement_resolve"));
        // More than nine internal nodes after resolution. Use the independent
        // literal cost and observation checks without exponential enumeration.
        exact_leaf_observations(data, candidate, problem);
        NC_CHECK((endpoint_score(data, candidate, problem) == region_score{7, 0}));
      }
    }
    graph absent;
    pair_report report{};
    policy.wide = false;
    NC_CHECK(!produce_pairs(witness, absent, options(output), scratch, staging, algorithm, policy, report, problem));
    NC_CHECK(problem.code == errc::invalid_graph && !report.verified && !absent.memory);
    policy.chains = false;
    policy.loss_rows = 4;
    NC_CHECK(!produce_pairs(witness, absent, options(output), scratch, staging, algorithm, policy, report, problem));
    NC_CHECK(problem.code == errc::invalid_graph && !report.verified && !absent.memory);
    NC_CHECK(fingerprint(witness) == before);
  }
  NC_CHECK(!owner.current() && !output.current());
}

fixture indexed_path_fixture(bool exterior, bool third_state = false) {
  if (exterior) {
    // The only positive inside charge sits six edges below the root.
    // The UA pays independently on both copies of this original.
    fixture f{"indexed-path-exterior", "AA", 16};
    add(f, 0, 1, 0);
    for (size_t i = 1; i <= 7; ++i) {
      add(f, i, i + 1, 0);
      add(f, i, i + 8, 1);
    }
    const char* names[]{"A","B","C","D","E","F","G","H"};
    for (size_t i = 0; i < 8; ++i) {
      f.names[i + 8] = names[i];
      f.states[i + 8] = i ? "CC" : "AA";
    }
    return f;
  }
  // The path joining two charged cherries uses three releases.
  // An additional third base should reject the one-change seed.
  fixture f{"indexed-path-two-branches", "A", 10};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0); add(f, 1, 3, 1);
  add(f, 2, 5, 0); add(f, 2, 6, 1);
  add(f, 3, 4, 0); add(f, 3, 7, 1);
  add(f, 4, 8, 0); add(f, 4, 9, 1);
  const char* names[]{"a","b","c","d","e"};
  for (size_t i = 0; i < 5; ++i) {
    f.names[i + 5] = names[i];
    f.states[i + 5] = "A";
  }
  f.states[6] = "C";
  f.states[9] = third_state ? "G" : "C";
  return f;
}

void indexed_path_controls() {
  memory_budget owner{32 * mib}, scratch{32 * mib}, staging{32 * mib}, output{32 * mib};
  const fitch_options algorithm{.genome_access = fitch_genome_access::stream_bulk};
  error problem{};
  for (int kind = 0; kind < 3; ++kind) {
    stage = "indexed-path-joins-and-exterior";
    const bool exterior = kind == 1, third_state = kind == 2;
    const auto data = indexed_path_fixture(exterior, third_state);
    graph witness, candidate;
    prepare(data, witness, owner, exterior ? region_score{4, 2} : region_score{2, 0}, problem);
    const auto frozen = fingerprint(witness);
    pair_policy policy{.deep = true, .rung = 3, .search_work = allowance, .publication_work = allowance,
      .replacement = true, .repair_only = true, .portfolio = true, .loss_rows = 3, .paths = true};
    pair_report report{};
    const auto run = [&](graph& out) {
      return produce_pairs(witness, out, options(output), scratch, staging, algorithm, policy, report, problem);
    };
    checked(run(candidate), problem);
    NC_CHECK(report.path_nominated == 1 && report.depths[0].inspected == 1);
    NC_CHECK(report.path_joins == (exterior ? 0u : 1u));
    NC_CHECK(!report.depths[0].pair_quotes && !report.depths[0].all_original_scopes_started);
    if (third_state) {
      NC_CHECK(report.completed_menu && !report.verified && !candidate.memory);
      NC_CHECK(!report.path_seed_rows && !report.repair_scopes);
      continue;
    }
    NC_CHECK(report.path_seed_rows == 1 && report.depths[0].eligible_scopes == 1);
    NC_CHECK(report.verified && report.repair_scopes == 1 && report.repair_strict == 1);
    expect_witness(data, candidate, exterior ? region_score{2, 0} : region_score{1, 0}, problem);

    stage = "indexed-path-caps-remain-open";
    graph absent;
    policy.search_work = report.work - report.repair_work - 1;
    NC_CHECK(!run(absent) && problem.code == errc::resource_limit && !strcmp(report.stop, "work_cap"));
    NC_CHECK(!report.completed_menu && !report.verified && !absent.memory);
    policy.search_work = allowance;
    policy.repair_limit = 1;
    checked(run(absent), problem);
    NC_CHECK(!report.completed_menu && report.repair_open == 1 && !report.verified && !absent.memory);
    NC_CHECK(!strcmp(report.stop, "repair_work_cap"));
    policy.wide = true;
    NC_CHECK(!run(absent) && problem.code == errc::invalid_graph);
    policy.wide = false;
    policy.repair_only = false;
    NC_CHECK(!run(absent) && problem.code == errc::invalid_graph);
    NC_CHECK(fingerprint(witness) == frozen && !scratch.current() && !staging.current());
  }
  stage = "indexed-path-debit-cutoff";
  for (size_t debit = 40; debit <= 41; ++debit) {
    // At site 1 the two distant groups still each pay one unit. At every
    // other site a protected group of five pays one instead of five. Grow
    // the final protected group to six to cross the debit limit by one.
    auto data = indexed_path_fixture(false);
    data.node_count = 16;
    data.reference = "AAAAAAAAAAA";
    const char* names[]{"f","g","h","i","j","k"};
    for (size_t i = 0; i < 6; ++i) {
      add(data, i < 3 ? 2 : 4, i + 10, 2 + i % 3);
      data.names[i + 10] = names[i];
    }
    char labels[11][12]{};
    for (size_t id = 5; id < 16; ++id) {
      auto& word = labels[id - 5];
      word[0] = id == 6 || id == 9 ? 'C' : 'A';
      const bool left = id <= 6 || (id >= 10 && id < 13);
      for (size_t s = 1; s <= 10; ++s) word[s] = left != (debit == 41 && s == 10) ? 'C' : 'A';
      data.states[id] = word;
    }
    graph witness, absent;
    prepare(data, witness, owner, {12, 0}, problem);
    pair_report report{};
    const pair_policy policy{.deep = true, .rung = 3, .search_work = allowance, .publication_work = allowance,
      .replacement = true, .repair_only = true, .paths = true};
    checked(produce_pairs(witness, absent, options(output), scratch, staging, algorithm, policy, report, problem), problem);
    NC_CHECK(report.completed_menu && !report.verified && report.path_nominated == 1 && report.path_seed_rows == 1);
    NC_CHECK(report.repair_scopes == (debit == 40) && report.depths[0].eligible_scopes == report.repair_scopes);
    NC_CHECK(!absent.memory && !scratch.current() && !staging.current());
  }
  NC_CHECK(!owner.current() && !output.current());
}

void guidance_controls() {
  memory_budget owner{32 * mib}, scratch{32 * mib}, staging{32 * mib}, output{32 * mib};
  const fitch_options algorithm{.genome_access = fitch_genome_access::stream_bulk};
  error problem{};
  const pair_policy base_policy{.deep = true, .rung = 3, .search_work = allowance, .publication_work = allowance,
    .replacement = true, .repair_only = true, .loss_rows = 3, .paths = true};
  constexpr uint32_t first[]{9}, second[]{0, 9}, tied[]{9, 9}, zeros[]{0, 0};
  const auto run = [&](const graph& witness, graph& candidate, const pair_policy& policy) {
    pair_report report{};
    checked(produce_pairs(witness, candidate, options(output), scratch, staging, algorithm, policy, report, problem), problem);
    NC_CHECK(report.repair_work <= policy.repair_limit && report.work <= policy.search_work);
    NC_CHECK(!scratch.current() && !staging.current());
    return report;
  };
  {
    stage = "guide-two-independent-indexed-paths";
    // Two copies of the three-release path. One original pays in each.
    // Both produce a strict offer. With only one offer allowed, the
    // first path determines which region changes.
    fixture f{"guided-paths", "AA", 20};
    add(f, 0, 1, 0);
    const char* names[]{"a","b","c","d","e","f","g","h","i","j"};
    for (size_t j = 0; j < 2; ++j) {
      const auto root = 2 + j * 9;
      add(f, 1, root, j);
      add(f, root, root + 1, 0); add(f, root, root + 2, 1);
      add(f, root + 1, root + 4, 0); add(f, root + 1, root + 5, 1);
      add(f, root + 2, root + 3, 0); add(f, root + 2, root + 6, 1);
      add(f, root + 3, root + 7, 0); add(f, root + 3, root + 8, 1);
      for (size_t k = 0; k < 5; ++k) f.names[root + 4 + k] = names[j * 5 + k];
      f.states[root + 5] = f.states[root + 8] = j ? "AC" : "CA";
    }
    graph witness, baseline, guided;
    prepare(f, witness, owner, {4, 0}, problem);
    const auto frozen = fingerprint(witness);
    const auto plain = run(witness, baseline, base_policy);
    NC_CHECK(plain.verified && plain.path_nominated == 2 && plain.first_path_site == 1 && plain.first_original == 1);
    NC_CHECK(!plain.guided_paths && !plain.guided_seeds && plain.repair_strict == 2);
    expect_witness(f, baseline, {3, 0}, problem);
    auto policy = base_policy;
    policy.guide = {second, 2};
    const auto ranked = run(witness, guided, policy);
    NC_CHECK(ranked.verified && ranked.guided_paths == 1 && ranked.guided_seeds == 1);
    NC_CHECK(ranked.first_path_site == 2 && ranked.first_original == 2 && ranked.carrier != plain.carrier);
    NC_CHECK(ranked.repair_quotes == plain.repair_quotes && ranked.repair_strict == plain.repair_strict);
    NC_CHECK(ranked.work > plain.work && ranked.repair_work > plain.repair_work);
    expect_witness(f, guided, {3, 0}, problem);

    stage = "guide-retains-order-on-tied-priorities";
    const auto same_topology = [&](const graph& a, const graph& b) {
      const auto x = model_of(f, a), y = model_of(f, b);
      return same_tree(x, x.ua, y, y.ua);
    };
    const site_guidance cases[]{{tied, 2}, {zeros, 2}};
    for (const auto guide : cases) {
      graph same;
      policy.guide = guide;
      const auto p = run(witness, same, policy);
      NC_CHECK(p.first_path_site == 1 && p.carrier == plain.carrier && p.first_original == plain.first_original);
      NC_CHECK(p.guided_paths == (guide.priority(1) ? 2u : 0u));
      NC_CHECK(p.repair_quotes == plain.repair_quotes && same_topology(same, baseline));
      expect_witness(f, same, {3, 0}, problem);
    }

    stage = "guided-repair-cap-keeps-first-verified-edit";
    policy.guide = {second, 2};
    policy.repair_limit = ranked.repair_work / 2;
    graph limited;
    const auto bounded = run(witness, limited, policy);
    NC_CHECK(!bounded.completed_menu && bounded.verified && bounded.repair_open == 1);
    NC_CHECK(!strcmp(bounded.repair_stop, "repair_work_cap") && bounded.repair_work == policy.repair_limit);
    NC_CHECK(bounded.first_path_site == 2 && bounded.first_original == 2 && bounded.repair_strict == 1);
    NC_CHECK(same_topology(guided, limited) && fingerprint(witness) == frozen);
    expect_witness(f, limited, {3, 0}, problem);
  }
  {
    stage = "guide-competing-seed-masks";
    // Both columns nominate the same path, but want incompatible
    // clades {b,e} and {b,d}. The second has the smaller atom bitset.
    auto f = indexed_path_fixture(false);
    f.reference = "AA";
    f.states[5] = f.states[7] = "AA";
    f.states[6] = "CC"; f.states[8] = "AC"; f.states[9] = "CA";
    graph witness, baseline, guided;
    prepare(f, witness, owner, {4, 0}, problem);
    const auto plain = run(witness, baseline, base_policy);
    auto policy = base_policy;
    policy.guide = {first, 1};
    const auto ranked = run(witness, guided, policy);
    NC_CHECK(plain.first_original == 2 && ranked.first_original == 1);
    NC_CHECK(ranked.guided_paths == 1 && ranked.guided_seeds == 1 && ranked.repair_seeds == 2);
    NC_CHECK(ranked.repair_quotes == plain.repair_quotes && ranked.repair_strict == plain.repair_strict);
    expect_witness(f, baseline, {3, 0}, problem);
    expect_witness(f, guided, {3, 0}, problem);
  }
  {
    stage = "guide-repeated-column-keeps-all-multiplicities";
    const auto f = indexed_path_fixture(true);
    graph witness, guided;
    prepare(f, witness, owner, {4, 2}, problem);
    auto policy = base_policy;
    policy.guide = {second, 2};
    const auto ranked = run(witness, guided, policy);
    NC_CHECK(ranked.guided_paths == 1 && ranked.path_nominated == 1 && ranked.first_path_site == 2);
    NC_CHECK(ranked.guided_seeds == 1 && ranked.repair_seeds == 1 && ranked.first_original == 2);
    expect_witness(f, guided, {2, 0}, problem);
  }
  {
    stage = "guide-loss-order-preserves-shortlist";
    const auto f = wide_fixture();
    graph witness, baseline;
    prepare(f, witness, owner, {8, 0}, problem);
    auto policy = base_policy;
    policy.paths = false;
    policy.wide = true;
    const auto plain = run(witness, baseline, policy);
    NC_CHECK(plain.verified && plain.repair_resolved && plain.total == 7);
    for (size_t j = 0; j < f.sites(); ++j) {
      uint32_t values[4]{};
      values[j] = 1;
      policy.guide = {values, 4};
      graph guided;
      const auto ranked = run(witness, guided, policy);
      NC_CHECK(ranked.verified && ranked.total == plain.total && ranked.ua == plain.ua);
      NC_CHECK(ranked.repair_quotes == plain.repair_quotes && ranked.repair_resolved == plain.repair_resolved);
      NC_CHECK(ranked.repair_strict == plain.repair_strict);
    }
  }
  NC_CHECK(!owner.current() && !output.current());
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

// Fixed comparison on an already assigned ordinary TREE. Exercise the
// native producer directly without running SPR or changing an owner.
int frozen_repair(int argc, char** argv) {
  const char* scope = argc >= 5 ? argv[4] : "current";
  const char* arm = argc >= 6 ? argv[5] : "portfolio";
  const char* rows = argc >= 7 ? argv[6] : "3";
  const bool chains = !strcmp(scope, "chains");
  const bool wide = chains || !strcmp(scope, "wide");
  const bool paths = !strcmp(scope, "paths");
  const bool portfolio = !strcmp(arm, "portfolio");
  const bool replacement = portfolio || !strcmp(arm, "repair");
  uint64_t guide_site{}, path_work{500'000'000};
  if (argc < 4 || argc > 9 || strcmp(argv[1], "--frozen-repair") || (!wide && !paths && strcmp(scope, "current")) ||
      (paths && !replacement) || (argc >= 8 && (!replacement || !ogi::parse_decimal_u64(argv[7], guide_site))) ||
      (argc >= 9 && (!paths || !ogi::parse_decimal_u64(argv[8], path_work) || !path_work || path_work == none)) ||
      (!replacement && strcmp(arm, "pairs")) || rows[0] < '1' || rows[0] > '3' || rows[1]) {
    fprintf(stderr, "usage: %s --frozen-repair INPUT OUTPUT [current|wide|chains|paths] [pairs|repair|portfolio] [1|2|3]"
                    " [GUIDE_SITE|0] [PATH_WORK]\n"
                    "       paths and GUIDE_SITE require repair or portfolio. PATH_WORK requires paths.\n",
            argv[0]);
    return 2;
  }
  constexpr uint64_t gib = 1024 * mib;
  memory_budget original{gib}, scratch{gib}, staging{gib}, output{gib};
  input_source file;
  graph source, candidate;
  error problem{};
  const auto failure = [&]() {
    fprintf(stderr, "frozen producer failed (%u): %s\n", unsigned(problem.code), problem.message);
    return 2;
  };
  const load_options limits{.memory = &original, .max_nodes = 120000, .max_edges = 240000};
  if (!file.open(argv[2], {.max_input_bytes = gib, .max_spool_bytes = gib}, original, problem) ||
      !load_native(file.view(), limits, source, problem) || !finalize_graph(source, limits, problem) ||
      !validate_semantics(source, limits, problem)) return failure();
  // One manually selected reference coordinate is sufficient to check
  // ordering in isolation. No proof input is required by this test driver.
  buffer<uint32_t> priorities{original, true};
  if (guide_site) {
    if (guide_site > source.reference_sequence.size || guide_site > __INT32_MAX__) {
      fprintf(stderr, "guide site outside original reference\n");
      return 2;
    }
    if (!priorities.resize(size_t(guide_site), problem)) return failure();
    priorities[guide_site - 1] = 1;
  }
  const pair_policy policy{.deep = true, .rung = 3, .search_work = paths ? path_work : 120'000'000u,
    .publication_work = 600'000'000'000, .replacement = replacement, .wide = wide,
    .chains = chains, .repair_only = replacement, .repair_limit = paths ? path_work - path_work / 5 : 20'000'000u,
    .portfolio = portfolio, .loss_rows = uint64_t(rows[0] - '0'), .paths = paths,
    .guide = {priorities.data(), priorities.size()}};
  const fitch_options algorithm{.tile_sites = 64, .max_active_sites = 30000,
    .max_node_site_work = policy.publication_work, .genome_access = fitch_genome_access::stream_bulk,
    .emission = fitch_emission::transition_journal, .max_journal_entries = 10'000'000};
  pair_report r{};
  const auto began = clock_ns();
  const bool ok = produce_pairs(source, candidate, {.memory = &output, .max_nodes = 120000, .max_edges = 240000},
                                scratch, staging, algorithm, policy, r, problem);
  printf("rung=3 scope=%s arm=%s loss_rows=%s stop=%s old=%" PRIu64 " complete=%d verified=%d"
         " search=%" PRIu64 " repair=%" PRIu64 " joint=%" PRIu64 " publication=%" PRIu64
         " repair_scopes=%" PRIu64 " repair_quotes=%" PRIu64 " repair_strict=%" PRIu64 " repair_open=%" PRIu64
         " path_joins=%" PRIu64 " path_nominated=%" PRIu64 " path_seed_rows=%" PRIu64 " inspected=%" PRIu64
         " pair_quotes=%" PRIu64 " tiny_completed=%" PRIu64 " producer_ns=%" PRIu64,
         scope, arm, rows, r.stop, r.incumbent, r.completed_menu, r.verified,
         r.work, r.repair_work, r.portfolio_work, r.publication_work,
         r.repair_scopes, r.repair_quotes, r.repair_strict, r.repair_open,
         r.path_joins, r.path_nominated, r.path_seed_rows, r.depths[0].inspected,
         r.depths[0].pair_quotes, r.depths[0].all_original_scopes_completed, clock_ns() - began);
  if (argc >= 8)
    printf(" guide_site=%" PRIu64 " guided_paths=%" PRIu64 " guided_seeds=%" PRIu64
           " first_path_site=%" PRIu64 " search_limit=%" PRIu64,
           guide_site, r.guided_paths, r.guided_seeds, r.first_path_site, policy.search_work);
  puts("");
  if (!ok) return argc >= 9 && problem.code == errc::resource_limit ? 3 : failure();
  if (!r.verified) return r.completed_menu ? 0 : 3;
  native_save_metrics saved{};
  if (!save_native_bounded_atomic(candidate, argv[3], gib, scratch, problem, saved)) return failure();
  printf("method=%s members=%" PRIu64 " delta=%" PRId64 " TOTAL=%" PRIu64 " actual_UA=%" PRIu64
         " bytes=%" PRIu64 " output=%s\n", r.method, r.portfolio_members, r.delta, r.total, r.ua, saved.bytes_written, argv[3]);
  return 0;
}
} // namespace

int main(int argc, char** argv) {
  if (argc > 1) return frozen_repair(argc, argv);
  using matsen::larch3::plateau::worker_seed;
  stage = "plateau-worker-seed-known-answers";
  NC_CHECK(worker_seed(799403361, 0, 0) == 799403361);
  NC_CHECK(worker_seed(799403361, 1, 1) == 12014839263904573976ULL);
  NC_CHECK(worker_seed(UINT64_MAX, UINT64_MAX, UINT64_MAX) == 18200940492892275858ULL);
  paid_controls();
  replacement_controls();
  indexed_path_controls();
  guidance_controls();
  pure_controls();
  puts("plateau producer controls passed");
}
