#pragma once

#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/input.hpp>

struct anchored_run_options {
  bool session{}, collect_scored{};
  uint64_t workers{1}, jobs{4}, job_bytes{uint64_t{128} << 20};
  uint64_t merge_bytes{uint64_t{2} << 30}, seed{1979}, attempts{64}, generation{1};
  uint64_t waves{4}, job_start{};
  uint64_t min_leaves{256}, max_leaves{1024};
  uint64_t nodes[64]{}, node_count{};
  uint64_t schedule_nodes[4096]{}, schedule_node_count{};
  ogi_phylo::fitch_options algorithm{};
  const char* save_prefix{};
};
int run_anchored(const char*, const char*, const char*, const ogi_phylo::load_options&,
                 const ogi_phylo::input_limits&, ogi_phylo::memory_budget&,
                 const anchored_run_options&, bool dump);
