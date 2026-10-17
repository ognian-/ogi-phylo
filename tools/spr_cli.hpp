#pragma once

#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>

struct spr_run_options {
  uint64_t moves{}, seed{1979}, attempts{1000}, snapshot_every{}, validate_every{};
  bool merge{};
  const char* move_log{};
  const char* save_prefix{};
};
int run_spr(const char* path, const char* format, const char* reference,
            const ogi_phylo::load_options&, const ogi_phylo::input_limits&,
            ogi_phylo::memory_budget&, const spr_run_options&, bool dump);
