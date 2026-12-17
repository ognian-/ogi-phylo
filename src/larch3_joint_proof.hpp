#pragma once

#include <larch3/topology_certify.hpp>
#include "larch3_discovery.hpp"
#include <ogi/io/json_writer.hpp>
#include "topology_certify_verify.hpp"
#include "topology_certify_reprice.hpp"

namespace matsen::larch3 {
struct joint_guidance;
struct joint_guide_partition;

enum class proof_priority : uint8_t { normal, changed, shuffle, obligation, obligation_shuffle };
const char* proof_priority_name(proof_priority) noexcept;

struct proof_priority_stats {
  const char* status{"not_started"};
  uint64_t allowance{}, work{}, peak_bytes{}, previous_covers{}, current_covers{};
  uint64_t added{}, removed{}, eligible{}, count{}, nominated{}, changed_nominated{};
  uint64_t probe_cases{}, receipt_cases{};
  // Both lists use node numbers from the current frozen Source.
  uint64_t changed_nodes[32]{}, selected_nodes[32]{};
  bool selected_changed[32]{};
  topology_certify_detail::topology_obligation_priority obligation{};
};

struct joint_proof_request {
  const char* dir{};       // New private evidence directory.
  const char* source{};    // Source and witness snapshots each allow up to 512 MiB.
  const char* witness{};   // Optional. A literal on the same observation basis.
  const char* receipt{};   // Optional saved certificate for S, with optional W. Must fit in bytes.
  uint64_t work{}, verify_work{}, bytes{}; // Finite work allowances and scratch cap per phase.
  uint64_t produce_end{}, verify_end{};    // Absolute CLOCK_MONOTONIC nanoseconds.
  uint64_t guide_work{};
  topology_site_prices* prices{}; // Optional. Denominator stays zero unless a verified replay was saved.
  // Optional discovery inputs for a fresh proof. Nodes are in the frozen
  // Source's numbering. For n <= 64 a nonzero cut is a bitset of named
  // ranks, in bytewise order. Larger inputs can nominate a full mask.
  bool grammar{};
  const uint64_t* touched{};
  size_t touched_count{};
  uint64_t grammar_epoch{}, grammar_generation{}, cut{};
  const uint64_t* cut_mask{};
  size_t cut_words{}; // n/64 + 1, including the zero UA bit.
  bool prefer_literal{}; // On tied TOTAL, seed the search from W's per-site scores.
  // For a fresh grammar proof only. The previous Source provides advisory
  // priorities and is never a verifier input or an additional premise.
  proof_priority priority{proof_priority::normal};
  const char* previous_source{};
  uint64_t previous_generation{}, priority_seed{};
  uint64_t production_remaining{UINT64_MAX}; // Lifetime work available to production and guidance.
  lower_method method{lower_method::ordinary};
  bool compact{}; // Emit an independently sufficient full-domain cover when available.
  bool compact_proofs{}; // Emit only the banks needed by independent v2 endpoints.
  bool refresh{}; // Fresh W only. Stop after the distinct floor and literal checks.
  bool keep_guide{}; // On compact full proofs, rank moves using pre-omission evidence.
  joint_guide_partition* guide_cache{};
};

struct joint_proof_result {
  topology_receipt_verification replay{};
  lower_feedback feedback{};
  uint64_t production_work{}, production_peak{}, guide_work{}, guide_peak{};
  uint64_t production_ns{}, verification_ns{}, guidance_ns{};
  bool guided{};
  const char* stop{"unavailable"};
  // Discovery diagnostics only. A case is one complete pair of arm
  // prices, possibly revisiting a cut in a stronger parent scope.
  uint64_t grammar_cuts{}, grammar_cases{}, grammar_required{}, grammar_forbidden{}, grammar_excluded{};
  uint64_t grammar_work{}, grammar_receipt_cases{};
  proof_priority_stats priority{};
  uint64_t cover_credit{}, omitted_cutoffs{}, omitted_clauses{}, omitted_weights{};
  uint64_t omitted_blocks{}, omitted_structural_lower{}, omitted_weighted_lower{};
  bool compacted_banks{};
  bool refresh{}, kept_guide{};
  bool guide_cached{}, refreshed_guide{};
  uint64_t guide_cache_work{};
};

// Allocations are released before the ordinary proof producer starts.
bool select_proof_priority(const graph&, const joint_proof_request&, proof_priority_stats&, error&) noexcept;
void proof_priority_fields(ogi::io::json_writer&, const joint_proof_request&, const joint_proof_result&) noexcept;

// Invalid inputs or IO failures return false. A budget stop may leave an
// unresolved receipt. Only verified replays contribute endpoints.
bool run_joint_proof(const joint_proof_request&, joint_guidance*, joint_proof_result&, error&) noexcept;
} // namespace matsen::larch3
