#include "../../src/topology_certify_hybrid_dp.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "hybrid residual DP at line %d: %s\n", line, expression);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

// Exhaust all variable residues. Once they are chosen there is exactly
// one possible slack residue per row, including when its divisor is zero
// in the field. This oracle uses neither a basis nor a state table.
uint64_t direct(const hybrid_bank& bank, topology_weight_slate_view slate,
                const hybrid_packing& packing, unsigned p) {
  unsigned end = 1;
  CHECK(bank.columns <= 4 && p <= 5);
  for (size_t j = 0; j < bank.columns; ++j) end *= p;
  uint64_t best = UINT64_MAX;
  for (unsigned assignment = 0; assignment < end; ++assignment) {
    auto code = assignment;
    uint64_t cost = 0;
    int64_t value[4]{};
    for (size_t j = 0; j < bank.columns; ++j) {
      value[j] = code % p;
      code /= p;
      cost += packing.prices[j] * value[j];
    }
    for (size_t i = 0; i < slate.size; ++i) {
      const auto& row = bank.rows[slate.data[i].row];
      auto slack = -int64_t(row.rhs);
      for (size_t j = 0; j < row.count; ++j) {
        const auto& term = bank.coefficients[row.first + j];
        slack += term.value * value[term.column];
      }
      cost += uint64_t((slack % p + p) % p) * packing.prices[bank.columns + i];
    }
    if (cost < best) best = cost;
  }
  return best;
}

void exhaustive() {
  uint64_t state = 331;
  const auto draw = [&](unsigned n) {
    state = state * UINT64_C(6364136223846793005) + 1;
    return unsigned(state >> 32) % n;
  };
  constexpr unsigned primes[]{2, 3, 5};
  for (unsigned test = 0; test < 120; ++test) {
    memory_budget memory{4 << 20};
    topology_bound_meter work{10'000'000};
    error err{};
    hybrid_bank bank{memory};
    bank.columns = 4;
    bank.sites = 3;
    topology_weight_selection selected[4]{};
    const auto count = 1 + draw(4);
    for (unsigned i = 0; i < count; ++i) {
      const auto start = bank.coefficients.size();
      for (size_t j = 0; j < bank.columns; ++j) {
        const int64_t coefficient = j == 3 ? -int64_t(draw(4)) : int64_t(draw(4)) + (j == i % 3);
        if (coefficient) CHECK(bank.coefficients.push({j, coefficient}, err));
      }
      CHECK(bank.rows.push({start, bank.coefficients.size() - start, draw(8), 1 + draw(4)}, err));
      selected[count - 1 - i] = {i, {1 + draw(3), 64}};
    }
    hybrid_packing packing{memory};
    const topology_weight_slate_view slate{selected, count};
    CHECK(check_hybrid_packing(bank, slate, memory, work, packing, err));
    const auto saved = memory.current();
    for (const auto p : primes) {
      hybrid_dp_report report{};
      CHECK(prove_hybrid_dp(bank, slate, packing, p, 4096, memory, work, report, err));
      CHECK(report.complete && report.peak && memory.current() == saved);
      CHECK(report.extra == direct(bank, slate, packing, p));
      if (p == 2) {
        uint64_t bonus{};
        CHECK(hybrid_parity_threshold(bank, slate, packing, memory, work, bonus, err));
        CHECK(bonus <= report.extra && memory.current() == saved);
        const auto d = packing.denominator;
        CHECK(!bonus || bonus > (d - packing.numerator % d) % d);
      }
    }
  }
}

void parity() {
  // Two independent triangle covers have total price 3. Modulo two
  // each needs one odd slack. The two half-unit residues buy one unit.
  memory_budget memory{1 << 20};
  topology_bound_meter work{1'000'000};
  hybrid_bank bank{memory};
  bank.columns = bank.sites = 6;
  topology_weight_selection picks[6]{};
  error err{};
  for (size_t i = 0; i < 6; ++i) {
    CHECK(bank.rows.push({2 * i, 2, 1}, err));
    CHECK(bank.coefficients.push({i, 1}, err));
    CHECK(bank.coefficients.push({i / 3 * 3 + (i + 1) % 3, 1}, err));
    picks[i] = {i, {1, 2}};
  }
  hybrid_packing packing{memory};
  const topology_weight_slate_view slate{picks, 6};
  CHECK(check_hybrid_packing(bank, slate, memory, work, packing, err));
  CHECK(packing.lower == 3 && packing.denominator == 2);
  hybrid_dp_report report{};
  CHECK(prove_hybrid_dp(bank, slate, packing, 2, 1, memory, work, report, err));
  CHECK(report.complete && report.extra == 2 && report.peak == 1);
  // The span certificate sees at least one expensive slack, but does
  // not assume the two disconnected obstructions can be added.
  uint64_t bonus{};
  memory_budget temp{1 << 20};
  topology_bound_meter price{1'000'000};
  CHECK(hybrid_parity_threshold(bank, slate, packing, temp, price, bonus, err));
  CHECK(bonus == 1 && !temp.current());
  for (uint64_t cap = 0; cap < price.used; ++cap) {
    topology_bound_meter short_work{cap};
    CHECK(!hybrid_parity_threshold(bank, slate, packing, temp, short_work, bonus, err));
    CHECK(!bonus && !temp.current() && short_work.stop == topology_bound_stop::work_limit);
  }
  // A single triangle has price 3/2. Its slacks cost exactly the
  // half-unit to the next integer and must enter the cheap span.
  const topology_weight_slate_view single{picks, 3};
  hybrid_packing half{memory};
  CHECK(check_hybrid_packing(bank, single, memory, work, half, err));
  CHECK(hybrid_parity_threshold(bank, single, half, temp, price, bonus, err));
  CHECK(!bonus && !temp.current());
  CHECK(prove_hybrid_dp(bank, slate, packing, 3, 1, memory, work, report, err));
  CHECK(report.complete && report.extra == 0 && report.peak == 1);
}

void limits() {
  memory_budget memory{1 << 20};
  topology_bound_meter work{1'000'000};
  hybrid_bank bank{memory};
  bank.columns = bank.sites = 2;
  error err{};
  // The first component has a positive residue. The second needs three
  // states, so a cap of two must discard the entire prime's result.
  CHECK(bank.rows.push({0, 1, 1}, err));
  CHECK(bank.rows.push({1, 1, 1}, err));
  CHECK(bank.coefficients.push({0, 3}, err));
  CHECK(bank.coefficients.push({1, 1}, err));
  constexpr topology_weight_selection picks[]{{0, {1, 3}}, {1, {1, 2}}};
  const topology_weight_slate_view slate{picks, 2};
  hybrid_packing packing{memory};
  CHECK(check_hybrid_packing(bank, slate, memory, work, packing, err));
  hybrid_dp_report report{};
  CHECK(prove_hybrid_dp(bank, slate, packing, 3, 2, memory, work, report, err));
  CHECK(!report.complete && !report.extra && report.peak == 2 && err.code == errc::none);
  memory_budget scratch{1 << 20};
  topology_bound_meter full{1'000'000};
  CHECK(prove_hybrid_dp(bank, slate, packing, 3, 3, scratch, full, report, err));
  CHECK(report.complete && report.extra == 7 && report.peak == 3);
  for (uint64_t cap = 0; cap < full.used; ++cap) {
    topology_bound_meter short_work{cap};
    CHECK(!prove_hybrid_dp(bank, slate, packing, 3, 3, scratch, short_work, report, err));
    CHECK(short_work.stop == topology_bound_stop::work_limit && err.code == errc::none);
    CHECK(!report.complete && !report.extra && !scratch.current());
  }
  memory_budget small{scratch.peak() - 1};
  CHECK(!prove_hybrid_dp(bank, slate, packing, 3, 3, small, work, report, err));
  CHECK(err.code == errc::resource_limit && !report.complete && !small.current());
  err = {};
  ogi::stop_source source{};
  CHECK(source.request_stop());
  topology_bound_meter cancelled{100'000, 0, source.get_token()};
  CHECK(!prove_hybrid_dp(bank, slate, packing, 3, 3, scratch, cancelled, report, err));
  CHECK(cancelled.stop == topology_bound_stop::cancelled && !report.complete);
  CHECK(!prove_hybrid_dp(bank, slate, packing, 9, 3, scratch, work, report, err));
  CHECK(err.code == errc::invalid_graph && !report.complete);
  err = {};
  packing.prices.pop();
  CHECK(!prove_hybrid_dp(bank, slate, packing, 3, 3, scratch, work, report, err));
  CHECK(err.code == errc::invalid_graph && !report.complete);
}

void growth_limit() {
  // Nine overlapping inequalities share every site except their own.
  // The exploratory trellis stops before a complete price is known.
  memory_budget memory{1 << 20};
  topology_bound_meter work{10'000'000};
  hybrid_bank bank{memory};
  bank.columns = bank.sites = 9;
  topology_weight_selection picks[9]{};
  error err{};
  for (size_t i = 0; i < 9; ++i) {
    CHECK(bank.rows.push({bank.coefficients.size(), 8, 1}, err));
    for (size_t j = 0; j < 9; ++j)
      if (j != i) CHECK(bank.coefficients.push({j, 1}, err));
    picks[i] = {i, {1, 16}};
  }
  hybrid_packing packing{memory};
  const topology_weight_slate_view slate{picks, 9};
  CHECK(check_hybrid_packing(bank, slate, memory, work, packing, err));
  const auto saved = memory.current();
  hybrid_dp_report report{};
  CHECK(prove_hybrid_dp(bank, slate, packing, 2, 128, memory, work, report, err));
  CHECK(!report.complete && report.peak == 128 && !report.extra && memory.current() == saved);
  CHECK(prove_hybrid_dp(bank, slate, packing, 2, 4096, memory, work, report, err));
  CHECK(report.complete && report.peak > 128 && report.extra && memory.current() == saved);
}

void overflow() {
  memory_budget memory{1 << 20};
  topology_bound_meter work{1'000'000};
  hybrid_bank bank{memory};
  bank.columns = bank.sites = 2;
  error err{};
  topology_weight_selection selected[2]{};
  for (size_t i = 0; i < 2; ++i) {
    CHECK(bank.rows.push({i, 1, 1}, err));
    CHECK(bank.coefficients.push({i, 3}, err));
    selected[i] = {i, {UINT64_MAX / 3 - 1, UINT64_MAX}};
  }
  const topology_weight_slate_view slate{selected, 2};
  hybrid_packing packing{memory};
  CHECK(check_hybrid_packing(bank, slate, memory, work, packing, err));
  hybrid_dp_report report{};
  CHECK(!prove_hybrid_dp(bank, slate, packing, 3, 3, memory, work, report, err));
  CHECK(err.code == errc::overflow && !report.complete && !report.extra);
}

} // namespace

int main() {
  parity();
  limits();
  growth_limit();
  exhaustive();
  overflow();
}
