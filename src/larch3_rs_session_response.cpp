#include "larch3_rs_session_response.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
const char* phase_name(rs_local_session_phase phase) noexcept {
  switch(phase){
    case rs_local_session_phase::none:return "none";case rs_local_session_phase::enrichment:return "enrichment";
    case rs_local_session_phase::repartition:return "repartition";case rs_local_session_phase::seams:return "seams";
    case rs_local_session_phase::pools:return "pools";case rs_local_session_phase::parts:return "parts";
    case rs_local_session_phase::family:return "family";case rs_local_session_phase::bracket:return "bracket";
    case rs_local_session_phase::complete:return "complete";case rs_local_session_phase::stopped:return "stopped";
  }return "invalid";
}
const char* stop_name(rs_local_session_stop stop) noexcept {
  switch(stop){
    case rs_local_session_stop::none:return "none";case rs_local_session_stop::complete:return "complete";
    case rs_local_session_stop::step_limit:return "step_limit";case rs_local_session_stop::work_limit:return "work_limit";
    case rs_local_session_stop::trial_limit:return "trial_limit";case rs_local_session_stop::enrichment_limit:return "enrichment_limit";
    case rs_local_session_stop::round_limit:return "round_limit";case rs_local_session_stop::neighborhood_limit:return "neighborhood_limit";
    case rs_local_session_stop::pool_limit:return "pool_limit";case rs_local_session_stop::prefix_limit:return "prefix_limit";
    case rs_local_session_stop::resource_limit:return "resource_limit";case rs_local_session_stop::cancelled:return "cancelled";
    case rs_local_session_stop::stale:return "stale";case rs_local_session_stop::invalid:return "invalid";
  }return "invalid";
}
const char* bound_name(rs_local_session_bound_domain domain) noexcept {
  switch(domain){case rs_local_session_bound_domain::none:return "none";
    case rs_local_session_bound_domain::full_grammar:return "full_grammar";
    case rs_local_session_bound_domain::retained_pool:return "retained_pool";
  }return "invalid";
}
const char* completion_name(rs_local_session_completion c) noexcept {
  switch(c){case rs_local_session_completion::none:return "none";
    case rs_local_session_completion::scoped_schedule:return "scoped_schedule";
    case rs_local_session_completion::full_line_schedule:return "full_line_schedule";
    case rs_local_session_completion::full_line_neighborhood:return "full_line_neighborhood";
    case rs_local_session_completion::full_line_rich_schedule:return "full_line_rich_schedule";
    case rs_local_session_completion::full_line_rich_neighborhood:return "full_line_rich_neighborhood";}
  return "invalid";
}
const char* language_name(rs_local_full_line_language language) noexcept {
  switch(language){case rs_local_full_line_language::frozen_plan:return "frozen_plan";
    case rs_local_full_line_language::induced_rich:return "induced_rich";}
  return "invalid";
}
const char* split_family_name(rs_local_repartition_family family) noexcept {
  switch(family){case rs_local_repartition_family::current_tree:return "current_tree";
    case rs_local_repartition_family::rich_children:return "rich_children";}
  return "invalid";
}
const char* rich_stop_name(rs_local_session_rich_stop stop) noexcept {
  switch(stop){case rs_local_session_rich_stop::none:return "none";
    case rs_local_session_rich_stop::complete:return "complete";
    case rs_local_session_rich_stop::no_endpoint:return "no_endpoint";
    case rs_local_session_rich_stop::prefix_limit:return "prefix_limit";
    case rs_local_session_rich_stop::objective_limit:return "objective_limit";
    case rs_local_session_rich_stop::work_limit:return "work_limit";
    case rs_local_session_rich_stop::trial_limit:return "trial_limit";
    case rs_local_session_rich_stop::resource_limit:return "resource_limit";
    case rs_local_session_rich_stop::cancelled:return "cancelled";
    case rs_local_session_rich_stop::unsupported:return "unsupported";
    case rs_local_session_rich_stop::invalid:return "invalid";
    case rs_local_session_rich_stop::round_limit:return "round_limit";}
  return "invalid";
}
struct field {const char* name;uint64_t value;};
}
bool write_rs_local_session_response(FILE* output,const char* verb,const char* name,
    const resident_rs_local_session_report& report,bool accepted,const error& problem) noexcept {
  const auto& m=report.session;const auto& o=m.operation;const auto& d=report.common.domain;
  const bool policy_available=m.phase!=rs_local_session_phase::none||(report.discarded&&m.attempted);
  const bool rich_enabled=policy_available&&o.profile==rs_local_session_profile::full_line&&
    o.full_line_language==rs_local_full_line_language::induced_rich;
  ogi::io::stdio_row row{output};
  if(!row.begin(verb,name)||fprintf(output," phase=%s stop=%s grammar_bound_domain=%s pool_bound_domain=%s",
       phase_name(m.phase),stop_name(m.stop),bound_name(m.grammar.domain),bound_name(m.pool.domain))<0)return false;
  if(fprintf(output," profile=%s completion=%s",m.operation.profile==rs_local_session_profile::full_line?"full_line":"scoped_controller",
       completion_name(m.completion))<0)return false;
  if(fprintf(output," captured_language=%s rich_last_scope=%s rich_last_stop=%s",
       policy_available?language_name(o.full_line_language):"unavailable",
       m.rich.attempted?"input_revision_induced_in_fixed_exterior":"none",rich_stop_name(m.rich.stop))<0)return false;
  if(fprintf(output," captured_split_family=%s",policy_available?split_family_name(o.repartition.family):"unavailable")<0)return false;
  const bool split_record=m.split.parent_key!=__UINT64_MAX__;
  if(fprintf(output," split_last_family=%s split_last_scope=%s",
       split_record?split_family_name(m.split.family):"none",!split_record?"none":
       m.split.family==rs_local_repartition_family::rich_children?"independent_induced_children_product":"current_tree_seeded_children")<0)return false;
  if(fprintf(output," whole_last_scope=%s whole_last_stop=%s",m.whole.attempted?"full_accumulated_grammar":"none",
       rich_stop_name(m.whole.stop))<0)return false;
  if(m.phase==rs_local_session_phase::none&&!m.attempted){
    const field absent[]{
      {"accepted",accepted},{"policy_available",0},{"captured_language_available",0},{"automatic_rich_enabled",0},
      {"captured_split_family_available",0},{"rich_split_enabled",0},
      {"request_attempted",report.common.attempted},
      {"code",uint64_t(problem.code)},{"offset",problem.offset},{"expected_revision",report.expected_revision},
      {"owner_revision",d.revision},{"owner_W_limit",d.allowances.work_limit},{"owner_W",d.allowances.work_spent},
      {"owner_P_limit",d.allowances.persistence_limit},{"owner_P",d.allowances.persistence_spent},
      {"trial_limit",m.trial_limit},{"trials",m.trials},{"total_ns",report.common.total_ns}
    };
    for(const auto& f:absent)if(!row.u64(f.name,f.value))return false;
    return row.finish();
  }
  const field fields[]{
    {"accepted",accepted},{"policy_available",policy_available},
    {"request_attempted",report.common.attempted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"expected_revision",report.expected_revision},{"max_steps",report.max_steps},
    {"begun",report.begun},{"advanced",report.advanced},{"discarded",report.discarded},
    {"outcome_available",report.advanced},{"outcome",uint64_t(report.outcome)},
    {"active",m.active},{"completed",m.completed},{"retained",m.retained},{"cancelled",m.cancelled},{"stale",m.stale},
    {"input_revision",m.input_revision},{"revision",m.revision},{"owner_revision",d.revision},
    {"next_part",m.next_part},{"next_start",m.next_start},{"parts",m.parts},{"steps",m.steps},
    {"work_limit",m.work_limit},{"work",m.work},{"trial_limit",m.trial_limit},{"trials",m.trials},
    {"control_work",m.control_work},{"copy_bytes",m.copy_bytes},
    {"enrichment_passes",m.enrichment_passes},{"part_rounds",m.part_rounds},{"attempts",m.attempts},
    {"parts_visited",m.parts_visited},{"retired_parts",m.retired_parts},{"new_contexts",m.new_contexts},
    {"adoptions",m.adoptions},{"splits",m.splits},{"seam_rounds",m.seam_rounds},{"pool_sweeps",m.pool_sweeps},
    {"profile_id",uint64_t(o.profile)},{"completion_id",uint64_t(m.completion)},
    {"loci_per_round",o.loci_per_round},{"locus_min_leaves",o.locus_min_leaves},{"locus_max_leaves",o.locus_max_leaves},
    {"loci_drawn",m.loci_drawn},{"grafts",m.grafts},{"collective_probes",m.collective_probes},
    {"collective_refutations",m.collective_refutations},{"collective_censors",m.collective_censors},
    {"fallback_probes",m.fallback_probes},{"fallback_completed",m.fallback_completed},
    {"line_attempted",m.line.attempted},{"line_part_key",m.line.part_key},{"line_round",m.line.ordinal},
    {"line_input_revision",m.line.input_revision},{"line_result_revision",m.line.result_revision},
    {"line_rng_initial",m.line.initial_rng},{"line_rng_next",m.line.next_rng},
    {"line_before_total",m.line.before_total},{"line_before_ua",m.line.before_ua},
    {"line_after_total",m.line.after_total},{"line_after_ua",m.line.after_ua},
    {"line_restart0_baseline",m.line.restart0_baseline},{"line_loci",m.line.loci},{"line_grafts",m.line.grafts},
    {"line_strict_grafts",m.line.strict_grafts},{"line_collective",uint64_t(m.line.collective)},
    {"line_collective_prefixes",m.line.collective_prefixes},{"line_fallback_probes",m.line.fallback_probes},
    {"line_fallback_completed",m.line.fallback_completed},{"line_temporary_copy_bytes",m.line.temporary_copy_bytes},
    {"line_new_contexts",m.line.new_contexts},{"line_stop",uint64_t(m.line.stop)},
    {"line_cash_verified",m.line.cash_verified},{"line_search_censored",m.line.search_censored},
    {"line_collective_unresolved",m.line.collective_unresolved},{"line_adopted",m.line.adopted},
    {"family_queries",m.family_queries},{"enriched",m.enriched},{"repartition_complete",m.repartition_complete},
    {"placement_terminal",m.placement_terminal},{"pool_one_away_terminal",m.pool_one_away_terminal},
    {"parts_terminal",m.parts_terminal},{"identity_verified",m.identity_verified},
    {"owner_W_limit",d.allowances.work_limit},{"owner_W",d.allowances.work_spent},
    {"owner_P_limit",d.allowances.persistence_limit},{"owner_P",d.allowances.persistence_spent},
    {"owner_score",d.score},{"owner_ua",d.ua},{"owner_ports",d.ports},{"owner_contexts",d.contexts},
    {"policy_trials",o.max_trials},{"round_limit",o.max_part_rounds},{"quantum_limit",o.max_quanta},
    {"kernel_work_limit",o.kernel.work.max_work},{"max_classes",o.kernel.max_classes},{"tile_classes",o.kernel.tile_classes},
    {"local_neighborhood_limit",o.local.max_neighborhoods},{"local_spr_escape_limit",o.local.max_spr_escapes},
    {"local_retain",o.local.retain},{"seam_rooted_spr",o.seam.rooted_spr},
    {"pool_optimal",o.tuples.optimal_pools},{"pool_per_port",o.tuples.pool_per_port},
    {"pool_candidate_limit",o.tuples.max_candidates},{"family_prefix_limit",o.family.max_prefixes},
    {"seed",o.seed},{"starts",o.starts},{"perturbation_depth",o.perturbation_depth},{"spr_cuts",o.spr_cuts},
    {"enrichment_pass_limit",o.max_enrichment_passes},{"repartition_enabled",o.repartition_enabled},
    {"seams_enabled",o.seams_enabled},{"joint_search",o.joint_search},
    {"grammar_bound_revision",m.grammar.revision},{"grammar_lower_available",m.grammar.lower_available},
    {"grammar_upper_verified",m.grammar.upper_verified},{"grammar_lower",m.grammar.lower},{"grammar_upper",m.grammar.upper},
    {"grammar_ua",m.grammar.ua},{"grammar_bound_ports",m.grammar.ports},{"grammar_bound_partitions",m.grammar.partitions},
    {"grammar_bound_contexts",m.grammar.contexts},
    {"pool_bound_revision",m.pool.revision},{"pool_lower_available",m.pool.lower_available},
    {"pool_upper_verified",m.pool.upper_verified},{"pool_lower",m.pool.lower},{"pool_upper",m.pool.upper},
    {"pool_ua",m.pool.ua},{"pool_bound_ports",m.pool.ports},{"pool_bound_partitions",m.pool.partitions},
    {"pool_bound_contexts",m.pool.contexts},
    {"revision_changed",report.common.published},{"handle",report.common.handle.generation},
    {"reserved_bytes",report.common.reserved_bytes},{"total_ns",report.common.total_ns}
  };
  for(const auto& f:fields)if(!row.u64(f.name,f.value))return false;
  const auto& r=m.rich;
  const bool current_refutation=rich_enabled&&r.attempted&&r.refuted&&r.completed&&r.optimal&&!r.censored&&
    !r.published&&!r.adopted&&!m.stale&&m.identity_verified&&r.input_revision==r.result_revision&&
    r.input_revision==m.revision&&m.revision==d.revision;
  const bool totals_available=r.attempted&&r.finished&&m.retained;
  const field rich[]{
    {"captured_language_available",policy_available},{"captured_language_id",uint64_t(o.full_line_language)},
    {"automatic_rich_enabled",rich_enabled},{"rich_policy_work_limit",o.rich.kernel.work.max_work},
    {"rich_max_classes",o.rich.kernel.max_classes},{"rich_tile_classes",o.rich.kernel.tile_classes},
    {"rich_max_nodes",o.rich.max_nodes},{"rich_max_edges",o.rich.max_edges},
    {"rich_prefix_limit",o.rich.max_prefixes},{"rich_objective_limit",o.rich.max_objectives},{"rich_round_limit",o.max_part_rounds},
    {"rich_queries",m.rich_queries},{"rich_completed",m.rich_completed},{"rich_censors",m.rich_censors},
    {"rich_publications",m.rich_publications},{"rich_adoptions",m.rich_adoptions},
    {"rich_work",m.rich_work},{"rich_objectives",m.rich_objectives},
    {"rich_last_attempted",r.attempted},{"rich_last_finished",r.finished},{"rich_last_completed",r.completed},
    {"rich_last_optimal",r.optimal},{"rich_last_candidate_available",r.candidate_available},
    {"rich_last_published",r.published},{"rich_last_adopted",r.adopted},{"rich_last_refuted",r.refuted},
    {"rich_last_censored",r.censored},{"rich_last_current_refutation",current_refutation},
    {"rich_last_part_key",r.part_key},{"rich_last_input_revision",r.input_revision},
    {"rich_last_result_revision",r.result_revision},{"rich_last_work",r.work},{"rich_last_objectives",r.objectives},
    {"rich_last_prefixes",r.prefixes},{"rich_last_new_contexts",r.new_contexts},{"rich_last_stop_id",uint64_t(r.stop)},
    {"rich_last_totals_available",totals_available}
  };
  for(const auto& f:rich)if(!row.u64(f.name,f.value))return false;
  const auto& c=o.repartition.rich_child;
  const field split_policy[]{
    {"captured_split_family_available",policy_available},{"captured_split_family_id",uint64_t(o.repartition.family)},
    {"rich_split_enabled",policy_available&&o.repartition_enabled&&o.repartition.family==rs_local_repartition_family::rich_children},
    {"split_child_policy_work_limit",c.kernel.work.max_work},{"split_child_max_classes",c.kernel.max_classes},
    {"split_child_tile_classes",c.kernel.tile_classes},{"split_child_max_nodes",c.max_nodes},{"split_child_max_edges",c.max_edges},
    {"split_child_prefix_limit",c.max_prefixes},{"split_child_objective_limit",c.max_objectives},
    {"split_child_round_limit",o.repartition.max_enrichment_rounds}
  };
  for(const auto& f:split_policy)if(!row.u64(f.name,f.value))return false;
  const auto& s=m.split;
  const field split[]{
    {"split_queries",m.split_queries},{"split_completed",m.split_completed},{"split_censors",m.split_censors},
    {"split_publications",m.split_publications},{"split_work",m.split_work},{"split_trials",m.split_trials},{"split_copy_bytes",m.split_copy_bytes},
    {"split_last_attempted",s.attempted},{"split_last_completed",s.completed},{"split_last_published",s.published},{"split_last_censored",s.censored},
    {"split_last_parent_key",s.parent_key},{"split_last_input_revision",s.input_revision},{"split_last_result_revision",s.result_revision},
    {"split_last_work",s.work},{"split_last_trials",s.trials},{"split_last_copy_bytes",s.copy_bytes},
    {"split_last_rich_child_work",s.rich_child_work},{"split_last_rich_child_objectives",s.rich_child_objectives},
    {"split_last_stop_id",uint64_t(s.stop)},{"split_last_rows_require_recomputation",1},{"split_last_bracket_available",0},
    {"split_last_child0_members",s.child_members[0]},{"split_last_child1_members",s.child_members[1]},
    {"split_last_child0_restriction_nodes",s.child_restriction_nodes[0]},{"split_last_child1_restriction_nodes",s.child_restriction_nodes[1]},
    {"split_last_child0_restriction_edges",s.child_restriction_edges[0]},{"split_last_child1_restriction_edges",s.child_restriction_edges[1]},
    {"split_last_child0_import_nodes",s.child_import_nodes[0]},{"split_last_child1_import_nodes",s.child_import_nodes[1]},
    {"split_last_child0_import_edges",s.child_import_edges[0]},{"split_last_child1_import_edges",s.child_import_edges[1]},
    {"split_last_child0_import_work",s.child_import_work[0]},{"split_last_child1_import_work",s.child_import_work[1]},
    {"split_last_child0_import_copy_bytes",s.child_import_copy_bytes[0]},{"split_last_child1_import_copy_bytes",s.child_import_copy_bytes[1]},
    {"split_last_child0_closed",s.child_closed[0]},{"split_last_child1_closed",s.child_closed[1]},
    {"split_last_child0_restriction_completed",s.child_restriction_completed[0]},
    {"split_last_child1_restriction_completed",s.child_restriction_completed[1]},
    {"split_last_child0_import_completed",s.child_import_completed[0]},{"split_last_child1_import_completed",s.child_import_completed[1]}
  };
  for(const auto& f:split)if(!row.u64(f.name,f.value))return false;
  const auto& w=m.whole;
  const bool whole_current=w.attempted&&w.finished&&w.completed&&w.optimal&&!w.censored&&!w.adopted&&
    !m.stale&&m.identity_verified&&w.input_revision==w.result_revision&&w.input_revision==m.revision&&m.revision==d.revision;
  const bool whole_totals=w.attempted&&w.finished&&m.retained;
  const field whole[]{
    {"whole_queries",m.whole_queries},{"whole_completed",m.whole_completed},{"whole_censors",m.whole_censors},
    {"whole_adoptions",m.whole_adoptions},{"whole_work",m.whole_work},{"whole_objectives",m.whole_objectives},
    {"whole_last_attempted",w.attempted},{"whole_last_finished",w.finished},{"whole_last_completed",w.completed},
    {"whole_last_optimal",w.optimal},{"whole_last_candidate_available",w.candidate_available},
    {"whole_last_adopted",w.adopted},{"whole_last_censored",w.censored},{"whole_last_current_optimum",whole_current},
    {"whole_last_input_revision",w.input_revision},{"whole_last_result_revision",w.result_revision},
    {"whole_last_members",w.members},{"whole_last_nodes",w.nodes},{"whole_last_edges",w.edges},
    {"whole_last_work",w.work},{"whole_last_objectives",w.objectives},{"whole_last_prefixes",w.prefixes},
    {"whole_last_stop_id",uint64_t(w.stop)},{"whole_last_totals_available",whole_totals}
  };
  for(const auto& f:whole)if(!row.u64(f.name,f.value))return false;
  if(w.candidate_available&&!row.u64("whole_last_candidate_total",w.candidate_total))return false;
  if(whole_totals&&(!row.u64("whole_last_before_total",w.before_total)||!row.u64("whole_last_after_total",w.after_total)))return false;
  if(r.candidate_available&&!row.u64("rich_last_candidate_contextual_total",r.candidate_total))return false;
  if(totals_available&&(!row.u64("rich_last_before_total",r.before_total)||!row.u64("rich_last_after_total",r.after_total)))return false;
  return row.finish();
}
} // namespace ogi_phylo::larch3
