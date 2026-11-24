#include "larch3_grammar_endpoint_experiment.hpp"
#include <ogi/fallible_sort_u64.hpp>
namespace grammar_endpoint {
namespace {
struct work {
 meter& shared;error& e;uint64_t before,limit;bool discovery;
 work(meter& w,error& problem,bool discover) noexcept:shared{w},e{problem},before{w.total.spent},limit{w.call()},discovery{discover}{}
 bool take(uint64_t n=1) noexcept {const auto used=shared.total.spent-before;if(used>limit||n>limit-used)return fail(e,errc::resource_limit,used,"production call WORK exhausted");return shared.take(n,e,discovery);}
};
bool genome_equal(const graph& a,uint64_t x,const graph& b,uint64_t y,work& w,bool& equal) noexcept {
 auto left=a.genome_storage.begin(a.nodes[x].genome),right=b.genome_storage.begin(b.nodes[y].genome);equal=false;
 for(;;){if(!w.take(2))return false;genome_entry p{},q{};const bool lp=a.genome_storage.next(left,p),rp=b.genome_storage.next(right,q);if(lp!=rp)return true;if(!lp){equal=true;return true;}if(p.position!=q.position||p.base!=q.base)return true;}
}
bool same_partition(const shape& a,uint64_t x,const shape& b,uint64_t y,work& w) noexcept {
 if(!w.take())return false;if(a.source->nodes[x].kind!=b.source->nodes[y].kind||a.leaves[x].id!=b.leaves[y].id||a.offsets[x+1]-a.offsets[x]!=b.offsets[y+1]-b.offsets[y])return false;
 for(uint64_t k=0;k<a.offsets[x+1]-a.offsets[x];++k){if(!w.take())return false;if(a.groups[a.sorted[a.offsets[x]+k]].leaves.id!=b.groups[b.sorted[b.offsets[y]+k]].leaves.id)return false;}return true;
}
bool capture_witness(const graph& current,const shape& target,const membership& member,uint64_t root,uint64_t t,
 buffer<uint64_t>& edges,memory_budget& memory,work& w) noexcept {
 buffer<uint64_t> nodes{memory},targets{memory};if(!nodes.push(root,w.e)||!targets.push(t,w.e))return false;
 while(!nodes.empty()){const auto id=nodes[nodes.size()-1],wanted=targets[targets.size()-1];nodes.pop();targets.pop();uint64_t row=none;
  for(uint64_t i=0;i<member.count[id];++i){if(!w.take())return false;const auto at=member.first[id]+i;if(member.rows[at].target==wanted){row=at;break;}}
  if(row==none)return fail(w.e,errc::invalid_graph,id,"production coherent witness disappeared");const auto& r=member.rows[row];
  for(uint64_t k=0;k<r.count;++k){if(!w.take())return false;const auto edge=member.choices[r.first+k];const auto& group=target.groups[target.sorted[target.offsets[wanted]+k]];
   if(!edges.push(edge,w.e)||!nodes.push(current.edges[edge].child,w.e)||!targets.push(target.source->edges[target.source->outgoing[group.begin]].child,w.e))return false;memory.note_copy(sizeof(uint64_t));}
 }return true;
}
uint64_t hash_word(uint64_t h,uint64_t n) noexcept {for(unsigned k=0;k<8;++k){h=(h^(n&255))*1099511628211ULL;n>>=8;}return h;}
struct hash_order {const buffer<uint64_t>& hashes;work& w;};
bool by_hash(void* raw,uint64_t a,uint64_t b,int& order) noexcept {auto& c=*static_cast<hash_order*>(raw);if(!c.w.take())return false;const auto x=c.hashes[a],y=c.hashes[b];order=x<y?-1:x>y?1:a<b?-1:a>b?1:0;return true;}
bool canonical_unique(const graph& current,const shape& actual,memory_budget& memory,work& w) noexcept {
 buffer<uint64_t> hashes{memory},order{memory};if(!w.take(current.nodes.size())||!hashes.resize(current.nodes.size(),w.e)||!order.resize(current.nodes.size(),w.e))return false;
 for(uint64_t id=0;id<current.nodes.size();++id){uint64_t h=hash_word(1469598103934665603ULL,uint64_t(current.nodes[id].kind));h=hash_word(h,actual.leaves[id].id);h=hash_word(h,actual.offsets[id+1]-actual.offsets[id]);
  for(uint64_t k=actual.offsets[id];k<actual.offsets[id+1];++k){if(!w.take())return false;h=hash_word(h,actual.groups[actual.sorted[k]].leaves.id);}
  auto cursor=current.genome_storage.begin(current.nodes[id].genome);for(;;){if(!w.take())return false;genome_entry entry{};if(!current.genome_storage.next(cursor,entry))break;h=hash_word(hash_word(h,uint64_t(entry.position)),uint64_t(entry.base));}hashes[id]=h;order[id]=id;
 }
 hash_order context{hashes,w};if(!ogi::fallible_sort_u64(order.data(),order.size(),by_hash,&context))return false;
 for(size_t i=0;i<order.size();++i)for(size_t j=i+1;j<order.size()&&hashes[order[i]]==hashes[order[j]];++j){if(!w.take())return false;if(!same_partition(actual,order[i],actual,order[j],w)){if(w.e.code!=errc::none)return false;continue;}bool same{};if(!genome_equal(current,order[i],current,order[j],w,same))return false;if(same)return fail(w.e,errc::unsupported,order[j],"production Current has duplicate canonical identities");}
 return true;
}
bool reference(uint64_t id,const buffer<recipe>& prior,uint64_t base_nodes,uint64_t& dependencies,node_ref& out,work& w) noexcept {
 if(!w.take())return false;if(id<base_nodes){out={id,none,none};return true;}
 for(size_t i=0;i<prior.size();++i){if(!w.take())return false;for(uint64_t j=0;j<prior[i].node_count;++j){if(!w.take())return false;if(prior[i].nodes[j]==id){dependencies|=uint64_t{1}<<i;out={none,i,j};return true;}}}out={};return true;
}
bool resolve(node_ref r,const recipe_receipt* receipts,uint64_t count,uint64_t& id,error& e) noexcept {
 if(r.base!=none){id=r.base;return true;}if(r.creator>=count)return fail(e,errc::unsupported,r.creator,"production prerequisite creator unavailable");const auto& p=receipts[r.creator];
 if(r.connector>=(p.production?p.production_count:p.connector_count))return fail(e,errc::unsupported,r.creator,"production prerequisite node unavailable");id=p.production?p.production_nodes[r.connector]:p.connector_nodes[r.connector];return true;
}
bool edge_present(const graph& current,uint64_t p,uint64_t c,uint64_t clade,work& w,bool& found) noexcept {
 found=false;if(p>=current.nodes.size()||c>=current.nodes.size())return fail(w.e,errc::unsupported,p,"production prerequisite node absent");const auto& n=current.nodes[p];
 for(uint64_t i=0;i<n.outgoing_count;++i){if(!w.take())return false;const auto& edge=current.edges[current.outgoing[n.outgoing_begin+i]];if(edge.clade==clade&&edge.child==c){found=true;break;}}return true;
}
bool ancestors(const graph& g,uint64_t parent,buffer<uint8_t>& forbidden,memory_budget& memory,work& w) noexcept {
 buffer<uint64_t> queue{memory};if(!w.take(g.nodes.size())||!forbidden.resize(g.nodes.size(),w.e)||!queue.push(parent,w.e))return false;forbidden[parent]=1;
 for(size_t at=0;at<queue.size();++at){const auto& n=g.nodes[queue[at]];for(uint64_t k=0;k<n.incoming_count;++k){if(!w.take())return false;const auto p=g.edges[g.incoming[n.incoming_begin+k]].parent;if(!forbidden[p]){forbidden[p]=1;if(!queue.push(p,w.e))return false;}}}return true;
}
int base(uint8_t c) noexcept {switch(c){case 'A':case 'a':return 0;case 'C':case 'c':return 1;case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}}
struct added_edge {uint64_t parent{},child{},clade{},parent_state{},child_state{},mutation_begin{},mutation_count{};};
struct transition {int32_t position{},parent{},reference{},child{};};
template<class T> bool prefix(const table<T>& from,table<T>& to,memory_budget& memory,work& w) noexcept {
 if(from.size()>to.size())return fail(w.e,errc::invalid_graph,from.size(),"production prefix extent mismatch");for(uint64_t i=0;i<from.size();++i){if(!w.take())return false;to[i]=from[i];memory.note_copy(sizeof(T));}return true;
}
template<class T> bool fresh_ids(const table<T>& rows,uint64_t count,int64_t& first,work& w) noexcept {
 int64_t maximum=-1;for(uint64_t i=0;i<rows.size();++i){if(!w.take())return false;if(rows[i].source_id>maximum)maximum=rows[i].source_id;}
 const auto available=maximum<0?(uint64_t{1}<<63):uint64_t(INT64_MAX-maximum);if(count>available)return fail(w.e,errc::unsupported,count,"production physical source IDs exhausted");first=count?maximum+1:0;return true;
}
}
bool plan_production(const graph& current,const shape& actual,const shape& target,const membership& member,const cut& cut,
 universe& names,production_plan& plan,memory& mem,meter& shared,error& e) noexcept {
 (void)names;work w{shared,e,true};buffer<uint64_t> chosen{mem.common.metadata},mapped{mem.common.metadata},pending{mem.common.metadata};buffer<uint8_t> needed{mem.common.metadata},forbidden{mem.common.metadata};
 for(uint64_t i=0;i<current.reference_sequence.size;++i){if(!w.take())return false;if(base(current.strings[current.reference_sequence.offset+i])<0)return fail(e,errc::unsupported,i,"production requires concrete reference");}
 for(uint64_t i=0;i<current.mutations.size();++i){if(!w.take())return false;const auto& m=current.mutations[i];if(m.allele_count!=1||m.alleles_begin>=current.alleles.size()||current.alleles[m.alleles_begin]<0||current.alleles[m.alleles_begin]>3)return fail(e,errc::unsupported,i,"production requires concrete singleton records");}
 if(!canonical_unique(current,actual,mem.common.metadata,w))return false;
 const auto n=target.source->nodes.size();uint64_t initialization{};if(!checked_mul(3,n,initialization))return fail(e,errc::overflow,n,"production scratch extent overflow");if(!w.take(initialization)||!chosen.resize(n,e)||!mapped.resize(n,e)||!needed.resize(n,e)||!ancestors(current,cut.port.parent,forbidden,mem.common.metadata,w))return false;
 for(uint64_t t=0;t<n;++t){chosen[t]=none;mapped[t]=none;}
 for(uint64_t id=0;id<current.nodes.size();++id)for(uint64_t k=0;k<member.count[id];++k){if(!w.take())return false;const auto t=member.rows[member.first[id]+k].target;if(chosen[t]==none&&!forbidden[id])chosen[t]=id;}
 if(!pending.push(cut.target,e))return false;uint64_t visited{};
 for(size_t at=0;at<pending.size();++at){const auto t=pending[at];if(needed[t])continue;if(!w.take())return false;needed[t]=1;if(++visited>shared.p.production_nodes)return fail(e,errc::resource_limit,t,"production node closure exceeds declared inventory cap");
  if(chosen[t]!=none){++plan.reused;mapped[t]=chosen[t];if(!capture_witness(current,target,member,chosen[t],t,plan.witnesses,mem.common.metadata,w))return false;continue;}
  if(target.source->nodes[t].kind!=node_kind::inner)return fail(e,errc::unsupported,t,"production leaf observation is unavailable in Current");
  for(uint64_t k=target.offsets[t];k<target.offsets[t+1];++k){if(!w.take())return false;const auto& g=target.groups[k];if(g.count!=1)return fail(e,errc::unsupported,t,"production target must be a literal tree");if(!pending.push(target.source->edges[target.source->outgoing[g.begin]].child,e))return false;}
 }
 for(size_t at=target.source->topological.size();at;){const auto t=target.source->topological[--at];if(!needed[t]||mapped[t]!=none)continue;
  for(uint64_t id=0;id<current.nodes.size();++id){if(!w.take())return false;if(!same_partition(actual,id,target,t,w)){if(e.code!=errc::none)return false;continue;}bool equal{};if(!genome_equal(current,id,current,cut.root,w,equal))return false;if(equal){plan.blocker_node=id;plan.blocker_target=t;return fail(e,errc::unsupported,t,"production insufficient canonical Current collision");}}
  for(const auto& row:plan.rows){if(!w.take())return false;if(same_partition(target,row.target,target,t,w))return fail(e,errc::unsupported,t,"production literal occurrences have an irreducible canonical collision");if(e.code!=errc::none)return false;}
  const auto first=plan.children.size(),count=target.offsets[t+1]-target.offsets[t];if(!count)return fail(e,errc::invalid_graph,t,"production empty inner partition");
  if(count>shared.p.production_edges-plan.children.size()||plan.children.size()+count>=shared.p.production_edges)return fail(e,errc::resource_limit,t,"production edge closure exceeds declared inventory cap");
  for(uint64_t k=target.offsets[t];k<target.offsets[t+1];++k){if(!w.take())return false;const auto& g=target.groups[k];const auto child=target.source->edges[target.source->outgoing[g.begin]].child;if(mapped[child]==none)return fail(e,errc::invalid_graph,t,"production child-before-parent order missing");if(!plan.children.push(mapped[child],e))return false;mem.common.metadata.note_copy(sizeof(uint64_t));}
  mapped[t]=current.nodes.size()+plan.rows.size();if(!plan.rows.push({t,first,count},e))return false;mem.common.metadata.note_copy(sizeof(production_row));
 }
 plan.root=mapped[cut.target];plan.edges=plan.children.size()+1;bool attached{};if(plan.root<current.nodes.size()&&!edge_present(current,cut.port.parent,plan.root,cut.port.clade,w,attached))return false;plan.changed=!attached;return true;
}
bool freeze_production(const graph& current,const production_plan& plan,const cut& cut,uint64_t cut_id,const buffer<recipe>& prior,
 uint64_t base_nodes,uint64_t base_edges,production_inventory& inventory,recipe& out,memory& mem,meter& shared,error& e) noexcept {
 work w{shared,e,true};out.production=true;out.cut_id=cut_id;out.old_nodes=current.nodes.size();out.old_edges=current.edges.size();out.actual.parent=cut.port.parent;out.actual.clade=cut.port.clade;out.actual.root=cut.root;
 auto ref=[&](uint64_t id,node_ref& into) noexcept{return reference(id,prior,base_nodes,out.dependencies,into,w);};
 auto edge_dependency=[&](uint64_t id) noexcept {if(!w.take())return false;if(id<base_edges)return true;for(size_t i=0;i<prior.size();++i){if(!w.take())return false;if(id>=prior[i].old_edges&&id-prior[i].old_edges<prior[i].added_edges){out.dependencies|=uint64_t{1}<<i;return true;}}return true;};
 if(!ref(cut.port.parent,out.parent)||!ref(cut.root,out.root))return false;out.root_local=plan.root>=current.nodes.size()?plan.root-current.nodes.size():none;if(out.root_local==none&&!ref(plan.root,out.donors[0]))return false;
 out.production_first=inventory.rows.size();out.production_count=plan.rows.size();out.production_children=inventory.children.size();out.production_child_count=plan.children.size();out.witness_first=inventory.witnesses.size();
 // The captured actual attachment is a prerequisite even when its parent/root
 // nodes predate the recipe that attached them.
 buffer<uint64_t> witnesses{mem.common.metadata};for(const auto id:plan.witnesses)if(!w.take()||!witnesses.push(id,e))return false;
 const auto& parent=current.nodes[cut.port.parent];bool attached=false;for(uint64_t k=0;k<parent.outgoing_count;++k){if(!w.take())return false;const auto id=current.outgoing[parent.outgoing_begin+k];const auto& edge=current.edges[id];if(edge.child==cut.root&&edge.clade==cut.port.clade){if(!witnesses.push(id,e))return false;attached=true;break;}}
 if(!attached)return fail(e,errc::unsupported,cut.root,"production capture attachment absent");
 for(const auto id:witnesses){if(!w.take())return false;const auto& edge=current.edges[id];edge_ref frozen{};frozen.clade=edge.clade;frozen.captured=id;if(!edge_dependency(id)||!ref(edge.parent,frozen.parent)||!ref(edge.child,frozen.child)||!inventory.witnesses.push(frozen,e))return false;mem.common.metadata.note_copy(sizeof(edge_ref));}
 out.witness_count=inventory.witnesses.size()-out.witness_first;
 for(const auto& row:plan.rows){if(!w.take())return false;if(!inventory.rows.push({row.target,inventory.children.size(),row.count},e))return false;mem.common.metadata.note_copy(sizeof(production_row));
  for(uint64_t k=0;k<row.count;++k){const auto id=plan.children[row.first+k];production_child child{};if(id>=current.nodes.size())child.local=id-current.nodes.size();else if(!ref(id,child.node))return false;if(!w.take()||!inventory.children.push(child,e))return false;mem.common.metadata.note_copy(sizeof(child));}
 }return true;
}
bool build_production(const graph& current,const shape& actual,const shape& target,universe& names,const recipe& recipe,
 const production_inventory& inventory,const recipe_receipt* receipts,uint64_t used,graph& output,const load_options& options,
 recipe_receipt& report,memory& mem,meter& shared,error& e) noexcept {
 (void)names;const auto began=clock_ns(),before=shared.total.spent,old_copy=options.memory->tracked_copy_bytes(),old_query_copy=mem.common.query.tracked_copy_bytes();work w{shared,e,false};report={};report.production=true;report.attempted=true;report.old_nodes=current.nodes.size();report.old_edges=current.edges.size();report.query_entry_bytes=mem.common.query.current();
 struct footer {recipe_receipt& r;meter& shared;uint64_t began,before;memory_budget& output;memory_budget& query;uint64_t old_copy,old_query_copy;
  ~footer(){r.work=shared.total.spent-before;r.total_ns=clock_ns()-began;const auto copy=output.tracked_copy_bytes(),qc=query.tracked_copy_bytes();uint64_t sum{};r.copy_bytes=copy==none||qc==none||copy<old_copy||qc<old_query_copy||!checked_add(copy-old_copy,qc-old_query_copy,sum)?none:sum;r.output_current_bytes=output.current();r.output_peak_bytes=output.peak();r.query_exit_bytes=query.current();r.query_peak_bytes=query.peak();}
 } observed{report,shared,began,before,*options.memory,mem.common.query,old_copy,old_query_copy};
 uint64_t parent{},anchor{},root{};if(!resolve(recipe.parent,receipts,used,parent,e)||!resolve(recipe.root,receipts,used,anchor,e))return false;
 if(parent>=current.nodes.size()||anchor>=current.nodes.size()||parent==current.root||current.nodes[parent].kind!=node_kind::inner||current.nodes[anchor].kind!=node_kind::inner)return fail(e,errc::unsupported,parent,"production needs a proper actual inner port");
 report.parent=parent;report.clade=recipe.actual.clade;report.old_root=anchor;if(!canonical_unique(current,actual,mem.common.query,w))return false;
 for(uint64_t i=0;i<recipe.witness_count;++i){const auto& edge=inventory.witnesses[recipe.witness_first+i];uint64_t p{},c{};bool present{};if(!w.take()||!resolve(edge.parent,receipts,used,p,e)||!resolve(edge.child,receipts,used,c,e)||!edge_present(current,p,c,edge.clade,w,present))return false;if(!present)return fail(e,errc::unsupported,i,"production prerequisite witness edge absent");}
 buffer<uint8_t> forbidden{mem.common.query};if(!ancestors(current,parent,forbidden,mem.common.query,w))return false;
 buffer<added_edge> added{mem.common.query};buffer<transition> transitions{mem.common.query};
 if(recipe.production_count>128||recipe.production_count>shared.p.production_nodes||recipe.production_child_count+1>shared.p.production_edges)return fail(e,errc::unsupported,0,"production replay inventory cap");
 uint64_t created{};
 for(uint64_t i=0;i<recipe.production_count;++i){const auto& row=inventory.rows[recipe.production_first+i];buffer<uint64_t> children{mem.common.query},states{mem.common.query};
  for(uint64_t k=0;k<row.count;++k){const auto& child=inventory.children[row.first+k];uint64_t id{},state{};
   if(child.local!=none){if(child.local>=i)return fail(e,errc::unsupported,i,"production dependency is not child-before-parent");id=report.production_nodes[child.local];state=id<current.nodes.size()?id:anchor;}else{if(!resolve(child.node,receipts,used,id,e))return false;if(id>=current.nodes.size()||forbidden[id])return fail(e,errc::unsupported,id,"production attachment would form a cycle");state=id;}
   const auto& target_group=target.groups[target.offsets[row.target]+k];if(id<current.nodes.size()&&actual.leaves[id].id!=target_group.leaves.id)return fail(e,errc::unsupported,id,"production child clade changed");
   if(!w.take()||!children.push(id,e)||!states.push(state,e))return false;
  }
  uint64_t reuse=none;
  for(uint64_t id=0;id<current.nodes.size();++id){if(!w.take())return false;if(!same_partition(actual,id,target,row.target,w)){if(e.code!=errc::none)return false;continue;}bool equal{};if(!genome_equal(current,id,current,anchor,w,equal))return false;if(!equal)continue;
   if(reuse!=none)return fail(e,errc::unsupported,id,"production ambiguous canonical collision");
   if(forbidden[id])return fail(e,errc::unsupported,id,"production canonical reuse would form a cycle");
   for(uint64_t k=0;k<row.count;++k){bool present=false;const auto& tg=target.groups[target.offsets[row.target]+k];
    for(uint64_t g=actual.offsets[id];g<actual.offsets[id+1];++g){const auto& family=actual.groups[g];if(family.leaves.id!=tg.leaves.id)continue;
     for(uint64_t j=0;j<family.count;++j){if(!w.take())return false;if(current.edges[current.outgoing[family.begin+j]].child==children[k])present=true;}}
    if(!present)return fail(e,errc::unsupported,id,"production replay insufficient canonical collision");
   }reuse=id;
  }
  if(reuse!=none){report.production_nodes[i]=reuse;continue;}
  const auto node=current.nodes.size()+created++;report.production_nodes[i]=node;
  for(uint64_t k=0;k<row.count;++k)if(!w.take()||!added.push({node,children[k],k,anchor,states[k],0,0},e))return false;
 }
 report.production_count=recipe.production_count;
 if(recipe.root_local!=none){if(recipe.root_local>=recipe.production_count)return fail(e,errc::unsupported,recipe.root_local,"production root row absent");root=report.production_nodes[recipe.root_local];}else{if(!resolve(recipe.donors[0],receipts,used,root,e))return false;if(root>=current.nodes.size()||forbidden[root])return fail(e,errc::unsupported,root,"production root would form a cycle");}
 bool attached{};if(root<current.nodes.size()&&!edge_present(current,parent,root,recipe.actual.clade,w,attached))return false;
 if(attached){report.root=root;report.completed=true;report.prefix_preserved=true;report.observations_preserved=true;report.single_port=true;report.canonical_keys_unique=true;return true;}
 report.attachment_edge=current.edges.size()+added.size();if(!w.take()||!added.push({parent,root,recipe.actual.clade,parent,root<current.nodes.size()?root:anchor,0,0},e))return false;
 for(auto& edge:added){edge.mutation_begin=transitions.size();genome_difference_cursor cursor{};if(!w.take()||!current.genome_storage.begin_difference(current.nodes[edge.parent_state].genome,current.nodes[edge.child_state].genome,cursor,e))return false;
  for(;;){if(!w.take())return false;genome_difference difference{};if(!current.genome_storage.next_difference(cursor,difference))break;if(difference.position<=0||uint64_t(difference.position)>current.reference_sequence.size)return fail(e,errc::invalid_graph,0,"production genome coordinate invalid");const auto ref=base(current.strings[current.reference_sequence.offset+uint64_t(difference.position-1)]);const auto left=difference.left_present?difference.left_base:ref,right=difference.right_present?difference.right_base:ref;
   if(ref<0||left<0||left>3||right<0||right>3)return fail(e,errc::unsupported,0,"production requires concrete transitions");if(left!=right&&!transitions.push({difference.position,left,ref,right},e))return false;
  }edge.mutation_count=transitions.size()-edge.mutation_begin;
 }
 graph_plan plan=current.plan;plan.nodes=current.nodes.size();plan.edges=current.edges.size();plan.mutations=current.mutations.size();plan.alleles=current.alleles.size();plan.strings=current.strings.size();plan.samples=current.samples.size();plan.annotations=current.annotations.size();
 if(!checked_add(plan.nodes,created,plan.nodes)||!checked_add(plan.edges,added.size(),plan.edges)||!checked_add(plan.mutations,transitions.size(),plan.mutations)||!checked_add(plan.alleles,transitions.size(),plan.alleles))return fail(e,errc::overflow,0,"production output extents overflow");
 if(plan.nodes>options.max_nodes||plan.edges>options.max_edges)return fail(e,errc::resource_limit,plan.nodes,"production output graph cap");int64_t node_id{},edge_id{};if(!fresh_ids(current.nodes,created,node_id,w)||!fresh_ids(current.edges,added.size(),edge_id,w)||!w.take(0)||!output.initialize(plan,options,e))return false;
 auto& memory=*options.memory;if(!prefix(current.nodes,output.nodes,memory,w)||!prefix(current.edges,output.edges,memory,w)||!prefix(current.mutations,output.mutations,memory,w)||!prefix(current.alleles,output.alleles,memory,w)||!prefix(current.strings,output.strings,memory,w)||!prefix(current.samples,output.samples,memory,w)||!prefix(current.annotations,output.annotations,memory,w))return false;
 output.reference_id=current.reference_id;output.reference_sequence=current.reference_sequence;output.newick=current.newick;output.format=current.format;
 for(uint64_t id=0;id<current.nodes.size();++id){if(!w.take())return false;output.nodes[id].genome={};}
 for(uint64_t i=0;i<created;++i){if(!w.take())return false;auto n=current.nodes[anchor];n.source_id=node_id+int64_t(i);n.genome={};output.nodes[current.nodes.size()+i]=n;memory.note_copy(sizeof(node));}
 for(size_t i=0;i<transitions.size();++i){if(!w.take())return false;const auto& t=transitions[i];const auto at=current.mutations.size()+i,allele=current.alleles.size()+i;output.mutations[at]={.position=t.position,.parent=t.parent,.reference=t.reference,.has_reference=true,.alleles_begin=allele,.allele_count=1,.chromosome=current.reference_id};output.alleles[allele]=t.child;memory.note_copy(sizeof(mutation)+sizeof(int32_t));}
 for(size_t i=0;i<added.size();++i){if(!w.take())return false;const auto& a=added[i];output.edges[current.edges.size()+i]={.source_id=edge_id+int64_t(i),.parent=a.parent,.child=a.child,.clade=a.clade,.mutation_begin=current.mutations.size()+a.mutation_begin,.mutation_count=a.mutation_count,.weight=0};memory.note_copy(sizeof(edge));}
 auto phase=clock_ns();const bool finalized=finalize_graph(output,options,e);report.finalization_ns=clock_ns()-phase;if(!finalized||!w.take(0))return false;phase=clock_ns();const bool valid=validate_semantics(output,loading(mem.common.query),e);report.output_validation_ns=clock_ns()-phase;if(!valid||!w.take(0))return false;
 if(output.root!=current.root)return fail(e,errc::invalid_graph,output.root,"production changed UA root");
 for(uint64_t id=0;id<output.nodes.size();++id){bool equal{};if(!genome_equal(current,id<current.nodes.size()?id:anchor,output,id,w,equal))return false;if(!equal)return fail(e,errc::invalid_graph,id,"production changed absolute genome");}
 report.root=root;report.output_nodes=plan.nodes;report.output_edges=plan.edges;report.added_nodes=created;report.added_edges=added.size();report.added_mutations=transitions.size();report.changed=true;report.prefix_preserved=true;report.observations_preserved=true;report.single_port=true;report.canonical_keys_unique=true;report.completed=true;return true;
}
}
