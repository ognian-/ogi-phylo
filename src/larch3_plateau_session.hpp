#pragma once

#include <larch3/larch3_plateau.hpp>

namespace matsen::larch3 {

// Production search can invest part of its reconnection allowance before
// enrichment. The remaining calls and work stay with the outer controller.
struct plateau_handoff {
  uint64_t allowance{}, work{}, opening{}, proposed{}, checked{}, evaluated{};
  uint64_t leader_total{},leader_ua{},leader_passes{},leader_drift{},leader_escapes{};
  uint64_t leader_stalls{},scout_stalls{},flat_waves{},donors{};
  bool attempted{},capped{},strict{},leader_saved{};
#ifdef LARCH3_RESEARCH_CONTROLS
  bool founders{};
  uint64_t scout_donors{}, tied_donors{}, stalled_donors{};
#endif
  // Optional cold profile. Zero preserves the ordinary clock policy.
  uint64_t leader_pulses{}, scout_waves{}, leader_seconds{};
};

// Only the two jobs in the current paid probe. Never substitute chart
// improvements or previously cached jobs for this position's own progress.
struct plateau_probe {
  uint64_t count{}, values[5][2]{};
};

// best is an independently checked TREE, possibly better than an unsettled
// Source. Only exact permits interpreting total and ua as the Source optimum
// attained by witness.pb. Pending generations have no numerical authority.
struct plateau_snapshot {
  plateau_outcome best{};
  uint64_t generation{},total{},ua{},nodes{},edges{},chart_work{},combinations{},states{};
  uint64_t jobs{},rounds{},producer_work{},publication_work{},membership_work{};
  uint64_t trace_work{},trace_retained{},reserved_bytes{};
  // Local price after a requested cursor slice. No chart or proof authority.
  uint64_t cursor_total{};
  plateau_probe probe{};
  bool exact{},pending{},accepted{},exhausted{};
};

// Optional reductions of the existing lifetime bounds. The menu slice quota
// controls where to yield, with the next unpaid producer kept across calls.
struct plateau_session_limits {
  uint64_t chart_work{300'000'000'000},combinations{1'000'000},states{1'000'000};
  uint64_t repair_slices{512},jobs_per_slice{__UINT64_MAX__};
  // Place the path producer after this many other jobs per menu.
  // UINT64_MAX preserves the original schedule. Omission never qualifies
  // a complete plateau on the original menu.
  uint64_t paths_after{__UINT64_MAX__};
  bool omit_paths{};
  bool adaptive_paths{};
  bool online_regions{};
  uint64_t path_step{};
  // Zero producer_work preserves the unpartitioned controller.
  uint64_t producer_work{}, publication_work{}, membership_work{}, trace_work{};
};

// One writer, one fixed workspace and deadline. Slices borrow their inputs for
// the call. Keep all output directories immutable while history is in use.
// Every successful barrier writes a fresh directory, with RESULT.json last.
// The controller commits only exact snapshots to its durable manifest.
class plateau_session {
  struct state;
  state* state_{};
  memory_budget control_{4ULL<<20};
 public:
  plateau_session() noexcept=default;
  ~plateau_session();
  plateau_session(const plateau_session&)=delete;
  plateau_session& operator=(const plateau_session&)=delete;

  // Bootstrap from a native TREE or DAG. Initial donors are checked additive
  // offers. The deadline is absolute CLOCK_MONOTONIC time in nanoseconds.
  bool open(const plateau_options& config,uint64_t absolute_deadline_ns,error&,
            plateau_session_limits limits={}) noexcept;
  // Whole rooted named topology membership only. The caller verifies the
  // restored literal score and actual UA independently of internal labels.
  bool verify_member(const char* restored_witness,error&) noexcept;
  // Hold a checked physical tree as a producer basis independent of the
  // chart minimum. Up to two positions take turns at slice boundaries.
  bool pin_cursor(const char* path,uint64_t total,uint64_t ua,uint64_t& work,error&) noexcept;
  // Only for a metered session between jobs. Never erase a paid debit.
  bool producer_limit(uint64_t,error&) noexcept;
  bool checkpoint(const char* new_dir,plateau_snapshot&,error&) noexcept;
  bool advance_slice(const plateau_options&,plateau_snapshot&,error&,
                     size_t position=SIZE_MAX) noexcept;
  // One scheduled slice after terminal chart exhaustion. Check an indexed
  // repair on the retained literal without reopening or changing the Source.
  bool repair_literal(const plateau_options&,plateau_snapshot&,error&) noexcept;
  bool admit(const char* verified_tree_or_dag,const char* new_dir,plateau_snapshot&,error&) noexcept;
  // This optional earlier absolute deadline applies only to repairing the new
  // generation. A soft yield preserves the cursor for the next search slice.
  bool admit(const char* verified_tree_or_dag,const char* new_dir,plateau_snapshot&,error&,
             uint64_t repair_deadline_ns) noexcept;
  // Conservative quiescent reservation for scheduling independent proof work.
  uint64_t reserved_bytes() const noexcept;
  void close() noexcept;
};

} // namespace matsen::larch3
