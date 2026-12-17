#include "../../src/topology_certify_attribution.hpp"
#include "../../src/topology_certify_active.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;
using family = attribution_generator;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production attribution %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

struct fixture {
  memory_budget memory{1 << 24};
  topology_bound_meter work{100'000'000};
  hybrid_bank bank{memory};
  hybrid_repack frozen{memory};
  hybrid_carry carry{memory};
  buffer<uint8_t> keep{memory, true};
  attribution_report report{};
  size_t old{1}, cuts{}, n{};
  error err{};

  fixture() {
    bank.base = 40;
    bank.sites = bank.columns = 10;
  }

  void pair(size_t a, size_t b, uint64_t debit) {
    CHECK(bank.rows.push({bank.coefficients.size(), 2, debit}, err));
    CHECK(bank.coefficients.push({a, 1}, err));
    CHECK(bank.coefficients.push({b, 1}, err));
  }

  void start() {
    cuts = bank.rows.size() - old;
    CHECK(repack_hybrid(bank, memory, work, frozen, err, {}, 256, nullptr, true, nullptr,
                        &carry, old, true));
    CHECK(frozen.available && frozen.converged && carry.owner == &bank);
  }

  template<size_t N>
  bool run(const attribution_range (&tags)[N], uint64_t budget = 1'000'000, size_t pivots = 256) {
    err = {};
    return attribute_projections(bank, n, old, cuts, frozen, {frozen.selected.data(), frozen.selected.size()},
                                 carry, keep, tags, N, pivots, budget, report, memory, work, err);
  }
};

bool charge(const attribution_fit& x, uint64_t numerator, uint64_t denominator = 1) {
  return x.available && x.converged && !x.limited && x.denominator &&
         x.numerator * denominator == numerator * x.denominator &&
         x.lower == (numerator + denominator - 1) / denominator;
}

void shared_and_stronger() {
  fixture t;
  t.pair(0, 1, 1);
  t.pair(2, 3, 1); // Old cut whose ordinal moves to 8.
  t.start();
  CHECK(t.frozen.selected.size() == 2);
  const auto cut = t.bank.rows[1];
  t.bank.rows.pop();
  t.pair(1, 0, 1); // Old support, admissible but ineligible for credit.
  t.pair(4, 5, 2);
  t.pair(5, 4, 2); // Tie in a different order.
  t.pair(6, 7, 3);
  t.pair(7, 6, 2); // Becomes relevant only in the omission.
  t.pair(9, 8, 1); // Two tags attached to the same ordinal.
  t.pair(0, 1, 4); // Unrelated new primitive.
  t.n = t.bank.rows.size();
  CHECK(t.bank.rows.push(cut, t.err));
  t.pair(4, 5, 9); // Unrelated new cut.
  for (auto& k : t.frozen.selected)
    if (k.row == 1) k.row = t.n;
  CHECK(t.keep.resize(2, t.err)); // Both paid old rows must survive.
  const attribution_range tags[]{
      {1, 3, family::network}, {3, 4, family::wedges}, {4, 5, family::network},
      {5, 6, family::growth}, {6, 7, family::exchange}, {6, 7, family::targeted},
      {6, 7, family::exchange}, {7, 7, family::transfer}};
  const auto start = t.work.used, bytes = t.memory.current();
  const auto z = t.carry.inverse[0].data();
  const auto first = z[0];
  CHECK(t.run(tags));
  const auto& r = t.report;
  CHECK(r.work == t.work.used - start && t.memory.current() == bytes);
  CHECK(r.complete && r.families == 63 && r.unique == 3 && r.shared == 2 && r.paid == 3);
  CHECK(charge(r.base, 42) && r.base.paid == 0 && r.base.restored);
  CHECK(charge(r.all, 48) && r.all.paid == 3 && r.all.restored);
  const auto& a = r.family[0];
  CHECK(a.offered == 3 && a.unique == 1 && a.paid == 1 && a.violated == 2);
  CHECK(a.shared == 1 && a.paid_shared == 1 && charge(a.without, 47));
  CHECK(r.family[1].paid_shared == 1 && r.family[2].offered == 1 && r.family[4].shared == 1);
  CHECK(r.family[3].offered == 1 && !r.family[3].paid && !r.family[3].shared);
  CHECK(r.family[5].offered == 0);
  for (size_t j = 1; j < 6; ++j) CHECK(charge(r.family[j].without, 48));
  CHECK(t.carry.inverse[0].data() == z && z[0] == first && t.carry.rows == 2 && !t.carry.restores);
  CHECK(!t.keep[0] && !t.keep[1] && t.frozen.selected[1].row == 8);
  CHECK(t.run(tags) && charge(r.all, 48));
  CHECK(t.run(tags, 1));
  CHECK(!r.complete && r.base.limited && r.all.limited && !r.all.available);
  for (size_t j = 0; j < 6; ++j)
    CHECK(r.family[j].without.limited && r.family[j].without.work <= 1);
  CHECK(!r.family[6].without.work && !r.family[7].without.work);
  CHECK(t.work.used <= t.work.limit && t.memory.current() == bytes);
}

void compose_and_anchor() {
  fixture t;
  t.old = 4;
  t.cuts = 1;
  t.pair(0, 1, 1);
  t.pair(2, 3, 9); // Active 9/4.
  t.bank.coefficients[2].value = t.bank.coefficients[3].value = 4;
  t.bank.rows[1].divisor = 4;
  t.pair(4, 5, 1);
  t.pair(1, 0, 1); // Equal, dormant. The active row wins the tie.
  t.pair(3, 2, 5); // Dormant 5/2, same floor as 9/4, moves past additions.
  t.bank.coefficients[8].value = t.bank.coefficients[9].value = 2;
  t.bank.rows[4].divisor = 2;
  CHECK(t.keep.resize(5, t.err));
  t.keep[0] = t.keep[1] = t.keep[2] = 1;
  CHECK(repack_active(t.bank, t.memory, t.work, t.frozen, t.err, {}, 256, true, nullptr,
                      &t.carry, t.old, true, t.keep));
  CHECK(t.frozen.available && t.frozen.converged && t.frozen.packing.numerator * 4 ==
        177 * t.frozen.packing.denominator);
  const auto cut = t.bank.rows[4];
  t.bank.rows.pop();
  t.pair(0, 1, 1); // Active old duplicate.
  t.pair(2, 3, 2); // Old, dominated.
  t.pair(4, 5, 3); // Unique to compose at the strongest debit.
  t.pair(5, 4, 2); // Survives omitting compose.
  t.pair(6, 7, 2); // Tied across two ordinals.
  t.pair(7, 6, 2);
  t.pair(8, 9, 1); // Both nominate the same ordinal.
  t.n = t.bank.rows.size();
  CHECK(t.bank.rows.push(cut, t.err));
  t.pair(6, 7, 9); // Dependent new cut, excluded in all comparisons.
  const attribution_range tags[]{
      {4, 5, family::anchor}, {5, 7, family::compose}, {7, 8, family::anchor},
      {8, 9, family::compose}, {9, 11, family::anchor}, {10, 11, family::compose}};
  const auto bytes = t.memory.current();
  CHECK(t.run(tags));
  const auto& r = t.report;
  CHECK(r.complete && r.families == 192 && r.reactivated == 1);
  CHECK(r.unique == 3 && r.shared == 2 && r.paid == 3);
  CHECK(charge(r.base, 89, 2) && charge(r.all, 99, 2));
  const auto& c = r.family[6];
  const auto& a = r.family[7];
  CHECK(c.offered == 4 && c.unique == 1 && c.shared == 2 && c.paid == 1 && c.paid_shared == 2);
  CHECK(a.offered == 4 && a.unique == 0 && a.shared == 2 && !a.paid && a.paid_shared == 2);
  CHECK(charge(c.without, 97, 2) && charge(a.without, 99, 2));
  CHECK(t.memory.current() == bytes && !t.keep[3] && !t.keep[4] && !t.carry.restores);
  t.keep[4] = 1;
  CHECK(t.run(tags) && !r.reactivated && charge(r.base, 89, 2) && charge(r.all, 99, 2));
}

void all_generators() {
  fixture t;
  t.pair(0, 1, 1);
  t.start();
  t.pair(1, 2, 1);
  t.pair(0, 2, 1);
  t.n = 3;
  const attribution_range tags[]{
      {1, 1, family::network}, {1, 1, family::wedges}, {1, 1, family::exchange},
      {1, 1, family::growth}, {1, 1, family::targeted}, {1, 1, family::transfer},
      {1, 2, family::compose}, {2, 3, family::anchor}};
  CHECK(t.run(tags));
  const auto& r = t.report;
  CHECK(r.complete && r.families == 255 && !r.reactivated && r.paid == 2);
  CHECK(charge(r.base, 41) && charge(r.all, 83, 2));
  for (size_t i = 0; i < 6; ++i) CHECK(charge(r.family[i].without, 83, 2));
  CHECK(charge(r.family[6].without, 41) && charge(r.family[7].without, 41));
  const auto start = t.work.used;
  CHECK(t.run(tags, 1) && !r.complete && r.work == t.work.used - start);
  CHECK(r.base.limited && r.all.limited);
  for (const auto& f : r.family) CHECK(f.without.limited && f.without.work <= 1);
}

void interaction() {
  fixture t;
  t.pair(0, 1, 1);
  t.start();
  t.pair(1, 2, 1);
  t.pair(0, 2, 1);
  t.n = 3;
  const attribution_range tags[]{{1, 2, family::network}, {2, 3, family::growth}};
  CHECK(t.run(tags));
  const auto& r = t.report;
  CHECK(r.families == 9 && r.complete && r.paid == 2);
  CHECK(charge(r.base, 41) && charge(r.all, 83, 2));
  CHECK(charge(r.family[0].without, 41) && charge(r.family[3].without, 41));
  CHECK(r.family[0].paid == 1 && r.family[3].paid == 1);
  t.carry = hybrid_carry{t.memory};
  CHECK(t.run(tags) && !r.all.restored && charge(r.all, 83, 2));
  CHECK(t.run(tags, 100000, 1) && r.all.pivots <= 1 && r.all.limited);
}

void scaled_prior() {
  fixture t;
  // 2(x+y) >= 5 dominates x+y >= 2, despite distinct representations.
  t.pair(0, 1, 5);
  t.bank.coefficients[0].value = t.bank.coefficients[1].value = 2;
  t.bank.rows[0].divisor = 2;
  t.start();
  t.pair(1, 0, 2);
  t.n = 2;
  const attribution_range tags[]{{1, 2, family::wedges}};
  CHECK(t.run(tags) && !t.report.unique && charge(t.report.all, 85, 2));
  t.bank.rows[1].rhs = 3;
  CHECK(t.run(tags) && t.report.unique == 1 && charge(t.report.all, 43));
  CHECK(charge(t.report.family[1].without, 85, 2));
}

void invalid_and_exhaustion() {
  fixture t;
  t.pair(0, 1, 1);
  t.start();
  t.pair(2, 3, 1);
  t.n = 2;
  const attribution_range old[]{{0, 1, family::growth}}, beyond[]{{1, 3, family::growth}},
      invalid[]{{1, 2, family::count}}, good[]{{1, 2, family::growth}};
  CHECK(!t.run(old) && !t.report.complete && t.err.code == errc::malformed);
  CHECK(!t.run(beyond) && !t.run(invalid));
  t.bank.coefficients[3].value = -1;
  CHECK(!t.run(good) && t.err.code == errc::malformed);
  t.bank.coefficients[3].value = 1;
  t.frozen.selected[0].row = 1;
  CHECK(!t.run(good) && t.err.code == errc::malformed);
  t.frozen.selected[0].row = 0;
  t.work = topology_bound_meter{3};
  CHECK(!t.run(good) && !t.report.complete && t.work.stop == topology_bound_stop::work_limit);
  CHECK(t.work.used <= t.work.limit && t.work.used == t.report.work);
}

} // namespace

int main() {
  shared_and_stronger();
  compose_and_anchor();
  all_generators();
  interaction();
  scaled_prior();
  invalid_and_exhaustion();
}
