#include "rs_local_refinement_internal.hpp"
#include "rs_local_contributor_query_internal.hpp"
#include "rs_local_endpoint_decode_internal.hpp"
#include "rs_local_experiment_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
constexpr uint64_t payload_version=2,prepared_payload_version=3,continued_payload_version=4;
constexpr uint64_t enrichment_payload_version=5,enrichment_continued_version=6,enrichment_cells_count=19;
constexpr uint64_t prepared_fixed_cells=67,continued_fixed_cells=139,maximum_work=600000000000ULL,maximum_trials=12672320;
constexpr uint64_t allocation_header_bytes=2*sizeof(uint64_t);
struct metadata {
  bool trials_known{true},fork_present{},bound{};
  uint64_t acquisition_trials{};
  uint64_t legacy_attempts{};
  rs_local_fork_record fork{};rs_local_refinement_limits policy{};
  rs_local_refinement_summary summary{};
  rs_local_prepared_summary prepared{};
  rs_local_continuation_record continuation{};
  rs_local_enrichment_summary enrichment{};
  terminal_bank terminals{};
};
uint64_t minimum(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}

// The base traversal retains all83 v1 state cells after the wire version.
// It also permits actual, individually gated inspection before predicates.
template<class S,class D,class F> bool fork_cells(S& s,D& d,F&& f) noexcept {
  return f(s.parent_archive_bytes,d.parent_archive_bytes)&&f(s.parent_archive_checksum64,d.parent_archive_checksum64)&&
    f(s.parent_work_limit,d.parent_work_limit)&&f(s.parent_work_spent,d.parent_work_spent)&&
    f(s.parent_persistence_limit,d.parent_persistence_limit)&&f(s.parent_persistence_spent,d.parent_persistence_spent)&&
    f(s.parent_revision,d.parent_revision)&&f(s.parent_rng,d.parent_rng)&&f(s.parent_loci,d.parent_loci)&&
    f(s.parent_entries,d.parent_entries)&&f(s.extra_parent_work,d.extra_parent_work)&&f(s.added_work,d.added_work)&&
    f(s.import_work,d.import_work)&&f(s.parent_actual_trials,d.parent_actual_trials);
}
template<class S,class D,class F> bool summary_cells(S& s,D& d,F&& f) noexcept {
  if(!f(s.attempts,d.attempts)||!f(s.finished,d.finished)||!f(s.failures,d.failures)||!f(s.adoptions,d.adoptions)||
     !f(s.work,d.work)||!f(s.nni_attempted,d.nni_attempted)||!f(s.nni_completed,d.nni_completed)||
     !f(s.spr_attempted,d.spr_attempted)||!f(s.spr_completed,d.spr_completed)||
     !f(s.candidates_scored,d.candidates_scored)||!f(s.accepted_steps,d.accepted_steps)||
     !f(s.new_contexts,d.new_contexts)||!f(s.retired_ports,d.retired_ports)||!f(s.retired_contexts,d.retired_contexts))return false;
  auto& a=s.last;auto& b=d.last;
  return f(a.ordinal,b.ordinal)&&f(a.input_revision,b.input_revision)&&f(a.result_revision,b.result_revision)&&
    f(a.part,b.part)&&f(a.before_work,b.before_work)&&f(a.after_work,b.after_work)&&f(a.work,b.work)&&
    f(a.before_total,b.before_total)&&f(a.before_ua,b.before_ua)&&f(a.seed_total,b.seed_total)&&f(a.seed_ua,b.seed_ua)&&
    f(a.endpoint_total,b.endpoint_total)&&f(a.endpoint_ua,b.endpoint_ua)&&f(a.after_total,b.after_total)&&f(a.after_ua,b.after_ua)&&
    f(a.nni_attempted,b.nni_attempted)&&f(a.nni_completed,b.nni_completed)&&f(a.spr_attempted,b.spr_attempted)&&
    f(a.spr_completed,b.spr_completed)&&f(a.candidates_scored,b.candidates_scored)&&f(a.accepted_nni,b.accepted_nni)&&
    f(a.accepted_spr,b.accepted_spr)&&f(a.selected_endpoints,b.selected_endpoints)&&f(a.new_contexts,b.new_contexts)&&
    f(a.retired_ports,b.retired_ports)&&f(a.retired_contexts,b.retired_contexts)&&f(a.stop,b.stop)&&
    f(a.outcome,b.outcome)&&f(a.error_code,b.error_code)&&f(a.seed_kind,b.seed_kind)&&f(a.seed_identity,b.seed_identity)&&
    f(a.finished,b.finished)&&f(a.adopted,b.adopted)&&f(a.cancelled,b.cancelled)&&f(a.nni_plateau,b.nni_plateau)&&
    f(a.spr_plateau,b.spr_plateau)&&f(a.seed_ready,b.seed_ready)&&f(a.prefix_ready,b.prefix_ready)&&
    f(a.prefix_completed,b.prefix_completed)&&f(a.member_count,b.member_count)&&f(a.choice_count,b.choice_count)&&
    f(a.endpoint_choice_count,b.endpoint_choice_count)&&f(a.seed_key_words,b.seed_key_words)&&f(a.endpoint_key_words,b.endpoint_key_words);
}
template<class S,class D,class F> bool base_metadata_cells(S& s,D& d,F&& f) noexcept {
  if(!f(s.trials_known,d.trials_known)||!f(s.acquisition_trials,d.acquisition_trials)||
     !f(s.fork_present,d.fork_present)||!fork_cells(s.fork,d.fork,f)||!f(s.bound,d.bound))return false;
  auto& a=s.policy;auto& b=d.policy;
  return f(a.kernel.work.max_work,b.kernel.work.max_work)&&f(a.kernel.max_classes,b.kernel.max_classes)&&
    f(a.kernel.tile_classes,b.kernel.tile_classes)&&f(a.max_neighborhoods,b.max_neighborhoods)&&
    f(a.max_spr_escapes,b.max_spr_escapes)&&f(a.max_trials,b.max_trials)&&f(a.retain,b.retain)&&
    summary_cells(s.summary,d.summary,f);
}
template<class S,class D,class F> bool extension_cells(S& s,D& d,F&& f) noexcept {
  auto& a=s.summary;auto& b=d.summary;auto& x=a.last;auto& y=b.last;
  return f(s.legacy_attempts,d.legacy_attempts)&&f(a.generator_attempts,b.generator_attempts)&&
    f(a.constructions,b.constructions)&&f(a.duplicate_starts,b.duplicate_starts)&&f(a.generator_draws,b.generator_draws)&&
    f(a.generator_edits,b.generator_edits)&&f(a.seed_evaluations,b.seed_evaluations)&&
    f(x.generator_seed,y.generator_seed)&&f(x.generator_next_rng,y.generator_next_rng)&&f(x.generator_depth,y.generator_depth)&&
    f(x.generator_draws,y.generator_draws)&&f(x.generator_edits,y.generator_edits)&&f(x.constructions,y.constructions)&&
    f(x.duplicate_starts,y.duplicate_starts)&&f(x.seed_evaluations,y.seed_evaluations)&&f(x.required_groups,y.required_groups)&&
    f(x.structural_retention,y.structural_retention);
}
template<class S,class D,class F> bool prepared_cells(S& s,D& d,F&& f) noexcept {
  if(!f(s.attempts,d.attempts)||!f(s.finished,d.finished)||!f(s.failures,d.failures)||!f(s.discards,d.discards)||!f(s.adoptions,d.adoptions)||
     !f(s.work,d.work)||!f(s.candidates_scored,d.candidates_scored)||!f(s.seed_evaluations,d.seed_evaluations)||
     !f(s.starts_started,d.starts_started)||!f(s.starts_completed,d.starts_completed)||!f(s.accepted_nni,d.accepted_nni)||
     !f(s.accepted_spr,d.accepted_spr)||!f(s.retained,d.retained))return false;
  auto& a=s.last;auto& b=d.last;
  if(!(f(a.ordinal,b.ordinal)&&f(a.input_revision,b.input_revision)&&f(a.result_revision,b.result_revision)&&
    f(a.part,b.part)&&f(a.before_work,b.before_work)&&f(a.after_work,b.after_work)&&f(a.work,b.work)&&
    f(a.before_total,b.before_total)&&f(a.before_ua,b.before_ua)&&f(a.after_total,b.after_total)&&f(a.after_ua,b.after_ua)&&
    f(a.starts,b.starts)&&f(a.starts_started,b.starts_started)&&f(a.starts_completed,b.starts_completed)&&
    f(a.candidates_scored,b.candidates_scored)&&f(a.seed_evaluations,b.seed_evaluations)&&
    f(a.accepted_nni,b.accepted_nni)&&f(a.accepted_spr,b.accepted_spr)&&f(a.retained,b.retained)&&
    f(a.new_contexts,b.new_contexts)&&f(a.retired_ports,b.retired_ports)&&f(a.retired_contexts,b.retired_contexts)&&
    f(a.max_neighborhoods,b.max_neighborhoods)&&f(a.max_spr_escapes,b.max_spr_escapes)&&f(a.retain_limit,b.retain_limit)&&
    f(a.published,b.published)&&f(a.adopted,b.adopted)&&f(a.cancelled,b.cancelled)&&f(a.discarded,b.discarded)&&f(a.error_code,b.error_code)))return false;
  for(unsigned i=0;i<8;++i)if(!f(a.declared[i].kind,b.declared[i].kind)||
      !f(a.declared[i].generator_seed,b.declared[i].generator_seed)||!f(a.declared[i].generator_depth,b.declared[i].generator_depth))return false;
  return true;
}
bool empty_prepared(const rs_local_prepared_summary& value) noexcept {
  rs_local_prepared_summary zero{};bool empty=true;
  (void)prepared_cells(value,zero,[&](const auto& a,const auto& b) noexcept {if(a!=b)empty=false;return true;});
  for(unsigned i=0;i<8;++i)if(value.last.declared[i].terminal_attempt||value.last.declared[i].terminal_index)empty=false;
  return empty&&!value.spr_improving_prefixes&&!value.last.spr_improving_prefixes&&
    value.last.spr_policy==rs_local_prepared_spr_policy::best_complete;
}
template<class S,class D,class F> bool continuation_cells(S& s,D& d,F&& f) noexcept {
  return f(s.present,d.present)&&f(s.revision,d.revision)&&f(s.query_ordinal,d.query_ordinal)&&
    f(s.joint_trials,d.joint_trials)&&f(s.old_ceiling,d.old_ceiling)&&f(s.new_ceiling,d.new_ceiling)&&
    f(s.before_work,d.before_work)&&f(s.after_work,d.after_work)&&f(s.work,d.work);
}
template<class S,class D,class F> bool terminal_description(S& s,D& d,F&& f) noexcept {
  return f(s.declaration,d.declaration)&&f(s.seed_identity,d.seed_identity)&&f(s.generator_seed,d.generator_seed)&&
    f(s.generator_depth,d.generator_depth)&&f(s.generator_next_rng,d.generator_next_rng)&&
    f(s.generator_draws,d.generator_draws)&&f(s.generator_edits,d.generator_edits)&&f(s.members,d.members)&&
    f(s.key_words,d.key_words)&&f(s.total,d.total)&&f(s.ua,d.ua)&&f(s.seed_kind,d.seed_kind)&&f(s.stop,d.stop);
}
template<class S,class D,class F> bool continued_cells(S& s,D& d,F&& f) noexcept {
  if(!continuation_cells(s.continuation,d.continuation,f)||
     !f(s.summary.last.spr_improving_prefixes,d.summary.last.spr_improving_prefixes)||
     !f(s.prepared.spr_improving_prefixes,d.prepared.spr_improving_prefixes)||
     !f(s.prepared.last.spr_improving_prefixes,d.prepared.last.spr_improving_prefixes)||
     !f(s.prepared.last.spr_policy,d.prepared.last.spr_policy))return false;
  for(unsigned i=0;i<8;++i)if(!f(s.prepared.last.declared[i].terminal_attempt,d.prepared.last.declared[i].terminal_attempt)||
      !f(s.prepared.last.declared[i].terminal_index,d.prepared.last.declared[i].terminal_index))return false;
  auto& a=s.terminals;auto& b=d.terminals;
  if(!f(a.attempt,b.attempt)||!f(a.input_revision,b.input_revision)||!f(a.result_revision,b.result_revision)||
      !f(a.part,b.part)||!f(a.count,b.count)||!f(a.spr_policy,b.spr_policy))return false;
  for(unsigned i=0;i<8;++i)if(!terminal_description(a.entries[i].provenance,b.entries[i].provenance,f))return false;
  return true;
}
template<class S,class D,class F> bool enrichment_cells(S& s,D& d,F&& f) noexcept {
  auto& a=s.policy;auto& b=d.policy;
  return f(s.bound,d.bound)&&f(a.max_rounds,b.max_rounds)&&f(a.max_objectives,b.max_objectives)&&
    f(a.max_cells,b.max_cells)&&f(a.max_retained,b.max_retained)&&
    f(s.attempts,d.attempts)&&f(s.finished,d.finished)&&f(s.failures,d.failures)&&f(s.work,d.work)&&
    f(s.ordinary_objectives,d.ordinary_objectives)&&f(s.ordinary_cells,d.ordinary_cells)&&
    f(s.context_objectives,d.context_objectives)&&f(s.captured,d.captured)&&f(s.admitted,d.admitted)&&
    f(s.new_contexts,d.new_contexts)&&f(s.last_port,d.last_port)&&f(s.input_revision,d.input_revision)&&
    f(s.result_revision,d.result_revision)&&f(s.stop,d.stop);
}
bool empty_enrichment(const rs_local_enrichment_summary& value) noexcept {
  rs_local_enrichment_summary zero{};bool empty=true;
  (void)enrichment_cells(value,zero,[&](const auto& a,const auto& b) noexcept {if(a!=b)empty=false;return true;});
  return empty;
}
template<class S,class D,class F> bool metadata_cells(S& s,D& d,F&& f) noexcept {
  return base_metadata_cells(s,d,f)&&extension_cells(s,d,f)&&
    ((!s.continuation.present&&empty_prepared(s.prepared))||prepared_cells(s.prepared,d.prepared,f))&&
    (!s.continuation.present||continued_cells(s,d,f))&&
    (!s.enrichment.bound||enrichment_cells(s.enrichment,d.enrichment,f));
}
template<class T> bool inspect(const T& source,metadata& out,meter& work) noexcept {
  if(!source.enrichment.bound&&!empty_enrichment(source.enrichment))
    return fail(work.err,errc::invalid_graph,0,"unbound enrichment source has hidden history or policy");
  return metadata_cells(source,out,[&](const auto& a,auto& b) noexcept {
    if(!work.take())return false;
    b=a;return true;
  });
}
bool empty_summary(const rs_local_refinement_summary& value) noexcept {
  rs_local_refinement_summary zero{};bool empty=true;
  (void)summary_cells(value,zero,[&](const auto& a,const auto& b) noexcept {if(a!=b)empty=false;return true;});
  const auto& r=value.last;
  return empty&&!value.generator_attempts&&!value.constructions&&!value.duplicate_starts&&!value.generator_draws&&
    !value.generator_edits&&!value.seed_evaluations&&!r.generator_seed&&!r.generator_next_rng&&!r.generator_depth&&
    !r.generator_draws&&!r.generator_edits&&!r.constructions&&!r.duplicate_starts&&!r.seed_evaluations&&!r.required_groups&&!r.structural_retention&&
    !r.spr_improving_prefixes;
}
bool empty_fork(const rs_local_fork_record& value) noexcept {
  rs_local_fork_record zero{};bool empty=true;
  (void)fork_cells(value,zero,[&](const auto& a,const auto& b) noexcept {if(a!=b)empty=false;return true;});
  return empty;
}
bool empty_arrays(const refinement_state& value) noexcept {
  return value.members.empty()&&value.seed_word.empty()&&value.endpoint_word.empty()&&
    value.seed_key.empty()&&value.endpoint_key.empty();
}
bool policy_valid(const rs_local_refinement_limits& p,const values& model,const epoch& cursor) noexcept {
  const auto& held=model.limits.kernel;const auto& acquisition=cursor.policy.search.local.kernel;
  return p.kernel.work.max_work&&p.kernel.work.max_work<=minimum(minimum(maximum_work,cursor.acquisition.limit),
      minimum(held.work.max_work,acquisition.work.max_work))&&
    p.kernel.max_classes&&p.kernel.max_classes<=minimum(held.max_classes,acquisition.max_classes)&&
    p.kernel.tile_classes&&p.kernel.tile_classes<=minimum(64,minimum(held.tile_classes,acquisition.tile_classes))&&
    p.max_neighborhoods&&p.max_neighborhoods<=64&&p.max_spr_escapes<=3&&
    p.max_trials&&p.max_trials<=maximum_trials&&p.retain&&p.retain<=2;
}
bool continued_valid(const metadata& value,const values& model,const epoch& cursor,const query_state& queries,
    uint64_t joint,meter& work,error& err) noexcept {
  const bool continued=cursor.policy.experiment==rs_locus_experiment_kind::continued_large;
  const auto& a=value.continuation;const auto& bank=value.terminals;
  // Old payloads have no extension cells and their admitted operations cannot
  // create them. Keep their numerical and codec work path literal.
  if(!continued)return true;
  if(!work.take())return false;
  uint64_t after{};
  if(!a.present||!value.trials_known||value.fork_present||!a.revision||a.revision>model.revision||
     !a.query_ordinal||a.query_ordinal>queries.summary.attempts||
     a.old_ceiling>maximum_trials||a.joint_trials!=a.old_ceiling||joint<a.joint_trials||
     a.new_ceiling<=a.old_ceiling||a.new_ceiling!=cursor.policy.search.local.max_trials||
     a.new_ceiling>experiment_profile(cursor.policy.experiment).trial_ceiling||
     a.work!=continuation_control_cells||!checked_add(a.before_work,a.work,after)||
     after!=a.after_work||after>cursor.acquisition.spent)
    return fail(err,errc::invalid_graph,a.query_ordinal,"continued refinement admission is inconsistent");
  const auto& p=value.prepared;const auto& last=p.last;
  uint64_t starts{},prefixes{},last_prefixes{};
  if(!work.take())return false;
  if(!checked_mul(p.attempts,8,starts)||!checked_mul(starts,128,prefixes)||
     !checked_mul(last.starts_started,last.max_spr_escapes,last_prefixes)||
     p.spr_improving_prefixes>prefixes||last.spr_improving_prefixes>p.spr_improving_prefixes||
     last.spr_improving_prefixes>last_prefixes||
     uint64_t(last.spr_policy)>uint64_t(rs_local_prepared_spr_policy::first_improving_cut)||
     (last.spr_policy==rs_local_prepared_spr_policy::best_complete&&last.spr_improving_prefixes)||
     value.summary.last.spr_improving_prefixes)
    return fail(err,errc::invalid_graph,p.attempts,"continued SPR scope metadata is inconsistent");
  if(!work.take())return false;
  if(bank.count>8||uint64_t(bank.spr_policy)>uint64_t(rs_local_prepared_spr_policy::first_improving_cut))
    return fail(err,errc::invalid_graph,bank.count,"prepared terminal bank exceeds its finite shape");
  if(!bank.attempt){
    if(bank.count||bank.input_revision||bank.result_revision||bank.part||bank.spr_policy!=rs_local_prepared_spr_policy::best_complete)
      return fail(err,errc::invalid_graph,0,"empty prepared terminal bank has hidden provenance");
  }else if(bank.attempt>p.attempts||!p.finished||!bank.input_revision||
      bank.input_revision>bank.result_revision||bank.result_revision>model.revision||bank.part>=cursor.part_keys.size()||
      (bank.attempt==last.ordinal&&(!last.published||bank.input_revision!=last.input_revision||
        bank.result_revision!=last.result_revision||bank.part!=last.part||bank.spr_policy!=last.spr_policy)))
    return fail(err,errc::invalid_graph,bank.attempt,"prepared terminal bank publication provenance is inconsistent");
  for(unsigned i=0;i<8;++i){const auto& d=bank.entries[i].provenance;
    if(!work.take())return false;
    if(i>=bank.count){rs_local_prepared_terminal zero{};bool empty=true;
      if(!terminal_description(d,zero,[&](const auto& x,const auto& y) noexcept {
        if(!work.take())return false;
        if(x!=y)empty=false;
        return true;
      }))return false;
      if(!empty)return fail(err,errc::invalid_graph,i,"unused terminal bank row has hidden provenance");
      continue;
    }
    uint64_t twice{},words{};
    if(d.declaration>=8||(i&&bank.entries[i-1].provenance.declaration>=d.declaration)||
       (bank.attempt==last.ordinal&&d.declaration>=last.starts)||d.members<101||d.members>1300||d.members>=cursor.original_leaves||
       d.members!=cursor.part_keys[size_t(bank.part)].count||
       !checked_mul(d.members,2,twice)||!checked_mul(twice-1,2,words)||d.key_words!=words||d.ua>d.total||
       uint64_t(d.stop)>=uint64_t(rs_local_refinement_stop::cancelled)||
       (d.seed_kind!=rs_local_refinement_seed_kind::current&&d.seed_kind!=rs_local_refinement_seed_kind::independent&&
        d.seed_kind!=rs_local_refinement_seed_kind::perturbed&&d.seed_kind!=rs_local_refinement_seed_kind::prepared_terminal))
      return fail(err,errc::invalid_graph,i,"prepared terminal structure/provenance shape is invalid");
    const bool generated=d.seed_kind==rs_local_refinement_seed_kind::independent||d.seed_kind==rs_local_refinement_seed_kind::perturbed;
    if(!work.take())return false;
    if(generated?(d.seed_identity||d.generator_draws>p.work||d.generator_edits>64||
        d.generator_next_rng!=d.generator_seed+uint64_t{0x9e3779b97f4a7c15ULL}*d.generator_draws||
        (d.seed_kind==rs_local_refinement_seed_kind::independent?(d.generator_depth||d.generator_edits):
          (!d.generator_depth||d.generator_depth>64||d.generator_edits>d.generator_depth))):
        (d.generator_seed||d.generator_depth||d.generator_next_rng||d.generator_draws||d.generator_edits||
          (d.seed_kind==rs_local_refinement_seed_kind::current?bool(d.seed_identity):
            !d.seed_identity||d.seed_identity>=bank.attempt)))
      return fail(err,errc::invalid_graph,i,"prepared terminal generator/start provenance is inconsistent");
  }
  return true;
}
bool fixed_valid(const metadata& value,const values& model,const epoch& cursor,const query_state& queries,
    uint64_t total,uint64_t ua,meter& work,error& err) noexcept {
  const auto cumulative_ceiling=experiment_cumulative_ceiling(cursor.policy.experiment);
  if(!model.revision||!model.leaves||model.leaves!=cursor.original_leaves||ua>total||
     !cursor.acquisition.limit||cursor.acquisition.limit>cumulative_ceiling||cursor.acquisition.spent>cursor.acquisition.limit||
     !cursor.persistence.limit||cursor.persistence.limit>cumulative_ceiling||cursor.persistence.spent>cursor.persistence.limit)
    return fail(err,errc::invalid_graph,0,"refinement metadata lacks a valid current boundary");
  const auto& s=value.summary;const auto& r=s.last;
  uint64_t joint{},combined_work{};
  if(!work.take())return false;
  if(!checked_add(s.work,queries.summary.work,combined_work)||!checked_add(combined_work,value.prepared.work,combined_work)||combined_work>cursor.acquisition.spent||
     !checked_add(value.acquisition_trials,s.candidates_scored,joint)||!checked_add(joint,s.seed_evaluations,joint)||joint>experiment_joint_ceiling(cursor.policy,false)||
     (value.trials_known?value.acquisition_trials<cursor.moves:value.acquisition_trials||s.attempts||value.fork_present))
    return fail(err,errc::invalid_graph,r.ordinal,"refinement cumulative WORK or actual trials are inconsistent");
  const auto& e=value.enrichment;
  if(e.bound){uint64_t calls{},minimum_work{},context_bound{};
    if(!e.policy.max_rounds||!e.policy.max_objectives||!e.policy.max_cells||!e.policy.max_retained||
       !e.attempts||e.attempts>e.policy.max_rounds||!checked_add(e.finished,e.failures,calls)||calls!=e.attempts||
       e.ordinary_objectives>e.policy.max_objectives||e.admitted>e.captured||e.captured>e.policy.max_retained||
       !checked_mul(e.attempts,19,minimum_work)||e.work<minimum_work||
       !checked_add(e.captured,e.attempts,context_bound)||e.context_objectives>context_bound||
       e.captured>e.work||e.context_objectives>e.work||e.new_contexts>e.work||
       (e.result_revision==model.revision&&e.last_port>=model.ports.size())||!e.input_revision||e.input_revision>e.result_revision||
       e.result_revision>model.revision||e.stop==rs_local_enrichment_stop::none||
       uint64_t(e.stop)>uint64_t(rs_local_enrichment_stop::invalid)||
       !checked_add(combined_work,e.work,combined_work)||combined_work>cursor.acquisition.spent)
      return fail(err,errc::invalid_graph,e.attempts,"ordinary enrichment cumulative history is inconsistent");
  }else if(e.attempts||e.finished||e.failures||e.work||e.ordinary_objectives||e.ordinary_cells||e.context_objectives||
      e.captured||e.admitted||e.new_contexts||e.last_port||e.input_revision||e.result_revision||e.stop!=rs_local_enrichment_stop::none)
    return fail(err,errc::invalid_graph,0,"unbound ordinary enrichment has hidden history");
  if(!continued_valid(value,model,cursor,queries,joint,work,err)||
     (value.continuation.present&&(!checked_add(combined_work,value.continuation.work,combined_work)||combined_work>cursor.acquisition.spent)))
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"continued control WORK is inconsistent");
  const auto& p=value.prepared;const auto& q=p.last;uint64_t boundaries{},prepared_trials{},prepared_after{},prepared_accepts{},max_accepts{},max_retained{},max_starts{},minimum_prepared_work{};
  if(!p.attempts){if(!empty_prepared(p))return fail(err,errc::invalid_graph,0,"empty prepared history is not canonical");}
  else if(!checked_add(p.finished,p.failures,boundaries)||!checked_add(boundaries,p.discards,boundaries)||boundaries!=p.attempts||p.adoptions>p.finished||
      !checked_add(p.candidates_scored,p.seed_evaluations,prepared_trials)||prepared_trials>value.acquisition_trials||
      !checked_mul(p.attempts,8,max_starts)||p.starts_started>max_starts||p.starts_completed>p.starts_started||p.seed_evaluations>p.starts_started||
      !checked_mul(max_starts,512,max_accepts)||!checked_add(p.accepted_nni,p.accepted_spr,prepared_accepts)||prepared_accepts>max_accepts||
      !checked_mul(p.attempts,16,max_retained)||p.retained>max_retained||
      !checked_mul(p.attempts,96,minimum_prepared_work)||p.work<minimum_prepared_work||
      q.ordinal!=p.attempts||!q.input_revision||q.input_revision>q.result_revision||q.result_revision>model.revision||
      (q.part>=cursor.part_keys.size()&&(q.part!=none||q.published||q.discarded||q.starts_started))||
      !q.starts||q.starts>8||q.starts_started>q.starts||q.starts_completed>q.starts_started||q.seed_evaluations>q.starts_started||
      !q.max_neighborhoods||q.max_neighborhoods>512||q.max_spr_escapes>128||!q.retain_limit||q.retain_limit>16||q.retained>q.retain_limit||
      !value.trials_known||q.work<96||q.work>p.work||p.work>cursor.acquisition.spent||!checked_add(q.before_work,q.work,prepared_after)||prepared_after!=q.after_work||q.after_work>cursor.acquisition.spent||
      p.work-q.work>q.before_work||q.candidates_scored>p.candidates_scored||q.seed_evaluations>p.seed_evaluations||
      q.starts_started>p.starts_started||q.starts_completed>p.starts_completed||q.retained>p.retained||
      q.accepted_nni>p.accepted_nni||q.accepted_spr>p.accepted_spr||q.before_ua>q.before_total||q.after_ua>q.after_total||
      uint64_t(q.error_code)>uint64_t(errc::invalid_graph)||(q.published||q.discarded)!=(q.error_code==errc::none)||
      (q.published?(!p.finished||q.cancelled||q.discarded):(q.discarded?(!p.discards||q.cancelled):!p.failures))||
      (q.published?(!q.retained||!q.seed_evaluations):(q.result_revision!=q.input_revision))||
      (!q.published&&(q.adopted||q.new_contexts||q.retired_ports||q.retired_contexts))||
      (q.adopted?(!p.adoptions||q.after_total>=q.before_total):(q.after_total!=q.before_total||q.after_ua!=q.before_ua)))
    return fail(err,errc::invalid_graph,q.ordinal,"prepared refinement completed history is inconsistent");
  if(p.attempts){
    const auto prior=p.attempts-1,prior_starts=p.starts_started-q.starts_started;
    uint64_t prior_start_bound{},prior_edit_bound{},prior_retained_bound{},last_edit_bound{},last_edits{};
    if(!checked_mul(prior,8,prior_start_bound)||prior_starts>prior_start_bound||
       p.starts_completed-q.starts_completed>prior_starts||p.seed_evaluations-q.seed_evaluations>prior_starts||
       !checked_mul(prior_starts,512,prior_edit_bound)||
       p.accepted_nni-q.accepted_nni>prior_edit_bound||
       p.accepted_spr-q.accepted_spr>prior_edit_bound-(p.accepted_nni-q.accepted_nni)||
       !checked_mul(prior,16,prior_retained_bound)||p.retained-q.retained>prior_retained_bound||
       !checked_mul(q.starts_started,q.max_neighborhoods,last_edit_bound)||
       !checked_add(q.accepted_nni,q.accepted_spr,last_edits)||last_edits>last_edit_bound||
       p.work-q.work<minimum_prepared_work-96)
      return fail(err,errc::invalid_graph,q.ordinal,"prepared aggregate-minus-LAST history is impossible");
  }
  if(p.attempts)for(unsigned i=0;i<8;++i){const auto& declared=q.declared[i];
    if(i>=q.starts){if(declared.kind!=rs_local_refinement_seed_kind::current||declared.generator_seed||declared.generator_depth||declared.terminal_attempt||declared.terminal_index)
      return fail(err,errc::invalid_graph,i,"prepared history has an undeclared start");}
    else if(declared.kind==rs_local_refinement_seed_kind::prepared_terminal?
        (cursor.policy.experiment!=rs_locus_experiment_kind::continued_large||declared.generator_seed||declared.generator_depth||
          !declared.terminal_attempt||declared.terminal_attempt>=q.ordinal||declared.terminal_index>=8):
        (declared.terminal_attempt||declared.terminal_index||
        (declared.kind==rs_local_refinement_seed_kind::current?(declared.generator_seed||declared.generator_depth):
        declared.kind==rs_local_refinement_seed_kind::independent?bool(declared.generator_depth):
        declared.kind!=rs_local_refinement_seed_kind::perturbed||!declared.generator_depth||declared.generator_depth>64)))
      return fail(err,errc::invalid_graph,i,"prepared history start declaration is invalid");
  }
  if(!value.fork_present){
    if(!empty_fork(value.fork))return fail(err,errc::invalid_graph,0,"absent refinement fork has hidden lineage");
  }else{
    const auto& f=value.fork;uint64_t limit{},spent{},persisted{},parent_moves{};
    if(experiment_profile(cursor.policy.experiment).large||!value.trials_known||!f.parent_archive_bytes||!f.parent_work_limit||f.parent_work_limit>maximum_work||
       f.parent_work_spent>f.parent_work_limit||!f.parent_persistence_limit||f.parent_persistence_limit>maximum_work||
       f.parent_persistence_spent>f.parent_persistence_limit||!f.added_work||
       !checked_add(f.parent_work_limit,f.added_work,limit)||limit>maximum_work||limit!=cursor.acquisition.limit||
       f.parent_persistence_limit!=cursor.persistence.limit||!checked_add(f.parent_work_spent,f.extra_parent_work,spent)||
       spent>f.parent_work_limit||spent>cursor.acquisition.spent||
       f.import_work<18||!checked_add(f.parent_persistence_spent,f.import_work,persisted)||persisted>cursor.persistence.spent||
       !f.parent_revision||f.parent_revision>model.revision||f.parent_loci>cursor.rows.size()||
       f.parent_actual_trials>maximum_trials||f.parent_actual_trials>joint)
      return fail(err,errc::invalid_graph,0,"refinement fork inclusive lineage is inconsistent");
    uint64_t rng=cursor.initial_rng;
    for(uint64_t i=0;i<f.parent_loci;++i){
      if(!work.take(2))return false;
      const auto& row=cursor.rows[size_t(i)];rng=row.next_rng;
      if(!checked_add(parent_moves,row.moves,parent_moves))
        return fail(err,errc::overflow,i,"refinement parent trial prefix overflows");
    }
    if(f.parent_rng!=rng||f.parent_actual_trials<parent_moves)
      return fail(err,errc::invalid_graph,f.parent_loci,"refinement fork differs from its literal epoch prefix");
  }
  if(!s.attempts){
    if(value.bound||value.legacy_attempts||!empty_summary(s))return fail(err,errc::invalid_graph,0,"empty refinement history is not canonical");
    return true;
  }
  uint64_t terminal{},after{},attempted{},completed{},accepted{},aggregate_attempted{},aggregate_completed{},attempt_bound{},spr_bound{},terminal_work{},old_work{},new_work{},last_trials{};
  if(value.legacy_attempts>s.attempts||!checked_mul(value.legacy_attempts,refinement_legacy_terminal_cells,old_work)||
     !checked_mul(s.attempts-value.legacy_attempts,refinement_terminal_cells,new_work)||!checked_add(old_work,new_work,terminal_work))
    return fail(err,errc::invalid_graph,r.ordinal,"refinement legacy/new terminal history is invalid");
  const auto last_terminal=r.ordinal<=value.legacy_attempts?refinement_legacy_terminal_cells:refinement_terminal_cells;
  if(!value.bound||!policy_valid(value.policy,model,cursor)||!checked_add(s.finished,s.failures,terminal)||terminal!=s.attempts||
     s.adoptions>s.finished||s.nni_completed>s.nni_attempted||s.spr_completed>s.spr_attempted||
     !checked_add(s.nni_attempted,s.spr_attempted,aggregate_attempted)||
     !checked_add(s.nni_completed,s.spr_completed,aggregate_completed)||s.accepted_steps>aggregate_completed||
     !checked_mul(s.attempts,64,attempt_bound)||aggregate_attempted>attempt_bound||
     !checked_mul(s.attempts,3,spr_bound)||s.spr_attempted>spr_bound||
     s.work<terminal_work||
     r.ordinal!=s.attempts||!r.input_revision||r.input_revision>r.result_revision||r.result_revision>model.revision||
     r.work<last_terminal||r.work>value.policy.kernel.work.max_work||
     !checked_add(r.before_work,r.work,after)||after!=r.after_work||r.after_work>cursor.acquisition.spent||
     r.work>s.work||s.work>r.after_work||s.work-r.work>r.before_work||
     r.before_ua>r.before_total||r.seed_ua>r.seed_total||r.endpoint_ua>r.endpoint_total||r.after_ua>r.after_total||
     r.nni_attempted>s.nni_attempted||r.nni_completed>s.nni_completed||r.spr_attempted>s.spr_attempted||r.spr_completed>s.spr_completed||
     r.candidates_scored>s.candidates_scored||r.new_contexts>s.new_contexts||r.retired_ports>s.retired_ports||r.retired_contexts>s.retired_contexts||
     r.nni_completed>r.nni_attempted||r.spr_completed>r.spr_attempted||
     !checked_add(r.nni_attempted,r.spr_attempted,attempted)||attempted>value.policy.max_neighborhoods||
     r.spr_attempted>value.policy.max_spr_escapes||!checked_add(r.candidates_scored,r.seed_evaluations,last_trials)||last_trials>value.policy.max_trials||
     !checked_add(r.nni_completed,r.spr_completed,completed)||
     !checked_add(r.accepted_nni,r.accepted_spr,accepted)||accepted>s.accepted_steps||accepted>completed||
     r.accepted_nni>r.nni_completed||r.accepted_spr>r.spr_completed||r.selected_endpoints>value.policy.retain||
     uint64_t(r.stop)>uint64_t(rs_local_refinement_stop::invalid)||
     uint64_t(r.outcome)>uint64_t(rs_local_refinement_outcome::retained_incomplete)||
     uint64_t(r.error_code)>uint64_t(errc::invalid_graph)||uint64_t(r.seed_kind)>uint64_t(rs_local_refinement_seed_kind::perturbed)||
     (r.nni_plateau&&!r.nni_completed)||(r.spr_plateau&&!r.spr_completed)||
     (r.prefix_completed&&(!r.prefix_ready||!completed)))
    return fail(err,errc::invalid_graph,r.ordinal,"refinement policy or terminal lineage is inconsistent");
  const bool generated=r.seed_kind==rs_local_refinement_seed_kind::independent||r.seed_kind==rs_local_refinement_seed_kind::perturbed;
  if(s.generator_attempts>s.attempts-value.legacy_attempts||s.constructions>s.generator_attempts||s.duplicate_starts>s.constructions||
     s.seed_evaluations>s.constructions||r.constructions>1||r.duplicate_starts>r.constructions||r.seed_evaluations>r.constructions||
     r.constructions>s.constructions||r.duplicate_starts>s.duplicate_starts||r.seed_evaluations>s.seed_evaluations||
     r.generator_draws>s.generator_draws||r.generator_edits>s.generator_edits||r.generator_draws>r.work||
     r.generator_edits>r.work||r.required_groups>r.work||
     r.structural_retention!=generated||(generated&&(!s.generator_attempts||r.ordinal<=value.legacy_attempts||r.seed_identity||
       (r.seed_kind==rs_local_refinement_seed_kind::independent?(r.generator_depth||r.generator_edits):
        (!r.generator_depth||r.generator_depth>64||r.generator_edits>r.generator_depth))))||
     (!generated&&(r.generator_seed||r.generator_next_rng||r.generator_depth||r.generator_draws||r.generator_edits||
       r.constructions||r.duplicate_starts||r.seed_evaluations||r.required_groups)))
    return fail(err,errc::invalid_graph,r.ordinal,"refinement generator provenance is inconsistent");
  // The checks above make each subtraction safe. LAST consumes one new call
  // when the legacy prefix has ended; its actual contributions cannot also
  // supply an earlier call's generator history.
  const auto new_attempts=s.attempts-value.legacy_attempts;
  const auto prior_new=new_attempts?new_attempts-1:0;
  const auto prior_generated=s.generator_attempts-uint64_t(generated);
  const auto prior_constructions=s.constructions-r.constructions;
  const auto prior_duplicates=s.duplicate_starts-r.duplicate_starts;
  const auto prior_evaluations=s.seed_evaluations-r.seed_evaluations;
  const auto prior_draws=s.generator_draws-r.generator_draws;
  const auto prior_edits=s.generator_edits-r.generator_edits;
  const auto prior_work=s.work-r.work;
  uint64_t prior_edit_limit{};
  if(prior_generated>prior_new||prior_constructions>prior_generated||
     prior_duplicates>prior_constructions||prior_evaluations>prior_constructions||
     (!prior_generated&&(prior_draws||prior_edits))||prior_draws>prior_work||prior_edits>prior_work||
     !checked_mul(prior_generated,uint64_t{64},prior_edit_limit)||prior_edits>prior_edit_limit||
     (r.constructions&&!r.required_groups))
    return fail(err,errc::invalid_graph,r.ordinal,"refinement generator provenance is inconsistent");
  if(generated&&(r.generator_next_rng!=r.generator_seed+uint64_t{0x9e3779b97f4a7c15ULL}*r.generator_draws||
      r.required_groups>model.leaves||(r.seed_ready&&(!r.constructions||!r.seed_evaluations))))
    return fail(err,errc::invalid_graph,r.ordinal,"refinement generated seed lacks complete provenance");
  if(r.result_revision==model.revision&&(r.after_total!=total||r.after_ua!=ua))
    return fail(err,errc::invalid_graph,r.ordinal,"refinement terminal whole objective differs from current carrier");
  if(r.finished){
    const bool plateau=r.stop==rs_local_refinement_stop::nni_plateau||r.stop==rs_local_refinement_stop::spr_plateau||
      r.stop==rs_local_refinement_stop::no_eligible;
    const bool bounded=r.stop==rs_local_refinement_stop::neighborhood_limit||r.stop==rs_local_refinement_stop::spr_limit||
      r.stop==rs_local_refinement_stop::trial_limit||r.stop==rs_local_refinement_stop::work_limit||r.stop==rs_local_refinement_stop::key_limit;
    if(!s.finished||r.error_code!=errc::none||r.cancelled||!r.seed_ready||!r.prefix_ready||!r.selected_endpoints||
       (r.outcome==rs_local_refinement_outcome::complete?!plateau:
         r.outcome!=rs_local_refinement_outcome::retained_incomplete||!bounded))
      return fail(err,errc::invalid_graph,r.ordinal,"finished refinement lacks a complete certified endpoint");
  }else if(!s.failures||r.outcome!=rs_local_refinement_outcome::unavailable||r.error_code==errc::none||r.adopted||
      r.stop==rs_local_refinement_stop::none||r.cancelled!=(r.stop==rs_local_refinement_stop::cancelled)||
      r.result_revision!=r.input_revision||r.endpoint_choice_count)
    return fail(err,errc::invalid_graph,r.ordinal,"failed refinement has a current authoritative endpoint");
  if(r.adopted){
    if(!r.finished||!s.adoptions||r.result_revision<=r.input_revision||r.endpoint_total>=r.before_total||
       r.after_total!=r.endpoint_total||r.after_ua!=r.endpoint_ua)
      return fail(err,errc::invalid_graph,r.ordinal,"refinement adoption is not a strict whole transition");
  }else if(r.after_total!=r.before_total||r.after_ua!=r.before_ua)
    return fail(err,errc::invalid_graph,r.ordinal,"nonadopted refinement changed the whole objective");
  if((r.seed_kind==rs_local_refinement_seed_kind::current||r.seed_kind==rs_local_refinement_seed_kind::complete_word)&&r.seed_identity)
    return fail(err,errc::invalid_graph,r.ordinal,"refinement seed has an undeclared selector identity");
  if(r.seed_kind==rs_local_refinement_seed_kind::last&&r.seed_ready&&(!r.seed_identity||r.seed_identity>=r.ordinal))
    return fail(err,errc::invalid_graph,r.ordinal,"refinement last seed does not name earlier LAST metadata");
  if(r.seed_kind==rs_local_refinement_seed_kind::root_selector&&r.seed_ready&&
      r.seed_identity>=minimum(100000,model.limits.max_derivations))
    return fail(err,errc::invalid_graph,r.seed_identity,"refinement historical local selector exceeds its finite bound");
  return true;
}
bool shape_valid(const metadata& value,const values& model,const epoch& cursor,error& err) noexcept {
  const auto& r=value.summary.last;const auto ports=uint64_t(cursor.part_keys.size());
  if(r.choice_count>ports||r.endpoint_choice_count>ports||
     (value.summary.attempts&&r.part!=none&&r.part>=ports))
    return fail(err,errc::invalid_graph,r.part,"refinement historical PLAN coordinate exceeds its initial bound");
  if(!r.seed_ready){
    if(r.member_count||r.choice_count||r.seed_key_words||r.endpoint_choice_count||r.endpoint_key_words||r.prefix_ready||
       r.prefix_completed||r.seed_total||r.seed_ua||r.endpoint_total||r.endpoint_ua)
      return fail(err,errc::invalid_graph,r.ordinal,"unready refinement seed claims complete identity values");
    return true;
  }
  uint64_t nodes{},words{};
  if(!model.band.min_leaves||model.band.min_leaves>model.band.max_leaves||
     r.member_count<model.band.min_leaves||r.member_count>model.band.max_leaves||r.member_count>=model.leaves||
     !r.choice_count||r.part==none||r.part>=ports||!checked_mul(r.member_count,2,nodes)||!nodes||
     !checked_mul(nodes-1,2,words)||r.seed_key_words!=words)
    return fail(err,errc::invalid_graph,r.ordinal,"refinement seed binary/member geometry is invalid");
  if(r.prefix_ready){
    if(r.endpoint_key_words!=words||(r.finished?!r.endpoint_choice_count:r.endpoint_choice_count!=0))
      return fail(err,errc::invalid_graph,r.ordinal,"refinement prefix identity extent is invalid");
  }else if(r.endpoint_choice_count||r.endpoint_key_words||r.endpoint_total||r.endpoint_ua||r.finished)
    return fail(err,errc::invalid_graph,r.ordinal,"unready refinement prefix claims complete endpoint values");
  return true;
}
bool scalar_extent(const rs_local_refinement_record& r,uint64_t& words,error& err) noexcept {
  uint64_t seed{},endpoint{};
  words=r.member_count;
  return (checked_mul(r.choice_count,4,seed)&&checked_mul(r.endpoint_choice_count,4,endpoint)&&
    checked_add(words,seed,words)&&checked_add(words,endpoint,words)&&
    checked_add(words,r.seed_key_words,words)&&checked_add(words,r.endpoint_key_words,words))||
    fail(err,errc::overflow,r.ordinal,"refinement payload scalar extent overflows");
}
template<class T> bool allocation_charge(uint64_t count,uint64_t& sum,error& err) noexcept {
  if(!count)return true;
  uint64_t bytes{};
  return (count<=__SIZE_MAX__/sizeof(T)&&checked_mul(count,sizeof(T),bytes)&&
    checked_add(bytes,allocation_header_bytes,bytes)&&checked_add(sum,bytes,sum))||
    fail(err,errc::overflow,count,"refinement decoded allocation extent overflows");
}
bool allocation_valid(const rs_local_refinement_record& r,memory_budget& memory,error& err) noexcept {
  uint64_t bytes{};
  if(!allocation_charge<uint64_t>(r.member_count,bytes,err)||!allocation_charge<rs_conditional_chart_choice>(r.choice_count,bytes,err)||
     !allocation_charge<rs_conditional_chart_choice>(r.endpoint_choice_count,bytes,err)||
     !allocation_charge<uint64_t>(r.seed_key_words,bytes,err)||!allocation_charge<uint64_t>(r.endpoint_key_words,bytes,err))return false;
  return (memory.current()<=memory.limit()&&bytes<=memory.limit()-memory.current())||
    fail(err,errc::resource_limit,bytes,"refinement decoded banks exceed their controller role");
}
bool word_valid(const buffer<rs_conditional_chart_choice>& word,const values& model,const epoch& cursor,
    memory_budget& query,meter& work,error& err) noexcept {
  if(word.empty())return true;
  buffer<uint8_t> seen{query,true};
  if(!work.take(0)||!seen.reserve(cursor.part_keys.size(),err))return false;
  for(size_t i=0;i<cursor.part_keys.size();++i){
    if(!work.take()||!seen.push(0,err))return false;
    query.note_copy(sizeof(uint8_t));
  }
  const auto partitions=minimum(100000,model.limits.max_derivations),options=minimum(64,model.limits.max_options);
  for(size_t i=0;i<word.size();++i){
    rs_conditional_chart_choice choice{};
    const auto& source=word[i];
    if(!work.take())return false;
    choice.port=source.port;
    if(!work.take())return false;
    choice.partition=source.partition;
    if(!work.take())return false;
    choice.left=source.left;
    if(!work.take())return false;
    choice.right=source.right;
    if(choice.port>=seen.size()||choice.partition>=partitions||choice.left>=options||choice.right>=options||seen[size_t(choice.port)])
      return fail(err,errc::invalid_graph,i,"refinement historical word coordinate is repeated or out of range");
    if(!work.take())return false;
    seen[size_t(choice.port)]=1;query.note_copy(sizeof(uint8_t));
  }
  return true;
}
bool absorb(uint64_t used,bool cancelled,rs_context_limits limits,metrics& report,error& err) noexcept {
  report.cancelled|=cancelled;
  if(report.work>limits.work.max_work||used>limits.work.max_work-report.work)
    return fail(err,errc::overflow,report.work,"refinement validation exceeded remaining WORK");
  report.work+=used;return true;
}
rs_context_limits remaining(rs_context_limits limits,uint64_t used) noexcept {
  limits.work.max_work=used<=limits.work.max_work?limits.work.max_work-used:0;return limits;
}
bool decode(const buffer<uint64_t>& key,const buffer<uint64_t>& members,memory_budget& query,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  rs_materialize_detail::tree tree{query};uint64_t used{};bool cancelled{};
  const bool done=rs_local_endpoint_detail::decode_key({key.data(),key.size()},{members.data(),members.size()},
    tree,query,remaining(limits,report.work),used,cancelled,err);
  return absorb(used,cancelled,limits,report,err)&&done;
}
bool current_word(const refinement_state& value,const values& model,memory_budget& query,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  meter work{limits,report.work,report.cancelled,err};uint64_t root=none;
  // Relocate by complete owned geometry once, separately from the linear key
  // stream. Current ordinals may have changed after optional retirement.
  for(size_t i=0;i<model.ports.size();++i){
    if(!work.take())return false;
    const auto members=model.ports[i].members;
    if(members.count!=value.members.size())continue;
    ogi::span<const uint64_t> candidate{};
    if(!member_view(model,members,candidate,err))return false;
    bool equal=true;
    for(size_t j=0;j<candidate.size();++j){
      if(!work.take())return false;
      if(candidate[j]!=value.members[j])equal=false;
    }
    if(equal){
      if(root!=none)return fail(err,errc::invalid_graph,i,"refinement current member key names two PLAN roots");
      root=i;
    }
  }
  if(root==none)return fail(err,errc::invalid_graph,0,"refinement current endpoint member key has retired");
  metrics checked{};
  const bool done=refinement_word_key(model,root,{value.endpoint_word.data(),value.endpoint_word.size()},
    {value.members.data(),value.members.size()},{value.endpoint_key.data(),value.endpoint_key.size()},nullptr,
    query,remaining(limits,report.work),checked,err);
  return absorb(checked.work,checked.cancelled,limits,report,err)&&done;
}
bool finish_copies(memory_budget& memory,uint64_t began,metrics& report,error& err) noexcept {
  const auto now=memory.tracked_copy_bytes();
  return (now>=began&&checked_add(report.copy_bytes,now-began,report.copy_bytes))||
    fail(err,errc::overflow,report.work,"refinement validation copy counter overflows");
}
struct stream {
  codec io;meter& work;error& err;
  bool transfer(uint64_t& value) noexcept {
    if(!work.take())return false;
    auto scalar=io.reading?uint64_t{}:value;
    if(!io.number(io.context,scalar))return err.code!=errc::none?false:
      fail(err,io.reading?errc::malformed:errc::io,work.work,"refinement payload transport failed");
    if(io.reading)value=scalar;
    return true;
  }
  bool send(const uint64_t& value) noexcept {
    if(!work.take())return false;
    auto scalar=value;
    return io.number(io.context,scalar)||(err.code!=errc::none?false:
      fail(err,errc::io,work.work,"refinement payload transport failed"));
  }
  bool transfer(bool& value) noexcept {
    uint64_t scalar=value;if(!transfer(scalar))return false;
    if(scalar>1)return fail(err,errc::malformed,work.work,"refinement payload flag is invalid");
    value=scalar!=0;return true;
  }
  template<class E> bool enumeration(E& value,uint64_t maximum) noexcept {
    uint64_t scalar=uint64_t(value);if(!transfer(scalar))return false;
    if(scalar>maximum)return fail(err,errc::malformed,work.work,"refinement payload enum is invalid");
    value=E(scalar);return true;
  }
  bool transfer(rs_local_refinement_stop& value) noexcept {return enumeration(value,uint64_t(rs_local_refinement_stop::invalid));}
  bool transfer(rs_local_refinement_outcome& value) noexcept {return enumeration(value,uint64_t(rs_local_refinement_outcome::retained_incomplete));}
  bool transfer(errc& value) noexcept {return enumeration(value,uint64_t(errc::invalid_graph));}
  bool transfer(rs_local_refinement_seed_kind& value) noexcept {return enumeration(value,uint64_t(rs_local_refinement_seed_kind::prepared_terminal));}
  bool transfer(rs_local_prepared_spr_policy& value) noexcept {return enumeration(value,uint64_t(rs_local_prepared_spr_policy::first_improving_cut));}
  bool transfer(rs_local_enrichment_stop& value) noexcept {return enumeration(value,uint64_t(rs_local_enrichment_stop::invalid));}
  bool extent(uint64_t words) noexcept {
    uint64_t bytes{};
    if(!checked_mul(words,sizeof(uint64_t),bytes))return fail(err,errc::overflow,words,"refinement payload byte extent overflows");
    return !io.reading||bytes==io.remaining(io.context)||
      fail(err,errc::malformed,bytes,"refinement payload remaining extent differs");
  }
  bool finish() noexcept {
    if(!work.take(0))return false;
    return io.complete(io.context)||(err.code!=errc::none?false:
      fail(err,io.reading?errc::malformed:errc::io,work.work,"refinement payload did not end exactly"));
  }
};
bool prefix(stream& io,metadata& value,bool continued) noexcept {
  uint64_t version=value.enrichment.bound?(continued?enrichment_continued_version:enrichment_payload_version):
    continued?continued_payload_version:value.prepared.attempts?prepared_payload_version:payload_version;
  if(!io.transfer(version)||version<1||version>enrichment_continued_version||
      ((version==continued_payload_version||version==enrichment_continued_version)!=continued))return io.err.code!=errc::none?false:
    fail(io.err,errc::malformed,0,"refinement payload version is unsupported");
  if(!io.io.reading&&!value.bound){
    value.policy.kernel.work.max_work=0;value.policy.kernel.max_classes=0;value.policy.kernel.tile_classes=0;
    value.policy.max_neighborhoods=0;value.policy.max_spr_escapes=0;value.policy.max_trials=0;value.policy.retain=0;
  }
  if(!base_metadata_cells(value,value,[&](const auto&,auto& cell) noexcept {return io.transfer(cell);}))return false;
  if(version==1){
    if(uint64_t(value.summary.last.seed_kind)>uint64_t(rs_local_refinement_seed_kind::last))
      return fail(io.err,errc::malformed,0,"legacy refinement payload contains a generated seed kind");
    value.legacy_attempts=value.summary.attempts;
  }else if(!extension_cells(value,value,[&](const auto&,auto& cell) noexcept {return io.transfer(cell);}))return false;
  if((version>=prepared_payload_version)&&(!prepared_cells(value.prepared,value.prepared,
      [&](const auto&,auto& cell) noexcept {return io.transfer(cell);})||(version==prepared_payload_version&&!value.prepared.attempts)))
    return io.err.code!=errc::none?false:fail(io.err,errc::malformed,0,"prepared payload requires a nonempty completed history");
  if(continued&&!continued_cells(value,value,[&](const auto&,auto& cell) noexcept {return io.transfer(cell);}))return false;
  if(version>=enrichment_payload_version&&(!enrichment_cells(value.enrichment,value.enrichment,
      [&](const auto&,auto& cell) noexcept {return io.transfer(cell);})||!value.enrichment.bound))
    return io.err.code!=errc::none?false:fail(io.err,errc::malformed,0,"enrichment payload needs bound history");
  value.policy.kernel.cancellation={};
  if(!value.bound&&(value.policy.kernel.work.max_work||value.policy.kernel.max_classes||value.policy.kernel.tile_classes||
     value.policy.max_neighborhoods||value.policy.max_spr_escapes||value.policy.max_trials||value.policy.retain))
    return fail(io.err,errc::malformed,0,"unbound refinement payload has a hidden policy");
  return true;
}
bool terminal_extent(const metadata& value,uint64_t& tail,error& err) noexcept {
  if(value.terminals.count>8)return fail(err,errc::invalid_graph,value.terminals.count,"terminal scalar extent exceeds eight entries");
  for(uint64_t i=0;i<value.terminals.count;++i){const auto& d=value.terminals.entries[size_t(i)].provenance;
    if(!checked_add(tail,d.members,tail)||!checked_add(tail,d.key_words,tail))
      return fail(err,errc::overflow,i,"terminal scalar extent overflows");
  }
  return true;
}
bool numbers(stream& io,buffer<uint64_t>& bank,uint64_t count,uint64_t& tail,memory_budget& memory,error& err) noexcept {
  if(!io.extent(tail))return false;
  if(io.io.reading&&(!io.work.take(0)||!bank.reserve(size_t(count),err)))return false;
  for(uint64_t i=0;i<count;++i){
    if(io.io.reading){
      uint64_t value{};
      if(!io.transfer(value)||!io.work.take()||!bank.push(value,err))return false;
      memory.note_copy(sizeof(uint64_t));
    }else if(!io.send(bank[size_t(i)]))return false;
  }
  tail-=count;return true;
}
bool choices(stream& io,buffer<rs_conditional_chart_choice>& bank,uint64_t count,uint64_t& tail,
    memory_budget& memory,error& err) noexcept {
  if(!io.extent(tail))return false;
  if(io.io.reading&&(!io.work.take(0)||!bank.reserve(size_t(count),err)))return false;
  for(uint64_t i=0;i<count;++i){
    if(io.io.reading){
      rs_conditional_chart_choice value{};
      if(!io.transfer(value.port)||!io.transfer(value.partition)||!io.transfer(value.left)||!io.transfer(value.right)||
         !io.work.take()||!bank.push(value,err))return false;
      memory.note_copy(sizeof(value));
    }else{
      const auto& value=bank[size_t(i)];
      if(!io.send(value.port)||!io.send(value.partition)||!io.send(value.left)||!io.send(value.right))return false;
    }
  }
  tail-=4*count;return true;
}
bool terminal_payload(stream& io,refinement_state& banks,const metadata& fields,uint64_t& tail,
    const epoch& cursor,rs_context_limits limits,metrics& report,error& err) noexcept {
  for(uint64_t i=0;i<fields.terminals.count;++i){const auto& d=fields.terminals.entries[size_t(i)].provenance;
    if(!io.work.take())return false;
    if(io.io.reading){
      endpoint staged{cursor.memory};
      if(!numbers(io,staged.members,d.members,tail,cursor.memory,err)||
         !numbers(io,staged.words,d.key_words,tail,cursor.memory,err))return false;
      // The bounded value is still private. validate_remaining below checks
      // its complete structure once before the destination owner is installed.
      if(!io.work.take(2))return false;
      staged.contextual_total=d.total;staged.contextual_ua=d.ua;cursor.memory.note_copy(2*sizeof(uint64_t));
      uint64_t used{};bool cancelled{};
      const bool restored=restore_endpoint(banks.terminals.entries[size_t(i)].value,staged,
        remaining(limits,report.work),used,cancelled,err);
      if(!absorb(used,cancelled,limits,report,err)||!restored)return false;
    }else{
      const auto* saved=endpoint_payload(banks.terminals.entries[size_t(i)].value);
      if(!saved||saved->members.size()!=d.members||saved->words.size()!=d.key_words)
        return fail(err,errc::invalid_graph,i,"terminal payload differs from its saved extent");
      if(!io.extent(tail))return false;
      for(const auto member:saved->members)if(!io.send(member))return false;
      tail-=d.members;
      for(const auto word:saved->words)if(!io.send(word))return false;
      tail-=d.key_words;
    }
  }
  return true;
}
bool validate_remaining(const refinement_state& value,const values& model,const epoch& cursor,const query_state& queries,
    uint64_t total,uint64_t ua,memory_budget& query,rs_context_limits limits,metrics& report,error& err) noexcept {
  metrics checked{};
  const bool done=validate_refinement(value,model,cursor,queries,total,ua,query,remaining(limits,report.work),checked,err);
  if(!absorb(checked.work,checked.cancelled,limits,report,err))return false;
  if(!checked_add(report.copy_bytes,checked.copy_bytes,report.copy_bytes))
    return fail(err,errc::overflow,report.work,"refinement payload copy counter overflows");
  return done;
}
} // namespace

bool validate_refinement(const refinement_state& value,const values& model,const epoch& cursor,const query_state& queries,
    uint64_t total,uint64_t ua,memory_budget& query,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};const auto copies=query.tracked_copy_bytes();
  const bool done=[&]() noexcept {
    meter work{limits,report.work,report.cancelled,err};metadata checked{};
    if(!inspect(value,checked,work)||!fixed_valid(checked,model,cursor,queries,total,ua,work,err)||
       !shape_valid(checked,model,cursor,err))return false;
    const auto& r=checked.summary.last;
    if(r.member_count!=value.members.size()||r.choice_count!=value.seed_word.size()||
       r.endpoint_choice_count!=value.endpoint_word.size()||r.seed_key_words!=value.seed_key.size()||r.endpoint_key_words!=value.endpoint_key.size())
      return fail(err,errc::invalid_graph,r.ordinal,"refinement LAST counts differ from its owned arrays");
    if(checked.continuation.present){
      for(unsigned i=0;i<8;++i){
        if(!work.take())return false;
        const auto* saved=endpoint_payload(value.terminals.entries[i].value);
        if(i>=checked.terminals.count){if(saved)return fail(err,errc::invalid_graph,i,"unused terminal row owns a hidden payload");continue;}
        const auto& d=checked.terminals.entries[i].provenance;
        if(!saved||saved->members.size()!=d.members||saved->words.size()!=d.key_words||
            saved->contextual_total!=d.total||saved->contextual_ua!=d.ua)
          return fail(err,errc::invalid_graph,i,"terminal owned payload differs from historical metadata");
        for(size_t j=0;j<saved->members.size();++j){
          if(!work.take(2))return false;
          if(saved->members[j]>=cursor.original_leaves||(j&&saved->members[j-1]>=saved->members[j]))
            return fail(err,errc::invalid_graph,j,"terminal member key is not a complete canonical rank set");
          const auto historical=cursor.part_keys[size_t(checked.terminals.part)];
          if(saved->members[j]!=cursor.part_members[size_t(historical.first+j)])
            return fail(err,errc::invalid_graph,j,"terminal members differ from their historical epoch part");
        }
        // Historical structure remains valid even if a later current PLAN
        // no longer admits restarting it. Current protection binds at begin.
        if(!decode(saved->words,saved->members,query,limits,report,err))return false;
      }
    }
    if(!r.seed_ready){
      if(!work.take(0))return false;
      report.completed=true;return true;
    }
    if(&query==&model.memory||&query==&cursor.memory)
      return fail(err,errc::invalid_graph,0,"refinement validation scratch aliases a persistent role");
    for(size_t i=0;i<value.members.size();++i){
      if(!work.take())return false;
      if(value.members[i]>=cursor.original_leaves||(i&&value.members[i-1]>=value.members[i]))
        return fail(err,errc::invalid_graph,i,"refinement members are not complete canonical sorted ranks");
    }
    if(!word_valid(value.seed_word,model,cursor,query,work,err)||
       !word_valid(value.endpoint_word,model,cursor,query,work,err))return false;
    if(!work.take())return false;
    if(value.seed_word[0].port!=r.part)
      return fail(err,errc::invalid_graph,r.part,"refinement seed word differs from its historical input root");
    if(!decode(value.seed_key,value.members,query,limits,report,err))return false;
    if(r.prefix_ready){
      if(r.result_revision==model.revision&&!value.endpoint_word.empty()&&!current_word(value,model,query,limits,report,err))return false;
      if(!decode(value.endpoint_key,value.members,query,limits,report,err))return false;
    }
    if(!work.take(0))return false;
    report.completed=true;return true;
  }();
  if(!finish_copies(query,copies,report,err)){report.completed=false;return false;}
  return done;
}

bool refinement_payload(codec io,refinement_state& value,const values& model,const epoch& cursor,const query_state& queries,
    uint64_t total,uint64_t ua,memory_budget& query,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};const auto copies=cursor.memory.tracked_copy_bytes();
  const bool continued=cursor.policy.experiment==rs_locus_experiment_kind::continued_large;
  const auto full_work_limit=limits.work.max_work;
  if(io.reading&&continued)limits.work.max_work=16<=full_work_limit?full_work_limit-16:0;
  const bool done=[&]() noexcept {
    if(!io.number||!io.complete||(io.reading&&!io.remaining))
      return fail(err,errc::invalid_graph,0,"refinement payload codec is incomplete");
    if(io.reading&&(value.bound||value.fork_present||value.acquisition_trials||value.legacy_attempts||value.continuation.present||!empty_enrichment(value.enrichment)||value.terminals.count||!empty_summary(value.summary)||!empty_prepared(value.prepared)||!empty_fork(value.fork)||!empty_arrays(value)))
      return fail(err,errc::invalid_graph,0,"refinement payload needs an empty private destination");
    if(io.reading&&io.remaining(io.context)<refinement_legacy_fixed_cells*sizeof(uint64_t))
      return fail(err,errc::malformed,0,"refinement payload fixed prefix is truncated");
    meter work{limits,report.work,report.cancelled,err};stream transport{io,work,err};metadata fields{};
    if(!work.take(0)||(!io.reading&&(!validate_remaining(value,model,cursor,queries,total,ua,query,limits,report,err)||
        !inspect(value,fields,work)))||!prefix(transport,fields,continued))return false;
    uint64_t tail{};
    if(!scalar_extent(fields.summary.last,tail,err)||!terminal_extent(fields,tail,err)||!transport.extent(tail))return false;
    if(io.reading&&(!fixed_valid(fields,model,cursor,queries,total,ua,work,err)||!shape_valid(fields,model,cursor,err)||
       !allocation_valid(fields.summary.last,cursor.memory,err)))return false;
    refinement_state staged{cursor.memory};
    const auto release_staged=[&]() noexcept {
      if(!io.reading||!continued)return;
      uint64_t retired{};
      for(const auto& entry:staged.terminals.entries)if(entry.value)retired+=2;
      if(retired){
        // This mandatory release/store tail is outside the variable codec
        // ceiling and was admitted before reading any new payload bank.
        if(report.work>full_work_limit||retired>full_work_limit-report.work)
          (void)fail(err,errc::overflow,report.work,"terminal import lost its retirement reserve");
        else report.work+=retired;
        for(auto& entry:staged.terminals.entries)if(entry.value){entry.value.clear();cursor.memory.note_copy(sizeof(endpoint_handle));}
      }
    };
    struct staged_cleanup {const decltype(release_staged)& call;~staged_cleanup(){call();}} cleanup{release_staged};
    refinement_state& banks=io.reading?staged:value;const auto& r=fields.summary.last;
    if(!numbers(transport,banks.members,r.member_count,tail,cursor.memory,err)||
       !choices(transport,banks.seed_word,r.choice_count,tail,cursor.memory,err)||
       !choices(transport,banks.endpoint_word,r.endpoint_choice_count,tail,cursor.memory,err)||
       !numbers(transport,banks.seed_key,r.seed_key_words,tail,cursor.memory,err)||
       !numbers(transport,banks.endpoint_key,r.endpoint_key_words,tail,cursor.memory,err)||
       !terminal_payload(transport,banks,fields,tail,cursor,limits,report,err)||!transport.finish())return false;
    if(io.reading){
      // These are private staged stores, each representing an actual state
      // cell. Publication below copies all100 v2 state cells after its gate.
      const auto fixed=refinement_fixed_cells-1+((fields.prepared.attempts||continued)?prepared_fixed_cells:0)+
        (continued?continued_fixed_cells:0)+(fields.enrichment.bound?enrichment_cells_count:0);
      if(!work.take(fixed))return false;
      (void)metadata_cells(fields,staged,[&](const auto& a,auto& b) noexcept {b=a;cursor.memory.note_copy(sizeof(b));return true;});
      if(!validate_remaining(staged,model,cursor,queries,total,ua,query,limits,report,err)||
         !work.take(fixed+(continued?8:0)))return false;
      (void)metadata_cells(staged,value,[&](const auto& a,auto& b) noexcept {b=a;cursor.memory.note_copy(sizeof(b));return true;});
      value.members=static_cast<buffer<uint64_t>&&>(staged.members);
      value.seed_word=static_cast<buffer<rs_conditional_chart_choice>&&>(staged.seed_word);
      value.endpoint_word=static_cast<buffer<rs_conditional_chart_choice>&&>(staged.endpoint_word);
      value.seed_key=static_cast<buffer<uint64_t>&&>(staged.seed_key);
      value.endpoint_key=static_cast<buffer<uint64_t>&&>(staged.endpoint_key);
      if(continued)for(unsigned i=0;i<8;++i){
        value.terminals.entries[i].value=static_cast<endpoint_handle&&>(staged.terminals.entries[i].value);
        cursor.memory.note_copy(sizeof(endpoint_handle));
      }
    }
    report.completed=true;return true;
  }();
  if(!finish_copies(cursor.memory,copies,report,err)){report.completed=false;return false;}
  return done;
}
} // namespace ogi_phylo::rs_local_contributor_detail
