#pragma once
#include <ogi_phylo/rs_local_session.hpp>
#include "rs_local_contributor_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
struct epoch;
bool valid_session_policy(const rs_local_session_limits&,error&) noexcept;
struct session_task {
  uint64_t key{},attempts{},last_attempt{},enrichment_chains{},part_rounds{};
  bool retired{},enriched{},terminal{};
};
// Owned logical scheduling only. All member identities refer to the enclosing
// epoch's immutable append-only keys; model port ordinals are rebound each step.
struct session_cursor {
  memory_budget& memory;
  rs_local_session_metrics progress{};
  buffer<session_task> tasks;
  uint64_t work_entry{},trial_entry{},pass_revision{},pass_visits{},split_end{};
  uint64_t enrichment_pass{},cycle{},task_work_entry{},task_trial_entry{};
  bool initialized{},pass_growth{},pass_gain{},pass_incomplete{},cycle_changed{},censored{};
  explicit session_cursor(memory_budget& m) noexcept:memory{m},tasks{m,true}{}
  session_cursor(const session_cursor&)=delete;
  session_cursor& operator=(const session_cursor&)=delete;
};
bool copy_session(session_cursor&,const session_cursor&,rs_context_limits,metrics&,error&) noexcept;
void exchange_session(session_cursor&,session_cursor&) noexcept;
void clear_session(session_cursor&) noexcept;
bool validate_session(const session_cursor&,const epoch&,const values*,rs_context_limits,metrics&,error&) noexcept;
// Appended only in archive v4. Older epoch sections have no cursor payload.
bool session_payload(codec,session_cursor&,const epoch&,rs_context_limits,metrics&,error&) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
