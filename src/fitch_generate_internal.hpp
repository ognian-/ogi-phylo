#pragma once

#include <ogi_phylo/fitch.hpp>

namespace ogi_phylo::fitch_generate_detail {
struct transition {
  uint64_t edge{};
  int32_t position{};
  uint8_t parent{}, child{};
};
struct lane_storage {
  buffer<uint64_t> edge_counts{};
  buffer<transition> journal{};
};
struct prepared {
  memory_budget& memory;
  const graph* source{};
  load_options output_options{};
  fitch_options algorithm{};
  bool fixed_boundary{}, ready{};
  size_t lane_count{};
  uint64_t leaves{}, width{}, tiles{}, source_score{}, source_ua_score{};
  buffer<int32_t> sites;
  buffer<uint64_t> edge_counts; // Coordinator SUM/then scatter cursors, prepared before task admission.
  uint64_t first_tiles[64]{}, tile_counts[64]{}, source_scores[64]{}, source_ua_scores[64]{};
  lane_storage lanes[64]{};
  explicit prepared(memory_budget& budget) noexcept : memory{budget}, sites{budget,true}, edge_counts{budget,true} {}
  void bind(const tree_fitch&) noexcept;
  void release() noexcept;
};
bool prepare(const tree_fitch&, const load_options&, const fitch_options&, size_t lane_count,
             prepared&, fitch_metrics&, error&) noexcept;
bool run_lane(prepared&, size_t index, fitch_generate_lane&, ogi::stop_token) noexcept;
// Checks actual global cap before output init; retires generation scratch
// before finalization. Executor aggregates other lane work once.
bool materialize(prepared&, const fitch_generate_lane*, size_t count, graph&,
                 fitch_metrics&, error&, ogi::stop_token = {}) noexcept;
} // namespace ogi_phylo::fitch_generate_detail

namespace ogi_phylo {
struct working_fitch_job;
namespace working_fitch_detail {
// Projection/init only, leaves RUNNING. Borrowed source survives generation
// and subsequent exact verification; neither phase publishes success early.
bool prepare_source(working_fitch_job&, tree_fitch&) noexcept;
}
}
