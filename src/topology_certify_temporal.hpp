#pragma once

#include "topology_certify_temporal_features.hpp"

namespace matsen::larch3::topology_receipt_detail {

enum class probe_policy : uint8_t { off, refit, deferred, temporal, observe, harvest };
enum class probe_action : uint8_t { ordinary, guard, refit, probe, stop, same, frozen };

// Keep half the unreserved work for pricing only if another round
// at the last measured cost could actually start. Otherwise avoid two
// consecutive attempts that each fall short of finishing the root.
constexpr uint64_t integral_root_allowance(uint64_t left, uint64_t reserve,
                                           uint64_t previous_round) noexcept {
  if (left <= reserve) return 0;
  const auto room = left - reserve;
  const auto amount = previous_round > room ? room : room / 2;
  return amount > 32'000'000'000ULL ? 32'000'000'000ULL : amount;
}

constexpr const char* probe_name(probe_policy p) noexcept {
  return p == probe_policy::refit ? "refit" : p == probe_policy::deferred ? "deferred" :
         p == probe_policy::harvest ? "harvest" :
         p == probe_policy::temporal ? "temporal" : p == probe_policy::observe ? "observe" : "off";
}

constexpr const char* probe_action_name(probe_action a) noexcept {
  return a == probe_action::guard ? "guard" : a == probe_action::refit ? "refit" :
         a == probe_action::same ? "same" : a == probe_action::frozen ? "frozen" :
         a == probe_action::probe ? "probe" : a == probe_action::stop ? "stop" : "ordinary";
}

// Each record is frozen before spending work on its action. The next
// record at the same pass can describe a completed extra fit.
struct temporal_frame : temporal_sample {
  uint64_t pass{}, work{}, lower{}, bonus{}, stale{};
  bool full{}, near{}, restored{};
  probe_action action{};
};

struct temporal_report {
  probe_policy policy{};
  uint64_t count{}, dropped{}, feature_work{}, action_work{}, action_lower{}, refit_work{};
  temporal_frame frames[68]{};

  void append(const temporal_frame& f) noexcept {
    if (count < sizeof(frames) / sizeof(*frames)) frames[count++] = f;
    else ++dropped;
  }
};

constexpr bool near_ceiling(uint64_t lower, uint64_t n, uint64_t d, uint64_t bonus) noexcept {
  const auto ceiling = __uint128_t(lower) * d;
  const auto charge = __uint128_t(n) + bonus;
  return d && charge <= ceiling && ceiling - charge <= d / 4;
}

// Compare the symmetric difference to the mean support. For example,
// replacing one of four paid rows changes two of eight memberships.
constexpr bool stable_support(uint64_t now, uint64_t prior, uint64_t added, uint64_t removed) noexcept {
  return (__uint128_t(added) + removed) * 4 <= __uint128_t(now) + prior;
}

// A frozen scheduling hypothesis, independent of the dataset and upper
// witness. Pressure near the current ceiling is most useful when prices
// move on a persistent support. At a static face, try cheaper fractional
// pricing. Avoid spending new leases on a rapidly changing cold fit.
constexpr probe_action choose_probe(const temporal_frame& f, probe_policy policy,
                                    bool guards, bool integer, bool attempted,
                                    bool activated, uint64_t room) noexcept {
  using a = probe_action;
  const bool trigger = f.near && !attempted;
  if (policy == probe_policy::harvest) return trigger ? a::probe : a::guard;
  if (policy == probe_policy::observe || policy == probe_policy::off)
    return trigger && integer ? a::probe : guards ? a::guard : a::ordinary;
  if (policy == probe_policy::refit) return trigger ? a::refit : a::guard;
  if (policy == probe_policy::deferred)
    return f.full || activated ? a::guard : trigger ? a::probe : a::ordinary;
  const bool paired = f.charge_d && f.prior_charge_d;
  const bool steady = paired &&
      stable_support(f.paid, f.prior_paid, f.paid_added, f.paid_removed) &&
      stable_support(f.binding, f.prior_binding, f.binding_added, f.binding_removed);
  const bool moving = paired && __uint128_t(f.charge_n) * f.prior_charge_d >
                               __uint128_t(f.prior_charge_n) * f.charge_d;
  if (f.full) return f.point_age < 2 || moving ? a::guard : a::ordinary;
  const bool expensive = f.prior_repair_work > room / 4 ||
                         (f.prior_repairs && !f.prior_point_age && !moving);
  if (trigger && steady) {
    if (moving && !expensive) return a::probe;
    if (f.stale && !expensive) return a::refit;
  }
  if (expensive && !f.restored) return a::ordinary;
  if (f.restored || (activated && (moving || f.prior_point_age)))
    return a::guard;
  return a::ordinary;
}

} // namespace matsen::larch3::topology_receipt_detail
