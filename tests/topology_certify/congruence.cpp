#include "../../src/topology_certify_weighted_congruence.hpp"

#include <stdio.h>

namespace {

using namespace matsen;

bool checked(bool condition, int line, const char* text) {
  if (!condition) fprintf(stderr, "weighted integer contradiction failed at %d: %s\n", line, text);
  return condition;
}

#define CHECK(condition) do { if (!checked(bool(condition), __LINE__, #condition)) return false; } while (false)

struct observations {
  topology_bound_deviation deviations[10][4]{};
  topology_bound_column columns[10]{};

  observations() noexcept {
    for (size_t site = 0; site < 10; ++site) {
      size_t count{};
      for (uint64_t leaf = 0; leaf < 8; ++leaf)
        if (__builtin_popcountll((site % 5 + 1) & leaf) % 2)
          deviations[site][count++] = {leaf, 2};
      columns[site] = {deviations[site], count, 1};
    }
  }
};

bool odd_cycles() {
  const observations data{};
  const topology_bound_input input{data.columns, 10, 8};
  memory_budget memory{8 << 20};
  topology_bound_meter work{10'000'000};
  topology_weighted_certificate proof{memory};
  topology_weighted_report report{};
  error err{};
  CHECK(initialize_topology_weighted(input, proof.bank, memory, work, err));
  constexpr uint64_t starts[]{1, 6};
  for (uint64_t start : starts) {
    for (uint64_t i = 0; i < 5; ++i) {
      const auto a = start + i;
      const auto b = start + (i + 1) % 5;
      const uint64_t sites[]{a < b ? a : b, a < b ? b : a};
      CHECK(price_topology_weighted_projection(input, sites, 2, proof.bank, memory, work, err));
      const auto row = proof.bank.rows.size() - 1;
      CHECK(proof.bank.rows[row].excess.numerator == 1);
      CHECK(proof.selected.push({row, {1, 2}}, err));
    }
  }
  const topology_weight_slate_view view{proof.selected.data(), proof.selected.size()};
  CHECK(check_topology_weighted(proof.bank, view, nullptr, memory, work, report, err));
  CHECK(report.lower == 15 && report.rational.numerator == 15 && report.rational.denominator == 1);

  topology_bound_meter cap{0};
  CHECK(!strengthen_topology_weighted_parity(proof, report, memory, cap, err));
  CHECK(cap.stop == topology_bound_stop::work_limit && err.code == errc::none);
  CHECK(report.lower == 15 && !proof.parity_modulus && proof.parity_equations.empty());

  CHECK(strengthen_topology_weighted_parity(proof, report, memory, work, err));
  CHECK(report.lower == 16 && report.parities == 1 && proof.parity_equations.size() == 5);
  CHECK(proof.parity_modulus == 2 && proof.parity_target == 15 && proof.parity_slates.size() == 1);
  const auto slate = proof.parity_slates[0];
  const topology_weight_slate_view replay{proof.parity_picks.data() + slate.first, slate.size};
  uint64_t excluded{};
  CHECK(check_topology_weighted_parity(proof.bank, &replay, 1, proof.parity_equations.data(),
                                       proof.parity_equations.size(), 2, memory, work, excluded, err));
  CHECK(excluded == 15);
  return true;
}

bool alternative_slates() {
  const observations data{};
  const topology_bound_input input{data.columns, 4, 8};
  constexpr uint64_t pairs[][2]{{1, 2}, {3, 4}, {1, 3}, {2, 4}, {1, 4}, {2, 3}};
  memory_budget memory{8 << 20};
  topology_bound_meter work{10'000'000};
  topology_weighted_bank bank{memory};
  error err{};
  CHECK(initialize_topology_weighted(input, bank, memory, work, err));
  for (const auto& pair : pairs)
    CHECK(price_topology_weighted_projection(input, pair, 2, bank, memory, work, err));
  constexpr topology_weight_selection picks[][2]{{{0, {1, 1}}, {1, {1, 1}}},
                                                  {{2, {1, 1}}, {3, {1, 1}}},
                                                  {{4, {1, 1}}, {5, {1, 1}}}};
  const topology_weight_slate_view slates[]{{picks[0], 2}, {picks[1], 2}, {picks[2], 2}};
  buffer<topology_weight_congruence> equations{memory};
  uint64_t excluded{};
  for (const auto& slate : slates) {
    CHECK(find_topology_weighted_parity(bank, &slate, 1, equations, excluded, memory, work, err));
    CHECK(equations.empty() && excluded == 0);
  }
  CHECK(find_topology_weighted_parity(bank, slates, 3, equations, excluded, memory, work, err));
  CHECK(excluded == 6 && equations.size() == 3);
  return true;
}

bool crossed_pair_growth() {
  const observations data{};
  const topology_bound_input input{data.columns, 6, 8};
  memory_budget memory{8 << 20};
  topology_bound_meter work{10'000'000};
  topology_weighted_certificate proof{memory};
  topology_weighted_report report{};
  error err{};
  CHECK(initialize_topology_weighted(input, proof.bank, memory, work, err));
  constexpr uint64_t pairs[][2]{{1, 2}, {3, 4}, {5, 6}};
  for (const auto& pair : pairs) {
    CHECK(price_topology_weighted_projection(input, pair, 2, proof.bank, memory, work, err));
    CHECK(proof.selected.push({proof.bank.rows.size() - 1, {1, 1}}, err));
  }
  CHECK(proof.dual_prices.resize(6, err));
  for (size_t site = 0; site < 6; site += 2) proof.dual_prices[site] = {1, 1};
  const topology_weight_slate_view incumbent{proof.selected.data(), proof.selected.size()};
  CHECK(check_topology_weighted(proof.bank, incumbent, proof.dual_prices.data(), memory, work, report, err));
  CHECK(report.lower == 9 && report.portfolio_optimal);
  CHECK(strengthen_topology_weighted_parity(proof, report, memory, work, err));
  CHECK(report.lower == 10 && proof.bank.rows.size() == 7 && proof.parity_slates.size() == 3);
  CHECK(!report.dual_available && !report.portfolio_optimal && proof.dual_prices.empty());
  topology_weight_slate_view replay[3]{};
  for (size_t i = 0; i < 3; ++i) {
    const auto slate = proof.parity_slates[i];
    replay[i] = {proof.parity_picks.data() + slate.first, slate.size};
    CHECK(slate.size == 3 && replay[i].data[2].row == 2);
  }
  uint64_t excluded{};
  CHECK(check_topology_weighted_parity(proof.bank, replay, 3, proof.parity_equations.data(),
                                       proof.parity_equations.size(), 2, memory, work, excluded, err));
  CHECK(excluded == 9);
  return true;
}

} // namespace

int main() {
  return odd_cycles() && alternative_slates() && crossed_pair_growth() ? 0 : 1;
}
