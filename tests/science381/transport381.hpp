// CLEAN SCIENCE381 public soft complete-cut client; Root-only execution.
// Closed379 ORIGINAL public transport excerpts. Text reuse only; no old run/read_request/state/selection entrypoint.
// ORIGINAL source-only App379 client. Root alone compiles/imports/runs/scores.
// Public headers/contracts and CLOSED <=C346 ORIGINAL helpers only.
// Clones CLOSED App378 transport; the new public SPR/H observations add no charge.
// Every process restores its actual checkpoint; no initializer, preset or fork.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_local_refinement.hpp>
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
namespace closed_science376_original {
#include "/home/ogi-agent/github/ogi-phylo-app376/tests/science376/adapter376v3.cpp"
}
namespace old371=closed_science376_original::science371;
namespace old375=closed_science376_original::science375;
namespace old376=closed_science376_original::science376v3;
namespace science379 {
using namespace ogi_phylo;
using old371::begin;using old371::n;using old371::end;using old371::bad;using old371::reject;using old371::path;
using old375::text;using old375::funding;
constexpr uint64_t GiB=uint64_t{1}<<30,none=~uint64_t{},cumulative_ceiling=2000000000000ULL,operation_ceiling=600000000000ULL;
constexpr uint64_t maximum_advances=8192;
struct advance_request {uint64_t start{},neighborhoods{},spr_cuts{},dispatch{},work{};};
struct session_request {
  uint64_t publish{},target{},work{},neighborhoods{},spr{},retain{},starts{},advances{},publish_work{},spr_policy{},fences{},require_terminal_bank{};
  rs_local_prepared_start start[8]{};advance_request advance[maximum_advances]{};
};
static bool policy(rs_local_domain& owner,const char* origin,error& e){
  rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};if(!owner.inspect_policy(p,g,e))return false;begin("policy");text("origin",origin);
#define F(k,v) n(k,uint64_t(v))
  F("max_loci",p.max_loci);F("domain",p.domain);F("storage",p.endpoint_storage);F("experiment",p.experiment);F("min_leaves",p.whole.min_leaves);F("max_leaves",p.whole.max_leaves);F("retain",p.whole.retain_per_locus);F("starts",p.search.starts);F("sweeps",p.search.max_sweeps);F("perturbations",p.search.perturbations);F("keys",p.search.max_keys);F("donors",p.search.max_donors);F("nodes",p.search.local.max_nodes);F("raw_moves",p.search.local.max_moves);F("trials",p.search.local.max_trials);F("workers",p.search.local.workers);F("factor",p.search.local.factor_invariant_patterns);F("batch",p.search.local.cut_batch);F("kernel_work",p.search.local.kernel.work.max_work);F("classes",p.search.local.kernel.max_classes);F("tile",p.search.local.kernel.tile_classes);F("geometry_nodes",g.local_nodes);F("geometry_raw",g.raw_moves);F("geometry_per_locus_trials",g.per_locus_trials);F("geometry_cumulative_trials",g.cumulative_trials);F("geometry_history",g.maximum_history_members);
#undef F
  end();return ((p.experiment==rs_locus_experiment_kind::large||p.experiment==rs_locus_experiment_kind::continued_large)&&p.domain==rs_locus_search_domain::whole_locus&&p.endpoint_storage==rs_locus_endpoint_storage::owned_local&&p.search.local.kernel.max_classes>=14966&&p.search.local.kernel.tile_classes==64)||reject(e,"source is not a full-pattern large/continued-large owner");
}
static bool current_kernel(rs_local_domain& owner,uint64_t requested,rs_context_limits& k,uint64_t& effective,error& e){
  rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};rs_local_domain_metrics d{};if(!owner.inspect_policy(p,g,e)||!owner.inspect(d,e))return false;if(d.allowances.work_spent>d.allowances.work_limit)return reject(e,"owner W exceeded saved allowance");k=p.search.local.kernel;effective=requested;const uint64_t remaining=d.allowances.work_limit-d.allowances.work_spent;if(effective>remaining)effective=remaining;if(effective>k.work.max_work)effective=k.work.max_work;if(effective>operation_ceiling)effective=operation_ceiling;k.work={effective};k.max_classes=14966;k.tile_classes=64;return effective>0||fail(e,errc::resource_limit,0,"no actual captured/current W remains");
}

static void continuation_report(const rs_local_continuation_metrics& m,const char* origin,uint64_t operation){
  begin("continuation");text("origin",origin);n("operation_index",operation);n("work",m.work);n("copy_bytes",m.copy_bytes);n("attempted",m.attempted);n("published",m.published);n("stale",m.stale);n("W",m.domain.allowances.work_spent);n("P",m.domain.allowances.persistence_spent);const auto& a=m.admission;n("present",a.present);n("revision",a.revision);n("query_ordinal",a.query_ordinal);n("joint_trials",a.joint_trials);n("old_ceiling",a.old_ceiling);n("new_ceiling",a.new_ceiling);n("before_work",a.before_work);n("after_work",a.after_work);n("admission_work",a.work);end();
}

static void start_report(const rs_local_refinement_record& r,const rs_local_prepared_start& declared,uint64_t session,uint64_t op,uint64_t index){
  begin("prepared_start");n("session",session);n("op",op);n("index",index);n("declared_kind",uint64_t(declared.kind));n("terminal_attempt",declared.terminal_attempt);n("terminal_index",declared.terminal_index);
#define R(x) n(#x,uint64_t(r.x))
  R(ordinal);R(input_revision);R(result_revision);R(part);R(before_work);R(after_work);R(work);R(before_total);R(before_ua);R(seed_total);R(seed_ua);R(endpoint_total);R(endpoint_ua);R(after_total);R(after_ua);R(nni_attempted);R(nni_completed);R(spr_attempted);R(spr_completed);R(spr_improving_prefixes);R(candidates_scored);R(accepted_nni);R(accepted_spr);R(selected_endpoints);R(new_contexts);R(retired_ports);R(retired_contexts);R(stop);R(outcome);R(error_code);R(seed_kind);R(seed_identity);R(finished);R(adopted);R(cancelled);R(nni_plateau);R(spr_plateau);R(seed_ready);R(prefix_ready);R(prefix_completed);R(member_count);R(choice_count);R(endpoint_choice_count);R(seed_key_words);R(endpoint_key_words);R(generator_seed);R(generator_next_rng);R(generator_depth);R(generator_draws);R(generator_edits);R(constructions);R(duplicate_starts);R(seed_evaluations);R(required_groups);R(structural_retention);
#undef R
  end();
}

static void prepared_summary(const rs_local_prepared_summary& s,const char* origin,uint64_t session,uint64_t op){
  begin("prepared_summary");text("origin",origin);n("session",session);n("op",op);
#define S(x) n(#x,uint64_t(s.x))
  S(attempts);S(finished);S(failures);S(discards);S(adoptions);S(work);S(candidates_scored);S(seed_evaluations);S(starts_started);S(starts_completed);S(accepted_nni);S(accepted_spr);S(retained);S(spr_improving_prefixes);
#undef S
  end();const auto& r=s.last;begin("prepared_last");text("origin",origin);n("session",session);n("op",op);
#define R(x) n(#x,uint64_t(r.x))
  R(ordinal);R(input_revision);R(result_revision);R(part);R(before_work);R(after_work);R(work);R(before_total);R(before_ua);R(after_total);R(after_ua);R(starts);R(starts_started);R(starts_completed);R(candidates_scored);R(seed_evaluations);R(accepted_nni);R(accepted_spr);R(retained);R(new_contexts);R(retired_ports);R(retired_contexts);R(max_neighborhoods);R(max_spr_escapes);R(retain_limit);R(spr_improving_prefixes);R(spr_policy);R(published);R(adopted);R(cancelled);R(discarded);R(error_code);
#undef R
  printf(",\"declared\":[");for(uint64_t i=0;i<8;++i){if(i)putchar(',');const auto& d=r.declared[i];printf("[%llu,%llu,%llu,%llu,%llu]",old371::U(uint64_t(d.kind)),old371::U(d.generator_seed),old371::U(d.generator_depth),old371::U(d.terminal_attempt),old371::U(d.terminal_index));}puts("]}");
}

static void terminal_report(const rs_local_prepared_metrics& m,const char* origin,uint64_t session,uint64_t op){
  begin("terminal_bank");text("origin",origin);n("session",session);n("op",op);n("terminal_attempt",m.terminal_attempt);n("terminal_part",m.terminal_part);n("terminal_count",m.terminal_count);n("current_last_attempt",m.summary.last.ordinal);n("historical_scores_only",1);end();
  for(uint64_t i=0;i<m.terminal_count&&i<8;++i){const auto& t=m.terminal[i];begin("terminal_descriptor");text("origin",origin);n("session",session);n("op",op);n("index",i);n("terminal_attempt",m.terminal_attempt);n("terminal_part",m.terminal_part);
#define T(x) n(#x,uint64_t(t.x))
    T(declaration);T(seed_identity);T(generator_seed);T(generator_depth);T(generator_next_rng);T(generator_draws);T(generator_edits);T(members);T(key_words);T(total);T(ua);T(seed_kind);T(stop);
#undef T
    end();}
}

static void spr_fields(const rs_local_prepared_spr_metrics& s){
  // Live diagnostic subsets/gauges only: never another W/J/copy debit.
  text("spr_scope","live_session_totals");text("spr_accounting","diagnostic_subset");text("spr_scratch_peak_scope","provider_lifetime");text("spr_scan_work_scope","excludes_protection_accepted_step_publication");text("spr_batch_capacity_scope","live_logical_payload");
  n("spr_attempted",s.attempted);n("spr_work",s.work);n("spr_scan_work",s.work);n("spr_candidates_scored",s.candidates_scored);n("spr_cuts_completed",s.cuts_completed);n("spr_neighborhood",s.neighborhood);n("spr_next_cut",s.next_cut);n("spr_neighborhood_cuts",s.neighborhood_cuts);n("spr_advances",s.advances);n("spr_pending",s.pending);n("spr_yielded",s.yielded);n("spr_tiles",s.tiles);n("spr_frozen_cells",s.frozen_cells);n("spr_patched_cells",s.patched_cells);n("spr_reused_rows",s.reused_rows);n("spr_scratch_entry_bytes",s.scratch_entry_bytes);n("spr_scratch_return_bytes",s.scratch_return_bytes);n("spr_scratch_peak_bytes",s.scratch_peak_bytes);
  const auto& b=s.batch;n("spr_batch_requested",b.requested);n("spr_batch_max_cuts_used",b.max_cuts_used);n("spr_batches_started",b.batches_started);n("spr_batches_completed",b.batches_completed);n("spr_batch_freezes",b.freezes);n("spr_batch_cut_replays",b.cut_replays);n("spr_batch_target_rows",b.target_rows);n("spr_batch_target_class_leases",b.target_rows);text("spr_batch_target_rows_units","target_class_leases");n("spr_batch_copy_bytes",b.copy_bytes);n("spr_batch_metadata_capacity_bytes",b.metadata_capacity_bytes);n("spr_batch_subtotal_capacity_bytes",b.subtotal_capacity_bytes);n("spr_batch_outside_capacity_bytes",b.outside_capacity_bytes);
}

static void pattern_profile(const rs_local_spr_pattern_metrics& p,const char* origin){begin("pattern_profile");text("origin",origin);
#define P(x) n(#x,uint64_t(p.x))
 P(classes);P(active_classes);P(invariant_classes);P(constant_total);P(classification_work);P(mask_reads);P(copy_bytes);P(capacity_bytes);P(numeric_tile_classes);P(enabled);P(prepared);P(reused);P(cancelled);
#undef P
 end();}
static void protection_profile(const rs_local_spr_protection_metrics& p,const char* origin){begin("protection_profile");text("origin",origin);
#define P(x) n(#x,uint64_t(p.x))
 P(requested);P(unique);P(relevant);P(trivial);P(initial_raw_moves);P(initial_eligible_moves);P(current_raw_moves);P(current_eligible_moves);P(rebuilds);P(pair_tests);P(excluded_pairs);P(work);P(binding_work);P(index_work);P(count_work);P(copy_bytes);P(capacity_bytes);P(enabled);P(bound);P(counts_complete);P(raw_empty);P(no_eligible);P(cancelled);
#undef P
 end();}
static void prepared_report(const char* operation,uint64_t session,uint64_t op,const rs_local_prepared_metrics& m,const session_request& declared,const error& e,uint64_t outcome,uint64_t before_W,uint64_t before_P){
  begin("prepared_operation");text("operation",operation);n("session",session);n("op",op);n("pid",uint64_t(getpid()));n("outcome",outcome);n("error",uint64_t(e.code));text("error_message",e.message);n("before_W",before_W);n("before_P",before_P);n("spr_policy",declared.spr_policy);
#define M(x) n(#x,uint64_t(m.x))
  M(work);M(preparation_work);M(search_work);M(staging_work);M(verification_work);M(control_work);M(copy_bytes);M(starts);M(starts_started);M(starts_completed);M(active_start);M(candidates_scored);M(seed_evaluations);M(accepted_nni);M(accepted_spr);M(retained);M(node_class_cells);M(edge_class_cells);M(active_classes);M(invariant_classes);M(tiles);M(spr_improving_prefixes);M(terminal_attempt);M(terminal_part);M(terminal_count);M(open);M(attempted);M(completed);M(published);M(adopted);M(cancelled);M(stale);M(next_spr);
#undef M
  n("W",m.domain.allowances.work_spent);n("P",m.domain.allowances.persistence_spent);spr_fields(m.spr);end();pattern_profile(m.preparation.patterns,operation);protection_profile(m.preparation.protection,operation);prepared_summary(m.summary,"returned",session,op);terminal_report(m,"returned",session,op);for(uint64_t i=0;i<m.starts&&i<8;++i)start_report(m.start[i],declared.start[i],session,op,i);if(!strcmp(operation,"publish")){old371::score("source",m.source);old371::score("winner",m.winner);old371::score("round",m.round);old371::score("final",m.final);}
}

static bool overview(rs_local_domain& owner,const char* origin,uint64_t operation,error& e){
  rs_local_query_summary q{};rs_local_refinement_summary r{};rs_local_prepared_metrics p{};rs_local_continuation_metrics c{};if(!owner.inspect_query(q,e)||!owner.inspect_refinement(r,e)||!owner.inspect_prepared_refinement(p,e)||!owner.inspect_continuation(c,e))return false;old371::summary(q,origin);old375::refinement_summary(r,origin);begin("refinement_last_extensions");text("origin",origin);n("spr_improving_prefixes",r.last.spr_improving_prefixes);end();prepared_summary(p.summary,origin,operation,0);terminal_report(p,origin,operation,0);continuation_report(c,origin,operation);return !p.open||reject(e,"closed-boundary inspection found an open preparation");
}

static bool resolve(rs_local_domain& owner,const buffer<uint64_t>& key,uint64_t target,uint64_t operation,uint64_t& part,error& e){
  rs_local_domain_metrics m{};if(!owner.inspect(m,e))return false;const auto* language=owner.language_view(e);if(!language)return false;uint64_t matches{};for(uint64_t p=0;p<m.ports;++p){rs_conditional_port_metrics port{};if(!language->inspect_port(p,port,e))return false;if(port.leaves!=key.size()||port.role!=rs_conditional_port_role::mandatory)continue;bool equal=true;for(uint64_t j=0;j<key.size();++j){uint64_t rank{};if(!language->inspect_member(p,j,rank,e))return false;if(rank!=key[j]){equal=false;break;}}if(equal){part=p;++matches;}}
  if(matches!=1)return reject(e,"current exact saved target key is not unique");begin("target_binding");n("operation_index",operation);n("target",target);n("current_part",part);n("revision",m.revision);n("W",m.allowances.work_spent);n("P",m.allowances.persistence_spent);n("exact_matches",matches);end();return old375::target(owner,part,e);
}

static void cut_boundary(const char* phase,const rs_local_prepared_metrics& m,uint64_t session,uint64_t op,uint64_t row,const advance_request& a,const rs_local_query_basis& basis,uint64_t part){
  begin(phase);n("pid",uint64_t(getpid()));n("session",session);n("op",op);n("row",row);n("start",a.start);n("part",part);n("basis_generation",basis.generation);n("basis_revision",basis.revision);n("owner_cookie",uint64_t(reinterpret_cast<uintptr_t>(basis.owner)));n("dispatch",a.dispatch);n("spr_cuts",a.spr_cuts);n("neighborhoods",a.neighborhoods);
  n("work",m.work);n("preparation_work",m.preparation_work);n("search_work",m.search_work);n("candidates_scored",m.candidates_scored);n("seed_evaluations",m.seed_evaluations);n("active_start",m.active_start);n("open",m.open);n("cancelled",m.cancelled);n("stale",m.stale);n("W",m.domain.allowances.work_spent);n("P",m.domain.allowances.persistence_spent);n("active_classes",m.active_classes);n("invariant_classes",m.invariant_classes);spr_fields(m.spr);
  const auto& r=m.start[a.start];n("start_spr_attempted",r.spr_attempted);n("start_spr_completed",r.spr_completed);n("start_nni_attempted",r.nni_attempted);n("start_seed_evaluations",r.seed_evaluations);n("start_constructions",r.constructions);n("start_generator_draws",r.generator_draws);n("start_generator_edits",r.generator_edits);n("start_stop",uint64_t(r.stop));n("start_finished",r.finished);end();
}

static bool prepared(rs_local_domain& owner,funding& money,const session_request& s,uint64_t index,uint64_t part,const char* directory,bool& captured,error& e){
  rs_local_query_basis basis{};rs_local_domain_metrics before{};rs_context_limits k{};uint64_t effective{};rs_locus_trajectory_limits saved{};rs_local_experiment_geometry geometry{};rs_local_prepared_metrics previous{};rs_local_refinement_summary old{};if(!owner.inspect(before,e)||!owner.inspect_policy(saved,geometry,e)||!owner.inspect_prepared_refinement(previous,e)||!owner.inspect_refinement(old,e)||!current_kernel(owner,s.work,k,effective,e)||!owner.query_basis(basis,e))return false;
  begin("prepared_admission");n("session",index);n("saved_local_trial_ceiling",saved.search.local.max_trials);n("old_candidate_component",old.candidates_scored);n("old_seed_component",old.seed_evaluations);n("prepared_candidate_component",previous.summary.candidates_scored);n("prepared_seed_component",previous.summary.seed_evaluations);n("components_are_not_complete_joint_usage",1);n("trial_refill",0);end();
  begin("prepared_request");n("session",index);n("operation_index",index);n("target",s.target);n("part",part);n("session_work",s.work);n("effective_session_work",effective);n("neighborhoods",s.neighborhoods);n("spr",s.spr);n("retain",s.retain);n("starts",s.starts);n("advances",s.advances);n("publish",s.publish);n("publish_work",s.publish_work);n("spr_policy",s.spr_policy);n("require_terminal_bank",s.require_terminal_bank);n("pid",uint64_t(getpid()));n("source_terminal_attempt",previous.terminal_attempt);n("source_terminal_count",previous.terminal_count);n("basis_generation",basis.generation);n("basis_revision",basis.revision);end();
  rs_local_prepared_limits limits{};limits.kernel=k;limits.max_neighborhoods=s.neighborhoods;limits.max_spr_escapes=s.spr;limits.retain=s.retain;limits.spr_policy=rs_local_prepared_spr_policy(s.spr_policy);rs_local_prepared_metrics m{};uint64_t ordinal{},next_row{},calls{},skips{};const bool opened=owner.begin_prepared_refinement(basis,part,s.start,size_t(s.starts),limits,m,e);error call=e;prepared_report("begin",index,ordinal++,m,s,call,opened,before.allowances.work_spent,before.allowances.persistence_spent);bool usable=opened&&m.open&&call.code==errc::none,resource_terminal=false;
  if(usable&&s.fences){e={};if(!old376::fences(owner,money,basis,part,index,directory,e)){usable=false;if(e.code==errc::none)reject(e,"limited open-owner refusal observation changed owner");call=e;}}
  for(uint64_t i=0;usable&&i<s.advances;++i){const auto& a=s.advance[i];if(m.completed||m.starts_completed>a.start){next_row=i+1;++skips;begin("prepared_advance_skipped");n("session",index);n("row",i);n("start",a.start);n("completed",m.completed);n("starts_completed",m.starts_completed);end();continue;}if(m.active_start>a.start||a.start>m.starts_completed||(m.active_start<a.start&&m.starts_started>m.starts_completed)){reject(e,"finite schedule attempted to switch an unfinished active start");call=e;usable=false;break;}
    rs_local_domain_metrics prior{};rs_context_limits quantum{};uint64_t quantum_work{};if(!owner.inspect(prior,e)||!current_kernel(owner,a.work,quantum,quantum_work,e)){usable=false;call=e;break;}const auto old_start=m.start[a.start];const uint64_t old_started=m.starts_started,old_completed=m.starts_completed,old_cuts=m.spr.cuts_completed,old_spr_advances=m.spr.advances,old_candidates=m.candidates_scored;cut_boundary("prepared_cut_before",m,index,ordinal,i,a,basis,part);e={};const auto outcome=a.dispatch?owner.advance_prepared_refinement(basis,rs_local_prepared_quantum{a.neighborhoods,a.spr_cuts},quantum,m,e):owner.advance_prepared_refinement(basis,a.neighborhoods,quantum,m,e);call=e;next_row=i+1;++calls;begin("prepared_advance_request");n("session",index);n("op",ordinal);n("pid",uint64_t(getpid()));n("basis_generation",basis.generation);n("basis_revision",basis.revision);n("part",part);n("row",i);n("start",a.start);n("neighborhoods",a.neighborhoods);n("spr_cuts",a.spr_cuts);n("dispatch",a.dispatch);n("work",a.work);n("effective_work",quantum_work);end();prepared_report("advance",index,ordinal++,m,s,call,uint64_t(outcome),prior.allowances.work_spent,prior.allowances.persistence_spent);cut_boundary("prepared_cut_after",m,index,ordinal-1,i,a,basis,part);
    if(!m.open||m.cancelled||m.stale||(call.code!=errc::none&&call.code!=errc::resource_limit)){usable=false;break;}const auto& current=m.start[a.start];const auto stop=current.stop;if(stop==rs_local_refinement_stop::trial_limit||stop==rs_local_refinement_stop::work_limit||stop==rs_local_refinement_stop::key_limit){resource_terminal=true;begin("prepared_schedule_stop");n("session",index);n("op",ordinal-1);n("row",i);n("start",a.start);n("stop",uint64_t(stop));n("error",uint64_t(call.code));n("next_unexecuted_row",next_row);n("unexecuted_tail",s.advances-next_row);end();break;}
    const bool progress=m.spr.cuts_completed>old_cuts||m.spr.advances>old_spr_advances||m.candidates_scored>old_candidates||m.starts_started>old_started||m.starts_completed>old_completed||current.nni_attempted>old_start.nni_attempted||current.spr_attempted>old_start.spr_attempted||current.spr_improving_prefixes>old_start.spr_improving_prefixes||current.constructions>old_start.constructions||current.generator_draws>old_start.generator_draws||current.seed_evaluations>old_start.seed_evaluations||current.duplicate_starts>old_start.duplicate_starts||current.seed_ready!=old_start.seed_ready||current.finished!=old_start.finished||current.stop!=old_start.stop;begin("prepared_progress");n("session",index);n("op",ordinal-1);n("row",i);n("progressed",progress);end();if(call.code==errc::none&&!progress){reject(e,"advance returned without public construction/start/neighborhood progress");call=e;usable=false;break;}if(call.code==errc::resource_limit)break;
  }
  begin("prepared_schedule_bound");n("session",index);n("declared_rows",s.advances);n("visited_rows",next_row);n("advance_calls",calls);n("skipped_rows",skips);n("next_unexecuted_row",next_row);n("unexecuted_tail",s.advances-next_row);n("completed",m.completed);n("starts_started",m.starts_started);n("starts_completed",m.starts_completed);n("public_resource_terminal",resource_terminal);n("error",uint64_t(call.code));n("finite_call_cap_reached",next_row==s.advances&&!m.completed&&!resource_terminal);n("plateau_inferred_from_bound",0);end();
  rs_local_domain_metrics prior{};error closing{};if(!owner.inspect(prior,closing)){e=closing;return false;}if(m.open){if(s.publish&&usable){rs_context_limits closing_kernel{};uint64_t closing_work{};if(!current_kernel(owner,s.publish_work,closing_kernel,closing_work,closing)){usable=false;}else{const auto outcome=owner.publish_prepared_refinement(basis,closing_kernel,m,closing);prepared_report("publish",index,ordinal++,m,s,closing,uint64_t(outcome),prior.allowances.work_spent,prior.allowances.persistence_spent);}}if(m.open){const bool discarded=owner.discard_prepared_refinement(m,closing);prepared_report("discard",index,ordinal++,m,s,closing,discarded,prior.allowances.work_spent,prior.allowances.persistence_spent);}}
  rs_local_prepared_metrics inspected{};error ie{};if(!owner.inspect_prepared_refinement(inspected,ie)){e=ie;return false;}prepared_summary(inspected.summary,"closed-inspect",index,ordinal);terminal_report(inspected,"closed-inspect",index,ordinal);begin("prepared_closed");n("session",index);n("open",inspected.open);n("live_work",inspected.work);n("live_starts",inspected.starts);n("live_node_class_cells",inspected.node_class_cells);n("live_edge_class_cells",inspected.edge_class_cells);n("usable",usable);n("close_error",uint64_t(closing.code));end();captured=inspected.terminal_count>0&&inspected.terminal_count<=8&&inspected.terminal_attempt==inspected.summary.last.ordinal&&inspected.summary.last.published;e=call.code!=errc::none&&call.code!=errc::resource_limit?call:closing;return usable&&!inspected.open&&(e.code==errc::none||e.code==errc::resource_limit)&&(s.publish?inspected.summary.last.published:inspected.summary.last.discarded);
}

} // namespace science379
