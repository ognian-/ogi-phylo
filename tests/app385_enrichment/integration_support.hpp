#pragma once
// App385 ORIGINAL. Public inspector transport and normal owned checkpoints.
// No current producer source, archive or numerical cache defines these keys.
#include "fixture.hpp"
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>

namespace app385_integration {
namespace t=app385;
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;

struct local_key { uint64_t words[126]{}; size_t count{}; };
inline bool equal(const local_key& a,const local_key& b) {
 return a.count==b.count&&!::memcmp(a.words,b.words,a.count*sizeof(uint64_t));
}
inline bool append(local_key& key,uint64_t word) noexcept {
 if(key.count==126)return false;key.words[key.count++]=word;return true;
}
inline bool append(local_key& key,const local_key& tail) noexcept {
 if(tail.count>126-key.count)return false;
 for(size_t n=0;n<tail.count;++n)key.words[key.count++]=tail.words[n];return true;
}
inline uint64_t smallest(const local_key& key) noexcept {
 uint64_t out=t::none;
 for(size_t n=0;n+1<key.count;n+=2)if(!key.words[n]&&key.words[n+1]<out)out=key.words[n+1];
 return out;
}
inline uint64_t members(const local_key& key) noexcept {
 uint64_t out{};for(size_t n=0;n+1<key.count;n+=2)if(!key.words[n]){
  if(key.words[n+1]>=64)return t::none;out|=uint64_t{1}<<key.words[n+1];
 }return out;
}

// Fixed bounded fixture storage is allocated BEFORE the read-only callback.
// Each bank contains exact complete local topologies, not response rows.
struct choices {
 static constexpr size_t capacity=512;
 memory_budget memory{8*t::mib};
 buffer<local_key> first{memory},second{memory};
 buffer<rs_conditional_chart_choice> first_coordinates{memory},second_coordinates{memory};
 uint64_t member_masks[2]{},port_words[2]{},words{};
 size_t count[2]{};uint64_t ordinal[2]{};bool complete{};
 error problem{};
 choices(){error e{};A385(first.resize(capacity,e)&&second.resize(capacity,e)&&first_coordinates.resize(capacity,e)&&second_coordinates.resize(capacity,e));}
 choices(const choices&)=delete;choices& operator=(const choices&)=delete;
 local_key& key(unsigned p,size_t n){return p?second[n]:first[n];}
 const local_key& key(unsigned p,size_t n)const{return p?second[n]:first[n];}
 rs_conditional_chart_choice& coordinate(unsigned p,size_t n){return p?second_coordinates[n]:first_coordinates[n];}
 const rs_conditional_chart_choice& coordinate(unsigned p,size_t n)const{return p?second_coordinates[n]:first_coordinates[n];}
 bool insert(unsigned p,const local_key& value,rs_conditional_chart_choice c) noexcept {
  for(size_t n=0;n<count[p];++n)if(equal(key(p,n),value))return true;
  if(count[p]==capacity)return false;key(p,count[p])=value;coordinate(p,count[p]++)=c;return true;
 }
 bool context(const rs_conditional_chart_builder& chart,uint64_t port,uint64_t partition,unsigned side,uint64_t context_id,local_key& out) noexcept {
  rs_conditional_context_metrics metric{};
  if(!chart.inspect_context(port,partition,side,context_id,metric,problem)||!metric.nodes||metric.nodes>63||metric.child_references||!metric.active_words_available||metric.active_words!=1)return false;
  rs_conditional_annotation nodes[63]{};unsigned references[63]{};uint8_t marks[63]{};uint64_t minima[63]{};
  for(uint64_t n=0;n<metric.nodes;++n){
   if(!chart.inspect_context_node(port,partition,side,context_id,n,nodes[n],problem))return false;
   const auto& v=nodes[n];
   if(v.kind==rs_conditional_annotation_kind::binary){if(v.left>=metric.nodes||v.right>=metric.nodes||v.left==v.right||++references[v.left]!=1||++references[v.right]!=1)return false;}
   else if(v.kind!=rs_conditional_annotation_kind::logical_leaf||v.value>=64)return false;
  }
  uint64_t root=t::none,roots{},reached{};
  for(uint64_t n=0;n<metric.nodes;++n)if(!references[n]){root=n;++roots;}
  if(roots!=1)return false;
  const auto visit=[&](auto&& self,uint64_t id)->bool {
   if(id>=metric.nodes||marks[id])return false;marks[id]=1;++reached;const auto& v=nodes[id];
   if(v.kind==rs_conditional_annotation_kind::logical_leaf)minima[id]=v.value;
   else {if(!self(self,v.left)||!self(self,v.right))return false;minima[id]=minima[v.left]<minima[v.right]?minima[v.left]:minima[v.right];}
   marks[id]=2;return true;
  };
  if(!visit(visit,root)||reached!=metric.nodes)return false;
  const auto emit=[&](auto&& self,uint64_t id)->bool {
   const auto& v=nodes[id];if(v.kind==rs_conditional_annotation_kind::logical_leaf)return append(out,0)&&append(out,v.value);
   const bool swap=minima[v.right]<minima[v.left];return append(out,1)&&append(out,0)&&self(self,swap?v.right:v.left)&&self(self,swap?v.left:v.right);
  };
  return emit(emit,root);
 }
 bool capture(const rs_conditional_chart_builder& chart) noexcept {
  complete=false;count[0]=count[1]=0;port_words[0]=port_words[1]=words=0;problem={};
  rs_conditional_chart_metrics aggregate{};
  if(!chart.inspect(aggregate,problem)||!aggregate.owner.ready||aggregate.owner.ports!=2||aggregate.mandatory_ports!=2||aggregate.optional_ports||!aggregate.active_words_available)return false;
  bool seen[2]{};
  for(uint64_t port=0;port<2;++port){
   rs_conditional_port_metrics pm{};if(!chart.inspect_port(port,pm,problem)||pm.role!=rs_conditional_port_role::mandatory||pm.parent!=t::none||!pm.active_words_available)return false;
   uint64_t mask{},previous{};
   for(uint64_t n=0;n<pm.leaves;++n){uint64_t rank{};if(!chart.inspect_member(port,n,rank,problem)||rank>=64||(n&&rank<=previous))return false;mask|=uint64_t{1}<<rank;previous=rank;}
   unsigned selected=mask==member_masks[0]?0:mask==member_masks[1]?1:2;if(selected==2||seen[selected])return false;seen[selected]=true;ordinal[selected]=port;
   for(uint64_t partition=0;partition<pm.partitions;++partition){
    rs_conditional_partition_metrics p{};if(!chart.inspect_partition(port,partition,p,problem)||!p.active_words_available)return false;
    uint64_t product{};if(!checked_mul(p.slot_contexts[0],p.slot_contexts[1],product)||product!=p.active_words||!checked_add(port_words[selected],product,port_words[selected]))return false;
    uint64_t slot_masks[2]{};
    for(unsigned side=0;side<2;++side)for(uint64_t n=0;n<p.slot_leaves[side];++n){uint64_t rank{};if(!chart.inspect_partition_member(port,partition,side,n,rank,problem)||rank>=64)return false;slot_masks[side]|=uint64_t{1}<<rank;}
    if((slot_masks[0]&slot_masks[1])||(slot_masks[0]|slot_masks[1])!=mask)return false;
    for(uint64_t left=0;left<p.slot_contexts[0];++left)for(uint64_t right=0;right<p.slot_contexts[1];++right){
     local_key a{},b{},whole{};
     if(!context(chart,port,partition,0,left,a)||!context(chart,port,partition,1,right,b)||members(a)!=slot_masks[0]||members(b)!=slot_masks[1])return false;
     if(!append(whole,1)||!append(whole,0))return false;
     const bool swap=smallest(b)<smallest(a);if(!append(whole,swap?b:a)||!append(whole,swap?a:b)||!insert(selected,whole,{port,partition,left,right}))return false;
    }
   }
   if(port_words[selected]!=pm.active_words||!count[selected])return false;
  }
  if(!seen[0]||!seen[1]||!checked_mul(port_words[0],port_words[1],words)||words!=aggregate.active_words)return false;
  complete=true;return true;
 }
};
inline void bind(choices& out,const t::literal& original){for(unsigned p=0;p<2;++p)out.member_masks[p]=t::members(original.whole,original.part_roots[p]);A385(out.member_masks[0]&&out.member_masks[1]&&!(out.member_masks[0]&out.member_masks[1]));}
inline void capture(const rs_local_domain& owner,const t::literal& original,choices& out){bind(out,original);error e{};const auto* chart=owner.language_view(e);A385(chart&&out.capture(*chart)&&out.complete);}
struct callback_request {choices* output{};uint64_t calls{};bool copied{};};
inline void copy_choices(void* raw,const rs_conditional_chart_builder& chart) noexcept {auto& request=*static_cast<callback_request*>(raw);++request.calls;request.copied=request.output->capture(chart);}
inline void capture(workspace& w,rs_local_domain_handle owner,const t::literal& original,choices& out){bind(out,original);error e{};callback_request request{&out};A385(w.inspect_rs_local_domain_language_view(owner,&request,copy_choices,e)&&request.calls==1&&request.copied&&out.complete);}
inline bool contains(const choices& bank,unsigned port,const local_key& key){for(size_t n=0;n<bank.count[port];++n)if(equal(bank.key(port,n),key))return true;return false;}
inline void subset(const choices& old,const choices& fresh){A385(old.complete&&fresh.complete);for(unsigned p=0;p<2;++p){A385(old.member_masks[p]==fresh.member_masks[p]);for(size_t n=0;n<old.count[p];++n)A385(contains(fresh,p,old.key(p,n)));}}
inline void same(const choices& a,const choices& b){subset(a,b);subset(b,a);A385(a.count[0]==b.count[0]&&a.count[1]==b.count[1]&&a.port_words[0]==b.port_words[0]&&a.port_words[1]==b.port_words[1]&&a.words==b.words);}
inline t::tree assemble(const t::literal& original,const local_key& first,const local_key& second){
 t::tree out{};out.leaves=out.count=original.whole.leaves;
 for(unsigned l=0;l<out.leaves;++l)out.nodes[l].leaf=int(l);
 const uint64_t masks[]{t::members(original.whole,original.part_roots[0]),t::members(original.whole,original.part_roots[1])};
 const auto read=[&](const local_key& key)->int {
  size_t at{};const auto visit=[&](auto&& self)->int {
   A385(at+2<=key.count);const auto tag=key.words[at++],value=key.words[at++];
   if(!tag){A385(value<out.leaves);return int(value);}A385(tag==1&&!value);
   const auto a=self(self),b=self(self);return t::join(out,a,b);
  };const auto root=visit(visit);A385(at==key.count);return root;
 };
 const auto replace=[&](auto&& self,int at)->int {
  const auto mask=t::members(original.whole,at);if(mask==masks[0])return read(first);if(mask==masks[1])return read(second);
  const auto& node=original.whole.nodes[at];return node.leaf>=0?node.leaf:t::join(out,self(self,node.left),self(self,node.right));
 };
 out.root=replace(replace,original.whole.root);A385(out.count==2*out.leaves-1);return out;
}
inline bool matches(const t::key& a,const local_key& b){return a.count==b.count&&!::memcmp(a.words,b.words,a.count*sizeof(uint64_t));}
// The inspector keys are reconstructed in the fixed outside skeleton and
// independently scored. Native display additionally checks every actual word.
inline uint64_t verify_choices(const choices& bank,const t::literal& original,const rs_local_domain* owner=nullptr,bool protections=true){
 A385(bank.complete&&bank.count[0]&&bank.count[1]);uint64_t minimum=t::none;
 const auto baseline=app385_oracle::whole(original.whole,original.input);
 error e{};const rs_conditional_chart_builder* chart=owner?owner->language_view(e):nullptr;A385(!owner||chart);
 t::row neutral_rows[2][app385_oracle::max_patterns]{};
 for(size_t a=0;a<bank.count[0];++a)for(size_t b=0;b<bank.count[1];++b){
  const auto whole=assemble(original,bank.key(0,a),bank.key(1,b));
  const auto truth=app385_oracle::whole(whole,original.input);A385(truth.total!=t::none&&truth.ua!=t::none);
  if(truth.total<minimum)minimum=truth.total;
  for(unsigned p=0;p<2;++p){const auto at=t::find(whole,bank.member_masks[p]);const auto key=t::canonical(whole,at);A385(matches(key,bank.key(p,p?b:a)));if(protections)t::find(whole,t::members(original.whole,original.protected_roots[p]));
   if(original.neutral)for(unsigned pattern=0;pattern<original.input.patterns;++pattern){const auto row=app385_oracle::inside(whole,original.input,pattern,at);if(!a&&!b)neutral_rows[p][pattern]=row;for(unsigned state=0;state<4;++state)A385(row.cost[state]==neutral_rows[p][pattern].cost[state]);}
  }
  if(original.neutral)A385(truth.total==baseline.total&&truth.ua==baseline.ua);
  if(chart){memory_budget output{64*t::mib},scratch{64*t::mib};{
   rs_fold displayed{};rs_conditional_chart_choice word[2]{};word[bank.ordinal[0]]=bank.coordinate(0,a);word[bank.ordinal[1]]=bank.coordinate(1,b);rs_conditional_chart_query_metrics report{};
   A385(chart->display(word,2,displayed,{.memory=&output},scratch,t::calls(),report,e)&&report.completed&&report.verified);
   const auto actual=t::verify(displayed,original);const auto actual_tree=t::snapshot(displayed);
   A385(actual.total==truth.total&&actual.ua==truth.ua&&t::equal(t::canonical(actual_tree,actual_tree.root),t::canonical(whole,whole.root)));
  }A385(!output.current()&&!scratch.current());}
 }
 return minimum;
}
inline uint64_t port(const rs_local_domain& owner,const t::literal& original,unsigned which){choices current{};capture(owner,original,current);return current.ordinal[which];}
inline uint64_t port(workspace& w,rs_local_domain_handle owner,const t::literal& original,unsigned which){choices current{};capture(w,owner,original,current);return current.ordinal[which];}

inline void trial_cells(const rs_local_trial_accounting& v,uint64_t (&out)[5]){out[0]=v.acquisition_trials;out[1]=v.refinement_candidates;out[2]=v.refinement_seed_evaluations;out[3]=v.joint_trials;out[4]=v.joint_ceiling;}
inline void summary_cells(const rs_local_enrichment_summary& s,uint64_t (&out)[19]){
 const uint64_t v[]{uint64_t(s.bound),s.policy.max_rounds,s.policy.max_objectives,s.policy.max_cells,s.policy.max_retained,s.attempts,s.finished,s.failures,s.work,s.ordinary_objectives,s.ordinary_cells,s.context_objectives,s.captured,s.admitted,s.new_contexts,s.last_port,s.input_revision,s.result_revision,uint64_t(s.stop)};
 for(unsigned n=0;n<19;++n)out[n]=v[n];
}
inline void same(const rs_local_enrichment_summary& a,const rs_local_enrichment_summary& b){uint64_t x[19]{},y[19]{};summary_cells(a,x);summary_cells(b,y);A385(!::memcmp(x,y,sizeof x));}
inline void same(const rs_local_trial_accounting& a,const rs_local_trial_accounting& b){uint64_t x[5]{},y[5]{};trial_cells(a,x);trial_cells(b,y);A385(!::memcmp(x,y,sizeof x));}
inline rs_local_domain_metrics inspect(workspace& w,rs_local_domain_handle h){resident_rs_local_domain_report r{};error e{};A385(w.inspect_rs_local_domain(h,r,e));return r.domain;}
inline rs_local_enrichment_summary summary(workspace& w,rs_local_domain_handle h){rs_local_enrichment_summary s{};error e{};A385(w.inspect_rs_local_enrichment(h,s,e));return s;}
inline rs_local_trial_accounting trials(const rs_local_domain& owner){rs_local_trial_accounting out{};error e{};A385(owner.inspect_trials(out,e));return out;}
inline rs_local_trial_accounting trials(workspace& w,rs_local_domain_handle owner){rs_local_trial_accounting out{};error e{};A385(w.inspect_rs_local_domain_trials(owner,out,e));return out;}
inline const rs_fold& view(workspace& w,rs_fold_handle h){error e{};const auto* out=w.rs_fold_view(h,e);A385(out);return *out;}
inline void domain_cells(const rs_local_domain_metrics& m,uint64_t (&out)[22]){
 const uint64_t v[]{m.revision,m.leaves,m.sites,m.classes,m.ports,m.partitions,m.contexts,m.logical_local_entries,m.loci,m.moves,m.starts,m.adoptions,m.next_rng,m.score,m.ua,m.allowances.work_limit,m.allowances.work_spent,m.allowances.persistence_limit,m.allowances.persistence_spent,m.changed_parts,m.new_contexts,m.no_change};
 for(unsigned n=0;n<22;++n)out[n]=v[n];
}
inline void same_domain(const rs_local_domain_metrics& a,const rs_local_domain_metrics& b){uint64_t x[22]{},y[22]{};domain_cells(a,x);domain_cells(b,y);A385(!::memcmp(x,y,sizeof x));}
inline constexpr uint64_t held_rounds=7;
inline rs_local_enrichment_limits finite(){auto out=t::limits();out.cumulative.max_rounds=held_rounds;return out;}
using refusal_classifier=bool(*)(const error&);
inline bool stale_ordinary_mismatch(const error& failure){return failure.code==errc::invalid_graph&&failure.message&&!::strcmp(failure.message,"ordinary bridge clade topology differs");}
struct refusal_observation {
 bool attempted{},finished{},published{},cancelled{},stale{};
 uint64_t work{},ordinary_objectives{},ordinary_cells{},context_objectives{},captured{},admitted{},new_contexts{};
};
inline void narrowed(const rs_local_enrichment_summary& before,const rs_local_enrichment_summary& after,rs_local_enrichment_policy requested){
 const auto minimum=[](uint64_t a,uint64_t b){return a<b?a:b;};
 const auto previous=before.bound?before.policy:requested;
 A385(after.bound&&after.policy.max_rounds==minimum(previous.max_rounds,requested.max_rounds)&&after.policy.max_objectives==minimum(previous.max_objectives,requested.max_objectives)&&after.policy.max_cells==minimum(previous.max_cells,requested.max_cells)&&after.policy.max_retained==minimum(previous.max_retained,requested.max_retained));
}
inline void enrichment_available(const rs_local_domain_metrics& owner,const rs_local_enrichment_summary& history,rs_local_enrichment_limits requested,bool admit_round=true){
 const auto minimum=[](uint64_t a,uint64_t b){return a<b?a:b;};const auto old=history.bound?history.policy:requested.cumulative;
 const auto rounds=minimum(old.max_rounds,requested.cumulative.max_rounds),objectives=minimum(old.max_objectives,requested.cumulative.max_objectives),cells=minimum(old.max_cells,requested.cumulative.max_cells),retained=minimum(old.max_retained,requested.cumulative.max_retained);
 A385(owner.allowances.work_spent<=owner.allowances.work_limit&&requested.kernel.work.max_work&&requested.kernel.work.max_work<=owner.allowances.work_limit-owner.allowances.work_spent);
 A385((admit_round?history.attempts<rounds:history.attempts==rounds)&&history.ordinary_objectives<objectives&&history.ordinary_cells<cells&&history.captured<=retained&&t::add(requested.neutral,requested.improving)<=retained-history.captured);
}
// Native reports provide each physical index component. An authored caller may
// instead supply a total observed through typed cumulative before/after history
// when its public call record does not print the individual physical cells.
inline void paid_refusal_observed(const rs_local_domain_metrics& before,const rs_local_domain_metrics& after,
 const rs_local_enrichment_summary& before_history,const rs_local_enrichment_summary& after_history,
 const rs_local_trial_accounting& before_J,const rs_local_trial_accounting& after_J,
 refusal_observation call,rs_local_enrichment_limits requested,uint64_t selected_port,
 const error& failure,refusal_classifier intended){
 A385(intended&&intended(failure)&&!call.finished&&!call.published&&!call.cancelled&&!call.admitted&&!call.new_contexts);same(before_J,after_J);
 auto expected=before;expected.allowances.work_spent=t::add(expected.allowances.work_spent,call.work);same_domain(expected,after);
 A385(after.ready==before.ready&&after.retained==before.retained&&after.legacy_donors==before.legacy_donors&&after.carrier_handles==before.carrier_handles&&after.whole_backings==before.whole_backings&&after.outside_projections==before.outside_projections&&after.retired_ports==before.retired_ports&&after.retired_contexts==before.retired_contexts&&after.allowances.work_spent<=after.allowances.work_limit);
 if(!call.attempted){A385(!call.work&&!call.ordinary_objectives&&!call.ordinary_cells&&!call.context_objectives&&!call.captured);same(before_history,after_history);return;}
 A385(call.work&&selected_port<before.ports);narrowed(before_history,after_history,requested.cumulative);
 A385(after_history.attempts==t::add(before_history.attempts,1)&&after_history.finished==before_history.finished&&after_history.failures==t::add(before_history.failures,1)&&after_history.work==t::add(before_history.work,call.work));
 A385(after_history.attempts==t::add(after_history.finished,after_history.failures)&&after_history.ordinary_objectives==t::add(before_history.ordinary_objectives,call.ordinary_objectives)&&after_history.ordinary_cells==t::add(before_history.ordinary_cells,call.ordinary_cells)&&after_history.context_objectives==t::add(before_history.context_objectives,call.context_objectives)&&after_history.captured==t::add(before_history.captured,call.captured));
 A385(after_history.admitted==before_history.admitted&&after_history.new_contexts==before_history.new_contexts&&after_history.last_port==selected_port&&after_history.input_revision==before.revision&&after_history.result_revision==after.revision&&after_history.stop==rs_local_enrichment_stop::invalid);
}
inline void paid_refusal(const rs_local_domain_metrics& before,const rs_local_domain_metrics& after,
 const rs_local_enrichment_summary& before_history,const rs_local_enrichment_summary& after_history,
 const rs_local_trial_accounting& before_J,const rs_local_trial_accounting& after_J,
 const rs_local_enrichment_metrics& call,rs_local_enrichment_limits requested,uint64_t selected_port,
 const error& failure,refusal_classifier intended){
 const auto& index=call.ordinary.index;
 const refusal_observation observed{call.attempted,call.finished,call.published,call.cancelled,call.stale,call.work,t::add(uint64_t(index.serial_baseline_objective),index.sparse_trial_objectives),t::add(t::add(index.baseline_node_site_cells,index.baseline_edge_site_cells),t::add(index.node_site_cells,index.edge_site_cells)),call.context_objectives,call.captured,call.admitted,call.new_contexts};
 paid_refusal_observed(before,after,before_history,after_history,before_J,after_J,observed,requested,selected_port,failure,intended);
 if(call.attempted)same(after_history,call.summary);
 if(call.domain.ready)same_domain(after,call.domain);
}
inline void accounting(const rs_local_domain_metrics& before,const rs_local_domain_metrics& after,const rs_local_enrichment_metrics& call,const rs_local_trial_accounting& old_j,const rs_local_trial_accounting& new_j){
 same(old_j,new_j);A385(call.attempted&&call.finished&&!call.cancelled&&call.work&&after.allowances.work_spent==t::add(before.allowances.work_spent,call.work));
 A385(after.score==before.score&&after.ua==before.ua&&after.moves==before.moves&&after.starts==before.starts&&after.loci==before.loci&&after.adoptions==before.adoptions&&after.next_rng==before.next_rng&&after.allowances.persistence_spent==before.allowances.persistence_spent);
 A385(call.summary.bound&&call.summary.policy.max_rounds==held_rounds&&call.summary.last_port<2&&call.summary.result_revision==after.revision&&call.summary.input_revision==before.revision);
 A385(call.context_objectives>=call.captured&&call.admitted<=call.captured&&call.published==(call.admitted!=0));
}
struct io_roles {memory_budget writer{256*t::mib},raw{64*t::mib},fold{64*t::mib},io{64*t::mib};rs_checkpoint_budgets budgets(memory_budget& query){return {&writer,&raw,&fold,&query};}bool empty()const{return !writer.current()&&!raw.current()&&!fold.current()&&!io.current();}};
inline void checkpoint(rs_local_domain& owner,const char* path,t::roles& memory){io_roles io{};rs_local_domain_persistence_metrics report{};error e{};A385(owner.checkpoint(path,io.budgets(memory.scratch),io.io,t::persistence(),report,e)&&report.published&&io.empty());}
inline uint64_t restore(rs_local_domain& owner,const char* path,t::roles& memory){io_roles io{};rs_local_domain_persistence_metrics report{};uint64_t extra{};error e{};A385(owner.restore(path,memory.budgets(),memory.output(),io.budgets(memory.scratch),io.io,t::persistence(),extra,report,e)&&report.restored&&extra==report.work&&io.empty());return extra;}

inline void write_exact(FILE* f,const void* data,size_t size){A385(::fwrite(data,1,size,f)==size);}
inline void read_exact(FILE* f,void* data,size_t size){A385(::fread(data,1,size,f)==size);}
inline void write_choices(FILE* f,const choices& bank){write_exact(f,bank.member_masks,sizeof bank.member_masks);write_exact(f,bank.port_words,sizeof bank.port_words);write_exact(f,&bank.words,sizeof bank.words);for(unsigned p=0;p<2;++p){uint64_t count=bank.count[p];write_exact(f,&count,sizeof count);for(size_t n=0;n<bank.count[p];++n){const auto& key=bank.key(p,n);uint64_t words=key.count;write_exact(f,&words,sizeof words);write_exact(f,key.words,key.count*sizeof(uint64_t));}}}
inline void read_choices(FILE* f,choices& bank){read_exact(f,bank.member_masks,sizeof bank.member_masks);read_exact(f,bank.port_words,sizeof bank.port_words);read_exact(f,&bank.words,sizeof bank.words);for(unsigned p=0;p<2;++p){uint64_t count{};read_exact(f,&count,sizeof count);A385(count<=choices::capacity);bank.count[p]=size_t(count);for(size_t n=0;n<bank.count[p];++n){uint64_t words{};read_exact(f,&words,sizeof words);A385(words<=126);bank.key(p,n).count=size_t(words);read_exact(f,bank.key(p,n).words,size_t(words)*sizeof(uint64_t));}}bank.complete=true;}
inline void query_cells(const rs_local_query_summary& q,uint64_t (&out)[27]){const auto& r=q.last;const uint64_t v[]{q.attempts,q.finished,q.failures,q.adoptions,q.work,r.ordinal,r.input_revision,r.result_revision,r.loci,r.before_work,r.after_work,r.work,r.before_total,r.before_ua,r.after_total,r.after_ua,r.candidate_total,r.candidate_ua,r.rank,uint64_t(r.outcome),uint64_t(r.stop),uint64_t(r.verified),uint64_t(r.rank_available),uint64_t(r.search_completed),uint64_t(r.optimal),uint64_t(r.adopted),uint64_t(r.cancelled)};for(unsigned n=0;n<27;++n)out[n]=v[n];}
struct manifest {uint64_t neutral{},domain[22]{},enrichment[19]{},trials[5]{},query[27]{};};
inline manifest expected(const rs_local_domain& owner,bool neutral){manifest out{};out.neutral=neutral;domain_cells(t::inspect(owner),out.domain);summary_cells(t::summary(owner),out.enrichment);trial_cells(trials(owner),out.trials);rs_local_query_summary q{};error e{};A385(owner.inspect_query(q,e));query_cells(q,out.query);return out;}
inline void save_manifest(const char* path,const manifest& value,const choices& bank){FILE* f=::fopen(path,"wb");A385(f);write_exact(f,&value,sizeof value);write_choices(f,bank);A385(::fclose(f)==0);}
inline manifest load_manifest(const char* path,choices& bank){FILE* f=::fopen(path,"rb");A385(f);manifest out{};read_exact(f,&out,sizeof out);read_choices(f,bank);A385(::fgetc(f)==EOF&&::fclose(f)==0);return out;}
inline void new_process(const char* executable,const char* archive,const char* expected){const pid_t pid=::fork();A385(pid>=0);if(!pid){::execlp(executable,executable,"--restore",archive,expected,static_cast<char*>(nullptr));::_exit(127);}int status{};pid_t waited{};do{waited=::waitpid(pid,&status,0);}while(waited<0&&errno==EINTR);A385(waited==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0);}
} // namespace app385_integration
