#include "larch3_grammar_regional.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling.hpp>
#include <new>
namespace grammar_regional {
namespace {
void release(graph& g) noexcept {g.~graph();::new(static_cast<void*>(&g))graph{};}
bool bounded(const error& e) noexcept {return e.code==errc::resource_limit||e.code==errc::unsupported;}
bool soft(statistics& s,const char* stop,error& e) noexcept {if(!bounded(e))return false;s.stop=e.code==errc::unsupported?"unsupported_scope":stop;s.capped|=e.code==errc::resource_limit;s.complete=false;e={};return true;}
bool pay_facts(native_grammar_literal_preparation& p,uint64_t& paid,meter& w,error& e) noexcept {
 native_grammar_literal_preparation_report r{};error check{};if(!p.inspect(r,check)){e=check;return false;}if(r.work<paid)return fail(e,errc::invalid_graph,r.work,"regional literal work regressed");const auto delta=r.work-paid;paid=r.work;return w.debit(delta,e);
}
native_grammar_literal_limits literal_limits(const settings& p,uint64_t remaining) noexcept {native_grammar_literal_limits l{};l.max_source_nodes=l.max_output_nodes=source_nodes;l.max_source_edges=l.max_output_edges=source_edges;l.max_work=remaining;l.max_plan_nodes=p.production_nodes;l.max_plan_edges=p.production_edges;return l;}
bool initialize_facts(const graph& current,native_grammar_literal_preparation& prep,uint64_t& paid,memory& m,meter& w,error& e) noexcept {
 if(!w.live(e))return false;const auto began=clock_ns(),before=w.work.spent;native_grammar_literal_preparation_report r{};
 const bool ok=prep.initialize(current,m.literal_preparation,m.query,literal_limits(w.p,w.remaining()),r,e,{},w.call());const auto cause=e;paid=r.work;if(!w.debit(r.work,e))return false;e=cause;
 phase(w,"literal_prepare","",none,none,clock_ns()-began,w.work.spent-before,r.copy_bytes,true,ok);return ok&&r.prepared;
}
bool input(const char* path,graph& g,memory_budget& owner,const char* label,meter& w,error& e) noexcept {
 if(!w.live(e))return false;const auto began=clock_ns(),before=w.work.spent;const bool loaded=load(path,g,owner,w.out,label,e);const auto cause=e;
 uint64_t records=g.nodes.size();if(!checked_add(records,g.edges.size(),records)||!checked_add(records,g.mutations.size(),records)||!checked_add(records,g.alleles.size(),records)||!checked_add(records,g.samples.size(),records)||!checked_add(records,g.strings.size(),records))return fail(e,errc::overflow,0,"regional input record count overflow");
 const auto charged=smaller(records,w.remaining());if(!w.debit(charged,e))return false;e=cause;phase(w,"input_admission","",none,none,clock_ns()-began,w.work.spent-before,0,true,loaded);
 {json_row r{w.out.stream,w.out.okay,"regional_input_admission"};r.s("label",label);r.u("observed_records",records);r.u("record_work",charged);r.b("parser_kernel_work_available",false);r.b("complete",loaded&&charged==records);}
 if(!loaded)return false;if(charged!=records)return fail(e,errc::resource_limit,charged,"regional input admission exhausted WORK");return true;
}
bool verify_witness(const graph& source,const graph& input_w,graph& working,buffer<uint64_t>& assigned_to_input,memory& m,meter& w,uint64_t& total,uint64_t& ua,error& e) noexcept {
 if(!w.live(e))return false;const auto began=clock_ns(),before=w.work.spent;
 if(!check_native_observations(source,input_w,m.query,e))return false;
 uint64_t extent{},planned{};if(!checked_add(input_w.nodes.size(),input_w.edges.size(),extent)||!checked_mul(extent,input_w.reference_sequence.size,planned)||!checked_mul(planned,4,planned))return fail(e,errc::overflow,0,"regional witness numerical admission overflows");if(planned>w.remaining())return fail(e,errc::resource_limit,planned,"regional witness numerical admission exceeds remaining WORK");
 tree_fitch f;fitch_metrics made{};fitch_validation_metrics checked{};auto options=assignment();options.max_node_site_work=w.remaining();
 if(!f.initialize(input_w,loading(m.query),e))return false;const bool assigned=f.reassign(working,loading(m.working_witness),options,made,e);auto cause=e;uint64_t cells{};
 if(!checked_add(made.node_site_cells,made.edge_site_cells,cells)||!w.debit(cells,e))return false;e=cause;if(!assigned)return false;
 if(!w.live(e))return false;options.max_node_site_work=w.remaining();const bool verified=f.verify(working,loading(m.verification),options,e,&checked);cause=e;
 if(!checked_add(checked.node_site_cells,checked.edge_site_cells,cells)||!w.debit(cells,e))return false;e=cause;if(!verified||!check_native_observations(source,working,m.query,e))return false;
 if(!native_tree_records(working,total,ua,e)||total!=made.score||total!=checked.score||ua!=made.ua_score||ua!=checked.ua_score)return e.code!=errc::none?false:fail(e,errc::invalid_graph,total,"regional working witness score contradiction");
 buffer<uint64_t> identity{m.metadata},fresh_raw{m.metadata};if(!w.debit(input_w.nodes.size(),e)||!identity.resize(input_w.nodes.size(),e))return false;for(size_t i=0;i<identity.size();++i)identity[i]=i;
 uint64_t work{};if(!w.live(e))return false;const bool mapped=compose_native_witness_map(input_w,working,identity,m.query,fresh_raw,assigned_to_input,w.call(),work,e);cause=e;if(!w.debit(work,e))return false;e=cause;if(!mapped)return false;
 phase(w,"witness_proof","",none,none,clock_ns()-began,w.work.spent-before,made.payload_copied_bytes,true,true);return true;
}
bool root_start(const graph& source,dag_fitch_chart& chart,dag_fitch_chart_metrics& r,memory& m,meter& w,error& e) noexcept {
 if(!w.live(e))return false;const auto began=clock_ns(),before=w.work.spent;const bool initialized=chart.initialize(source,source,m.chart,m.query,chart_limits(w.remaining()),r,e,w.remaining());auto cause=e;if(!w.debit(r.work,e))return false;e=cause;if(!initialized||!r.initialized)return false;
 const auto prior=r.work;if(!w.live(e))return false;const bool solved=chart.solve(m.query,r,e,{},w.remaining());cause=e;if(r.work<prior||!w.debit(r.work-prior,e))return false;e=cause;
 phase(w,"root_baseline","",none,none,clock_ns()-began,w.work.spent-before,r.copy_bytes,true,solved&&r.completed&&r.optimal);chart_report(w.out,"regional_baseline",none,r,clock_ns()-began,r.work);
 return solved&&r.completed&&r.optimal?true:e.code!=errc::none?false:fail(e,errc::resource_limit,r.work,"regional exact baseline unavailable");
}
bool support(dag_fitch_chart& chart,dag_fitch_chart_metrics& r,buffer<uint64_t>& selected,memory& m,meter& w,uint64_t region_id,uint64_t outcome,error& e) noexcept {
 if(!w.live(e))return false;const auto began=clock_ns(),before=w.work.spent;graph raw;buffer<uint64_t> nodes{m.metadata},edges{m.metadata};dag_fitch_chart_witness_metrics report{};
 const bool made=chart.materialize_source_witness(raw,loading(m.raw),m.query,report,e,&nodes,&edges,{},w.call());const auto cause=e;if(!w.debit(report.work,e))return false;e=cause;if(!made||!report.completed)return false;
 if(!chart.inspect(r,e))return false;selected=static_cast<buffer<uint64_t>&&>(edges);phase(w,"root_support","",region_id,outcome,clock_ns()-began,w.work.spent-before,report.copy_bytes,true,true);return true;
}
void baseline_row(meter& w,const statistics& s,bool witness_checked,bool map_ready) noexcept {json_row r{w.out.stream,w.out.okay,"regional_baseline"};r.u("input_total",s.working);r.u("input_ua",s.working_ua);r.u("working_total",s.working);r.u("working_ua",s.working_ua);r.u("value",s.value);r.u("lower",s.exact?s.value:0);r.u("upper",s.value);r.b("witness_checked",witness_checked);r.b("observations_verified",witness_checked);r.b("source_member",s.source_member);r.b("map_ready",map_ready);r.b("root_complete",s.exact);r.b("value_exact",s.exact);r.b("source_dense_node_ids",s.dense);r.s("working_witness_origin","input_witness");}
struct ordering {const buffer<uint64_t>& leaves;const buffer<uint64_t>& order;meter& w;error& e;};
bool compare_region(void* data,uint64_t a,uint64_t b,int& relation) noexcept {auto& s=*static_cast<ordering*>(data);if(!s.w.debit(1,s.e))return false;relation=s.leaves[a]<s.leaves[b]?-1:s.leaves[a]>s.leaves[b]?1:s.order[a]<s.order[b]?-1:s.order[a]>s.order[b]?1:0;return true;}
bool select_regions(const graph& source,const graph& input_w,const graph& working,const buffer<uint64_t>& assigned_to_input,const native_grammar_literal_witness_map& map,buffer<region>& selected,memory& m,meter& w,error& e) noexcept {
 if(!w.live(e))return false;const auto began=clock_ns(),before=w.work.spent;buffer<uint64_t> leaves{m.metadata},nodes{m.metadata},preorder{m.metadata},stack{m.metadata},eligible{m.metadata};const auto n=working.nodes.size();
 buffer<uint8_t> exchangeable{m.metadata};
 if(!leaves.resize(n,e)||!nodes.resize(n,e)||!preorder.resize(n,e)||
    (w.p.multifurcation_exchange&&!exchangeable.resize(n,e)))return false;
 for(size_t at=working.topological.size();at;){const auto id=working.topological[--at];if(!w.debit(1,e))return false;nodes[id]=1;leaves[id]=working.nodes[id].kind==node_kind::leaf;
  const auto& row=working.nodes[id];
  bool exchange=false;
  for(uint64_t k=0;k<row.outgoing_count;++k){
   if(!w.debit(1,e))return false;
   const auto child=working.edges[working.outgoing[row.outgoing_begin+k]].child;
   if(!checked_add(leaves[id],leaves[child],leaves[id])||!checked_add(nodes[id],nodes[child],nodes[id]))
    return fail(e,errc::overflow,id,"regional subtree count overflow");
   if(w.p.multifurcation_exchange){
    const auto degree=working.nodes[child].outgoing_count;
    exchange=exchange||exchangeable[child]||
     (row.outgoing_count>=2&&degree>=2&&(row.outgoing_count>2||degree>2));
   }
  }
  if(w.p.multifurcation_exchange)exchangeable[id]=exchange;
 }
 if(!stack.push(working.root,e))return false;uint64_t rank{};while(!stack.empty()){const auto id=stack[stack.size()-1];stack.pop();if(!w.debit(1,e))return false;preorder[id]=rank++;const auto& row=working.nodes[id];for(uint64_t k=row.outgoing_count;k;)if(!stack.push(working.edges[working.outgoing[row.outgoing_begin+--k]].child,e))return false;}
 for(uint64_t id=0;id<n;++id){if(!w.debit(1,e))return false;if(working.nodes[id].kind!=node_kind::inner||leaves[id]<w.p.minimum||leaves[id]>w.p.maximum||(w.p.multifurcation_exchange&&!exchangeable[id]))continue;native_grammar_literal_port port{};error trial{};if(!map.port(source,working,id,port,trial)){if(trial.code!=errc::unsupported)return e=trial,false;continue;}if(!eligible.push(id,e))return false;}
 const auto count=eligible.size();uint64_t excluded{};
 if(w.p.carrier_count){eligible.clear();for(uint64_t c=0;c<w.p.carrier_count;++c){uint64_t found=none;for(uint64_t id=0;id<n;++id){if(!w.debit(1,e))return false;if(id>=assigned_to_input.size()||assigned_to_input[id]>=input_w.nodes.size())return fail(e,errc::invalid_graph,id,"regional assignment map absent");const auto wire=input_w.nodes[assigned_to_input[id]].source_id;if(wire>=0&&uint64_t(wire)==w.p.carriers[c]){found=id;break;}}if(found==none)return fail(e,errc::invalid_graph,w.p.carriers[c],"regional explicit witness wire ID unresolved");native_grammar_literal_port port{};error trial{};const char* reason=nullptr;if(working.nodes[found].kind!=node_kind::inner)reason="not_inner";else if(leaves[found]<w.p.minimum||leaves[found]>w.p.maximum)reason="outside_leaf_band";else if(!map.port(source,working,found,port,trial)){if(trial.code!=errc::unsupported)return e=trial,false;reason="not_proper_source_path_scope";}else if(w.p.multifurcation_exchange&&!exchangeable[found])reason="no_multifurcation_exchange";if(reason){++excluded;json_row row{w.out.stream,w.out.okay,"regional_excluded"};row.u("request",c);row.u("carrier",found);row.u("carrier_wire",w.p.carriers[c]);row.u("leaves",leaves[found]);row.s("reason",reason);row.b("selected",false);continue;}if(!eligible.push(found,e))return false;}}
 else{ordering order{leaves,preorder,w,e};if(!ogi::fallible_sort_u64(eligible.data(),eligible.size(),compare_region,&order))return false;}
 for(size_t i=0;i<eligible.size()&&i<w.p.regions;++i){const auto carrier=eligible[i];region r{};r.ordinal=selected.size();r.carrier=carrier;r.leaves=leaves[carrier];r.nodes=nodes[carrier];const auto input=assigned_to_input[carrier];r.carrier_wire=input_w.nodes[input].source_id<0?none:uint64_t(input_w.nodes[input].source_id);if(!map.port(source,working,carrier,r.port,e))return false;
  const auto& row=working.nodes[carrier];if(row.incoming_count!=1)return fail(e,errc::invalid_graph,carrier,"regional carrier incoming edge is not unique");const auto edge=working.incoming[row.incoming_begin];if(edge>=map.edge_count())return fail(e,errc::invalid_graph,edge,"regional witness edge map absent");r.selected_edge=map.edges()[edge];if(r.selected_edge>=source.edges.size())return fail(e,errc::invalid_graph,r.selected_edge,"regional source edge absent");const auto& actual=source.edges[r.selected_edge];if(actual.parent!=r.port.parent||actual.child!=r.port.anchor||actual.clade!=r.port.clade)return fail(e,errc::invalid_graph,r.selected_edge,"regional actual Source path tuple differs");
  const auto pw=source.nodes[r.port.parent].source_id,aw=source.nodes[r.port.anchor].source_id;r.parent_input_wire=pw<0?none:uint64_t(pw);r.anchor_input_wire=aw<0?none:uint64_t(aw);if(!selected.push(r,e))return false;
 }
 {json_row r{w.out.stream,w.out.okay,"regional_selection"};r.u("eligible",count);r.u("selected",selected.size());r.u("omitted",count>=selected.size()?count-selected.size():0);r.u("explicit_requested",w.p.carrier_count);r.u("explicit_excluded",excluded);r.u("min_leaves",w.p.minimum);r.u("max_leaves",w.p.maximum);r.u("work",w.work.spent-before);r.u("ns",clock_ns()-began);r.b("truncated",eligible.size()>selected.size());r.b("explicit_regions",w.p.carrier_count!=0);r.s("order",w.p.carrier_count?"explicit_input_wire_order":"leaves_ascending_preorder");}
 phase(w,"selection","",none,none,clock_ns()-began,w.work.spent-before,0);return true;
}
void region_row(const region& a,meter& w,bool ready,const char* status) noexcept {json_row r{w.out.stream,w.out.okay,"regional_region"};r.u("region",a.ordinal);r.u("carrier",a.carrier);r.u("carrier_wire",a.carrier_wire);r.u("leaves",a.leaves);r.u("parent",a.port.parent);r.u("clade",a.port.clade);r.u("anchor",a.port.anchor);r.u("selected_edge",a.selected_edge);r.u("parent_input_wire",a.parent_input_wire);r.u("anchor_input_wire",a.anchor_input_wire);r.u("generation",0);r.b("source_path_member",true);r.b("map_ready",true);r.b("boundary_ready",ready);r.s("status",status);}
bool save_graph(const graph& g,const char* suffix,memory& m,meter& w,error& e) noexcept {
 char path[4096]{};const auto n=snprintf(path,sizeof path,"%s%s",w.p.prefix,suffix);if(n<0||size_t(n)>=sizeof path)return fail(e,errc::overflow,0,"regional output path overflow");
 if(!w.live(e))return false;const auto before=w.work.spent,began=clock_ns();uint64_t records=g.nodes.size();if(!checked_add(records,g.edges.size(),records)||!checked_add(records,g.mutations.size(),records)||!checked_add(records,g.alleles.size(),records)||!w.debit(records,e))return false;
 native_save_metrics r{};const bool saved=save_native(g,path,m.writer,e,r);phase(w,"writer","publication",none,none,clock_ns()-began,w.work.spent-before,r.tracked_copy_bytes,false,saved);return saved;
}
bool publish(const graph& source,const graph& original,const buffer<uint64_t>& edges,uint64_t expected,memory& m,meter& w,statistics& s,error& e) noexcept {
 if(!w.p.prefix)return true;const auto began=clock_ns(),before=w.work.spent;bool family_saved=false,context_saved=false,verified=false;
 const bool okay=[&]() noexcept {
  if(!w.live(e))return false;graph raw,fresh;buffer<uint64_t> nodes{m.metadata},emitted_edges{m.metadata},fresh_raw{m.metadata},fresh_source{m.metadata};native_grammar_tree_report emit{};native_grammar_tree_limits limits{};limits.max_work=w.call();
  const bool made=emit_native_grammar_tree(source,edges.data(),edges.size(),raw,loading(m.raw),m.query,limits,emit,e,&nodes,&emitted_edges);auto cause=e;if(!w.debit(emit.work,e))return false;e=cause;if(!made||!emit.completed||!emit.observations_preserved)return false;
  tree_sampler sampler;sampling_validation_metrics checked_embedding{};if(!sampler.initialize(source,loading(m.query),e)||!sampler.verify(raw,loading(m.query),e,&checked_embedding))return false;
  uint64_t extent{},planned{};if(!checked_add(raw.nodes.size(),raw.edges.size(),extent)||!checked_mul(extent,raw.reference_sequence.size,planned)||!checked_mul(planned,4,planned))return fail(e,errc::overflow,0,"regional publication numerical admission overflows");if(planned>w.remaining())return fail(e,errc::resource_limit,planned,"regional publication numerical admission exceeds remaining WORK");
  tree_fitch scorer;fitch_metrics assigned{};fitch_validation_metrics checked{};auto options=assignment();options.max_node_site_work=w.remaining();if(!w.live(e)||!scorer.initialize(raw,loading(m.query),e))return false;
  const bool assigned_ok=scorer.reassign(fresh,loading(m.publication),options,assigned,e);cause=e;uint64_t cells{};if(!checked_add(assigned.node_site_cells,assigned.edge_site_cells,cells)||!w.debit(cells,e))return false;e=cause;if(!assigned_ok)return false;
  if(!w.live(e))return false;options.max_node_site_work=w.remaining();const bool checked_ok=scorer.verify(fresh,loading(m.verification),options,e,&checked);cause=e;if(!checked_add(checked.node_site_cells,checked.edge_site_cells,cells)||!w.debit(cells,e))return false;e=cause;if(!checked_ok||!check_native_observations(original,fresh,m.query,e))return false;
  uint64_t map_work{};if(!w.live(e))return false;const bool mapped=compose_native_witness_map(raw,fresh,nodes,m.query,fresh_raw,fresh_source,w.call(),map_work,e);cause=e;if(!w.debit(map_work,e))return false;e=cause;if(!mapped)return false;
  uint64_t total{},ua{};if(!native_tree_records(fresh,total,ua,e)||total!=expected||total!=assigned.score||total!=checked.score||ua!=assigned.ua_score||ua!=checked.ua_score)return e.code!=errc::none?false:fail(e,errc::invalid_graph,total,"regional whole publication contradicts root value");
  verified=true;if(!save_graph(source,".family.pb",m,w,e))return false;family_saved=true;if(!save_graph(fresh,".context.pb",m,w,e))return false;context_saved=true;
  {json_row r{w.out.stream,w.out.okay,"regional_publication"};r.u("value",total);r.u("actual_ua",ua);r.u("work",w.work.spent-before);r.u("ns",clock_ns()-began);r.b("source_dense_node_ids",s.dense);r.b("same_id_payload_claimed",s.dense);r.b("requested",true);r.b("source_saved",true);r.b("context_saved",true);r.b("published",true);r.b("whole_verified",true);r.b("observations_verified",true);r.b("source_member",true);r.b("value_exact",true);r.s("status","published");}return true;
 }();
 phase(w,"publication","",none,none,clock_ns()-began,w.work.spent-before,0,true,okay);
 if(okay){s.published=s.whole_verified=true;return true;}
 {json_row r{w.out.stream,w.out.okay,"regional_publication"};r.u("value",none);r.u("actual_ua",none);r.u("work",w.work.spent-before);r.u("ns",clock_ns()-began);r.b("source_dense_node_ids",s.dense);r.b("same_id_payload_claimed",false);r.b("requested",true);r.b("source_saved",family_saved);r.b("context_saved",context_saved);r.b("published",false);r.b("whole_verified",verified);r.b("observations_verified",verified);r.b("source_member",verified);r.b("value_exact",false);r.s("status",e.code==errc::resource_limit?"capped":"failed");}return false;
}
void outcome_row(const region& r,uint64_t index,const captured& a,uint64_t current,const char* decision,bool included,meter& w) noexcept {
 json_row row{w.out.stream,w.out.okay,"regional_outcome"};row.u("region",r.ordinal);row.u("outcome",index);row.u("origin",uint64_t(a.topology.origin));row.u("restart",a.topology.start);row.u("step",a.topology.step);row.u("generator_seed",a.topology.generator_seed);row.u("q_fixed_w",a.topology.contextual_total);row.u("current_value",current);row.u("copy_bytes",a.copy_bytes);row.u("copy_work",a.copy_work);row.u("weighted_inside",a.response_ready?a.inside:none);row.u("response_classes",a.response_ready?a.cells.size():0);row.u("original_columns",a.response_ready?a.sites.size():0);row.u("response_dump_count",a.response_ready?smaller(64,a.cells.size()):0);row.b("response_dump_complete",a.response_ready&&a.cells.size()<=64);row.b("local_endpoint_complete",a.copied);row.b("copied",a.copied);row.b("response_available",a.response_ready);row.b("response_complete",a.response_ready);row.b("upper_available",included);row.b("literal_included",included);row.b("complete_closure_trial",false);row.s("decision",decision);
}
void literal_row(const region& r,uint64_t i,const native_grammar_literal_plan_report& p,const native_grammar_literal_build_report& b,uint64_t work,uint64_t copies,bool plan_ok,bool build_ok,meter& w) noexcept {
 json_row row{w.out.stream,w.out.okay,"regional_literal"};row.u("region",r.ordinal);row.u("outcome",i);row.u("parent",r.port.parent);row.u("clade",r.port.clade);row.u("anchor",r.port.anchor);row.u("planned_nodes",p.planned_nodes);row.u("productions",p.productions);row.u("reused_subtrees",p.reused_subtrees);row.u("required_edges",p.required_edges);row.u("witness_edges",p.witness_edges);row.u("work",work);row.u("copy_bytes",copies);row.u("refusal",uint64_t(plan_ok?b.refusal:p.refusal));row.u("old_nodes",b.old_nodes);row.u("old_edges",b.old_edges);row.u("output_nodes",b.output_nodes);row.u("output_edges",b.output_edges);row.u("added_nodes",b.added_nodes);row.u("added_edges",b.added_edges);row.b("attempted",p.attempted);row.b("plan_complete",plan_ok&&p.completed);row.b("build_complete",build_ok&&b.completed);row.b("changed",p.changed);row.b("literal_included",build_ok&&b.completed);row.b("capped",(plan_ok?b.refusal:p.refusal)==native_grammar_literal_refusal::capacity);row.b("prefix_preserved",b.prefix_preserved);row.b("observations_preserved",b.observations_preserved);row.b("single_port",b.single_port);row.b("canonical_keys_unique",b.canonical_keys_unique);row.b("old_parses_preserved",b.old_parses_preserved);row.b("old_payload_preserved",b.old_payload_preserved);row.b("acyclic",b.acyclic);
}
bool candidate(const graph& current,const region& region_id,uint64_t index,const captured& a,native_grammar_literal_preparation& facts,uint64_t& paid,graph& output,memory_budget& output_memory,dag_fitch_chart& chart,dag_fitch_chart_metrics& charted,buffer<uint64_t>& incumbent,memory& m,meter& w,statistics& s,bool& adopted,bool& recorded,bool& included,error& e) noexcept {
 adopted=recorded=included=false;const auto original_value=s.value;auto record=[&](const char* decision,bool member) noexcept {outcome_row(region_id,index,a,original_value,decision,member,w);recorded=true;};if(!a.copied)return fail(e,errc::invalid_graph,index,"regional endpoint copy is unavailable");
 graph literal;native_context_local_materialization_report materialized{};const auto started=clock_ns(),before=w.work.spent;const auto view=a.view();if(!view.scope||!w.live(e))return false;
 const bool encoded=view.scope->materialize_local_topology(view,literal,loading(m.local_literal),m.query,w.call(),materialized,e);auto cause=e;if(!w.debit(materialized.work,e))return false;e=cause;phase(w,"local_materialization","",region_id.ordinal,index,clock_ns()-started,w.work.spent-before,materialized.copy_bytes,true,encoded);
 if(!encoded||!materialized.materialized||!materialized.observations_verified)return false;if(literal.root>=literal.nodes.size()||literal.nodes[literal.root].outgoing_count!=1)return fail(e,errc::invalid_graph,index,"regional local UA is not a single attachment");
 const auto root=literal.edges[literal.outgoing[literal.nodes[literal.root].outgoing_begin]].child;native_grammar_literal_plan plan{m.literal_plan};native_grammar_literal_plan_report planned{};native_grammar_literal_build_report built{};
 if(!w.live(e))return false;const auto plan_begin=clock_ns(),plan_before=w.work.spent;const bool planned_ok=facts.plan(current,literal,root,region_id.port,plan,m.query,planned,e,{},w.call());cause=e;if(!pay_facts(facts,paid,w,e))return false;e=cause;phase(w,"literal_plan","",region_id.ordinal,index,clock_ns()-plan_begin,w.work.spent-plan_before,planned.copy_bytes,true,planned_ok);
 if(!planned_ok){literal_row(region_id,index,planned,built,w.work.spent-plan_before,planned.copy_bytes,false,false,w);record("plan_refused",false);if(bounded(e)){s.capped|=e.code==errc::resource_limit;e={};return true;}return false;}
 if(a.topology.contextual_total>=original_value){literal_row(region_id,index,planned,built,w.work.spent-plan_before,planned.copy_bytes,true,false,w);record("deferred_nonstrict",false);return true;}
 if(!planned.changed)return fail(e,errc::invalid_graph,index,"represented fixed-W literal would contradict exact Current optimum");
 if(!w.live(e))return false;const auto build_begin=clock_ns(),build_before=w.work.spent;
 const bool built_ok=facts.build(current,plan.view(),output,loading(output_memory),m.query,built,e,{},w.call());cause=e;if(!pay_facts(facts,paid,w,e))return false;e=cause;phase(w,"literal_build","",region_id.ordinal,index,clock_ns()-build_begin,w.work.spent-build_before,built.copy_bytes,true,built_ok);
 uint64_t copied{};if(planned.copy_bytes==none||built.copy_bytes==none||!checked_add(planned.copy_bytes,built.copy_bytes,copied))copied=none;literal_row(region_id,index,planned,built,w.work.spent-plan_before,copied,true,built_ok,w);
 if(!built_ok){record("build_refused",false);if(bounded(e)){s.capped|=e.code==errc::resource_limit;e={};return true;}return false;}
 if(!built.completed||!built.changed||!built.prefix_preserved||!built.observations_preserved||!built.single_port||!built.canonical_keys_unique||!built.old_parses_preserved||!built.old_payload_preserved||!built.acyclic)return fail(e,errc::invalid_graph,index,"regional literal build lacks preservation proof");
 included=true;const auto repair_begin=clock_ns(),repair_before=w.work.spent;auto prior=charted.work;dag_fitch_chart_extension_limits limits{};limits.max_work=w.call();if(!w.live(e))return false;
 bool complete=chart.extend_source(output,m.query,limits,charted,e,{},w.remaining());cause=e;if(charted.work<prior||!w.debit(charted.work-prior,e))return false;e=cause;complete=complete&&charted.extension.adopted;
 if(complete){prior=charted.work;if(!w.live(e))complete=false;else{const bool solved=chart.solve(m.query,charted,e,{},w.remaining());cause=e;if(charted.work<prior||!w.debit(charted.work-prior,e))return false;e=cause;complete=solved&&charted.completed&&charted.optimal;}}
 const bool inequality=complete&&charted.best_score<=smaller(original_value,a.topology.contextual_total);
 const auto repair_work=w.work.spent-repair_before,repair_ns=clock_ns()-repair_begin;
 phase(w,"retained_repair","",region_id.ordinal,index,repair_ns,repair_work,0,true,complete);
 bool supported=false;if(inequality)supported=support(chart,charted,incumbent,m,w,region_id.ordinal,index,e);
 {json_row row{w.out.stream,w.out.okay,"regional_repair"};row.u("region",region_id.ordinal);row.u("outcome",index);row.u("before_value",original_value);row.u("value",complete?charted.best_score:none);row.u("lower",charted.lower_bound_available?charted.lower_bound:0);row.u("upper",charted.witness_available?charted.best_score:none);row.u("q_fixed_w",a.topology.contextual_total);row.u("work",repair_work);row.u("map_work",charted.extension.mapping_work);row.u("repair_work",charted.extension.repair_work);row.u("reused_nodes",charted.extension.reused_nodes);row.u("affected_nodes",charted.extension.affected_nodes);row.b("attempted",true);row.b("complete",complete);row.b("value_exact",complete);row.b("upper_available",true);row.b("adopted",supported);row.b("inequality_verified",inequality);}
 if(!complete){record("repair_incomplete",true);return e.code!=errc::none?false:fail(e,errc::resource_limit,index,"regional retained root repair incomplete");}if(!inequality)return fail(e,errc::invalid_graph,index,"regional repaired root exceeds attained fixed-W upper bound");
 if(!supported){record("repair_incomplete",true);return false;}
 s.value=charted.best_score;s.exact=true;++s.macros;adopted=true;record("adopted",true);return true;
}
}
bool execute(const char* source_path,const char* witness_path,memory& m,meter& w,statistics& s,error& e) noexcept {
 {json_row r{w.out.stream,w.out.okay,"regional_policy"};r.s("producer",w.p.multifurcation_exchange?"multifurcation_exchange":"region_solver");r.s("working_witness_origin","input_witness");r.b("target_input",false);r.b("strict_only",true);r.b("complete_closure_trial",false);r.b("search_exhausted",false);r.u("work_limit",w.p.work);r.u("soft_ns",w.p.ns);r.u("call_work",w.p.call);r.u("search_work",w.p.search_work);r.u("trials_limit",w.p.trials);r.u("accepts_limit",w.p.accepts);r.u("engine",uint64_t(w.p.engine));r.u("starts",w.p.starts);r.u("rounds",w.p.rounds);r.u("sampled_targets",w.p.sampled);r.u("seed",w.p.seed);r.u("min_leaves",w.p.minimum);r.u("max_leaves",w.p.maximum);r.u("regions_limit",w.p.regions);r.u("outcomes_limit",w.p.outcomes);r.u("macros_limit",w.p.macros);r.u("production_nodes",w.p.production_nodes);r.u("production_edges",w.p.production_edges);r.u("reserved_bytes",memory::reservation);r.b("explicit_regions",w.p.carrier_count!=0);r.b("output_requested",w.p.prefix!=nullptr);}
 static_assert(memory::reservation<16*gib);
 uint64_t cleanup_began{};
 struct retirement_footer {meter& w;uint64_t& began;~retirement_footer(){if(began)phase(w,"retirement","",none,none,clock_ns()-began,0,0,true,true);}} cleanup_end{w,cleanup_began};
 graph source,input_w,working,slots[2];dag_fitch_chart chart;dag_fitch_chart_metrics charted{};
 native_grammar_literal_preparation facts;native_grammar_literal_witness_map mapping{m.witness_map};uint64_t facts_paid{};
 buffer<uint64_t> assigned_to_input{m.metadata},incumbent{m.metadata};buffer<region> regions{m.metadata};
 native_context_witness shared;native_context_boundary boundaries[8];native_context_boundary_report boundary_reports[8]{};
 bool baseline_emitted=false,witness_checked=false;const graph* current=&source;unsigned slot{};
 auto stop=[&](const char* reason) noexcept {return soft(s,reason,e);};
 struct retirement_start {uint64_t& began;~retirement_start(){began=clock_ns();}} cleanup_start{cleanup_began};
 if(!input(source_path,source,m.source,"source",w,e)||!input(witness_path,input_w,m.input_witness,"witness",w,e)){if(stop("budget_cap")){baseline_row(w,s,false,false);return true;}return false;}
 s.dense=true;for(uint64_t i=0;i<source.nodes.size();++i){if(!w.debit(1,e))return false;s.dense=s.dense&&source.nodes[i].source_id>=0&&uint64_t(source.nodes[i].source_id)==i;}
 if(!verify_witness(source,input_w,working,assigned_to_input,m,w,s.working,s.working_ua,e)){if(stop("witness_cap")){baseline_row(w,s,false,false);return true;}return false;}witness_checked=true;
 if(!initialize_facts(source,facts,facts_paid,m,w,e)){if(stop("preparation_cap")){baseline_row(w,s,true,false);return true;}return false;}
 {if(!w.live(e)){if(stop("witness_cap")){baseline_row(w,s,true,false);return true;}return false;}const auto began=clock_ns(),before=w.work.spent;native_grammar_literal_witness_report r{};const bool captured=facts.capture_witness(source,working,mapping,m.query,r,e,{},w.call());const auto cause=e;if(!pay_facts(facts,facts_paid,w,e))return false;e=cause;phase(w,"witness_maps","",none,none,clock_ns()-began,w.work.spent-before,r.copy_bytes,true,captured&&r.completed&&r.member&&r.maps_ready);
  if(!captured){if(stop("witness_cap")){baseline_row(w,s,true,false);return true;}return false;}if(!r.completed||!r.member||!r.maps_ready||!r.observations_verified||!mapping.usable())return fail(e,errc::invalid_graph,0,"regional supplied W is not a coherent Source member");s.source_member=true;}
 if(!root_start(source,chart,charted,m,w,e)){if(stop("baseline_cap")){baseline_row(w,s,true,true);return true;}return false;}
 s.initial=s.value=charted.best_score;s.exact=true;if(s.value>s.working)return fail(e,errc::invalid_graph,s.value,"regional Source optimum exceeds verified member W");
 baseline_row(w,s,true,true);baseline_emitted=true;
 if(!support(chart,charted,incumbent,m,w,none,none,e)){if(stop("baseline_cap"))return true;return false;}
 if(!select_regions(source,input_w,working,assigned_to_input,mapping,regions,m,w,e)){if(stop("budget_cap"))return true;return false;}s.selected=regions.size();mapping.reset();
 if(regions.empty()){s.stop=w.p.carrier_count?"unsupported_scope":"no_region";s.schedule_complete=s.complete=true;if(w.p.prefix&&!publish(*current,source,incumbent,s.value,m,w,s,e)){if(stop("publication_cap"))return true;return false;}return true;}
 {if(!w.live(e)){if(!stop("preparation_cap"))return false;goto finish;}const auto began=clock_ns(),before=w.work.spent;native_context_witness_report r{};const bool prepared=shared.initialize(working,m.witness_preparation,m.boundary_scratch,{source_nodes,1000000,w.remaining()},r,e);const auto cause=e;if(!w.debit(r.work,e))return false;e=cause;phase(w,"shared_preparation","",none,none,clock_ns()-began,w.work.spent-before,0,true,prepared&&r.prepared);if(!prepared||!r.prepared){if(!stop("preparation_cap"))return false;goto finish;}}
 {uint64_t carriers[8]{};native_context_boundary* outputs[8]{};for(size_t i=0;i<regions.size();++i){carriers[i]=regions[i].carrier;outputs[i]=&boundaries[i];}if(!w.live(e)){if(!stop("preparation_cap"))return false;goto finish;}const auto began=clock_ns(),before=w.work.spent;native_context_boundary_batch_report batch{};
  const bool prepared=native_context_boundary::initialize_batch(shared,carriers,outputs,regions.size(),m.boundaries,m.boundary_scratch,{source_nodes,w.p.maximum,1000000,w.remaining()},boundary_reports,batch,e);const auto cause=e;if(!w.debit(batch.work,e))return false;e=cause;phase(w,"boundary_preparation","",none,none,clock_ns()-began,w.work.spent-before,0,true,prepared&&batch.completed);
  for(size_t i=0;i<regions.size();++i)region_row(regions[i],w,prepared&&boundary_reports[i].prepared,prepared?"selected":"preparation_cap");
  if(!prepared||!batch.completed){if(!stop("preparation_cap"))return false;goto finish;}
  for(size_t i=0;i<regions.size();++i)if(boundary_reports[i].target_nodes!=regions[i].nodes||boundary_reports[i].target_leaves!=regions[i].leaves||boundary_reports[i].identity_total!=s.working)return fail(e,errc::invalid_graph,i,"regional prepared boundary disagrees with selected W region");
 }
 {
 captures bank{m};bool halt=false;size_t processed{};
 for(size_t i=0;i<regions.size()&&!halt;++i){const auto& r=regions[i];if(!w.live(e)){if(!stop("budget_cap"))return false;break;}if(s.macros==w.p.macros){s.stop="macro_cap";s.capped=true;s.complete=false;break;}
  const auto& incoming=current->edges[r.selected_edge];if(incoming.parent!=r.port.parent||incoming.clade!=r.port.clade||incoming.child!=r.port.anchor)return fail(e,errc::invalid_graph,r.selected_edge,"regional original witness Source tuple no longer preserved");
  native_context_local_report local{};if(!perform_search(working,r,boundaries[i],m,w,bank,local,s,e)){if(!stop("search_cap"))return false;halt=true;break;}
  ++processed;
  for(uint64_t j=0;j<bank.count;++j){if(s.macros==w.p.macros){s.stop="macro_cap";s.capped=true;s.complete=false;halt=true;for(uint64_t k=j;k<bank.count;++k)outcome_row(r,k,bank.rows[k],s.value,"unselected",false,w);break;}
   graph& output=slots[slot];if(&output==current)return fail(e,errc::invalid_graph,slot,"regional output aliases Current");release(output);auto& output_memory=slot?m.candidate1:m.candidate0;bool adopted{},recorded{},included{};
   const bool handled=candidate(*current,r,j,bank.rows[j],facts,facts_paid,output,output_memory,chart,charted,incumbent,m,w,s,adopted,recorded,included,e);
   if(!recorded)outcome_row(r,j,bank.rows[j],s.value,"budget_cap",included,w);
   if(!handled){if(!stop("repair_cap"))return false;halt=true;break;}
   if(adopted){current=&output;slot^=1;facts.reset();facts_paid=0;if(!initialize_facts(*current,facts,facts_paid,m,w,e)){if(!stop("preparation_cap"))return false;halt=true;break;}}
  }
  bank.reset(m);
 }
 s.schedule_complete=s.attempted==regions.size();
 if(processed==regions.size()&&!halt){s.complete=true;s.stop="bounded_complete";}
 }
finish:
 {const auto began=clock_ns();facts.reset();mapping.reset();for(auto& b:boundaries)b.reset();shared.reset();phase(w,"retirement","",none,none,clock_ns()-began,0,0,true,true);}
 if(w.p.prefix&&s.exact&&!incumbent.empty()){if(!publish(*current,source,incumbent,s.value,m,w,s,e)){if(!stop("publication_cap"))return false;}}
 if(!baseline_emitted)baseline_row(w,s,witness_checked,false);return true;
}
}
