#pragma once
// App384 ORIGINAL owned metadata and inspection-only exact language snapshots.
#include "integration_support.hpp"
namespace app384_language_observation {
namespace t=app384;namespace i=app384_integration;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
inline void same(const rs_conditional_chart_metrics& a,const rs_conditional_chart_metrics& b){
 const uint64_t x[]{a.owner.version,a.owner.donors,a.owner.ports,a.owner.partitions,a.owner.options,a.owner.compiled_nodes,a.owner.compiled_partitions,a.owner.compiled_slots,a.owner.compiled_alternatives,a.owner.domain_current_bytes,a.owner.domain_peak_bytes,uint64_t(a.owner.ready),a.mandatory_ports,a.optional_ports,a.active_words,uint64_t(a.active_words_available)};
 const uint64_t y[]{b.owner.version,b.owner.donors,b.owner.ports,b.owner.partitions,b.owner.options,b.owner.compiled_nodes,b.owner.compiled_partitions,b.owner.compiled_slots,b.owner.compiled_alternatives,b.owner.domain_current_bytes,b.owner.domain_peak_bytes,uint64_t(b.owner.ready),b.mandatory_ports,b.optional_ports,b.active_words,uint64_t(b.active_words_available)};
 for(unsigned n=0;n<sizeof(x)/sizeof(x[0]);++n)A384(x[n]==y[n]);
}
inline void same(const rs_conditional_port_metrics& a,const rs_conditional_port_metrics& b){
 const uint64_t x[]{a.ordinal,a.carrier_preorder,a.carrier_cut,a.parent,a.depth,a.leaves,uint64_t(a.role),a.partitions,a.local_selectors,a.active_words,a.family_revision,a.compiled_revision,uint64_t(a.active_words_available)};
 const uint64_t y[]{b.ordinal,b.carrier_preorder,b.carrier_cut,b.parent,b.depth,b.leaves,uint64_t(b.role),b.partitions,b.local_selectors,b.active_words,b.family_revision,b.compiled_revision,uint64_t(b.active_words_available)};
 for(unsigned n=0;n<sizeof(x)/sizeof(x[0]);++n)A384(x[n]==y[n]);
}
inline void same_query(const rs_local_query_summary& a,const rs_local_query_summary& b){
 const auto& p=a.last;const auto& q=b.last;
 const uint64_t x[]{a.attempts,a.finished,a.failures,a.adoptions,a.work,p.ordinal,p.input_revision,p.result_revision,p.loci,p.before_work,p.after_work,p.work,p.before_total,p.before_ua,p.after_total,p.after_ua,p.candidate_total,p.candidate_ua,p.rank,uint64_t(p.outcome),uint64_t(p.stop),uint64_t(p.verified),uint64_t(p.rank_available),uint64_t(p.search_completed),uint64_t(p.optimal),uint64_t(p.adopted),uint64_t(p.cancelled)};
 const uint64_t y[]{b.attempts,b.finished,b.failures,b.adoptions,b.work,q.ordinal,q.input_revision,q.result_revision,q.loci,q.before_work,q.after_work,q.work,q.before_total,q.before_ua,q.after_total,q.after_ua,q.candidate_total,q.candidate_ua,q.rank,uint64_t(q.outcome),uint64_t(q.stop),uint64_t(q.verified),uint64_t(q.rank_available),uint64_t(q.search_completed),uint64_t(q.optimal),uint64_t(q.adopted),uint64_t(q.cancelled)};
 for(unsigned n=0;n<sizeof(x)/sizeof(x[0]);++n)A384(x[n]==y[n]);
}
struct observed {rs_conditional_chart_metrics language{};rs_conditional_port_metrics port{};};
inline void failure_preserves(workspace& w,rs_local_domain_handle h){error e{};rs_conditional_chart_metrics language{{11,13,17,19,23,29,31,37,41,43,47,true},53,59,61,true};const auto original=language;A384(!w.inspect_rs_local_domain_language(h,language,e));app384_language_observation::same(original,language);rs_conditional_port_metrics port{67,71,73,79,83,89,rs_conditional_port_role::optional,97,101,103,107,109,true};const auto saved=port;A384(!w.inspect_rs_local_domain_language_port(h,0,port,e));app384_language_observation::same(saved,port);}
inline void unavailable_port(workspace& w,rs_local_domain_handle h,uint64_t ordinal){error e{};rs_conditional_port_metrics port{67,71,73,79,83,89,rs_conditional_port_role::optional,97,101,103,107,109,true};const auto before=port;A384(!w.inspect_rs_local_domain_language_port(h,ordinal,port,e));app384_language_observation::same(before,port);}
inline uint64_t preorder(const rs_fold& f,uint64_t wanted){uint64_t next{},answer=t::none;const auto walk=[&](auto&& self,uint64_t id)->void{if(id==wanted)answer=next;++next;const auto* node=f.node(id);A384(node);if(node->logical_leaf==t::none){A384(node->partition_count==1);const auto* partition=f.partition(node->partitions_begin);A384(partition&&partition->slot_count==2);for(unsigned side=0;side<2;++side){const auto* slot=f.slot(partition->slots_begin+side);A384(slot&&slot->alternative_count==1);self(self,f.alternative(slot->alternatives_begin));}}};walk(walk,f.root());A384(answer!=t::none&&next==f.node_count());return answer;}
inline observed inspect(workspace& w,rs_local_domain_handle h,memory_budget& main,const t::literal& original,uint64_t minimum_words=1,const rs_local_domain_handle* stale=nullptr,const rs_fold* current=nullptr){
 // Only an empty foreign workspace is needed for the foreign-owner guard.
 memory_budget foreign_memory{16*t::mib};workspace foreign{foreign_memory,t::options()};error e{};
 resident_rs_local_domain_report before{},after{};A384(w.inspect_rs_local_domain(h,before,e));rs_local_trial_accounting trials_before{},trials_after{};A384(w.inspect_rs_local_domain_trials(h,trials_before,e));rs_local_query_summary query_before{},query_after{};A384(w.inspect_rs_local_query(h,query_before,e));
 const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),bytes=main.current(),peak=main.peak();observed out{};A384(w.inspect_rs_local_domain_language(h,out.language,e)&&w.inspect_rs_local_domain_language_port(h,0,out.port,e));
 A384(out.language.owner.ready&&out.language.owner.ports==1&&out.language.mandatory_ports==1&&!out.language.optional_ports&&out.language.active_words_available&&out.language.active_words>=minimum_words);
 A384(out.port.ordinal==0&&out.port.role==rs_conditional_port_role::mandatory&&out.port.leaves==original.part.count&&out.port.parent==t::none&&out.port.depth==1&&out.port.partitions&&out.port.local_selectors&&out.port.active_words_available&&out.port.active_words==out.language.active_words);
 A384(out.port.carrier_cut!=t::none&&out.port.carrier_cut<2*before.domain.leaves-1&&out.port.carrier_preorder>0&&out.port.carrier_preorder<2*before.domain.leaves-1);
 for(unsigned n=0;n<64;++n){rs_conditional_chart_metrics language{};rs_conditional_port_metrics port{};A384(w.inspect_rs_local_domain_language(h,language,e)&&w.inspect_rs_local_domain_language_port(h,0,port,e));app384_language_observation::same(out.language,language);app384_language_observation::same(out.port,port);}
 app384_language_observation::failure_preserves(w,{});auto alien=h;alien.owner=&foreign;app384_language_observation::failure_preserves(w,alien);app384_language_observation::failure_preserves(foreign,h);if(stale)app384_language_observation::failure_preserves(w,*stale);app384_language_observation::unavailable_port(w,h,1);app384_language_observation::unavailable_port(w,h,t::none);
 if(current){const auto cut=t::cut(*current,original.part);A384(cut==out.port.carrier_cut&&app384_language_observation::preorder(*current,cut)==out.port.carrier_preorder);}
 A384(w.inspect_rs_local_domain(h,after,e)&&w.inspect_rs_local_domain_trials(h,trials_after,e)&&w.inspect_rs_local_query(h,query_after,e));i::same(before.domain,after.domain);i::same(trials_before,trials_after);app384_language_observation::same_query(query_before,query_after);
 for(unsigned n=0;n<8;++n){const auto& a=before.budgets[n];const auto& b=after.budgets[n];A384(a.limit_bytes==b.limit_bytes&&a.current_bytes==b.current_bytes&&a.peak_bytes==b.peak_bytes&&a.scratch_peak_bytes==b.scratch_peak_bytes&&a.allocations==b.allocations&&a.tracked_copy_bytes==b.tracked_copy_bytes);}A384(main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==bytes&&main.peak()==peak);
 return out;
}
inline void same_shape(const observed& a,const observed& b){A384(a.language.owner.ports==b.language.owner.ports&&a.language.mandatory_ports==b.language.mandatory_ports&&a.language.optional_ports==b.language.optional_ports&&a.language.active_words_available==b.language.active_words_available&&a.language.active_words==b.language.active_words&&a.port.parent==b.port.parent&&a.port.depth==b.port.depth&&a.port.leaves==b.port.leaves&&a.port.role==b.port.role&&a.port.partitions==b.port.partitions&&a.port.local_selectors==b.port.local_selectors&&a.port.active_words_available==b.port.active_words_available&&a.port.active_words==b.port.active_words);}

/* Caller-owned bounded snapshot. The callback writes preallocated values only:
   every builder/view reference ends with that invocation. */
struct context_choice {size_t offset{},words{};};
struct partition_choice {size_t members_at[2]{},members_count[2]{},contexts_at[2]{},contexts_count[2]{};};
struct exact_snapshot {
 static constexpr size_t capacity=uint64_t{1}<<19,max_partitions=16,max_contexts=64;
 memory_budget memory{16*t::mib};buffer<uint64_t> raw{memory},values{memory};
 size_t raw_count{},value_count{},member_at{},member_count{},partition_count{},context_count{};
 partition_choice partitions[max_partitions]{};context_choice contexts[max_contexts]{};
 bool complete{};uint64_t words{};error problem{};
 exact_snapshot(){error e{};A384(raw.resize(capacity,e)&&values.resize(capacity,e));}
 exact_snapshot(const exact_snapshot&)=delete;exact_snapshot& operator=(const exact_snapshot&)=delete;
 bool put(uint64_t value,size_t limit) noexcept {if(raw_count>=limit||raw_count>=capacity)return false;raw[raw_count++]=value;return true;}
 bool value(uint64_t item) noexcept {if(value_count>=capacity)return false;values[value_count++]=item;return true;}
 bool raw_values(const uint64_t* data,size_t count,size_t limit) noexcept {for(size_t n=0;n<count;++n)if(!put(data[n],limit))return false;return true;}
 bool capture(const rs_conditional_chart_builder& chart,size_t limit=capacity) noexcept {
  complete=false;raw_count=value_count=member_count=partition_count=context_count=0;words=0;problem={};
  rs_conditional_chart_metrics aggregate{};if(!chart.inspect(aggregate,problem))return false;
  const auto& a=aggregate.owner;const uint64_t summary[]{a.version,a.donors,a.ports,a.partitions,a.options,a.compiled_nodes,a.compiled_partitions,a.compiled_slots,a.compiled_alternatives,a.domain_current_bytes,a.domain_peak_bytes,uint64_t(a.ready),aggregate.mandatory_ports,aggregate.optional_ports,aggregate.active_words,uint64_t(aggregate.active_words_available)};
  if(!raw_values(summary,sizeof(summary)/sizeof(summary[0]),limit)||!a.ready||a.ports!=1||aggregate.mandatory_ports!=1||aggregate.optional_ports||!aggregate.active_words_available)return false;
  rs_conditional_port_metrics port{};if(!chart.inspect_port(0,port,problem))return false;
  const uint64_t port_values[]{port.ordinal,port.carrier_preorder,port.carrier_cut,port.parent,port.depth,port.leaves,uint64_t(port.role),port.partitions,port.local_selectors,port.active_words,port.family_revision,port.compiled_revision,uint64_t(port.active_words_available)};
  if(!raw_values(port_values,sizeof(port_values)/sizeof(port_values[0]),limit)||port.role!=rs_conditional_port_role::mandatory||port.parent!=t::none||port.depth!=1||port.leaves>t::max_leaves||port.partitions>max_partitions||!port.active_words_available||port.active_words!=aggregate.active_words)return false;
  member_at=value_count;member_count=size_t(port.leaves);
  uint64_t previous{};
  for(size_t n=0;n<member_count;++n){uint64_t rank{};if(!chart.inspect_member(0,n,rank,problem)||rank>=t::max_leaves||(n&&rank<=previous)||!put(rank,limit)||!value(rank))return false;previous=rank;}
  partition_count=size_t(port.partitions);
  for(size_t p=0;p<partition_count;++p){
   rs_conditional_partition_metrics part{};if(!chart.inspect_partition(0,p,part,problem))return false;
   const uint64_t part_values[]{part.ordinal,part.slot_leaves[0],part.slot_leaves[1],part.slot_contexts[0],part.slot_contexts[1],part.active_words,uint64_t(part.active_words_available)};
   if(!raw_values(part_values,sizeof(part_values)/sizeof(part_values[0]),limit)||!part.active_words_available)return false;
   auto& out=partitions[p];out={};
   uint64_t product{};if(!checked_mul(part.slot_contexts[0],part.slot_contexts[1],product)||!checked_add(words,product,words)||part.active_words!=product)return false;
   for(unsigned side=0;side<2;++side){
    if(part.slot_leaves[side]>t::max_leaves||part.slot_contexts[side]>max_contexts-context_count)return false;
    out.members_at[side]=value_count;out.members_count[side]=size_t(part.slot_leaves[side]);out.contexts_at[side]=context_count;out.contexts_count[side]=size_t(part.slot_contexts[side]);
    previous=0;
    for(size_t n=0;n<out.members_count[side];++n){uint64_t rank{};if(!chart.inspect_partition_member(0,p,side,n,rank,problem)||rank>=t::max_leaves||(n&&rank<=previous)||!put(rank,limit)||!value(rank))return false;previous=rank;}
    for(size_t c=0;c<out.contexts_count[side];++c){
     rs_conditional_context_metrics metric{};if(!chart.inspect_context(0,p,side,c,metric,problem))return false;
     const uint64_t context_values[]{metric.ordinal,metric.first_source,metric.source_preorder,metric.nodes,metric.child_references,metric.active_words,uint64_t(metric.active_words_available)};
     if(!raw_values(context_values,sizeof(context_values)/sizeof(context_values[0]),limit)||!metric.nodes||metric.nodes>t::max_nodes||metric.child_references||!metric.active_words_available||metric.active_words!=1)return false;
     rs_conditional_annotation nodes[t::max_nodes]{};uint8_t references[t::max_nodes]{},mark[t::max_nodes]{};uint64_t minima[t::max_nodes]{};bool leaves[t::max_leaves]{};
     for(size_t n=0;n<metric.nodes;++n){
      if(!chart.inspect_context_node(0,p,side,c,n,nodes[n],problem))return false;
      const auto& node=nodes[n];const uint64_t annotation[]{uint64_t(node.kind),node.value,node.left,node.right};
      if(!raw_values(annotation,4,limit))return false;
      if(node.kind==rs_conditional_annotation_kind::binary){if(node.left>=metric.nodes||node.right>=metric.nodes||node.left==node.right||++references[node.left]!=1||++references[node.right]!=1)return false;}
      else if(node.kind==rs_conditional_annotation_kind::logical_leaf){if(node.value>=t::max_leaves||leaves[node.value])return false;leaves[node.value]=true;}
      else return false; // This sole declared port has no nested references.
     }
     size_t root=t::max_nodes,roots{};
     for(size_t n=0;n<metric.nodes;++n)if(!references[n]){root=n;++roots;}
     if(roots!=1)return false;
     size_t reached{},leaf_count{};
     const auto visit=[&](auto&& self,size_t id)->bool{
      if(id>=metric.nodes||mark[id])return false;mark[id]=1;++reached;const auto& node=nodes[id];
      if(node.kind==rs_conditional_annotation_kind::logical_leaf){minima[id]=node.value;++leaf_count;}
      else{if(!self(self,size_t(node.left))||!self(self,size_t(node.right)))return false;minima[id]=minima[node.left]<minima[node.right]?minima[node.left]:minima[node.right];}
      mark[id]=2;return true;
     };
     if(!visit(visit,root)||reached!=metric.nodes||leaf_count!=out.members_count[side])return false;
     for(size_t n=0;n<out.members_count[side];++n)if(!leaves[values[out.members_at[side]+n]])return false;
     auto& choice=contexts[context_count++];choice.offset=value_count;
     const auto emit=[&](auto&& self,size_t id)->bool{
      const auto& node=nodes[id];if(node.kind==rs_conditional_annotation_kind::logical_leaf)return value(0)&&value(node.value);
      const bool swap=minima[node.right]<minima[node.left];return value(1)&&value(0)&&self(self,size_t(swap?node.right:node.left))&&self(self,size_t(swap?node.left:node.right));
     };
     if(!emit(emit,root))return false;choice.words=value_count-choice.offset;
    }
   }
  }
  if(words!=port.active_words)return false;complete=true;return true;
 }
};
struct view_context {exact_snapshot* stage{};uint64_t calls{};size_t limit{exact_snapshot::capacity};bool accepted{};};
inline void copy_view(void* opaque,const rs_conditional_chart_builder& chart) noexcept {auto& request=*static_cast<view_context*>(opaque);++request.calls;request.accepted=request.stage->capture(chart,request.limit);}
inline void direct(const rs_local_domain& owner,exact_snapshot& out){error e{};const auto* chart=owner.language_view(e);const bool copied=chart&&out.capture(*chart);if(!copied)::fprintf(stderr,"App384 native inspection snapshot error=%u message=%s raw=%llu values=%llu partitions=%llu contexts=%llu\n",unsigned(out.problem.code),out.problem.message,(unsigned long long)out.raw_count,(unsigned long long)out.value_count,(unsigned long long)out.partition_count,(unsigned long long)out.context_count);A384(copied&&out.complete);}
inline void raw_equal(const exact_snapshot& a,const exact_snapshot& b){A384(a.complete&&b.complete&&a.raw_count==b.raw_count&&!::memcmp(a.raw.data(),b.raw.data(),a.raw_count*sizeof(uint64_t)));}
inline bool sequence(const exact_snapshot& a,size_t at,const exact_snapshot& b,size_t bt,size_t count){return !::memcmp(a.values.data()+at,b.values.data()+bt,count*sizeof(uint64_t));}
inline bool side_equal(const exact_snapshot& a,const partition_choice& x,unsigned side,const exact_snapshot& b,const partition_choice& y,unsigned other){
 if(x.members_count[side]!=y.members_count[other]||x.contexts_count[side]!=y.contexts_count[other]||!sequence(a,x.members_at[side],b,y.members_at[other],x.members_count[side]))return false;
 for(size_t n=0;n<x.contexts_count[side];++n){const auto& key=a.contexts[x.contexts_at[side]+n];size_t left{},right{};for(size_t j=0;j<x.contexts_count[side];++j){const auto& z=a.contexts[x.contexts_at[side]+j];left+=key.words==z.words&&sequence(a,key.offset,a,z.offset,key.words);}for(size_t j=0;j<y.contexts_count[other];++j){const auto& z=b.contexts[y.contexts_at[other]+j];right+=key.words==z.words&&sequence(a,key.offset,b,z.offset,key.words);}if(left!=right)return false;}
 return true;
}
inline bool partition_equal(const exact_snapshot& a,const partition_choice& x,const exact_snapshot& b,const partition_choice& y){return (side_equal(a,x,0,b,y,0)&&side_equal(a,x,1,b,y,1))||(side_equal(a,x,0,b,y,1)&&side_equal(a,x,1,b,y,0));}
inline void same_choices(const exact_snapshot& a,const exact_snapshot& b){
 A384(a.complete&&b.complete&&a.member_count==b.member_count&&a.partition_count==b.partition_count&&a.words==b.words&&sequence(a,a.member_at,b,b.member_at,a.member_count));
 for(size_t n=0;n<a.partition_count;++n){size_t left{},right{};for(size_t j=0;j<a.partition_count;++j)left+=partition_equal(a,a.partitions[n],a,a.partitions[j]);for(size_t j=0;j<b.partition_count;++j)right+=partition_equal(a,a.partitions[n],b,b.partitions[j]);A384(left==right);}
}
inline void unchanged_callback(void* opaque,const rs_conditional_chart_builder&) noexcept {++*static_cast<uint64_t*>(opaque);}
inline void refused_view(workspace& w,rs_local_domain_handle h){error e{};uint64_t counter=37;A384(!w.inspect_rs_local_domain_language_view(h,&counter,unchanged_callback,e)&&counter==37);}
inline void view(workspace& w,rs_local_domain_handle h,memory_budget& main,exact_snapshot& out,const exact_snapshot* expected=nullptr){
 error e{};resident_rs_local_domain_report before{},after{};rs_local_trial_accounting old_j{},new_j{};rs_local_query_summary old_q{},new_q{};
 A384(w.inspect_rs_local_domain(h,before,e)&&w.inspect_rs_local_domain_trials(h,old_j,e)&&w.inspect_rs_local_query(h,old_q,e));const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),bytes=main.current(),peak=main.peak();
 view_context copied{&out};const bool observed=w.inspect_rs_local_domain_language_view(h,&copied,copy_view,e);if(!observed||!copied.accepted)::fprintf(stderr,"App384 workspace inspection snapshot observed=%u calls=%llu error=%u message=%s raw=%llu values=%llu partitions=%llu contexts=%llu\n",unsigned(observed),(unsigned long long)copied.calls,unsigned(out.problem.code),out.problem.message,(unsigned long long)out.raw_count,(unsigned long long)out.value_count,(unsigned long long)out.partition_count,(unsigned long long)out.context_count);A384(observed&&copied.calls==1&&copied.accepted&&out.complete);if(expected)app384_language_observation::same_choices(*expected,out);
 exact_snapshot repeated{};view_context repeat{&repeated};A384(w.inspect_rs_local_domain_language_view(h,&repeat,copy_view,e)&&repeat.calls==1&&repeat.accepted);app384_language_observation::raw_equal(out,repeated);
 // Consumer rejection does not mutate the previously accepted snapshot.
 exact_snapshot rejected_stage{};view_context rejected{&rejected_stage,0,1,false};A384(w.inspect_rs_local_domain_language_view(h,&rejected,copy_view,e)&&rejected.calls==1&&!rejected.accepted&&!rejected_stage.complete&&out.complete);app384_language_observation::raw_equal(out,repeated);
 uint64_t untouched=41;A384(!w.inspect_rs_local_domain_language_view(h,&untouched,nullptr,e)&&untouched==41);app384_language_observation::refused_view(w,{});
 memory_budget foreign_memory{16*t::mib};workspace foreign{foreign_memory,t::options()};auto alien=h;alien.owner=&foreign;app384_language_observation::refused_view(w,alien);app384_language_observation::refused_view(foreign,h);
 A384(w.inspect_rs_local_domain(h,after,e)&&w.inspect_rs_local_domain_trials(h,new_j,e)&&w.inspect_rs_local_query(h,new_q,e));i::same(before.domain,after.domain);i::same(old_j,new_j);app384_language_observation::same_query(old_q,new_q);
 for(unsigned n=0;n<8;++n){const auto& a=before.budgets[n];const auto& b=after.budgets[n];A384(a.limit_bytes==b.limit_bytes&&a.current_bytes==b.current_bytes&&a.peak_bytes==b.peak_bytes&&a.scratch_peak_bytes==b.scratch_peak_bytes&&a.allocations==b.allocations&&a.tracked_copy_bytes==b.tracked_copy_bytes);}A384(main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==bytes&&main.peak()==peak);
}

inline i::language_expectation verify_choices(const exact_snapshot& snapshot,const t::literal& original,const i::language_values* materialized=nullptr){
 A384(snapshot.complete&&snapshot.member_count==original.part.count);
 for(size_t n=0;n<snapshot.member_count;++n)A384(snapshot.values[snapshot.member_at+n]==original.part[n]);
 bool found[i::language_values::capacity]{};uint64_t words{},minimum=t::none;
 for(size_t p=0;p<snapshot.partition_count;++p){const auto& part=snapshot.partitions[p];
  for(size_t left=0;left<part.contexts_count[0];++left)for(size_t right=0;right<part.contexts_count[1];++right){
   t::tree tree{};tree.count=tree.leaves=original.input.leaves;for(unsigned n=0;n<tree.leaves;++n)tree.nodes[n].leaf=int(n);bool used[t::max_leaves]{};
   const auto read=[&](const context_choice& choice)->int{
    size_t at=choice.offset;const auto end=at+choice.words;
    const auto walk=[&](auto&& self)->int{A384(at+2<=end);const auto tag=snapshot.values[at++],value=snapshot.values[at++];if(!tag){A384(value>0&&value<tree.leaves-1&&!used[value]);used[value]=true;return int(value);}A384(tag==1&&!value);const auto a=self(self),b=self(self);return t::join(tree,a,b);};
    const auto root=walk(walk);A384(at==end);return root;
   };
   const auto a=read(snapshot.contexts[part.contexts_at[0]+left]),b=read(snapshot.contexts[part.contexts_at[1]+right]);tree.envelope=t::join(tree,a,b);tree.root=t::join(tree,tree.envelope,t::join(tree,0,int(tree.leaves-1)));A384(tree.count==2*tree.leaves-1);
   for(auto leaf:original.part)A384(used[leaf]);
   for(unsigned atom=0;atom<original.input.atoms;++atom){const auto members=t::leaf_members(original.whole,original.atoms[atom]);int root=-1;for(unsigned node=0;node<tree.count;++node)if(t::leaf_members(tree,int(node))==members){A384(root<0);root=int(node);}A384(root>=0&&t::equal(t::canonical(tree,root),t::canonical(original.whole,original.atoms[atom])));}
   const int required[]{original.protected_outer,original.protected_inner};for(const auto id:required)if(id>=0)A384(t::has_clade(tree,t::skeleton_members(original,original.small,id)));
   const auto truth=t::scalar_score(tree,original.input);const auto key=t::canonical(tree,tree.envelope);if(truth.total<minimum)minimum=truth.total;++words;
   if(materialized){size_t matches{};for(size_t n=0;n<materialized->count;++n)if(t::equal(key,materialized->keys[n])){A384(truth.total==materialized->scores[n].total&&truth.ua==materialized->scores[n].ua);found[n]=true;++matches;}A384(matches==1);}
  }
 }
 A384(words==snapshot.words);if(materialized){A384(words==materialized->word_count&&minimum==materialized->minimum);for(size_t n=0;n<materialized->count;++n)A384(found[n]);}
 return {size_t(words),minimum};
}
} // namespace app384_language_observation
