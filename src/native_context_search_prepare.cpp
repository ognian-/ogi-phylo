#include "native_context_search_internal.hpp"
#include <ogi/ranges.hpp>

namespace ogi_phylo::native_context_detail {
namespace {
uint64_t minimum4(const uint64_t* p) noexcept {auto x=p[0];for(unsigned s=1;s<4;++s)if(p[s]<x)x=p[s];return x;}
uint64_t message(const uint64_t* p,unsigned s) noexcept {const auto m=minimum4(p);return p[s]<m+1?p[s]:m+1;}
struct shared_footer {uint64_t& total;const uint64_t& work;uint64_t began;~shared_footer(){total+=work-began;}};
struct local_footer {native_context_report& report;const uint64_t& work;uint64_t began;~local_footer(){report.work+=work-began;report.preparation_work=report.work;}};
struct preparation_exit {
  state& value;bool successful{};
  ~preparation_exit(){
    if(successful)return;
    value.report.prepared=false;
    if(value.cancellation.stop_requested()){
      value.halted=value.report.cancelled=true;value.report.stop=native_context_stop::cancelled;
    }
  }
};
}
state::state(const graph& w,uint64_t t,memory_budget& o,memory_budget& s,native_context_limits l,
    native_context_report& r,error& e,ogi::stop_token stop) noexcept:
  witness{w},target{t},owner{o},scratch{s},limits{l},report{r},err{e},cancellation{stop},
  witness_logical{o,true},witness_local{o,true},local_witness{o,true},leaf_ids{o,true},leaf_ordinal{o,true},path{o,true},
  member{o,true},raw_masks{o,true},raw_outside{o,true},boundary_masks{o,true},variable{o,true},raw_classes{o,true},raw_weights{o,true},active_rows{o,true},patterns{o,true},words{o,true},
  leaf_planes{o,true},outside_planes{o,true},column_weights{o,true},identity{o,true},nodes{o,true},best_nodes{o,true},
  masks{o,true},trial_masks{o,true},costs{o,true},trial_costs{o,true},dirty{o,true},done{o,true},dirty_list{o,true},
  remaining{o,true},queue{o,true},pool{o,true},key{o,true},keys{o,true},key_offsets{o,true},key_counts{o,true},minimum{o,true},sort_children{o,true},warm_nodes{o,true},outcomes{l.outcomes},began{clock_ns()}{}
bool state::arithmetic(uint64_t& a,uint64_t b) noexcept {return checked_add(a,b,a)||fail(err,errc::overflow,a,"native context sum overflows");}
bool state::take(uint64_t n) noexcept {
  if(halted)return false;
  if(cancellation.stop_requested()){halted=true;report.cancelled=true;report.stop=native_context_stop::cancelled;return fail(err,errc::unsupported,report.work,"native context cancelled");}
  if(n>limits.max_work-report.work){halted=true;report.stop=native_context_stop::work_limit;return fail(err,errc::resource_limit,report.work,"native context WORK exhausted");}
  report.work+=n;(preparing?report.preparation_work:report.search_work)+=n;return true;
}
bool state::boundary() noexcept {
  if(!take(0))return false;
  if(!preparing&&report.accepted>=limits.max_accepts){halted=true;report.stop=native_context_stop::accept_limit;return fail(err,errc::resource_limit,report.accepted,"native context accept allowance exhausted");}
  if(limits.max_scan_ns&&clock_ns()-began>=limits.max_scan_ns){halted=true;report.stop=native_context_stop::time_limit;return fail(err,errc::resource_limit,report.work,"native context soft time allowance exhausted");}return true;
}
uint64_t state::draw(uint64_t bound) noexcept {
  const auto threshold=uint64_t(-bound)%bound;
  for(;;){rng+=0x9e3779b97f4a7c15ULL;auto z=rng;z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;z=(z^(z>>27))*0x94d049bb133111ebULL;z^=z>>31;if(z>=threshold)return z%bound;}
}
bool state::prepare_target() noexcept {
  if(!take(0))return false;
  const auto& w=witness;const auto wn=w.nodes.size();
  if(wn>limits.max_nodes)return fail(err,errc::resource_limit,wn,"native context input node cap exceeded");
  if(w.root>=wn||w.nodes[w.root].kind!=node_kind::ua||w.nodes[w.root].outgoing_count!=1)return fail(err,errc::unsupported,0,"native context requires one ordinary UA attachment");
  const auto real=w.edges[w.outgoing[w.nodes[w.root].outgoing_begin]].child;
  if(target>=wn||target==w.root||target==real||w.nodes[target].kind!=node_kind::inner)return fail(err,errc::invalid_graph,target,"native context target must be a proper inner clade");
  if(!witness_local.resize(wn,err)||!leaf_ordinal.resize(wn,err)||!member.resize(wn,err))return false;
  for(size_t n=0;n<wn;++n){if(!take())return false;witness_local[n]=leaf_ordinal[n]=none;}
  if(!queue.push(target,err))return false;
  for(size_t at=0;at<queue.size();++at){
    if(!take())return false;const auto id=queue[at];if(member[size_t(id)])return fail(err,errc::invalid_graph,id,"native context target repeats a member");
    member[size_t(id)]=1;witness_local[size_t(id)]=local_witness.size();if(!local_witness.push(id,err))return false;const auto& n=w.nodes[id];
    if(n.kind==node_kind::leaf){leaf_ordinal[size_t(id)]=leaf_ids.size();if(!leaf_ids.push(id,err))return false;}
    else if(!n.outgoing_count)return fail(err,errc::invalid_graph,id,"native context inner node is empty");
    for(uint64_t j=0;j<n.outgoing_count;++j){if(!take()||!queue.push(w.edges[w.outgoing[n.outgoing_begin+j]].child,err))return false;}
  }
  queue.clear();report.target=target;report.target_nodes=local_witness.size();report.target_leaves=leaf_ids.size();
  if(leaf_ids.size()<2||leaf_ids.size()>limits.max_target_leaves)return fail(err,errc::unsupported,leaf_ids.size(),"native context target leaf count outside declared scope");
  uint64_t twice{},maximum_score{};
  if(!checked_mul(leaf_ids.size(),2,twice)||!checked_add(local_witness.size(),twice,slots)||slots>__SIZE_MAX__||
     !checked_mul(limits.max_nodes,w.reference_sequence.size,maximum_score)||maximum_score>=infinity)
    return fail(err,errc::overflow,0,"native context local extent exceeds finite arithmetic");
  for(auto id=target;id!=w.root;){if(!take()||!path.push(id,err))return false;const auto& n=w.nodes[id];if(n.incoming_count!=1)return fail(err,errc::invalid_graph,id,"native context target ancestry is not a TREE");id=w.edges[w.incoming[n.incoming_begin]].parent;}
  report.classes=observed().class_count();
  if(report.classes>limits.max_classes)return fail(err,errc::resource_limit,report.classes,"native context class cap exceeded");
  return raw_outside.resize(size_t(report.classes),err);
}
bool context_class_dp(const state& first,uint64_t cl,uint64_t* dp,uint64_t& identity,context_work& work) noexcept {
  const auto& w=first.witness;const auto& observations=first.observed();
  if(!work.take())return false;const auto* info=observations.class_info(cl);
  if(!info||!info->weight)return fail(work.problem,errc::invalid_graph,cl,"native context observation class absent");
  for(size_t at=w.topological.size();at-- >0;){const auto id=w.topological[at];const auto& n=w.nodes[id];auto* value=dp+4*id;
    if(n.kind==node_kind::leaf){
      uint8_t mask{};if(!work.take(4)||!observations.mask(first.logical_leaf(id),info->representative_site,mask,work.problem))return false;
      if(!mask||(mask&(mask-1)))return fail(work.problem,errc::unsupported,id,"native context requires concrete singleton leaf observations");
      for(unsigned state=0;state<4;++state)value[state]=(mask&(1u<<state))?0:infinity;
    }else for(unsigned state=0;state<4;++state){value[state]=0;for(uint64_t j=0;j<n.outgoing_count;++j){if(!work.take(4))return false;value[state]+=message(dp+4*w.edges[w.outgoing[n.outgoing_begin+j]].child,state);}}
  }
  identity=dp[size_t(w.root*4+info->reference)];return true;
}
bool context_class_outside(state& s,uint64_t cl,const uint64_t* dp,context_work& work) noexcept {
  const auto& w=s.witness;const auto* info=s.observed().class_info(cl);const auto local_begin=work.spent;
  local_footer local_observed{s.report,work.spent,local_begin};
  if(!info||!info->weight)return fail(work.problem,errc::invalid_graph,cl,"native context observation class absent");
  uint64_t outside[4]{};for(unsigned state=0;state<4;++state)outside[state]=state==info->reference?0:infinity;auto parent=w.root;
  for(size_t step=s.path.size();step-- >0;){
    const auto child=s.path[step];const auto& p=w.nodes[parent];uint64_t joined[4]{};
    for(unsigned state=0;state<4;++state){joined[state]=outside[state];for(uint64_t j=0;j<p.outgoing_count;++j){const auto sibling=w.edges[w.outgoing[p.outgoing_begin+j]].child;if(sibling==child)continue;if(!work.take(4))return false;joined[state]+=message(dp+4*sibling,state);}}
    for(unsigned state=0;state<4;++state)outside[state]=message(joined,state);parent=child;
  }
  const auto constant=minimum4(outside);uint8_t outside_mask{};
  for(unsigned state=0;state<4;++state)if(outside[state]==constant)outside_mask|=uint8_t(1u<<state);
  s.raw_outside[size_t(cl)]=outside_mask;uint64_t weighted{};
  if(!checked_mul(constant,info->weight,weighted)||!checked_add(s.outside_constant,weighted,s.outside_constant))return fail(work.problem,errc::overflow,cl,"native context exterior constant overflows");
  const auto* inside=dp+4*s.target;const auto local_min=minimum4(inside);uint8_t local_mask{};
  for(unsigned state=0;state<4;++state)if(inside[state]==local_min)local_mask|=uint8_t(1u<<state);
  if(constant+local_min+uint64_t(!(local_mask&outside_mask))!=dp[size_t(w.root*4+info->reference)])return fail(work.problem,errc::invalid_graph,cl,"native context boundary disagrees with whole-tree DP");
  return true;
}
bool finish_context_outside(state* const* states,size_t count,uint64_t identity,context_work& work) noexcept {
  for(size_t index=0;index<count;++index){
    auto& s=*states[index];const auto& w=s.witness;const auto& observations=s.observed();const auto before=work.spent;
    local_footer local_observed{s.report,work.spent,before};
    if(!s.projected){
      if(!s.boundary_masks.resize(size_t(w.reference_sequence.size),work.problem))return false;
      for(uint64_t site=1;site<=w.reference_sequence.size;++site){
        if(!work.take())return false;const auto cl=observations.site_class(site);
        if(cl>=s.raw_outside.size()||!s.raw_outside[size_t(cl)]||s.raw_outside[size_t(cl)]>15)return fail(work.problem,errc::invalid_graph,site,"native context original column has no outside response");
        s.boundary_masks[size_t(site-1)]=s.raw_outside[size_t(cl)];
      }
    }
    s.report.baseline_constant=s.outside_constant;s.report.initial_score=s.report.score=identity;
    s.report.prepared=true;s.preparing=false;
  }
  return true;
}
bool prepare_context_outside(state* const* states,size_t count,context_work& work,uint64_t& shared_work,uint64_t* processed) noexcept {
  if(!count||count>8)return fail(work.problem,errc::invalid_graph,count,"native context outside batch count invalid");
  auto& first=*states[0];const auto& w=first.witness;const auto& observations=first.observed();
  for(size_t i=0;i<count;++i)if(&states[i]->witness!=&w||&states[i]->observed()!=&observations)
    return fail(work.problem,errc::invalid_graph,i,"native context outside batch mixes immutable witnesses");
  buffer<uint64_t> dp{first.scratch,true};uint64_t cells{};
  if(!checked_mul(w.nodes.size(),4,cells)||cells>__SIZE_MAX__||!dp.resize(size_t(cells),work.problem))return false;
  uint64_t whole_identity{};
  for(uint64_t cl=0;cl<observations.class_count();++cl){
    uint64_t identity{};
    {const auto before=work.spent;shared_footer observed{shared_work,work.spent,before};if(!context_class_dp(first,cl,dp.data(),identity,work))return false;}
    if(processed)++*processed;const auto* info=observations.class_info(cl);uint64_t weighted{};
    if(!checked_mul(identity,info->weight,weighted)||!checked_add(whole_identity,weighted,whole_identity))return fail(work.problem,errc::overflow,cl,"native context whole identity sum overflows");
    for(size_t index=0;index<count;++index)if(!context_class_outside(*states[index],cl,dp.data(),work))return false;
  }
  return finish_context_outside(states,count,whole_identity,work);
}
bool state::prepare(bool boundary_only) noexcept {
  preparation_exit finish{*this};
  if(!shared_witness){
    native_context_witness_report receipt{};buffer<uint64_t> sorted{scratch,true};
    const bool okay=prepare_context_observations(witness,owner,scratch,{limits.max_nodes,limits.max_classes,limits.max_work},observations,witness_logical,sorted,receipt,err,cancellation);
    report.work=report.preparation_work=receipt.work;
    if(!okay)return false;
  }else if(!shared_witness->ready||&shared_witness->whole!=&witness)return fail(err,errc::invalid_graph,target,"native context shared witness mismatch");
  if(!prepare_target())return false;
  uint64_t spent=report.work,shared{};context_work work{limits.max_work,spent,err,cancellation};state* one[]{this};
  const bool okay=prepare_context_outside(one,1,work,shared);report.work=report.preparation_work=spent;
  if(!okay){if(work.limited){halted=true;report.stop=native_context_stop::work_limit;}return false;}
  finish.successful=boundary_only||prepare_search();return finish.successful;
}
bool state::prepare_search(uint64_t extent) noexcept {
  preparation_exit finish{*this};
  preparing=true;const auto& b=basis();const auto& w=witness;const auto& observations=observed();
  if(limits.multifurcation_exchange&&(limits.starts>1||warm_plan.count||limits.engine==native_context_engine::incremental))
    return fail(err,errc::invalid_graph,target,"multifurcation exchange requires one identity start and complete sweeps");
  report.target=target;report.target_nodes=b.local_witness.size();report.target_leaves=leaves().size();report.classes=observations.class_count();
  if(w.nodes.size()>limits.max_nodes||leaves().size()>limits.max_target_leaves||report.classes>limits.max_classes)return fail(err,errc::resource_limit,target,"prepared context exceeds search bounds");
  slots=b.slots;if(extent>slots)slots=extent;
  uint64_t numerical_extent{};
  if(slots>__SIZE_MAX__||!checked_mul(slots,w.reference_sequence.size,numerical_extent)||numerical_extent>=infinity)
    return fail(err,errc::overflow,slots,"native context search numerical extent overflows");
  if(!identity.resize(size_t(slots),err)||!nodes.resize(size_t(slots),err)||!best_nodes.resize(size_t(slots),err))return false;
  for(size_t n=0;n<b.local_witness.size();++n){
    if(!take())return false;const auto id=b.local_witness[n];const auto& original=w.nodes[id];auto& out=identity[n];out.active=true;if(original.kind==node_kind::leaf)out.witness_leaf=id;
    for(uint64_t j=0;j<original.outgoing_count;++j){if(!take())return false;const auto child=b.witness_local[size_t(w.edges[w.outgoing[original.outgoing_begin+j]].child)];auto& c=identity[size_t(child)];c.parent=n;c.previous=out.last;if(out.last!=none)identity[size_t(out.last)].next=child;else out.first=child;out.last=child;++out.children;}
  }
  identity_root=b.witness_local[size_t(target)];root=identity_root;
  if(b.projected&&b.variable.size()!=report.classes)return fail(err,errc::invalid_graph,target,"active context original class map differs");
  for(uint64_t cl=0;cl<report.classes;++cl){if(!take())return false;if((!b.projected||b.variable[size_t(cl)])&&!raw_classes.push(cl,err))return false;}
  uint64_t raw_cells{};if(!checked_mul(raw_classes.size(),leaves().size(),raw_cells)||raw_cells>__SIZE_MAX__||!raw_masks.resize(size_t(raw_cells),err)||!raw_weights.resize(raw_classes.size(),err))return false;
  report.baseline_constant=b.outside_constant;
  for(uint64_t row=0;row<raw_classes.size();++row){const auto cl=raw_classes[size_t(row)];
    const auto* info=observations.class_info(cl);if(!info||!info->weight)return fail(err,errc::invalid_graph,cl,"native context observation class absent");raw_weights[size_t(row)]=info->weight;
    for(size_t l=0;l<leaves().size();++l){if(!take()||!observations.mask(logical_leaf(leaves()[l]),info->representative_site,raw_masks[size_t(row*leaves().size()+l)],err))return false;}
    const auto first=raw_masks[size_t(row*leaves().size())];bool invariant=true;
    for(size_t l=1;l<leaves().size();++l){if(!take())return false;if(raw_masks[size_t(row*leaves().size()+l)]!=first)invariant=false;}
    if(b.projected&&invariant)return fail(err,errc::invalid_graph,cl,"active original class became carrier invariant");
    if(invariant){if(!(first&b.raw_outside[size_t(cl)])&&!arithmetic(report.baseline_constant,info->weight))return false;}
    else if(!active_rows.push(row,err))return false;
  }
  ogi::heap_sort_in_place(active_rows.begin(),active_rows.end(),[&](uint64_t a,uint64_t c){if(!take())return false;for(size_t l=0;l<leaves().size();++l){if(!take())return false;const auto x=raw_masks[size_t(a*leaves().size()+l)],y=raw_masks[size_t(c*leaves().size()+l)];if(x!=y)return x<y;}return b.raw_outside[size_t(raw_classes[size_t(a)])]<b.raw_outside[size_t(raw_classes[size_t(c)])];});if(halted)return false;
  for(const auto row:active_rows){if(!take())return false;bool equal=!patterns.empty();if(equal){const auto old=patterns[patterns.size()-1].row;equal=b.raw_outside[size_t(raw_classes[size_t(old)])]==b.raw_outside[size_t(raw_classes[size_t(row)])];for(size_t l=0;equal&&l<leaves().size();++l){if(!take())return false;equal=raw_masks[size_t(old*leaves().size()+l)]==raw_masks[size_t(row*leaves().size()+l)];}}if(equal){if(!arithmetic(patterns[patterns.size()-1].weight,raw_weights[size_t(row)]))return false;}else if(!patterns.push({row,raw_weights[size_t(row)]},err))return false;}
  ogi::heap_sort_in_place(patterns.begin(),patterns.end(),[&](const pattern& a,const pattern& c){if(!take())return false;return a.weight!=c.weight?a.weight>c.weight:a.row<c.row;});if(halted)return false;
  report.active_patterns=patterns.size();word_count=(patterns.size()+63)/64;report.pattern_words=word_count;uint64_t leaf_cells{},node_cells{};
  if(!checked_mul(leaves().size(),4*word_count,leaf_cells)||!checked_mul(slots,4*word_count,node_cells)||leaf_cells>__SIZE_MAX__||node_cells>__SIZE_MAX__)return fail(err,errc::overflow,0,"native context mask plane overflows");
  if(!words.resize(size_t(word_count),err)||!column_weights.resize(patterns.size(),err)||!leaf_planes.resize(size_t(leaf_cells),err)||!outside_planes.resize(size_t(4*word_count),err)||!masks.resize(size_t(node_cells),err)||!trial_masks.resize(size_t(node_cells),err))return false;
  for(size_t c=0;c<patterns.size();++c){const auto p=patterns[c];const auto widx=c/64;const auto bit=uint64_t{1}<<(c%64);auto& meta=words[widx];if(!meta.valid)meta.uniform=p.weight;else if(meta.uniform!=p.weight)meta.uniform=0;meta.valid|=bit;column_weights[c]=p.weight;
    for(unsigned state=0;state<4;++state){if(b.raw_outside[size_t(raw_classes[size_t(p.row)])]&(1u<<state))outside_planes[size_t(state*word_count+widx)]|=bit;for(size_t l=0;l<leaves().size();++l){if(!take())return false;if(raw_masks[size_t(p.row*leaves().size()+l)]&(1u<<state))leaf_planes[size_t((l*4+state)*word_count+widx)]|=bit;}}
  }
  if(!costs.resize(size_t(slots),err)||!trial_costs.resize(size_t(slots),err)||!dirty.resize(size_t(slots),err)||!done.resize(size_t(slots),err)||!remaining.resize(size_t(slots),err)||!minimum.resize(size_t(slots),err)||!dirty_list.reserve(size_t(slots),err)||!queue.reserve(size_t(slots),err)||!pool.reserve(size_t(slots),err)||!key.reserve(size_t(slots*2),err)||!sort_children.reserve(size_t(slots),err))return false;
  report.multifurcation_exchange=limits.multifurcation_exchange;
  if(limits.multifurcation_exchange){
    report.engine=native_context_engine::full;
    limits.starts=1;
  }else{
    report.engine=limits.engine==native_context_engine::automatic?(leaves().size()<=50?native_context_engine::full:native_context_engine::incremental):limits.engine;
    limits.starts=limits.starts?limits.starts:(report.engine==native_context_engine::full?8:5);
  }
  limits.rounds=limits.rounds?limits.rounds:(report.engine==native_context_engine::full?20:12);if(limits.starts>native_context_max_starts)return fail(err,errc::invalid_graph,limits.starts,"native context starts exceed report capacity");report.requested_starts=limits.starts;report.random_starts=limits.starts-1;
  ogi::copy(identity,nodes.begin());owner.note_copy(slots*sizeof(local_node));if(!arithmetic(report.copy_bytes,slots*sizeof(local_node))||!initialize_cache())return false;
  if(current_score!=b.report.initial_score)return fail(err,errc::invalid_graph,current_score,"native context factorization disagrees with original whole-tree DP");best_score=current_score;best_root=root;
  ogi::copy(nodes,best_nodes.begin());owner.note_copy(slots*sizeof(local_node));if(!arithmetic(report.copy_bytes,slots*sizeof(local_node)))return false;
  report.initial_score=report.score=best_score;report.prepared=true;preparing=false;
  if(limits.outcomes.response_diversity){outcomes.initialize(*this);outcomes.remember_primary(*this,best_score,false);}
  finish.successful=true;return true;
}
}
