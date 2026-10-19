#pragma once

#include <ogi_phylo/scored_spr.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>

// Shared tool-side reports; these do not change the one-round/session grammar.
void report_scored_candidate(FILE*, const ogi_phylo::scored_spr_job&, const char* outer);
void report_fitch_result(FILE*, const char*, const ogi_phylo::fitch_metrics&,
                          const ogi_phylo::fitch_validation_metrics&);

struct scored_spr_run_options {
  bool session{false};
  uint64_t rounds{3}, merge_bytes{uint64_t{512} << 20};
  uint32_t workers{1};
  uint64_t candidates{4}, job_bytes{uint64_t{128} << 20};
  uint64_t seed{1979}, max_attempts{64};
  ogi_phylo::fitch_options algorithm{};
  const char* save_prefix{};
};
int run_scored_spr(const char* path, const char* format, const char* reference,
                   const ogi_phylo::load_options&, const ogi_phylo::input_limits&,
                   ogi_phylo::memory_budget&, const scored_spr_run_options&, bool dump);
