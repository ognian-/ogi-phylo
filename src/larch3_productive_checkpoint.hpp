#pragma once
#include <ogi_phylo/graph.hpp>

namespace ogi_phylo::larch3::detail {
enum class productive_checkpoint_kind : uint8_t {baseline,endpoint,incumbent};
struct productive_checkpoint {
  productive_checkpoint_kind kind{};uint64_t stage{},sample_id{},total{},actual_ua{};
};
// Joined read-only lease of an already whole-verified producer TREE, after all
// native workers drain. The consumer may clone into separately owned storage;
// it must not retain the graph/view or mutate/reenter the workspace/merger.
// Additional held provider LIMITs join the producer's aggregate reservation.
// False stops this producer attempt; its actual merge prefix remains retained.
struct productive_checkpoint_sink {
  bool (*accept)(void*,const graph&,const productive_checkpoint&,error&) noexcept{};
  void* context{};uint64_t reserved_bytes{};
};
} // namespace ogi_phylo::larch3::detail
