#include "rs_local_contributor_stage.hpp"
#include "rs_local_contributor_staging.hpp"
#include "rs_local_refinement_search_internal.hpp"
#include "rs_local_endpoint_decode_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_local_experiment_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
bool refinement_word_key(const values& model,uint64_t root,ogi::span<const rs_conditional_chart_choice> word,
    ogi::span<const uint64_t> members,ogi::span<const uint64_t> expected,buffer<uint64_t>* key,
    memory_budget& scratch,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};
  struct action {range span{};uint64_t id{};bool port{};};
  buffer<action> pending{scratch,true};buffer<uint8_t> seen{scratch,true};uint64_t n{},tokens{},position{},choices{};
  if(!work.take()||root>=model.ports.size()||members.empty()||word.empty()||word.size()>model.ports.size()||
     !checked_mul(members.size(),2,n)||!n||!checked_mul(n-1,2,tokens))
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,root,"refinement word dimensions are invalid");
  --n;
  if((!expected.empty()&&expected.size()!=tokens)||(!key&&expected.empty()))
    return fail(err,errc::invalid_graph,0,"refinement expected key dimensions differ");
  uint64_t frames{},port_frames{};if(!checked_add(model.ports.size(),1,port_frames)||!checked_mul(n,2,frames)||
      !checked_add(frames,port_frames,frames)||frames>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"refinement word stack extent overflows");
  if(!pending.reserve(size_t(frames),err)||!seen.reserve(model.ports.size(),err))return false;
  if(key){key->clear();if(!key->reserve(size_t(tokens),err))return false;}
  for(size_t p=0;p<model.ports.size();++p){if(!work.take()||!seen.push(0,err))return false;scratch.note_copy(1);}
  const auto push=[&](action a) noexcept {if(!work.take()||pending.size()>=frames||!pending.push(a,err))return false;
    scratch.note_copy(sizeof(a));return true;};
  const auto emit=[&](uint64_t tag,uint64_t value) noexcept {
    if(!work.take(4)||position>tokens||tokens-position<2)return err.code!=errc::none?false:
      fail(err,errc::invalid_graph,position,"refinement word exceeds complete key");
    // Both fields are GLOBAL canonical logical ranks. Membership is proved by
    // the separately bounded decoder, never searched behind this O(1) compare.
    if(!expected.empty()&&(expected[size_t(position)]!=tag||expected[size_t(position+1)]!=value))
      return fail(err,errc::invalid_graph,position,"refinement current word and endpoint key differ");
    if(key){if(!key->push(tag,err)||!key->push(value,err))return false;
      if(!checked_add(report.copy_bytes,2*sizeof(uint64_t),report.copy_bytes))return fail(err,errc::overflow,position,"refinement key copy counter overflows");}
    position+=2;return true;
  };
  if(!push({{},root,true}))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto next=pending[pending.size()-1];pending.pop();
    if(next.port){
      if(!work.take(8)||next.id>=model.ports.size()||seen[size_t(next.id)]||choices>=word.size())
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,next.id,"refinement word repeats or omits a reached port");
      const auto selected=word[size_t(choices++)];const auto& port=model.ports[size_t(next.id)];
      if(selected.port!=next.id||!valid_range(port.partitions,model.partitions.size())||selected.partition>=port.partitions.count)
        return fail(err,errc::invalid_graph,next.id,"refinement word partition is stale");
      const auto& part=model.partitions[size_t(port.partitions.first+selected.partition)];
      if(!valid_range(part.contexts[0],model.contexts.size())||!valid_range(part.contexts[1],model.contexts.size())||
         selected.left>=part.contexts[0].count||selected.right>=part.contexts[1].count)
        return fail(err,errc::invalid_graph,next.id,"refinement word context is stale");
      seen[size_t(next.id)]=1;scratch.note_copy(1);
      const auto left=model.contexts[size_t(part.contexts[0].first+selected.left)].nodes;
      const auto right=model.contexts[size_t(part.contexts[1].first+selected.right)].nodes;
      if(!left.count||!right.count)return fail(err,errc::invalid_graph,next.id,"refinement word has an empty context");
      if(!emit(1,0)||!push({right,right.count-1,false})||!push({left,left.count-1,false}))return false;
    }else{
      if(!valid_range(next.span,model.nodes.size())||next.id>=next.span.count)
        return fail(err,errc::invalid_graph,next.id,"refinement word annotation is unavailable");
      const auto& node=model.nodes[size_t(next.span.first+next.id)];
      if(node.kind==rs_conditional_annotation_kind::selected_reference){
        if(!work.take(2)||!push({{},node.value,true}))return false;
      }else if(node.kind==rs_conditional_annotation_kind::logical_leaf){if(!emit(0,node.value))return false;}
      else if(node.kind==rs_conditional_annotation_kind::binary){
        if(node.left>=next.span.count||node.right>=next.span.count||node.left==node.right)
          return fail(err,errc::invalid_graph,next.id,"refinement word binary link is invalid");
        if(!emit(1,0)||!push({next.span,node.right,false})||!push({next.span,node.left,false}))return false;
      }else return fail(err,errc::invalid_graph,next.id,"refinement word annotation kind is invalid");
    }
  }
  if(!work.take()||choices!=word.size()||position!=tokens)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,position,"refinement word is not a complete exact key");
  report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;using control=rs_conditional_chart_detail::configuration_access;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
bool add(uint64_t& a,uint64_t b,error& err) noexcept{return checked_add(a,b,a)||fail(err,errc::overflow,0,"refinement counter overflows");}
template<class T> void exchange(buffer<T>& a,buffer<T>& b) noexcept {
  auto old=static_cast<buffer<T>&&>(a);a=static_cast<buffer<T>&&>(b);b=static_cast<buffer<T>&&>(old);
}
void clear_fold(rs_fold& fold) noexcept{fold.~rs_fold();::new(static_cast<void*>(&fold)) rs_fold{};}
bool policy_valid(const rs_local_refinement_limits& p,error& err) noexcept {
  return (p.kernel.work.max_work&&p.kernel.max_classes&&p.kernel.tile_classes&&p.kernel.tile_classes<=64&&
    p.max_neighborhoods&&p.max_neighborhoods<=64&&p.max_spr_escapes<=3&&p.max_trials&&p.max_trials<=12672320&&p.retain&&p.retain<=2)||
    fail(err,errc::invalid_graph,0,"refinement requires explicit bounded limits");
}
void narrow(rs_local_refinement_limits& a,const rs_local_refinement_limits& b) noexcept {
  a.kernel.work.max_work=minimum(a.kernel.work.max_work,b.kernel.work.max_work);
  a.kernel.max_classes=minimum(a.kernel.max_classes,b.kernel.max_classes);a.kernel.tile_classes=minimum(a.kernel.tile_classes,b.kernel.tile_classes);
  a.max_neighborhoods=minimum(a.max_neighborhoods,b.max_neighborhoods);a.max_spr_escapes=minimum(a.max_spr_escapes,b.max_spr_escapes);
  a.max_trials=minimum(a.max_trials,b.max_trials);a.retain=minimum(a.retain,b.retain);
}
}
bool rs_local_domain::inspect_refinement(rs_local_refinement_summary& out,error& err) const noexcept {
  out={};if(!data_)return fail(err,errc::invalid_graph,0,"refinement owner is unavailable");out=data_->refinement.summary;return true;
}
rs_local_refinement_outcome rs_local_domain::refine_part(rs_local_query_basis expected,uint64_t root,
    rs_local_refinement_seed requested_seed,rs_local_refinement_limits requested,rs_local_refinement_metrics& report,
    error& err,ogi::stop_token cancellation) noexcept {
  report={};err={};
  if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"refinement needs a current owner"),report.summary.last.outcome;
  auto& s=*data_;auto& history=s.refinement;
  if(s.prepared||s.ordinary)return fail(err,errc::invalid_graph,0,"refinement requires closing the open prepared session"),rs_local_refinement_outcome::unavailable;
  const auto expose=[&]() noexcept {rs_local_domain_access::refresh(s);report.domain=s.progress;report.summary=history.summary;report.retained=s.verification.completed;};
  expose();
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision){
    report.stale=true;fail(err,errc::invalid_graph,expected.revision,"refinement basis is foreign or stale");return rs_local_refinement_outcome::unavailable;}
  const bool generated=requested_seed.kind==rs_local_refinement_seed_kind::independent||requested_seed.kind==rs_local_refinement_seed_kind::perturbed;
  if(!policy_valid(requested,err)||uint64_t(requested_seed.kind)>5||(!requested_seed.word&&requested_seed.word_count)||
     (generated&&(requested_seed.word||requested_seed.word_count||requested_seed.root_selector))||
     (!generated&&(requested_seed.generator_seed||requested_seed.generator_depth))||
     (requested_seed.kind==rs_local_refinement_seed_kind::independent&&requested_seed.generator_depth)||
     (requested_seed.kind==rs_local_refinement_seed_kind::perturbed&&(!requested_seed.generator_depth||requested_seed.generator_depth>64))||
     !history.trials_known||!s.verification.completed||s.budgets.context->current()||s.budgets.local_owner->current()){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"refinement requires known trials and exclusive local roles");
    return rs_local_refinement_outcome::unavailable;}
  if(root==local::none&&requested_seed.kind!=rs_local_refinement_seed_kind::last)
    return fail(err,errc::invalid_graph,root,"automatic refinement root is only valid for last"),rs_local_refinement_outcome::unavailable;
  if(root!=local::none&&root>=s.model.ports.size())
    return fail(err,errc::invalid_graph,root,"refinement root is unavailable"),rs_local_refinement_outcome::unavailable;
  if(control::uses_budget(s.language,s.budgets.local_owner)||control::uses_budget(s.language,s.budgets.scratch))
    return fail(err,errc::invalid_graph,0,"refinement private role aliases its immutable source"),rs_local_refinement_outcome::unavailable;
  auto policy=requested;policy.kernel.cancellation={};
  rs_local_refinement_limits held=policy;held.kernel=s.model.limits.kernel;narrow(policy,held);
  held=policy;held.kernel=s.cursor.policy.search.local.kernel;narrow(policy,held);
  if(history.bound)narrow(policy,history.policy);
  if(!policy_valid(policy,err))return rs_local_refinement_outcome::unavailable;
  if(policy.kernel.max_classes<s.model.classes)return fail(err,errc::resource_limit,0,"refinement class ceiling does not cover its source"),rs_local_refinement_outcome::unavailable;
  const auto joint_limit=local::experiment_joint_ceiling(s.cursor.policy,false);
  uint64_t joint{};if(!checked_add(history.acquisition_trials,history.summary.candidates_scored,joint)||
     !checked_add(joint,history.summary.seed_evaluations,joint)||joint>joint_limit)
    return fail(err,errc::invalid_graph,0,"refinement joint trial history is invalid"),rs_local_refinement_outcome::unavailable;
  if(generated&&joint==joint_limit)
    return fail(err,errc::resource_limit,joint,"refinement generated seed has no joint trial allowance"),rs_local_refinement_outcome::unavailable;
  const local::refinement_call_budget call{s.cursor.acquisition.spent,s.cursor.remaining(local::work_role::acquisition,policy.kernel.work.max_work),
    policy.kernel.max_classes,policy.kernel.tile_classes};
  if(call.operation_limit<local::refinement_terminal_cells+8||history.summary.attempts==local::none||history.summary.work>local::none-call.operation_limit)
    return fail(err,errc::resource_limit,call.entry_spent,"refinement cannot admit terminal accounting"),rs_local_refinement_outcome::unavailable;
  ogi::stop_source linked{};const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback explicit_stop{cancellation,stop},requested_stop{requested.kernel.cancellation,stop};cancellation=linked.get_token();
  const auto remaining=[&](uint64_t reserve=local::refinement_terminal_cells) noexcept {
    auto limits=policy.kernel;limits.cancellation=cancellation;const auto spent=s.cursor.acquisition.spent-call.entry_spent;
    const auto left=spent<=call.operation_limit?call.operation_limit-spent:0;limits.work.max_work=reserve<=left?left-reserve:0;return limits;
  };
  const auto absorb=[&](uint64_t amount,uint64_t& phase) noexcept {
    const auto spent=s.cursor.acquisition.spent-call.entry_spent;
    if(spent>call.operation_limit||amount>call.operation_limit-spent)return fail(err,errc::overflow,spent,"refinement exceeded TOTAL call WORK");
    return s.cursor.absorb(local::work_role::acquisition,amount,err)&&add(phase,amount,err);
  };
  const auto take=[&](uint64_t amount=1,uint64_t reserve=local::refinement_terminal_cells) noexcept {
    uint64_t spent{};bool cancelled{};auto limits=remaining(reserve);local::meter work{limits,spent,cancelled,err};
    const bool done=work.take(amount);report.cancelled|=cancelled;return absorb(spent,report.control_work)&&done;
  };
  const auto nested=[&](const local::metrics& cost,uint64_t& phase) noexcept {report.cancelled|=cost.cancelled;return absorb(cost.work,phase);};
  const auto score=[&](const rs_fold& source,rs_score_metrics& out,uint64_t reserve) noexcept {
    const bool done=source.score({remaining(reserve).work.max_work},out,err,s.budgets.scratch);
    return absorb(out.work,report.verification_work)&&done&&take(0,reserve);
  };
  memory_budget* roles[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
  uint64_t copies[8]{};for(unsigned i=0;i<8;++i)copies[i]=roles[i]->tracked_copy_bytes();
  const auto prior_last=history.summary.last;
  rs_local_refinement_record record{};record.ordinal=history.summary.attempts+1;record.input_revision=record.result_revision=s.model.revision;
  record.part=root<s.model.ports.size()?root:local::none;record.before_work=call.entry_spent;record.before_total=record.after_total=s.verification.score;
  record.before_ua=record.after_ua=s.verification.ua_score;record.seed_kind=requested_seed.kind;
  record.generator_seed=record.generator_next_rng=requested_seed.generator_seed;record.generator_depth=requested_seed.generator_depth;
  record.structural_retention=generated;
  record.seed_identity=requested_seed.kind==rs_local_refinement_seed_kind::root_selector?requested_seed.root_selector:
    requested_seed.kind==rs_local_refinement_seed_kind::last?prior_last.ordinal:0;
  // Binding/narrowing is eight real variable metadata cells, separate from
  // the58 terminal summary cells and inside this same operation ceiling.
  if(!take(8))return rs_local_refinement_outcome::unavailable;
  history.bound=true;history.policy=policy;s.budgets.controller->note_copy(sizeof(policy)+sizeof(bool));report.attempted=true;
  local::refinement_state payload{*s.budgets.controller};
  bool published{};uint64_t whole_work=s.verification.work;
  const bool done=[&]() noexcept {
    uint64_t gates{};if(!whole_work||!checked_mul(whole_work,3,gates)||!checked_add(gates,local::refinement_terminal_cells,gates))
      return fail(err,errc::overflow,0,"refinement whole gate reservation overflows");
    if(!score(s.carrier(),report.source,gates)||report.source.score!=s.verification.score||report.source.ua_score!=s.verification.ua_score)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"refinement fresh source TOTAL/UA differs");
    rs_fold pin;rs_conditional_chart_detail::builder_view version{};
    if(!take(1,gates)||!pin.share_from(s.carrier(),err)||!control::view(s.language,version,err))return false;
    s.budgets.controller->note_copy(sizeof(rs_fold*));
    if(!take(5,gates))return false;
    const auto input_model_policy=s.model.limits;const auto input_acquisition=s.cursor.policy.search.local.kernel;
    const auto input_refinement=history.policy;const auto input_rows=s.cursor.rows.size(),input_rng=s.cursor.next_rng;
    s.budgets.controller->note_copy(sizeof(input_model_policy)+sizeof(input_acquisition)+sizeof(input_refinement)+2*sizeof(uint64_t));
    const auto same_kernel=[](const rs_context_limits& a,const rs_context_limits& b) noexcept {
      return a.work.max_work==b.work.max_work&&a.max_classes==b.max_classes&&a.tile_classes==b.tile_classes;};
    const auto current=[&]() noexcept {rs_conditional_chart_detail::builder_view now{};
      return control::view(s.language,now,err)&&expected.generation==generation_&&s.model.revision==expected.revision&&
        now.model==version.model&&s.carrier().shares_backing(pin)&&&s.carrier().observations()==&pin.observations()&&
        s.cursor.rows.size()==input_rows&&s.cursor.next_rng==input_rng&&same_kernel(s.model.limits.kernel,input_model_policy.kernel)&&
        s.model.limits.max_sources==input_model_policy.max_sources&&s.model.limits.max_options==input_model_policy.max_options&&
        s.model.limits.max_derivations==input_model_policy.max_derivations&&same_kernel(s.cursor.policy.search.local.kernel,input_acquisition)&&
        history.bound&&same_kernel(history.policy.kernel,input_refinement.kernel)&&history.policy.max_neighborhoods==input_refinement.max_neighborhoods&&
        history.policy.max_spr_escapes==input_refinement.max_spr_escapes&&history.policy.max_trials==input_refinement.max_trials&&
        history.policy.retain==input_refinement.retain;};
    if(requested_seed.kind==rs_local_refinement_seed_kind::last){
      if(!prior_last.finished||!prior_last.prefix_ready||prior_last.result_revision!=s.model.revision||history.endpoint_word.empty())
        return fail(err,errc::invalid_graph,0,"refinement last endpoint is stale or unavailable");
      uint64_t found=local::none;
      for(size_t p=0;p<s.model.ports.size();++p){if(!take(1,gates))return false;const auto span=s.model.ports[p].members;
        if(span.count!=history.members.size())continue;
        bool same=true;
        for(size_t i=0;i<history.members.size();++i){if(!take(1,gates))return false;if(history.members[i]!=s.model.members[size_t(span.first+i)]){same=false;break;}}
        if(same){if(found!=local::none)return fail(err,errc::invalid_graph,p,"refinement last member binding is ambiguous");found=p;}}
      if(found==local::none||(root!=local::none&&root!=found))return fail(err,errc::invalid_graph,root,"refinement last root member binding changed");
      root=found;
    }
    if(root>=s.model.ports.size())return fail(err,errc::invalid_graph,root,"refinement root port is unavailable");
    record.part=root;
    const auto members=s.model.ports[size_t(root)].members;
    for(uint64_t i=0;i<members.count;++i){if(!take(1,gates)||!payload.members.push(s.model.members[size_t(members.first+i)],err))return false;s.budgets.controller->note_copy(sizeof(uint64_t));}
    uint64_t cut=local::none;
    for(uint64_t id=0;id<s.carrier().node_count();++id){if(!take(1,gates))return false;const auto* node=s.carrier().node(id);
      if(node->clade.count!=members.count)continue;
      auto cursor=s.carrier().begin_clade(id);bool same=true;uint64_t leaf{};
      for(const auto member:payload.members){if(!take(1,gates))return false;if(!s.carrier().next_clade(cursor,leaf)||leaf!=member){same=false;break;}}
      if(same){if(cut!=local::none)return fail(err,errc::invalid_graph,id,"refinement current member cut is ambiguous");cut=id;}}
    if(cut==local::none||cut==s.carrier().root())return fail(err,errc::invalid_graph,root,"refinement requires a proper current PLAN part");
    if(requested_seed.kind==rs_local_refinement_seed_kind::complete_word||requested_seed.kind==rs_local_refinement_seed_kind::last){
      const auto* input=requested_seed.kind==rs_local_refinement_seed_kind::last?history.endpoint_word.data():requested_seed.word;
      const auto count=requested_seed.kind==rs_local_refinement_seed_kind::last?history.endpoint_word.size():requested_seed.word_count;
      if(!count||count>s.model.ports.size())return fail(err,errc::invalid_graph,count,"refinement seed word extent is invalid");
      for(size_t i=0;i<count;++i){if(!take(1,gates)||!payload.seed_word.push(input[i],err))return false;s.budgets.controller->note_copy(sizeof(rs_conditional_chart_choice));}
    }else{
      rs_conditional_chart_choice selected{root,0,0,0};auto ordinal=requested_seed.root_selector;
      if(requested_seed.kind==rs_local_refinement_seed_kind::root_selector){const auto range=s.model.ports[size_t(root)].partitions;bool found{};
        for(uint64_t p=0;p<range.count;++p){if(!take(1,gates))return false;const auto& part=s.model.partitions[size_t(range.first+p)];uint64_t product{};
          if(!checked_mul(part.contexts[0].count,part.contexts[1].count,product))return fail(err,errc::overflow,p,"refinement root selector overflows");
          if(ordinal>=product){ordinal-=product;continue;}selected.partition=p;selected.left=ordinal/part.contexts[1].count;selected.right=ordinal%part.contexts[1].count;found=true;break;}
        if(!found)return fail(err,errc::invalid_graph,requested_seed.root_selector,"refinement retained selector is unavailable");}
      local::metrics expanded{};const bool built=local::identity_word(s.model,root,payload.seed_word,*s.budgets.controller,*s.budgets.scratch,remaining(gates),expanded,err,&selected);
      if(!nested(expanded,report.preparation_work)||!built)return false;
    }
    local::metrics expanded{};const bool keyed=local::refinement_word_key(s.model,root,{payload.seed_word.data(),payload.seed_word.size()},
      {payload.members.data(),payload.members.size()},{},&payload.seed_key,*s.budgets.scratch,remaining(gates),expanded,err);
    s.budgets.controller->note_copy(expanded.copy_bytes);
    if(!nested(expanded,report.preparation_work)||!keyed)return false;
    if(requested_seed.kind==rs_local_refinement_seed_kind::last){
      if(payload.seed_key.size()!=history.endpoint_key.size())return fail(err,errc::invalid_graph,0,"refinement last exact key size changed");
      for(size_t i=0;i<payload.seed_key.size();++i){if(!take(1,gates))return false;if(payload.seed_key[i]!=history.endpoint_key[i])return fail(err,errc::invalid_graph,i,"refinement last exact key changed");}}
    rs_local_contributor_detail::endpoint seed{*s.budgets.controller};uint64_t copied{};bool stopped{};
    const bool assigned=seed.assign({payload.seed_key.data(),payload.seed_key.size()},{payload.members.data(),payload.members.size()},0,0,remaining(gates),copied,stopped,err);
    report.cancelled|=stopped;if(!absorb(copied,report.preparation_work)||!assigned)return false;
    buffer<uint64_t> protected_cuts{*s.budgets.scratch,true};
    const auto protect=[&](local::range set) noexcept {uint64_t found=local::none;
      for(uint64_t id=0;id<s.carrier().node_count();++id){if(!take(1,gates))return false;const auto* node=s.carrier().node(id);if(node->clade.count!=set.count)continue;
        auto cursor=s.carrier().begin_clade(id);uint64_t leaf{};bool same=true;
        for(uint64_t m=0;m<set.count;++m){if(!take(1,gates))return false;if(!s.carrier().next_clade(cursor,leaf)||leaf!=s.model.members[size_t(set.first+m)]){same=false;break;}}
        if(same){if(found!=local::none)return fail(err,errc::invalid_graph,id,"refinement protection is ambiguous");found=id;}}
      if(found==local::none)return fail(err,errc::invalid_graph,0,"refinement required clade is absent");
      for(const auto old:protected_cuts){if(!take(1,gates))return false;if(old==found)return true;}
      if(!take(1,gates)||!protected_cuts.push(found,err))return false;
      s.budgets.scratch->note_copy(sizeof(uint64_t));return true;};
    if(!protect(s.model.primary))return false;
    for(const auto set:s.model.protected_members)if(!protect(set))return false;
    for(const auto& port:s.model.ports)if(port.role==rs_conditional_port_role::mandatory&&!protect(port.members))return false;
    rs_context context;rs_local_endpoint_detail::context_profile profile{*s.budgets.context};
    const bool contextual=profile.initialize(context,s.carrier(),cut,*s.budgets.context,*s.budgets.scratch,remaining(gates),report.context,err);
    report.cancelled|=report.context.cancelled;if(!absorb(report.context.work,report.preparation_work)||!contextual)return false;
    rs_local_spr problem;auto local_policy=s.cursor.policy.search.local;local_policy.kernel=remaining(gates);local_policy.workers=1;
    const bool prepared=rs_local_refinement_detail::access::initialize(problem,context,protected_cuts.data(),protected_cuts.size(),seed,
      *s.budgets.local_owner,*s.budgets.scratch,local_policy,report.preparation,err);
    report.cancelled|=report.preparation.cancelled;
    if(!absorb(report.preparation.work,report.preparation_work)||!prepared)return false;
    report.active_classes=report.preparation.patterns.active_classes;report.invariant_classes=report.preparation.patterns.invariant_classes;
    uint64_t R{},Rword{},P=s.model.ports.size(),N=s.carrier().node_count(),S{};local::metrics planned{};
    const bool bounded=local::staging_headroom(s.carrier(),s.model,s.cursor,payload.members.size(),protected_cuts.size(),*s.budgets.scratch,remaining(gates),R,planned,err);
    if(!nested(planned,report.preparation_work)||!bounded)return false;
    for(const auto& port:s.model.ports){if(!take(1,gates)||!add(S,port.members.count,err))return false;}
    uint64_t one{},last{},n{},decode{},Kcheck{},nodes_four{},ports_sixteen{};
    if(!checked_mul(P,16,ports_sixteen)||!checked_mul(N,4,nodes_four))return fail(err,errc::overflow,0,"refinement word dimensions overflow");
    one=ports_sixteen;
    if(!add(one,nodes_four,err)||!add(one,16,err)||!checked_mul(one,2,Rword)||
       !checked_mul(P,6,last)||!add(last,nodes_four,err)||!add(last,16,err)||!add(last,P,err)||!add(last,S,err)||!add(Rword,last,err)||
       !checked_mul(payload.members.size(),2,n)||!n||!rs_local_endpoint_detail::decode_work_bound(n-1,payload.members.size(),decode,err)||
       !checked_mul(n-1,16,Kcheck)||!add(Kcheck,ports_sixteen,err)||!add(Kcheck,32,err)||!add(Kcheck,decode,err)||!add(Rword,Kcheck,err)||
       !add(R,Rword,err)||!add(R,gates,err))return err.code!=errc::none?false:fail(err,errc::overflow,0,"refinement finite publication headroom overflows");
    if(generated){
      buffer<uint64_t> generated_key{*s.budgets.controller,true};uint64_t used{};bool stopped{};
      const bool made=rs_local_refinement_detail::access::generate(problem,requested_seed,payload.seed_key,generated_key,
        *s.budgets.controller,remaining(R),record,used,stopped,err);
      report.cancelled|=stopped;if(!absorb(used,report.preparation_work)||!made)return false;
      payload.seed_key=static_cast<buffer<uint64_t>&&>(generated_key);
    }
    local::collection endpoints{*s.budgets.controller};auto search=policy;search.kernel=remaining(R);search.max_trials=minimum(policy.max_trials,joint_limit-joint);
    const bool searched=rs_local_refinement_detail::access::search(problem,profile,search,endpoints,report,record,err);
    const auto search_work=report.search_work;uint64_t search_charged{};
    if(!absorb(search_work,search_charged)||!searched){record.prefix_ready=record.prefix_completed=false;return false;}
    // Search owns exact complete keys before any following partial pass. Its
    // incomplete inner error is historical, not an outer failure authority.
    if(report.cancelled||cancellation.stop_requested()){record.prefix_ready=record.prefix_completed=false;return fail(err,errc::resource_limit,0,"refinement cancelled");}
    if(!record.prefix_ready||!endpoints.usable()){record.prefix_ready=record.prefix_completed=false;return fail(err,errc::invalid_graph,0,"refinement has no complete endpoint");}
    const auto best=endpoints.at(0,err);if(!best)return false;
    for(const auto value:best->words){if(!take(1,whole_work+local::refinement_terminal_cells)||!payload.endpoint_key.push(value,err)){
        payload.endpoint_key.clear();record.prefix_ready=record.prefix_completed=false;return false;}
      s.budgets.controller->note_copy(sizeof(uint64_t));}
    err={};local::contribution_stage stage{s.budgets};stage.capture_root=root;
    const auto before_stage=s.cursor.acquisition.spent;
    if(!rs_local_domain_access::prepare_contributions(s,problem,cut,endpoints,whole_work,local::refinement_terminal_cells,&call,stage,err,cancellation)){
      report.staging_work=s.cursor.acquisition.spent-before_stage;return false;}
    report.staging_work=s.cursor.acquisition.spent-before_stage;
    // Nonadopting admission can also compact PLAN ordinals.
    uint64_t result_root=local::none;
    {
      for(size_t p=0;p<stage.model.ports.size();++p){if(!take(1,whole_work+local::refinement_terminal_cells))return false;const auto set=stage.model.ports[p].members;
        if(set.count!=payload.members.size())continue;
        bool same=true;
        for(size_t i=0;i<payload.members.size();++i){if(!take(1,whole_work+local::refinement_terminal_cells))return false;
          if(payload.members[i]!=stage.model.members[size_t(set.first+i)]){same=false;break;}}
        if(same){result_root=p;break;}}
      if(result_root==local::none)return fail(err,errc::invalid_graph,0,"refinement root disappeared after rebase");
    }
    if(stage.adopted){
      local::metrics worded{};const bool ready=local::identity_word(stage.model,result_root,payload.endpoint_word,*s.budgets.controller,*s.budgets.scratch,
        remaining(whole_work+local::refinement_terminal_cells),worded,err);
      if(!nested(worded,report.staging_work)||!ready)return false;
    }else exchange(payload.endpoint_word,stage.words[0]);
    local::metrics checked{};const bool same=local::refinement_word_key(stage.model,result_root,{payload.endpoint_word.data(),payload.endpoint_word.size()},
      {payload.members.data(),payload.members.size()},{payload.endpoint_key.data(),payload.endpoint_key.size()},nullptr,*s.budgets.scratch,
      remaining(whole_work+local::refinement_terminal_cells),checked,err);
    if(!nested(checked,report.staging_work)||!same)return false;
    rs_materialize_detail::tree decoded{*s.budgets.scratch};uint64_t decoded_work{};bool decode_cancelled{};
    const bool decoded_ok=rs_local_endpoint_detail::decode_key({payload.endpoint_key.data(),payload.endpoint_key.size()},{payload.members.data(),payload.members.size()},
      decoded,*s.budgets.scratch,remaining(whole_work+local::refinement_terminal_cells),decoded_work,decode_cancelled,err);
    report.cancelled|=decode_cancelled;if(!absorb(decoded_work,report.staging_work)||!decoded_ok)return false;
    record.new_contexts=stage.new_contexts;record.retired_ports=stage.retired_ports;record.retired_contexts=stage.retired_contexts;
    if(!current())return fail(err,errc::invalid_graph,0,"refinement current owner changed during operation");
    uint64_t after_retired_ports=s.progress.retired_ports,after_retired_contexts=s.progress.retired_contexts;
    if(!add(after_retired_ports,stage.retired_ports,err)||!add(after_retired_contexts,stage.retired_contexts,err))return false;
    const auto before_final=s.cursor.acquisition.spent;
    if(!rs_local_domain_access::verify_boundary(s,whole_work,local::refinement_terminal_cells,&call,stage,err,cancellation)){
      report.staging_work+=s.cursor.acquisition.spent-before_final;return false;}
    report.staging_work+=s.cursor.acquisition.spent-before_final;
    record.result_revision=stage.changed?stage.model.revision:s.model.revision;
    record.adopted=stage.adopted;record.after_total=stage.final.score;record.after_ua=stage.final.ua_score;
    report.winner=stage.winner;report.round=stage.round;report.final=stage.final;
    // Check terminal addition BEFORE any publication. Its scalar stores below
    // cannot fail and cannot lose the already measured/certified boundary.
    if(!take(0)||remaining(0).work.max_work<local::refinement_terminal_cells)return fail(err,errc::resource_limit,0,"refinement terminal reserve was consumed");
    if(stage.changed){control::exchange(s.language,stage.language);rs_local_domain_access::exchange_values(s.model,stage.model);}
    if(stage.adopted)s.active=stage.target;
    s.verification=stage.final;s.progress.whole_backings=stage.whole_backings;
    s.progress.retired_ports=after_retired_ports;s.progress.retired_contexts=after_retired_contexts;
    published=true;return true;
  }();
  // Every fallible stage/search owner has drained before canonical cleanup.
  clear_fold(s.carriers[1-s.active]);
  record.finished=done&&published;record.cancelled=!published&&(report.cancelled||cancellation.stop_requested());
  report.cancelled=record.cancelled;
  if(!record.finished){record.outcome=rs_local_refinement_outcome::unavailable;record.adopted=false;record.result_revision=s.model.revision;
    record.after_total=s.verification.score;record.after_ua=s.verification.ua_score;record.error_code=err.code;
    if(record.error_code==errc::none){record.error_code=errc::invalid_graph;fail(err,errc::invalid_graph,0,"refinement failed without a usable boundary");}
    record.new_contexts=record.retired_ports=record.retired_contexts=0;
    if(record.cancelled)record.stop=rs_local_refinement_stop::cancelled;
    else if(record.stop==rs_local_refinement_stop::none)record.stop=err.code==errc::resource_limit?rs_local_refinement_stop::work_limit:rs_local_refinement_stop::invalid;
    payload.endpoint_word.clear();
  }else record.error_code=errc::none;
  if(!record.seed_ready){payload.members.clear();payload.seed_word.clear();payload.seed_key.clear();}
  if(!record.prefix_ready)payload.endpoint_key.clear();
  record.member_count=payload.members.size();record.choice_count=payload.seed_word.size();record.endpoint_choice_count=payload.endpoint_word.size();
  record.seed_key_words=payload.seed_key.size();record.endpoint_key_words=payload.endpoint_key.size();
  // Admission has kept all74 terminal stores inside the same call even on failure.
  if(!s.cursor.absorb(local::work_role::acquisition,local::refinement_terminal_cells,err))return rs_local_refinement_outcome::unavailable;
  report.control_work+=local::refinement_terminal_cells;
  record.after_work=s.cursor.acquisition.spent;record.work=record.after_work-call.entry_spent;
  auto& summary=history.summary;++summary.attempts;summary.finished+=record.finished;summary.failures+=!record.finished;summary.adoptions+=record.adopted;
  summary.work+=record.work;summary.nni_attempted+=record.nni_attempted;summary.nni_completed+=record.nni_completed;
  summary.spr_attempted+=record.spr_attempted;summary.spr_completed+=record.spr_completed;summary.candidates_scored+=record.candidates_scored;
  summary.accepted_steps+=record.accepted_nni+record.accepted_spr;summary.new_contexts+=record.finished?record.new_contexts:0;
  summary.generator_attempts+=generated;summary.constructions+=record.constructions;summary.duplicate_starts+=record.duplicate_starts;
  summary.generator_draws+=record.generator_draws;summary.generator_edits+=record.generator_edits;summary.seed_evaluations+=record.seed_evaluations;
  summary.retired_ports+=record.finished?record.retired_ports:0;summary.retired_contexts+=record.finished?record.retired_contexts:0;summary.last=record;
  exchange(history.members,payload.members);exchange(history.seed_word,payload.seed_word);exchange(history.endpoint_word,payload.endpoint_word);
  exchange(history.seed_key,payload.seed_key);exchange(history.endpoint_key,payload.endpoint_key);
  s.budgets.controller->note_copy(sizeof(summary));
  // Retire displaced LAST banks before observing post-return current bytes.
  payload.~refinement_state();::new(static_cast<void*>(&payload)) local::refinement_state{*s.budgets.controller};
  for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();if(now<copies[i]||!add(report.copy_bytes,now-copies[i],err))return rs_local_refinement_outcome::unavailable;}
  report.work=record.work;report.finished=record.finished;report.adopted=record.adopted;report.published=record.finished;
  expose();return record.outcome;
}
} // namespace ogi_phylo
