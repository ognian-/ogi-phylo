#include "native_context_checked.hpp"
#include "native_context_witness_internal.hpp"
#include <ogi_phylo/native_witness.hpp>
namespace ogi_phylo::native_context_detail {
void checked_context_session::reset() noexcept {
 shared_.reset();canonical_.~graph();::new(static_cast<void*>(&canonical_))graph{};
 source_=original_=nullptr;observations_owner_=shared_scratch_=nullptr;shared_limits_={};shared_started_=false;receipt_=checked_context_report{};
}
bool checked_context_session::checked() const noexcept {return original_&&receipt_.checked&&canonical_.finalized;}
bool checked_context_session::usable() const noexcept {return checked()&&shared_.is_for(*original_);}
const graph* checked_context_session::original() const noexcept {return checked()?original_:nullptr;}
const graph* checked_context_session::canonical() const noexcept {return checked()?&canonical_:nullptr;}
const native_context_witness* checked_context_session::shared() const noexcept {return usable()?&shared_:nullptr;}
bool checked_context_session::source_is(const graph& source) const noexcept {return checked()&&source_==&source;}
bool checked_context_session::owns_provider(const memory_budget* memory) const noexcept {
 const auto* data=checked_context_access::data(shared_);
 return memory&&(memory==canonical_.memory||(original_&&memory==original_->memory)||(source_&&memory==source_->memory)||memory==observations_owner_||memory==shared_scratch_||(data&&memory==&data->owner));
}
checked_context_report checked_context_session::reused_receipt() const noexcept {
 auto result=receipt_;result.assignment=fitch_metrics{};result.verification=fitch_validation_metrics{};
 if(checked()){result.assignment.score=receipt_.assignment.score;result.assignment.ua_score=receipt_.assignment.ua_score;
  result.verification.score=receipt_.verification.score;result.verification.ua_score=receipt_.verification.ua_score;}
 result.observations.work=result.observations.observation_work=result.observations.join_work=result.observations.index_work=result.observations.prepare_ns=0;
 result.observations.attempted=false;return result;
}
bool checked_context_session::initialize_baseline(const graph& original,const load_options& output,const load_options& query,
 fitch_options assignment,memory_budget& observations,native_context_witness_limits limits,error& problem,ogi::stop_token stop) noexcept {
 if(original_||observations_owner_||canonical_.memory||canonical_.finalized||canonical_.nodes.size()||shared_.usable()||!output.memory||!query.memory||
    output.memory==query.memory||output.memory==&observations||query.memory==&observations||output.memory==original.memory||query.memory==original.memory||&observations==original.memory)
  return fail(problem,errc::invalid_graph,0,"checked session needs unused ownership and distinct original/canonical/shared/query providers");
 if(!original.finalized||original.root>=original.nodes.size()||original.nodes[original.root].kind!=node_kind::ua||original.nodes[original.root].genome.id||original.nodes[original.root].genome.count)
  return fail(problem,errc::invalid_graph,0,"checked session baseline needs ordinary original reference UA");
 observations_owner_=&observations;shared_scratch_=query.memory;shared_limits_=limits;
 if(!checked_context_access::check_witness(original,canonical_,output,query,assignment,receipt_,problem,stop))return false;
 original_=&original;return true;
}
bool checked_context_session::prepare_shared(error& problem,ogi::stop_token stop) noexcept {
 return checked_context_access::prepare_session(*this,problem,stop);
}
bool checked_context_session::initialize(const graph& original,const load_options& output,const load_options& query,
 fitch_options assignment,memory_budget& observations,native_context_witness_limits limits,error& problem,ogi::stop_token stop) noexcept {
 return initialize_baseline(original,output,query,assignment,observations,limits,problem,stop)&&prepare_shared(problem,stop);
}
bool checked_context_session::bind_source(const graph& source,memory_budget& query,error& problem,ogi::stop_token stop) noexcept {
 if(!checked()||!source.finalized||!source.memory||&query==source.memory||&query==original_->memory||&query==canonical_.memory||
    (&query==observations_owner_)||(usable() && &query==&checked_context_access::data(shared_)->owner))
  return fail(problem,errc::invalid_graph,0,"checked session Source binding needs genuine baseline and distinct query");
 if(source_&&source_!=&source)return fail(problem,errc::invalid_graph,0,"checked session already pins another Source");
 // Establish actual compatibility before observing cancellation: a stopped
 // shared preparation never turns unrelated inputs into a useful pair.
 if(!source_){if(!check_native_observations(source,*original_,query,problem))return false;source_=&source;}
 if(stop.stop_requested())return fail(problem,errc::resource_limit,0,"checked Source binding cancelled after compatibility check");
 problem={};return true;
}
const witness_data* checked_context_access::data(const native_context_witness& shared) noexcept {
  return shared.usable()?shared.data_:nullptr;
}
bool checked_context_access::prepare_session(checked_context_session& session,error& problem,ogi::stop_token stop) noexcept {
 if(session.usable()){if(stop.stop_requested())return fail(problem,errc::resource_limit,0,"checked session shared observation cancelled");problem={};return true;}
 if(!session.checked()||session.shared_started_||!session.observations_owner_||!session.shared_scratch_||
    (session.source_&&(session.observations_owner_==session.source_->memory||session.shared_scratch_==session.source_->memory)))
  return fail(problem,errc::invalid_graph,0,"checked session shared stage needs genuine baseline and unused captured roles");
 session.shared_started_=true;
 if(stop.stop_requested())return fail(problem,errc::resource_limit,0,"checked session shared stage cancelled before preparation");
 if(!session.shared_.initialize(*session.original_,*session.observations_owner_,*session.shared_scratch_,session.shared_limits_,session.receipt_.observations,problem,stop))return false;
 if(stop.stop_requested()){session.shared_.reset();session.receipt_.observations.cancelled=true;return fail(problem,errc::resource_limit,session.receipt_.observations.work,"checked session shared stage cancelled");}
 session.shared_.checked_total_=session.receipt_.assignment.score;session.shared_.checked_ua_=session.receipt_.assignment.ua_score;session.shared_.checked_baseline_=true;
 return true;
}
bool checked_context_access::check_witness(const graph& witness,graph& canonical,const load_options& output,
    const load_options& query,fitch_options algorithm,checked_context_report& report,error& problem,ogi::stop_token stop) noexcept {
  report=checked_context_report{};problem={};
  const auto joined=[&]() noexcept {return !stop.stop_requested()||fail(problem,errc::resource_limit,0,"checked context witness cancelled");};
  if(!query.memory||query.root_boundary.storage||query.root_boundary.genome.id||query.root_boundary.genome.count||
     output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
    return fail(problem,errc::invalid_graph,0,"checked context witness needs ordinary reference-UA query ownership");
  if(!joined())return false;
  tree_fitch checked;
  if(!checked.initialize(witness,query,problem)||!joined()||
     !checked.reassign(canonical,output,algorithm,report.assignment,problem)||!joined()||
     !checked.verify(canonical,query,algorithm,problem,&report.verification)||!joined()||
     !check_native_observations(witness,canonical,*query.memory,problem))return false;
  uint64_t literal{},ua{};if(!native_tree_records(canonical,literal,ua,problem))return false;
  if(report.assignment.score!=report.verification.score||report.assignment.ua_score!=report.verification.ua_score||
     literal!=report.assignment.score||ua!=report.assignment.ua_score)
    return fail(problem,errc::invalid_graph,literal,"fresh context witness assignment/verification/literal TOTAL/UA disagree");
  if(!joined())return false;report.checked=true;return true;
}
bool checked_context_access::initialize_batch(const native_context_witness& shared,const uint64_t* carriers,
    native_context_boundary* const* outputs,size_t count,memory_budget& owner,memory_budget& scratch,
    native_context_boundary_limits limits,native_context_preparation_mode mode,const active_profile_request& profiles,
    native_context_boundary_report* reports,native_context_boundary_batch_report& report,error& problem,ogi::stop_token stop) noexcept {
  return native_context_boundary::initialize_checked_batch(shared,carriers,outputs,count,owner,scratch,limits,mode,profiles,reports,report,problem,stop);
}
} // namespace ogi_phylo::native_context_detail
