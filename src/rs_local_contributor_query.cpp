#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
using access=rs_conditional_chart_detail::configuration_access;
uint64_t minimum(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
bool add(uint64_t& n,uint64_t value,error& err) noexcept {
  return checked_add(n,value,n)||fail(err,errc::overflow,0,"local query accounting overflows");
}
void clear_fold(rs_fold& value) noexcept {value.~rs_fold();::new(static_cast<void*>(&value)) rs_fold{};}
void release_values(local::values& value) noexcept {
  auto& memory=value.memory;value.~values();::new(static_cast<void*>(&value)) local::values{memory};
}
bool same_kernel(const rs_context_limits& a,const rs_context_limits& b) noexcept {
  return a.work.max_work==b.work.max_work&&a.max_classes==b.max_classes&&a.tile_classes==b.tile_classes;
}
bool same_family(const rs_part_family_limits& a,const rs_part_family_limits& b) noexcept {
  return same_kernel(a.kernel,b.kernel)&&a.max_sources==b.max_sources&&a.max_options==b.max_options&&a.max_derivations==b.max_derivations;
}
bool same_policy(const rs_chart_session_limits& a,const rs_chart_session_limits& b) noexcept {
  return same_family(a.family,b.family)&&a.max_prefixes==b.max_prefixes&&a.max_extra_witnesses==b.max_extra_witnesses;
}
bool valid_policy(const rs_chart_session_limits& p,error& err) noexcept {
  const auto& f=p.family;
  return (f.kernel.work.max_work&&f.kernel.max_classes&&f.kernel.tile_classes&&f.kernel.tile_classes<=64&&
    f.max_sources&&f.max_sources<=64&&f.max_options&&f.max_options<=64&&
    f.max_derivations&&f.max_derivations<=100000)||
    fail(err,errc::invalid_graph,0,"local query needs explicit bounded search limits");
}
void narrow(rs_chart_session_limits& a,const rs_chart_session_limits& b) noexcept {
  auto& x=a.family;const auto& y=b.family;
  x.kernel.work.max_work=minimum(x.kernel.work.max_work,y.kernel.work.max_work);
  x.kernel.max_classes=minimum(x.kernel.max_classes,y.kernel.max_classes);
  x.kernel.tile_classes=minimum(x.kernel.tile_classes,y.kernel.tile_classes);
  x.max_sources=minimum(x.max_sources,y.max_sources);x.max_options=minimum(x.max_options,y.max_options);
  x.max_derivations=minimum(x.max_derivations,y.max_derivations);
  a.max_prefixes=minimum(a.max_prefixes,b.max_prefixes);a.max_extra_witnesses=minimum(a.max_extra_witnesses,b.max_extra_witnesses);
}
struct copy_observation {
  memory_budget* roles[8];uint64_t before[8]{};
  explicit copy_observation(rs_local_domain_budgets b) noexcept
    :roles{b.controller,b.domain,b.observations,b.context,b.local_owner,b.scratch,b.primary,b.alternate}{
    for(unsigned i=0;i<8;++i)before[i]=roles[i]->tracked_copy_bytes();
  }
  bool total(uint64_t extra,uint64_t& result,error& err) const noexcept {
    result=extra;
    for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
      if(now<before[i]||!add(result,now-before[i],err))return err.code!=errc::none?false:
        fail(err,errc::overflow,i,"local query copy observation wrapped");}
    return true;
  }
};
rs_local_query_budget_metrics observe(const memory_budget& b) noexcept {
  return {b.limit(),b.current(),b.peak(),b.scratch_peak(),b.allocation_count(),b.tracked_copy_bytes()};
}
bool retained_budget_stop(const rs_conditional_chart_session_metrics& p,const error& problem) noexcept {
  const auto& r=p.search;
  return problem.code==errc::resource_limit&&p.phase==rs_chart_session_phase::stopped&&
    r.status==rs_status::incomplete&&r.outcome==rs_scaffold_outcome::retained_incomplete&&
    r.stop==rs_chart_optimize_stop::resource_limit&&r.stop_error.code==errc::resource_limit&&
    !r.cancelled&&!r.completed&&!r.optimal&&r.witness_verified&&
    r.verification.prepared&&r.verification.completed&&r.verification.status==rs_status::complete&&
    r.upper_bound==r.verification.score&&r.verification.ua_score<=r.upper_bound&&
    r.lower_bound_available&&r.lower_bound<=r.upper_bound;
}
// Prove the complete current identity structurally, under the enclosing frozen
// model/carrier pins. Zero coordinates alone do not authorize the shortcut:
// expand outside/root references and compare every binary/leaf record with the
// actual fixed carrier. Scores, hashes and caller assertions are not inputs.
bool current_identity_word(const local::values& model,const rs_fold& carrier,
    const rs_conditional_chart_choice* selected,size_t count,memory_budget& scratch,
    rs_context_limits limits,local::metrics& report,bool& same,error& err) noexcept {
  report={};same=false;local::meter work{limits,report.work,report.cancelled,err};
  const auto different=[&]() noexcept {if(!work.take(0))return false;report.completed=true;return true;};
  for(size_t i=0;i<count;++i){
    if(!work.take())return false;
    const auto& choice=selected[i];
    if(choice.port>=model.ports.size()||(i&&selected[i-1].port>=choice.port)||
       choice.partition||choice.left||choice.right)return different();
  }
  if(!carrier.usable()||!model.outside.size()||carrier.node_count()>__SIZE_MAX__)
    return different();
  struct frame {
    const rs_conditional_annotation* nodes{};uint64_t count{},node{},fixed{},port{local::none};
  };
  buffer<frame> pending{scratch,true};
  buffer<uint8_t> ports{scratch,true},fixed{scratch,true};
  if(!ports.resize(model.ports.size(),err)||!fixed.resize(size_t(carrier.node_count()),err))return false;
  for(auto& value:ports){if(!work.take())return false;value=0;scratch.note_copy(1);}
  for(auto& value:fixed){if(!work.take())return false;value=0;scratch.note_copy(1);}
  const auto push=[&](frame next) noexcept {
    if(!work.take()||!pending.push(next,err))return false;
    scratch.note_copy(sizeof(next));return true;
  };
  const auto context=[&](local::range nodes,uint64_t id) noexcept {
    if(!local::valid_range(nodes,model.nodes.size())||!nodes.count)
      return fail(err,errc::invalid_graph,id,"identity completion context extent is invalid");
    return push({model.nodes.data()+size_t(nodes.first),nodes.count,nodes.count-1,id});
  };
  uint64_t reached{},visited{};
  const auto children=[&](uint64_t id,uint64_t (&out)[2],bool& matches) noexcept {
    matches=false;
    if(!work.take(6))return false;
    const auto* node=carrier.node(id);
    if(!node||node->logical_leaf!=local::none||node->partition_count!=1)return true;
    const auto* partition=carrier.partition(node->partitions_begin);
    if(!partition||partition->slot_count!=2||partition->slots_begin>carrier.slot_count()||
       carrier.slot_count()-partition->slots_begin<2)return true;
    for(unsigned side=0;side<2;++side){
      const auto* slot=carrier.slot(partition->slots_begin+side);
      if(!slot||slot->alternative_count!=1)return true;
      out[side]=carrier.alternative(slot->alternatives_begin);
      if(out[side]>=id)return true;
    }
    matches=true;return true;
  };
  const auto mark=[&](uint64_t id,bool& matches) noexcept {
    matches=id<fixed.size()&&!fixed[size_t(id)];
    if(!work.take())return false;
    if(matches){fixed[size_t(id)]=1;++visited;scratch.note_copy(1);}
    return true;
  };
  if(!push({model.outside.data(),model.outside.size(),model.outside.size()-1,carrier.root()}))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto next=pending[pending.size()-1];pending.pop();
    if(next.port!=local::none){
      const auto p=next.port;
      if(p>=model.ports.size()||ports[size_t(p)])return different();
      size_t first{},end=count;
      while(first<end){if(!work.take())return false;const auto middle=first+(end-first)/2;
        if(selected[middle].port<p)first=middle+1;else end=middle;}
      if(first==count||selected[first].port!=p)return different();
      ports[size_t(p)]=1;++reached;scratch.note_copy(1);
      const auto& port=model.ports[size_t(p)];
      if(!local::valid_range(port.partitions,model.partitions.size())||!port.partitions.count)
        return fail(err,errc::invalid_graph,p,"identity completion port partition is invalid");
      const auto& part=model.partitions[size_t(port.partitions.first)];
      uint64_t child[2]{};bool matches{};
      if(!children(next.fixed,child,matches))return false;
      if(!matches)return different();
      if(!mark(next.fixed,matches))return false;
      if(!matches)return different();
      for(unsigned side=2;side-- >0;){
        if(!local::valid_range(part.contexts[side],model.contexts.size())||!part.contexts[side].count)
          return fail(err,errc::invalid_graph,p,"identity completion port context is invalid");
        if(!context(model.contexts[size_t(part.contexts[side].first)].nodes,child[side]))return false;
      }
      continue;
    }
    if(!next.nodes||next.node>=next.count)
      return fail(err,errc::invalid_graph,next.node,"identity completion annotation is invalid");
    const auto& node=next.nodes[size_t(next.node)];
    if(node.kind==rs_conditional_annotation_kind::selected_reference){
      if(!push({nullptr,0,0,next.fixed,node.value}))return false;
    }else if(node.kind==rs_conditional_annotation_kind::logical_leaf){
      const auto* actual=carrier.node(next.fixed);bool matches{};
      if(!actual||actual->logical_leaf!=node.value||node.value>=model.leaves)return different();
      if(!mark(next.fixed,matches))return false;
      if(!matches)return different();
    }else if(node.kind==rs_conditional_annotation_kind::binary){
      if(node.left>=next.node||node.right>=next.node||node.left==node.right)
        return fail(err,errc::invalid_graph,next.node,"identity completion annotation dependency is invalid");
      uint64_t child[2]{};bool matches{};
      if(!children(next.fixed,child,matches))return false;
      if(!matches)return different();
      if(!mark(next.fixed,matches))return false;
      if(!matches)return different();
      if(!push({next.nodes,next.count,node.right,child[1]})||
         !push({next.nodes,next.count,node.left,child[0]}))return false;
    }else return fail(err,errc::invalid_graph,next.node,"identity completion annotation kind is invalid");
  }
  if(reached!=count||visited!=carrier.node_count())return different();
  for(size_t p=0;p<model.ports.size();++p){
    if(!work.take())return false;
    if(model.ports[p].role==rs_conditional_port_role::mandatory&&!ports[p])return different();
  }
  if(!work.take(0))return false;
  report.completed=same=true;return true;
}
}

bool rs_local_domain::query_basis(rs_local_query_basis& out,error& err) const noexcept {
  out={};
  if(!data_)return fail(err,errc::invalid_graph,0,"local query owner is unavailable");
  if(!generation_)return fail(err,errc::resource_limit,0,"local query owner generation is exhausted");
  out={this,generation_,data_->model.revision};return true;
}
bool rs_local_domain::inspect_query(rs_local_query_summary& out,error& err) const noexcept {
  out={};if(!data_)return fail(err,errc::invalid_graph,0,"local query owner is unavailable");
  out=data_->queries.summary;return true;
}

rs_scaffold_outcome rs_local_domain::query_and_adopt(rs_local_query_basis expected,rs_chart_session_limits requested,
    rs_local_query_metrics& report,error& err,ogi::stop_token cancellation) noexcept {
  return query_selected_word(expected,requested,nullptr,0,__UINT64_MAX__,__UINT64_MAX__,report,err,cancellation);
}
rs_scaffold_outcome rs_local_domain::query_selected_word(rs_local_query_basis expected,rs_chart_session_limits requested,
    const rs_conditional_chart_choice* selected_word,size_t selected_count,uint64_t selected_total,uint64_t selected_ua,
    rs_local_query_metrics& report,error& err,ogi::stop_token cancellation) noexcept {
  report={};err={};
  if(!data_||!generation_){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"local query needs a ready owner");
    return rs_scaffold_outcome::unavailable;
  }
  auto& s=*data_;
  if(s.prepared){fail(err,errc::invalid_graph,0,"local query requires closing the open prepared session");return rs_scaffold_outcome::unavailable;}
  const auto expose=[&]() noexcept {rs_local_domain_access::refresh(s);report.domain=s.progress;
    report.summary=s.queries.summary;report.retained=s.verification.completed;};
  expose();
  if(expected.owner!=this||expected.generation!=generation_||!expected.revision||expected.revision!=s.model.revision){
    report.stale=true;fail(err,errc::invalid_graph,expected.revision,"local query basis is foreign or stale");
    return rs_scaffold_outcome::unavailable;
  }
  rs_local_enrichment_metrics retired_preparation{};
  if(!discard_ordinary_enrichment(retired_preparation,err))return rs_scaffold_outcome::unavailable;
  const bool supplied=selected_total!=__UINT64_MAX__;
  if(supplied&&((selected_count&&!selected_word)||selected_count>s.model.ports.size()||selected_ua>selected_total)){
    fail(err,errc::invalid_graph,selected_count,"local selected-word transaction has invalid coordinates");
    return rs_scaffold_outcome::unavailable;
  }
  if(!s.carrier().usable()||!s.verification.completed||!valid_policy(requested,err))return rs_scaffold_outcome::unavailable;
  if(s.budgets.context->current()||s.budgets.local_owner->current()){
    fail(err,errc::invalid_graph,0,"local query needs exclusive empty CONTEXT and LOCAL_OWNER roles");
    return rs_scaffold_outcome::unavailable;
  }
  const auto target=1-s.active;auto* canonical=target?s.budgets.alternate:s.budgets.primary;
  if(access::uses_budget(s.language,canonical)||access::uses_budget(s.language,s.budgets.local_owner)||
     access::uses_budget(s.language,s.budgets.scratch)){
    fail(err,errc::invalid_graph,0,"local query private role aliases its immutable source");
    return rs_scaffold_outcome::unavailable;
  }
  auto policy=requested;policy.family.kernel.cancellation={};
  rs_chart_session_limits held=policy;held.family=s.model.limits;narrow(policy,held);
  policy.family.kernel.work.max_work=minimum(policy.family.kernel.work.max_work,s.cursor.policy.search.local.kernel.work.max_work);
  policy.family.kernel.work.max_work=minimum(policy.family.kernel.work.max_work,s.cursor.acquisition.limit);
  policy.family.kernel.max_classes=minimum(policy.family.kernel.max_classes,s.cursor.policy.search.local.kernel.max_classes);
  policy.family.kernel.tile_classes=minimum(policy.family.kernel.tile_classes,s.cursor.policy.search.local.kernel.tile_classes);
  if(s.queries.bound)narrow(policy,s.queries.policy);
  if(!valid_policy(policy,err))return rs_scaffold_outcome::unavailable;
  if(policy.family.kernel.max_classes<s.model.classes){
    fail(err,errc::resource_limit,0,"local query pattern ceiling does not cover its language");
    return rs_scaffold_outcome::unavailable;
  }
  constexpr uint64_t terminal=local::query_summary_cells;
  const auto entry=s.cursor.acquisition.spent;
  const auto operation=minimum(policy.family.kernel.work.max_work,s.cursor.remaining(local::work_role::acquisition,policy.family.kernel.work.max_work));
  if(operation<=terminal||s.queries.summary.attempts==__UINT64_MAX__||s.queries.summary.finished==__UINT64_MAX__||
     s.queries.summary.failures==__UINT64_MAX__||s.queries.summary.adoptions==__UINT64_MAX__){
    fail(err,errc::resource_limit,entry,"local query cannot admit terminal accounting");return rs_scaffold_outcome::unavailable;
  }
  copy_observation copies{s.budgets};
  ogi::stop_source linked_stop{};const auto stop=[&]() noexcept {(void)linked_stop.request_stop();};
  ogi::stop_callback explicit_stop{cancellation,stop},policy_stop{requested.family.kernel.cancellation,stop};
  cancellation=linked_stop.get_token();
  s.queries.bound=true;s.queries.policy=policy;s.budgets.controller->note_copy(sizeof(policy));
  report.attempted=true;
  const auto remaining=[&](uint64_t reserve) noexcept {
    auto limits=policy.family.kernel;limits.cancellation=cancellation;
    const auto spent=s.cursor.acquisition.spent-entry;
    const auto left=spent<=operation?operation-spent:0;
    limits.work.max_work=reserve<=left?left-reserve:0;return limits;
  };
  const auto absorb=[&](uint64_t amount,uint64_t& phase) noexcept {
    const auto spent=s.cursor.acquisition.spent-entry;
    if(spent>operation||amount>operation-spent)return fail(err,errc::overflow,spent,"local query sub-operation exceeded admitted WORK");
    return s.cursor.absorb(local::work_role::acquisition,amount,err)&&add(phase,amount,err);
  };
  const auto take=[&](uint64_t amount=1,uint64_t reserve=local::query_summary_cells) noexcept {
    uint64_t charged{};bool stopped{};auto limits=remaining(reserve);local::meter meter{limits,charged,stopped,err};
    const bool ok=meter.take(amount);report.cancelled|=stopped;return absorb(charged,report.control_work)&&ok;
  };
  const auto score=[&](const rs_fold& source,rs_score_metrics& out,uint64_t reserve) noexcept {
    const bool ok=source.score({remaining(reserve).work.max_work},out,err,s.budgets.scratch);
    report.cancelled|=cancellation.stop_requested();return absorb(out.work,report.verification_work)&&ok&&take(0,reserve);
  };
  const auto nested=[&](const local::metrics& cost,uint64_t& phase) noexcept {
    report.cancelled|=cost.cancelled;return absorb(cost.work,phase);
  };
  rs_conditional_chart_builder frozen,candidate;
  rs_conditional_chart_detail::builder_view basis{};
  rs_part_family_limits model_policy{};rs_context_limits acquisition_kernel{};rs_chart_session_limits query_policy{};
  uint64_t locus_count{},next_rng{};
  rs_fold carrier_pin;
  local::values identity{*s.budgets.domain},rebased{*s.budgets.domain};
  buffer<rs_conditional_chart_choice> word{*s.budgets.controller,true};
  bool adopt{},identity_current{};uint64_t backings=s.progress.whole_backings;
  uint64_t after_retired_ports=s.progress.retired_ports,after_retired_contexts=s.progress.retired_contexts;
  const auto current=[&]() noexcept {
    rs_conditional_chart_detail::builder_view now{};
    if(!access::view(s.language,now,err))return false;
    return (expected.generation==generation_&&s.model.revision==expected.revision&&now.model==basis.model&&
      s.carrier().shares_backing(carrier_pin)&&(&s.carrier().observations()==&carrier_pin.observations())&&
      same_family(s.model.limits,model_policy)&&same_kernel(s.cursor.policy.search.local.kernel,acquisition_kernel)&&
      s.queries.bound&&same_policy(s.queries.policy,query_policy)&&s.cursor.rows.size()==locus_count&&s.cursor.next_rng==next_rng)||
      fail(err,errc::invalid_graph,0,"local query current frontier changed");
  };
  bool done=[&]() noexcept {
    if(!take(1)||!access::view(s.language,basis,err)||!access::fork(s.language,frozen,err)||
       !carrier_pin.share_from(s.carrier(),err))return false;
    s.budgets.controller->note_copy(sizeof(rs_fold*));
    if(!take(3))return false;
    model_policy=s.model.limits;acquisition_kernel=s.cursor.policy.search.local.kernel;query_policy=s.queries.policy;
    locus_count=s.cursor.rows.size();next_rng=s.cursor.next_rng;
    s.budgets.controller->note_copy(sizeof(model_policy)+sizeof(acquisition_kernel)+sizeof(query_policy)+2*sizeof(uint64_t));
    if(supplied){
      local::metrics proof{};bool same{};
      const bool checked=current_identity_word(s.model,carrier_pin,selected_word,selected_count,
        *s.budgets.scratch,remaining(terminal),proof,same,err);
      if(!nested(proof,report.identity_work)||!checked)return false;
      identity_current=same;
    }
    uint64_t two_scores{},three_scores{},reserve{},incumbent_reserve{};
    if(!s.verification.work||!checked_mul(s.verification.work,2,two_scores)||
       !checked_mul(s.verification.work,3,three_scores)||
       !checked_add(identity_current?s.verification.work:three_scores,terminal,reserve)||
       !checked_add(reserve,s.model.ports.size(),reserve))
      return fail(err,errc::overflow,0,"local query whole-score reservation overflows");
    if(!score(carrier_pin,report.source,reserve))return false;
    if(report.source.score!=s.verification.score||report.source.ua_score!=s.verification.ua_score)
      return fail(err,errc::invalid_graph,0,"local query fresh current TOTAL/UA differs");
    bool searched{};
    if(supplied){
      if(selected_total>report.source.score||!word.resize(selected_count,err))
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"selected coherent word worsens the carrier");
      for(size_t i=0;i<selected_count;++i){if(!take(1,reserve))return false;
        word[i]=selected_word[i];s.budgets.controller->note_copy(sizeof(word[i]));}
      if(identity_current){
        if(selected_total!=report.source.score||selected_ua!=report.source.ua_score)
          return fail(err,errc::invalid_graph,0,"structural current identity has inconsistent TOTAL/UA");
        auto& result=report.search.search;
        result.upper_bound=report.source.score;result.witness_verified=true;result.returned_identity=true;
        result.verification=report.source;
        result.status=rs_status::incomplete;result.outcome=rs_scaffold_outcome::retained_incomplete;
        result.stop=rs_chart_optimize_stop::prefix_limit;
        report.search.phase=rs_chart_session_phase::stopped;report.search.version=expected.revision;
      }else{
        // Nonidentity words retain independent whole materialization before
        // the unchanged strict-adoption tail. A tied score is not identity.
        memory_budget secondary{minimum(s.budgets.context->limit(),minimum(s.budgets.primary->limit(),s.budgets.alternate->limit()))};
        {
        rs_fold temporary;auto output=s.output;output.memory=&secondary;
        rs_conditional_chart_query_metrics displayed{};
        const bool shown=frozen.display(word.data(),word.size(),temporary,output,*s.budgets.scratch,
          remaining(reserve),displayed,err);
        report.cancelled|=displayed.cancelled;
        if(!absorb(displayed.work,report.search_work)||!shown)return false;
        if(!displayed.verified||displayed.total!=selected_total||displayed.ua!=selected_ua)
          return fail(err,errc::invalid_graph,0,"selected coherent word independent TOTAL/UA differs");
        auto& result=report.search.search;
        result.upper_bound=displayed.total;result.witness_verified=true;
        result.returned_identity=displayed.total==report.source.score;
        if(result.returned_identity&&displayed.ua!=report.source.ua_score)
          return fail(err,errc::invalid_graph,0,"selected coherent identity changed UA");
        const auto& observed=temporary.observations();auto& verified=result.verification;
        verified.status=rs_status::complete;verified.nodes=temporary.node_count();verified.edges=temporary.alternative_count();
        verified.physical_leaves=observed.physical_leaf_count();verified.logical_leaves=observed.leaf_count();
        verified.payloads=observed.payload_count();verified.sites=observed.site_count();verified.classes=observed.class_count();
        verified.work=displayed.verification_work;verified.score=displayed.total;verified.ua_score=displayed.ua;
        verified.prepared=verified.completed=true;
        result.status=rs_status::incomplete;result.outcome=rs_scaffold_outcome::retained_incomplete;
        result.stop=rs_chart_optimize_stop::prefix_limit;
        report.search.phase=rs_chart_session_phase::stopped;report.search.version=expected.revision;
        report.search.work=displayed.work;
        }
        report.secondary=observe(secondary);
        if(secondary.current())return fail(err,errc::invalid_graph,0,"selected-word temporary provider did not drain");
      }
      const auto gates=identity_current?s.verification.work:
        selected_total<report.source.score?three_scores:two_scores;
      if(!checked_add(gates,terminal,incumbent_reserve))return fail(err,errc::overflow,0,"selected-word adoption reserve overflows");
      searched=true;
    }else{
      // This provider substitutes only the exclusive empty CONTEXT funding
      // slot. No fold or borrowed session view may outlive this scope.
      memory_budget secondary{minimum(s.budgets.context->limit(),minimum(s.budgets.primary->limit(),s.budgets.alternate->limit()))};
      {
        rs_conditional_chart_session session;
        auto output=s.output;output.memory=canonical;
        auto limits=policy;limits.family.kernel=remaining(reserve);
        rs_conditional_chart_search_metrics begun{};
        const bool ready=access::begin_search(frozen,session,output,secondary,*s.budgets.local_owner,*s.budgets.scratch,limits,begun,err,true);
        report.search=begun.session;
        searched=absorb(begun.session.work,report.search_work)&&ready;
        if(searched&&!report.search.search.completed&&policy.max_prefixes){
          if(report.search.phase==rs_chart_session_phase::paused){
            const auto before=report.search.work;
            const bool advanced=session.advance(policy.max_prefixes,report.search,err,cancellation);
            if(report.search.work<before){fail(err,errc::overflow,0,"local query search WORK moved backwards");searched=false;}
            else{
              // A false advance may still expose the engine's recorded retained
              // resource stop. Debit its complete actual prefix before deciding
              // whether that specific incumbent can finish the owner transaction.
              const bool charged=absorb(report.search.work-before,report.search_work);
              searched=charged&&(advanced||retained_budget_stop(report.search,err));
            }
          }else{
            // Begin may retain a verified seed after a resource stop in setup.
            // It has already charged its actual prefix and is not advanceable.
            // Keep the same complete-LB/incumbent gate as a stopped advance;
            // otherwise expose the original setup cause, never a phase error.
            const auto problem=report.search.search.stop_error;
            searched=retained_budget_stop(report.search,problem);
            if(!searched){
              if(problem.code!=errc::none)err=problem;
              else fail(err,errc::invalid_graph,0,"local query incomplete begin has no paused cursor or retained stop");
            }
          }
        }
        report.cancelled|=report.search.search.cancelled||cancellation.stop_requested();
        if(searched&&(!report.search.search.witness_verified||report.search.search.outcome==rs_scaffold_outcome::unavailable))
          searched=fail(err,errc::invalid_graph,0,"local query has no verified incumbent");
        if(searched&&!report.cancelled){
          rs_conditional_chart_detail::session_view view{};
          searched=access::view(session,view,err);
          if(searched&&(view.builder.model!=basis.model||view.progress.version!=expected.revision||
              view.progress.work!=report.search.work||!view.builder.ordered||!view.builder.source_count||
              !view.builder.ordered[0]||!view.builder.ordered[0]->shares_backing(carrier_pin)||
              !view.witness||!view.witness->usable()||view.incumbent_count>s.model.ports.size()||
              report.search.work>limits.family.kernel.work.max_work))
            searched=fail(err,errc::invalid_graph,0,"local query incumbent scope differs");
          if(searched){
            const auto& result=report.search.search;
            if(result.upper_bound!=result.verification.score||result.verification.ua_score>result.upper_bound||
               result.upper_bound>report.source.score||
               result.returned_identity!=(result.upper_bound==report.source.score)||
               (result.returned_identity&&result.verification.ua_score!=report.source.ua_score))
              searched=fail(err,errc::invalid_graph,0,"local query incumbent objective is inconsistent");
            // Identity needs the round/final gates, not canonical re-display.
            // The initial reservation also kept one visit per possible active
            // word entry; spend only entries actually copied below.
            const auto gates=result.upper_bound<report.source.score?three_scores:two_scores;
            if(!checked_add(gates,terminal,incumbent_reserve))
              searched=fail(err,errc::overflow,0,"local query incumbent reservation overflows");
          }
          if(searched){
            if(!word.resize(view.incumbent_count,err))searched=false;
            for(size_t i=0;searched&&i<view.incumbent_count;++i){
              if(!take(1,incumbent_reserve)){searched=false;break;}
              const auto& choice=view.incumbent[i];
              if(report.search.search.returned_identity&&(choice.partition||choice.left||choice.right)){
                searched=fail(err,errc::invalid_graph,i,"local query identity word differs from current identity");break;
              }
              word[i]=choice;s.budgets.controller->note_copy(sizeof(word[i]));
            }
          }
          view={};
        }
        session.reset();
      }
      report.secondary=observe(secondary);
      if(secondary.current())searched=fail(err,errc::invalid_graph,0,"local query secondary provider did not drain");
    }
    if(!searched)return false;
    if(report.cancelled)return fail(err,errc::resource_limit,0,"local query cancelled before adoption");
    err={};
    if(!current()||!take(0,incumbent_reserve))return false;
    const auto& search=report.search.search;
    if(search.upper_bound!=search.verification.score||search.verification.ua_score>search.upper_bound)
      return fail(err,errc::invalid_graph,0,"local query incumbent objective is inconsistent");
    adopt=search.upper_bound<report.source.score;
    if(search.upper_bound>report.source.score)
      return fail(err,errc::invalid_graph,0,"local query lost its verified identity incumbent");
    const auto two=two_scores;
    if(adopt){
      auto output=s.output;output.memory=canonical;
      rs_conditional_chart_query_metrics displayed{};
      const bool shown=frozen.display(word.data(),word.size(),s.carriers[target],output,*s.budgets.scratch,
        remaining(two+terminal),displayed,err);
      report.cancelled|=displayed.cancelled;
      if(!absorb(displayed.work,report.transfer_work)||!shown)return false;
      const auto& whole=s.carriers[target];const auto& observed=whole.observations();
      report.winner.status=rs_status::complete;
      report.winner.resolution=whole.metrics().normalization==rs_normalization::lexical_left_comb?
        rs_resolution::canonical_left_comb:rs_resolution::fixed_binary;
      report.winner.nodes=whole.node_count();report.winner.edges=whole.alternative_count();
      report.winner.physical_leaves=observed.physical_leaf_count();report.winner.logical_leaves=observed.leaf_count();
      report.winner.payloads=observed.payload_count();report.winner.sites=observed.site_count();report.winner.classes=observed.class_count();
      report.winner.observation_entries=whole.metrics().observations.observation_entries;
      report.winner.work=displayed.verification_work;report.winner.score=displayed.total;report.winner.ua_score=displayed.ua;
      report.winner.prepared=report.winner.completed=displayed.verified;
      if(!displayed.verified||displayed.total!=search.upper_bound||displayed.ua!=search.verification.ua_score)
        return fail(err,errc::invalid_graph,0,"local query canonical winner TOTAL/UA differs");
      local::metrics extracted{};
      const bool projected=local::identity_from_carrier(s.model,s.carriers[target],identity,*s.budgets.scratch,
        remaining(two+terminal),extracted,err);
      if(!nested(extracted,report.identity_work)||!projected)return false;
      if(supplied){
        // The rich route promises to retain its entire old language. Legacy
        // query adoption may retire absent optional definitions; that policy
        // is deliberately unavailable for a rich supplied-word transaction.
        if(identity.ports.size()!=s.model.ports.size())
          return fail(err,errc::unsupported,0,"rich adoption would remove an old optional PLAN definition");
        for(size_t p=0;p<s.model.ports.size();++p){
          ogi::span<const uint64_t> before{},after{};
          if(!local::member_view(s.model,s.model.ports[p].members,before,err)||
             !local::member_view(identity,identity.ports[p].members,after,err))return false;
          if(before.size()!=after.size())
            return fail(err,errc::unsupported,p,"rich adoption would change an old exact PLAN member set");
          for(size_t i=0;i<before.size();++i){
            if(!take(1,two+terminal))return false;
            if(before[i]!=after[i])
              return fail(err,errc::unsupported,p,"rich adoption would change an old exact PLAN member set");
          }
        }
      }
      local::metrics rebased_cost{};
      const bool changed=local::rebase(s.model,identity,rebased,*s.budgets.scratch,remaining(two+terminal),rebased_cost,
        report.retired_ports,report.retired_contexts,err);
      if(!nested(rebased_cost,report.rebase_work)||!changed)return false;
      if(supplied&&(report.retired_ports||report.retired_contexts))
        return fail(err,errc::unsupported,0,"rich adoption would retire old PLAN definitions or contexts");
      if(!checked_add(s.progress.retired_ports,report.retired_ports,after_retired_ports)||
         !checked_add(s.progress.retired_contexts,report.retired_contexts,after_retired_contexts))
        return fail(err,errc::overflow,0,"local query retirement aggregate overflows");
      local::metrics bound{};
      const bool compatible=local::validate_epoch_model(rebased,s.cursor,remaining(two+terminal),bound,err);
      if(!nested(bound,report.rebase_work)||!compatible)return false;
      rs_conditional_chart_update_metrics compiled{};
      const bool built=access::initialize_local(candidate,s.carriers[target],rebased,*s.budgets.domain,*s.budgets.scratch,
        remaining(two+terminal),compiled,err,&frozen);
      report.cancelled|=compiled.update.cancelled;
      if(!absorb(compiled.update.work,report.compile_work)||!built)return false;
    }
    const auto& selected=adopt?s.carriers[target]:s.carrier();
    const auto expected_total=adopt?search.upper_bound:report.source.score;
    const auto expected_ua=adopt?search.verification.ua_score:report.source.ua_score;
    // The exact current-identity branch already has a fresh source check and
    // still requires the fresh final check below. No round check is invented.
    if(!identity_current&&(!score(selected,report.round,s.verification.work+terminal)||
       report.round.score!=expected_total||report.round.ua_score!=expected_ua))
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local query round fresh whole check differs");
    const rs_fold* roots[]{&selected};buffer<local::backing_record> owners{*s.budgets.scratch,true};
    uint64_t observed{};bool stopped{};
    const bool inventoried=rs_locus_trajectory_detail::access::observe_backings(roots,1,*s.budgets.scratch,owners,
      remaining(s.verification.work+terminal),observed,stopped,err);
    report.cancelled|=stopped;
    if(!absorb(observed,report.inventory_work)||!inventoried)return false;
    backings=0;
    for(const auto& owner:owners){if(!take(1,s.verification.work+terminal))return false;backings+=uint64_t(owner.topology_bearing);}
    if(!score(selected,report.final,terminal)||report.final.score!=expected_total||report.final.ua_score!=expected_ua)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local query final fresh whole check differs");
    return current()&&take(0,terminal);
  }();
  // This is the final cancellation cut before the nonfallible publication.
  // A later stop belongs to the next operation, not a contradictory saved flag.
  if(cancellation.stop_requested()){
    report.cancelled=true;done=false;fail(err,errc::resource_limit,0,"local query cancelled before publication");
  }
  uint64_t total_copies{};
  if(!copies.total(report.secondary.copy_bytes,total_copies,err)||!add(total_copies,sizeof(rs_local_query_summary),err)||
     total_copies>__UINT64_MAX__-s.progress.copy_bytes){
    done=false;total_copies=0;
    fail(err,errc::overflow,0,"local query final copy observation overflows");
  }
  const auto outcome=done?(report.search.search.completed?rs_scaffold_outcome::complete:rs_scaffold_outcome::retained_incomplete):
    rs_scaffold_outcome::unavailable;
  auto summary=s.queries.summary;auto& last=summary.last;
  ++summary.attempts;if(done)++summary.finished;else ++summary.failures;
  if(done&&adopt)++summary.adoptions;
  uint64_t after{},this_work{},query_work{};
  // Variable work always left these exact 27 terminal cells unspent. Their
  // actual publication is nonfallible; reservation itself was never charged.
  const bool terminal_ok=checked_add(s.cursor.acquisition.spent,terminal,after)&&after<=s.cursor.acquisition.limit&&
    after>=entry&&checked_add(summary.work,after-entry,query_work)&&
    s.cursor.absorb(local::work_role::acquisition,terminal,err);
  if(!terminal_ok){done=false;fail(err,errc::overflow,0,"local query terminal accounting invariant failed");}
  this_work=s.cursor.acquisition.spent-entry;summary.work=query_work;
  last={};last.ordinal=summary.attempts;last.input_revision=expected.revision;
  last.result_revision=done&&adopt?rebased.revision:s.model.revision;last.loci=s.cursor.rows.size();
  last.before_work=entry;last.after_work=s.cursor.acquisition.spent;last.work=this_work;
  last.before_total=s.verification.score;last.before_ua=s.verification.ua_score;
  last.after_total=done?report.final.score:s.verification.score;last.after_ua=done?report.final.ua_score:s.verification.ua_score;
  last.outcome=done?outcome:rs_scaffold_outcome::unavailable;last.cancelled=report.cancelled;
  last.stop=done?report.search.search.stop:last.cancelled?rs_chart_optimize_stop::cancelled:
    err.code==errc::resource_limit?rs_chart_optimize_stop::resource_limit:rs_chart_optimize_stop::invalid;
  if(done){last.verified=true;last.search_completed=report.search.search.completed;last.optimal=report.search.search.optimal;
    last.adopted=adopt;last.candidate_total=report.search.search.upper_bound;last.candidate_ua=report.search.search.verification.ua_score;
    last.rank=report.search.search.selected_derivation;last.rank_available=report.search.search.selected_derivation_available;}
  s.budgets.controller->note_copy(sizeof(summary));
  report.control_work+=terminal;
  if(done&&adopt){access::exchange(s.language,candidate);rs_local_domain_access::exchange_values(s.model,rebased);s.active=target;
    s.progress.retired_ports=after_retired_ports;s.progress.retired_contexts=after_retired_contexts;}
  if(done){s.verification=report.final;s.progress.whole_backings=backings;}
  s.queries.summary=summary;s.progress.copy_bytes+=total_copies;s.progress.published=done&&adopt;
  candidate.reset();frozen.reset();clear_fold(carrier_pin);
  clear_fold(s.carriers[1-s.active]);
  // clear() retains buffer capacity. Destruct/reconstruct these private banks
  // after exchange so the displaced old model and word have really retired.
  release_values(identity);release_values(rebased);
  word=buffer<rs_conditional_chart_choice>{*s.budgets.controller,true};
  // Retirement above only deallocates; no allocation/copy occurs. Observe the
  // actual final counters after every transient owner has drained.
  (void)copies.total(report.secondary.copy_bytes,total_copies,err);
  report.work=this_work;report.copy_bytes=total_copies;report.finished=done;report.adopted=report.published=done&&adopt;
  report.identity_completion=done&&identity_current;
  expose();report.domain.published=report.published;
  return done?outcome:rs_scaffold_outcome::unavailable;
}
} // namespace ogi_phylo
