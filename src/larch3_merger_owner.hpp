#pragma once

#include <ogi_phylo/larch3_workspace.hpp>
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
#include <ogi_phylo/native_enrichment_feedback.hpp>
#endif

namespace ogi_phylo::larch3::merger_detail {
inline resident_merge_budget observe(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
struct operation_timer {
  uint64_t& elapsed;
  uint64_t start{clock_ns()};
  ~operation_timer() { elapsed = clock_ns() - start; }
};

} // namespace ogi_phylo::larch3::merger_detail

namespace ogi_phylo::larch3 {
struct workspace::merger_owner {
  memory_budget* memory{};
  // Owned provenance for reference-preserving snapshots and enrichment.
  // Ordinary scientific publication retains its metadata projection contract.
  buffer<uint8_t> original_reference_id,original_reference_sequence;
  merge_dag native{};
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  memory_budget checkpoint_control;
  native_enrichment_checkpoint_session checkpoint;
#endif
  char name[64]{};
  merger_phase phase{merger_phase::ready};
  errc problem{errc::none};
  uint64_t problem_offset{};
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  automatic_run_state automatic{};
  random_run_state random{};
#endif
  explicit merger_owner(memory_budget& budget,uint64_t checkpoint_control_bytes) noexcept : memory{&budget},
    original_reference_id{budget},original_reference_sequence{budget}
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
    ,checkpoint_control{checkpoint_control_bytes}
#endif
    { (void)checkpoint_control_bytes; }
};
} // namespace ogi_phylo::larch3
