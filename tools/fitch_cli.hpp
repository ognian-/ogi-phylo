#pragma once

#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/input.hpp>

struct fitch_run_options {
  uint32_t workers{1};
  uint64_t job_bytes{uint64_t{128} << 20};
  ogi_phylo::fitch_options algorithm{};
  const char* save_prefix{};
};
int run_fitch(char* const* paths, int count, const char* format, const char* reference,
              const ogi_phylo::load_options&, const ogi_phylo::input_limits&,
              ogi_phylo::memory_budget&, const fitch_run_options&, bool dump);
