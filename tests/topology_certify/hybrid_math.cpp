#include "../../src/topology_certify_hybrid_math.hpp"

#include <stdio.h>

namespace {

using namespace matsen;

#define CHECK(x)                                                                                             \
  do {                                                                                                       \
    if (!(x)) {                                                                                              \
      fprintf(stderr, "hybrid arithmetic %d: %s\n", __LINE__, #x);                                           \
      return false;                                                                                          \
    }                                                                                                        \
  } while (false)

// A local cycle needs two of its three integer excesses. The two half-unit
// gaps would disappear in one ceiling applied to the original packing.
bool two_triangles() {
  memory_budget memory;
  topology_bound_meter work{100000};
  error err{};
  hybrid_bank bank{memory};
  bank.base = bank.sites = bank.columns = 6;
  topology_weight_selection picks[6]{};
  for (size_t i = 0; i < 6; ++i) {
    CHECK(bank.rows.push({2 * i, 2, 1}, err));
    CHECK(bank.coefficients.push({i, 1}, err));
    CHECK(bank.coefficients.push({i / 3 * 3 + (i + 1) % 3, 1}, err));
    picks[i] = {i, {1, 2}};
  }
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {picks, 6}, memory, work, proof, err));
  CHECK(proof.numerator == 18 && proof.denominator == 2 && proof.lower == 9);
  for (size_t i = 0; i < 2; ++i) {
    const hybrid_multiplier cycle[]{{3 * i, 1}, {3 * i + 1, 1}, {3 * i + 2, 1}};
    CHECK(append_hybrid_cut(bank, cycle, 3, 2, memory, work, err));
    CHECK(bank.rows[i + 6].rhs == 2 && bank.rows[i + 6].count == 3 && bank.rows[i + 6].divisor == 1);
  }
  const topology_weight_selection rounded[]{{6, {1, 1}}, {7, {1, 1}}};
  CHECK(check_hybrid_packing(bank, {rounded, 2}, memory, work, proof, err));
  CHECK(proof.lower == 10 && proof.numerator == 10 && proof.denominator == 1);
  return true;
}

bool ordered_cuts() {
  memory_budget memory;
  hybrid_bank bank{memory};
  bank.columns = bank.sites = 1;
  error err{};
  CHECK(bank.rows.reserve(80, err) && bank.coefficients.reserve(8, err));
  CHECK(bank.coefficients.push({0, 1}, err));
  for (size_t i = 0; i < 64; ++i) CHECK(bank.rows.push({0, 1, 1}, err));
  const hybrid_multiplier ordered[]{{0, 1}, {17, 1}, {63, 1}};
  const hybrid_multiplier reverse[]{{63, 1}, {17, 1}, {0, 1}};
  topology_bound_meter ordinary{1000}, fast{1000}, fallback{1000};
  CHECK(append_hybrid_cut(bank, ordered, 3, 2, memory, ordinary, err));
  CHECK(append_hybrid_cut(bank, ordered, 3, 2, memory, fast, err, true));
  CHECK(append_hybrid_cut(bank, reverse, 3, 2, memory, fallback, err, true));
  CHECK(fast.used < ordinary.used && fast.used < fallback.used);
  for (size_t i = 64; i < 67; ++i) {
    const auto& r = bank.rows[i];
    CHECK(r.rhs == 2 && r.divisor == 1 && r.count == 1);
    CHECK(bank.coefficients[r.first].column == 0 && bank.coefficients[r.first].value == 2);
  }
  const hybrid_multiplier bad[][3]{
      {{0, 1}, {17, 1}, {17, 1}}, {{0, 1}, {17, 1}, {0, 1}}, {{0, 1}, {17, 1}, {67, 1}}};
  for (const auto& terms : bad) {
    err = {};
    CHECK(!append_hybrid_cut(bank, terms, 3, 2, memory, fallback, err, true));
    CHECK(err.code == errc::malformed);
  }
  topology_bound_meter stopped{2};
  err = {};
  CHECK(!append_hybrid_cut(bank, ordered, 3, 2, memory, stopped, err, true));
  CHECK(stopped.stop == topology_bound_stop::work_limit && err.code == errc::none);
  CHECK(bank.rows.size() == 67 && bank.coefficients.size() == 4);
  return true;
}

bool signed_rounding() {
  memory_budget memory;
  topology_bound_meter work{100000};
  error err{};
  hybrid_bank bank{memory};
  bank.sites = 1;
  bank.columns = 3;
  // The cut uses the integer numerator, ignoring the original row's scale.
  CHECK(bank.rows.push({0, 3, 3, 2}, err));
  CHECK(bank.coefficients.push({1, -1}, err));
  CHECK(bank.coefficients.push({2, -3}, err));
  CHECK(bank.coefficients.push({0, 5}, err));
  for (int64_t p = 2; p <= 11; ++p) {
    for (int64_t m = 1; m < p; ++m) {
      const hybrid_multiplier term{0, uint64_t(m)};
      CHECK(append_hybrid_cut(bank, &term, 1, uint64_t(p), memory, work, err));
      const auto& row = bank.rows[bank.rows.size() - 1];
      int64_t actual[4]{0, 0, 0, int64_t(row.rhs)};
      for (size_t j = 0; j < row.count; ++j) {
        const auto& cell = bank.coefficients[row.first + j];
        CHECK(cell.column < 3 && cell.value && !actual[cell.column]);
        actual[cell.column] = cell.value;
      }
      constexpr int64_t original[]{5, -1, -3, 3};
      for (size_t j = 0; j < 4; ++j)
        CHECK((actual[j] - 1) * p < original[j] * m && original[j] * m <= actual[j] * p);
    }
  }
  return true;
}

bool signed_prices() {
  memory_budget memory;
  topology_bound_meter work{100000};
  hybrid_bank bank{memory};
  bank.base = bank.columns = 5;
  bank.sites = 3;
  error err{};
  // Bridge, incidence and scaled site inequality. Load the incidence
  // before the bridge, so that one occurrence goes temporarily over budget.
  const hybrid_coefficient a[]{{1, 1}, {3, -1}, {0, 1}, {4, -1}, {3, 1}, {0, 1}, {2, 2}};
  for (auto v : a)
    CHECK(bank.coefficients.push(v, err));
  CHECK(bank.rows.push({0, 4, 1}, err));
  CHECK(bank.rows.push({4, 1, 1}, err));
  CHECK(bank.rows.push({5, 2, 1, 3}, err));
  const topology_weight_selection s[]{{1, {1, 3}}, {0, {1, 2}}, {2, {3, 4}}};
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {s, 3}, memory, work, proof, err));
  CHECK(proof.denominator == 12 && proof.numerator == 73 && proof.lower == 7);
  const uint64_t expected[]{3, 6, 6, 2, 6, 4, 6, 3};
  CHECK(proof.prices.size() == 8);
  for (size_t i = 0; i < 8; ++i)
    CHECK(proof.prices[i] == expected[i]);
  // Check the exact decomposition of every feasible point in a small box.
  for (int k = 0; k < 1024; ++k) {
    int z[8]{};
    for (int i = 0; i < 5; ++i)
      z[i] = (k >> (2 * i)) & 3;
    z[5] = z[3] - 1;
    z[6] = z[0] + z[1] - z[3] - z[4] - 1;
    z[7] = z[0] + 2 * z[2] - 1;
    if (z[5] < 0 || z[6] < 0 || z[7] < 0) continue;
    auto total = proof.numerator;
    for (size_t i = 0; i < 8; ++i)
      total += proof.prices[i] * uint64_t(z[i]);
    CHECK(total == proof.denominator * (bank.base + z[0] + z[1] + z[2]));
  }
  // Resource stops cannot preserve a stale endpoint or publish prices.
  topology_bound_meter limited{work.used - 1};
  CHECK(!check_hybrid_packing(bank, {s, 3}, memory, limited, proof, err));
  CHECK(limited.stop == topology_bound_stop::work_limit && err.code == errc::none);
  CHECK(!proof.lower && !proof.denominator && proof.prices.empty());
  memory_budget tiny{1};
  CHECK(!check_hybrid_packing(bank, {s, 3}, tiny, work, proof, err));
  CHECK(err.code == errc::resource_limit && !tiny.current());
  auto rejected = [&](topology_weight_selection pick) {
    err = {};
    return !check_hybrid_packing(bank, {&pick, 1}, memory, work, proof, err) && err.code == errc::malformed &&
           !proof.lower && proof.prices.empty();
  };
  CHECK(rejected(s[0]));        // no occurrence capacity
  CHECK(rejected({0, {2, 1}})); // site over budget
  CHECK(rejected({0, {0, 1}}) && rejected({0, {1, 0}}) && rejected({99, {1, 1}}));
  const topology_weight_selection twice[]{{0, {1, 4}}, {0, {1, 4}}};
  CHECK(!check_hybrid_packing(bank, {twice, 2}, memory, work, proof, err));
  bank.coefficients[0].column = 0;
  CHECK(rejected(s[1]));
  bank.coefficients[0].column = 5;
  CHECK(rejected(s[1]));
  bank.rows[0].first = SIZE_MAX;
  CHECK(rejected(s[1]));
  return true;
}

bool split_residuals() {
  memory_budget memory;
  topology_bound_meter work{100000};
  error err{};
  hybrid_bank bank{memory};
  bank.sites = bank.columns = 2;
  CHECK(bank.coefficients.push({0, 1}, err));
  CHECK(bank.rows.push({0, 1, 1, 3}, err));
  buffer<hybrid_range> box{memory, true};
  CHECK(box.push({0, 1}, err) && box.push({0, 1}, err));
  // Twice the integer numerator of x/3 >= 1/3 yields 2 - x + y.
  // Equality at (1,0) must be admitted. Either restriction excludes it.
  hybrid_multiplier term{0, 2};
  auto excludes = [&]() {
    err = {};
    return exclude_hybrid_box(bank, &term, 1, 1, box, 1, memory, work, err);
  };
  CHECK(!excludes() && err.code == errc::malformed);
  box[0].high = 0;
  CHECK(excludes());
  box[0].high = box[1].low = 1;
  CHECK(excludes());
  box[1].low = 2;
  CHECK(!excludes() && err.code == errc::malformed);
  box[1].low = 0;
  term.multiplier = bank.rows[0].rhs = UINT64_MAX;
  CHECK(!excludes() && err.code == errc::overflow);
  return true;
}

bool checked_limits() {
  memory_budget memory;
  topology_bound_meter work{100000};
  error err{};
  hybrid_bank bank{memory};
  bank.sites = 1;
  bank.columns = 2;
  CHECK(bank.coefficients.push({0, 1}, err));
  CHECK(bank.coefficients.push({1, INT64_MIN}, err));
  CHECK(bank.rows.push({0, 1, 1, UINT64_MAX}, err));
  CHECK(bank.rows.push({1, 1, 0}, err));
  hybrid_packing proof{memory};
  const topology_weight_selection values[]{{0, {UINT64_MAX, 2}}, {1, {1, 1}}};
  // Reduce the scale before multiplying. The second row tests INT64_MIN.
  CHECK(check_hybrid_packing(bank, {values, 1}, memory, work, proof, err));
  CHECK(proof.numerator == 1 && proof.denominator == 2 && proof.lower == 1);
  CHECK(check_hybrid_packing(bank, {values + 1, 1}, memory, work, proof, err));
  CHECK(proof.prices[1] == (uint64_t{1} << 63));
  // One common scale would make the second residual price 2^64.
  CHECK(!check_hybrid_packing(bank, {values, 2}, memory, work, proof, err));
  CHECK(err.code == errc::overflow && !proof.lower);
  const topology_weight_selection wide[]{{0, {1, 1}}, {1, {1, 2}}};
  err = {};
  CHECK(!check_hybrid_packing(bank, {wide, 2}, memory, work, proof, err));
  CHECK(err.code == errc::overflow); // lcm(2, UINT64_MAX)
  bank.base = UINT64_MAX;
  err = {};
  CHECK(!check_hybrid_packing(bank, {values, 1}, memory, work, proof, err));
  CHECK(err.code == errc::overflow && proof.prices.empty());
  const hybrid_multiplier terms[]{{0, 1}, {1, 1}};
  topology_bound_meter stopped{};
  err = {};
  CHECK(!append_hybrid_cut(bank, terms, 2, 2, memory, stopped, err));
  CHECK(err.code == errc::none && stopped.stop == topology_bound_stop::work_limit);
  CHECK(!append_hybrid_cut(bank, terms, 2, 1, memory, work, err));
  const hybrid_multiplier bad{0, 2};
  CHECK(!append_hybrid_cut(bank, &bad, 1, 2, memory, work, err));
  const hybrid_multiplier duplicate[]{{0, 1}, {0, 1}};
  CHECK(!append_hybrid_cut(bank, duplicate, 2, 2, memory, work, err));
  const hybrid_multiplier huge[]{{0, UINT64_MAX - 1}, {1, UINT64_MAX - 1}};
  bank.rows[0].first = 1;
  err = {};
  CHECK(!append_hybrid_cut(bank, huge, 2, UINT64_MAX, memory, work, err));
  CHECK(err.code == errc::overflow); // signed sum underflows
  bank.rows[0].rhs = bank.rows[1].rhs = UINT64_MAX;
  err = {};
  CHECK(!append_hybrid_cut(bank, huge, 2, UINT64_MAX, memory, work, err));
  CHECK(err.code == errc::overflow); // unsigned sum overflows
  CHECK(bank.rows.size() == 2 && bank.coefficients.size() == 2);
  return true;
}

} // namespace

int main() {
  return two_triangles() && ordered_cuts() && signed_rounding() && signed_prices() && split_residuals() &&
         checked_limits() ? 0 : 1;
}
