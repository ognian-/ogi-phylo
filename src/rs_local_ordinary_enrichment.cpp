#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_ordinary_bridge_internal.hpp"
#include "rs_local_ordinary_source_internal.hpp"
#include "rs_local_endpoint_stage_internal.hpp"
#include "radius_spr_internal.hpp"
#include <ogi/owned_object_array.hpp>

namespace ogi_phylo {
namespace rs_local_ordinary_detail {
struct preparation {
  memory_budget* memory{};
  rs_fold carrier;
  graph source;
  working_tree tree;
  working_fitch_detail::scan_index index;
  rs_local_contributor_detail::ordinary_bridge bridge;
  working_fitch_detail::scan_index::query_lane fast_query;
  fitch_options algorithm{};
  rs_local_enrichment_proposal_policy proposal_policy{rs_local_enrichment_proposal_policy::all_pairs};
  bool fast{};
  uint64_t work{},copies{},current{},peak{},controller_baseline{},observation_baseline{},numeric_work{};
  rs_local_domain_budgets budgets{};
  explicit preparation(rs_local_domain_budgets b) noexcept
    :memory{b.controller},index{*b.context},bridge{*b.controller,*b.context,*b.scratch},budgets{b}{}
  void observe() noexcept {
    if(budgets.controller->current()<controller_baseline||budgets.observations->current()<observation_baseline){
      current=peak=__UINT64_MAX__;return;
    }
    current=budgets.controller->current()-controller_baseline;
    const uint64_t charges[]{budgets.observations->current()-observation_baseline,budgets.context->current(),budgets.local_owner->current()};
    for(const auto n:charges)if(!checked_add(current,n,current)){current=peak=__UINT64_MAX__;return;}
    if(current>peak)peak=current;
  }

};
void destroy(preparation*& p) noexcept {
  if(!p)return;
  auto* old=p;p=nullptr;auto* memory=old->memory;old->~preparation();memory->deallocate(old);
}
}

namespace {
namespace local=rs_local_contributor_detail;
using control=rs_conditional_chart_detail::configuration_access;
constexpr uint64_t terminal_cells=19;
uint64_t minimum(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
bool add(uint64_t& a,uint64_t b,error& err) noexcept {
  return checked_add(a,b,a)||fail(err,errc::overflow,a,"ordinary enrichment accounting overflows");
}
uint64_t cells(const radius_spr_report& p,bool fast=false) noexcept {
  const auto& q=p.index;uint64_t result{};
  const uint64_t values[]{q.baseline_node_site_cells,q.baseline_edge_site_cells,q.node_site_cells,q.edge_site_cells};
  for(const auto n:values)
    if(!checked_add(result,n,result))return __UINT64_MAX__;
  if(fast){
    if(!checked_add(result,q.numeric_source_node_site_cells,result)||
       !checked_add(result,q.numeric_source_edge_site_cells,result))return __UINT64_MAX__;
    if(!q.baseline_node_site_cells&&!q.baseline_edge_site_cells&&
       !checked_add(result,q.sparse_capture_cells,result))return __UINT64_MAX__;
  }
  return result;
}
bool valid(rs_local_enrichment_proposal_policy p) noexcept {
  return p==rs_local_enrichment_proposal_policy::all_pairs||p==rs_local_enrichment_proposal_policy::source_best;
}
bool fast_policy(rs_local_enrichment_proposal_policy p,const fitch_options& f) noexcept {
  return p==rs_local_enrichment_proposal_policy::source_best&&f.trial_scoring==fitch_trial_scoring::sparse&&
    f.source_removal_reuse&&f.numeric_source_removal;
}
bool valid_numeric(const fitch_options& f) noexcept {
  return f.numeric_source_records&&f.numeric_source_records!=__UINT64_MAX__&&
    f.numeric_source_bytes&&f.numeric_source_bytes!=__UINT64_MAX__&&
    f.numeric_source_work&&f.numeric_source_work!=__UINT64_MAX__;
}
bool valid(rs_local_enrichment_policy p) noexcept {
  return p.max_rounds&&p.max_objectives&&p.max_cells&&p.max_retained;
}
void narrow(rs_local_enrichment_policy& p,rs_local_enrichment_policy h) noexcept {
  p.max_rounds=minimum(p.max_rounds,h.max_rounds);p.max_objectives=minimum(p.max_objectives,h.max_objectives);
  p.max_cells=minimum(p.max_cells,h.max_cells);p.max_retained=minimum(p.max_retained,h.max_retained);
}
struct copy_scope {
  memory_budget* owners[8];uint64_t before[8]{};rs_local_enrichment_metrics& report;
  copy_scope(rs_local_domain_budgets b,rs_local_enrichment_metrics& r) noexcept
    :owners{b.controller,b.domain,b.observations,b.context,b.local_owner,b.scratch,b.primary,b.alternate},report{r}{
    for(unsigned i=0;i<8;++i)before[i]=owners[i]->tracked_copy_bytes();
  }
  ~copy_scope(){for(unsigned i=0;i<8;++i){const auto now=owners[i]->tracked_copy_bytes();
    const auto delta=now>=before[i]?now-before[i]:__UINT64_MAX__;
    if(!checked_add(report.copy_bytes,delta,report.copy_bytes))report.copy_bytes=__UINT64_MAX__;
  }}
};
template<class T> bool copy_table(table<T>& destination,const table<T>& source,memory_budget& memory,local::meter& work) noexcept {
  if(destination.size()!=source.size())return fail(work.err,errc::invalid_graph,source.size(),"ordinary source copy extent differs");
  for(uint64_t i=0;i<source.size();++i){if(!work.take())return false;destination[i]=source[i];memory.note_copy(sizeof(T));}
  return true;
}
bool own_source(const graph& source,graph& out,const load_options& requested,rs_context_limits limits,
    uint64_t& paid,bool& cancelled,error& err) noexcept {
  local::meter work{limits,paid,cancelled,err};
  if(!source.finalized||!source.memory||!requested.memory||source.memory==requested.memory)
    return fail(err,errc::invalid_graph,0,"ordinary source copy needs distinct ready providers");
  const graph_plan plan{source.nodes.size(),source.edges.size(),source.mutations.size(),source.alleles.size(),
    source.strings.size(),source.samples.size(),source.annotations.size()};
  if(!work.take()||!out.initialize(plan,requested,err))return false;
  auto& memory=*requested.memory;
  if(!copy_table(out.nodes,source.nodes,memory,work)||!copy_table(out.edges,source.edges,memory,work)||
     !copy_table(out.mutations,source.mutations,memory,work)||!copy_table(out.alleles,source.alleles,memory,work)||
     !copy_table(out.strings,source.strings,memory,work)||!copy_table(out.samples,source.samples,memory,work)||
     !copy_table(out.annotations,source.annotations,memory,work))return false;
  out.format=source.format;out.reference_id=source.reference_id;out.reference_sequence=source.reference_sequence;out.newick=source.newick;
  // Rebuild adjacency, genomes and validation from the owned raw records. No
  // caller genome handle, mutable table or provider pointer authorizes reuse.
  if(!work.take()||!finalize_graph(out,requested,err))return false;
  return work.take(0);
}
struct phase_time {
  uint64_t& elapsed;uint64_t started{clock_ns()};
  ~phase_time(){elapsed+=clock_ns()-started;}
};
struct rank {uint64_t score{},src{},dst{};bool improving{};};
bool better(const rank& a,const rank& b) noexcept {
  return a.score<b.score||(a.score==b.score&&(a.src<b.src||(a.src==b.src&&a.dst<b.dst)));
}
// Bounded lexical owned keys; no pending WORK view or whole donor survives.
struct collector {
  memory_budget& memory;local::ordinary_bridge& bridge;rs_local_enrichment_metrics& report;
  ogi::owned_object_array<local::endpoint> endpoints;
  buffer<rank> ranks,queued;
  bool descriptor_first{};
  error allocation{};
  uint64_t neutral{},improving{},cell_room{};
  void* budget{};
  rs_context_limits (*remaining)(void*) noexcept{};
  bool (*absorb)(void*,uint64_t,uint64_t&,bool) noexcept{};
  collector(memory_budget& m,local::ordinary_bridge& b,rs_local_enrichment_metrics& r) noexcept
    :memory{m},bridge{b},report{r},ranks{m,true},queued{m,true}{}
  static void* allocate(void* p,size_t n) noexcept {auto& s=*static_cast<collector*>(p);return s.memory.allocate(n,s.allocation);}
  static void release(void* p,void* value) noexcept {static_cast<collector*>(p)->memory.deallocate(value);}
  bool prepare(uint64_t n,uint64_t i,error& err) noexcept {
    uint64_t count{};if(!checked_add(n,i,count)||count>__SIZE_MAX__/sizeof(local::endpoint))
      return fail(err,errc::overflow,count,"ordinary enrichment endpoint quota overflows");
    neutral=n;improving=i;
    if(!endpoints.try_allocate(size_t(count),{this,allocate,release})){err=allocation;
      return err.code!=errc::none?false:fail(err,errc::resource_limit,count,"ordinary enrichment endpoint bank refused");}
    return ranks.reserve(size_t(count),err)&&(!descriptor_first||queued.reserve(size_t(count),err));
  }
  bool capture(const working_tree& tree,const spr_result& move,const radius_spr_candidate& candidate,
      const radius_spr_report& scan,error& err) noexcept {
    if(cells(scan,report.fast_used)>cell_room)return fail(err,errc::resource_limit,cells(scan,report.fast_used),"ordinary enrichment cumulative cell limit reached");
    if(candidate.score>scan.baseline_score)return true;
    const rank proposed{candidate.score,candidate.src,candidate.dst,candidate.score<scan.baseline_score};
    const auto quota=proposed.improving?improving:neutral;if(!quota)return true;
    auto& choices=descriptor_first?queued:ranks;
    uint64_t ranked{};bool rank_cancelled{};local::meter rank_work{remaining(budget),ranked,rank_cancelled,err};
    const bool rank_ready=rank_work.take(choices.size()+1);
    if(!absorb(budget,ranked,report.control_work,rank_cancelled)||!rank_ready)return false;
    uint64_t count{},worst=local::none;
    for(size_t i=0;i<choices.size();++i)if(choices[i].improving==proposed.improving){
      ++count;if(worst==local::none||better(choices[size_t(worst)],choices[i]))worst=i;
    }
    if(count==quota&&!better(proposed,choices[size_t(worst)]))return true;
    if(descriptor_first){
      uint64_t paid{};bool cancelled{};local::meter control{remaining(budget),paid,cancelled,err};
      const bool admitted=control.take(1)&&(count<quota?queued.push(proposed,err):(queued[size_t(worst)]=proposed,true));
      if(admitted)memory.note_copy(sizeof(rank));
      return absorb(budget,paid,report.control_work,cancelled)&&admitted;
    }
    local::endpoint key{memory};local::ordinary_bridge_metrics measured{};
    const auto capture_start=clock_ns();
    const bool captured=bridge.capture(tree,move,key,remaining(budget),measured,err);
    report.capture_ns+=clock_ns()-capture_start;
    if(!absorb(budget,measured.work,report.capture_work,measured.cancelled)||!captured)return false;
    for(size_t i=0;i<endpoints.size();++i){const auto& old=endpoints[i];
      if(old.words.size()!=key.words.size())continue;
      bool equal=true;uint64_t paid{};bool cancelled{};
      local::meter work{remaining(budget),paid,cancelled,err};
      for(size_t j=0;j<key.words.size();++j){if(!work.take()){equal=false;break;}
        if(old.words[j]!=key.words[j]){equal=false;break;}}
      if(!absorb(budget,paid,report.control_work,cancelled)||err.code!=errc::none)return false;
      if(equal){++report.duplicates;return true;}
    }
    uint64_t paid{};bool cancelled{};local::meter work{remaining(budget),paid,cancelled,err};
    const bool ready=work.take(5);if(!absorb(budget,paid,report.control_work,cancelled)||!ready)return false;
    local::endpoint* target{};
    if(count<quota){auto next=endpoints.try_emplace_back(memory);
      if(!next)return fail(err,errc::resource_limit,endpoints.size(),"ordinary enrichment endpoint slots exhausted");
      target=*next;if(!ranks.push(proposed,err))return false;
    }else {target=&endpoints[size_t(worst)];ranks[size_t(worst)]=proposed;}
    target->words=static_cast<buffer<uint64_t>&&>(key.words);
    target->members=static_cast<buffer<uint64_t>&&>(key.members);
    memory.note_copy(sizeof(rank)+2*sizeof(buffer<uint64_t>));
    return true;
  }
  bool capture_retained(working_tree& tree,error& err) noexcept {
    if(!descriptor_first)return true;
    // Rank compact descriptors first. Recreate only the bounded retained
    // trials, capture canonical local keys once, then resolve every token.
    // Duplicate keys reduce the explicit bounded pool; no hidden backfill.
    for(const auto& selected:queued){
      uint64_t paid{};bool cancelled{};local::meter control{remaining(budget),paid,cancelled,err};
      const bool admitted=control.take(1);if(!absorb(budget,paid,report.control_work,cancelled)||!admitted)return false;
      spr_result move{};spr_trial_token token{};
      if(!tree.begin_trial(selected.src,selected.dst,move,token,err))return false;
      local::endpoint key{memory};local::ordinary_bridge_metrics measured{};
      const auto capture_start=clock_ns();
      const bool captured=bridge.capture(tree,move,key,remaining(budget),measured,err);
      report.capture_ns+=clock_ns()-capture_start;
      error rollback_error{};const bool restored=tree.rollback_scratch_trial(token,rollback_error);
      const bool charged=absorb(budget,measured.work,report.capture_work,measured.cancelled);
      if(!restored){err=rollback_error;return false;}
      if(!charged||!captured)return false;
      bool duplicate{};
      for(size_t endpoint_index=0;endpoint_index<endpoints.size();++endpoint_index){
        const auto& old=endpoints[endpoint_index];
        if(old.words.size()!=key.words.size())continue;
        bool same=true;uint64_t compared{};bool stopped{};local::meter check{remaining(budget),compared,stopped,err};
        for(size_t i=0;i<key.words.size();++i){if(!check.take()){same=false;break;}
          if(old.words[i]!=key.words[i]){same=false;break;}}
        if(!absorb(budget,compared,report.control_work,stopped)||err.code!=errc::none)return false;
        if(same){duplicate=true;break;}
      }
      if(duplicate){++report.duplicates;continue;}
      auto destination=endpoints.try_emplace_back(memory);
      if(!destination)return fail(err,errc::resource_limit,endpoints.size(),"ordinary retained endpoint slots exhausted");
      if(!ranks.push(selected,err))return false;
      (*destination)->words=static_cast<buffer<uint64_t>&&>(key.words);
      (*destination)->members=static_cast<buffer<uint64_t>&&>(key.members);
      memory.note_copy(sizeof(rank)+2*sizeof(buffer<uint64_t>));
    }
    return true;
  }
};
}

bool rs_local_domain::discard_ordinary_enrichment(rs_local_enrichment_metrics& report,error& err) noexcept {
  report={};
  if(!data_)return fail(err,errc::invalid_graph,0,"ordinary preparation owner is unavailable");
  rs_local_ordinary_detail::destroy(data_->ordinary);
  rs_local_domain_access::refresh(*data_);report.domain=data_->progress;report.summary=data_->refinement.enrichment;
  report.finished=true;return true;
}
bool rs_local_domain::begin_ordinary_enrichment(rs_local_query_basis expected,const graph& ordinary,
    rs_local_enrichment_limits requested,rs_local_enrichment_metrics& report,error& err,ogi::stop_token caller) noexcept {
  return begin_ordinary_enrichment_impl(expected,&ordinary,requested,report,err,caller);
}
bool rs_local_domain::begin_ordinary_enrichment(rs_local_query_basis expected,
    rs_local_enrichment_limits requested,rs_local_enrichment_metrics& report,error& err,ogi::stop_token caller) noexcept {
  return begin_ordinary_enrichment_impl(expected,nullptr,requested,report,err,caller);
}
bool rs_local_domain::begin_ordinary_enrichment_impl(rs_local_query_basis expected,const graph* input,
    rs_local_enrichment_limits requested,rs_local_enrichment_metrics& report,error& err,ogi::stop_token caller) noexcept {
  const graph empty{};const auto& ordinary=input?*input:empty;
  report={};err={};phase_time preparation_time{report.preparation_ns};
  if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"ordinary preparation needs a ready owner");
  auto& s=*data_;rs_local_domain_access::refresh(s);report.domain=s.progress;report.summary=s.refinement.enrichment;
  if(expected.owner!=this||expected.generation!=generation_||!expected.revision||expected.revision!=s.model.revision){report.stale=true;
    return fail(err,errc::invalid_graph,expected.revision,"ordinary preparation basis is stale");}
  if(s.prepared||s.ordinary||!s.verification.completed||s.model.ports.empty()||!valid(requested.cumulative)||!valid(requested.proposal_policy)||
     !requested.kernel.work.max_work||!requested.kernel.max_classes||!requested.kernel.tile_classes||requested.kernel.tile_classes>64||
     requested.ordinary.trial_scoring!=fitch_trial_scoring::sparse||!requested.ordinary.tile_sites)
    return fail(err,errc::invalid_graph,0,"ordinary preparation needs closed owned roles and explicit sparse limits");
  if(fast_policy(requested.proposal_policy,requested.ordinary)&&!valid_numeric(requested.ordinary))
    return fail(err,errc::invalid_graph,0,"ordinary fast preparation needs finite positive numerical limits");
  memory_budget* roles[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,
    s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
  for(auto* role:roles)if(role==ordinary.memory)return fail(err,errc::invalid_graph,0,"ordinary source aliases an owned role");
  if(s.budgets.context->current()||s.budgets.local_owner->current())return fail(err,errc::invalid_graph,0,"ordinary preparation roles are occupied");
  auto policy=requested.cumulative;const auto old=s.refinement.enrichment;if(old.bound)narrow(policy,old.policy);
  if(old.attempts>=policy.max_rounds||old.ordinary_objectives>=policy.max_objectives||old.ordinary_cells>=policy.max_cells)
    return fail(err,errc::resource_limit,old.attempts,"ordinary preparation cumulative policy exhausted");
  auto kernel=requested.kernel;kernel.work.max_work=minimum(kernel.work.max_work,
    minimum(s.model.limits.kernel.work.max_work,s.cursor.policy.search.local.kernel.work.max_work));
  kernel.max_classes=minimum(kernel.max_classes,s.model.limits.kernel.max_classes);
  kernel.tile_classes=minimum(kernel.tile_classes,s.model.limits.kernel.tile_classes);
  const auto entry=s.cursor.acquisition.spent;const auto operation=s.cursor.remaining(local::work_role::acquisition,kernel.work.max_work);
  if(operation<=terminal_cells||kernel.max_classes<s.model.classes)return fail(err,errc::resource_limit,entry,"ordinary preparation lacks WORK");
  ogi::stop_source linked;const auto stop=[&]() noexcept {(void)linked.request_stop();};
  ogi::stop_callback requested_stop{kernel.cancellation,stop},caller_stop{caller,stop};kernel.cancellation=linked.get_token();
  const auto remaining=[&]() noexcept {auto out=kernel;const auto used=s.cursor.acquisition.spent-entry;
    out.work.max_work=used<=operation&&terminal_cells<=operation-used?operation-used-terminal_cells:0;return out;};
  const auto absorb=[&](uint64_t amount,uint64_t& phase,bool cancelled=false) noexcept {
    report.cancelled|=cancelled;const auto used=s.cursor.acquisition.spent-entry;
    if(used>operation||terminal_cells>operation-used||amount>operation-used-terminal_cells)
      return fail(err,errc::overflow,amount,"ordinary preparation exceeded admitted WORK");
    return s.cursor.absorb(local::work_role::acquisition,amount,err)&&add(phase,amount,err);
  };
  copy_scope copies{s.budgets,report};report.attempted=true;
  const auto controller_before=s.budgets.controller->current(),observation_before=s.budgets.observations->current();
  auto* allocation=s.budgets.controller->allocate(sizeof(rs_local_ordinary_detail::preparation),err);
  auto* staged=allocation?::new(allocation) rs_local_ordinary_detail::preparation{s.budgets}:nullptr;
  working_fitch_index_metrics index{};
  const bool ready=staged&&[&]() noexcept {
    staged->controller_baseline=controller_before;staged->observation_baseline=observation_before;
    if(linked.stop_requested()){report.cancelled=true;return fail(err,errc::resource_limit,0,"ordinary preparation cancelled before input capture");}
    if(!staged->carrier.share_from(s.carrier(),err))return false;
    auto options=s.output;
    if(input){
    // Validate raw observations BEFORE any ordinary concrete-genome projection.
    rs_tree incoming;options.memory=s.budgets.controller;rs_score_metrics observed{};
    const bool observed_ok=incoming.initialize(ordinary,options,remaining().work,observed,err);
    if(!absorb(observed.work,report.observation_work)||!observed_ok)return false;
    if(linked.stop_requested()){report.cancelled=true;return fail(err,errc::resource_limit,0,"ordinary preparation cancelled after input capture");}
    rs_compat_metrics compared{};const bool same=s.carrier().compatible_observations(incoming,*s.budgets.scratch,remaining().work,compared,err,true);
    if(!absorb(compared.work,report.observation_work)||!same)return false;
    if(!compared.compatible||incoming.physical_leaf_count()!=incoming.leaf_count())
      return fail(err,errc::unsupported,0,"ordinary preparation rejects ambiguous/condensed or changed observations");
    // Admit a conservative synchronous validation span before invoking the
    // existing validator. In this ordinary route every non-UA indegree is1
    // and arity is0/2, so its general-DAG leaf-set path is unreachable.
    uint64_t bound=ordinary.nodes.size(),planned{};bool plan_cancelled{};
    local::meter planning{remaining(),planned,plan_cancelled,err};
    const bool planned_ok=[&]() noexcept {
      if(!ordinary.nodes.size()||ordinary.edges.size()!=ordinary.nodes.size()-1||ordinary.root>=ordinary.nodes.size())
        return fail(err,errc::unsupported,0,"ordinary preparation needs one binary tree");
      const uint64_t spans[]{ordinary.edges.size(),ordinary.mutations.size(),ordinary.alleles.size(),ordinary.strings.size(),ordinary.samples.size(),ordinary.annotations.size()};
      for(const auto span:spans)if(!checked_add(bound,span,bound))return fail(err,errc::overflow,0,"ordinary validation span overflows");
      for(uint64_t id=0;id<ordinary.nodes.size();++id){if(!planning.take())return false;const auto& node=ordinary.nodes[id];
        if((id==ordinary.root?(node.kind!=node_kind::ua||node.incoming_count||node.outgoing_count!=1):
            (node.incoming_count!=1||(node.kind==node_kind::leaf?node.outgoing_count!=0:node.kind!=node_kind::inner||node.outgoing_count!=2))))
          return fail(err,errc::unsupported,id,"ordinary preparation rejects polytomy or changed adjacency policy");
      }
      for(uint64_t id=0;id<ordinary.edges.size();++id){if(!planning.take())return false;const auto& edge=ordinary.edges[id];
        if(edge.parent>=ordinary.nodes.size()||edge.child>=ordinary.nodes.size())return fail(err,errc::invalid_graph,id,"ordinary validation edge escapes source");
        if(!checked_add(bound,ordinary.nodes[edge.parent].genome.count,bound)||!checked_add(bound,ordinary.nodes[edge.child].genome.count,bound))
          return fail(err,errc::overflow,id,"ordinary validation genome span overflows");
      }
      return checked_mul(bound,128,bound)||fail(err,errc::overflow,0,"ordinary validation traversal bound overflows");
    }();
    if(!absorb(planned,report.preparation_work,plan_cancelled)||!planned_ok)return false;
    if(bound>remaining().work.max_work)return fail(err,errc::resource_limit,bound,"ordinary validation cannot admit its complete synchronous span");
    validation_metrics validation{};const bool valid_source=validate_semantics(ordinary,options,err,&validation);
    uint64_t validated{};const uint64_t validation_cells[]{validation.nodes_checked,validation.edges_checked,validation.genome_branch_visits,validation.genome_leaf_visits};
    for(const auto n:validation_cells)if(!checked_add(validated,n,validated))return fail(err,errc::overflow,0,"ordinary source validation WORK overflows");
    if(!absorb(validated,report.preparation_work)||!valid_source)return false;
    uint64_t cloned{};bool cancelled{};options.memory=s.budgets.observations;
    options.native_clade_cancellation=linked.get_token();options.max_native_clade_work=remaining().work.max_work;
    const bool cloned_ok=own_source(ordinary,staged->source,options,remaining(),cloned,cancelled,err);
    if(!absorb(cloned,report.preparation_work,cancelled)||!cloned_ok)return false;
    }else{
      options.memory=s.budgets.observations;rs_local_ordinary_detail::source_metrics projected{};
      const bool made=rs_local_ordinary_detail::source_access::build(s.carrier(),staged->source,options,
        *s.budgets.scratch,remaining(),projected,err);
      report.fast_eligible=projected.supported;
      if(!absorb(projected.work,report.preparation_work,projected.cancelled)||!made)return false;
    }
    options.memory=s.budgets.local_owner;
    if(linked.stop_requested())return fail(err,errc::resource_limit,0,"ordinary preparation cancelled before WORK");
    if(!staged->tree.initialize(staged->source,options,err,{1}))return false;
    local::ordinary_bridge_metrics binding{};
    const auto bridge_start=clock_ns();
    const bool bound_ok=staged->bridge.initialize(staged->carrier,s.model,0,staged->source,staged->tree,remaining(),binding,err,false);
    report.bridge_ns+=clock_ns()-bridge_start;
    if(!absorb(binding.work,report.bridge_work,binding.cancelled)||!bound_ok)return false;
    staged->algorithm=requested.ordinary;
    staged->proposal_policy=requested.proposal_policy;staged->fast=fast_policy(requested.proposal_policy,requested.ordinary);
    report.fast_eligible=true;report.fast_used=staged->fast;
    report.fast_fallback=requested.proposal_policy==rs_local_enrichment_proposal_policy::source_best&&!staged->fast;
    report.proposal_policy=staged->fast?requested.proposal_policy:rs_local_enrichment_proposal_policy::all_pairs;
    const bool indexed=staged->fast&&requested.ordinary.direct_sparse_build?
      staged->index.prepare_sparse_events(staged->tree,requested.ordinary,working_fitch_leaf_access::stream,index,err,linked.get_token()):
      staged->index.prepare(staged->tree,requested.ordinary,working_fitch_leaf_access::stream,index,err,nullptr,linked.get_token());
    report.ordinary.index=index;
    if(staged->fast){report.ordinary.baseline_scored=indexed;
      if(indexed){report.ordinary.baseline_score=report.ordinary.score=staged->index.baseline_score();
        report.ordinary.baseline_ua_score=report.ordinary.ua_score=staged->index.baseline_ua_score();}
      if(indexed&&!staged->index.bind_lane(staged->tree,*s.budgets.context,staged->fast_query,err))return false;}
    if(!indexed||linked.stop_requested())return false;
    if(cells(report.ordinary,staged->fast)>policy.max_cells-old.ordinary_cells)
      return fail(err,errc::resource_limit,0,"ordinary preparation baseline exceeds cumulative cell limit");
    return true;
  }();
  report.cancelled|=linked.stop_requested();const bool publish=ready&&!report.cancelled;
  if(!input&&!publish&&!report.cancelled&&!report.fast_eligible&&err.code==errc::unsupported)report.fast_fallback=true;
  if(!publish&&err.code==errc::none)fail(err,report.cancelled?errc::resource_limit:errc::invalid_graph,0,
    report.cancelled?"ordinary preparation cancelled before publication":"ordinary preparation failed before publication");
  // As with enrichment, retain paid prefix history even when preparation fails.
  if(!s.cursor.absorb(local::work_role::acquisition,terminal_cells,err)){rs_local_ordinary_detail::destroy(staged);return false;}
  report.control_work+=terminal_cells;report.work=s.cursor.acquisition.spent-entry;
  auto summary=old;summary.bound=true;summary.policy=policy;summary.last_port=0;summary.input_revision=summary.result_revision=expected.revision;
  summary.stop=publish?rs_local_enrichment_stop::complete:report.cancelled?rs_local_enrichment_stop::cancelled:
    err.code==errc::resource_limit?rs_local_enrichment_stop::work_limit:rs_local_enrichment_stop::invalid;
  const auto numerical=cells(report.ordinary,report.fast_used);
  if(!add(summary.attempts,1,err)||!add(publish?summary.finished:summary.failures,1,err)||!add(summary.work,report.work,err)||
    !add(summary.ordinary_objectives,uint64_t(index.serial_baseline_objective||report.ordinary.baseline_scored),err)||!add(summary.ordinary_cells,numerical,err)){
    rs_local_ordinary_detail::destroy(staged);return false;}
  s.refinement.enrichment=summary;s.budgets.controller->note_copy(sizeof(summary));
  if(publish){
    staged->work=report.work;
    for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
      if(now<copies.before[i]||!add(staged->copies,now-copies.before[i],err)){rs_local_ordinary_detail::destroy(staged);return false;}}
    staged->observe();s.ordinary=staged;staged=nullptr;
  }
  rs_local_ordinary_detail::destroy(staged);
  report.preparation_ready=publish;report.finished=publish;
  if(publish){report.preparation_current_bytes=s.ordinary->current;report.preparation_peak_bytes=s.ordinary->peak;
    report.preparation_copy_bytes=s.ordinary->copies;}
  rs_local_domain_access::refresh(s);report.domain=s.progress;report.summary=summary;
  return publish;
}
bool rs_local_domain::enrich_prepared_part(rs_local_query_basis expected,uint64_t port,rs_local_enrichment_limits requested,
    rs_local_enrichment_metrics& report,error& err,ogi::stop_token stop) noexcept {
  if(!data_||!data_->ordinary){report={};return fail(err,errc::invalid_graph,0,"ordinary enrichment needs an owned preparation");}
  return enrich_ordinary_part(expected,data_->ordinary->source,port,requested,report,err,stop);
}

bool rs_local_domain::inspect_enrichment(rs_local_enrichment_summary& out,error& err) const noexcept {
  if(!data_)return fail(err,errc::invalid_graph,0,"ordinary enrichment owner is unavailable");
  out=data_->refinement.enrichment;return true;
}

bool rs_local_domain::enrich_ordinary_part(rs_local_query_basis expected,const graph& ordinary,uint64_t port,
    rs_local_enrichment_limits requested,rs_local_enrichment_metrics& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};
  if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"ordinary enrichment needs a ready domain");
  auto& s=*data_;
  const auto expose=[&]() noexcept {rs_local_domain_access::refresh(s);report.domain=s.progress;
    report.summary=s.refinement.enrichment;};
  expose();
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision||!expected.revision){
    report.stale=true;return fail(err,errc::invalid_graph,expected.revision,"ordinary enrichment basis is stale");}
  if(s.prepared||!s.verification.completed||!s.carrier().usable())
    return fail(err,errc::invalid_graph,0,"ordinary enrichment needs a closed verified carrier");
  const bool warm=s.ordinary&& &ordinary==&s.ordinary->source;
  if(s.ordinary&&!warm)return fail(err,errc::invalid_graph,0,"use the source-free warm enrichment on an owned preparation");
  if(port>=s.model.ports.size()||s.model.ports.empty()||!valid(requested.cumulative)||!valid(requested.proposal_policy)||!requested.radius||!requested.pair_cap||
     (!requested.neutral&&!requested.improving)||!requested.kernel.work.max_work||!requested.kernel.max_classes||
     !requested.kernel.tile_classes||requested.kernel.tile_classes>64||!requested.ordinary.tile_sites||
     requested.ordinary.trial_scoring!=fitch_trial_scoring::sparse)
    return fail(err,errc::invalid_graph,port,"ordinary enrichment needs a current PLAN envelope and explicit sparse bounded limits");
  if(fast_policy(requested.proposal_policy,requested.ordinary)&&!valid_numeric(requested.ordinary))
    return fail(err,errc::invalid_graph,port,"ordinary fast enrichment needs finite positive numerical limits");
  if(warm&&(requested.proposal_policy!=s.ordinary->proposal_policy||
      fast_policy(requested.proposal_policy,requested.ordinary)!=s.ordinary->fast))
    return fail(err,errc::invalid_graph,port,"ordinary prepared proposal policy cannot change behind its bound lane");
  // The fast lifetime is the owned preparation. A cold external input retains
  // the legacy route rather than silently refilling a temporary numeric lane.
  const bool use_fast=warm&&s.ordinary->fast;
  report.fast_used=use_fast;
  report.fast_fallback=requested.proposal_policy==rs_local_enrichment_proposal_policy::source_best&&!use_fast;
  report.proposal_policy=use_fast?requested.proposal_policy:rs_local_enrichment_proposal_policy::all_pairs;
  memory_budget* roles[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,
      s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
  for(auto* role:roles)
    if(!warm&&role==ordinary.memory)return fail(err,errc::invalid_graph,0,"ordinary enrichment source aliases an owned domain role");
  if((!warm&&(s.budgets.context->current()||s.budgets.local_owner->current()))||
     control::uses_budget(s.language,s.budgets.scratch)||control::uses_budget(s.language,s.budgets.context)||
     control::uses_budget(s.language,s.budgets.local_owner))
    return fail(err,errc::invalid_graph,0,"ordinary enrichment needs exclusive transient roles");
  auto policy=requested.cumulative;const auto old=s.refinement.enrichment;
  if(old.bound)narrow(policy,old.policy);
  const auto refuse=[&](rs_local_enrichment_stop stop,const char* why) noexcept {
    report.summary.stop=stop;return fail(err,errc::resource_limit,old.attempts,why);};
  if(old.attempts>=policy.max_rounds)return refuse(rs_local_enrichment_stop::round_limit,"ordinary enrichment round limit reached");
  const auto baseline_objectives=uint64_t(!warm);
  if(old.ordinary_objectives>=policy.max_objectives||policy.max_objectives-old.ordinary_objectives<=baseline_objectives)
    return refuse(rs_local_enrichment_stop::objective_limit,"ordinary enrichment objective limit reached");
  if(old.ordinary_cells>=policy.max_cells)return refuse(rs_local_enrichment_stop::work_limit,"ordinary enrichment cell limit reached");
  // Fixed-binary sparse edits have at most four removed/new edges. Reserve
  // diagnostic headroom for the baseline plus one query crossing the soft
  // cell boundary; no arithmetic wrap may erase a paid numerical prefix.
  uint64_t cell_tail{},cell_ceiling{};
  if(!checked_mul(requested.ordinary.max_node_site_work,32,cell_tail))
    return refuse(rs_local_enrichment_stop::work_limit,"ordinary enrichment cell counters lack query-tail headroom");
  // Numerical removal precedes the first destination callback. Its entire
  // finite lane allowance bounds these extra cells independently of the
  // legacy one-pass plane: at most three reported cells per paid native unit.
  uint64_t numeric_tail{};
  if((use_fast&&(!checked_mul(requested.ordinary.numeric_source_work,3,numeric_tail)||
       !checked_add(cell_tail,numeric_tail,cell_tail)))||
     !checked_add(policy.max_cells,cell_tail,cell_ceiling))
    return refuse(rs_local_enrichment_stop::work_limit,"ordinary enrichment cell counters lack query-tail headroom");
  if(old.captured>=policy.max_retained)return refuse(rs_local_enrichment_stop::retention_limit,"ordinary enrichment retention limit reached");
  uint64_t quota{};
  if(!checked_add(requested.neutral,requested.improving,quota)||quota>policy.max_retained-old.captured)
    return fail(err,errc::invalid_graph,quota,"ordinary enrichment quotas exceed remaining cumulative retention");
  uint64_t context_room{};
  if(!checked_add(old.context_objectives,quota,context_room)||!checked_add(context_room,1,context_room))
    return refuse(rs_local_enrichment_stop::work_limit,"ordinary enrichment context counters lack terminal headroom");
  auto kernel=requested.kernel;
  kernel.work.max_work=minimum(600000000000ULL,minimum(kernel.work.max_work,
    minimum(s.model.limits.kernel.work.max_work,s.cursor.policy.search.local.kernel.work.max_work)));
  kernel.max_classes=minimum(kernel.max_classes,minimum(s.model.limits.kernel.max_classes,s.cursor.policy.search.local.kernel.max_classes));
  kernel.tile_classes=minimum(kernel.tile_classes,minimum(s.model.limits.kernel.tile_classes,s.cursor.policy.search.local.kernel.tile_classes));
  const auto entry=s.cursor.acquisition.spent;
  const auto operation=s.cursor.remaining(local::work_role::acquisition,kernel.work.max_work);
  if(operation<=terminal_cells||kernel.max_classes<s.model.classes)
    return refuse(rs_local_enrichment_stop::work_limit,"ordinary enrichment lacks full-pattern/control WORK");
  ogi::stop_source linked;const auto stop=[&]() noexcept {(void)linked.request_stop();};
  ogi::stop_callback requested_stop{requested.kernel.cancellation,stop},caller_stop{caller,stop};
  kernel.cancellation=linked.get_token();
  struct budget_binding {
    local::epoch& cursor;uint64_t entry,operation;rs_context_limits kernel;rs_local_enrichment_metrics& report;error& err;
    rs_context_limits remaining() noexcept {auto result=kernel;const auto used=cursor.acquisition.spent-entry;
      result.work.max_work=used<=operation&&terminal_cells<=operation-used?operation-used-terminal_cells:0;return result;}
    bool absorb(uint64_t work,uint64_t& phase,bool cancelled=false) noexcept {
      report.cancelled|=cancelled;const auto used=cursor.acquisition.spent-entry;
      if(used>operation||terminal_cells>operation-used||work>operation-used-terminal_cells)return fail(err,errc::overflow,work,"ordinary enrichment phase exceeded admitted WORK");
      return cursor.absorb(local::work_role::acquisition,work,err)&&add(phase,work,err);
    }
    bool take(uint64_t count) noexcept {uint64_t paid{};bool cancelled{};local::meter work{remaining(),paid,cancelled,err};
      const bool okay=work.take(count);return absorb(paid,report.control_work,cancelled)&&okay;}
  } budget{s.cursor,entry,operation,kernel,report,err};
  copy_scope copies{s.budgets,report};report.attempted=true;
  rs_local_enrichment_stop outcome=rs_local_enrichment_stop::invalid;
  uint64_t ordinary_objectives{},retired_ports{},retired_contexts{},result_port{port};bool completed{};
  local::values staged{*s.budgets.domain};rs_conditional_chart_builder compiled;
  const bool done=[&]() noexcept {
    working_tree cold_work;auto& work=warm?s.ordinary->tree:cold_work;
    auto options=s.output;options.memory=s.budgets.local_owner;
    struct observe_topology {working_tree& tree;rs_local_enrichment_metrics& report;
      ~observe_topology(){report.topology=tree.metrics;}} topology{work,report};
    const auto cap=minimum(requested.pair_cap,policy.max_objectives-old.ordinary_objectives-baseline_objectives);
    uint64_t extra{1};if(!use_fast&&!checked_add(cap,1,extra))return fail(err,errc::overflow,cap,"ordinary enrichment trial plan overflows");
    if(!warm&&!work.initialize(ordinary,options,err,{extra}))return false;
    local::ordinary_bridge cold_bridge{*s.budgets.controller,*s.budgets.context,*s.budgets.scratch};
    auto& bridge=warm?s.ordinary->bridge:cold_bridge;
    local::ordinary_bridge_metrics prepared{};
    const auto bridge_start=clock_ns();
    const bool prepared_ok=warm?bridge.select_part(s.carrier(),s.model,port,budget.remaining(),prepared,err):
      bridge.initialize(s.carrier(),s.model,port,ordinary,work,budget.remaining(),prepared,err);
    report.bridge_ns+=clock_ns()-bridge_start;
    report.preparation_reused=warm;report.context_reused=prepared.context_reused;
    if(warm&&!add(s.ordinary->copies,prepared.copy_bytes,err))return false;
    report.context_prepare_work=prepared.context_work;report.observation_work=prepared.observation_work;
    if(!add(report.context_objectives,prepared.context_identity_objectives,err)||
       !budget.absorb(prepared.work,report.bridge_work,prepared.cancelled)||!prepared_ok)return false;
    report.fast_eligible=true;
    collector bank{*s.budgets.controller,bridge,report};bank.cell_room=policy.max_cells-old.ordinary_cells;bank.descriptor_first=warm||use_fast;
    bank.budget=&budget;bank.remaining=[](void* b) noexcept {return static_cast<budget_binding*>(b)->remaining();};
    bank.absorb=[](void* b,uint64_t n,uint64_t& p,bool c) noexcept {return static_cast<budget_binding*>(b)->absorb(n,p,c);};
    if(!budget.take(3)||!bank.prepare(requested.neutral,requested.improving,err))return false;
    buffer<radius_spr_candidate> candidates{*s.budgets.controller,true};
    if(!use_fast){
      if(cap>__SIZE_MAX__/sizeof(radius_spr_candidate))return fail(err,errc::resource_limit,cap,"ordinary enrichment candidate journal exceeds address space");
      if(!budget.take(cap)||!candidates.resize(size_t(cap),err))return false;
    }
    radius_spr_job scan{};scan.working=&work;scan.memory=s.budgets.scratch;scan.options=s.output;scan.options.memory=scan.memory;
    scan.algorithm=requested.ordinary;scan.operation={requested.radius,cap,working_fitch_scoring::affected_ancestors};
    scan.candidates=candidates.data();scan.candidate_capacity=candidates.size();
    radius_spr_detail::part_capture capture{&bank,
      [](void* b,const radius_spr_detail::lateral_pair& p) noexcept {return static_cast<collector*>(b)->bridge.legal(p.src,p.dst);},
      [](void* b,const working_tree& w,const spr_result& m,const radius_spr_candidate& p,const radius_spr_report& r,error& e) noexcept {
        return static_cast<collector*>(b)->capture(w,m,p,r,e);}};
    const bool scanned=use_fast?[&]() noexcept {
      // One immutable full carrier, one persistent numerical allowance. Legal
      // filtering is serial and precedes every cutoff/tie update in SEARCH.
      auto& owner=*s.ordinary;auto& query=owner.fast_query;auto& measured=scan.report;
      struct retire_source {working_fitch_detail::scan_index::query_lane& lane;
        ~retire_source(){lane.end_source();}} retire{query};
      measured.attempted=true;
      if(!budget.take(work.live_node_count()))return false;
      working_fitch_detail::sparse_publication_view current{};
      if(!owner.index.publication_view(work,current,err))return false;
      uint64_t context_total{},context_ua{};
      if(!budget.take(1)||!bridge.context_baseline(context_total,context_ua,err))return false;
      if(context_total!=current.total||context_ua!=current.ua_score)
        return fail(err,errc::invalid_graph,port,"ordinary baseline differs from the exact RS context TOTAL/UA");
      measured.baseline_scored=true;
      measured.baseline_score=measured.score=current.total;
      measured.baseline_ua_score=measured.ua_score=current.ua_score;
      struct filter {budget_binding& budget;local::ordinary_bridge& bridge;
        const radius_spr_report& measured;uint64_t cell_room;} domain{budget,bridge,measured,bank.cell_room};
      for(uint64_t src=0;src<work.node_slots();++src){
        if(!budget.take(1))return false;
        if(!work.node_at(src).active||src==work.root()||src==work.tree_root()||!bridge.source_eligible(src))continue;
        if(measured.pairs==cap){measured.incomplete=true;return true;}
        // At most one eligibility callback per CURRENT destination. Reserve
        // its full possible span, but charge only actual calls. Numeric work
        // cannot consume this reservation while callbacks debit the same W.
        const auto room=budget.remaining().work.max_work,callbacks=work.live_node_count();
        if(room<=callbacks)return fail(err,errc::resource_limit,room,"ordinary fast query lacks numerical/callback WORK");
        auto algorithm=requested.ordinary;
        const auto numerical=room-callbacks;
        const auto ceiling=numerical>__UINT64_MAX__-owner.numeric_work?__UINT64_MAX__:owner.numeric_work+numerical;
        algorithm.numeric_source_work=minimum(algorithm.numeric_source_work,ceiling);
        if(algorithm.numeric_source_work<=owner.numeric_work)
          return fail(err,errc::resource_limit,owner.numeric_work,"ordinary fast lifetime numerical allowance exhausted");
        working_fitch_detail::source_search_limits limits{};
        limits.radius=requested.radius;limits.max_pairs=cap-measured.pairs;
        limits.strict_upper=current.total;limits.allow_equal=true;limits.equal_ties_by_id=true;
        limits.domain={&domain,[](void* p,uint64_t source,uint64_t destination,bool& eligible,error& problem) noexcept {
          auto& binding=*static_cast<filter*>(p);
          if(!binding.budget.take(1))return false;
          // Source preparation and the preceding completed point have paid
          // their cells. Stop before admitting another destination, retaining
          // the existing one-query tail rather than a whole-source overrun.
          const auto used=cells(binding.measured,true);
          if(used>binding.cell_room)
            return fail(problem,errc::resource_limit,used,"ordinary fast candidate crossed cumulative cell limit");
          eligible=binding.bridge.legal(source,destination);return true;
        }};
        working_fitch_detail::source_search_result result{};
        const auto before=measured.index.numeric_source_work;
        if(!add(report.source_searches,1,err))return false;
        const bool searched=query.search_source(work,src,algorithm,limits,measured.index,result,err,linked.get_token());
        const auto after=measured.index.numeric_source_work;
        if(after<before)return fail(err,errc::overflow,src,"ordinary numerical prefix counter decreased");
        const auto spent=after-before;
        // Retain paid failed prefixes before propagating the original error.
        if(!add(owner.numeric_work,spent,err)||!budget.absorb(spent,report.ordinary_work,result.cancelled)||
           !add(report.legal_checks,result.domain_checks,err)||!add(report.filtered_pairs,result.pairs_filtered,err)||
           !add(report.source_prunes,uint64_t(result.source_pruned),err)||
           !add(measured.pairs,result.pairs_considered,err)||!add(measured.invalid_pairs,result.pairs_invalid,err)||
           !add(measured.scored_pairs,result.pairs_exact,err))return false;
        measured.query_count=measured.index.queries;measured.cancelled|=result.cancelled;
        if(!searched)return false;
        if(cells(measured,true)>bank.cell_room)
          return fail(err,errc::resource_limit,cells(measured,true),"ordinary fast query crossed cumulative cell limit");
        if(result.found){
          // Compact ranking descriptor only; it is deliberately not a pending
          // trial/UA receipt. Capture_retained later recreates and rolls back
          // just the bounded retained endpoint keys before RS F/G evaluation.
          radius_spr_candidate endpoint{};endpoint.src=src;endpoint.dst=result.dst;endpoint.score=result.total;
          if(!bank.capture(work,{},endpoint,measured,err))return false;
        }
        if(result.limit_reached||!result.completed){measured.incomplete=true;return true;}
      }
      report.fast_complete=true;return true;
    }():radius_spr_detail::run_scan(scan,linked.get_token(),&capture,warm?&s.ordinary->index:nullptr);
    report.ordinary=scan.report;report.cancelled|=scan.report.cancelled;
    ordinary_objectives=uint64_t(scan.report.index.serial_baseline_objective)+
      scan.report.index.sparse_trial_objectives;
    report.captured=bank.endpoints.size();
    // Pair-cap prefixes contain only complete, already rolled-back objectives.
    // Allocation/capture/cancellation failures never publish a partial union.
    if(!scanned&&!scan.report.incomplete){if(scan.problem.code!=errc::none||err.code==errc::none)err=scan.problem;
      if(err.code==errc::none)fail(err,errc::invalid_graph,0,"ordinary enrichment scan failed without a cause");
      return false;}
    if(cells(scan.report,use_fast)>bank.cell_room)return fail(err,errc::resource_limit,cells(scan.report,use_fast),"ordinary enrichment baseline crossed cumulative cell limit");
    if(!scanned)err={};
    const bool captured=bank.capture_retained(work,err);report.captured=bank.endpoints.size();
    if(!captured)return false;
    outcome=scan.report.incomplete?(cap<requested.pair_cap?rs_local_enrichment_stop::objective_limit:
      rs_local_enrichment_stop::incomplete):rs_local_enrichment_stop::complete;
    local::metrics copied{};const auto copy_start=clock_ns();
    const bool copied_ok=local::copy(staged,s.model,budget.remaining(),copied,err);
    report.staging_ns+=clock_ns()-copy_start;
    if(!budget.absorb(copied.work,report.staging_work,copied.cancelled)||!copied_ok)return false;
    for(size_t i=0;i<bank.endpoints.size();++i){
      auto& endpoint=bank.endpoints[i];
      local::values merged{*s.budgets.domain};buffer<uint64_t> changed{*s.budgets.scratch,true};bool outside{};
      struct phase_binding {budget_binding& budget;rs_local_enrichment_metrics& report;} phase{budget,report};
      const local::endpoint_stage_control stage_control{&phase,
        [](void* p) noexcept {return static_cast<phase_binding*>(p)->budget.remaining();},
        [](void* p,uint64_t n,bool c) noexcept {auto& v=*static_cast<phase_binding*>(p);return v.budget.absorb(n,v.report.staging_work,c);},nullptr};
      local::endpoint_stage_metrics measured{};
      if(!add(report.membership_checks,1,err))return false;
      const auto stage_start=clock_ns();
      const bool staged_ok=local::stage_endpoint(staged,s.carrier(),bridge.cut(),endpoint,merged,*s.budgets.scratch,changed,outside,stage_control,measured,err);
      report.staging_ns+=clock_ns()-stage_start;
      // This is the exact splice/projection/full-language merge, not a hash,
      // scalar score or endpoint-only equality check. Its actual work is
      // already charged by STAGE_CONTROL and is reported here as a subset.
      if(!add(report.membership_work,measured.work,err)||!staged_ok)return false;
      if(outside)return fail(err,errc::invalid_graph,port,"ordinary enrichment endpoint changes the outside seam");
      for(auto changed_port:changed){
        if(changed_port>=staged.ports.size())return fail(err,errc::invalid_graph,changed_port,"ordinary change escapes its input PLAN");
        const auto set=staged.ports[size_t(changed_port)].members;uint64_t input=local::none;
        for(size_t p=0;p<s.model.ports.size();++p){const auto original=s.model.ports[p].members;
          if(!budget.take(1))return false;
          if(set.count!=original.count)continue;
          bool same=true;for(uint64_t i=0;i<set.count;++i){if(!budget.take(1))return false;
            if(staged.members[size_t(set.first+i)]!=s.model.members[size_t(original.first+i)]){same=false;break;}}
          if(same){input=p;break;}
        }
        if(input==local::none)return fail(err,errc::invalid_graph,changed_port,"ordinary change has no input member key");
        auto ancestor=input;
        for(size_t depth=0;ancestor!=port&&ancestor!=local::none&&depth<s.model.ports.size();++depth){
          if(!budget.take(1))return false;
          if(ancestor>=s.model.ports.size())return fail(err,errc::invalid_graph,ancestor,"ordinary enrichment descendant escapes PLAN");
          ancestor=s.model.ports[size_t(ancestor)].parent;
        }
        if(ancestor!=port)return fail(err,errc::invalid_graph,changed_port,"ordinary enrichment changes a port outside its selected envelope");
      }
      if(changed.empty()){
        if(!add(report.membership_hits,1,err)||!add(report.duplicates,1,err))return false;
        continue;
      }
      // A changed grammar, including exact definition transport, has no
      // cached current-context score receipt for this endpoint. Structural
      // containment alone does not establish its contextual objective.
      local::ordinary_bridge_metrics scored{};
      const auto context_start=clock_ns();const bool score_ok=bridge.score(endpoint,budget.remaining(),scored,err);
      report.context_ns+=clock_ns()-context_start;
      if(!add(report.context_objectives,scored.conditional_objectives,err)||
         !budget.absorb(scored.work,report.context_work,scored.cancelled)||!score_ok)return false;
      if(endpoint.contextual_total!=bank.ranks[i].score||endpoint.contextual_total>scan.report.baseline_score)
        return fail(err,errc::invalid_graph,i,"ordinary nonworsening endpoint disagrees with its exact RS context");
      if(!add(report.new_contexts,measured.new_contexts,err)||!add(retired_ports,measured.retired_ports,err)||
         !add(retired_contexts,measured.retired_contexts,err))return false;
      rs_local_domain_access::exchange_values(staged,merged);++report.admitted;
    }
    if(report.admitted){
      result_port=local::none;const auto input=s.model.ports[size_t(port)].members;
      for(size_t p=0;p<staged.ports.size();++p){const auto set=staged.ports[p].members;
        if(!budget.take(1))return false;
        if(set.count!=input.count||staged.ports[p].role!=s.model.ports[size_t(port)].role)continue;
        bool same=true;for(uint64_t i=0;i<set.count;++i){if(!budget.take(1))return false;
          if(staged.members[size_t(set.first+i)]!=s.model.members[size_t(input.first+i)]){same=false;break;}}
        if(same){result_port=p;break;}
      }
      if(result_port==local::none)return fail(err,errc::invalid_graph,port,"ordinary selected envelope disappeared during admission");
      rs_conditional_chart_update_metrics measured{};
      const auto compile_start=clock_ns();
      const bool built=control::initialize_local(compiled,s.carrier(),staged,*s.budgets.domain,*s.budgets.scratch,
        budget.remaining(),measured,err,&s.language);
      report.compile_ns+=clock_ns()-compile_start;
      if(!budget.absorb(measured.update.work,report.compile_work,measured.update.cancelled)||!built)return false;
    }else if(outcome==rs_local_enrichment_stop::complete)outcome=rs_local_enrichment_stop::no_addition;
    uint64_t paid{};bool cancelled{};local::meter gate{budget.remaining(),paid,cancelled,err};
    const bool ready=gate.take(0);
    if(!budget.absorb(paid,report.control_work,cancelled)||!ready)return false;
    completed=true;return true;
  }();
  report.cancelled|=linked.stop_requested();
  const bool publish=done&&completed&&!report.cancelled;
  if(!publish){report.admitted=report.new_contexts=0;
    outcome=report.cancelled?rs_local_enrichment_stop::cancelled:
      (err.code==errc::resource_limit?rs_local_enrichment_stop::work_limit:rs_local_enrichment_stop::invalid);
    if(err.code==errc::none)fail(err,report.cancelled?errc::unsupported:errc::invalid_graph,0,
      report.cancelled?"ordinary enrichment cancelled before publication":"ordinary enrichment failed before publication");}
  // This reserved noncancellable terminal charge retains the exact paid prefix
  // even on failure. All arithmetic is checked before the no-fail publication.
  auto summary=old;summary.bound=true;summary.policy=policy;
  summary.last_port=publish&&report.admitted?result_port:port;summary.input_revision=expected.revision;
  summary.result_revision=publish&&report.admitted?staged.revision:s.model.revision;summary.stop=outcome;
  if(!s.cursor.absorb(local::work_role::acquisition,terminal_cells,err))return false;
  report.control_work+=terminal_cells;report.work=s.cursor.acquisition.spent-entry;
  const bool counted=add(summary.attempts,1,err)&&add(publish?summary.finished:summary.failures,1,err)&&
    add(summary.work,report.work,err)&&add(summary.ordinary_objectives,ordinary_objectives,err)&&
    add(summary.ordinary_cells,cells(report.ordinary,use_fast),err)&&add(summary.context_objectives,report.context_objectives,err)&&
    add(summary.captured,report.captured,err)&&add(summary.admitted,report.admitted,err)&&add(summary.new_contexts,report.new_contexts,err);
  if(!counted)return false;
  if(publish&&report.admitted){
    uint64_t ports{},contexts{};
    if(!checked_add(s.progress.retired_ports,retired_ports,ports)||
       !checked_add(s.progress.retired_contexts,retired_contexts,contexts))
      return fail(err,errc::overflow,0,"ordinary retired-definition counters overflow");
    rs_local_domain_access::exchange_values(s.model,staged);
    control::exchange(s.language,compiled);
    s.progress.retired_ports=ports;s.progress.retired_contexts=contexts;
    // The old warm bridge binds exact PLAN parents/ordinals. Its observations
    // may be rebuilt later, but no numerical preparation crosses this change.
    if(retired_ports)rs_local_ordinary_detail::destroy(s.ordinary);
  }
  s.refinement.enrichment=summary;s.budgets.controller->note_copy(sizeof(summary));
  // Retire the displaced/private model and compiled prefix before observing
  // post-call owner CURRENT. Teardown has no allocation or cancellation gate.
  compiled.reset();auto& staged_memory=staged.memory;
  staged.~values();::new(static_cast<void*>(&staged)) local::values{staged_memory};
  report.finished=publish;report.published=publish&&report.admitted;
  if(warm&&!publish)rs_local_ordinary_detail::destroy(s.ordinary);
  if(warm&&s.ordinary){report.preparation_ready=true;report.prepared_contexts=s.ordinary->bridge.prepared_contexts();
    // Diagnostic occupancy cannot retroactively fail an already published
    // language transaction. Provider accounting retains its own exact limits.
    s.ordinary->observe();report.preparation_current_bytes=s.ordinary->current;report.preparation_peak_bytes=s.ordinary->peak;
    report.preparation_copy_bytes=s.ordinary->copies;}
  expose();
  return publish;
}
} // namespace ogi_phylo
