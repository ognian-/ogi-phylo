#include "larch3_grammar_endpoint_experiment.hpp"
namespace grammar_endpoint {
namespace {
struct work {
 meter& shared;error& e;uint64_t before,limit;bool discovery;
 work(meter& w,error& problem,bool discover) noexcept:shared{w},e{problem},before{w.total.spent},limit{w.call()},discovery{discover}{}
 uint64_t remaining() const noexcept {const auto used=shared.total.spent-before;return used<limit?limit-used:0;}
 bool take(uint64_t n=1) noexcept {const auto used=shared.total.spent-before;if(used>limit||n>limit-used)return fail(e,errc::resource_limit,used,"production call WORK exhausted");return shared.take(n,e,discovery);}
};
bool dependency(uint64_t index,uint64_t& mask,work& w) noexcept {
 if(index>=64)return fail(w.e,errc::unsupported,index,"production recipe dependency exceeds mask capacity");mask|=uint64_t{1}<<index;return true;
}
bool reference(uint64_t id,const buffer<recipe>& prior,uint64_t base_nodes,uint64_t& dependencies,node_ref& out,work& w) noexcept {
 if(!w.take())return false;if(id<base_nodes){out={id,none,none};return true;}
 for(size_t i=0;i<prior.size();++i){if(!w.take())return false;for(uint64_t j=0;j<prior[i].node_count;++j){if(!w.take())return false;if(prior[i].nodes[j]==id){if(!dependency(i,dependencies,w))return false;out={none,i,j};return true;}}}out={};return true;
}
bool resolve(node_ref r,const recipe_receipt* receipts,uint64_t count,uint64_t& id,error& e) noexcept {
 if(r.base!=none){id=r.base;return true;}if(r.creator>=count)return fail(e,errc::unsupported,r.creator,"production prerequisite creator unavailable");const auto& p=receipts[r.creator];
 if(r.connector>=(p.production?p.production_count:p.connector_count))return fail(e,errc::unsupported,r.creator,"production prerequisite node unavailable");id=p.production?p.production_nodes[r.connector]:p.connector_nodes[r.connector];return true;
}
bool captured_edge(const graph& current,const native_grammar_literal_witness& witness,uint64_t& id,work& w) noexcept {
 id=witness.captured;if(id>=current.edges.size())return fail(w.e,errc::invalid_graph,id,"literal plan has no actual witness edge capture");if(!w.take())return false;
 const auto& edge=current.edges[id];return edge.parent==witness.parent&&edge.child==witness.child&&edge.clade==witness.clade?true:fail(w.e,errc::invalid_graph,id,"literal plan witness capture changed");
}
}
production_epoch::~production_epoch(){reset();}
uint64_t production_epoch::allowance(bool discover,uint64_t narrowed) const noexcept {
 auto cap=smaller(shared.call(),narrowed);if(discover)cap=smaller(cap,shared.discovery.remaining());
 return smaller(cap,limit>charged?limit-charged:0);
}
bool production_epoch::account(uint64_t fallback,bool discover,error& e) noexcept {
 native_grammar_literal_preparation_report now{};error ignored{};inspected=core.inspect(now,ignored);
 uint64_t end{};if(inspected){observed=now;end=now.work;}else if(!checked_add(charged,fallback,end))return fail(e,errc::overflow,charged,"literal preparation WORK overflows");
 if(end<charged||end>limit)return fail(e,errc::invalid_graph,end,"literal preparation WORK is outside its epoch");
 const auto delta=end-charged;charged=end;return shared.take(delta,e,discover);
}
bool production_epoch::ensure(const graph& source,bool discover,uint64_t narrowed,error& e) noexcept {
 if(attempted){if(current!=&source)return fail(e,errc::invalid_graph,branch,"literal epoch was not reset before Current changed");if(!ready){e=problem;return false;}return true;}
 if(!shared.take(0,e,discover))return false;current=&source;limit=shared.available();attempted=true;
 native_grammar_literal_limits limits{};limits.max_source_nodes=source_nodes;limits.max_source_edges=source_edges;
 limits.max_literal_nodes=source_nodes;limits.max_literal_edges=source_edges;limits.max_output_nodes=source_nodes;limits.max_output_edges=source_edges;
 limits.max_plan_nodes=shared.p.production_nodes;limits.max_plan_edges=shared.p.production_edges;limits.max_work=limit;
 const auto cap=allowance(discover,narrowed);if(!cap){fail(e,errc::resource_limit,charged,"literal initialization call WORK exhausted");problem=e;return false;}
 native_grammar_literal_preparation_report report{};const bool okay=core.initialize(source,mem.preparation,mem.common.query,limits,report,e,{},cap);const auto cause=e;
 observed=report;initialization_work=report.work;if(!account(report.work,discover,e)){problem=e;return false;}e=cause;
 ready=okay&&report.prepared;if(!ready){if(e.code==errc::none)fail(e,errc::resource_limit,charged,"literal preparation incomplete");problem=e;}return ready;
}
void production_epoch::reset() noexcept {
 if(attempted){native_grammar_literal_preparation_report report{};error ignored{};const bool available=core.inspect(report,ignored);if(available)observed=report;
  json_row row{shared.out.stream,shared.out.okay,"endpoint_literal_preparation"};row.u("branch",branch);row.u("epoch",generation);row.u("work",charged);row.u("initialization_work",initialization_work);
  row.u("plan_calls",observed.plan_calls);row.u("build_calls",observed.build_calls);row.u("plan_work",observed.plan_work);row.u("build_work",observed.build_work);
  row.u("copy_bytes",observed.copy_bytes);row.u("set_node_visits",observed.set_node_visits);row.u("set_ns",observed.set_ns);row.u("validation_ns",observed.validation_ns);row.u("ns",observed.total_ns);
  row.b("available",available);row.b("prepared",ready);row.b("initialization_charged",true);++generation;
 }
 core.reset();current=nullptr;observed={};limit=charged=initialization_work=0;attempted=ready=inspected=false;problem={};
}
bool plan_production(const graph& current,const shape& actual,const shape& target,const membership& member,const cut& cut,
 universe& names,production_epoch& epoch,production_plan& plan,memory& mem,meter& shared,error& e) noexcept {
 (void)actual;(void)member;(void)names;work w{shared,e,true};plan.rows.clear();plan.children.clear();plan.witnesses.clear();plan.root=none;plan.reused=plan.edges=0;plan.changed=false;plan.blocker_node=plan.blocker_target=none;
 if(!target.source)return fail(e,errc::invalid_graph,cut.target,"production literal graph is absent");if(!epoch.ensure(current,true,w.remaining(),e))return false;
 const auto cap=epoch.allowance(true,w.remaining());if(!cap)return fail(e,errc::resource_limit,shared.total.spent,"production planning call WORK exhausted");
 native_grammar_literal_plan native{mem.common.metadata};native_grammar_literal_plan_report report{};
 const bool okay=epoch.core.plan(current,*target.source,cut.target,{cut.port.parent,cut.port.clade,cut.root},native,mem.common.query,report,e,{},cap);const auto cause=e;
 if(!epoch.account(report.work,true,e))return false;e=cause;
 if(report.refusal==native_grammar_literal_refusal::insufficient_current_family){plan.blocker_node=report.blocker_node;plan.blocker_target=report.blocker_origin;}
 if(!okay||!report.completed||!native.usable()){if(e.code==errc::none)fail(e,errc::resource_limit,cut.target,"production literal plan incomplete");return false;}
 const auto view=native.view();if(view.current!=&current||view.port.parent!=cut.port.parent||view.port.clade!=cut.port.clade||view.port.anchor!=cut.root||view.row_count>native_grammar_literal_max_rows)
  return fail(e,errc::invalid_graph,cut.target,"production literal plan frame mismatch");
 for(size_t i=0;i<view.row_count;++i){if(!w.take())return false;const auto& row=view.rows[i];if(!plan.rows.push({row.origin,row.first,row.count},e))return false;mem.common.metadata.note_copy(sizeof(production_row));}
 auto encoded=[&](native_grammar_literal_ref ref,uint64_t& value) noexcept {if((ref.current==none)==(ref.row==none))return fail(e,errc::invalid_graph,cut.target,"production literal reference is ambiguous");if(ref.current!=none){if(ref.current>=current.nodes.size())return fail(e,errc::invalid_graph,ref.current,"production literal Current reference is absent");value=ref.current;return true;}return ref.row<view.row_count&&checked_add(current.nodes.size(),ref.row,value)?true:fail(e,errc::invalid_graph,ref.row,"production literal row reference is absent");};
 for(size_t i=0;i<view.child_count;++i){uint64_t child{};if(!w.take()||!encoded(view.children[i],child)||!plan.children.push(child,e))return false;mem.common.metadata.note_copy(sizeof(uint64_t));}
 for(size_t i=0;i<view.witness_count;++i){const auto& witness=view.witnesses[i];uint64_t edge{};if(!captured_edge(current,witness,edge,w))return false;
  // Legacy freeze captures this actual anchor attachment itself exactly once.
  if(witness.parent==cut.port.parent&&witness.child==cut.root&&witness.clade==cut.port.clade)continue;
  if(!plan.witnesses.push(edge,e))return false;mem.common.metadata.note_copy(sizeof(uint64_t));
 }
 if(!encoded(view.root,plan.root))return false;plan.reused=report.reused_subtrees;plan.edges=report.required_edges;plan.changed=report.changed;return true;
}
bool freeze_production(const graph& current,const production_plan& plan,const cut& cut,uint64_t cut_id,const buffer<recipe>& prior,
 uint64_t base_nodes,uint64_t base_edges,production_inventory& inventory,recipe& out,memory& mem,meter& shared,error& e) noexcept {
 work w{shared,e,true};out.production=true;out.cut_id=cut_id;out.old_nodes=current.nodes.size();out.old_edges=current.edges.size();out.actual.parent=cut.port.parent;out.actual.clade=cut.port.clade;out.actual.root=cut.root;
 auto ref=[&](uint64_t id,node_ref& into) noexcept{return reference(id,prior,base_nodes,out.dependencies,into,w);};
 auto edge_dependency=[&](uint64_t id) noexcept {if(!w.take())return false;if(id<base_edges)return true;for(size_t i=0;i<prior.size();++i){if(!w.take())return false;if(id>=prior[i].old_edges&&id-prior[i].old_edges<prior[i].added_edges){return dependency(i,out.dependencies,w);}}return true;};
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
bool build_production(const graph& current,const shape& actual,const shape& target,universe& names,production_epoch& epoch,const recipe& recipe,
 const production_inventory& inventory,const recipe_receipt* receipts,uint64_t used,graph& output,const load_options& options,
 recipe_receipt& report,memory& mem,meter& shared,error& e) noexcept {
 (void)actual;(void)target;(void)names;const auto began=clock_ns(),before=shared.total.spent;work w{shared,e,false};report={};report.production=true;report.attempted=true;report.old_nodes=current.nodes.size();report.old_edges=current.edges.size();report.query_entry_bytes=mem.common.query.current();
 const uint64_t copies[]{options.memory->tracked_copy_bytes(),mem.common.query.tracked_copy_bytes(),mem.common.metadata.tracked_copy_bytes(),mem.preparation.tracked_copy_bytes()};
 struct footer {recipe_receipt& r;meter& shared;uint64_t began,before;memory_budget* providers[4];uint64_t starts[4];
  ~footer(){r.work=shared.total.spent-before;r.total_ns=clock_ns()-began;uint64_t total{};for(unsigned i=0;i<4;++i){const auto now=providers[i]->tracked_copy_bytes();if(now==none||starts[i]==none||now<starts[i]||!checked_add(total,now-starts[i],total)){total=none;break;}}r.copy_bytes=total;r.output_current_bytes=providers[0]->current();r.output_peak_bytes=providers[0]->peak();r.query_exit_bytes=providers[1]->current();r.query_peak_bytes=providers[1]->peak();}
 } observed{report,shared,began,before,{options.memory,&mem.common.query,&mem.common.metadata,&mem.preparation},{copies[0],copies[1],copies[2],copies[3]}};
 if(recipe.production_count>native_grammar_literal_max_rows||recipe.production_count>shared.p.production_nodes||recipe.production_child_count>=shared.p.production_edges)
  return fail(e,errc::unsupported,recipe.production_count,"production replay inventory cap");
 native_grammar_literal_view view{};view.current=&current;view.port.clade=recipe.actual.clade;
 if(!resolve(recipe.parent,receipts,used,view.port.parent,e)||!resolve(recipe.root,receipts,used,view.port.anchor,e))return false;
 if(recipe.root_local!=none){if(recipe.root_local>=recipe.production_count)return fail(e,errc::unsupported,recipe.root_local,"production root row absent");view.root.row=recipe.root_local;}
 else if(!resolve(recipe.donors[0],receipts,used,view.root.current,e))return false;
 buffer<native_grammar_literal_row> rows{mem.common.metadata};buffer<native_grammar_literal_ref> children{mem.common.metadata};buffer<native_grammar_literal_witness> witnesses{mem.common.metadata};
 if(recipe.production_first>inventory.rows.size()||recipe.production_count>inventory.rows.size()-recipe.production_first||recipe.witness_first>inventory.witnesses.size()||recipe.witness_count>inventory.witnesses.size()-recipe.witness_first)
  return fail(e,errc::unsupported,recipe.production_first,"production frozen inventory is absent");
 for(uint64_t i=0;i<recipe.production_count;++i){const auto& row=inventory.rows[recipe.production_first+i];if(row.first>inventory.children.size()||row.count>inventory.children.size()-row.first)return fail(e,errc::unsupported,row.first,"production frozen children are absent");
  if(!w.take()||!rows.push({row.target,children.size(),row.count},e))return false;mem.common.metadata.note_copy(sizeof(native_grammar_literal_row));
  for(uint64_t k=0;k<row.count;++k){const auto& child=inventory.children[row.first+k];native_grammar_literal_ref ref{};if(child.local!=none){if(child.local>=i)return fail(e,errc::unsupported,i,"production dependency is not child-before-parent");ref.row=child.local;}else if(!resolve(child.node,receipts,used,ref.current,e))return false;
   if(!w.take()||!children.push(ref,e))return false;mem.common.metadata.note_copy(sizeof(native_grammar_literal_ref));}
 }
 if(children.size()!=recipe.production_child_count)return fail(e,errc::unsupported,children.size(),"production frozen child count differs");
 for(uint64_t i=0;i<recipe.witness_count;++i){const auto& old=inventory.witnesses[recipe.witness_first+i];native_grammar_literal_witness witness{};witness.clade=old.clade;witness.captured=old.captured;
  if(!w.take()||!resolve(old.parent,receipts,used,witness.parent,e)||!resolve(old.child,receipts,used,witness.child,e)||!witnesses.push(witness,e))return false;mem.common.metadata.note_copy(sizeof(native_grammar_literal_witness));}
 view.rows=rows.data();view.row_count=rows.size();view.children=children.data();view.child_count=children.size();view.witnesses=witnesses.data();view.witness_count=witnesses.size();
 if(!epoch.ensure(current,true,w.remaining(),e))return false;const auto cap=epoch.allowance(false,w.remaining());if(!cap)return fail(e,errc::resource_limit,shared.total.spent,"production building call WORK exhausted");
 native_grammar_literal_build_report built{};const bool okay=epoch.core.build(current,view,output,options,mem.common.query,built,e,{},cap);const auto cause=e;
 if(!epoch.account(built.work,false,e))return false;e=cause;static_cast<native_grammar_patch_report&>(report)=static_cast<const native_grammar_patch_report&>(built);report.production=true;
 if(built.production_count>native_grammar_literal_max_rows)return fail(e,errc::invalid_graph,built.production_count,"production builder row receipt overflows");report.production_count=built.production_count;
 for(uint64_t i=0;i<built.production_count;++i){if(!w.take()){report.completed=false;return false;}report.production_nodes[i]=built.production_nodes[i];}
 if(!okay||!built.completed){if(e.code==errc::none)fail(e,errc::resource_limit,0,"production literal build incomplete");return false;}
 if(built.production_count!=recipe.production_count)return fail(e,errc::invalid_graph,built.production_count,"production literal row receipt differs from frozen inventory");
 if(!built.old_parses_preserved||!built.old_payload_preserved||!built.acyclic)return fail(e,errc::invalid_graph,built.root,"production literal preservation receipt incomplete");
 return true;
}
} // namespace grammar_endpoint
