#pragma once
#include <ogi_phylo/rs_context.hpp>

namespace ogi_phylo {
// Explicit finite enumeration and diversity ceilings. A capped prefix yields
// best-within-prefix displays, never an optimality claim for the full grammar.
struct rs_local_optimal_pool_limits {
  uint64_t max_words_per_port{4096},retain_per_port{16},max_displays{1000000};
};
struct rs_local_optimal_pool_metrics {
  uint64_t work{},enumeration_work{},key_work{},score_work{},copy_bytes{};
  uint64_t ports{},complete_ports{},capped_ports{},words_enumerated{},displays_scored{};
  uint64_t retained_displays{},duplicates{},diversity_capped_ports{},classes{},response_rows{};
  bool completed{},all_ports_optimal{},cancelled{};
};
} // namespace ogi_phylo
