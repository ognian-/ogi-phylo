#pragma once
#include <ogi_phylo/rs_local_session.hpp>
#include "rs_local_contributor_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
struct epoch;
bool valid_session_policy(const rs_local_session_limits&,error&) noexcept;
struct session_task {
  uint64_t key{},attempts{},last_attempt{},enrichment_chains{},part_rounds{};
  bool retired{},enriched{},terminal{};
  uint64_t line_rounds{},line_revision{};
  rs_local_line_part_stop line_stop{rs_local_line_part_stop::none};
  uint64_t rich_queries{},rich_completed{},rich_censors{};
  uint64_t rich_attempt_revision{},rich_result_revision{},rich_refuted_revision{};
  rs_local_session_rich_stop rich_stop{rs_local_session_rich_stop::none};
};
struct session_locus {uint64_t part_key{},revision{},first{},count{};};
// Owned logical scheduling only. All member identities refer to the enclosing
// epoch's immutable append-only keys; model port ordinals are rebound each step.
struct session_cursor {
  memory_budget& memory;
  rs_local_session_metrics progress{};
  buffer<session_task> tasks;
  buffer<session_locus> used_loci;
  buffer<uint64_t> used_members;
  uint64_t line_rng{};
  uint64_t work_entry{},trial_entry{},pass_revision{},pass_visits{},split_end{};
  uint64_t enrichment_pass{},cycle{},task_work_entry{},task_trial_entry{};
  bool initialized{},pass_growth{},pass_gain{},pass_incomplete{},cycle_changed{},censored{};
  explicit session_cursor(memory_budget& m) noexcept:memory{m},tasks{m,true},used_loci{m,true},used_members{m,true}{}
  session_cursor(const session_cursor&)=delete;
  session_cursor& operator=(const session_cursor&)=delete;
};
bool copy_session(session_cursor&,const session_cursor&,rs_context_limits,metrics&,error&) noexcept;
void exchange_session(session_cursor&,session_cursor&) noexcept;
void clear_session(session_cursor&) noexcept;
bool validate_session(const session_cursor&,const epoch&,const values*,rs_context_limits,metrics&,error&) noexcept;
// Appended only in archive v4. Inner payload4 adds rich part policy/evidence;
// payload1..3 retain frozen-PLAN semantics and have no rich evidence. Inner5
// captures the split-child family/caps; every older inner payload restores
// CURRENT_TREE splits independently of its part-search language policy.
bool session_payload(codec,session_cursor&,const epoch&,rs_context_limits,metrics&,error&) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
