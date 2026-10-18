#pragma once

#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/spr.hpp>

namespace ogi_phylo {

struct scored_spr_pair { uint64_t src{}, dst{}; };
struct scored_spr_proposal {
  uint64_t attempt{}, state_before{}, state_after{}, src{}, dst{};
  errc code{errc::none};
  uint64_t offset{};
  bool accepted{};
};
enum class scored_spr_status { pending, running, scored, exhausted, failed, cancelled };
struct scored_spr_options {
  // Working owner and independently owned pre-Fitch snapshot share this PRIVATE
  // budget. The working owner dies after snapshot verification, before Fitch.
  load_options snapshot{};
  // Different from snapshot/source/controller/other-job budgets.
  load_options output{};
  fitch_options algorithm{};
  uint64_t seed{1979}, max_attempts{64};
  // Optional exact prescribed pairs for callers/tests. Nonnull requires
  // 1..max_attempts pairs; RNG state stays unchanged. Null means keyed random.
  const scored_spr_pair* prescribed{};
  size_t prescribed_count{};
};
struct scored_spr_metrics {
  uint64_t initial_state{}, final_state{}, attempted{}, rejected{}, accepted{};
  spr_result move{};
  // Working pool geometry is acquired history, including its RELEASED arena;
  // it must not be described as simultaneously retained after this call.
  spr_metrics working{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  uint64_t initialize_ns{}, proposal_ns{}, snapshot_ns{}, snapshot_verify_ns{};
  uint64_t snapshot_semantics_ns{}, fitch_prepare_ns{}, total_ns{};
};
struct scored_spr_job {
  uint64_t id{};
  const graph* incumbent{};
  graph* snapshot{};
  graph* output{};
  scored_spr_options options{};
  // Caller-owned, disjoint stable span, capacity >= effective attempt bound.
  // Allocate/charge before publication; workers write records, never its budget.
  scored_spr_proposal* proposals{};
  size_t proposal_capacity{};
  scored_spr_metrics metrics{};
  error problem{};
  scored_spr_status status{scored_spr_status::pending};
};

// SplitMix64 keyed seed derivation is specified by implementation/docs, independent
// of execution order. Pair draws match existing one-step SPR xorshift64* over
// initial runtime IDs, including zero-state normalization and rejected draws.
uint64_t scored_spr_seed(uint64_t campaign_seed, uint64_t logical_id) noexcept;
// Fresh snapshot/output and private budgets. Preserves source and all leaves.
// True means SCORED or explicitly EXHAUSTED; only invalid_graph apply errors are
// proposal rejections. Other failures invalidate selection. Partial outputs are
// destroy-only. Stop is observed between synchronous phases, never mid-kernel.
bool score_spr_candidate(scored_spr_job&, error&, ogi::stop_token = {}) noexcept;

using scored_spr_batch_options = fitch_batch_options;
struct scored_spr_batch_metrics : fitch_batch_metrics {
  // succeeded == scored + exhausted; exhaustion is a logged no-candidate result.
  uint64_t scored{}, exhausted{};
};
// Unique logical IDs, common frozen incumbent, disjoint spans/graphs/private
// budgets. All tasks drain before roots die. Any real failure/cancellation blocks
// round selection; successful siblings remain owned. Actual live vs conservative
// summed peaks and acquired geometry retain the existing batch metric meanings.
bool scored_spr_batch(scored_spr_job*, size_t, const scored_spr_batch_options&,
                      scored_spr_batch_metrics&, error&) noexcept;
struct scored_spr_selection {
  bool improved{};
  uint64_t id{}, slot{}, score{};
};
// No pending/failed/cancelled job may be silently dropped. Exhausted is explicit.
// Keep incumbent on equal score; improved ties choose lowest logical ID.
bool select_scored_spr(const scored_spr_job*, size_t, uint64_t incumbent_score,
                       scored_spr_selection&, error&) noexcept;

}  // namespace ogi_phylo
