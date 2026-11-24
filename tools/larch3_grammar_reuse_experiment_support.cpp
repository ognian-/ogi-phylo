#include "larch3_grammar_reuse_experiment.hpp"
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include <ogi/hash.hpp>
#include <string.h>

namespace grammar_reuse_experiment {
namespace {
bool number(const char* p,uint64_t& value) noexcept {value=0;if(!p||!*p)return false;
 for(;*p;++p)if(*p<'0'||*p>'9'||!checked_mul(value,10,value)||!checked_add(value,uint64_t(*p-'0'),value))return false;return true;}
bool port_number(const char* p,native_grammar_port& port) noexcept {
 uint64_t values[2]{};unsigned part{};bool digits[2]{};if(!p)return false;
 for(;*p;++p){if(*p==':'&&!part&&digits[0]){part=1;continue;}
  if(*p<'0'||*p>'9'||!checked_mul(values[part],10,values[part])||!checked_add(values[part],uint64_t(*p-'0'),values[part]))return false;digits[part]=true;}
 if(part!=1||!digits[1]||values[0]==none||values[1]==none)return false;port={values[0],values[1]};return true;
}
const char* mode_name(structural_screen_mode mode) noexcept {return mode==structural_screen_mode::materialize?"materialize":mode==structural_screen_mode::preflight?"preflight":"paired";}
template<class Receipt> void connector_fields(json_row& row,const Receipt& receipt) noexcept {
 const char* nodes[]={"connector0_node","connector1_node","connector2_node"};const char* anchors[]={"connector0_anchor","connector1_anchor","connector2_anchor"};
 const char* origins[]={"connector0_origin","connector1_origin","connector2_origin"};const char* reused[]={"connector0_reused","connector1_reused","connector2_reused"};
 const char* enlarged[]={"connector0_enlarged","connector1_enlarged","connector2_enlarged"};
 const char* parents[]={"block0_parent","block1_parent","block2_parent","block3_parent"};const char* clades[]={"block0_clade","block1_clade","block2_clade","block3_clade"};
 row.s("root_action",root_action_name(receipt.root_action));row.u("connector_count",receipt.connector_count);row.u("block_count",receipt.block_count);
 for(uint64_t i=0;i<receipt.connector_count&&i<3;++i){row.u(nodes[i],receipt.connector_nodes[i]);row.u(anchors[i],receipt.connector_anchors[i]);row.u(origins[i],receipt.connector_origins[i]);row.b(reused[i],receipt.connector_reused[i]);row.b(enlarged[i],receipt.connector_enlarged[i]);}
 for(uint64_t i=0;i<receipt.block_count&&i<4;++i){row.u(parents[i],receipt.blocks[i].parent);row.u(clades[i],receipt.blocks[i].clade);}
}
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
bool three_recipes(const graph& source,const buffer<node_info>& info,uint64_t parent,uint64_t clade,port_plan& plan,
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
native_grammar_patch_request four_request(uint64_t parent,uint64_t clade,uint64_t root,uint64_t first,uint64_t second,uint64_t form) noexcept {
 native_grammar_patch_request request{parent,clade,root,first};request.kind=native_grammar_patch_kind::four_block;request.second_nested_edge=second;request.topology=form;return request;
}
bool four_recipes(const graph& source,const buffer<node_info>& info,uint64_t parent,uint64_t clade,port_plan& plan,
 ledger& work,uint64_t began,const policy& p,error& err,uint64_t skeleton_limit=16) noexcept {
 plan.port={parent,clade};plan.root=none;const auto raw_limit=skeleton_limit*15;bool done=false;
 const auto append=[&](uint64_t root,uint64_t first,uint64_t second) noexcept {
  if(plan.skeletons==skeleton_limit||plan.raw_count==raw_limit){plan.skeleton_prefix_capped=true;done=true;return true;}
  ++plan.skeletons;for(uint64_t form=0;form<15&&plan.raw_count<raw_limit;++form){if(!take(work,began,p,err))return false;
   plan.raw[plan.raw_count++]=four_request(parent,clade,root,first,second,form);}
  if(plan.root==none||root<plan.root)plan.root=root;
  if(plan.skeletons==skeleton_limit||plan.raw_count==raw_limit){plan.skeleton_prefix_capped=true;done=true;}return true;
 };
 const auto& port=source.nodes[parent];
 for(uint64_t at=0;at<port.outgoing_count&&!done;++at){if(!take(work,began,p,err))return false;const auto& attachment=source.edges[source.outgoing[port.outgoing_begin+at]];
  if(attachment.clade!=clade||source.nodes[attachment.child].kind!=node_kind::inner||info[attachment.child].groups!=2)continue;
  const auto root_id=attachment.child;const auto& root=source.nodes[root_id];
  for(uint64_t a=0;a<root.outgoing_count&&!done;++a){if(!take(work,began,p,err))return false;const auto first=source.outgoing[root.outgoing_begin+a];const auto& edge=source.edges[first];
   if(source.nodes[edge.child].kind!=node_kind::inner||info[edge.child].groups!=2)continue;
   // Balanced skeletons expand one actual alternative in each ROOT group.
   // Edge-ID order removes the reverse selection of that same skeleton.
   for(uint64_t b=0;b<root.outgoing_count&&!done;++b){if(!take(work,began,p,err))return false;const auto second=source.outgoing[root.outgoing_begin+b];const auto& other=source.edges[second];
    if(second<=first||other.clade==edge.clade||source.nodes[other.child].kind!=node_kind::inner||info[other.child].groups!=2)continue;
    if(!append(root_id,first,second))return false;
   }
   // Comb skeletons expand one actual alternative below the first connector.
   const auto& inner=source.nodes[edge.child];
   for(uint64_t b=0;b<inner.outgoing_count&&!done;++b){if(!take(work,began,p,err))return false;const auto second=source.outgoing[inner.outgoing_begin+b];const auto& other=source.edges[second];
    if(source.nodes[other.child].kind!=node_kind::inner||info[other.child].groups!=2)continue;
    if(!append(root_id,first,second))return false;
   }
  }
 }
 if(plan.root!=none)plan.leaves=info[plan.root].leaves;return true;
}
bool recipes(const graph& source,const buffer<node_info>& info,uint64_t parent,uint64_t clade,port_plan& plan,
 ledger& work,uint64_t began,const policy& p,error& err) noexcept {
 return p.producer==grammar_producer::four?four_recipes(source,info,parent,clade,plan,work,began,p,err):three_recipes(source,info,parent,clade,plan,work,began,p,err);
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
 if(c.p.producer==grammar_producer::four&&x.leaves!=y.leaves){value=x.leaves>y.leaves?-1:1;return true;}
 value=x.pressure!=y.pressure?(x.pressure>y.pressure?-1:1):x.leaves!=y.leaves?(x.leaves>y.leaves?-1:1):x.port.parent!=y.port.parent?(x.port.parent<y.port.parent?-1:1):
  x.port.clade!=y.port.clade?(x.port.clade<y.port.clade?-1:1):x.root<y.root?-1:x.root>y.root?1:0;return true;
}
} // namespace
const char* producer_name(grammar_producer producer) noexcept {return producer==grammar_producer::four?"four":"three";}
const char* admission_name(admission_mode mode) noexcept {return mode==admission_mode::legacy?"legacy":mode==admission_mode::structural?"structural":mode==admission_mode::demand?"demand":"paired";}
const char* preparation_name(preparation_mode mode) noexcept {return mode==preparation_mode::shared?"shared":"per-port";}
const char* root_union_name(root_union_mode mode) noexcept {return mode==root_union_mode::local?"local":"refuse";}
const char* donor_operator_name(donor_operator_mode mode) noexcept {return mode==donor_operator_mode::fragment?"fragment":"join";}
const char* donor_catalogue_name(donor_catalogue_mode mode) noexcept {return mode==donor_catalogue_mode::diverse?"diverse":"balanced";}
const char* root_action_name(native_grammar_patch_root_action action) noexcept {
 return action==native_grammar_patch_root_action::created?"created":action==native_grammar_patch_root_action::represented?"represented":action==native_grammar_patch_root_action::family_union?"family_union":"unavailable";
}
void preflight_fields(json_row& row,const native_grammar_patch_preflight_report& report) noexcept {connector_fields(row,report);}
uint64_t minimum_changes(const policy& p) noexcept {return p.producer==grammar_producer::four?1:4;}
uint64_t minimum_outside_rows(const policy& p) noexcept {return p.producer==grammar_producer::four?1:2;}
void request_fields(json_row& row,const native_grammar_patch_request& request) noexcept {
 row.s("producer",request.kind==native_grammar_patch_kind::donor_fragment?"donor_fragment":request.kind==native_grammar_patch_kind::donor_join?"donor_join":request.kind==native_grammar_patch_kind::four_block?"four":"three");row.u("parent",request.parent);row.u("clade",request.clade);row.u("root",request.root);row.u("nested_edge",request.nested_edge);
 row.u("variant",uint64_t(request.reassociation));row.u("second_nested_edge",request.second_nested_edge);row.u("topology",request.topology);
 if(request.kind==native_grammar_patch_kind::donor_join||request.kind==native_grammar_patch_kind::donor_fragment){row.u("donor0_parent",request.donors[0].parent);row.u("donor0_clade",request.donors[0].clade);row.u("donor1_parent",request.donors[1].parent);row.u("donor1_clade",request.donors[1].clade);}
 if(request.kind==native_grammar_patch_kind::donor_fragment){row.u("donor2_parent",request.donors[2].parent);row.u("donor2_clade",request.donors[2].clade);}
}
bool parse_cli(int argc,char** argv,policy& p) noexcept {
 if(argc<4)return false;bool minimum_supplied=false,bank_supplied=false,proposal_seed_supplied=false;
 for(int i=4;i<argc;++i){const auto* key=argv[i];if(!strcmp(key,"--screen-only")){p.screen_only=true;continue;}
  if(!strcmp(key,"--probe-context-prefixes")){p.probe_context_prefixes=true;continue;}if(++i==argc)return false;
  if(!strcmp(key,"--output-prefix")){p.common.output_prefix=argv[i];continue;}
  if(!strcmp(key,"--replay-port")){if(!port_number(argv[i],p.replay))return false;p.replay_port=true;continue;}
  if(!strcmp(key,"--producer")){if(!strcmp(argv[i],"three"))p.producer=grammar_producer::three;else if(!strcmp(argv[i],"four"))p.producer=grammar_producer::four;else return false;continue;}
  if(!strcmp(key,"--admission")){if(!strcmp(argv[i],"legacy"))p.admission=admission_mode::legacy;else if(!strcmp(argv[i],"structural"))p.admission=admission_mode::structural;else if(!strcmp(argv[i],"demand"))p.admission=admission_mode::demand;else if(!strcmp(argv[i],"paired"))p.admission=admission_mode::paired;else return false;continue;}
  if(!strcmp(key,"--generation")){if(!strcmp(argv[i],"fixed"))p.generation=proposal_generation::fixed;else if(!strcmp(argv[i],"directed"))p.generation=proposal_generation::directed;else return false;continue;}
  if(!strcmp(key,"--port-selection")){if(!strcmp(argv[i],"first"))p.ports=port_selection::first;else if(!strcmp(argv[i],"productive"))p.ports=port_selection::productive;else return false;continue;}
  if(!strcmp(key,"--preparation")){if(!strcmp(argv[i],"per-port"))p.preparation=preparation_mode::per_port;else if(!strcmp(argv[i],"shared"))p.preparation=preparation_mode::shared;else return false;continue;}
  if(!strcmp(key,"--continuation")){if(!strcmp(argv[i],"off"))p.continuation=continuation_mode::off;else if(!strcmp(argv[i],"current"))p.continuation=continuation_mode::current;else return false;continue;}
  if(!strcmp(key,"--value-policy")){if(!strcmp(argv[i],"price"))p.value_policy=value_policy_mode::price;else if(!strcmp(argv[i],"response"))p.value_policy=value_policy_mode::response;else return false;continue;}
  if(!strcmp(key,"--neutral-pooling")){if(!strcmp(argv[i],"eager"))p.neutral_pooling=neutral_pooling_mode::eager;else if(!strcmp(argv[i],"ports"))p.neutral_pooling=neutral_pooling_mode::ports;else return false;continue;}
  if(!strcmp(key,"--root-union")){if(!strcmp(argv[i],"refuse"))p.root_union=root_union_mode::refuse;else if(!strcmp(argv[i],"local"))p.root_union=root_union_mode::local;else return false;continue;}
  if(!strcmp(key,"--donor-operator")){if(!strcmp(argv[i],"join"))p.donor_operator=donor_operator_mode::join;else if(!strcmp(argv[i],"fragment"))p.donor_operator=donor_operator_mode::fragment;else return false;continue;}
  if(!strcmp(key,"--donor-catalogue")){if(!strcmp(argv[i],"balanced"))p.donor_catalogue=donor_catalogue_mode::balanced;else if(!strcmp(argv[i],"diverse"))p.donor_catalogue=donor_catalogue_mode::diverse;else return false;continue;}
  if(!strcmp(key,"--screen-mode")){if(!strcmp(argv[i],"materialize"))p.screen_mode=structural_screen_mode::materialize;else if(!strcmp(argv[i],"preflight"))p.screen_mode=structural_screen_mode::preflight;else if(!strcmp(argv[i],"paired"))p.screen_mode=structural_screen_mode::paired;else return false;continue;}
  uint64_t n{};if(!number(argv[i],n))return false;
  if(!strcmp(key,"--census-ports")){if(!finite(n)||n>32)return false;p.census_ports=n;continue;}
  if(!strcmp(key,"--proposal-seed")){p.proposal_seed=n;proposal_seed_supplied=true;continue;}
  if(!strcmp(key,"--proposal-attempts")){if(!n||n>240)return false;p.proposal_attempts=n;continue;}
  if(!strcmp(key,"--bank")){p.common.bank=n;bank_supplied=true;}else if(!strcmp(key,"--min-leaves")){p.common.min_leaves=n;minimum_supplied=true;}else if(!strcmp(key,"--max-leaves"))p.common.max_leaves=n;
  else if(!strcmp(key,"--geometry-limit"))p.common.discovery_limit=n;else if(!strcmp(key,"--screen-ports"))p.max_ports=n;else if(!strcmp(key,"--port-probes"))p.port_probes=n;else if(!strcmp(key,"--screen-work"))p.screen_work=n;
  else if(!strcmp(key,"--pair-work"))p.pair_work=n;else if(!strcmp(key,"--discovery-work"))p.common.discovery_work=n;
  else if(!strcmp(key,"--call-work"))p.call_work=n;else if(!strcmp(key,"--publication-reserve-work"))p.publication_reserve_work=n;
  else if(!strcmp(key,"--selection-work")){p.selection_work=n;p.selection_work_explicit=true;}
  else if(!strcmp(key,"--selection-seconds")){if(!finite(n)||!checked_mul(n,1000000000,p.selection_ns))return false;p.selection_time_explicit=true;}
  else if(!strcmp(key,"--refresh-work")){p.refresh_work=n;p.refresh_work_explicit=true;}
  else if(!strcmp(key,"--chart-work"))p.common.chart_work=n;else if(!strcmp(key,"--local-work"))p.common.local_work=n;else if(!strcmp(key,"--outside-work"))p.common.outside_work=n;
  else if(!strcmp(key,"--expected-score"))p.common.expected_score=n;else if(!strcmp(key,"--scan-seconds")){if(!checked_mul(n,1000000000,p.common.scan_ns))return false;}else return false;
 }
 if(p.producer==grammar_producer::four&&!minimum_supplied)p.common.min_leaves=16;
 if(p.admission!=admission_mode::legacy&&!bank_supplied)p.common.bank=8;
 if(proposal_seed_supplied!=(p.proposal_attempts!=0)||
    (proposal_seed_supplied&&(p.producer!=grammar_producer::four||p.admission!=admission_mode::legacy||
                              p.screen_mode!=structural_screen_mode::preflight||!p.replay_port)))return false;
 uint64_t continuation_work{},continuation_ns{},reserve{};
 return finite(p.call_work)&&finite(p.publication_reserve_work)&&finite(p.selection_work)&&finite(p.selection_ns)&&finite(p.refresh_work)&&
  checked_add(p.publication_reserve_work,response_novelty::max_work,reserve)&&checked_add(reserve,p.refresh_work,reserve)&&
  (!p.census_ports||(p.producer==grammar_producer::four&&p.admission==admission_mode::legacy&&!p.screen_only&&!p.probe_context_prefixes&&!p.proposal_attempts))&&
  (!p.probe_context_prefixes||(p.producer==grammar_producer::four&&p.admission==admission_mode::legacy&&!p.screen_only))&&
  (p.value_policy!=value_policy_mode::response||p.continuation==continuation_mode::current)&&
  (p.neutral_pooling!=neutral_pooling_mode::ports||p.continuation==continuation_mode::current)&&
  (p.continuation!=continuation_mode::current||
   (p.generation==proposal_generation::directed&&p.producer==grammar_producer::four&&p.admission==admission_mode::demand&&
    p.ports==port_selection::productive&&p.preparation==preparation_mode::shared&&!p.screen_only&&
    checked_add(p.screen_work,p.pair_work,continuation_work)&&finite(continuation_work)&&
    checked_mul(p.common.scan_ns,2,continuation_ns)&&finite(continuation_ns)))&&
  ((p.donor_operator==donor_operator_mode::join&&p.donor_catalogue==donor_catalogue_mode::balanced)||p.generation==proposal_generation::directed)&&
  (p.preparation!=preparation_mode::shared||p.ports==port_selection::productive)&&
  (p.root_union!=root_union_mode::local||(p.generation==proposal_generation::directed&&p.producer==grammar_producer::four&&(p.admission==admission_mode::demand||p.admission==admission_mode::paired)))&&
  (p.ports==port_selection::first||(p.generation==proposal_generation::directed&&p.producer==grammar_producer::four&&(p.admission==admission_mode::demand||p.admission==admission_mode::paired)))&&finite(p.port_probes)&&p.port_probes<=32&&
  (p.generation==proposal_generation::fixed||(p.producer==grammar_producer::four&&(p.admission==admission_mode::demand||p.admission==admission_mode::paired)))&&
  (p.admission==admission_mode::legacy||p.producer==grammar_producer::four)&&p.common.bank>=minimum_changes(p)&&p.common.bank<=(p.admission==admission_mode::legacy?16:8)&&p.common.min_leaves>=4&&p.common.min_leaves<=p.common.max_leaves&&p.common.max_leaves<=128&&
  finite(p.common.discovery_limit)&&p.common.discovery_limit<=256&&finite(p.max_ports)&&p.max_ports<=4&&finite(p.screen_work)&&finite(p.pair_work)&&
  finite(p.common.discovery_work)&&finite(p.common.chart_work)&&finite(p.common.local_work)&&finite(p.common.outside_work)&&finite(p.common.scan_ns)&&p.common.expected_score!=none;
}
void usage_cli() noexcept {fputs("usage: larch3-grammar-reuse-experiment SOURCE WITNESS REPORT [--output-prefix PREFIX] [--screen-only]\n"
 "  --producer three|four (default three); four uses <=16 connected skeletons x15 forms\n"
 "  --admission legacy|structural|demand|paired (default legacy; new modes require four, bank defaults8/max8)\n"
 "  --census-ports N (legacy four, 1..32 matched ports, no candidate scoring)\n"
 "  --probe-context-prefixes (legacy four-block pricing, excludes screen-only)\n"
 "  --proposal-seed N --proposal-attempts N (sample 1..240 raw FOUR requests without replacement, legacy preflight replay-port only)\n"
 "  --generation fixed|directed (default fixed; directed requires four and admission demand|paired)\n"
 "  --port-selection first|productive (default first; productive requires directed), --port-probes N (1..32, default32)\n"
 "  --preparation per-port|shared (default per-port; shared requires productive)\n"
 "  --continuation off|current (default off; current requires directed/four/demand/productive/shared, excludes screen-only)\n"
 "  --value-policy price|response (default price; response requires Current)\n"
 "  --neutral-pooling eager|ports (default eager; ports requires Current; <=2 descriptors)\n"
 "  --root-union refuse|local (default refuse; local requires directed/four/demand|paired)\n"
 "  --donor-operator join|fragment (default join; nondefault requires directed/four/demand|paired)\n"
 "  --donor-catalogue balanced|diverse (default balanced; same dependency, deterministic BFS diversity)\n"
 "  --screen-mode materialize|preflight|paired (initial default materialize), --replay-port P:C\n"
 "  --screen-ports N (<=4), --bank N (three4..16/four1..16), --geometry-limit N (catalogue<=256; three also raw prefix)\n"
 "  --min-leaves N (>=4; defaults three4/four16), --max-leaves N (<=128)\n"
 "  --discovery-work N (100M), --screen-work N (3.2B), --pair-work N (6.4B), --scan-seconds N (30 each phase)\n"
 "  Current continuation shares checked screen+pair WORK and twice scan-seconds from entry; no phase refill.\n"
 "  --call-work N (200M), --publication-reserve-work N (200M within the same total; not a Fitch cap)\n"
 "  --selection-work N (fixed1.2B; omitted Current inherits total), --selection-seconds N (fixed10; omitted Current inherits horizon)\n"
 "  --refresh-work N (fixed400M; omitted Current inherits total); explicit phase caps remain cumulative.\n"
 "  New budget values are positive finite uint64; seconds and publication+novelty+refresh reserve sums are checked.\n"
 "  --chart-work N (200B), --local-work N (200M), --outside-work N (200M per screened port), --expected-score N (11870)\n"
 "Frozen qualifier: three outside>=2/changes>=4; four outside>=1/changes>=1. No score-based selection.\n",stderr);}
bool setup_chart(const graph& source,dag_fitch_chart& chart,memory_budget& owner,memory_budget& scratch,
 const options& opt,dag_fitch_chart_metrics& metrics,report_file& out,const char* label,error& err) noexcept {
 const auto began=clock_ns();
 const bool okay=chart.initialize(source,source,owner,scratch,chart_limits(opt.chart_work),metrics,err)&&
  metrics.initialized&&chart.solve(scratch,metrics,err);
 chart_report(out,label,none,metrics,clock_ns()-began,metrics.work);
 if(!okay||!metrics.initialized||!metrics.completed||!metrics.optimal||!metrics.pattern_descriptors_ready)
  return err.code!=errc::none?false:fail(err,errc::resource_limit,metrics.work,"setup exact Source chart incomplete");
 if(metrics.best_score>opt.expected_score)
  return fail(err,errc::invalid_graph,metrics.best_score,"exact Source minimum exceeds verified input witness");
 return true;
}
void extra_roles::report(report_file& out) const noexcept {
 const memory_budget* all[]={&preparation,&profiles,&novelty};const char* names[]={"patch_preparation","profile_bank","response_novelty"};
 for(unsigned i=0;i<3;++i){json_row row{out.stream,out.okay,"budget"};row.s("role",names[i]);row.u("limit_bytes",all[i]->limit());row.u("current_bytes",all[i]->current());row.u("peak_bytes",all[i]->peak());row.u("copy_bytes",all[i]->tracked_copy_bytes());}
}
void patch_event(report_file& out,const char* phase,uint64_t port,uint64_t recipe,const native_grammar_patch_report& p,uint64_t delta,const error& err) noexcept {
 json_row row{out.stream,out.okay,"patch"};row.s("phase",phase);row.u("port_index",port);row.u("recipe",recipe);row.u("work",p.work);row.u("charged_work",delta);row.u("ns",p.total_ns);
 row.u("copy_bytes",p.copy_bytes);row.u("set_node_visits",p.set_node_visits);row.u("set_ns",p.set_ns);row.u("source_validation_ns",p.source_validation_ns);row.u("output_validation_ns",p.output_validation_ns);row.u("finalization_ns",p.finalization_ns);
 row.u("root",p.root);row.u("inner",p.inner);row.u("attachment_edge",p.attachment_edge);row.u("added_nodes",p.added_nodes);row.u("added_edges",p.added_edges);row.u("error",uint64_t(err.code));
 row.b("complete",p.completed);row.b("changed",p.changed);row.b("single_port",p.single_port);row.b("prefix_preserved",p.prefix_preserved);row.b("observations_preserved",p.observations_preserved);row.b("canonical_keys_unique",p.canonical_keys_unique);
 connector_fields(row,p);
}
void preparation_event(report_file& out,const char* phase,uint64_t port,const native_grammar_patch_preparation_report& p,uint64_t delta) noexcept {
 json_row row{out.stream,out.okay,"patch_preparation"};row.s("phase",phase);row.u("port_index",port);row.u("work",p.work);row.u("work_delta",delta);row.u("initialization_work",p.initialization_work);row.u("build_work",p.build_work);
 row.u("attempts",p.attempts);row.u("adoptions",p.adoptions);row.u("copy_bytes",p.copy_bytes);row.u("set_node_visits",p.set_node_visits);row.u("set_ns",p.set_ns);row.u("validation_ns",p.validation_ns);row.u("total_ns",p.total_ns);row.u("owner_peak_bytes",p.owner_peak_bytes);row.b("prepared",p.prepared);row.b("pending",p.pending);
 row.u("preflight_attempts",p.preflight_attempts);row.u("build_attempts",p.build_attempts);row.u("preflight_work",p.preflight_work);row.u("preflight_changed",p.preflight_changed);row.u("preflight_represented",p.preflight_represented);row.u("preflight_unsupported",p.preflight_unsupported);
 row.u("trial_attempts",p.trial_attempts);row.u("trial_work",p.trial_work);row.u("trial_changed",p.trial_changed);row.u("trial_represented",p.trial_represented);row.u("trial_unsupported",p.trial_unsupported);
 row.u("catalogue_attempts",p.catalogue_attempts);row.u("catalogue_work",p.catalogue_work);
 row.u("generation",p.generation);row.u("rebind_attempts",p.rebind_attempts);row.u("rebind_work",p.rebind_work);row.u("rebind_successes",p.rebind_successes);row.b("trial",p.trial);
}
namespace {
struct screen_decision_record {
 native_grammar_patch_request request{};native_grammar_patch_decision decision{native_grammar_patch_decision::unavailable};
 uint64_t added_nodes{},added_edges{},nodes_after{},edges_after{};error rejection{};
 uint64_t draw_ordinal{none};
 bool complete{},build_called{},materialized{},adopted{};
};
struct screen_arm_result {
 native_grammar_patch_request accepted[16]{};screen_decision_record decision[256]{};const graph* final{};
 uint64_t attempts{},changed{},represented{},unsupported{},build_calls{},clone_outputs{},copy_bytes{},initialization_work{},initialization_ns{},work{},ns{};
 uint64_t sampling_work{};
 bool complete{},capped{};
};
const char* decision_name(native_grammar_patch_decision d) noexcept {
 return d==native_grammar_patch_decision::changed?"changed":d==native_grammar_patch_decision::represented?"represented":d==native_grammar_patch_decision::unsupported?"unsupported":"unavailable";
}
void copy_sum(uint64_t& total,uint64_t value) noexcept {if(total==none||value==none||!checked_add(total,value,total))total=none;}
void decision_event(report_file& out,uint64_t port,uint64_t index,structural_screen_mode mode,const screen_decision_record& d) noexcept {
 json_row row{out.stream,out.okay,"screen_decision"};row.u("port_index",port);row.s("mode",mode_name(mode));row.u("raw_recipe",index);request_fields(row,d.request);
 if(d.draw_ordinal!=none)row.u("draw_ordinal",d.draw_ordinal);
 row.s("decision",decision_name(d.decision));row.b("complete",d.complete);row.b("build_called",d.build_called);row.b("materialized",d.materialized);row.b("adopted",d.adopted);row.u("added_nodes",d.added_nodes);row.u("added_edges",d.added_edges);row.u("nodes_after",d.nodes_after);row.u("edges_after",d.edges_after);
 row.u("rejection_code",uint64_t(d.rejection.code));row.u("rejection_offset",d.rejection.offset);row.s("rejection_message",d.rejection.message);
}
void arm_event(report_file& out,uint64_t port,structural_screen_mode mode,const screen_arm_result& r) noexcept {
 json_row row{out.stream,out.okay,"screen_arm"};row.u("port_index",port);row.s("mode",mode_name(mode));row.b("complete",r.complete);row.b("capped",r.capped);row.u("raw_attempts",r.attempts);row.u("represented",r.represented);row.u("unsupported",r.unsupported);row.u("changed",r.changed);
 row.u("build_calls",r.build_calls);row.u("clone_outputs",r.clone_outputs);row.u("copy_bytes",r.copy_bytes);row.u("initialization_work",r.initialization_work);row.u("initialization_ns",r.initialization_ns);row.u("work",r.work);row.u("ns",r.ns);
}
bool draw_bank_recipe(uint16_t* order,uint64_t draw,uint64_t count,uint64_t& rng,uint64_t& selected,
 ledger& work,uint64_t began,const policy& p,error& err) noexcept {
 // A partial Fisher-Yates shuffle preserves the original catalogue identities.
 // Reject the incomplete residue interval to avoid a biased bounded index.
 const uint64_t remaining=count-draw;
 const uint64_t threshold=(uint64_t{0}-remaining)%remaining;
 uint64_t bits{};
 do {
  if(soft_stop(began,p.common))return fail(err,errc::resource_limit,work.spent,"sampled bank soft deadline");
  if(!work.debit(1,err))return false;
  rng+=0x9e3779b97f4a7c15ULL; // Defined unsigned wrap for SplitMix64.
  bits=ogi::detail::splitmix64(rng);
 } while(bits<threshold);
 if(!work.debit(1,err))return false;
 const auto slot=draw+bits%remaining;
 selected=order[slot];
 order[slot]=order[draw];
 return true;
}
bool run_screen_arm(const graph& source,const port_plan& plan,uint64_t port_index,structural_screen_mode mode,const policy& p,roles& memory,extra_roles& extra,
 graph* const (&slots)[2],memory_budget* const (&providers)[2],ledger& work,uint64_t began,screen_arm_result& result,report_file& out,error& err) noexcept {
 const auto arm_began=clock_ns(),work_before=work.spent;result.final=&source;
 struct footer {screen_arm_result& result;ledger& work;uint64_t before,began,port;structural_screen_mode mode;report_file& out;error& err;
  ~footer(){result.work=work.spent-before;result.ns=clock_ns()-began;result.capped|=err.code==errc::resource_limit;arm_event(out,port,mode,result);}
 } measured{result,work,work_before,arm_began,port_index,mode,out,err};
 if(soft_stop(began,p.common))return fail(err,errc::resource_limit,work.spent,"screen arm soft deadline before initialization");
 if(!work.remaining())return fail(err,errc::resource_limit,work.spent,"screen arm has no remaining WORK");
 const bool sampled=p.proposal_attempts!=0;
 const auto draw_limit=sampled?smaller(plan.raw_count,p.proposal_attempts):plan.raw_count;
 uint16_t order[sizeof(plan.raw)/sizeof(plan.raw[0])];
 auto rng=p.proposal_seed;
 if(sampled){
  if(plan.raw_count>sizeof(order)/sizeof(order[0]))return fail(err,errc::invalid_graph,plan.raw_count,"sampled bank catalogue exceeds ordinal storage");
  if(!work.debit(plan.raw_count,err))return false;
  result.sampling_work=plan.raw_count;
  for(uint64_t i=0;i<plan.raw_count;++i)order[i]=uint16_t(i);
 }
 native_grammar_patch_preparation preparation;native_grammar_patch_preparation_report observed{};
 const uint64_t attempts=draw_limit+(mode==structural_screen_mode::preflight?p.common.bank:0);
 const native_grammar_patch_preparation_limits limits{source_nodes,source_edges,work.remaining(),attempts,p.root_union==root_union_mode::local};const auto init_began=clock_ns();
 const bool initialized=preparation.initialize(source,plan.port.parent,plan.port.clade,extra.preparation,memory.query,limits,observed,err);
 result.initialization_ns=clock_ns()-init_began;result.initialization_work=observed.work;copy_sum(result.copy_bytes,observed.copy_bytes);
 if(!work.debit(observed.work,err))return false;preparation_event(out,mode==structural_screen_mode::materialize?"screen_materialize_initialize":"screen_preflight_initialize",port_index,observed,observed.work);if(!initialized)return false;
 const graph* current=&source;unsigned slot{};uint64_t attachments[16]{};
 for(uint64_t draw=0;draw<draw_limit&&result.changed<p.common.bank;++draw){if(soft_stop(began,p.common)||!work.remaining()){result.capped=true;break;}
  auto i=draw;
  if(sampled){
   const auto before=work.spent;
   const bool drawn=draw_bank_recipe(order,draw,plan.raw_count,rng,i,work,began,p,err);
   result.sampling_work+=work.spent-before;
   if(!drawn)return false;
  }
  auto& decision=result.decision[result.attempts++];decision.request=plan.raw[i];
  if(sampled)decision.draw_ordinal=draw;
  native_grammar_patch_preflight_report predicted{};
  if(mode==structural_screen_mode::preflight){
   const auto before=observed.work;const bool probed=preparation.preflight(*current,plan.raw[i],memory.query,predicted,err,{},smaller(p.call_work,work.remaining()));const auto cause=err;error inspection{};
   if(!preparation.inspect(observed,inspection)){err=inspection;return false;}if(observed.work<before||!work.debit(observed.work-before,err))return false;err=cause;copy_sum(result.copy_bytes,predicted.copy_bytes);
   {json_row row{out.stream,out.okay,"screen_preflight"};row.u("port_index",port_index);row.u("raw_recipe",i);row.u("work",predicted.work);row.u("charged_work",observed.work-before);row.u("ns",predicted.total_ns);row.u("copy_bytes",predicted.copy_bytes);row.u("set_node_visits",predicted.set_node_visits);row.u("set_ns",predicted.set_ns);row.b("complete",predicted.completed);row.s("decision",decision_name(predicted.decision));connector_fields(row,predicted);}
   if(!probed||!predicted.completed){decision.rejection=err;decision_event(out,port_index,i,mode,decision);return err.code!=errc::none?false:fail(err,errc::invalid_graph,i,"preflight returned no complete decision");}
   decision.complete=true;decision.decision=predicted.decision;decision.rejection=predicted.rejection;decision.added_nodes=predicted.added_nodes;decision.added_edges=predicted.added_edges;
   if(observed.pending||!preparation.is_for(*current))return fail(err,errc::invalid_graph,i,"preflight staged output or changed current Source");
   if(predicted.decision==native_grammar_patch_decision::represented||predicted.decision==native_grammar_patch_decision::unsupported){
    if(predicted.decision==native_grammar_patch_decision::represented)++result.represented;else ++result.unsupported;
    decision.nodes_after=current->nodes.size();decision.edges_after=current->edges.size();decision_event(out,port_index,i,mode,decision);continue;
   }
   if(predicted.decision!=native_grammar_patch_decision::changed)return fail(err,errc::invalid_graph,i,"complete preflight decision unavailable");
   if(soft_stop(began,p.common)||!work.remaining()){result.capped=true;decision.nodes_after=current->nodes.size();decision.edges_after=current->edges.size();decision_event(out,port_index,i,mode,decision);break;}
  }
  graph& candidate=*slots[slot];native_grammar_patch_report patched{};const auto before=observed.work;error refusal{};decision.build_called=true;++result.build_calls;
  const bool built=preparation.build(*current,plan.raw[i],candidate,loading(*providers[slot]),memory.query,patched,refusal,{},smaller(p.call_work,work.remaining()));error inspection{};
  if(!preparation.inspect(observed,inspection)){err=inspection;return false;}if(observed.work<before||!work.debit(observed.work-before,err))return false;
  copy_sum(result.copy_bytes,patched.copy_bytes);decision.materialized=candidate.finalized&&candidate.nodes.size();result.clone_outputs+=decision.materialized;
  patch_event(out,mode==structural_screen_mode::materialize?"screen_materialize":"screen_preflight_build",port_index,i,patched,observed.work-before,refusal);
  if(!built||!patched.completed){preparation.discard();candidate.~graph();::new(static_cast<void*>(&candidate))graph{};
   if(refusal.code==errc::unsupported&&mode==structural_screen_mode::materialize){decision.complete=true;decision.decision=native_grammar_patch_decision::unsupported;decision.rejection=refusal;++result.unsupported;decision.nodes_after=current->nodes.size();decision.edges_after=current->edges.size();decision_event(out,port_index,i,mode,decision);continue;}
   decision.rejection=refusal;decision.nodes_after=current->nodes.size();decision.edges_after=current->edges.size();decision_event(out,port_index,i,mode,decision);
   if(refusal.code==errc::unsupported)return fail(err,errc::invalid_graph,i,"changed preflight disagrees with unsupported build");err=refusal;return false;
  }
  if(!patched.single_port||!patched.prefix_preserved||!patched.observations_preserved||!patched.canonical_keys_unique)return fail(err,errc::invalid_graph,i,"screen patch lacks full structural receipt");
  const auto actual=patched.changed?native_grammar_patch_decision::changed:native_grammar_patch_decision::represented;
  if(mode==structural_screen_mode::preflight&&(actual!=predicted.decision||patched.added_nodes!=predicted.added_nodes||patched.added_edges!=predicted.added_edges))return fail(err,errc::invalid_graph,i,"preflight/build structural decisions differ");
  decision.complete=true;decision.decision=actual;decision.added_nodes=patched.added_nodes;decision.added_edges=patched.added_edges;
  if(!patched.changed){++result.represented;preparation.discard();candidate.~graph();::new(static_cast<void*>(&candidate))graph{};decision.nodes_after=current->nodes.size();decision.edges_after=current->edges.size();decision_event(out,port_index,i,mode,decision);continue;}
  if(!patched.single_port||!patched.prefix_preserved||!patched.observations_preserved||!patched.canonical_keys_unique)return fail(err,errc::invalid_graph,i,"screen patch lacks full structural receipt");
  for(uint64_t j=0;j<result.changed;++j)if(attachments[j]==patched.attachment_edge)return fail(err,errc::invalid_graph,i,"screen changed attachment repeated");
  if(!preparation.adopt(candidate,err))return false;attachments[result.changed]=patched.attachment_edge;result.accepted[result.changed++]=plan.raw[i];decision.adopted=true;
  const graph* old=current;current=&candidate;result.final=current;slot^=1u;if(old!=&source){auto* retired=const_cast<graph*>(old);retired->~graph();::new(static_cast<void*>(retired))graph{};}
  decision.nodes_after=current->nodes.size();decision.edges_after=current->edges.size();decision_event(out,port_index,i,mode,decision);
 }
 if(!preparation.inspect(observed,err))return false;preparation_event(out,mode==structural_screen_mode::materialize?"screen_materialize_final":"screen_preflight_final",port_index,observed,0);
 result.complete=!result.capped;return true;
}
bool same_request(const native_grammar_patch_request& a,const native_grammar_patch_request& b) noexcept {
 if(a.parent!=b.parent||a.clade!=b.clade||a.root!=b.root||a.nested_edge!=b.nested_edge||a.reassociation!=b.reassociation||a.kind!=b.kind||a.second_nested_edge!=b.second_nested_edge||a.topology!=b.topology)return false;
 const auto count=a.kind==native_grammar_patch_kind::donor_fragment?3:a.kind==native_grammar_patch_kind::donor_join?2:0;
 for(int i=0;i<count;++i)if(a.donors[i].parent!=b.donors[i].parent||a.donors[i].clade!=b.donors[i].clade)return false;
 return true;
}
bool screen_source_match(const graph& a,const graph& b,uint64_t port_index,roles& memory,ledger& work,uint64_t began,const policy& p,report_file& out,error& err) noexcept {
 for(unsigned direction=0;direction<2;++direction){if(soft_stop(began,p.common))return fail(err,errc::resource_limit,work.spent,"screen Source comparison soft deadline");if(!work.remaining())return fail(err,errc::resource_limit,work.spent,"no screen Source comparison WORK");
  dag_fitch_chart_extension map;dag_fitch_chart_extension_report proof{};dag_fitch_chart_extension_limits limits{};limits.max_work=smaller(p.call_work,work.remaining());
  const bool checked=map.initialize(direction?b:a,direction?a:b,memory.local_scratch,memory.query,limits,proof,err);
  if(!work.debit(proof.work,err))return false;
  {json_row row{out.stream,out.okay,"screen_source_comparison"};row.u("port_index",port_index);row.u("direction",direction);row.b("complete",proof.completed);row.b("equal",checked&&proof.completed);row.b("observations_preserved",proof.observations_preserved);row.b("productions_preserved",proof.productions_preserved);row.u("work",proof.work);row.u("ns",proof.total_ns);row.u("validation_ns",proof.validation_ns);row.u("nodes",proof.new_nodes);row.u("edges",proof.new_edges);}
  if(!checked||!proof.completed)return false;
 }
 return true;
}
bool classify_bank(const graph& source,port_plan& plan,uint64_t port_index,const policy& p,roles& memory,extra_roles& extra,ledger& work,uint64_t began,
 bool& was_capped,report_file& out,error& err) noexcept {
 graph first,second,third;graph* all[]={&first,&second,&third};memory_budget* providers[]={&memory.candidate0,&memory.candidate1,&memory.raw};
 screen_arm_result reference{},optimized{};const screen_arm_result* selected=nullptr;
 graph* first_slots[]={all[0],all[1]};memory_budget* first_providers[]={providers[0],providers[1]};
 const auto first_mode=p.screen_mode==structural_screen_mode::preflight?structural_screen_mode::preflight:structural_screen_mode::materialize;
 const bool first_ok=run_screen_arm(source,plan,port_index,first_mode,p,memory,extra,first_slots,first_providers,work,began,reference,out,err);
 if(!first_ok){if(err.code!=errc::resource_limit)return false;out.problem("screen_arm_cap",err);err={};was_capped=true;}
 selected=&reference;was_capped|=reference.capped;
 if(p.screen_mode==structural_screen_mode::paired){
  if(!first_ok||!reference.complete){json_row row{out.stream,out.okay,"screen_mode_comparison"};row.u("port_index",port_index);row.b("complete",false);row.b("equal",false);row.s("stop","materialize_prefix_capped");was_capped=true;return true;}
  graph* next_slots[2]{};memory_budget* next_providers[2]{};unsigned count{};
  for(unsigned i=0;i<3&&count<2;++i)if(all[i]!=reference.final){next_slots[count]=all[i];next_providers[count++]=providers[i];}
  if(count!=2)return fail(err,errc::invalid_graph,port_index,"screen control lacks two private slots");
  const bool second_ok=run_screen_arm(source,plan,port_index,structural_screen_mode::preflight,p,memory,extra,next_slots,next_providers,work,began,optimized,out,err);
  if(!second_ok){if(err.code!=errc::resource_limit)return false;out.problem("screen_preflight_cap",err);err={};was_capped=true;}
  if(!second_ok||!optimized.complete){json_row row{out.stream,out.okay,"screen_mode_comparison"};row.u("port_index",port_index);row.b("complete",false);row.b("equal",false);row.s("stop","preflight_prefix_capped");was_capped=true;return true;}
  if(reference.attempts!=optimized.attempts||reference.changed!=optimized.changed||reference.represented!=optimized.represented||reference.unsupported!=optimized.unsupported)
   return fail(err,errc::invalid_graph,port_index,"materialize/preflight decision counts differ");
  for(uint64_t i=0;i<reference.attempts;++i){const auto& a=reference.decision[i];const auto& b=optimized.decision[i];
   if(!same_request(a.request,b.request)||!a.complete||!b.complete||a.decision!=b.decision||a.adopted!=b.adopted||a.nodes_after!=b.nodes_after||a.edges_after!=b.edges_after)
    return fail(err,errc::invalid_graph,i,"materialize/preflight tuple decisions or adoptions differ");
   if(a.decision==native_grammar_patch_decision::unsupported){if(a.rejection.code!=b.rejection.code||a.rejection.offset!=b.rejection.offset||strcmp(a.rejection.message,b.rejection.message))return fail(err,errc::invalid_graph,i,"materialize/preflight unsupported reasons differ");}
   else if(a.added_nodes!=b.added_nodes||a.added_edges!=b.added_edges)return fail(err,errc::invalid_graph,i,"materialize/preflight growth counts differ");
  }
  for(uint64_t i=0;i<reference.changed;++i)if(!same_request(reference.accepted[i],optimized.accepted[i]))return fail(err,errc::invalid_graph,i,"materialize/preflight accepted banks differ");
  if(soft_stop(began,p.common)){was_capped=true;return fail(err,errc::resource_limit,work.spent,"screen comparison soft deadline");}
  if(!screen_source_match(*reference.final,*optimized.final,port_index,memory,work,began,p,out,err))return false;
  {json_row row{out.stream,out.okay,"screen_mode_comparison"};row.u("port_index",port_index);row.b("complete",true);row.b("equal",true);row.u("raw_attempts",reference.attempts);row.u("represented",reference.represented);row.u("unsupported",reference.unsupported);row.u("changed",reference.changed);
   row.u("reference_build_calls",reference.build_calls);row.u("preflight_build_calls",optimized.build_calls);row.u("reference_clone_outputs",reference.clone_outputs);row.u("preflight_clone_outputs",optimized.clone_outputs);row.u("reference_copy_bytes",reference.copy_bytes);row.u("preflight_copy_bytes",optimized.copy_bytes);row.u("reference_ns",reference.ns);row.u("preflight_ns",optimized.ns);}
  selected=&optimized;
 }
 plan.recipes=selected->changed;for(uint64_t i=0;i<plan.recipes;++i)plan.recipe[i]=selected->accepted[i];
 {json_row row{out.stream,out.okay,"screen_bank"};row.u("port_index",port_index);row.s("mode",mode_name(p.screen_mode));row.u("raw_recipes",plan.raw_count);row.u("attempted",selected->attempts);row.u("noops",selected->represented);row.u("unsupported",selected->unsupported);row.u("changed_distinct",plan.recipes);
  row.s("producer",producer_name(p.producer));row.s("scope","structural_only");row.b("qualified",plan.recipes>=minimum_changes(p));row.b("bank_count_cap",plan.recipes==p.common.bank);row.b("capped",was_capped);row.b("score_read",false);
  if(p.proposal_attempts){
   const auto draw_limit=smaller(plan.raw_count,p.proposal_attempts);
   row.u("proposal_seed",p.proposal_seed);row.u("proposal_attempts_limit",p.proposal_attempts);
   row.u("draw_limit",draw_limit);row.b("draw_limit_reached",selected->attempts==draw_limit);
   row.u("sampling_work",selected->sampling_work);
  }}
 return true;
}
bool qualify_trial_port(const graph& source,const port_plan& plan,uint64_t port_index,const policy& p,roles& memory,extra_roles& extra,ledger& work,uint64_t began,
 bool& eligible,bool& capped,report_file& out,error& err) noexcept {
 if(soft_stop(began,p.common)||!work.remaining()){capped=true;return true;}
 native_grammar_patch_preparation preparation;native_grammar_patch_preparation_report prepared{};
 const bool initialized=preparation.initialize(source,plan.port.parent,plan.port.clade,extra.preparation,memory.query,{source_nodes,source_edges,work.remaining(),plan.raw_count,p.root_union==root_union_mode::local},prepared,err);
 if(!work.debit(prepared.work,err))return false;preparation_event(out,"trial_port_initialize",port_index,prepared,prepared.work);if(!initialized)return false;
 for(uint64_t raw=0;raw<plan.raw_count;++raw){if(soft_stop(began,p.common)||!work.remaining()){capped=true;break;}
  native_grammar_patch_preflight_report described{};const bool okay=preparation.describe_trial(source,plan.raw[raw],memory.query,described,err,{},smaller(p.call_work,work.remaining()));
  if(!work.debit(described.work,err))return false;
  {json_row row{out.stream,out.okay,"trial_port_description"};row.u("port_index",port_index);row.u("raw_recipe",raw);request_fields(row,plan.raw[raw]);row.s("decision",decision_name(described.decision));row.b("complete",described.completed);row.u("work",described.work);row.u("copy_bytes",described.copy_bytes);row.u("ns",described.total_ns);row.u("error",uint64_t(err.code));row.u("rejection_code",uint64_t(described.rejection.code));row.u("rejection_offset",described.rejection.offset);row.s("rejection_reason",described.rejection.message);row.b("source_constructed",false);preflight_fields(row,described);}
  if(!okay||!described.completed){if(err.code==errc::none)fail(err,errc::resource_limit,raw,"trial port description incomplete");if(err.code==errc::resource_limit){capped=true;out.problem("trial_port_cap",err);err={};break;}return false;}
  if(described.decision==native_grammar_patch_decision::changed){eligible=true;break;}
 }
 return true;
}
} // namespace
bool current_ports(const graph& source,const graph& witness,const native_context_witness& shared,const dag_fitch_chart& exactchart,const policy& p,roles& memory,
 ledger& discovery,uint64_t began,uint64_t epoch,uint64_t geometry_revision,uint64_t max_matches,buffer<port_plan>& result,
 uint64_t& examined,uint64_t& matches,uint64_t& direct_calls,bool& truncated,report_file& out,error& err) noexcept {
 const auto catalogue_began=clock_ns();
 if(!finite(max_matches)||max_matches>32||max_matches>p.port_probes||p.producer!=grammar_producer::four||
    !source.finalized||!witness.finalized||!shared.usable()||!shared.is_for(witness)||!exactchart.is_pattern_basis_for(source,source))
  return fail(err,errc::invalid_graph,epoch,"Current catalogue requires its exact ordinary chart, TREE and finite matched-port bound");
 const auto before=discovery.spent;uint64_t ports{};matches=0;bool complete=false;
 buffer<port_plan> selected{memory.metadata};examined=0;direct_calls=0;truncated=false;
 struct footer {
  ledger& discovery;uint64_t before,epoch,started;uint64_t& ports;uint64_t& examined;uint64_t& matches;bool& complete;bool& truncated;
  report_file& out;
  ~footer(){json_row row{out.stream,out.okay,"continuation_catalogue"};row.u("epoch",epoch);row.u("ports",ports);
   row.u("work",discovery.spent-before);row.u("ns",clock_ns()-started);row.u("examined",examined);row.u("matched",matches);row.b("complete",complete);row.b("truncated",truncated);}
 } measured{discovery,before,epoch,catalogue_began,ports,examined,matches,complete,truncated,out};
 if(!take(discovery,began,p,err))return false;
 dag_fitch_chart_metrics charted{};
 if(!exactchart.inspect(charted,err))return false;
 if(!charted.initialized||!charted.completed||!charted.optimal||charted.profile_basis||
    charted.objective!=dag_fitch_chart_objective::reference_ua)
  return fail(err,errc::invalid_graph,epoch,"Current catalogue needs the completed exact Current chart");
 if(soft_stop(began,p.common)||!discovery.remaining())
  return fail(err,errc::resource_limit,discovery.spent,"Current discovery exhausted before geometry");
 buffer<node_info> info{memory.metadata};buffer<port_plan> catalogue{memory.metadata};buffer<uint64_t> order{memory.metadata};
 if(!geometry(source,exactchart,info,discovery,began,p,err))return false;
 const auto total_leaves=info[source.root].leaves;bool catalogue_done=false,replay_exists=false;
 for(uint64_t parent=0;parent<source.nodes.size()&&!catalogue_done;++parent){
  if(!take(discovery,began,p,err))return false;
  const auto& node=source.nodes[parent];uint64_t last=none;
  for(uint64_t j=0;j<node.outgoing_count;++j){
   if(!take(discovery,began,p,err))return false;
   const auto& edge=source.edges[source.outgoing[node.outgoing_begin+j]];
   if(edge.clade==last)continue;last=edge.clade;
   if(p.replay_port&&(parent!=p.replay.parent||edge.clade!=p.replay.clade))continue;
   if(p.replay_port)replay_exists=true;
   const auto leaves=info[edge.child].leaves;
   if(leaves<p.common.min_leaves||leaves>p.common.max_leaves||leaves>=total_leaves)continue;
   port_plan candidate{};
   // The mixed pool admits only four WHOLE skeletons, never a partial form batch.
   if(!four_recipes(source,info,parent,edge.clade,candidate,discovery,began,p,err,4))return false;
   candidate.root=none;
   for(uint64_t at=0;at<node.outgoing_count;++at){
    if(!take(discovery,began,p,err))return false;
    const auto& alternative=source.edges[source.outgoing[node.outgoing_begin+at]];
    if(alternative.clade==edge.clade&&source.nodes[alternative.child].kind==node_kind::inner&&
       info[alternative.child].groups==2&&(candidate.root==none||alternative.child<candidate.root))candidate.root=alternative.child;
   }
   if(candidate.root==none)continue;candidate.leaves=info[candidate.root].leaves;
   if(catalogue.size()==p.common.discovery_limit){truncated=true;catalogue_done=true;break;}
   if(!take(discovery,began,p,err)||!catalogue.push(candidate,err))return false;
   memory.metadata.note_copy(sizeof(port_plan));ports=catalogue.size();
  }
 }
 if(p.replay_port&&(!replay_exists||catalogue.empty()))
  return fail(err,errc::unsupported,p.replay.parent,"explicit replay port is not a supported proper Current port");
 for(size_t i=0;i<catalogue.size();++i){
  if(!pressure(source,info,catalogue[i],memory,discovery,began,p,err)||
     !take(discovery,began,p,err)||!order.push(i,err))return false;
 }
 port_order ranking{catalogue,discovery,began,p,err};
 if(!ogi::fallible_sort_u64(order.data(),order.size(),compare_ports,&ranking))return false;
 ledger matching{smaller(p.common.local_work,discovery.remaining()),0};
 const auto start=order.empty()?uint64_t{0}:epoch%order.size();uint64_t visited{};
 for(;visited<order.size()&&selected.size()<max_matches;++visited){
  if(soft_stop(began,p.common)||!discovery.remaining())
   return fail(err,errc::resource_limit,discovery.spent,"Current discovery exhausted before clade matching");
  if(!take(discovery,began,p,err))return false;
  const auto ordinal=order[size_t((start+visited)%order.size())];auto candidate=catalogue[size_t(ordinal)];++examined;
  const auto allowance=smaller(matching.remaining(),discovery.remaining());
  if(!allowance)return fail(err,errc::resource_limit,discovery.spent,"Current matching slice exhausted");
  if(!shared.usable()||!shared.is_for(witness))return fail(err,errc::invalid_graph,epoch,"Current TREE binding changed during discovery");
  // The caller keeps this exact geometry object/provider/revision immutable.
  // Direct matching uses actual Current reachable leaf observations, never its
  // internal states, and introduces no temporary graph or numerical authority.
  const auto match_began=clock_ns();uint64_t match_work{},carrier=none;error unmatched{};++direct_calls;
  const bool matched=shared.match_clade(source,candidate.root,memory.query,smaller(p.call_work,allowance),match_work,carrier,unmatched);
  const auto match_ns=clock_ns()-match_began;
  if(!discovery.debit(match_work,err)||!matching.debit(match_work,err))return false;
  {json_row row{out.stream,out.okay,"port_match"};row.u("epoch",epoch);row.u("catalogue",ordinal);row.u("parent",candidate.port.parent);
   row.u("clade",candidate.port.clade);row.u("root",candidate.root);row.u("geometry_revision",geometry_revision);row.s("matching_mode","direct");
   row.u("work",match_work);row.u("ns",match_ns);row.u("carrier",carrier);row.b("matched",matched);row.u("error",uint64_t(unmatched.code));
   row.u("extraction_work",0);row.u("extraction_ns",0);row.b("extraction_attempted",false);row.b("extraction_complete",false);}
  if(!matched){
   if(unmatched.code==errc::resource_limit||unmatched.code==errc::overflow||unmatched.code==errc::malformed){err=unmatched;return false;}
   continue;
  }
  candidate.carrier=carrier;++matches;
  if(!take(discovery,began,p,err)||!selected.push(candidate,err))return false;
  memory.metadata.note_copy(sizeof(port_plan));
 }
 truncated|=visited<order.size();
 if(soft_stop(began,p.common))return fail(err,errc::resource_limit,discovery.spent,"Current discovery soft deadline before publication");
 complete=true;result=static_cast<buffer<port_plan>&&>(selected);
 return true;
}
namespace {
struct exterior_census_panel {
 uint64_t outside_prefix{},inside_rows{},inside_sample{},possible_crossing_pairs{},observed_crossing_pairs{};
 uint64_t profiles_helped{},correction_spread{},copy_bytes{};
};

bool census_panel(const graph& source,const dag_fitch_chart& base,const native_grammar_outside& outside,
 const native_grammar_outside_report& measured,const port_plan& port,const buffer<node_info>& info,
 const buffer<dag_fitch_chart_pattern_descriptor>& patterns,memory_budget& scratch,ledger& work,
 uint64_t began,const policy& p,exterior_census_panel& panel,error& err) noexcept {
 constexpr uint64_t exterior_cap=3,inside_cap=8;
 panel.outside_prefix=smaller(exterior_cap,measured.target_rows);
 if(panel.outside_prefix<2)return true;
 uint64_t extent{};
 if(!checked_mul(panel.outside_prefix,patterns.size(),extent))return fail(err,errc::overflow,port.port.parent,"census mask extent overflow");
 buffer<uint8_t> masks{scratch};
 if(!masks.resize(size_t(extent),err))return false;
 uint64_t baseline[exterior_cap]{};
 const auto copy_cost=[&](uint64_t count,uint64_t writes) noexcept {
  uint64_t bytes{};
  if(!checked_mul(count,sizeof(dag_fitch_chart_profile_cell),bytes)||!checked_add(bytes,writes,bytes)||!checked_add(panel.copy_bytes,bytes,panel.copy_bytes))
   return fail(err,errc::overflow,port.port.parent,"census copy accounting overflow");
  scratch.note_copy(bytes);return true;
 };
 const auto basis_ok=[&](const dag_fitch_chart_profile_cell& cell,size_t index) noexcept {
  const auto& expected=patterns[index];
  return cell.pattern==expected.pattern&&cell.representative_site==expected.representative_site&&
   cell.reference==expected.reference&&cell.weight==expected.weight&&cell.mask&&cell.mask<=15;
 };
 for(uint64_t row=0;row<panel.outside_prefix;++row){
  native_grammar_outside_row descriptor{};
  if(!take(work,began,p,err)||!outside.inspect_row(row,descriptor,err))return false;
  baseline[row]=descriptor.baseline;
  for(size_t first=0;first<patterns.size();){
   dag_fitch_chart_profile_cell cells[64]{};size_t copied{};
   const auto count=size_t(smaller(64,patterns.size()-first));
   if(!take(work,began,p,err,count)||!outside.copy_profile(row,first,cells,count,copied,err))return false;
   if(copied!=count)return fail(err,errc::invalid_graph,first,"census outside page was short");
   if(!copy_cost(copied,copied))return false;
   for(size_t j=0;j<count;++j){
    if(!basis_ok(cells[j],first+j))return fail(err,errc::invalid_graph,first+j,"census outside pattern frame changed");
    masks[row*patterns.size()+first+j]=cells[j].mask;
   }
   first+=count;
  }
 }
 // For each logical row pair, the extreme difference over arbitrary masks
 // is attained by choosing a directional, nonempty state mask at each site.
 for(uint64_t a=0;a<panel.outside_prefix;++a)for(uint64_t b=a+1;b<panel.outside_prefix;++b){
  if(!take(work,began,p,err,patterns.size()+1))return false;
  uint64_t a_advantage{},b_advantage{};
  for(size_t site=0;site<patterns.size();++site){
   const auto am=masks[a*patterns.size()+site],bm=masks[b*patterns.size()+site];
   if(am&~bm)a_advantage+=patterns[site].weight;
   if(bm&~am)b_advantage+=patterns[site].weight;
  }
  // Difference tests avoid adding an advantage to a potentially large baseline.
  const bool a_can_win=baseline[a]<baseline[b]||baseline[a]-baseline[b]<a_advantage;
  const bool b_can_win=baseline[b]<baseline[a]||baseline[b]-baseline[a]<b_advantage;
  if(a_can_win&&b_can_win)++panel.possible_crossing_pairs;
 }
 uint8_t preferences[exterior_cap][exterior_cap]{};
 uint64_t min_correction=none,max_correction{};
 const auto& parent=source.nodes[port.port.parent];
 for(uint64_t at=0;at<parent.outgoing_count;++at){
  if(!take(work,began,p,err))return false;
  const auto& edge=source.edges[source.outgoing[parent.outgoing_begin+at]];
  if(edge.clade!=port.port.clade)continue;
  const auto rows=info[edge.child].frontier;
  if(!checked_add(panel.inside_rows,rows,panel.inside_rows))return fail(err,errc::overflow,edge.child,"census inside row count overflows");
  for(uint64_t r=0;r<rows&&panel.inside_sample<inside_cap;++r){
   uint64_t costs[exterior_cap]{};
   for(uint64_t a=0;a<panel.outside_prefix;++a)costs[a]=baseline[a];
   for(size_t first=0;first<patterns.size();){
    dag_fitch_chart_profile_cell cells[64]{};size_t copied{};
    const auto count=size_t(smaller(64,patterns.size()-first));
    if(!take(work,began,p,err,count*(1+panel.outside_prefix))||!base.copy_profile(edge.child,r,first,cells,count,copied,err))return false;
    if(copied!=count)return fail(err,errc::invalid_graph,first,"census inside page was short");
    if(!copy_cost(copied,0))return false;
    for(size_t j=0;j<count;++j){
     if(!basis_ok(cells[j],first+j))return fail(err,errc::invalid_graph,first+j,"census inside pattern frame changed");
     for(uint64_t a=0;a<panel.outside_prefix;++a){
      if(!(cells[j].mask&masks[a*patterns.size()+first+j])&&!checked_add(costs[a],cells[j].weight,costs[a]))
       return fail(err,errc::overflow,first+j,"census exterior cost overflows");
     }
    }
    first+=count;
   }
   auto best=costs[0];
   for(uint64_t a=0;a<panel.outside_prefix;++a){
    best=smaller(best,costs[a]);
    for(uint64_t b=a+1;b<panel.outside_prefix;++b){
     if(costs[a]<costs[b])preferences[a][b]|=1;
     if(costs[a]>costs[b])preferences[a][b]|=2;
    }
   }
   const auto correction=costs[0]-best;
   if(correction)++panel.profiles_helped;
   min_correction=smaller(min_correction,correction);
   if(correction>max_correction)max_correction=correction;
   ++panel.inside_sample;
  }
 }
 if(!panel.inside_sample)return fail(err,errc::invalid_graph,port.port.parent,"census port has no complete inside profile");
 for(uint64_t a=0;a<panel.outside_prefix;++a)for(uint64_t b=a+1;b<panel.outside_prefix;++b)
  if(preferences[a][b]==3)++panel.observed_crossing_pairs;
 panel.correction_spread=max_correction-min_correction;
 return true;
}
} // namespace

bool screen(const graph& source,const graph& witness,const dag_fitch_chart& base,const policy& p,roles& memory,extra_roles& extra,
 native_grammar_outside& outside,screen_result& result,report_file& out,error& err,const buffer<dag_fitch_chart_pattern_descriptor>* patterns) noexcept {
 const auto began=clock_ns();ledger discovery{p.common.discovery_work,0},work{p.screen_work,0};
 const bool productive=p.ports==port_selection::productive;productive_screen_totals productive_totals{};productive_preparation shared_preparation;
 if((productive||p.census_ports)&&!patterns)return fail(err,errc::invalid_graph,0,"numeric screen needs original Base descriptors");
 struct footer {screen_result& result;ledger& discovery;ledger& work;uint64_t began;const policy& p;report_file& out;error& err;productive_preparation& shared;
  ~footer(){
   if(p.preparation==preparation_mode::shared){
    auto snapshot=shared.report;error inspection{};const bool available=shared.attempted&&shared.owner.inspect(snapshot,inspection);if(available)shared.report=snapshot;
    const auto& r=shared.report;
    json_row row{out.stream,out.okay,"screen_preparation_final"};row.u("initialize_calls",shared.initialize_calls);row.u("generation",r.generation);row.u("revision",shared.owner.revision());row.u("work",r.work);row.u("initialization_work",r.initialization_work);
    row.u("attempts",r.attempts);row.u("adoptions",r.adoptions);row.u("rebind_attempts",r.rebind_attempts);row.u("rebind_work",r.rebind_work);row.u("rebind_successes",r.rebind_successes);row.u("copy_bytes",r.copy_bytes);row.u("owner_current_bytes",r.owner_current_bytes);row.u("owner_peak_bytes",r.owner_peak_bytes);
    row.b("attempted",shared.attempted);row.b("available",available);row.b("prepared",r.prepared);row.b("pending",r.pending);row.b("trial",r.trial);
   }
   result.discovery_work=discovery.spent;result.work=work.spent;result.ns=clock_ns()-began;result.deadline=soft_stop(began,p.common);result.capped|=err.code==errc::resource_limit;
   json_row row{out.stream,out.okay,"screen_summary"};row.s("producer",producer_name(p.producer));row.b("qualified",result.qualified);row.b("capped",result.capped);row.b("deadline",result.deadline);row.b("catalogue_prefix_capped",result.geometry_prefix_capped);
   row.u("examined_ports",result.examined_ports);row.u("matched_ports",result.matched_ports);row.u("bank",result.selected.recipes);row.u("discovery_work",discovery.spent);row.u("screen_work",work.spent);row.u("ns",result.ns);row.b("global_port_ranking_claim",false);}
 } measured{result,discovery,work,began,p,out,err,shared_preparation};
 if(productive){json_row row{out.stream,out.okay,"port_selection_policy"};row.s("mode","productive");row.s("preparation",preparation_name(p.preparation));row.s("root_union",root_union_name(p.root_union));row.b("allow_region_local_union",p.root_union==root_union_mode::local);row.s("donor_operator",donor_operator_name(p.donor_operator));row.s("donor_catalogue",donor_catalogue_name(p.donor_catalogue));row.u("donor_request_cap",p.donor_operator==donor_operator_mode::fragment?255:256);row.u("fragment_pair_cap",p.donor_operator==donor_operator_mode::fragment?32640:0);row.u("fragment_forms_per_triple",p.donor_operator==donor_operator_mode::fragment?3:0);row.s("prefilter_seeds","first_actual_ids");row.s("numeric_seeds","best_complete_Q");row.u("port_probes",p.port_probes);row.u("numeric_port_cap",p.max_ports);row.u("cheap_pair_cap",32);row.u("root_cap",32);row.u("seed_cap",4);row.u("family_cap",256);row.u("pair_cap",256);row.u("screen_work",p.screen_work);row.u("screen_soft_ns",p.common.scan_ns);row.u("aggregate_attempt_cap",(p.preparation==preparation_mode::shared?35:34)*p.port_probes+290*p.max_ports);row.u("aggregate_state_cap",1000000*p.max_ports);row.u("aggregate_product_cap",1000000*p.max_ports);row.u("aggregate_choice_cap",4000000*p.max_ports);row.b("heuristic_gate",true);row.b("global_closure_claim",false);row.b("source_constructed",false);}
 native_context_witness shared;native_context_witness_report joined{};const bool shared_ok=shared.initialize(witness,memory.witness_preparation,memory.query,
  {.max_nodes=source_nodes,.max_classes=1000000,.max_work=discovery.remaining()},joined,err);
 if(!discovery.debit(joined.work,err))return false;
 {json_row row{out.stream,out.okay,"witness_preparation"};row.u("work",joined.work);row.u("ns",joined.prepare_ns);row.b("complete",joined.prepared);}
 if(!shared_ok){result.capped=err.code==errc::resource_limit;return false;}
 buffer<node_info> info{memory.metadata};buffer<port_plan> catalogue{memory.metadata};buffer<uint64_t> order{memory.metadata};
 if(!geometry(source,base,info,discovery,began,p,err)){result.capped=err.code==errc::resource_limit;return false;}
 const auto total_leaves=info[source.root].leaves;bool catalogue_done=false,replay_exists=false;
 for(uint64_t parent=0;parent<source.nodes.size()&&!catalogue_done;++parent){const auto& node=source.nodes[parent];uint64_t last=none;
  for(uint64_t j=0;j<node.outgoing_count;++j){if(!take(discovery,began,p,err))return false;const auto& edge=source.edges[source.outgoing[node.outgoing_begin+j]];
   if(edge.clade==last)continue;last=edge.clade;
   if(p.replay_port&&(parent!=p.replay.parent||edge.clade!=p.replay.clade))continue;if(p.replay_port)replay_exists=true;const auto leaves=info[edge.child].leaves;
   if(leaves<p.common.min_leaves||leaves>p.common.max_leaves||leaves>=total_leaves)continue;port_plan candidate{};
   if(!recipes(source,info,parent,edge.clade,candidate,discovery,began,p,err))return false;
   if(p.generation==proposal_generation::directed){candidate.root=none;
    for(uint64_t at=0;at<node.outgoing_count;++at){if(!take(discovery,began,p,err))return false;const auto& alternative=source.edges[source.outgoing[node.outgoing_begin+at]];
     if(alternative.clade==edge.clade&&source.nodes[alternative.child].kind==node_kind::inner&&info[alternative.child].groups==2&&(candidate.root==none||alternative.child<candidate.root))candidate.root=alternative.child;}
    if(candidate.root==none)continue;candidate.leaves=info[candidate.root].leaves;
   }else if(!candidate.raw_count||(!p.replay_port&&candidate.raw_count<minimum_changes(p)))continue;
   if(catalogue.size()==p.common.discovery_limit){result.geometry_prefix_capped=true;catalogue_done=true;break;}
   if(!catalogue.push(candidate,err))return false;
  }
 }
 if(p.replay_port&&(!replay_exists||catalogue.empty()))return fail(err,errc::unsupported,p.replay.parent,"explicit replay port is not a supported proper raw-recipe port");
 for(size_t i=0;i<catalogue.size();++i){if(!pressure(source,info,catalogue[i],memory,discovery,began,p,err)||!order.push(i,err))return false;
  json_row row{out.stream,out.okay,"catalogue"};row.s("producer",producer_name(p.producer));row.u("ordinal",i);row.u("parent",catalogue[i].port.parent);row.u("clade",catalogue[i].port.clade);row.u("root",catalogue[i].root);row.u("leaves",catalogue[i].leaves);row.u("pressure",catalogue[i].pressure);row.u("raw_recipes",catalogue[i].raw_count);row.u("skeletons",catalogue[i].skeletons);row.b("skeleton_prefix_capped",catalogue[i].skeleton_prefix_capped);row.b("score_read",false);}
 port_order ranking{catalogue,discovery,began,p,err};if(!ogi::fallible_sort_u64(order.data(),order.size(),compare_ports,&ranking))return false;
 const auto match_limit=p.census_ports?p.census_ports:(productive?p.port_probes:p.max_ports);
 for(const auto ordinal:order){if(result.matched_ports==match_limit||(productive&&productive_totals.promoted==p.max_ports)||soft_stop(began,p.common))break;if(!work.remaining()){result.capped=true;break;}++result.examined_ports;auto candidate=catalogue[ordinal];
  if(!discovery.remaining())return fail(err,errc::resource_limit,discovery.spent,"discovery WORK exhausted before Source clade matching");
  uint64_t match_work{},carrier=none;error unmatched{};const bool matched=shared.match_clade(source,candidate.root,memory.query,discovery.remaining(),match_work,carrier,unmatched);
  if(!discovery.debit(match_work,err))return false;
  {json_row row{out.stream,out.okay,"port_match"};row.u("catalogue",ordinal);row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);row.u("work",match_work);row.u("carrier",carrier);row.b("matched",matched);row.u("error",uint64_t(unmatched.code));}
  if(!matched){if(unmatched.code==errc::resource_limit){result.capped=true;err=unmatched;return false;}if(unmatched.code==errc::overflow||unmatched.code==errc::malformed){err=unmatched;return false;}continue;}
  candidate.carrier=carrier;const auto screen_index=result.matched_ports++;
  if(productive){
   {json_row row{out.stream,out.okay,"port_probe_begin"};row.u("port_index",screen_index);row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);}
   productive_port_result probe{};const bool probed=probe_productive_port(source,base,*patterns,candidate,screen_index,p,memory,extra,work,productive_totals,began,probe,out,err,p.preparation==preparation_mode::shared?&shared_preparation:nullptr);
   {json_row row{out.stream,out.okay,"port_probe_end"};row.u("port_index",screen_index);row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);}if(!probed)return false;
   result.capped|=probe.unknown;
   const auto& old=result.selected;
   const bool earlier=candidate.port.parent<old.port.parent||(candidate.port.parent==old.port.parent&&
    (candidate.port.clade<old.port.clade||(candidate.port.clade==old.port.clade&&candidate.root<old.root)));
   if(probe.exact&&(!result.qualified||probe.value<result.exact_screen_value||(probe.value==result.exact_screen_value&&earlier))){result.qualified=true;result.selected=candidate;result.exact_screen_value=probe.value;}
   if(p.preparation==preparation_mode::shared&&shared_preparation.attempted&&!shared_preparation.ready){result.capped=true;break;}
   continue;
  }
  outside.reset();native_grammar_outside_report measured_outside{};native_grammar_outside_limits limits{};
  limits.max_work=smaller(p.common.outside_work,work.remaining());limits.max_rows=4096;limits.max_context_edges=1000000;
  const bool outside_ok=outside.initialize(source,source,base,candidate.port,memory.outside,memory.query,limits,measured_outside,err);
  if(!work.debit(measured_outside.work,err))return false;
  {json_row row{out.stream,out.okay,"screen_outside"};row.u("port_index",screen_index);row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);row.u("work",measured_outside.work);row.u("rows",measured_outside.target_rows);
   row.u("products",measured_outside.products);row.u("copy_bytes",measured_outside.copy_bytes);row.u("ns",measured_outside.total_ns);row.b("complete",measured_outside.completed);row.b("initialized",measured_outside.initialized);row.u("stop",uint64_t(measured_outside.stop));}
  if(!outside_ok){if(err.code!=errc::resource_limit)return false;result.capped=true;out.problem("screen_outside_cap",err);err={};}
  const bool outside_qualifies=outside_ok&&measured_outside.completed&&measured_outside.initialized&&measured_outside.target_rows>=minimum_outside_rows(p);
  if(!measured_outside.completed||!measured_outside.initialized)result.capped=true;
  if(p.census_ports){
   exterior_census_panel panel{};
   const auto panel_start=clock_ns(),before=work.spent;
   const bool available=outside_qualifies&&census_panel(source,base,outside,measured_outside,candidate,info,*patterns,memory.query,work,began,p,panel,err);
   if(!available&&err.code!=errc::none&&err.code!=errc::resource_limit)return false;
   if(!available){result.capped=true;err={};}else ++result.census_complete;
   json_row row{out.stream,out.okay,"exterior_census"};
   row.u("port_index",screen_index);row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);row.u("leaves",candidate.leaves);
   row.u("outside_rows",measured_outside.target_rows);row.u("outside_prefix",panel.outside_prefix);
   row.u("inside_rows",panel.inside_rows);row.u("inside_sample",panel.inside_sample);
   row.u("possible_crossing_pairs",panel.possible_crossing_pairs);row.u("observed_crossing_pairs",panel.observed_crossing_pairs);
   row.u("profiles_helped",panel.profiles_helped);row.u("correction_spread",panel.correction_spread);
   row.u("work",work.spent-before);row.u("copy_bytes",panel.copy_bytes);row.u("ns",clock_ns()-panel_start);
   row.b("available",available);row.b("inside_complete",available&&panel.outside_prefix>=2&&panel.inside_rows==panel.inside_sample);
   row.b("outside_complete",measured_outside.completed&&measured_outside.initialized);row.b("score_authority",false);
   continue;
  }
  if(!outside_qualifies&&!p.replay_port)continue;
  if(soft_stop(began,p.common))break;if(!work.remaining()){result.capped=true;break;}
  if(p.admission!=admission_mode::legacy){bool eligible=p.generation==proposal_generation::directed,capped=false;
   if(!eligible&&!qualify_trial_port(source,candidate,screen_index,p,memory,extra,work,began,eligible,capped,out,err))return false;result.capped|=capped;
   if(outside_qualifies&&eligible){result.qualified=true;result.selected=candidate;
    json_row row{out.stream,out.okay,"selected_port"};row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);row.u("source_root",candidate.root);row.u("witness_carrier",candidate.carrier);row.u("leaves",candidate.leaves);row.u("outside_rows",measured_outside.target_rows);row.u("raw_recipes",candidate.raw_count);row.b("trial_admission",true);row.b("source_constructed",false);row.b("score_read",false);return true;}
   continue;
  }
  bool bank_capped=false;if(!classify_bank(source,candidate,screen_index,p,memory,extra,work,began,bank_capped,out,err)){
   if(err.code==errc::unsupported){out.problem("screen_preparation_refusal",err);err={};continue;}result.capped=err.code==errc::resource_limit;return false;}
  result.capped|=bank_capped;if(outside_qualifies&&candidate.recipes>=minimum_changes(p)){result.qualified=true;result.selected=candidate;result.changed=candidate.recipes;
   json_row row{out.stream,out.okay,"selected_port"};row.u("parent",candidate.port.parent);row.u("clade",candidate.port.clade);row.u("source_root",candidate.root);row.u("witness_carrier",candidate.carrier);
   row.u("leaves",candidate.leaves);row.u("pressure",candidate.pressure);row.u("outside_rows",measured_outside.target_rows);row.u("bank",candidate.recipes);row.b("score_read",false);return true;}
 }
 if(p.census_ports)result.census_catalogue_exhausted=result.examined_ports==order.size()&&!result.geometry_prefix_capped;
 if(productive){
  {json_row row{out.stream,out.okay,"productive_screen_summary"};row.u("matched_ports",result.matched_ports);row.u("promoted_ports",productive_totals.promoted);row.u("unknown_ports",productive_totals.unknown_ports);row.u("attempts",productive_totals.attempts);row.u("states",productive_totals.states);row.u("products",productive_totals.products);row.u("choices",productive_totals.choices);row.b("selected",result.qualified);row.b("incomplete",result.capped||soft_stop(began,p.common));row.b("global_closure_claim",false);}
  if(result.qualified){const auto& chosen=result.selected;json_row row{out.stream,out.okay,"selected_port"};row.u("parent",chosen.port.parent);row.u("clade",chosen.port.clade);row.u("source_root",chosen.root);row.u("witness_carrier",chosen.carrier);row.u("leaves",chosen.leaves);row.u("screen_exact_Q",result.exact_screen_value);row.b("screen_evidence_not_authority",true);}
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
bool compare_patch_graphs(const graph& cold,uint64_t cold_root,const graph& prepared,uint64_t prepared_root,uint64_t index,roles& memory,ledger& work,report_file& out,error& err,uint64_t max_call_work) noexcept {
 if(!finite(max_call_work))return fail(err,errc::invalid_graph,index,"patch equivalence requires finite call WORK");
 for(unsigned direction=0;direction<2;++direction){if(!work.remaining())return fail(err,errc::resource_limit,index,"no patch equivalence WORK");
  dag_fitch_chart_extension embedding;dag_fitch_chart_extension_report result{};dag_fitch_chart_extension_limits limits{};limits.max_work=smaller(max_call_work,work.remaining());
  const bool okay=embedding.initialize(direction?prepared:cold,direction?cold:prepared,memory.local_scratch,memory.query,limits,result,err);
  if(!work.debit(result.work,err))return false;
  {json_row row{out.stream,out.okay,"patch_comparison"};row.u("proposal",index);row.u("direction",direction);row.u("work",result.work);row.u("ns",result.total_ns);row.u("validation_ns",result.validation_ns);row.b("complete",result.completed);
   row.b("observations_preserved",result.observations_preserved);row.b("productions_preserved",result.productions_preserved);row.u("mapped_nodes",result.mapped_nodes);row.u("mapped_edges",result.mapped_edges);}
  if(!okay||!result.completed)return false;const auto view=embedding.view();const auto from=direction?prepared_root:cold_root,to=direction?cold_root:prepared_root;
  if(from>=view.old_nodes||view.nodes[from]!=to)return fail(err,errc::invalid_graph,index,"cold/prepared regional root mapping differs");
 }
 return true;
}
response_novelty::response_novelty(memory_budget& memory,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,ledger& work,uint64_t began,const policy& p) noexcept:
 memory_{memory},patterns_{patterns},work_{work},policy_{p},rows_{memory},masks_{memory},scratch_{memory},pending_{memory},began_{began}{}
bool response_novelty::charge(uint64_t count,error& err) noexcept {
 if(soft_stop(began_,policy_.common))return fail(err,errc::resource_limit,spent_,"response novelty soft deadline");
 if(count>max_work-spent_)return fail(err,errc::resource_limit,spent_,"response novelty lifetime WORK cap");
 if(!work_.debit(count,err))return false;spent_+=count;return true;
}
bool response_novelty::read(const dag_fitch_chart* chart,const native_grammar_profile_bank* bank,uint64_t node,uint64_t row,error& err) noexcept {
 for(uint64_t first=0;first<patterns_.size();){dag_fitch_chart_profile_cell cells[64]{};size_t copied{};const auto count=size_t(smaller(64,patterns_.size()-first));
  if(!charge(uint64_t(count)*2,err))return false;
  const bool okay=chart?chart->copy_profile(node,row,first,cells,count,copied,err):bank->copy_pending_profile(row,first,cells,count,copied,err);
  if(!okay||copied!=count)return err.code!=errc::none?false:fail(err,errc::invalid_graph,row,"response novelty incomplete profile copy");
  memory_.note_copy(uint64_t(count)*sizeof(dag_fitch_chart_profile_cell));
  for(size_t j=0;j<count;++j){const auto& wanted=patterns_[first+j];const auto& cell=cells[j];
   if(cell.pattern!=wanted.pattern||cell.representative_site!=wanted.representative_site||cell.weight!=wanted.weight||cell.reference!=wanted.reference)
    return fail(err,errc::invalid_graph,first+j,"response novelty pattern frame mismatch");scratch_[first+j]=cell.mask;}
  memory_.note_copy(count);first+=count;
 }return true;
}
bool response_novelty::locate(uint64_t& hash,uint64_t& index,error& err) noexcept {
 hash=1469598103934665603ULL;index=none;if(!charge(patterns_.size(),err))return false;
 for(const auto mask:scratch_){hash^=mask;hash*=1099511628211ULL;}
 for(uint64_t r=0;r<rows_.size();++r){if(!charge(1,err))return false;if(rows_[r].hash!=hash)continue;bool same=true;
  const auto first=r*patterns_.size();for(uint64_t j=0;j<patterns_.size();++j){if(!charge(1,err))return false;if(masks_[first+j]!=scratch_[j]){same=false;break;}}
  if(same){index=r;break;}
 }return true;
}
bool response_novelty::append(uint64_t hash,uint64_t& index,error& err) noexcept {
 if(rows_.size()==max_rows)return fail(err,errc::resource_limit,rows_.size(),"response novelty unique-mask cap");
 uint64_t next{};if(!checked_add(masks_.size(),patterns_.size(),next)||next>__SIZE_MAX__)return fail(err,errc::overflow,rows_.size(),"response novelty mask plane overflow");
 if(next>masks_.capacity()){uint64_t grown{};if(!checked_mul(masks_.capacity(),2,grown))grown=next;const auto capacity=grown>next?grown:next;
  if(capacity>__SIZE_MAX__||!charge(masks_.size(),err)||!masks_.reserve(size_t(capacity),err))return false;}
 if(rows_.size()==rows_.capacity()&&!charge(uint64_t(rows_.size())*sizeof(row),err))return false;
 if(!charge(patterns_.size()+sizeof(row),err))return false;index=rows_.size();const auto begin=masks_.size();
 if(!rows_.push({hash,none,none},err)||!masks_.resize(size_t(next),err))return false;
 for(size_t j=0;j<patterns_.size();++j)masks_[begin+j]=scratch_[j];memory_.note_copy(patterns_.size()+sizeof(row));return true;
}
bool response_novelty::initialize_impl(const graph& source,const dag_fitch_chart& base,native_grammar_port port,uint64_t& children,uint64_t& imported,error& err) noexcept {
 if(!charge(patterns_.size(),err)||!scratch_.resize(patterns_.size(),err))return false;
 if(port.parent>=source.nodes.size())return fail(err,errc::invalid_graph,port.parent,"response novelty invalid original port");const auto& parent=source.nodes[port.parent];
 for(uint64_t at=0;at<parent.outgoing_count;++at){if(!charge(1,err))return false;const auto& edge=source.edges[source.outgoing[parent.outgoing_begin+at]];if(edge.clade!=port.clade)continue;++children;
  dag_fitch_chart_node_metrics node{};if(!base.inspect_node(edge.child,node,err))return false;if(!node.frontier_complete||!node.frontier_rows)return fail(err,errc::resource_limit,edge.child,"response novelty original frontier incomplete");
  for(uint64_t r=0;r<node.frontier_rows;++r){if(!charge(1,err))return false;dag_fitch_chart_frontier_row frontier{};if(!base.inspect_frontier(edge.child,r,frontier,err)||!read(&base,nullptr,edge.child,r,err))return false;
   uint64_t hash{},index{};if(!locate(hash,index,err)||(index==none&&!append(hash,index,err)))return false;
   rows_[index].original=smaller(rows_[index].original,frontier.baseline);rows_[index].current=rows_[index].original;++imported;
  }
 }
 if(!children||rows_.empty())return fail(err,errc::invalid_graph,port.parent,"response novelty original port function empty");original_rows_=rows_.size();return true;
}
void response_novelty::initialize(const graph& source,const dag_fitch_chart& base,native_grammar_port port,report_file& out) noexcept {
 const auto began=clock_ns(),before=spent_,copy_before=memory_.tracked_copy_bytes();uint64_t children{},imported{};error err{};
 available_=initialize_impl(source,base,port,children,imported,err);
 const auto copy_after=memory_.tracked_copy_bytes();json_row event{out.stream,out.okay,"response_novelty_initialization"};event.b("complete",available_);event.b("unknown",!available_);event.u("original_children",children);event.u("imported_rows",imported);event.u("original_union_rows",available_?original_rows_:0);
 event.u("work",spent_-before);event.u("lifetime_work",spent_);event.u("copy_bytes",copy_before==none||copy_after==none||copy_after<copy_before?none:copy_after-copy_before);event.u("ns",clock_ns()-began);event.u("error",uint64_t(err.code));event.s("reason",err.message);event.b("selection_gate",false);
}
bool response_novelty::prepare_impl(const native_grammar_profile_bank& bank,counts& original,counts& cumulative,error& err) noexcept {
 native_grammar_profile_bank_report metrics{};if(!bank.inspect(metrics,err))return false;if(!metrics.complete||!metrics.pending||!metrics.pending_rows)return fail(err,errc::resource_limit,0,"response novelty requires complete pending function");
 stage_rows_=rows_.size();stage_bytes_=masks_.size();pending_rows_=metrics.pending_rows;staged_=true;
 const auto classify=[](counts& result,uint64_t old,uint64_t value) noexcept {if(old==none)++result.new_masks;else if(value<old)++result.cheaper;else if(value==old)++result.represented;else ++result.dominated;};
 for(uint64_t r=0;r<metrics.pending_rows;++r){if(!charge(1,err))return false;native_grammar_profile_bank_row profile{};if(!bank.inspect_pending_row(r,profile,err)||!read(nullptr,&bank,0,r,err))return false;
  uint64_t hash{},index{};if(!locate(hash,index,err))return false;
  classify(original,index==none?none:rows_[index].original,profile.baseline);classify(cumulative,index==none?none:rows_[index].current,profile.baseline);
  if(index==none&&!append(hash,index,err))return false;
  if(pending_.size()==pending_.capacity()&&!charge(uint64_t(pending_.size())*sizeof(change),err))return false;
  // Reserve the no-allocation adoption scan now, while this diagnostic can
  // still become unknown without disrupting structural/chart adoption.
  if(!charge(sizeof(change)+1,err)||!pending_.push({index,profile.baseline},err))return false;memory_.note_copy(sizeof(change));
 }return true;
}
void response_novelty::discard() noexcept {
 if(staged_){error ignored{};rows_.resize(size_t(stage_rows_),ignored);masks_.resize(size_t(stage_bytes_),ignored);}pending_.clear();staged_=false;
}
void response_novelty::prepare(const native_grammar_profile_bank& bank,uint64_t proposal,report_file& out) noexcept {
 const auto began=clock_ns(),before=spent_,copy_before=memory_.tracked_copy_bytes();counts original{},cumulative{};error err{};pending_rows_=0;
 if(!available_)fail(err,errc::resource_limit,spent_,"response novelty unavailable after incomplete measurement");else if(staged_)fail(err,errc::invalid_graph,proposal,"response novelty previous candidate remains unadopted");
 const bool complete=available_&&!staged_&&prepare_impl(bank,original,cumulative,err);
 if(!complete){available_=false;discard();}
 const auto copy_after=memory_.tracked_copy_bytes();json_row event{out.stream,out.okay,"response_novelty"};event.u("proposal",proposal);event.b("complete",complete);event.b("unknown",!complete);event.b("counts_available",complete);event.u("pending_rows",pending_rows_);event.u("original_union_rows",complete?original_rows_:0);event.u("cumulative_union_rows_before",complete?stage_rows_:0);
 event.u("new_masks_vs_original",complete?original.new_masks:0);event.u("cheaper_existing_masks_vs_original",complete?original.cheaper:0);event.u("equal_represented_vs_original",complete?original.represented:0);event.u("dominated_vs_original",complete?original.dominated:0);
 event.u("new_masks_vs_cumulative",complete?cumulative.new_masks:0);event.u("cheaper_existing_masks_vs_cumulative",complete?cumulative.cheaper:0);event.u("equal_represented_vs_cumulative",complete?cumulative.represented:0);event.u("dominated_vs_cumulative",complete?cumulative.dominated:0);
 event.u("work",spent_-before);event.u("lifetime_work",spent_);event.u("copy_bytes",copy_before==none||copy_after==none||copy_after<copy_before?none:copy_after-copy_before);event.u("ns",clock_ns()-began);event.u("error",uint64_t(err.code));event.s("reason",err.message);event.b("selection_gate",false);event.b("future_edit_equivalence_claim",false);event.b("adopted",false);
}
void response_novelty::accept(uint64_t proposal,report_file& out) noexcept {
 const auto began=clock_ns(),copy_before=memory_.tracked_copy_bytes();const bool complete=available_&&staged_;const auto commit_rows=pending_.size();
 if(complete){for(const auto& update:pending_)rows_[update.row].current=smaller(rows_[update.row].current,update.baseline);memory_.note_copy(uint64_t(commit_rows)*sizeof(uint64_t));pending_.clear();staged_=false;}
 const auto copy_after=memory_.tracked_copy_bytes();json_row event{out.stream,out.okay,"response_novelty_adoption"};event.u("proposal",proposal);event.b("complete",complete);event.b("unknown",!complete);event.b("adopted",true);event.u("cumulative_union_rows",complete?rows_.size():0);event.u("precharged_commit_work",complete?commit_rows:0);event.u("copy_bytes",copy_before==none||copy_after==none||copy_after<copy_before?none:copy_after-copy_before);event.u("ns",clock_ns()-began);event.b("selection_gate",false);
}
} // namespace grammar_reuse_experiment
