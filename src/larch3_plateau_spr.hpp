#pragma once

#include <larch3/larch3_workspace.hpp>
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::plateau {
class plateau_owner;
inline constexpr size_t spr_donor_capacity=4;

struct plateau_spr_options {
  uint64_t deadline_ns{}, handoff_deadline_ns{}, worker_bytes{}, seed{2718};
  uint32_t threads{1};
  int cpus[4]{}; // Chart owner CPU, followed by the worker CPUs.
  bool pin_threads{true};
  bool deep{};
  ogi::io::byte_sink ledger{};
  const char* unadmitted_witness_path{};
  ogi::stop_token cancellation{};
  // Optional caller-owned array of spr_donor_capacity fresh output paths.
  const char* const* donor_paths{};
  const char* leader_path{}; // Enables progress-sensitive leader and scout scheduling.
#ifdef LARCH3_RESEARCH_CONTROLS
  bool founders{}; // Retain distinct neutral clades as independent repair parents.
#endif
  uint64_t leader_pulses{}, scout_waves{}, leader_seconds{};
};

struct plateau_spr_report {
  const char* reason{"spr_phase_budget"};
  uint64_t issued{}, checked{}, native_capped{}, worker_censored{}, worker_failed{};
  uint64_t completed_flat_passes{}, completed_drift{}, generations{}, latest_exact_total{}, latest_exact_ua{};
  uint64_t offers_admitted{}, neutral_retained{}, offers_refused{}, offers_deferred{}, waves{};
  uint64_t best_worker_total{},best_worker_ua{};
  bool exact{}, unadmitted_witness{}, unadmitted_published{};
  size_t donor_count{};
  uint64_t donor_work{},donor_bytes{};
  bool donor_open{};
  bool leader_saved{};
  uint64_t leader_total{},leader_ua{},leader_passes{},leader_drift{},leader_escapes{};
  uint64_t leader_stalls{},scout_stalls{},flat_waves{};
#ifdef LARCH3_RESEARCH_CONTROLS
  uint64_t scout_donors{},tied_donors{},stalled_donors{};
#endif
};

bool run_plateau_spr(workspace&, plateau_owner&, const plateau_spr_options&,
                     plateau_spr_report&, error&) noexcept;
} // namespace matsen::larch3::plateau
