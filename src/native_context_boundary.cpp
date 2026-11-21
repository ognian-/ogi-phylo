#include <ogi_phylo/native_context_boundary.hpp>
#include "native_context_search_internal.hpp"
#include "native_context_checked.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=native_context_none;
bool finite(uint64_t value) noexcept {return value&&value!=none;}
}
struct native_context_boundary::implementation {
  native_context_report preparation_report{};
  error preparation_error{};
  native_context_detail::state preparation;
  implementation(const graph& witness,uint64_t carrier,memory_budget& owner,
      memory_budget& scratch,native_context_limits limits,ogi::stop_token stop) noexcept:
    preparation{witness,carrier,owner,scratch,limits,preparation_report,preparation_error,stop}{}
};
native_context_boundary::~native_context_boundary(){reset();}
void native_context_boundary::reset() noexcept {
  if(state_){state_->~implementation();memory_->deallocate(state_);}
  state_=nullptr;memory_=nullptr;
}
bool native_context_boundary::usable() const noexcept {
  return state_&&state_->preparation_report.prepared;
}
bool native_context_boundary::response_available() const noexcept {return usable()&&!state_->preparation.projected;}
dag_fitch_chart_boundary native_context_boundary::response() const noexcept {
  if(!response_available())return {};
  const auto& s=state_->preparation;
  return {s.boundary_masks.data(),s.boundary_masks.size(),s.outside_constant};
}
uint64_t native_context_boundary::target_leaf_count() const noexcept {
  return usable()?state_->preparation.leaf_ids.size():0;
}
uint64_t native_context_boundary::target_leaf(uint64_t ordinal) const noexcept {
  return usable()&&ordinal<state_->preparation.leaf_ids.size()?state_->preparation.leaf_ids[size_t(ordinal)]:none;
}
bool native_context_boundary::initialize(const graph& witness,uint64_t carrier,memory_budget& owner,
    memory_budget& scratch,native_context_boundary_limits limits,
    native_context_boundary_report& report,error& err,ogi::stop_token stop) noexcept {
  report={};err={};
  if(state_||!witness.finalized||!witness.memory||&owner==witness.memory||&scratch==witness.memory||&owner==&scratch||
     !finite(owner.limit())||!finite(scratch.limit())||!finite(limits.max_nodes)||
     !finite(limits.max_target_leaves)||!finite(limits.max_classes)||!finite(limits.max_work))
    return fail(err,errc::invalid_graph,carrier,"native boundary needs finite distinct providers and an unused owner");
  report.attempted=true;const auto began=clock_ns();
  auto* allocation=owner.allocate(sizeof(implementation),err);
  if(!allocation)return false;
  native_context_limits preparation_limits{};
  preparation_limits.max_nodes=limits.max_nodes;preparation_limits.max_target_leaves=limits.max_target_leaves;
  preparation_limits.max_classes=limits.max_classes;preparation_limits.max_work=limits.max_work;
  preparation_limits.outcomes.max_count=0;
  memory_=&owner;state_=::new(allocation)implementation{witness,carrier,owner,scratch,preparation_limits,stop};
  auto& s=state_->preparation;auto& r=state_->preparation_report;
  const bool prepared=s.prepare(true);
  // Tokens are joined-call borrows. No stop_source lifetime crosses this call.
  s.cancellation={};
  report.target=r.target;report.target_nodes=r.target_nodes;report.target_leaves=r.target_leaves;
  report.columns=witness.reference_sequence.size;report.classes=r.classes;
  report.work=r.work;report.copy_bytes=r.copy_bytes;report.prepare_ns=clock_ns()-began;
  report.cancelled=r.cancelled;report.prepared=prepared&&r.prepared;
  if(report.prepared){report.outside_constant=s.outside_constant;report.identity_total=r.initial_score;}
  err=state_->preparation_error;
  if(!report.prepared)reset();
  return report.prepared;
}
bool native_context_boundary::initialize(const native_context_witness& shared,uint64_t carrier,memory_budget& owner,
    memory_budget& scratch,native_context_boundary_limits limits,native_context_boundary_report& report,error& err,ogi::stop_token stop) noexcept {
  native_context_boundary* outputs[]{this};native_context_boundary_batch_report batch{};
  const bool okay=initialize_batch(shared,&carrier,outputs,1,owner,scratch,limits,&report,batch,err,stop);
  report.work=batch.work;report.prepare_ns=batch.prepare_ns;return okay;
}
bool native_context_boundary::initialize_batch(const native_context_witness& shared,const uint64_t* carriers,
    native_context_boundary* const* outputs,size_t count,memory_budget& owner,memory_budget& scratch,
    native_context_boundary_limits limits,native_context_boundary_report* reports,native_context_boundary_batch_report& batch,
    error& err,ogi::stop_token stop) noexcept {
  return initialize_batch_impl(shared,carriers,outputs,count,owner,scratch,limits,false,native_context_preparation_mode::full_reference,{},reports,batch,err,stop);
}
bool native_context_boundary::initialize_checked_batch(const native_context_witness& shared,const uint64_t* carriers,
    native_context_boundary* const* outputs,size_t count,memory_budget& owner,memory_budget& scratch,native_context_boundary_limits limits,
    native_context_preparation_mode mode,const native_context_detail::active_profile_request& profiles,
    native_context_boundary_report* reports,native_context_boundary_batch_report& batch,error& err,ogi::stop_token stop) noexcept {
  return initialize_batch_impl(shared,carriers,outputs,count,owner,scratch,limits,true,mode,profiles,reports,batch,err,stop);
}
bool native_context_boundary::initialize_batch_impl(const native_context_witness& shared,const uint64_t* carriers,
    native_context_boundary* const* outputs,size_t count,memory_budget& owner,memory_budget& scratch,native_context_boundary_limits limits,
    bool use_checked,native_context_preparation_mode mode,const native_context_detail::active_profile_request& profiles,
    native_context_boundary_report* reports,native_context_boundary_batch_report& batch,error& err,ogi::stop_token stop) noexcept {
  batch=native_context_boundary_batch_report{};err={};
  if(!shared.usable()||!carriers||!outputs||!reports||!count||count>8||&owner==&scratch||&owner==shared.memory_||&scratch==shared.memory_||
     &owner==shared.data_->whole.memory||&scratch==shared.data_->whole.memory||!finite(owner.limit())||!finite(scratch.limit())||
     !finite(limits.max_nodes)||!finite(limits.max_target_leaves)||!finite(limits.max_classes)||!finite(limits.max_work)||
     unsigned(mode)>unsigned(native_context_preparation_mode::full_reference))
    return fail(err,errc::invalid_graph,count,"native context outside batch needs finite distinct providers and prepared whole");
  for(size_t i=0;i<count;++i){
    reports[i]=native_context_boundary_report{};if(!outputs[i]||outputs[i]->state_)return fail(err,errc::invalid_graph,i,"native context outside batch output is not unused");
    for(size_t j=0;j<i;++j)if(outputs[i]==outputs[j]||carriers[i]==carriers[j])return fail(err,errc::invalid_graph,i,"native context outside batch repeats output or carrier");
  }
  batch.attempted=true;batch.requested=count;batch.original_classes=shared.data_->report.classes;batch.original_sites=shared.data_->report.columns;
  const auto began=clock_ns();native_context_detail::state* states[8]{};
  const auto okay=[&]() noexcept {
    for(size_t i=0;i<count;++i){
      auto* allocation=owner.allocate(sizeof(implementation),err);if(!allocation)return false;
      native_context_limits l{};l.max_nodes=limits.max_nodes;l.max_target_leaves=limits.max_target_leaves;l.max_classes=limits.max_classes;
      l.max_work=limits.max_work-batch.work;l.outcomes.max_count=0;
      auto& destination=*outputs[i];destination.memory_=&owner;destination.state_=::new(allocation)implementation{shared.data_->whole,carriers[i],owner,scratch,l,stop};
      auto& s=destination.state_->preparation;s.shared_witness=shared.data_;states[i]=&s;
      const bool prepared=s.prepare_target();batch.work+=s.report.work;
      if(!prepared){err=destination.state_->preparation_error;return false;}
    }
    native_context_detail::context_work work{limits.max_work,batch.work,err,stop};
    if(use_checked&&shared.checked_baseline_){
      if(shared.checked_ua_>shared.checked_total_)return fail(err,errc::invalid_graph,0,"checked baseline UA exceeds its TOTAL");
      return native_context_detail::prepare_context_active(states,count,shared.checked_total_,mode,profiles,work,batch);
    }
    if(use_checked){batch.full_fallback=true;if(profiles.sink)batch.profile_error={errc::unsupported,0,"active profiles require an invocation-private checked baseline"};}
    return native_context_detail::prepare_context_outside(states,count,work,batch.shared_dp_work,&batch.processed_classes);
  }();
  batch.prepare_ns=clock_ns()-began;batch.cancelled=stop.stop_requested();
  for(size_t i=0;i<count;++i){
    reports[i].attempted=states[i]!=nullptr;if(!states[i])continue;auto& s=*states[i];s.cancellation={};
    auto& r=reports[i];r.target=s.report.target;r.target_nodes=s.report.target_nodes;r.target_leaves=s.report.target_leaves;
    r.columns=shared.data_->report.columns;r.classes=shared.data_->report.classes;r.work=s.report.work;r.copy_bytes=s.report.copy_bytes;
    r.prepared=okay&&s.report.prepared;r.cancelled=batch.cancelled;
    r.active_statistics_available=s.variable_statistics;r.projected=s.projected;
    if(s.variable_statistics){r.active_classes=s.variable_count;r.active_sites=s.variable_sites;r.inactive_classes=r.classes-s.variable_count;r.inactive_sites=r.columns-s.variable_sites;r.inactive_total=s.inactive_total;}
    if(r.prepared){r.outside_constant=s.outside_constant;r.identity_total=s.report.initial_score;++batch.prepared;}
  }
  if(!okay){batch.profile_ready=false;for(size_t i=0;i<count;++i)outputs[i]->reset();return false;}
  batch.completed=true;err={};return true;
}
bool native_context_boundary::search(memory_budget& owner,memory_budget& scratch,graph& output,
    const load_options& options,native_context_limits limits,native_context_warm_starts warm,
    native_context_report& report,error& err,ogi::stop_token stop) const noexcept {
  report={};err={};
  if(!usable())return fail(err,errc::invalid_graph,0,"native context search boundary is unavailable");
  const auto& prepared=state_->preparation;const auto* shared=prepared.shared_witness;
  if(&owner==&scratch||&owner==prepared.witness.memory||&scratch==prepared.witness.memory||
     &owner==&prepared.owner||&scratch==&prepared.owner||(shared&&(&owner==&shared->owner||&scratch==&shared->owner))||
     !finite(owner.limit())||!finite(scratch.limit())||!options.memory||options.memory==prepared.witness.memory||
     options.memory==&owner||options.memory==&scratch||options.memory==&prepared.owner||(shared&&options.memory==&shared->owner)||
     &output==&prepared.witness||output.memory||output.finalized||output.nodes.size()||output.edges.size()||
     options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count||
     unsigned(limits.engine)>unsigned(native_context_engine::incremental)||limits.starts>native_context_max_starts||limits.rounds==none||
     !finite(limits.sampled_targets)||!finite(limits.max_target_leaves)||!finite(limits.max_nodes)||!finite(limits.max_classes)||
     !finite(limits.max_work)||!finite(limits.max_trials)||!finite(limits.max_accepts)||!finite(limits.max_nni_steps)||!finite(limits.max_publication_work)||limits.max_scan_ns==none||
     warm.count>native_context_max_warm_candidates||warm.max_admitted>native_context_max_warm_starts||warm.max_regret==none||(warm.count&&!warm.candidates))
    return fail(err,errc::invalid_graph,0,"prepared context search needs finite limits and distinct call ownership");
  uint64_t extent=prepared.slots,extra{};
  if(!checked_mul(prepared.leaf_ids.size(),2,extra))return fail(err,errc::overflow,0,"native context seed extent overflows");
  for(uint64_t input=0;input<warm.count;++input){
    const auto* candidate=warm.candidates[size_t(input)];uint64_t slots{};
    if(!candidate||!candidate->finalized||!candidate->memory||candidate->memory==&owner||candidate->memory==&scratch||candidate->memory==options.memory)
      return fail(err,errc::invalid_graph,input,"native context warm input has invalid or aliased ownership");
    if(candidate->nodes.size()>limits.max_nodes)return fail(err,errc::resource_limit,input,"native context warm node cap exceeded");
    if(!checked_add(candidate->nodes.size(),extra,slots)||slots>__SIZE_MAX__)return fail(err,errc::overflow,input,"native context warm storage extent overflows");
    if(slots>extent)extent=slots;
  }
  report.attempted=true;report.reused_whole_observations=report.reused_outside=true;const auto began=clock_ns();
  struct footer {native_context_report& report;error& problem;uint64_t began;~footer(){report.total_ns=clock_ns()-began;if(!report.published&&report.stop==native_context_stop::none)report.stop=problem.code==errc::resource_limit?native_context_stop::memory_limit:native_context_stop::invalid;}} elapsed{report,err,began};
  native_context_detail::state search{prepared.witness,prepared.target,owner,scratch,limits,report,err,stop};search.prepared_source=&prepared;search.warm_plan=warm;
  const auto prepare_began=clock_ns();
  if(!search.prepare_search(extent)){report.prepare_ns=clock_ns()-prepare_began;report.stop_error=err;return false;}
  search.preparing=true;const bool warmed=search.prepare_warm();search.preparing=false;
  report.prepare_ns=clock_ns()-prepare_began;report.stop_error=err;
  if(!warmed&&stop.stop_requested()){search.halted=report.cancelled=true;report.stop=native_context_stop::cancelled;}
  if(!warmed&&(!search.halted||report.cancelled))return false;
  bool searched=false;
  if(warmed){const auto before=clock_ns();searched=search.search();const auto duration=clock_ns()-before;report.search_ns=duration>=report.outcomes.retention_ns?duration-report.outcomes.retention_ns:0;report.stop_error=err;}
  if(report.cancelled||(!searched&&!search.halted)||(!search.halted&&err.code!=errc::none))return false;
  err={};if(!search.publish(output,options)){report.stop_error=err;report.stop=stop.stop_requested()?native_context_stop::cancelled:native_context_stop::publication_failure;report.cancelled=stop.stop_requested();return false;}
  if(searched){search.outcomes.finish(search);search.outcomes.publish(search,options);}
  return true;
}
bool native_context_boundary::search_local(memory_budget& owner,memory_budget& scratch,native_context_limits limits,
    native_context_warm_starts warm,native_context_local_policy policy,native_context_local_report& report,error& err,ogi::stop_token stop) const noexcept {
  if(!usable()){report=native_context_local_report{};return fail(err,errc::invalid_graph,0,"local context boundary is unavailable");}
  return native_context_detail::search_context_local(state_->preparation,this,owner,scratch,limits,warm,policy,report,err,stop);
}
bool native_context_boundary::materialize_local_topology(const native_context_local_topology& local,graph& output,
    const load_options& options,memory_budget& query,uint64_t max_work,native_context_local_materialization_report& report,error& err,ogi::stop_token stop) const noexcept {
  if(!usable()||local.scope!=this){report=native_context_local_materialization_report{};return fail(err,errc::invalid_graph,0,"local topology belongs to another prepared boundary");}
  return native_context_detail::materialize_context_local(state_->preparation,local,output,options,query,max_work,report,err,stop);
}
bool native_context_boundary::publish_local_topology(const native_context_local_topology& local,graph& output,
    const load_options& options,uint64_t max_work,native_context_graft_report& report,error& err,ogi::stop_token stop) noexcept {
  report=native_context_graft_report{};err={};
  if(!usable()||local.scope!=this||!finite(max_work)||local.contextual_total>=native_context_detail::infinity)
    return fail(err,errc::invalid_graph,0,"local topology whole publication needs exact prepared scope and finite bounds");
  auto& prepared=state_->preparation;
  if(prepared.shared_witness&&options.memory==&prepared.shared_witness->owner)
    return fail(err,errc::invalid_graph,0,"local topology whole output aliases shared observations");
  report.attempted=true;prepared.cancellation=stop;
  struct footer {native_context_detail::state& state;native_context_graft_report& report;ogi::stop_token stop;~footer(){state.cancellation={};report.cancelled=stop.stop_requested();}} finish{prepared,report,stop};
  native_context_detail::publication_result publication{};
  const bool published=prepared.publish_local(local.nodes,local.node_count,local.root,local.contextual_total,output,options,max_work,publication,err);
  report.local_nodes=local.node_count;report.local_leaves=prepared.leaf_ids.size();
  report.publication_work=publication.work;report.publication_ns=publication.ns;report.copy_bytes=publication.copy_bytes;
  report.assignment=publication.assignment;report.verification=publication.verification;report.published=publication.published;report.whole_verified=publication.whole_verified;
  if(published){report.total=publication.score;report.ua=publication.ua_score;}
  return published;
}
bool native_context_boundary::publish_local_tree(const graph& local,uint64_t expected_total,
    graph& output,const load_options& output_options,uint64_t max_work,
    native_context_graft_report& report,error& err,ogi::stop_token stop) noexcept {
  report={};err={};
  if(!usable()||!finite(max_work)||expected_total>=native_context_detail::infinity)
    return fail(err,errc::invalid_graph,0,"native boundary graft needs prepared context and finite bounds");
  auto& s=state_->preparation;const auto& witness=s.witness;
  if(!output_options.memory||!finite(output_options.memory->limit())||output_options.memory==local.memory||
     output_options.memory==witness.memory||output_options.memory==&s.owner||output_options.memory==&s.scratch||
     (s.shared_witness&&output_options.memory==&s.shared_witness->owner)||
     &output==&local||&output==&witness||output.memory||output.finalized||output.nodes.size()||output.edges.size()||
     output_options.root_boundary.storage||output_options.root_boundary.genome.id||output_options.root_boundary.genome.count)
    return fail(err,errc::invalid_graph,0,"native boundary graft needs independent inputs and fresh whole output");
  report.attempted=true;s.cancellation=stop;
  struct token_footer {native_context_detail::state& value;~token_footer(){value.cancellation={};}} joined{s};
  struct cancellation_footer {native_context_graft_report& report;ogi::stop_token stop;~cancellation_footer(){report.cancelled=stop.stop_requested();}} observed{report,stop};
  native_context_detail::context_work work{max_work,report.mapping_work,err,stop};
  buffer<native_context_node> topology{s.scratch,true};uint64_t root{};
  if(!native_context_detail::map_context_tree(s,local,topology,root,report.local_leaves,work))return false;
  report.local_nodes=local.nodes.size()-1;
  if(report.mapping_work==max_work)return fail(err,errc::resource_limit,report.mapping_work,"native boundary graft publication has no remaining WORK");
  native_context_detail::publication_result publication{};
  const bool published=s.publish_local(topology.data(),topology.size(),root,expected_total,
    output,output_options,max_work-report.mapping_work,publication,err);
  report.publication_work=publication.work;report.publication_ns=publication.ns;report.copy_bytes=publication.copy_bytes;
  report.assignment=publication.assignment;report.verification=publication.verification;
  report.published=publication.published;report.whole_verified=publication.whole_verified;
  if(published){report.total=publication.score;report.ua=publication.ua_score;}
  return published;
}
} // namespace ogi_phylo
