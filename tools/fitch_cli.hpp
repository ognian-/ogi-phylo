#pragma once

#include <larch3/fitch.hpp>
#include <larch3/input.hpp>

struct fitch_run_options {
  uint32_t workers{1};
  uint64_t job_bytes{uint64_t{128} << 20};
  matsen::fitch_options algorithm{};
  const char* save_prefix{};
};
int run_fitch(char* const* paths, int count, const char* format, const char* reference,
              const matsen::load_options&, const matsen::input_limits&,
              matsen::memory_budget&, const fitch_run_options&, bool dump);
