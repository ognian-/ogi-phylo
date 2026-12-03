#pragma once

#include <larch3/graph.hpp>
#include <larch3/input.hpp>

struct spr_run_options {
  uint64_t moves{}, seed{1979}, attempts{1000}, snapshot_every{}, validate_every{};
  bool merge{};
  const char* move_log{};
  const char* save_prefix{};
};
int run_spr(const char* path, const char* format, const char* reference,
            const matsen::load_options&, const matsen::input_limits&,
            matsen::memory_budget&, const spr_run_options&, bool dump);
