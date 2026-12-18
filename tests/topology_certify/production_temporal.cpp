#include "../../src/topology_certify_temporal.hpp"

#include <stdio.h>

namespace {
using namespace matsen::larch3::topology_receipt_detail;

using a = probe_action;
using p = probe_policy;

static_assert(integral_root_allowance(6, 8, 1) == 0);
static_assert(integral_root_allowance(33, 9, 0) == 12);
static_assert(integral_root_allowance(33, 9, 24) == 12);
static_assert(integral_root_allowance(33, 9, 25) == 24);
static_assert(integral_root_allowance(UINT64_MAX, 0, UINT64_MAX) == 32'000'000'000ULL);

constexpr bool schedule() {
  temporal_frame f{};
  f.lower = 8;
  f.charge_n = 31;
  f.charge_d = 4;
  f.near = near_ceiling(f.lower, f.charge_n, f.charge_d, 0);
  const auto decide = [&](p policy, bool attempted = false, bool activated = false) {
    return choose_probe(f, policy, false, false, attempted, activated, 1000);
  };
  // Cold history must not be interpreted as a known stationary face.
  if (decide(p::temporal) != a::ordinary || decide(p::deferred) != a::probe ||
      decide(p::refit) != a::refit || decide(p::observe) != a::ordinary ||
      choose_probe(f, p::observe, true, true, false, false, 1000) != a::probe ||
      choose_probe(f, p::observe, true, true, true, false, 1000) != a::guard) return false;
  if (decide(p::deferred, true) != a::ordinary || decide(p::deferred, true, true) != a::guard ||
      decide(p::refit, true) != a::guard) return false;
  f.prior_charge_n = 15;
  f.prior_charge_d = 2;
  f.paid = f.prior_paid = 4;
  f.binding = f.prior_binding = 4;
  f.paid_added = f.paid_removed = 1;
  if (decide(p::temporal) != a::probe || decide(p::temporal, true) == a::probe) return false;
  f.paid_added = f.paid_removed = 2;
  if (decide(p::temporal) != a::ordinary) return false;
  f.paid_added = f.paid_removed = 0;
  f.binding_added = f.binding_removed = 2;
  if (decide(p::temporal) != a::ordinary) return false;
  f.binding_added = f.binding_removed = 0;
  f.prior_repair_work = 251;
  if (decide(p::temporal) != a::ordinary) return false;
  f.prior_repair_work = 250;
  if (decide(p::temporal) != a::probe) return false;
  f.prior_charge_n = 62;
  f.prior_charge_d = 8;
  f.stale = 1;
  if (decide(p::temporal) != a::refit) return false;
  f.prior_repairs = 1;
  if (decide(p::temporal) != a::ordinary) return false;
  f.full = true;
  if (decide(p::temporal) != a::guard || decide(p::deferred) != a::guard) return false;
  f.point_age = 2;
  if (decide(p::temporal) != a::ordinary) return false;
  f.full = false;
  f.near = false;
  f.restored = true;
  return decide(p::temporal) == a::guard && decide(p::deferred) == a::ordinary;
}

static_assert(schedule());
static_assert(!near_ceiling(1, 0, 0, 0));
static_assert(!near_ceiling(9, 69, 8, 0));
static_assert(near_ceiling(9, 69, 8, 1));
static_assert(near_ceiling(9, 72, 8, 0));
static_assert(!near_ceiling(9, 72, 8, 1));
static_assert(!near_ceiling(UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX));
static_assert(!stable_support(UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX));
} // namespace

int main() {
  temporal_report trace{};
  temporal_frame f{};
  for (uint64_t i = 0; i < 80; ++i) {
    f.pass = i;
    f.work = 100 * i;
    f.action = i ? a::guard : a::probe;
    trace.append(f);
  }
  if (trace.count != 68 || trace.dropped != 12 || trace.frames[0].action != a::probe ||
      trace.frames[67].work != 6700 || trace.frames[0].prior_repair_work) return 1;
  puts("temporal scheduling checks passed");
  return 0;
}
