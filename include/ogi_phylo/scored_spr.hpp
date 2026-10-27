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
  // Already-keyed initial RNG state; CLI uses scored_spr_seed(campaign_seed,id).
  uint64_t seed{1979}, max_attempts{64};
  // Optional exact prescribed pairs for callers/tests. Nonnull requires
  // 1..max_attempts pairs; RNG state stays unchanged. Null means keyed random.
  const scored_spr_pair* prescribed{};
  size_t prescribed_count{};
  // Random optimization also materializes binary-sibling regrafts, even when
  // topology is unchanged. Each accepted proposal still gets a fresh snapshot,
  // Fitch assignment and verification. Default scoring rejects these no-ops.
  bool allow_binary_sibling_regraft{};
};
struct scored_spr_metrics {
  uint64_t initial_state{}, final_state{}, attempted{}, rejected{}, accepted{};
  spr_result move{};
  // Working pool geometry is acquired history, including its RELEASED arena;
  // it must not be described as simultaneously retained after this call.
  // Existing SPR metrics need successful initialization to publish complete
  // geometry; failed-init budget live/peaks still report actual charges.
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

// Keyed seed: x = seed + 0x9e3779b97f4a7c15*(id+1), then SplitMix64's
// xor30/*0xbf58476d1ce4e5b9, xor27/*0x94d049bb133111eb, xor31, all modulo2^64.
// Independent of execution order. Pair draws match one-step SPR xorshift64* over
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
