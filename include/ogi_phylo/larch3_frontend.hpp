#pragma once

#include <ogi_phylo/base.hpp>
#include <stdio.h>

namespace ogi_phylo::larch3 {

class workspace;

enum class parse_status : uint8_t { ready, need_input, invalid, pending };
struct frontend_options {
  uint64_t max_source_bytes{uint64_t{1} << 20};
  uint64_t memory_bytes{uint64_t{16} << 20};
  uint32_t max_commands{256};
};
struct frontend_metrics {
  uint64_t source_bytes{}, regions{}, rule_runs{}, live_bytes{}, peak_bytes{};
  uint64_t reused_regions{}, invalidated_regions{};
};
struct frontend_refinement {
  parse_status status{parse_status::need_input};
  uint64_t calls{}, rounds{}, pending_regions{}, blocked_regions{};
  bool paused{};
};
struct dispatch_result {
  uint64_t committed_commands{};
  bool quit{};
};

// begin() explicitly creates a new submission, even when bytes are identical.
// append() continues an incomplete submission. refine() is effect-free and may
// be repeated. dispatch() consumes the accepted submission's commands once;
// replaying/refining it cannot repeat graph operations. A failed dispatch stays
// failed until begin(), preserving its exact committed prefix (no rollback).
class command_frontend {
  struct implementation;
  implementation* impl_{};
  memory_budget* memory_{};
  frontend_options options_{};
 public:
  explicit command_frontend(memory_budget&, frontend_options = {}) noexcept;
  command_frontend(const command_frontend&) = delete;
  command_frontend& operator=(const command_frontend&) = delete;
  ~command_frontend();
  bool begin(byte_view, error&) noexcept;
  bool append(byte_view, error&) noexcept;
  parse_status refine(uint32_t workers, error&) noexcept;
  // Run at most maximum_rounds joined rounds (positive; workers1 or4).
  // Every paused return is pending, including a final fully populated round;
  // an empty next resume settles before dispatch or source diagnostics. Calls
  // and rounds describe this invocation; region counts describe aggregate
  // current availability, not per-rule waits. Queued readers count as pending.
  // Pauses preserve cumulative graph work. begin/append retire the checkpoint;
  // refine drains it. Invalid slice parameters run no work and permit a later
  // valid resume. No workspace/file effects occur before settled dispatch.
  frontend_refinement refine_slice(uint32_t workers, uint32_t maximum_rounds,
                                   error&) noexcept;
  bool dispatch(workspace&, FILE* output, dispatch_result&, error&) noexcept;
  frontend_metrics metrics() const noexcept;
};

// Stream is borrowed. Interactive mode prints prompts; script mode stops at
// the first error. EOF succeeds only with no unfinished submission. Both use
// exactly the same frontend and typed-command dispatcher. committed_prefix is
// a diagnostic-only prior count: failures report its checked sum with this
// stream's commits, or both exact components if that sum cannot fit uint64.
// It does not preserve source bindings or change dispatch/admission behavior.
bool run_stream(FILE* input, FILE* output, FILE* diagnostics, bool interactive,
                workspace&, command_frontend&, uint32_t workers, error&,
                uint64_t committed_prefix = 0) noexcept;

}  // namespace ogi_phylo::larch3
