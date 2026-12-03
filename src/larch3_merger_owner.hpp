#pragma once

#include <larch3/larch3_workspace.hpp>
#if !defined(LARCH3_PUBLIC_RELEASE)
#include <larch3/native_enrichment_feedback.hpp>
#endif

namespace matsen::larch3::merger_detail {
inline resident_merge_budget observe(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
struct operation_timer {
  uint64_t& elapsed;
  uint64_t start{clock_ns()};
  ~operation_timer() { elapsed = clock_ns() - start; }
};

} // namespace matsen::larch3::merger_detail

namespace matsen::larch3 {
struct workspace::merger_owner {
  memory_budget* memory{};
  // Owned provenance for reference-preserving snapshots and enrichment.
  // Ordinary scientific publication retains its metadata projection contract.
  buffer<uint8_t> original_reference_id,original_reference_sequence;
  merge_dag native{};
#if !defined(LARCH3_PUBLIC_RELEASE)
  memory_budget checkpoint_control;
  native_enrichment_checkpoint_session checkpoint;
#endif
  char name[64]{};
  merger_phase phase{merger_phase::ready};
  errc problem{errc::none};
  uint64_t problem_offset{};
#if !defined(LARCH3_PUBLIC_RELEASE)
  automatic_run_state automatic{};
  random_run_state random{};
#endif
  explicit merger_owner(memory_budget& budget,uint64_t checkpoint_control_bytes) noexcept : memory{&budget},
    original_reference_id{budget},original_reference_sequence{budget}
#if !defined(LARCH3_PUBLIC_RELEASE)
    ,checkpoint_control{checkpoint_control_bytes}
#endif
    { (void)checkpoint_control_bytes; }
};
} // namespace matsen::larch3
