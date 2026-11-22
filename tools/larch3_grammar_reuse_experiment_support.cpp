#include "larch3_grammar_reuse_experiment.hpp"
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include <string.h>

namespace grammar_reuse_experiment {
namespace {
bool number(const char* p,uint64_t& value) noexcept {value=0;if(!p||!*p)return false;
 for(;*p;++p)if(*p<'0'||*p>'9'||!checked_mul(value,10,value)||!checked_add(value,uint64_t(*p-'0'),value))return false;return true;}
bool take(ledger& work,uint64_t began,const policy& p,error& err,uint64_t count=1) noexcept {
 if(!(work.spent&1023)&&soft_stop(began,p.common))return fail(err,errc::resource_limit,work.spent,"reuse discovery soft deadline");return work.debit(count,err);
}
struct node_info {uint64_t leaves{},groups{},frontier{};};
bool geometry(const graph& source,const dag_fitch_chart& base,buffer<node_info>& info,ledger& work,uint64_t began,const policy& p,error& err) noexcept {
 if(!info.resize(source.nodes.size(),err))return false;
 for(size_t at=source.topological.size();at;--at){if(!take(work,began,p,err))return false;const auto id=source.topological[at-1];const auto& n=source.nodes[id];
  dag_fitch_chart_node_metrics charted{};if(!base.inspect_node(id,charted,err))return false;
  if(n.kind!=node_kind::ua&&(!charted.frontier_complete||!charted.frontier_rows))return fail(err,errc::invalid_graph,id,"port pressure requires complete Base frontiers");
  info[id].frontier=charted.frontier_rows;if(n.kind==node_kind::leaf){info[id].leaves=1;continue;}
  uint64_t last=none;for(uint64_t j=0;j<n.outgoing_count;++j){if(!take(work,began,p,err))return false;const auto& edge=source.edges[source.outgoing[n.outgoing_begin+j]];
   if(edge.clade!=last){if(!checked_add(info[id].leaves,info[edge.child].leaves,info[id].leaves))return fail(err,errc::overflow,id,"port geometry overflow");++info[id].groups;last=edge.clade;}}
 }return true;
}
bool recipes(const graph& source,const buffer<node_info>& info,uint64_t parent,uint64_t clade,port_plan& plan,
 ledger& work,uint64_t began,const policy& p,error& err) noexcept {
 plan.port={parent,clade};plan.root=none;uint64_t tuples{};const auto& node=source.nodes[parent];
 for(uint64_t at=0;at<node.outgoing_count&&tuples<p.common.discovery_limit;++at){if(!take(work,began,p,err))return false;const auto& edge=source.edges[source.outgoing[node.outgoing_begin+at]];
  if(edge.clade!=clade||source.nodes[edge.child].kind!=node_kind::inner||info[edge.child].groups!=2)continue;
  const auto& root=source.nodes[edge.child];
  for(uint64_t j=0;j<root.outgoing_count&&tuples<p.common.discovery_limit;++j){if(!take(work,began,p,err))return false;const auto nested=source.outgoing[root.outgoing_begin+j],inner=source.edges[nested].child;
   if(source.nodes[inner].kind!=node_kind::inner||info[inner].groups!=2)continue;
   for(unsigned variant=0;variant<2&&tuples<p.common.discovery_limit;++variant){if(!take(work,began,p,err))return false;++tuples;
    plan.raw[plan.raw_count++]={parent,clade,edge.child,nested,variant?native_grammar_reassociation::b_with_c:native_grammar_reassociation::a_with_c};
    if(plan.root==none||edge.child<plan.root)plan.root=edge.child;
   }
  }
 }
 if(plan.root!=none)plan.leaves=info[plan.root].leaves;return true;
}
uint64_t capped_add(uint64_t a,uint64_t b) noexcept {return b>=1000000-a?1000000:a+b;}
uint64_t option_add(uint64_t a,uint64_t b) noexcept {return b>=1000001-a?1000001:a+b;}
bool pressure(const graph& source,const buffer<node_info>& info,port_plan& plan,roles& memory,ledger& work,uint64_t began,const policy& p,error& err) noexcept {
 buffer<uint8_t> ancestor{memory.query,true};buffer<uint64_t> pending{memory.query,true};if(!ancestor.resize(source.nodes.size(),err)||!pending.push(plan.port.parent,err))return false;ancestor[plan.port.parent]=1;
 while(!pending.empty()){if(!take(work,began,p,err))return false;const auto id=pending[pending.size()-1];pending.pop();const auto& node=source.nodes[id];
  for(uint64_t j=0;j<node.incoming_count;++j){if(!take(work,began,p,err))return false;const auto parent=source.edges[source.incoming[node.incoming_begin+j]].parent;
   if(!ancestor[parent]){ancestor[parent]=1;if(!pending.push(parent,err))return false;}}
 }
 uint64_t result{};
 for(uint64_t id=0;id<source.nodes.size();++id){if(!take(work,began,p,err))return false;if(!ancestor[id])continue;const auto& node=source.nodes[id];
  if(node.incoming_count>1)result=capped_add(result,node.incoming_count-1);uint64_t continuation=id==plan.port.parent?plan.port.clade:none;
  for(uint64_t j=0;j<node.outgoing_count;++j){if(!take(work,began,p,err))return false;const auto& edge=source.edges[source.outgoing[node.outgoing_begin+j]];
   if(ancestor[edge.child]){if(continuation!=none&&continuation!=edge.clade)return fail(err,errc::invalid_graph,id,"proper port occupies overlapping continuation groups");continuation=edge.clade;}}
  uint64_t last=none,options{};const auto close=[&]() noexcept {if(last!=none&&last!=continuation&&options>1)result=capped_add(result,options-1);};
  for(uint64_t j=0;j<node.outgoing_count;++j){if(!take(work,began,p,err))return false;const auto& edge=source.edges[source.outgoing[node.outgoing_begin+j]];
   if(edge.clade!=last){close();last=edge.clade;options=0;}options=option_add(options,info[edge.child].frontier);}
  close();
 }plan.pressure=result;return true;
}
struct port_order {const buffer<port_plan>& plans;ledger& work;uint64_t began;const policy& p;error& err;};
bool compare_ports(void* raw,uint64_t a,uint64_t b,int& value) noexcept {
 auto& c=*static_cast<port_order*>(raw);if(!take(c.work,c.began,c.p,c.err))return false;const auto& x=c.plans[a];const auto& y=c.plans[b];
 value=x.pressure!=y.pressure?(x.pressure>y.pressure?-1:1):x.leaves!=y.leaves?(x.leaves>y.leaves?-1:1):x.port.parent!=y.port.parent?(x.port.parent<y.port.parent?-1:1):
  x.port.clade!=y.port.clade?(x.port.clade<y.port.clade?-1:1):x.root<y.root?-1:x.root>y.root?1:0;return true;
}
} // namespace
bool parse_cli(int argc,char** argv,policy& p) noexcept {
 if(argc<4)return false;
 for(int i=4;i<argc;++i){const auto* key=argv[i];if(!strcmp(key,"--screen-only")){p.screen_only=true;continue;}if(++i==argc)return false;
  if(!strcmp(key,"--output-prefix")){p.common.output_prefix=argv[i];continue;}uint64_t n{};if(!number(argv[i],n))return false;
  if(!strcmp(key,"--bank"))p.common.bank=n;else if(!strcmp(key,"--min-leaves"))p.common.min_leaves=n;else if(!strcmp(key,"--max-leaves"))p.common.max_leaves=n;
  else if(!strcmp(key,"--geometry-limit"))p.common.discovery_limit=n;else if(!strcmp(key,"--screen-ports"))p.max_ports=n;else if(!strcmp(key,"--screen-work"))p.screen_work=n;
  else if(!strcmp(key,"--pair-work"))p.pair_work=n;else if(!strcmp(key,"--discovery-work"))p.common.discovery_work=n;
  else if(!strcmp(key,"--chart-work"))p.common.chart_work=n;else if(!strcmp(key,"--local-work"))p.common.local_work=n;else if(!strcmp(key,"--outside-work"))p.common.outside_work=n;
  else if(!strcmp(key,"--expected-score"))p.common.expected_score=n;else if(!strcmp(key,"--scan-seconds")){if(!checked_mul(n,1000000000,p.common.scan_ns))return false;}else return false;
 }
 return p.common.bank>=4&&p.common.bank<=16&&p.common.min_leaves>=4&&p.common.min_leaves<=p.common.max_leaves&&p.common.max_leaves<=128&&
  finite(p.common.discovery_limit)&&p.common.discovery_limit<=256&&finite(p.max_ports)&&p.max_ports<=4&&finite(p.screen_work)&&finite(p.pair_work)&&
  finite(p.common.discovery_work)&&finite(p.common.chart_work)&&finite(p.common.local_work)&&finite(p.common.outside_work)&&finite(p.common.scan_ns)&&p.common.expected_score!=none;
}
void usage_cli() noexcept {fputs("usage: larch3-grammar-reuse-experiment SOURCE WITNESS REPORT [--output-prefix PREFIX] [--screen-only]\n"
 "  --screen-ports N (<=4), --bank N (4..16), --geometry-limit N (<=256), --min-leaves N (>=4), --max-leaves N (<=128)\n"
 "  --discovery-work N (100M), --screen-work N (3.2B), --pair-work N (6.4B), --scan-seconds N (30 each phase)\n"
 "  --chart-work N (200B), --local-work N (200M), --outside-work N (200M per screened port), --expected-score N (11870)\n"
 "Frozen first qualifying port: complete outside>=2 and>=4 changed distinct structural insertions. No score-based selection.\n",stderr);}
void extra_roles::report(report_file& out) const noexcept {
 const memory_budget* all[]={&preparation,&profiles};const char* names[]={"patch_preparation","profile_bank"};
 for(unsigned i=0;i<2;++i){json_row row{out.stream,out.okay,"budget"};row.s("role",names[i]);row.u("limit_bytes",all[i]->limit());row.u("current_bytes",all[i]->current());row.u("peak_bytes",all[i]->peak());row.u("copy_bytes",all[i]->tracked_copy_bytes());}
}
void patch_event(report_file& out,const char* phase,uint64_t port,uint64_t recipe,const native_grammar_patch_report& p,uint64_t delta,const error& err) noexcept {
 json_row row{out.stream,out.okay,"patch"};row.s("phase",phase);row.u("port_index",port);row.u("recipe",recipe);row.u("work",p.work);row.u("charged_work",delta);row.u("ns",p.total_ns);
 row.u("copy_bytes",p.copy_bytes);row.u("set_node_visits",p.set_node_visits);row.u("set_ns",p.set_ns);row.u("source_validation_ns",p.source_validation_ns);row.u("output_validation_ns",p.output_validation_ns);row.u("finalization_ns",p.finalization_ns);
 row.u("root",p.root);row.u("inner",p.inner);row.u("attachment_edge",p.attachment_edge);row.u("added_nodes",p.added_nodes);row.u("added_edges",p.added_edges);row.u("error",uint64_t(err.code));
 row.b("complete",p.completed);row.b("changed",p.changed);row.b("single_port",p.single_port);row.b("prefix_preserved",p.prefix_preserved);row.b("observations_preserved",p.observations_preserved);row.b("canonical_keys_unique",p.canonical_keys_unique);
}
void preparation_event(report_file& out,const char* phase,uint64_t port,const native_grammar_patch_preparation_report& p,uint64_t delta) noexcept {
 json_row row{out.stream,out.okay,"patch_preparation"};row.s("phase",phase);row.u("port_index",port);row.u("work",p.work);row.u("work_delta",delta);row.u("initialization_work",p.initialization_work);row.u("build_work",p.build_work);
 row.u("attempts",p.attempts);row.u("adoptions",p.adoptions);row.u("copy_bytes",p.copy_bytes);row.u("set_node_visits",p.set_node_visits);row.u("set_ns",p.set_ns);row.u("validation_ns",p.validation_ns);row.u("total_ns",p.total_ns);row.u("owner_peak_bytes",p.owner_peak_bytes);row.b("prepared",p.prepared);row.b("pending",p.pending);
}
namespace {
bool classify_bank(const graph& source,port_plan& plan,uint64_t port_index,const policy& p,roles& memory,extra_roles& extra,ledger& work,uint64_t began,
 bool& was_capped,report_file& out,error& err) noexcept {
 graph first,second;native_grammar_patch_preparation preparation;native_grammar_patch_preparation_report observed{};
 const native_grammar_patch_preparation_limits limits{source_nodes,source_edges,work.remaining(),p.common.discovery_limit};
 const bool initialized=preparation.initialize(source,plan.port.parent,plan.port.clade,extra.preparation,memory.query,limits,observed,err);
 if(!work.debit(observed.work,err))return false;preparation_event(out,"screen_initialize",port_index,observed,observed.work);if(!initialized)return false;
 const graph* current=&source;graph* slots[]={&first,&second};memory_budget* providers[]={&memory.candidate0,&memory.candidate1};unsigned slot{};
 uint64_t attempts{},noops{},refusals{},attachments[16]{};bool cap=false;
 for(uint64_t i=0;i<plan.raw_count&&plan.recipes<p.common.bank;++i){if(soft_stop(began,p.common)||!work.remaining()){cap=true;break;}++attempts;
  graph& candidate=*slots[slot];native_grammar_patch_report patched{};const auto before=observed.work;error refusal{};
  const bool built=preparation.build(*current,plan.raw[i],candidate,loading(*providers[slot]),memory.query,patched,refusal,{},smaller(200000000,work.remaining()));
  if(!preparation.inspect(observed,err)||observed.work<before||!work.debit(observed.work-before,err))return false;patch_event(out,"screen",port_index,i,patched,observed.work-before,refusal);
  if(!built||!patched.completed){preparation.discard();candidate.~graph();::new(static_cast<void*>(&candidate))graph{};
   if(refusal.code==errc::unsupported){++refusals;out.problem("screen_collision",refusal);continue;}
   if(refusal.code==errc::resource_limit){out.problem("screen_patch_cap",refusal);cap=true;break;}err=refusal;return false;}
  if(!patched.changed){++noops;preparation.discard();candidate.~graph();::new(static_cast<void*>(&candidate))graph{};continue;}
  if(!patched.single_port||!patched.prefix_preserved||!patched.observations_preserved||!patched.canonical_keys_unique)return fail(err,errc::invalid_graph,i,"screen patch lacks full structural receipt");
  for(uint64_t j=0;j<plan.recipes;++j)if(attachments[j]==patched.attachment_edge)return fail(err,errc::invalid_graph,i,"screen changed attachment repeated");
  attachments[plan.recipes]=patched.attachment_edge;plan.recipe[plan.recipes++]=plan.raw[i];if(!preparation.adopt(candidate,err))return false;
  const graph* old=current;current=&candidate;slot^=1u;if(old!=&source){auto* retired=const_cast<graph*>(old);retired->~graph();::new(static_cast<void*>(retired))graph{};}
 }
 if(!preparation.inspect(observed,err))return false;preparation_event(out,"screen_final",port_index,observed,0);
 {json_row row{out.stream,out.okay,"screen_bank"};row.u("port_index",port_index);row.u("raw_recipes",plan.raw_count);row.u("attempted",attempts);row.u("noops",noops);row.u("unsupported",refusals);row.u("changed_distinct",plan.recipes);
  row.b("qualified",plan.recipes>=4);row.b("bank_count_cap",plan.recipes==p.common.bank);row.b("capped",cap);row.b("score_read",false);}
 was_capped=cap;return true;
}
} // namespace
bool screen(const graph& source,const graph& witness,const dag_fitch_chart& base,const policy& p,roles& memory,extra_roles& extra,
 native_grammar_outside& outside,screen_result& result,report_file& out,error& err) noexcept {
 const auto began=clock_ns();ledger discovery{p.common.discovery_work,0},work{p.screen_work,0};
 struct footer {screen_result& result;ledger& discovery;ledger& work;uint64_t began;const policy& p;report_file& out;error& err;
  ~footer(){result.discovery_work=discovery.spent;result.work=work.spent;result.ns=clock_ns()-began;result.deadline=soft_stop(began,p.common);result.capped|=err.code==errc::resource_limit;
   json_row row{out.stream,out.okay,"screen_summary"};row.b("qualified",result.qualified);row.b("capped",result.capped);row.b("deadline",result.deadline);row.b("catalogue_prefix_capped",result.geometry_prefix_capped);
   row.u("examined_ports",result.examined_ports);row.u("matched_ports",result.matched_ports);row.u("bank",result.selected.recipes);row.u("discovery_work",discovery.spent);row.u("screen_work",work.spent);row.u("ns",result.ns);row.b("global_port_ranking_claim",false);}
 } measured{result,discovery,work,began,p,out,err};
 native_context_witness shared;native_context_witness_report joined{};const bool shared_ok=shared.initialize(witness,memory.witness_preparation,memory.query,
  {.max_nodes=source_nodes,.max_classes=1000000,.max_work=discovery.remaining()},joined,err);
 if(!discovery.debit(joined.work,err))return false;
 {json_row row{out.stream,out.okay,"witness_preparation"};row.u("work",joined.work);row.u("ns",joined.prepare_ns);row.b("complete",joined.prepared);}
 if(!shared_ok){result.capped=err.code==errc::resource_limit;return false;}
 buffer<node_info> info{memory.metadata};buffer<port_plan> catalogue{memory.metadata};buffer<uint64_t> order{memory.metadata};
 if(!geometry(source,base,info,discovery,began,p,err)){result.capped=err.code==errc::resource_limit;return false;}
 const auto total_leaves=info[source.root].leaves;bool catalogue_done=false;
 for(uint64_t parent=0;parent<source.nodes.size()&&!catalogue_done;++parent){const auto& node=source.nodes[parent];uint64_t last=none;
  for(uint64_t j=0;j<node.outgoing_count;++j){if(!take(discovery,began,p,err))return false;const auto& edge=source.edges[source.outgoing[node.outgoing_begin+j]];
   if(edge.clade==last)continue;last=edge.clade;const auto leaves=info[edge.child].leaves;
   if(leaves<p.common.min_leaves||leaves>p.common.max_leaves||leaves>=total_leaves)continue;port_plan candidate{};
   if(!recipes(source,info,parent,edge.clade,candidate,discovery,began,p,err))return false;if(candidate.raw_count<4)continue;
   if(catalogue.size()==p.common.discovery_limit){result.geometry_prefix_capped=true;catalogue_done=true;break;}
   if(!catalogue.push(candidate,err))return false;
  }
 }
 for(size_t i=0;i<catalogue.size();++i){if(!pressure(source,info,catalogue[i],memory,discovery,began,p,err)||!order.push(i,err))return false;
  json_row row{out.stream,out.okay,"catalogue"};row.u("ordinal",i);row.u("parent",catalogue[i].port.parent);row.u("clade",catalogue[i].port.clade);row.u("root",catalogue[i].root);row.u("leaves",catalogue[i].leaves);row.u("pressure",catalogue[i].pressure);row.u("raw_recipes",catalogue[i].raw_count);row.b("score_read",false);}
 port_order ranking{catalogue,discovery,began,p,err};if(!ogi::fallible_sort_u64(order.data(),order.size(),compare_ports,&ranking))return false;
 for(const auto ordinal:order){if(result.matched_ports==p.max_ports||soft_stop(began,p.common))break;if(!work.remaining()){result.capped=true;break;}++result.examined_ports;auto candidate=catalogue[ordinal];
  if(!discovery.remaining())return fail(err,errc::resource_limit,discovery.spent,"discovery WORK exhausted before Source clade matching");
  uint64_t match_work{},carrier=none;error unmatched{};const bool matched=shared.match_clade(source,candidate.root,memory.query,discovery.remaining(),match_work,carrier,unmatched);
  if(!discovery.debit(match_work,err))return false;
  {json_row row{out.stream,out.okay,"port_match"};row.u("catalogue",ordinal);row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);row.u("work",match_work);row.u("carrier",carrier);row.b("matched",matched);row.u("error",uint64_t(unmatched.code));}
  if(!matched){if(unmatched.code==errc::resource_limit){result.capped=true;err=unmatched;return false;}if(unmatched.code==errc::overflow||unmatched.code==errc::malformed){err=unmatched;return false;}continue;}
  candidate.carrier=carrier;const auto screen_index=result.matched_ports++;outside.reset();native_grammar_outside_report measured_outside{};native_grammar_outside_limits limits{};
  limits.max_work=smaller(p.common.outside_work,work.remaining());limits.max_rows=4096;limits.max_context_edges=1000000;
  const bool outside_ok=outside.initialize(source,source,base,candidate.port,memory.outside,memory.query,limits,measured_outside,err);
  if(!work.debit(measured_outside.work,err))return false;
  {json_row row{out.stream,out.okay,"screen_outside"};row.u("port_index",screen_index);row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);row.u("work",measured_outside.work);row.u("rows",measured_outside.target_rows);
   row.u("products",measured_outside.products);row.u("copy_bytes",measured_outside.copy_bytes);row.u("ns",measured_outside.total_ns);row.b("complete",measured_outside.completed);row.b("initialized",measured_outside.initialized);row.u("stop",uint64_t(measured_outside.stop));}
  if(!outside_ok){if(err.code!=errc::resource_limit)return false;result.capped=true;out.problem("screen_outside_cap",err);err={};continue;}
  if(!measured_outside.completed||!measured_outside.initialized){result.capped=true;continue;}if(measured_outside.target_rows<2)continue;
  if(soft_stop(began,p.common))break;if(!work.remaining()){result.capped=true;break;}
  bool bank_capped=false;if(!classify_bank(source,candidate,screen_index,p,memory,extra,work,began,bank_capped,out,err)){
   if(err.code==errc::unsupported){out.problem("screen_preparation_refusal",err);err={};continue;}result.capped=err.code==errc::resource_limit;return false;}
  result.capped|=bank_capped;if(candidate.recipes>=4){result.qualified=true;result.selected=candidate;result.changed=candidate.recipes;
   json_row row{out.stream,out.okay,"selected_port"};row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);row.u("source_root",candidate.root);row.u("witness_carrier",candidate.carrier);
   row.u("leaves",candidate.leaves);row.u("pressure",candidate.pressure);row.u("outside_rows",measured_outside.target_rows);row.u("bank",candidate.recipes);row.b("score_read",false);return true;}
 }
 outside.reset();return true;
}
bool prepare_cold_local(const graph& candidate,uint64_t source_root,uint64_t index,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
 const policy& p,roles& memory,ledger& work,cold_local& local,report_file& out,error& err) noexcept {
 if(!work.remaining())return fail(err,errc::resource_limit,work.spent,"no remaining cold-local WORK");
 native_chart_part_extraction_report extracted{};const bool emitted=extract_native_chart_part(candidate,source_root,local.local,loading(memory.local_graph),memory.query,
  extraction(smaller(p.common.local_work,work.remaining())),extracted,err,&local.nodes,&local.edges);
 if(!work.debit(extracted.work,err))return false;
 {json_row row{out.stream,out.okay,"cold_local_extraction"};row.u("proposal",index);row.u("work",extracted.work);row.u("ns",extracted.total_ns);row.u("copy_bytes",extracted.copy_bytes);row.b("complete",extracted.completed);}
 if(!emitted||!extracted.completed)return err.code!=errc::none?false:fail(err,errc::resource_limit,index,"cold-local extraction incomplete");
 for(size_t i=0;i<local.nodes.size();++i)if(local.nodes[i]==source_root)local.root=i;
 if(local.root==none)return fail(err,errc::invalid_graph,index,"cold-local extraction lost regional root");const auto before=work.spent,began=clock_ns();
 const bool basis_ok=local_basis(local.local,patterns,local.active,local.terminals,local.masks,work,err);
 {json_row row{out.stream,out.okay,"cold_local_basis"};row.u("proposal",index);row.u("work",work.spent-before);row.u("ns",clock_ns()-began);row.u("mask_cells",local.masks.size());row.b("complete",basis_ok);}
 if(!basis_ok||!work.remaining())return err.code!=errc::none?false:fail(err,errc::resource_limit,index,"cold-local basis exhausted WORK");
 const dag_fitch_chart_profile_basis basis{local.active.data(),local.active.size(),local.terminals.data(),local.terminals.size(),local.masks.data(),local.masks.size(),patterns.data(),patterns.size(),0};
 const auto chart_begin=clock_ns();const bool solved=local.chart.initialize_profiles(local.local,memory.local_chart,memory.local_scratch,
  chart_limits(smaller(p.common.local_work,work.remaining()),true),basis,local.metrics,err)&&local.metrics.initialized&&local.chart.solve(memory.local_scratch,local.metrics,err);
 if(!work.debit(local.metrics.work,err))return false;chart_report(out,"cold_local",index,local.metrics,clock_ns()-chart_begin,local.metrics.work);
 if(solved&&local.metrics.completed&&local.metrics.optimal)return true;
 return err.code!=errc::none?false:fail(err,errc::resource_limit,index,"cold-local chart incomplete");
}
bool compare_profiles(const cold_local& cold,const native_grammar_profile_bank& bank,uint64_t bank_rows,uint64_t index,
 const buffer<dag_fitch_chart_pattern_descriptor>& patterns,uint64_t pair_began,const policy& p,ledger& work,report_file& out,error& err) noexcept {
 const auto began=clock_ns(),before=work.spent;dag_fitch_chart_node_metrics node{};if(!cold.chart.inspect_node(cold.root,node,err)||!node.frontier_complete)return false;
 if(node.frontier_rows!=bank_rows)return fail(err,errc::invalid_graph,index,"cold/reused regional frontier widths differ");
 for(uint64_t r=0;r<node.frontier_rows;++r){if(soft_stop(pair_began,p.common))return fail(err,errc::resource_limit,index,"profile comparison soft deadline");dag_fitch_chart_frontier_row row{};if(!cold.chart.inspect_frontier(cold.root,r,row,err))return false;bool found=false;
  for(uint64_t b=0;b<bank_rows&&!found;++b){if(soft_stop(pair_began,p.common))return fail(err,errc::resource_limit,index,"profile comparison soft deadline");if(!work.debit(1,err))return false;native_grammar_profile_bank_row other{};if(!bank.inspect_pending_row(b,other,err))return false;bool equal=true;
   for(uint64_t first=0;first<patterns.size()&&equal;){if(soft_stop(pair_began,p.common))return fail(err,errc::resource_limit,index,"profile comparison soft deadline");dag_fitch_chart_profile_cell left[64]{},right[64]{};size_t lc{},rc{};const auto capacity=size_t(smaller(64,patterns.size()-first));
    if(!work.debit(uint64_t(capacity)*2,err))return false;
    if(!cold.chart.copy_profile(cold.root,r,first,left,capacity,lc,err)||!bank.copy_pending_profile(b,first,right,capacity,rc,err)||lc!=capacity||rc!=capacity)return false;
    for(size_t j=0;j<capacity;++j){const auto& wanted=patterns[first+j];
     if(left[j].pattern!=wanted.pattern||right[j].pattern!=wanted.pattern||left[j].representative_site!=wanted.representative_site||right[j].representative_site!=wanted.representative_site||
      left[j].weight!=wanted.weight||right[j].weight!=wanted.weight||left[j].reference!=wanted.reference||right[j].reference!=wanted.reference)return fail(err,errc::invalid_graph,first+j,"cold/reused pattern bases differ");
     equal&=left[j].mask==right[j].mask;}
    first+=capacity;
   }
   if(equal){if(row.baseline!=other.baseline)return fail(err,errc::invalid_graph,index,"cold/reused same-profile minima differ");found=true;}
  }
  if(!found)return fail(err,errc::invalid_graph,index,"cold/reused complete mask functions differ");
 }
 json_row row{out.stream,out.okay,"profile_comparison"};row.u("proposal",index);row.u("rows",bank_rows);row.u("patterns",patterns.size());row.u("work",work.spent-before);row.u("ns",clock_ns()-began);row.b("complete",true);row.b("equal",true);return true;
}
bool compare_patch_graphs(const graph& cold,uint64_t cold_root,const graph& prepared,uint64_t prepared_root,uint64_t index,roles& memory,ledger& work,report_file& out,error& err) noexcept {
 for(unsigned direction=0;direction<2;++direction){if(!work.remaining())return fail(err,errc::resource_limit,index,"no patch equivalence WORK");
  dag_fitch_chart_extension embedding;dag_fitch_chart_extension_report result{};dag_fitch_chart_extension_limits limits{};limits.max_work=smaller(200000000,work.remaining());
  const bool okay=embedding.initialize(direction?prepared:cold,direction?cold:prepared,memory.local_scratch,memory.query,limits,result,err);
  if(!work.debit(result.work,err))return false;
  {json_row row{out.stream,out.okay,"patch_comparison"};row.u("proposal",index);row.u("direction",direction);row.u("work",result.work);row.u("ns",result.total_ns);row.u("validation_ns",result.validation_ns);row.b("complete",result.completed);
   row.b("observations_preserved",result.observations_preserved);row.b("productions_preserved",result.productions_preserved);row.u("mapped_nodes",result.mapped_nodes);row.u("mapped_edges",result.mapped_edges);}
  if(!okay||!result.completed)return false;const auto view=embedding.view();const auto from=direction?prepared_root:cold_root,to=direction?cold_root:prepared_root;
  if(from>=view.old_nodes||view.nodes[from]!=to)return fail(err,errc::invalid_graph,index,"cold/prepared regional root mapping differs");
 }
 return true;
}
} // namespace grammar_reuse_experiment
