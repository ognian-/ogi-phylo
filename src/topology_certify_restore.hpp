#pragma once

#include "topology_certify_campaign.hpp"
#include "topology_certify_discovery_state.hpp"

namespace matsen::larch3::topology_receipt_detail {

// A load can run out of work and still leave a usable cold search. Isolate
// its stop reason, but debit the parent even on rejection or cancellation.
struct restore_budget {
  topology_bound_meter meter{};
  uint64_t started{};

  bool start(uint64_t percent, topology_bound_meter& work, campaign_report& report, error& err) noexcept {
    if (percent > 100)
      return fail(err, errc::malformed, 0, "invalid discovery restore percentage");
    if (!work.take(0)) return false;
    const uint64_t left = work.limit - work.used;
    meter.limit = percent ? uint64_t(__uint128_t{left} * percent / 100) : left / 3;
    meter.deadline_ns = work.deadline_ns;
    meter.cancellation = work.cancellation;
    report.restore_percent = percent;
    report.restore_remaining = left;
    report.restore_limit = meter.limit;
    started = clock_ns();
    return true;
  }

  bool settle(topology_bound_meter& work, campaign_report& report) const noexcept {
    const auto now = clock_ns();
    report.restore_ns = started && now >= started ? now - started : 0;
    report.restore_work = meter.used;
    report.restore_limited = meter.stop == topology_bound_stop::work_limit;
    work.used += meter.used;
    return work.take(0);
  }
};

// Called only after replay of the entire checkpoint against the verified
// proof. Keep ordinals stable even for rows absent from the first simplex.
// Proof-only runs bypass the loader altogether.
inline bool select_restore(discovery_state& state, restore_policy mode, campaign_report& report,
                           memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (mode == restore_policy::rows || mode == restore_policy::basis) {
    state.progress = {};
    state.retained = false;
    state.history = spread_bank{memory};
    state.points = counter_points{memory};
    state.branch = buffer<uint8_t>{memory, true};
    state.keep.clear();
    if (mode == restore_policy::rows) {
      state.rows.selection.clear();
      state.binding.clear();
      state.packing = hybrid_packing{memory};
    } else if (!state.rows.selection.empty() || !state.binding.empty()) {
      // Start empty. prepare_active protects every paid row and binding
      // key and closes cut dependencies before any fit. With no valid
      // support, leave the mask unsized so expand_keep admits all rows.
      const auto n = state.bank.rows.size();
      if (!work.take(n) || !state.keep.resize(n, err)) return false;
      for (auto& v : state.keep) v = 0;
    }
  }
  report.restore_bank = state.bank.rows.size();
  report.restore_selection = state.rows.selection.size();
  report.restore_keys = state.binding.size();
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
