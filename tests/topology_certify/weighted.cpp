#include "../../src/topology_certify_weighted.hpp"
#include "../../src/topology_certify_weighted_plan.hpp"
#include "../../src/topology_certify_structure.hpp"

#include <stdio.h>

namespace {

using namespace matsen;

bool checked(bool condition, int line, const char* text) {
  if (!condition) fprintf(stderr, "weighted certificate check failed at %d: %s\n", line, text);
  return condition;
}

#define CHECK(condition) do { if (!checked(bool(condition), __LINE__, #condition)) return false; } while (false)

constexpr topology_bound_deviation a[]{{2, 2}, {3, 2}};
constexpr topology_bound_deviation b[]{{1, 2}, {3, 2}};
constexpr topology_bound_deviation c[]{{1, 2}, {2, 2}};
constexpr topology_bound_column triangle[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}};

bool native_triangle() {
  memory_budget memory{8 << 20};
  topology_bound_meter work{10'000'000};
  topology_weighted_certificate proof{memory};
  topology_weighted_report report{};
  error err{};
  CHECK(prove_topology_weighted({triangle, 3, 4}, nullptr, 0, memory, work, proof, report, err));
  CHECK(report.complete && report.available && report.lower == 5 && report.parities == 1);
  CHECK(report.rational.numerator == 5 && report.rational.denominator == 1 && proof.selected.size() == 1);
  CHECK(proof.bank.rows[proof.selected[0].row].kind == topology_weight_kind::integral_triangle);
  topology_weighted_report replayed{};
  CHECK(check_topology_weighted(proof.bank, {proof.selected.data(), proof.selected.size()},
                                nullptr, memory, work, replayed, err) && replayed.lower == 5);
  return true;
}

bool dual_and_parity() {
  constexpr topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1},
                                          {a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  constexpr uint64_t pairs[][2]{{1, 2}, {1, 3}, {2, 3}, {4, 5}, {4, 6}, {5, 6}};
  constexpr topology_weight_selection selection[]{{0, {1, 2}}, {1, {1, 2}}, {2, {1, 2}},
                                                     {3, {1, 2}}, {4, {1, 2}}, {5, {1, 2}}};
  constexpr topology_weight_fraction dual[]{{1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2}};
  const topology_weight_slate_view slate{selection, 6};
  constexpr topology_weight_congruence congruence[]{{0, 1}, {1, -1}, {2, 1}};
  const topology_bound_input input{cols, 6, 4};
  memory_budget memory{8 << 20};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_weighted_bank bank{memory};
  CHECK(initialize_topology_weighted(input, bank, memory, work, err));
  for (const auto& pair : pairs)
    CHECK(price_topology_weighted_projection(input, pair, 2, bank, memory, work, err));
  topology_weighted_report report{};
  CHECK(check_topology_weighted(bank, slate, dual, memory, work, report, err));
  CHECK(report.portfolio_optimal && report.lower == 9 && report.dual.denominator == 1 &&
        report.dual.numerator == 9);
  uint64_t excluded{};
  CHECK(check_topology_weighted_parity(bank, &slate, 1, congruence, 3, 2, memory, work, excluded, err));
  CHECK(excluded == 9);

  const topology_weight_selection overweight[]{{0, {2, 3}}, {1, {2, 3}}};
  CHECK(!check_topology_weighted(bank, {overweight, 2}, nullptr, memory, work, report, err));
  CHECK(err.code == errc::invalid_graph && report.lower == 9);
  err = {};
  const topology_weight_selection duplicate[]{{0, {1, 3}}, {0, {1, 3}}};
  CHECK(!check_topology_weighted(bank, {duplicate, 2}, nullptr, memory, work, report, err));
  CHECK(err.code == errc::invalid_graph);
  err = {};
  const topology_weight_fraction underdual[6]{};
  CHECK(!check_topology_weighted(bank, slate, underdual, memory, work, report, err));
  CHECK(err.code == errc::invalid_graph);
  err = {};
  CHECK(!check_topology_weighted_parity(bank, &slate, 1, congruence, 2, 2, memory, work, excluded, err));
  CHECK(err.code == errc::invalid_graph && excluded == 9);
  err = {};
  topology_bound_meter cap{0};
  CHECK(!check_topology_weighted(bank, slate, nullptr, memory, cap, report, err));
  CHECK(cap.stop == topology_bound_stop::work_limit && err.code == errc::none && report.lower == 9);
  return true;
}

bool wide_marker_group() {
  topology_bound_column cols[34]{};
  topology_projected_block anchor{};
  for (size_t i = 0; i < 32; ++i) {
    cols[i] = triangle[0];
    anchor.sites[i] = i + 1;
  }
  anchor.count = 32;
  cols[32] = triangle[1];
  cols[33] = triangle[2];
  constexpr uint64_t markers[]{33, 34};
  memory_budget memory{8 << 20};
  topology_bound_meter work{20'000'000};
  topology_weighted_certificate proof{memory};
  topology_weighted_report report{};
  error err{};
  const topology_bound_input input{cols, 34, 4};
  CHECK(initialize_topology_weighted(input, proof.bank, memory, work, err));
  CHECK(price_topology_weighted_markers(input, anchor, 0, markers, 2, 0, proof.bank, memory, work, err));
  CHECK(proof.bank.rows.size() == 1 && proof.bank.rows[0].count == 34 && proof.bank.marker_sites.size() == 2);
  CHECK(select_topology_weighted(proof, report, memory, work, err));
  CHECK(report.lower == 36 && proof.selected.size() == 1);
  return true;
}

bool supplied_plan() {
  constexpr topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1},
                                          {a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  constexpr const char* terms[]{
      "projection 3 2 1 2", "projection 3 2 1 3", "projection 3 2 2 3",
      "projection 3 2 4 5", "projection 3 2 4 6", "projection 3 2 5 6",
  };
  constexpr const char* picks[]{"0 0 1 2", "0 1 1 2", "0 2 1 2", "0 3 1 2", "0 4 1 2", "0 5 1 2"};
  constexpr const char* dual[]{"1 1 2", "2 1 2", "3 1 2", "4 1 2", "5 1 2", "6 1 2"};
  constexpr const char* parity[]{"2 0 1", "2 1 -1", "2 2 1"};
  memory_budget memory{8 << 20};
  topology_bound_meter work{10'000'000};
  topology_weighted_plan plan{memory};
  topology_structure_bank structure{memory};
  topology_weighted_certificate proof{memory};
  topology_weighted_report report{};
  error err{};
  const topology_bound_input input{cols, 6, 4};
  for (const auto* row : terms)
    CHECK(read_topology_weighted_plan_line("weight_term", row, 6, plan, work, err));
  for (const auto* row : picks)
    CHECK(read_topology_weighted_plan_line("weight_pick", row, 6, plan, work, err));
  for (const auto* row : dual)
    CHECK(read_topology_weighted_plan_line("weight_dual", row, 6, plan, work, err));
  for (const auto* row : parity)
    CHECK(read_topology_weighted_plan_line("weight_parity", row, 6, plan, work, err));
  CHECK(replay_topology_weighted_plan(input, structure, plan, memory, work, proof, report, err));
  CHECK(report.lower == 10 && report.rational.numerator == 9 && report.portfolio_optimal &&
        proof.parity_target == 9 && proof.parity_picks.size() == 6);
  CHECK(read_topology_weighted_plan_line("weight_pick", "1 0 1 1", 6, plan, work, err));
  CHECK(!replay_topology_weighted_plan(input, structure, plan, memory, work, proof, report, err));
  CHECK(err.code == errc::invalid_graph && report.lower == 10 && proof.parity_target == 9);
  return true;
}

bool incomplete_predecessor() {
  memory_budget memory{8 << 20};
  topology_bound_meter work{10'000'000};
  topology_structure_bank structure{memory};
  topology_weighted_certificate proof{memory};
  topology_weighted_report report{};
  error err{};
  const topology_bound_input input{triangle, 3, 4};
  CHECK(prove_topology_weighted(input, nullptr, 0, memory, work, proof, report, err) && report.lower == 5);
  CHECK(structure.blocks.push({{{1}, 1}, 1}, err));
  CHECK(structure.blocks.push({{{2}, 1}, 1}, err));
  structure.available = true;
  const char* const missing[]{"block 0 2", "clause 0 1 1 1 1 1"};
  for (const auto* term : missing) {
    topology_weighted_plan plan{memory};
    CHECK(read_topology_weighted_plan_line("weight_term", term, 3, plan, work, err));
    CHECK(!replay_topology_weighted_plan(input, structure, plan, memory, work, proof, report, err));
    CHECK(err.code == errc::none && work.stop == topology_bound_stop::work_limit && report.lower == 5);
    work.stop = topology_bound_stop::none;
    structure.complete = true;
    CHECK(!replay_topology_weighted_plan(input, structure, plan, memory, work, proof, report, err));
    CHECK(err.code == errc::invalid_graph && work.stop == topology_bound_stop::none && report.lower == 5);
    err = {};
    structure.complete = false;
  }
  topology_weighted_plan foreign{memory};
  CHECK(read_topology_weighted_plan_line("weight_term", "block 2 0", 3, foreign, work, err));
  CHECK(!replay_topology_weighted_plan(input, structure, foreign, memory, work, proof, report, err));
  CHECK(err.code == errc::invalid_graph && work.stop == topology_bound_stop::none && report.lower == 5);
  return true;
}

bool fractional_search() {
  constexpr topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}, {a, 2, 1}};
  constexpr topology_weight_coordinate first[]{{1}, {2}};
  constexpr topology_weight_coordinate second[]{{3}};
  constexpr topology_weight_coordinate half[]{{1}, {3}, {4, {1, 2}}};
  constexpr topology_weight_coordinate last[]{{2}, {4}};
  memory_budget memory{8 << 20};
  topology_bound_meter work{10'000'000};
  topology_weighted_certificate proof{memory};
  topology_weighted_report report{};
  error err{};
  CHECK(initialize_topology_weighted({cols, 4, 4}, proof.bank, memory, work, err));
  const auto append = [&](const topology_weight_coordinate* row, size_t count, uint64_t profit) {
    return append_topology_weighted(proof.bank, row, count, {profit, 1}, topology_weight_kind::projection,
                                    0, 0, 0, work, err);
  };
  CHECK(append(first, 2, 1) && append(second, 1, 1) && append(half, 3, 2) && append(last, 2, 2));
  CHECK(select_topology_weighted(proof, report, memory, work, err));
  CHECK(polish_topology_weighted(proof, report, memory, work, err));
  CHECK(report.rational.numerator == 22 && report.rational.denominator == 3 && report.lower == 8);
  CHECK(report.portfolio_optimal && report.dual_available && proof.dual_prices.size() == 4);
  CHECK(proof.selected.size() == 4);
  for (const auto& pick : proof.selected) {
    CHECK(pick.weight.numerator == (pick.row < 2 ? 1 : 2) && pick.weight.denominator == 3);
  }
  return true;
}

bool integer_component() {
  constexpr topology_projected_block blocks[]{{{1}, 1}, {{2}, 1}, {{3}, 1}};
  constexpr topology_structure_rank pairs[]{{0, 1, 1}, {0, 2, 1}, {1, 2, 1}};
  topology_structure_proposals proposals{};
  proposals.blocks = blocks;
  proposals.block_count = 3;
  proposals.ranks = pairs;
  proposals.rank_count = 3;
  proposals.automatic = false;
  memory_budget memory{8 << 20};
  topology_bound_meter work{10'000'000};
  topology_structure_bank structure{memory};
  topology_weighted_certificate proof{memory};
  topology_weighted_report report{};
  error err{};
  const topology_bound_input input{triangle, 3, 4};
  CHECK(build_topology_structure(input, proposals, memory, work, structure, err));
  CHECK(structure.available && structure.ranks.size() == 3);
  CHECK(initialize_topology_weighted(input, proof.bank, memory, work, err));
  CHECK(extend_topology_weighted_components(structure, proof.bank, memory, work, report, err));
  CHECK(proof.bank.rows.size() == 1 && proof.bank.rows[0].kind == topology_weight_kind::component);
  CHECK(select_topology_weighted(proof, report, memory, work, err));
  CHECK(report.lower == 5 && proof.selected.size() == 1);
  return true;
}

} // namespace

int main() {
  if (!native_triangle() || !dual_and_parity() || !wide_marker_group() || !supplied_plan() ||
      !incomplete_predecessor() || !fractional_search() || !integer_component()) return 1;
  puts("weighted original-site packing, dual, parity and wide marker fixtures passed");
  return 0;
}
