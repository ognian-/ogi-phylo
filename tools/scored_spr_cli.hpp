#pragma once

#include <larch3/scored_spr.hpp>
#include <larch3/input.hpp>
#include <stdio.h>

// Shared tool-side reports; these do not change the one-round/session grammar.
void report_scored_candidate(FILE*, const matsen::scored_spr_job&, const char* outer);
void report_fitch_result(FILE*, const char*, const matsen::fitch_metrics&,
                          const matsen::fitch_validation_metrics&);

struct scored_spr_run_options {
  bool session{false};
  uint64_t rounds{3}, merge_bytes{uint64_t{512} << 20};
  uint32_t workers{1};
  uint64_t candidates{4}, job_bytes{uint64_t{128} << 20};
  uint64_t seed{1979}, max_attempts{64};
  matsen::fitch_options algorithm{};
  const char* save_prefix{};
};
int run_scored_spr(const char* path, const char* format, const char* reference,
                   const matsen::load_options&, const matsen::input_limits&,
                   matsen::memory_budget&, const scored_spr_run_options&, bool dump);
