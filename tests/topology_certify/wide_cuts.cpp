#include "../../src/topology_certify_wide_cuts.hpp"

#include <stdio.h>

namespace {

using namespace matsen;

#define CHECK(x)                                                                                             \
  do {                                                                                                       \
    if (!(x)) {                                                                                              \
      fprintf(stderr, "wide cuts %d: %s\n", __LINE__, #x);                                                   \
      return false;                                                                                          \
    }                                                                                                        \
  } while (false)

bool cycles() {
  memory_budget memory;
  topology_bound_meter work{1000000};
  error err{};
  hybrid_bank bank{memory};
  bank.base = bank.sites = bank.columns = 6;
  for (size_t i = 0; i < 6; ++i) {
    CHECK(bank.rows.push({2 * i, 2, 1}, err));
    CHECK(bank.coefficients.push({i, 1}, err));
    CHECK(bank.coefficients.push({i / 3 * 3 + (i + 1) % 3, 1}, err));
  }
  constexpr double point[]{.5, .5, .5, .5, .5, .5};
  wide_cuts out{memory};
  CHECK(propose_wide_cuts(bank, 6, point, 6, 12, memory, work, out, err));
  CHECK(out.active == 6 && out.eligible == 6 && out.pivots && out.priced >= 2);
  CHECK(out.cuts.size() == 2 && out.terms.size() == 6 && bank.rows.size() == 6);
  for (auto cut : out.cuts) {
    CHECK(cut.divisor == 2 && cut.count == 3 && cut.gap == .5);
    CHECK(append_hybrid_cut(bank, out.terms.data() + cut.first, cut.count, 2, memory, work, err));
  }
  const topology_weight_selection both[]{{6, {1, 1}}, {7, {1, 1}}};
  hybrid_packing proof{memory};
  CHECK(check_hybrid_packing(bank, {both, 2}, memory, work, proof, err));
  CHECK(proof.numerator == 10 && proof.denominator == 1);
  // A changed elimination order cannot charge the same cut again.
  CHECK(propose_wide_cuts(bank, 6, point, 6, 13, memory, work, out, err));
  CHECK(out.cuts.empty() && out.terms.empty() && out.eligible == 6);
  return true;
}

bool signed_wide() {
  memory_budget memory;
  topology_bound_meter work{1000000};
  error err{};
  hybrid_bank bank{memory};
  bank.sites = 128;
  bank.columns = 130;
  double x[130]{};
  // This width exceeds the historical sparse cap. The signed, zero-priced
  // occurrence terms must be restored, even though neither was a pivot.
  for (size_t i = 0; i < 128; ++i) {
    x[i] = 1. / 256;
    CHECK(bank.coefficients.push({127 - i, 2}, err));
  }
  CHECK(bank.coefficients.push({128, -3}, err));
  CHECK(bank.coefficients.push({129, 1}, err));
  CHECK(bank.rows.push({0, 130, 1, 3}, err));
  wide_cuts out{memory};
  CHECK(propose_wide_cuts(bank, 1, x, 130, 0, memory, work, out, err));
  CHECK(out.active == 128 && !out.cuts.empty());
  const auto cut = out.cuts[0];
  CHECK(cut.divisor == 2 && cut.gap == .5 && cut.count == 1);
  CHECK(append_hybrid_cut(bank, out.terms.data(), 1, 2, memory, work, err));
  CHECK(bank.rows[1].rhs == 1 && bank.rows[1].count == 130);
  for (size_t i = 0; i < 130; ++i) CHECK(bank.coefficients[130 + i].value == (i == 128 ? -1 : 1));
  // A tiny coordinate vanished during elimination but must count in
  // final pricing. Its rounded contribution wipes out the proposal.
  bank.coefficients[129].value = 1000000000;
  x[129] = 1.e-8;
  CHECK(propose_wide_cuts(bank, 1, x, 130, 0, memory, work, out, err));
  CHECK(out.active == 128 && out.cuts.empty() && out.priced > 0);
  return true;
}

bool prime_and_caps() {
  memory_budget memory;
  topology_bound_meter work{10000000};
  error err{};
  hybrid_bank bank{memory};
  bank.sites = bank.columns = 56;
  double point[56]{};
  for (size_t i = 0; i < 56; ++i) {
    const int64_t p = i < 53 ? 2 : 3 + 2 * int64_t(i - 53);
    point[i] = i < 53 ? .5 + double(i) / 256 : 1. / double(p);
    CHECK(bank.coefficients.push({i, p}, err));
    CHECK(bank.rows.push({i, 1, 1}, err));
  }
  wide_cuts out{memory};
  CHECK(propose_wide_cuts(bank, 56, point, 56, 1, memory, work, out, err));
  size_t counts[8]{};
  double last[8]{};
  bool unit[56]{};
  for (auto cut : out.cuts) {
    const auto p = cut.divisor;
    CHECK((p == 2 || p == 3 || p == 5 || p == 7) && cut.count == 1 && cut.gap > 1.e-5);
    if (counts[p]) CHECK(last[p] >= cut.gap);
    last[p] = cut.gap;
    ++counts[p];
    CHECK(counts[p] <= 50);
    const auto term = out.terms[cut.first];
    CHECK(term.row < 56 && term.multiplier > 0 && term.multiplier < p);
    CHECK(append_hybrid_cut(bank, &term, 1, p, memory, work, err));
    const auto& r = bank.rows[bank.rows.size() - 1];
    const auto value = bank.coefficients[r.first].value;
    CHECK(r.rhs == 1 && r.count == 1 && r.divisor == 1);
    CHECK(cut.gap == 1. - double(value) * point[term.row]);
    if (value == 1) {
      CHECK(!unit[term.row]);
      unit[term.row] = true;
    }
  }
  CHECK(counts[2] == 50 && counts[3] && counts[5] && counts[7]);
  for (auto present : unit) CHECK(present);
  // Exclude the last three primitive rows as well as all previous cuts.
  // Stored integer rows remain duplicate filters.
  CHECK(propose_wide_cuts(bank, 53, point, 56, 2, memory, work, out, err));
  CHECK(out.eligible == 53 && out.cuts.empty());
  return true;
}

bool stops() {
  memory_budget memory;
  topology_bound_meter work{100000};
  error err{};
  hybrid_bank bank{memory};
  bank.sites = bank.columns = 2;
  CHECK(bank.rows.push({0, 1, 1}, err));
  CHECK(bank.coefficients.push({0, 2}, err));
  CHECK(bank.rows.push({1, 1, 1}, err));
  CHECK(bank.coefficients.push({1, 7}, err));
  double x[]{.75, 1. / 7};
  wide_cuts out{memory};
  CHECK(propose_wide_cuts(bank, 1, x, 2, 0, memory, work, out, err));
  CHECK(out.cuts.size() == 1 && out.cuts[0].gap == .25 && out.terms[0].row == 0);
  topology_bound_meter short_work{work.used - 1};
  CHECK(!propose_wide_cuts(bank, 1, x, 2, 0, memory, short_work, out, err));
  CHECK(short_work.stop == topology_bound_stop::work_limit && err.code == errc::none);
  CHECK(!out.eligible && out.cuts.empty() && out.terms.empty());
  memory_budget tiny{1};
  CHECK(!propose_wide_cuts(bank, 1, x, 2, 0, tiny, work, out, err));
  CHECK(err.code == errc::resource_limit && !tiny.current() && out.cuts.empty());
  const auto malformed = [&]() noexcept {
    err = {};
    return !propose_wide_cuts(bank, 1, x, 2, 0, memory, work, out, err) && err.code == errc::malformed &&
           !out.eligible && out.cuts.empty() && out.terms.empty();
  };
  x[1] = __builtin_nan("");
  CHECK(malformed());
  x[1] = __builtin_inf();
  CHECK(malformed());
  x[1] = -1.;
  CHECK(malformed());
  x[1] = 1.;
  bank.rows[0].count = 2;
  bank.coefficients[1].column = 0;
  CHECK(malformed());
  bank.coefficients[1].column = 2;
  CHECK(malformed());
  bank.rows[0].first = SIZE_MAX;
  CHECK(malformed());
  return true;
}

} // namespace

int main() {
  return cycles() && signed_wide() && prime_and_caps() && stops() ? 0 : 1;
}
