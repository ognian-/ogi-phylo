#pragma once

#include <ogi_phylo/rs_spr.hpp>

namespace ogi_phylo {

enum class rs_spr_descent_session_phase : uint8_t { unavailable,paused,complete,stopped,finished };
struct rs_spr_descent_session_metrics {
  rs_spr_descent_session_phase phase{rs_spr_descent_session_phase::unavailable};
  // All work/cell counters accumulate actual inner prefixes. Initial seed
  // totals and current retained totals stay distinct. last_sweep is the last
  // admitted inner observation, including an incomplete or failed prefix.
  rs_spr_descent_metrics descent{};
  rs_spr_session_metrics active{}; // Zero unless active_sweep is true.
  uint64_t advances{},completed_batches{};
  bool active_sweep{};
};
struct rs_spr_descent_persistence_metrics {
  rs_spr_descent_session_metrics session{};
  rs_spr_descent_limits search_limits{}; // Frozen; cancellation is empty.
  // One persistence cap covers envelope and active frame work. It never
  // replenishes the saved search allowance. Retained verification is a subset
  // of storage.work, separately observed from prefix reconstruction.
  rs_spr_persistence_metrics storage{};
  uint64_t retained_verification_work{},primary_limit_bytes{},alternate_limit_bytes{};
};

// Serial repeated full-pattern SPR. Complete cut batches are soft yields;
// promotion requires a complete sweep and fresh whole TOTAL/UA verification.
// A provisional rank never replaces the last verified carrier. The old
// one-call descent and single-neighborhood session retain their contracts.
class rs_spr_descent_session {
  struct state;
  state* state_{};
  memory_budget* memory_{};
  bool advance_impl(uint64_t,rs_spr_descent_session_metrics&,error&,ogi::stop_token,
      rs_spr_execution_detail::context*) noexcept;
 public:
  rs_spr_descent_session() noexcept=default;
  ~rs_spr_descent_session();
  rs_spr_descent_session(const rs_spr_descent_session&)=delete;
  rs_spr_descent_session& operator=(const rs_spr_descent_session&)=delete;
  // PRIMARY.memory is required. PRIMARY, ALTERNATE and QUERY are distinct
  // persistent budgets, separate from source/observation owners. Output
  // budgets and original observations outlive all backed result aliases;
  // QUERY need only outlive this controller. No concurrent budget reuse.
  // Only the output budget pointer and storage/hash/node/edge numeric options
  // persist. Nonempty root_boundary is rejected. No load_options reference,
  // executor, row, meter, error or cancellation borrow survives a call.
  // Requires reuse_inside and batch1..64. Begin resets report; before a verified
  // seed, failure leaves this owner empty. Reset is required before replacement.
  bool begin(const rs_fold&,const load_options& primary,memory_budget& alternate,
      memory_budget& query,rs_spr_descent_limits,rs_spr_descent_session_metrics&,error&) noexcept;
  // Complete at most max_batches positive cut batches across sweeps. A final
  // batch also performs checked sweep finish/promotion before yielding. Both
  // topology-dependent caches retire before the next sweep prepares. If the
  // quota is spent, a verified promotion may pause with active_sweep=false.
  // Controller work is1 initial admission +1 per attempted sweep, plus every
  // actual inner delta under ONE frozen cap. No yield/restore/promotion refuel.
  // Zero/inspect are pure in all initialized phases; positive advance on
  // complete observes, on stopped/finished rejects without mutation. Resource/
  // cancel after seed verification returns true/stopped with a copied cause;
  // scientific invalidity returns false/terminal. Tokens are call-scoped.
  bool advance(uint64_t max_batches,rs_spr_descent_session_metrics&,error&,ogi::stop_token={}) noexcept;
  // Execution is call-scoped; the same owned inner sweep, cumulative cap and
  // fresh promotion protocol serve serial and parallel advances. Passive
  // zero/complete observations accept an unprepared executor at any valid
  // lane count; >1 positive work requires its prepared lane capacity.
  bool advance_parallel(uint64_t max_batches,sampling_executor&,rs_spr_execution_limits,
      rs_spr_descent_session_metrics&,rs_spr_execution_metrics&,error&,ogi::stop_token={}) noexcept;
  bool inspect(rs_spr_descent_session_metrics&,error&) const noexcept;
  // Share the last verified carrier into an empty destination, then consume
  // this controller. Complete means plateau/noeligible; early, sweep-limit,
  // resource and cancellation results remain retained_incomplete. Initial
  // and promoted carriers have fresh whole verification; restore freshly
  // verifies reconstructed current before granting a usable controller.
  // Pre-admission errors hold report/output/state; admitted failure is terminal.
  bool finish(rs_fold&,rs_spr_descent_session_metrics&,error&,ogi::stop_token={}) noexcept;
  // New descent envelope, distinct from single-sweep version1. Save only a
  // paused completed-positive-batch boundary, including between sweeps. It
  // stores exact observation identity, actual current topology/outer progress
  // and optional active cache/cursor/rank. Publication uses an owned temporary;
  // checkpoint is observational even on failure, with no fsync guarantee.
  bool checkpoint(const char*,memory_budget& io,rs_spr_persistence_limits,
      rs_spr_descent_persistence_metrics&,error&) const noexcept;
  // BASIS supplies exact original names/reference/classes/weights/masks/site
  // mapping; its topology need not be current. Stage current and optional
  // active state, verify current totals, retire mapped borrows, then publish.
  // The persisted history is trusted computation after integrity/shape checks,
  // not a checksum proof of optimality. No prefix replay or cache readmission.
  // QUERY/PRIMARY/ALTERNATE LIMITs equal saved values. Separate persistence
  // work includes reconstruction and current verification. Failure holds an
  // empty owner; the unchanged regular input and IO live for this call only.
  // Saved source-backed role0 reconstructs into ALTERNATE (actual role2), so
  // the next winner still targets PRIMARY. Saved roles1/2 keep their budget.
  // Physical placement can change0->2 while retained_is_seed/improvements and
  // all logical work/history stay held; no allocation/RSS equivalence is implied.
  bool restore(const rs_fold& observation_basis,const char*,const load_options& primary,
      memory_budget& alternate,memory_budget& query,memory_budget& io,
      rs_spr_persistence_limits,rs_spr_descent_persistence_metrics&,error&) noexcept;
  void reset() noexcept;
};

} // namespace ogi_phylo
