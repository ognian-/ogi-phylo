#pragma once
#include <ogi_phylo/rs_spr_descent_session.hpp>

namespace ogi_phylo {
// Native execution and the durable envelope share only owned state and frozen
// numeric configuration. Meters, tokens, diagnostics and row views are local.
struct rs_spr_descent_session::state {
  memory_budget& primary;
  memory_budget& alternate;
  memory_budget& query;
  storage_backend storage{storage_backend::chain};
  bool force_hash_collisions{};
  uint64_t max_nodes{100000000},max_edges{400000000};
  rs_spr_descent_limits limits{};
  rs_spr_descent_session_metrics progress{};
  rs_fold current;
  rs_spr_session inner;
  // Already included in descent's cumulative counters. Restore sets these to
  // the saved active snapshot; subsequent synchronization adds only deltas.
  rs_spr_metrics accounted{};
  uint64_t accounted_batches{};
  explicit state(memory_budget& p,memory_budget& a,memory_budget& q) noexcept
    :primary{p},alternate{a},query{q}{}
  load_options output_options() const noexcept;
  bool synchronize(const rs_spr_session_metrics&,error&) noexcept;
  bool start_sweep(ogi::stop_token,error&) noexcept;
  bool complete_sweep(ogi::stop_token,error&) noexcept;
  void stop(rs_spr_descent_stop,error,bool) noexcept;
  void invalid(error) noexcept;
};
}
