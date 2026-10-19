#pragma once

#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>

struct sampling_run_options {
  uint64_t count{1}, seed{1979}, start{}, waves{1};
  uint32_t workers{1}, export_workers{1};
  uint64_t job_bytes{uint64_t{128} << 20};
  const char* save_prefix{};
  const char* view_save_prefix{};
  const char* view_map_prefix{};
  bool session{};
  bool view{}, materialize{}, consume{};
};
int run_sampling(const char* path, const char* format, const char* reference,
                 const ogi_phylo::load_options&, const ogi_phylo::input_limits&,
                 ogi_phylo::memory_budget&, const sampling_run_options&, bool dump);
