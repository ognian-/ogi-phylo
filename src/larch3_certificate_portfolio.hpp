#pragma once

#include <larch3/base.hpp>

namespace ogi::io {
class json_writer;
}

namespace matsen::larch3 {

struct certificate_options;
struct certificate_result;

// On failure the counters charge the stage caps because a failed
// certify_directory call returns no usable result, including no counters.
struct certificate_portfolio_stage {
  uint64_t work_limit{}, verify_limit{}, seconds{}, certify_work{}, improvement_work{}, verify_work{}, elapsed_ns{};
  uint64_t starter_limit{}, starter_time_ns{}, starter_blocks{}, starter_structure{};
  uint64_t lower{}, upper{}, starter_lower{}, pack_n{}, pack_d{};
  uint64_t start_pass{}, passes{}, first_work{}, first_lower{}, second_work{}, second_lower{}, projected_next_work{};
  uint64_t startup_work{}, snapshot_pass{}, restore_fit_work{};
  uint64_t first_pack_n{}, first_pack_d{}, second_pack_n{}, second_pack_d{}, projected_gain{};
  char proof_sha256[65]{}, prior_proof_sha256[65]{};
  const char* status{};
  bool attempted{}, verified{}, lower_available{}, upper_available{}, globally_optimal{};
  bool restored{}, checkpointed{}, skipped_state{}, charge_rising{};
};

struct certificate_portfolio_report {
  // Starters, restore policies or two routes and a conditional extra fit.
  // The last stage is the continuation from the winning directory.
  certificate_portfolio_stage stages[5]{};
  const char *recipient{}, *donor{}, *published{};
  uint64_t work_limit{}, verify_limit{}, seconds{};
  const char *extra_parent{"none"}, *extra_reason{"unavailable"};
  bool restart_race{}, adaptive_restart{};
};

bool certify_portfolio(const certificate_options&, certificate_result&, error&) noexcept;
bool certify_restart_race(const certificate_options&, certificate_result&, error&) noexcept;
void describe_portfolio(ogi::io::json_writer&, const certificate_portfolio_report&) noexcept;

// CLI serializer shared with a normal run. The file must not already exist.
bool write_portfolio_result(const char* path, const certificate_result&, error&) noexcept;

} // namespace matsen::larch3
