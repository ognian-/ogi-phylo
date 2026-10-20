#pragma once

#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>

namespace ogi_phylo::larch3 {

// Application owners are independent of the command source/refinement graph.
// A handle never extends borrowed graph-view lifetimes and is workspace-local.
struct object_handle { uint32_t slot{__UINT32_MAX__}; uint64_t generation{}; };
struct object_stats {
  object_handle handle{};
  uint64_t nodes{}, edges{}, mutations{}, owned_bytes{}, load_number{};
};
struct workspace_options {
  storage_backend storage{storage_backend::chain};
  uint32_t workers{1};
  input_limits input{};
  uint64_t max_nodes{100000000}, max_edges{400000000};
};
class workspace {
  struct entry { char name[64]{}; graph* value{}; uint64_t generation{1}, load_number{}; };
  memory_budget* memory_{};
  workspace_options options_{};
  entry objects_[16]{};
  uint64_t loads_{}, inspections_{};
 public:
  explicit workspace(memory_budget&, workspace_options = {}) noexcept;
  workspace(const workspace&) = delete;
  workspace& operator=(const workspace&) = delete;
  ~workspace();
  bool load(const char* name, const char* path, object_handle&, error&) noexcept;
  bool lookup(const char* name, object_handle&, error&) const noexcept;
  bool inspect(object_handle, object_stats&, error&) noexcept;
  // Retires every owner and invalidates all issued handles. No script unload
  // command or replacement semantics are implied by this cleanup operation.
  void clear() noexcept;
  uint64_t load_count() const noexcept { return loads_; }
  uint64_t inspection_count() const noexcept { return inspections_; }
  uint64_t object_count() const noexcept;
  uint64_t owned_bytes() const noexcept { return memory_->current(); }
};

enum class parse_status : uint8_t { ready, need_input, invalid };
struct frontend_options {
  uint64_t max_source_bytes{uint64_t{1} << 20};
  uint64_t memory_bytes{uint64_t{16} << 20};
  uint32_t max_commands{256};
};
struct frontend_metrics {
  uint64_t source_bytes{}, regions{}, rule_runs{}, live_bytes{}, peak_bytes{};
  uint64_t reused_regions{}, invalidated_regions{};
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
  bool dispatch(workspace&, FILE* output, dispatch_result&, error&) noexcept;
  frontend_metrics metrics() const noexcept;
};

// Stream is borrowed. Interactive mode prints prompts; script mode stops at
// the first error. EOF succeeds only with no unfinished submission. Both use
// exactly the same frontend and typed-command dispatcher.
bool run_stream(FILE* input, FILE* output, FILE* diagnostics, bool interactive,
                workspace&, command_frontend&, uint32_t workers, error&) noexcept;

}  // namespace ogi_phylo::larch3
