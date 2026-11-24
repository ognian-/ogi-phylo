#include "larch3_grammar_endpoint_experiment.hpp"
#include <ogi/fallible_sort_u64.hpp>
namespace grammar_endpoint {
namespace {
text_ref name(const graph& g,uint64_t id,uint64_t k) noexcept {const auto& n=g.nodes[id];return n.sample_count?g.samples[n.samples_begin+k]:n.compat_sample;}
bool compare(const graph& a,text_ref x,const graph& b,text_ref y,int& order,meter& w,error& e) noexcept {
 if(x.offset>a.strings.size()||x.size>a.strings.size()-x.offset||y.offset>b.strings.size()||y.size>b.strings.size()-y.offset)return fail(e,errc::invalid_graph,0,"endpoint name extent");
 for(uint64_t k=0;k<smaller(x.size,y.size);++k){if(!w.take(1,e,true))return false;const auto p=a.strings[x.offset+k],q=b.strings[y.offset+k];if(p!=q){order=p<q?-1:1;return true;}}
 order=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
struct rank_order {const graph& g;const buffer<uint64_t>& names;const buffer<uint64_t>& owners;meter& w;error& e;};
bool by_name(void* opaque,uint64_t a,uint64_t b,int& order) noexcept {auto& c=*static_cast<rank_order*>(opaque);const auto x=c.names[a]==none?c.g.nodes[c.owners[a]].compat_sample:c.g.samples[c.names[a]],y=c.names[b]==none?c.g.nodes[c.owners[b]].compat_sample:c.g.samples[c.names[b]];return compare(c.g,x,c.g,y,order,c.w,c.e);}
struct group_order {const shape& s;meter& w;error& e;};
bool by_group(void* opaque,uint64_t a,uint64_t b,int& order) noexcept {auto& c=*static_cast<group_order*>(opaque);if(!c.w.take(1,c.e,true))return false;const auto x=c.s.groups[a].leaves.id,y=c.s.groups[b].leaves.id;order=x<y?-1:x>y?1:0;return true;}
struct clade_order {const shape& s;meter& w;error& e;};
bool by_clade(void* opaque,uint64_t a,uint64_t b,int& order) noexcept {auto& c=*static_cast<clade_order*>(opaque);if(!c.w.take(1,c.e,true))return false;const auto x=c.s.leaves[a].id,y=c.s.leaves[b].id;order=x<y?-1:x>y?1:a<b?-1:a>b?1:0;return true;}
}
bool universe::initialize(const graph& g,meter& w,error& e) noexcept {
 original_=&g;if(!pool_.initialize(memory_,storage_backend::chain,e)||!sets_.initialize(memory_,pool_,e)||!blocks_.resize(g.nodes.size(),e))return false;
 for(uint64_t id=0;id<g.nodes.size();++id){if(!w.take(1,e,true))return false;const auto& n=g.nodes[id];if(n.kind!=node_kind::leaf)continue;
  const auto n_names=n.sample_count?n.sample_count:uint64_t(n.compat_sample_present);if(!n_names)return fail(e,errc::unsupported,id,"endpoint terminal has no observed name");
  for(uint64_t k=0;k<n_names;++k)if(!w.take(1,e,true)||!names_.push(n.sample_count?n.samples_begin+k:none,e)||!owners_.push(id,e))return false;
 }
 buffer<uint64_t> order{memory_},names{memory_},owners{memory_};if(!order.resize(names_.size(),e)||!names.resize(names_.size(),e)||!owners.resize(names_.size(),e))return false;
 for(size_t i=0;i<order.size();++i)order[i]=i;rank_order sorted{g,names_,owners_,w,e};if(!ogi::fallible_sort_u64(order.data(),order.size(),by_name,&sorted))return false;
 for(size_t i=0;i<order.size();++i){if(!w.take(1,e,true))return false;if(i){int relation{};if(!by_name(&sorted,order[i-1],order[i],relation))return false;if(!relation)return fail(e,errc::unsupported,i,"endpoint repeats a named observation");}
  names[i]=names_[order[i]];owners[i]=owners_[order[i]];leaf_set_handle single{},next{};bool overlap{};
  if(!sets_.singleton(i,single,e)||!unite(blocks_[owners[i]],single,next,overlap,w,e)||overlap)return e.code!=errc::none?false:fail(e,errc::invalid_graph,i,"endpoint alias block overlap");blocks_[owners[i]]=next;memory_.note_copy(sizeof(leaf_set_handle));
 }memory_.note_copy(order.size()*3*sizeof(uint64_t));names_=static_cast<buffer<uint64_t>&&>(names);owners_=static_cast<buffer<uint64_t>&&>(owners);return true;
}
void universe::report(meter& w) const noexcept {const auto& m=sets_.metrics();json_row r{w.out.stream,w.out.okay,"topology_sets"};r.u("stored_nodes",sets_.stored_nodes());r.u("union_calls",m.union_calls);r.u("union_node_visits",m.union_node_visits);r.u("intern_hits",m.intern_hits);r.u("index_bytes",sets_.index_bytes());r.b("kernel_work_includes_radix_visits",false);}
bool universe::unite(leaf_set_handle a,leaf_set_handle b,leaf_set_handle& out,bool& overlap,meter& w,error& e) noexcept {return w.take(2,e,true)&&sets_.unite(a,b,out,overlap,e);}
bool universe::build(const graph& g,shape& s,memory_budget& scratch,meter& w,error& e,bool tree) noexcept {
 if(!g.finalized||g.root>=g.nodes.size())return fail(e,errc::invalid_graph,0,"endpoint needs finalized graph");
 const auto started=clock_ns();validation_metrics valid{};if(!validate_semantics(g,loading(scratch),e,&valid))return false;
 {json_row r{w.out.stream,w.out.okay,"topology_validation"};r.u("ns",clock_ns()-started);r.u("nodes",g.nodes.size());r.b("tree",valid.tree_fast_path);}
 if(tree&&(!valid.tree_fast_path||g.nodes[g.root].outgoing_count!=1))return fail(e,errc::unsupported,0,"endpoint START/TARGET must be TREEs");
 if(g.nodes[g.root].kind!=node_kind::ua||g.nodes[g.root].genome.count||g.nodes[g.root].genome.id)return fail(e,errc::unsupported,0,"endpoint ordinary reference UA required");
 int relation{};if(!compare(*original_,original_->reference_id,g,g.reference_id,relation,w,e)||relation||!compare(*original_,original_->reference_sequence,g,g.reference_sequence,relation,w,e)||relation)return e.code!=errc::none?false:fail(e,errc::invalid_graph,0,"endpoint reference changed");
 s.source=&g;if(!s.leaves.resize(g.nodes.size(),e)||!s.offsets.resize(g.nodes.size()+1,e))return false;uint64_t observed{};
 for(uint64_t id=0;id<g.nodes.size();++id){if(!w.take(1,e,true))return false;const auto& n=g.nodes[id];s.offsets[id]=s.groups.size();
  for(uint64_t k=0;k<n.outgoing_count;){const auto begin=n.outgoing_begin+k,clade=g.edges[g.outgoing[begin]].clade;
   do{if(!w.take(1,e,true))return false;++k;}while(k<n.outgoing_count&&g.edges[g.outgoing[n.outgoing_begin+k]].clade==clade);
   if(!s.groups.push({id,clade,begin,n.outgoing_begin+k-begin,{}},e))return false;s.owner.note_copy(sizeof(group));}
  if(n.kind!=node_kind::leaf)continue;const auto n_names=n.sample_count?n.sample_count:uint64_t(n.compat_sample_present);if(!n_names)return fail(e,errc::unsupported,id,"endpoint unnamed terminal");uint64_t block=none;
  for(uint64_t k=0;k<n_names;++k){const auto wanted=name(g,id,k);uint64_t low{},high=names_.size();
   while(low<high){const auto mid=low+(high-low)/2;const auto label=names_[mid]==none?original_->nodes[owners_[mid]].compat_sample:original_->samples[names_[mid]];
    if(!compare(*original_,label,g,wanted,relation,w,e))return false;if(relation<0)low=mid+1;else high=mid;}
   if(low==names_.size())return fail(e,errc::invalid_graph,id,"endpoint unknown observation name");const auto label=names_[low]==none?original_->nodes[owners_[low]].compat_sample:original_->samples[names_[low]];
   if(!compare(*original_,label,g,wanted,relation,w,e)||relation)return e.code!=errc::none?false:fail(e,errc::invalid_graph,id,"endpoint unknown observation name");
   const auto owner=owners_[low];if(block!=none&&block!=owner)return fail(e,errc::unsupported,id,"endpoint alias groups were merged");block=owner;
   if(!w.take(original_->nodes[owner].genome.count+n.genome.count+1,e,true)||!original_->genome_storage.compare(original_->nodes[owner].genome,g.genome_storage,n.genome,relation,e)||relation)return e.code!=errc::none?false:fail(e,errc::invalid_graph,id,"endpoint leaf observation changed");
   leaf_set_handle single{},next{};bool overlap{};if(!sets_.singleton(low,single,e)||!unite(s.leaves[id],single,next,overlap,w,e)||overlap)return e.code!=errc::none?false:fail(e,errc::invalid_graph,id,"endpoint duplicate alias name");s.leaves[id]=next;s.owner.note_copy(sizeof(leaf_set_handle));++observed;
  }
  if(block==none||s.leaves[id].id!=blocks_[block].id)return fail(e,errc::unsupported,id,"endpoint alias grouping was split");
 }
 s.offsets[g.nodes.size()]=s.groups.size();if(s.offsets[g.root+1]-s.offsets[g.root]!=1)return fail(e,errc::unsupported,g.root,"endpoint ordinary UA needs exactly one child group");if(observed!=names_.size())return fail(e,errc::invalid_graph,observed,"endpoint observation universe changed");
 if(!s.sorted.resize(s.groups.size(),e))return false;
 for(size_t at=g.topological.size();at;){const auto id=g.topological[--at];if(!w.take(1,e,true))return false;
  for(uint64_t k=s.offsets[id];k<s.offsets[id+1];++k){auto& part=s.groups[k];part.leaves=s.leaves[g.edges[g.outgoing[part.begin]].child];
   for(uint64_t j=1;j<part.count;++j){if(!w.take(1,e,true))return false;if(s.leaves[g.edges[g.outgoing[part.begin+j]].child].id!=part.leaves.id)return fail(e,errc::invalid_graph,id,"endpoint alternatives change coverage");}
   leaf_set_handle next{};bool overlap{};if(!unite(s.leaves[id],part.leaves,next,overlap,w,e)||overlap)return e.code!=errc::none?false:fail(e,errc::invalid_graph,id,"endpoint groups overlap");s.leaves[id]=next;s.owner.note_copy(2*sizeof(leaf_set_handle));s.sorted[k]=k;
  }
  group_order order{s,w,e};const auto first=s.offsets[id],n_groups=s.offsets[id+1]-first;if(!ogi::fallible_sort_u64(n_groups?s.sorted.data()+first:nullptr,n_groups,by_group,&order))return false;
 }return true;
}
bool universe::partition(const shape& a,uint64_t x,const shape& b,uint64_t y,meter& w,error& e) const noexcept {
 if(!w.take(1,e,true))return false;if(a.source->nodes[x].kind!=b.source->nodes[y].kind||a.leaves[x].id!=b.leaves[y].id||a.offsets[x+1]-a.offsets[x]!=b.offsets[y+1]-b.offsets[y])return false;
 for(uint64_t k=0;k<a.offsets[x+1]-a.offsets[x];++k){if(!w.take(1,e,true))return false;if(a.groups[a.sorted[a.offsets[x]+k]].leaves.id!=b.groups[b.sorted[b.offsets[y]+k]].leaves.id)return false;}return true;
}
bool membership::has(uint64_t node,uint64_t target,uint64_t& row,error& e) const noexcept {
 row=none;if(node>=first.size())return false;for(uint64_t k=0;k<count[node];++k){if(!work_.take(1,e,true))return false;const auto at=first[node]+k;if(rows[at].target==target){row=at;return true;}}return false;
}
bool membership::initialize(error& e) noexcept {
 const auto& g=*source_.source;const auto& t=*target_.source;
 if(!first.resize(g.nodes.size(),e)||!count.resize(g.nodes.size(),e)||!targets.resize(t.nodes.size(),e)||!target_order.resize(t.nodes.size(),e))return false;
 for(uint64_t i=0;i<t.nodes.size();++i)target_order[i]=i;clade_order order{target_,work_,e};if(!ogi::fallible_sort_u64(target_order.data(),target_order.size(),by_clade,&order))return false;
 for(size_t at=g.topological.size();at;){const auto node=g.topological[--at];first[node]=rows.size();const auto clade=source_.leaves[node].id;size_t lo{},hi=target_order.size();
  while(lo<hi){if(!work_.take(1,e,true))return false;const auto mid=lo+(hi-lo)/2;if(target_.leaves[target_order[mid]].id<clade)lo=mid+1;else hi=mid;}
  for(size_t j=lo;j<target_order.size()&&target_.leaves[target_order[j]].id==clade;++j){if(!work_.take(1,e,true))return false;const auto candidate=target_order[j];
   if(g.nodes[node].kind!=t.nodes[candidate].kind||source_.offsets[node+1]-source_.offsets[node]!=target_.offsets[candidate+1]-target_.offsets[candidate])continue;
   const auto checkpoint=choices.size();bool okay=true;
   for(uint64_t k=0;k<source_.offsets[node+1]-source_.offsets[node];++k){if(!work_.take(1,e,true))return false;const auto& a=source_.groups[source_.sorted[source_.offsets[node]+k]];const auto& b=target_.groups[target_.sorted[target_.offsets[candidate]+k]];
    if(a.leaves.id!=b.leaves.id||b.count!=1){okay=false;break;}const auto target_child=t.edges[t.outgoing[b.begin]].child;uint64_t selected=none;
    for(uint64_t z=0;z<a.count;++z){if(!work_.take(1,e,true))return false;const auto edge=g.outgoing[a.begin+z];uint64_t child_row{};if(has(g.edges[edge].child,target_child,child_row,e)){selected=edge;break;}if(e.code!=errc::none)return false;}
    if(selected==none){okay=false;break;}if(choices.size()==4000000)return fail(e,errc::resource_limit,choices.size(),"endpoint membership choice cap");if(!choices.push(selected,e))return false;memory_.note_copy(sizeof(uint64_t));
   }
   if(!okay){if(!choices.resize(checkpoint,e))return false;continue;}if(rows.size()==1000000)return fail(e,errc::resource_limit,rows.size(),"endpoint membership state cap");
   if(!rows.push({candidate,checkpoint,choices.size()-checkpoint},e))return false;memory_.note_copy(sizeof(match_row));++count[node];if(!targets[candidate])++covered_;targets[candidate]=1;
  }
 }return true;
}
bool membership::witness(uint64_t node,uint64_t target,buffer<uint64_t>& output,error& e) const noexcept {
 uint64_t row{};if(!has(node,target,row,e))return false;buffer<uint64_t> pending{memory_},target_nodes{memory_};
 if(!pending.push(node,e)||!target_nodes.push(target,e))return false;
 while(!pending.empty()){const auto id=pending[pending.size()-1],t=target_nodes[target_nodes.size()-1];pending.pop();target_nodes.pop();if(!has(id,t,row,e))return fail(e,errc::invalid_graph,id,"endpoint derivation vanished");
  const auto value=rows[row];for(uint64_t k=0;k<value.count;++k){if(!work_.take(1,e,true))return false;const auto edge=choices[value.first+k];const auto& part=target_.groups[target_.sorted[target_.offsets[t]+k]];
   if(!output.push(edge,e)||!pending.push(source_.source->edges[edge].child,e)||!target_nodes.push(target_.source->edges[target_.source->outgoing[part.begin]].child,e))return false;memory_.note_copy(sizeof(uint64_t));}
 }return true;
}
uint64_t membership::covered() const noexcept {return covered_;}
bool membership::report(const char* phase,uint64_t branch,uint64_t target,buffer<uint64_t>* edges,report_file& out,error& e) const noexcept {
 const auto before=work_.total.spent,began=clock_ns();uint64_t row{};const bool member=has(source_.source->root,target,row,e);if(e.code!=errc::none)return false;
 if(member&&edges&&!witness(source_.source->root,target,*edges,e))return false;
 json_row r{out.stream,out.okay,"membership"};r.s("phase",phase);r.u("branch",branch);r.u("source_nodes",source_.source->nodes.size());r.u("target_root",target);r.u("matched_target_nodes",covered());r.u("selected_edges",edges?edges->size():0);r.u("work",work_.total.spent-before);r.u("ns",clock_ns()-began);r.b("complete",true);r.b("member",member);r.b("genotypes_ignored",true);return true;
}
}
namespace grammar_endpoint {
bool universe::resolve_focus(const shape& target,const settings& options,uint64_t& node,const char*& status,meter& w,error& e) noexcept {
 node=none;status="unresolved";leaf_set_handle wanted{};buffer<uint64_t> ranks{memory_};
 for(uint64_t k=0;k<options.focus_count;++k){const auto text=options.focus_names[k];uint64_t size{};for(;;){if(!w.take(1,e,true))return false;if(!text[size])break;++size;}
  auto compare_text=[&](uint64_t rank,int& order) noexcept {const auto value=names_[rank]==none?original_->nodes[owners_[rank]].compat_sample:original_->samples[names_[rank]];for(uint64_t j=0;j<smaller(value.size,size);++j){if(!w.take(1,e,true))return false;const auto a=original_->strings[value.offset+j],b=uint8_t(text[j]);if(a!=b){order=a<b?-1:1;return true;}}order=value.size<size?-1:value.size>size?1:0;return true;};
  uint64_t low{},high=names_.size();while(low<high){const auto mid=low+(high-low)/2;int order{};if(!compare_text(mid,order))return false;if(order<0)low=mid+1;else high=mid;}
  int order{};if(low==names_.size()||!compare_text(low,order)||order)return e.code!=errc::none?false:fail(e,errc::invalid_graph,k,"focus name is not an original named observation");
  for(const auto rank:ranks){if(!w.take(1,e,true))return false;if(rank==low)return fail(e,errc::invalid_graph,k,"focus repeats a named observation");}if(!ranks.push(low,e))return false;
  leaf_set_handle single{},next{};bool overlap{};if(!sets_.singleton(low,single,e)||!unite(wanted,single,next,overlap,w,e)||overlap)return e.code!=errc::none?false:fail(e,errc::invalid_graph,k,"focus named set overlaps");wanted=next;
 }
 uint64_t matches{};for(uint64_t id=0;id<target.source->nodes.size();++id){if(!w.take(1,e,true))return false;const auto& n=target.source->nodes[id];if(options.focus_id!=none&&(n.source_id<0||uint64_t(n.source_id)!=options.focus_id))continue;if(options.focus_count&&target.leaves[id].id!=wanted.id)continue;
  if(n.kind!=node_kind::inner){if(options.focus_id!=none){status="unsupported";return fail(e,errc::unsupported,id,"focus must name a literal inner TARGET occurrence");}continue;}node=id;++matches;
 }
 if(!matches)return fail(e,errc::invalid_graph,options.focus_id,"focus ID/named clade does not resolve in bound TARGET");if(matches!=1){status="ambiguous";return fail(e,errc::invalid_graph,matches,"focus named clade has multiple literal TARGET occurrences; supply wire ID");}status="bound";return true;
}
}
