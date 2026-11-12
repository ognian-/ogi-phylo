// ORIGINAL source-only Science377 recovery3 large-profile client. Root alone builds/runs.
// Separate source copied from the CLOSED original; no original body is changed.
// Mode3 restores actual large-owner history and recovers its stable PLAN keys.
// Restore carries prior paid extra P; parent/depth values are diagnostics only.
// Mode3 resumes only parent/nested publication; the completed query is not replayed.
// Public declarations/documents and CLOSED <=Science376 originals only.
// The old checkpoint/history is separate; only its explicit paid W/P prefix
// enters this fresh experiment. No producer/private source or ELF consulted.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_local_refinement.hpp>
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/graph.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
// Reuse only closed event formatters, funding, finite-session reports and the
// corrected cumulative-work refusal observer. Its main/workflows stay inert.
namespace closed_science376_original {
#include "/home/ogi-agent/github/ogi-phylo-app376/tests/science376/adapter376v3.cpp"
}
namespace old371=closed_science376_original::science371;
namespace old375=closed_science376_original::science375;
namespace old376=closed_science376_original::science376v3;

namespace science377r3 {
using namespace ogi_phylo;
using old371::begin;using old371::n;using old371::end;using old371::bad;using old371::reject;using old371::path;
using old375::text;using old375::funding;
constexpr uint64_t GiB=uint64_t{1}<<30,none=~uint64_t{};
constexpr uint64_t cumulative_ceiling=2000000000000ULL,operation_ceiling=600000000000ULL;
constexpr uint64_t prior_W=471889541592ULL,prior_P=598583853067ULL;
constexpr uint64_t maximum_operations=16,maximum_advances=512;
struct advance_request {uint64_t start{},neighborhoods{},work{};};
struct session_request {
  uint64_t publish{},target{},work{},neighborhoods{},spr{},retain{},starts{},advances{},publish_work{},fences{};
  rs_local_prepared_start start[8]{};advance_request advance[maximum_advances]{};
};
struct operation_request {uint64_t kind{},work{},prefixes{};session_request session{};};
struct request {
  uint64_t mode{},W_limit{},P_limit{},W_spent{},P_spent{},seed{},max_loci{},kernel_work{},initialization_W_cap{};
  uint64_t import_P_cap{},checkpoint_P_cap{},clade_work_cap{},codec_cap{},graph_cap{},fold_cap{},selection_cap{};
  uint64_t expected_total{},expected_ua{},operations{},restore_P_prefix{};operation_request operation[maximum_operations]{};
};
static bool get(FILE* f,uint64_t& out){unsigned long long value{};if(fscanf(f,"%llu",&value)!=1)return false;out=value;return true;}
static bool read_request(const char* filename,request& r){
  FILE* f=fopen(filename,"r");if(!f)return false;uint64_t version{};bool okay=get(f,version)&&version==2;
  uint64_t* fields[]{&r.mode,&r.W_limit,&r.P_limit,&r.W_spent,&r.P_spent,&r.seed,&r.max_loci,&r.kernel_work,&r.initialization_W_cap,
    &r.import_P_cap,&r.checkpoint_P_cap,&r.clade_work_cap,&r.codec_cap,&r.graph_cap,&r.fold_cap,&r.selection_cap,&r.expected_total,&r.expected_ua,&r.operations,&r.restore_P_prefix};
  for(auto* field:fields)if(okay&&!get(f,*field))okay=false;
  okay=okay&&(r.mode==0||r.mode==2||r.mode==3)&&r.W_limit>0&&r.W_limit<=cumulative_ceiling&&r.P_limit>0&&r.P_limit<=cumulative_ceiling;
  okay=okay&&r.W_spent<=r.W_limit&&r.P_spent<r.P_limit&&r.max_loci>0&&r.kernel_work>0&&r.kernel_work<=operation_ceiling;
  okay=okay&&r.import_P_cap>0&&r.import_P_cap<=operation_ceiling&&r.checkpoint_P_cap>0&&r.checkpoint_P_cap<=operation_ceiling&&r.clade_work_cap>0&&r.clade_work_cap<=operation_ceiling;
  okay=okay&&r.codec_cap>0&&r.graph_cap>0&&r.fold_cap>0&&r.selection_cap>0&&r.expected_ua<=r.expected_total&&r.operations<=maximum_operations;
  okay=okay&&r.restore_P_prefix<=r.P_limit-r.P_spent&&r.restore_P_prefix==0;
  if(okay)okay=r.mode==0?(r.W_spent==prior_W&&r.P_spent==prior_P&&r.initialization_W_cap>0&&r.initialization_W_cap<=r.W_limit-r.W_spent&&r.operations>0):(r.mode==2?r.operations==0:r.operations==2);
  for(uint64_t i=0;okay&&i<r.operations;++i){auto& op=r.operation[i];okay=get(f,op.kind)&&op.kind<=1;
    if(!okay)break;
    if(op.kind==1){okay=get(f,op.work)&&get(f,op.prefixes)&&op.work>0&&op.work<=r.kernel_work&&op.work<=operation_ceiling&&op.prefixes>0&&op.prefixes<=100000;continue;}
    auto& s=op.session;uint64_t* fields[]{&s.publish,&s.target,&s.work,&s.neighborhoods,&s.spr,&s.retain,&s.starts,&s.advances,&s.publish_work,&s.fences};
    for(auto* field:fields)if(!get(f,*field)){okay=false;break;}
    okay=okay&&s.publish<=1&&s.target<=1&&s.work>0&&s.work<=r.kernel_work&&s.work<=operation_ceiling&&s.neighborhoods>0&&s.neighborhoods<=512&&s.spr<=128&&s.retain>0&&s.retain<=16&&s.starts>0&&s.starts<=8&&s.advances>0&&s.advances<=maximum_advances&&s.publish_work>0&&s.publish_work<=s.work&&s.fences<=1;
    for(uint64_t j=0;okay&&j<s.starts;++j){uint64_t kind{};auto& start=s.start[j];okay=get(f,kind)&&get(f,start.generator_seed)&&get(f,start.generator_depth)&&(kind==0||kind==4||kind==5);
      if(kind==0)okay=okay&&!start.generator_seed&&!start.generator_depth;if(kind==4)okay=okay&&!start.generator_depth;if(kind==5)okay=okay&&start.generator_depth>0&&start.generator_depth<=64;start.kind=rs_local_refinement_seed_kind(kind);}
    uint64_t prior{};bool seen[8]{};
    for(uint64_t j=0;okay&&j<s.advances;++j){auto& a=s.advance[j];okay=get(f,a.start)&&get(f,a.neighborhoods)&&get(f,a.work)&&a.start<s.starts&&a.start>=prior&&a.neighborhoods>0&&a.neighborhoods<=512&&a.work>0&&a.work<=s.work;if(okay){seen[a.start]=true;prior=a.start;}}
    for(uint64_t j=0;okay&&j<s.starts;++j)okay=seen[j];
  }
  if(okay&&r.operations){const auto& last=r.operation[r.operations-1];okay=last.kind==1||last.session.publish;}
  if(okay&&r.mode==3)okay=r.operation[0].kind==0&&r.operation[0].session.publish&&r.operation[0].session.target==0&&r.operation[1].kind==0&&r.operation[1].session.publish&&r.operation[1].session.target==1;
  if(okay){int tail{};do{tail=fgetc(f);}while(tail==' '||tail=='\n'||tail=='\r'||tail=='\t');okay=tail==EOF;}
  return fclose(f)==0&&okay;
}
static rs_context_limits kernel(uint64_t work){rs_context_limits k{};k.work={work};k.max_classes=14966;k.tile_classes=64;return k;}
static void provider(const char* name,const memory_budget& b){old375::provider(name,b);}
static bool state(rs_local_domain& owner,const char* label,const request& req,error& e){
  rs_local_domain_metrics m{};if(!owner.inspect(m,e))return false;
  begin("state");text("label",label);n("W_limit",m.allowances.work_limit);n("W",m.allowances.work_spent);n("P_limit",m.allowances.persistence_limit);n("P",m.allowances.persistence_spent);n("TOTAL",m.score);n("UA",m.ua);n("revision",m.revision);n("loci",m.loci);n("RNG",m.next_rng);n("moves",m.moves);n("starts",m.starts);n("adoptions",m.adoptions);n("values",m.logical_local_entries);n("ports",m.ports);n("partitions",m.partitions);n("contexts",m.contexts);n("new_contexts",m.new_contexts);n("changed_parts",m.changed_parts);n("retired_ports",m.retired_ports);n("retired_contexts",m.retired_contexts);n("ready",m.ready);n("retained",m.retained);end();
  return (m.ready&&m.retained&&m.allowances.work_limit==req.W_limit&&m.allowances.persistence_limit==req.P_limit&&m.allowances.work_spent>=req.W_spent&&m.allowances.work_spent<=req.W_limit&&m.allowances.persistence_spent>=req.P_spent&&m.allowances.persistence_spent<=req.P_limit&&m.loci==0&&m.next_rng==req.seed)||reject(e,"large owner allowance/acquisition history changed");
}
static bool policy(rs_local_domain& owner,const request& req,error& e){
  rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};if(!owner.inspect_policy(p,g,e))return false;
  begin("policy");
#define F(k,v) n(k,uint64_t(v))
  F("max_loci",p.max_loci);F("domain",p.domain);F("storage",p.endpoint_storage);F("experiment",p.experiment);F("min_leaves",p.whole.min_leaves);F("max_leaves",p.whole.max_leaves);F("retain",p.whole.retain_per_locus);
  F("starts",p.search.starts);F("sweeps",p.search.max_sweeps);F("perturbations",p.search.perturbations);F("keys",p.search.max_keys);F("donors",p.search.max_donors);F("nodes",p.search.local.max_nodes);F("raw_moves",p.search.local.max_moves);F("trials",p.search.local.max_trials);F("workers",p.search.local.workers);F("factor",p.search.local.factor_invariant_patterns);F("batch",p.search.local.cut_batch);
  F("kernel_work",p.search.local.kernel.work.max_work);F("classes",p.search.local.kernel.max_classes);F("tile",p.search.local.kernel.tile_classes);F("geometry_nodes",g.local_nodes);F("geometry_raw",g.raw_moves);F("geometry_per_locus_trials",g.per_locus_trials);F("geometry_cumulative_trials",g.cumulative_trials);F("geometry_history",g.maximum_history_members);
#undef F
  end();return (p.experiment==rs_locus_experiment_kind::large&&p.domain==rs_locus_search_domain::whole_locus&&p.endpoint_storage==rs_locus_endpoint_storage::owned_local&&p.max_loci==req.max_loci&&p.whole.min_leaves==301&&p.whole.max_leaves==1300&&p.search.local.max_nodes>=66077&&p.search.local.kernel.work.max_work==req.kernel_work&&p.search.local.kernel.max_classes==14966&&p.search.local.kernel.tile_classes==64)||reject(e,"saved large policy differs from declared policy");
}
struct target_keys {buffer<uint64_t> parent,nested;explicit target_keys(memory_budget& m):parent{m},nested{m}{};};
struct geometry_node {uint64_t left{none},right{none},preorder{},count{};};
static bool spend(uint64_t& used,uint64_t amount,uint64_t cap,error& e){if(used>cap||amount>cap-used)return fail(e,errc::resource_limit,used,"explicit client admission meter exhausted");used+=amount;return true;}
static void key_array(const buffer<uint64_t>& key){putchar('[');for(size_t i=0;i<key.size();++i){if(i)putchar(',');printf("%llu",old371::U(key[i]));}putchar(']');}
static bool collect(const rs_fold& f,uint64_t cut,buffer<uint64_t>& key,uint64_t& work,uint64_t cap,error& e){
  auto cursor=f.begin_clade(cut);uint64_t rank{};for(;;){if(!spend(work,1,cap,e))return false;if(!f.next_clade(cursor,rank))break;if(rank>=33039||(key.size()&&rank<=key[key.size()-1]))return reject(e,"source member key is not exact sorted unique ranks");if(!key.push(rank,e))return false;}return true;
}
static bool select(const rs_fold& f,memory_budget& memory,target_keys& keys,uint64_t& work,uint64_t cap,buffer<rs_conditional_port_spec>& plan,buffer<uint64_t>& protection,uint64_t& primary,error& e){
  const uint64_t size=f.node_count();if(size!=66077||size>100000||f.observations().leaf_count()!=33039)return reject(e,"full qualified source node/leaf admission changed");
  buffer<geometry_node> nodes{memory};buffer<uint64_t> stack{memory};buffer<uint8_t> seen{memory};if(!nodes.resize(size,e)||!stack.reserve(size,e)||!seen.resize(size,e))return false;
  for(uint64_t i=0;i<size;++i){if(!spend(work,1,cap,e))return false;nodes[i]={};seen[i]=0;const auto* x=f.node(i);if(!x||!x->clade.count)return reject(e,"source node absent");nodes[i].count=x->clade.count;
    if(x->logical_leaf==none){if(x->partition_count!=1)return reject(e,"source is not fixed");if(!spend(work,1,cap,e))return false;const auto* part=f.partition(x->partitions_begin);if(!part||part->slot_count!=2)return reject(e,"source is not binary");
      for(unsigned side=0;side<2;++side){if(!spend(work,2,cap,e))return false;const auto* slot=f.slot(part->slots_begin+side);if(!slot||slot->alternative_count!=1)return reject(e,"source has alternatives");const auto child=f.alternative(slot->alternatives_begin);if(child>=size)return reject(e,"source child outside node array");(side?nodes[i].right:nodes[i].left)=child;}}
  }
  auto push=[&](uint64_t id){return spend(work,1,cap,e)&&stack.push(id,e);};uint64_t preorder{};if(f.root()>=size)return reject(e,"source root outside node array");if(!push(f.root()))return false;
  while(stack.size()){const auto id=stack[stack.size()-1];stack.pop();if(!spend(work,1,cap,e))return false;if(seen[id])return reject(e,"source repeats a node");seen[id]=1;nodes[id].preorder=preorder++;
    if(nodes[id].left!=none){if(nodes[nodes[id].left].count+nodes[nodes[id].right].count!=nodes[id].count)return reject(e,"binary child leaf counts disagree");if(!push(nodes[id].right)||!push(nodes[id].left))return false;}}
  if(preorder!=size||nodes[f.root()].count!=33039)return reject(e,"source traversal does not cover full tree");
  auto descend=[&](uint64_t id,uint64_t upper,uint64_t& steps){while(nodes[id].count>upper){if(!spend(work,1,cap,e))return none;const auto& x=nodes[id];if(x.left==none)return none;id=nodes[x.left].count>=nodes[x.right].count?x.left:x.right;++steps;}return id;};
  uint64_t parent_steps{},nested_steps{};primary=descend(f.root(),600,parent_steps);if(primary==none)return e.code!=errc::none?false:reject(e,"parent descent reached a leaf");if(primary==f.root()||nodes[primary].count<301||nodes[primary].count>600)return reject(e,"deterministic parent outside301..600");
  const uint64_t nested=descend(primary,300,nested_steps);if(nested==none)return e.code!=errc::none?false:reject(e,"nested descent reached a leaf");if(nested==primary||nodes[nested].count<151||nodes[nested].count>300)return reject(e,"deterministic nested part outside151..300");
  if(!collect(f,primary,keys.parent,work,cap,e)||!collect(f,nested,keys.nested,work,cap,e))return false;
  if(keys.parent.size()!=nodes[primary].count||keys.nested.size()!=nodes[nested].count)return reject(e,"selected member count differs from source clade");
  size_t at{};for(size_t i=0;i<keys.nested.size();++i){if(!spend(work,1,cap,e))return false;while(at<keys.parent.size()&&keys.parent[at]<keys.nested[i])++at;if(at==keys.parent.size()||keys.parent[at]!=keys.nested[i])return reject(e,"nested key is not within parent");}
  if(!plan.push({primary,rs_conditional_port_role::mandatory},e)||!plan.push({nested,rs_conditional_port_role::mandatory},e)||!protection.push(primary,e)||!protection.push(nested,e))return false;
  begin("geometry");n("root",f.root());n("source_nodes",size);n("source_leaves",33039);n("primary",primary);n("parent_preorder",nodes[primary].preorder);n("parent_leaves",keys.parent.size());n("nested_cut",nested);n("nested_preorder",nodes[nested].preorder);n("nested_leaves",keys.nested.size());n("parent_descents",parent_steps);n("nested_descents",nested_steps);text("tie_rule","left_on_equal_counts");printf(",\"parent_members\":");key_array(keys.parent);printf(",\"nested_members\":");key_array(keys.nested);end();
  for(uint64_t i=0;i<2;++i){const auto cut=i?nested:primary;const auto& key=i?keys.nested:keys.parent;begin("plan_port");n("ordinal",i);n("cut",cut);n("preorder",nodes[cut].preorder);n("leaves",key.size());n("mandatory",1);n("parent",i?0:none);n("depth",i);printf(",\"members\":");key_array(key);end();}
  begin("protection");n("primary",primary);n("count",2);printf(",\"cuts\":[%llu,%llu]",old371::U(primary),old371::U(nested));text("scope","exact_mandatory_parent_and_nested_hierarchy");end();return true;
}
static bool histories(rs_local_domain& owner,const char* origin,bool cold,error& e){
  rs_local_query_summary q{};rs_local_refinement_summary r{};rs_local_prepared_metrics p{};if(!owner.inspect_query(q,e)||!owner.inspect_refinement(r,e)||!owner.inspect_prepared_refinement(p,e))return false;
  old371::summary(q,origin);old375::refinement_summary(r,origin);old376::summary(p.summary,origin,0,0);
  begin("histories");text("origin",origin);n("cold_required",cold);n("query_attempts",q.attempts);n("refinement_attempts",r.attempts);n("prepared_attempts",p.summary.attempts);n("prepared_open",p.open);n("old_checkpoint_history_imported",0);n("prior_large_owner_history_restored",!cold);end();
  if(!cold)return !p.open||reject(e,"restored numerical session is unexpectedly open");
  return (!q.attempts&&!q.finished&&!q.failures&&!q.adoptions&&!q.work&&!r.attempts&&!r.work&&!r.candidates_scored&&!r.seed_evaluations&&!r.adoptions&&!p.open&&!p.summary.attempts&&!p.summary.work&&!p.summary.candidates_scored&&!p.summary.seed_evaluations)||reject(e,"fresh large owner did not have cold histories");
}
static bool initialize(rs_local_domain& owner,funding& money,const char* source,const request& req,memory_budget& codec,memory_budget& graph_memory,memory_budget& fold_memory,memory_budget& selection,target_keys& keys,error& e){
  uint64_t geometry_W{},input_P{};bool okay{};
  struct cost_record {const request& req;uint64_t& w;uint64_t& p;bool emitted{};void finish(){if(emitted)return;emitted=true;begin("input_cost_final");n("carried_W",req.W_spent);n("carried_P",req.P_spent);n("geometry_W",req.W_spent+w);n("input_P",req.P_spent+p);n("new_geometry_W",w);n("new_input_P",p);n("pre_owner_W",req.W_spent+w);n("pre_owner_P",req.P_spent+p);n("owner_initialization_included",0);end();}~cost_record(){finish();}} record{req,geometry_W,input_P};
  auto remaining=[&](){const uint64_t physical=req.P_limit-req.P_spent;return input_P>=req.import_P_cap||input_P>=physical?uint64_t{}:(req.import_P_cap-input_P<physical-input_P?req.import_P_cap-input_P:physical-input_P);};
  auto enter=[&](const char* operation){if(!remaining())return fail(e,errc::resource_limit,input_P,"explicit import persistence cap exhausted");++input_P;begin("input_enter");text("operation",operation);n("charged_P",1);n("new_input_P",input_P);n("P",req.P_spent+input_P);end();return true;};
  auto finish=[&](const char* operation,bool success,uint64_t inner){if(inner>none-input_P)return fail(e,errc::overflow,input_P,"reported input cost overflow");input_P+=inner;begin("input_phase");text("operation",operation);n("okay",success);n("entered_P",1);n("inner_work",inner);n("new_input_P",input_P);n("P",req.P_spent+input_P);end();return input_P<=req.import_P_cap&&input_P<=req.P_limit-req.P_spent||fail(e,errc::resource_limit,input_P,"actual import cost exceeded declared cap");};
  {input_source input{};graph raw{};rs_fold carrier{};rs_fold_metrics prepared{};rs_score_metrics score{};
    if(!enter("open"))return false;okay=input.open(source,{},codec,e);if(!finish("open",okay,0)||!okay)return false;
    load_options load{};load.memory=&graph_memory;load.max_nodes=100000;load.max_edges=200000;load.max_record_bytes=GiB;load.max_native_clade_work=req.clade_work_cap;
    if(!enter("load_native"))return false;okay=load_native(input.view(),load,raw,e);if(!finish("load_native",okay,0)||!okay)return false;
    begin("input_metrics");n("source_bytes",input.metrics().source_bytes);n("decoded_bytes",input.metrics().decoded_bytes);n("mapped_bytes",input.metrics().mapped_bytes);n("max_source_nodes",load.max_nodes);n("max_source_edges",load.max_edges);end();
    if(!enter("finalize_graph"))return false;okay=finalize_graph(raw,load,e);const bool finalized_fits=finish("finalize_graph",okay,0);begin("native_clade");n("work",raw.metrics.native_clade_repair_work);n("limit",req.clade_work_cap);n("groups",raw.metrics.native_clade_groups_repaired);n("edges",raw.metrics.native_clade_edges_reassigned);n("finalized",okay);n("independent_of_RS_W",1);end();if(!finalized_fits||!okay)return false;
    load_options out=load;out.memory=&fold_memory;
    if(!enter("initialize_checkpoint"))return false;okay=carrier.initialize_checkpoint(raw,out,rs_normalization::explicit_binary,{remaining()},prepared,e);if(!finish("initialize_checkpoint",okay,prepared.work)||!okay)return false;
    if(!enter("fresh_score"))return false;okay=carrier.score({remaining()},score,e,&money.scratch);const bool score_fits=finish("fresh_score",okay,score.work);old371::score("input",score);if(!score_fits||!okay||!score.completed)return false;
    if(score.score!=req.expected_total||score.ua_score!=req.expected_ua||carrier.observations().leaf_count()!=33039||carrier.observations().site_count()!=29903||carrier.observations().class_count()!=14966)return reject(e,"qualified PB source score/dimensions changed");
    buffer<rs_conditional_port_spec> plan{selection};buffer<uint64_t> protected_cuts{selection};uint64_t primary{};const uint64_t geometry_cap=req.kernel_work<req.W_limit-req.W_spent?req.kernel_work:req.W_limit-req.W_spent;
    if(!select(carrier,selection,keys,geometry_W,geometry_cap,plan,protected_cuts,primary,e))return false;
    rs_locus_trajectory_limits limits{};if(!rs_large_locus_policy(req.max_loci,kernel(req.kernel_work),limits,e))return false;record.finish();
    const uint64_t entered_W=req.W_spent+geometry_W,entered_P=req.P_spent+input_P;
    begin("admission");n("carried_W",req.W_spent);n("carried_P",req.P_spent);n("initial_W",entered_W);n("initial_P",entered_P);n("W_limit",req.W_limit);n("P_limit",req.P_limit);n("seed",req.seed);n("max_loci",req.max_loci);n("kernel_work",req.kernel_work);n("initialization_W_cap",req.initialization_W_cap);n("old_checkpoint_imported",0);n("old_language_union",0);n("old_trial_credit",0);n("plan_count",plan.size());n("protection_count",protected_cuts.size());n("plan_min",101);n("plan_max",1300);end();
    rs_local_domain_metrics m{};okay=owner.initialize_experiment(carrier,plan.data(),plan.size(),{101,1300},primary,protected_cuts.data(),protected_cuts.size(),req.seed,limits,{req.W_limit,entered_W,req.P_limit,entered_P},money.roles(),money.output(),m,e);
    const bool known=m.allowances.work_limit==req.W_limit&&m.allowances.persistence_limit==req.P_limit&&m.allowances.work_spent>=entered_W&&m.allowances.persistence_spent>=entered_P;
    begin("initialize");n("okay",okay);n("before_W",entered_W);n("before_P",entered_P);n("entered_W",entered_W);n("entered_P",entered_P);n("reported_metric_work",m.work);n("copy_bytes",m.copy_bytes);n("W",m.allowances.work_spent);n("P",m.allowances.persistence_spent);n("reported_W",m.allowances.work_spent);n("reported_P",m.allowances.persistence_spent);n("actual_allowance_cost_known",known);n("unknown_initialization_work",!known);if(known){n("initialization_work_debit",m.allowances.work_spent-entered_W);n("initialization_W_debit",m.allowances.work_spent-entered_W);n("initialization_P_debit",m.allowances.persistence_spent-entered_P);n("new_W",m.allowances.work_spent-req.W_spent);n("new_P",m.allowances.persistence_spent-req.P_spent);}end();
    if(!okay)return false;if(!known)return reject(e,"successful initialization lacks authoritative allowance metrics");
    const uint64_t actual_new_W=m.allowances.work_spent-req.W_spent;begin("initialization_guard");n("carried_W",req.W_spent);n("W",m.allowances.work_spent);n("actual_new_W",actual_new_W);n("initialization_W_cap",req.initialization_W_cap);n("passed",actual_new_W<=req.initialization_W_cap);n("kernel_work",req.kernel_work);n("postinitialize_check",1);n("preinitialize_guarantee",0);end();
    if(actual_new_W>req.initialization_W_cap)return reject(e,"actual paid initialization prefix exceeded Root guard; no search admitted");
  }
  begin("source_wrappers_retired");n("file",1);n("graph",1);n("carrier",1);n("PLAN_arrays",1);n("exact_target_keys_retained",1);n("physical_backing_drain_claim",0);end();provider("input",codec);provider("input_graph",graph_memory);provider("input_fold",fold_memory);provider("selection",selection);
  return !codec.current()&&!graph_memory.current()&&state(owner,"initialized",req,e)&&policy(owner,req,e)&&histories(owner,"before",true,e);
}
static bool persistence(rs_local_domain& owner,funding& money,const char* source,const char* directory,const char* file,const request& req,bool restoring,error& e){
  memory_budget writer{GiB},graph{4*GiB},fold{4*GiB},io{GiB};rs_local_domain_persistence_metrics p{};const uint64_t prior_extra=restoring?req.restore_P_prefix:0;uint64_t extra=prior_extra;rs_chart_persistence_limits limits{};limits.work={req.checkpoint_P_cap};limits.max_bytes=limits.max_record_bytes=GiB;
  if(restoring&&(req.P_spent>req.P_limit||prior_extra>req.P_limit-req.P_spent))return reject(e,"paid restore prefix exceeds saved persistence allowance");
  char target[4096]{};if(!restoring&&!path(target,directory,file,e))return false;
  const bool okay=restoring?owner.restore(source,money.roles(),money.output(),{&writer,&graph,&fold,&money.scratch},io,limits,extra,p,e):owner.checkpoint(target,{&writer,&graph,&fold,&money.scratch},io,limits,p,e);
  old375::persistence(restoring?"restore":"checkpoint",p,extra);if(!restoring){begin("snapshot");text("file",file);n("okay",okay);end();}
  const bool accumulator_consistent=extra>=prior_extra&&extra-prior_extra==p.work;
  if(restoring){begin("restore_costs");n("prior_extra",prior_extra);n("current_call_work",p.work);n("cumulative_extra",extra);n("source_saved_P",req.P_spent);n("logical_paid_before_P",req.P_spent+prior_extra);n("logical_paid_after_P",req.P_spent+extra);n("installed_P",p.domain.allowances.persistence_spent);n("restore_okay",okay);n("cost_accumulator_consistent",accumulator_consistent);end();}
  begin("persistence_components");text("operation",restoring?"restore":"checkpoint");n("identity_work",p.identity_work);n("value_work",p.value_work);n("epoch_work",p.epoch_work);n("rebuild_work",p.rebuild_work);n("copy_bytes",p.copy_bytes);end();
  provider(restoring?"restore_writer":"cp_writer",writer);provider(restoring?"restore_reload_graph":"cp_reload_graph",graph);provider(restoring?"restore_reload_fold":"cp_reload_fold",fold);provider(restoring?"restore_io":"cp_io",io);
  const bool common=okay&&p.completed&&!p.cancelled&&!writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&!money.scratch.current()&&!p.carrier.source_score_reused&&p.carrier.reload_score.completed&&p.carrier.reload_score.score==p.domain.score&&p.carrier.reload_score.ua_score==p.domain.ua;
  if(restoring)return common&&p.restored&&accumulator_consistent&&p.domain.allowances.work_spent==req.W_spent&&p.domain.allowances.persistence_spent==req.P_spent+extra&&p.domain.score==req.expected_total&&p.domain.ua==req.expected_ua&&state(owner,"restored",req,e)&&policy(owner,req,e)&&histories(owner,"before",false,e);
  return common&&p.published&&p.carrier.source_score.completed&&p.carrier.source_score.score==p.domain.score&&p.carrier.source_score.ua_score==p.domain.ua;
}
static bool recover_targets(rs_local_domain& owner,target_keys& keys,error& e){
  rs_local_domain_metrics before{},after{};if(!owner.inspect(before,e))return false;const auto* language=owner.language_view(e);if(!language)return false;rs_conditional_chart_metrics chart{};if(!language->inspect(chart,e))return false;
  if(before.ports!=2||chart.mandatory_ports!=2||chart.optional_ports||keys.parent.size()||keys.nested.size())return reject(e,"recovery requires exactly two mandatory current PLAN ports and empty client keys");
  rs_conditional_port_metrics port[2]{};uint64_t parent=none,nested=none;
  for(uint64_t p=0;p<2;++p){if(!language->inspect_port(p,port[p],e))return false;begin("restored_port_observation");n("query_index",p);n("ordinal",port[p].ordinal);n("parent",port[p].parent);n("depth",port[p].depth);n("leaves",port[p].leaves);n("role",uint64_t(port[p].role));end();if(port[p].role!=rs_conditional_port_role::mandatory)return reject(e,"restored port is not mandatory");
    if(port[p].leaves>=301&&port[p].leaves<=600){if(parent!=none)return reject(e,"restored PLAN has ambiguous parent");parent=p;}
    else if(port[p].leaves>=151&&port[p].leaves<=300){if(nested!=none)return reject(e,"restored PLAN has ambiguous nested part");nested=p;}else return reject(e,"restored PLAN member count outside declared target bands");}
  if(parent==none||nested==none||parent==nested||port[parent].leaves>=before.leaves)return reject(e,"restored mandatory PLAN keys are not two proper target parts");
  for(uint64_t target=0;target<2;++target){const uint64_t p=target?nested:parent;auto& key=target?keys.nested:keys.parent;
    for(uint64_t j=0;j<port[p].leaves;++j){uint64_t rank{};if(!language->inspect_member(p,j,rank,e))return false;if(rank>=before.leaves||(key.size()&&rank<=key[key.size()-1]))return reject(e,"restored exact target members are not sorted unique logical ranks");if(!key.push(rank,e))return false;}}
  size_t at{};for(size_t j=0;j<keys.nested.size();++j){while(at<keys.parent.size()&&keys.parent[at]<keys.nested[j])++at;if(at==keys.parent.size()||keys.parent[at]!=keys.nested[j])return reject(e,"restored nested members are not a subset of parent");}
  if(!owner.inspect(after,e))return false;if(!old376::same_allowances(before,after)||!old376::same_inventory(before,after))return reject(e,"read-only target recovery changed owner allowances or history");
  for(uint64_t target=0;target<2;++target){const uint64_t p=target?nested:parent;const auto& key=target?keys.nested:keys.parent;begin("recovered_target_keys");n("target",target);n("current_part",p);n("leaves",key.size());n("mandatory",1);n("parent",port[p].parent);n("depth",port[p].depth);n("revision",after.revision);n("RNG",after.next_rng);n("W",after.allowances.work_spent);n("P",after.allowances.persistence_spent);printf(",\"members\":");key_array(key);end();}
  begin("recovered_target_metadata");n("mandatory_ports",2);n("primary_target",0);n("proper_laminar_hierarchy",1);n("absolute_parent_depth_admission",0);n("native_primary_protection_inspection_available",0);n("host_archived_epoch_keys_primary_protection_check_required",1);n("owner_allowances_unchanged",1);n("owner_history_unchanged",1);n("reselection_from_current_topology",0);n("new_W_granted",0);end();return true;
}
static bool resolve(rs_local_domain& owner,const buffer<uint64_t>& key,uint64_t target,uint64_t operation,uint64_t& part,error& e){
  rs_local_domain_metrics m{};if(!owner.inspect(m,e))return false;const auto* language=owner.language_view(e);if(!language)return false;uint64_t matches{},inspection_steps{};
  for(uint64_t p=0;p<m.ports;++p){rs_conditional_port_metrics port{};if(!language->inspect_port(p,port,e))return false;++inspection_steps;if(port.leaves!=key.size()||port.role!=rs_conditional_port_role::mandatory)continue;bool equal=true;
    for(uint64_t j=0;j<key.size();++j){uint64_t rank{};if(!language->inspect_member(p,j,rank,e))return false;++inspection_steps;if(rank!=key[j]){equal=false;break;}}
    if(equal){part=p;++matches;}}
  if(matches!=1)return reject(e,"current exact target key did not resolve uniquely");begin("target_binding");n("operation_index",operation);n("target",target);n("current_part",part);n("exact_matches",matches);n("public_inspection_steps",inspection_steps);n("revision",m.revision);n("W",m.allowances.work_spent);n("P",m.allowances.persistence_spent);end();return old375::target(owner,part,e);
}
static bool session(rs_local_domain& owner,funding& money,const session_request& s,uint64_t index,uint64_t part,const char* directory,error& e){
  rs_local_query_basis basis{};rs_local_domain_metrics before{};if(!owner.query_basis(basis,e)||!owner.inspect(before,e))return false;
  rs_locus_trajectory_limits saved{};rs_local_experiment_geometry geometry{};rs_local_refinement_summary old{};rs_local_prepared_metrics completed{};if(!owner.inspect_policy(saved,geometry,e)||!owner.inspect_refinement(old,e)||!owner.inspect_prepared_refinement(completed,e))return false;
  const uint64_t held=saved.search.local.max_trials,joint=old.candidates_scored+old.seed_evaluations+completed.summary.candidates_scored+completed.summary.seed_evaluations;
  begin("prepared_admission");n("session",index);n("saved_local_trial_ceiling",held);n("effective_trial_ceiling",held);n("joint_actual_trials",joint);n("remaining_trials",joint<=held?held-joint:0);n("acquisition_history_trials",0);n("carried_prefix_trial_credit",0);end();if(joint>=held)return reject(e,"large saved cumulative trial allowance exhausted");
  begin("prepared_request");n("session",index);n("operation_index",index);n("target",s.target);n("part",part);n("session_work",s.work);n("neighborhoods",s.neighborhoods);n("spr",s.spr);n("retain",s.retain);n("starts",s.starts);n("advances",s.advances);n("publish",s.publish);n("publish_work",s.publish_work);n("basis_generation",basis.generation);n("basis_revision",basis.revision);end();
  rs_local_prepared_limits limits{};limits.kernel=kernel(s.work);limits.max_neighborhoods=s.neighborhoods;limits.max_spr_escapes=s.spr;limits.retain=s.retain;rs_local_prepared_metrics m{};uint64_t op{};const bool opened=owner.begin_prepared_refinement(basis,part,s.start,size_t(s.starts),limits,m,e);error call=e;old376::report("begin",index,op++,m,call,opened,before.allowances.work_spent,before.allowances.persistence_spent);bool usable=opened&&m.open&&call.code==errc::none,resource_terminal=false;
  if(usable&&s.fences){e={};if(!old376::fences(owner,money,basis,part,index,directory,e)){usable=false;if(e.code==errc::none)reject(e,"open refusal observation changed owner or spent work");call=e;}}
  for(uint64_t i=0;usable&&i<s.advances;++i){const auto& a=s.advance[i];if(m.completed||m.starts_completed>a.start){begin("prepared_advance_skipped");n("session",index);n("row",i);n("start",a.start);n("completed",m.completed);n("starts_completed",m.starts_completed);end();continue;}
    if(m.active_start>a.start||a.start>m.starts_completed||(m.active_start<a.start&&m.starts_started>m.starts_completed)){reject(e,"declared ordered schedule does not name the actual active/next start");call=e;usable=false;break;}
    rs_local_domain_metrics prior{};if(!owner.inspect(prior,e)){usable=false;call=e;break;}const auto previous=m.start[a.start];const uint64_t previous_started=m.starts_started,previous_completed=m.starts_completed;e={};const auto outcome=owner.advance_prepared_refinement(basis,a.neighborhoods,kernel(a.work),m,e);call=e;begin("prepared_advance_request");n("session",index);n("op",op);n("row",i);n("start",a.start);n("neighborhoods",a.neighborhoods);n("work",a.work);end();old376::report("advance",index,op++,m,call,uint64_t(outcome),prior.allowances.work_spent,prior.allowances.persistence_spent);
    if(!m.open||m.cancelled||m.stale||(call.code!=errc::none&&call.code!=errc::resource_limit)){usable=false;break;}const auto stop=m.start[a.start].stop;
    if(stop==rs_local_refinement_stop::trial_limit||stop==rs_local_refinement_stop::work_limit||stop==rs_local_refinement_stop::key_limit){resource_terminal=true;begin("prepared_schedule_stop");n("session",index);n("op",op-1);n("row",i);n("start",a.start);n("stop",uint64_t(stop));n("error",uint64_t(call.code));n("next_unexecuted_row",i+1);n("unexecuted_tail",s.advances-i-1);end();break;}
    const auto& current=m.start[a.start];const bool progressed=m.starts_started>previous_started||m.starts_completed>previous_completed||current.nni_attempted>previous.nni_attempted||current.spr_attempted>previous.spr_attempted||current.constructions>previous.constructions||current.generator_draws>previous.generator_draws||current.seed_evaluations>previous.seed_evaluations||current.duplicate_starts>previous.duplicate_starts||current.seed_ready!=previous.seed_ready||current.prefix_ready!=previous.prefix_ready||current.finished!=previous.finished||current.stop!=previous.stop;
    begin("prepared_progress");n("session",index);n("op",op-1);n("row",i);n("start",a.start);n("progressed",progressed);n("before_nni_attempted",previous.nni_attempted);n("after_nni_attempted",current.nni_attempted);n("before_spr_attempted",previous.spr_attempted);n("after_spr_attempted",current.spr_attempted);n("before_starts_started",previous_started);n("after_starts_started",m.starts_started);n("before_starts_completed",previous_completed);n("after_starts_completed",m.starts_completed);end();
    if(call.code==errc::none&&!progressed){reject(e,"advance returned without public start/neighborhood progress");call=e;usable=false;break;}if(call.code==errc::resource_limit)break;
  }
  if(usable&&!resource_terminal){bool complete=m.starts_completed==s.starts;for(uint64_t j=0;j<s.starts;++j){const auto& start=m.start[j];const uint64_t stop=uint64_t(start.stop);const bool duplicate=start.duplicate_starts>0&&!start.cancelled&&start.seed_evaluations==0;complete=complete&&!start.cancelled&&((start.finished&&stop>=1&&stop<=5)||duplicate);}
    if(!complete){begin("schedule_exhausted_incomplete");n("session",index);n("declared_rows",s.advances);n("starts",s.starts);n("starts_started",m.starts_started);n("starts_completed",m.starts_completed);n("active_start",m.active_start);n("public_resource_terminal",0);n("publication_allowed",0);end();reject(e,"schedule_exhausted_incomplete: no actual complete or resource-terminal start boundary");call=e;usable=false;}}
  rs_local_domain_metrics prior{};error closing{};if(!owner.inspect(prior,closing)){e=closing;return false;}if(m.open){if(s.publish&&usable){const auto outcome=owner.publish_prepared_refinement(basis,kernel(s.publish_work),m,closing);old376::report("publish",index,op++,m,closing,uint64_t(outcome),prior.allowances.work_spent,prior.allowances.persistence_spent);}else{const bool discarded=owner.discard_prepared_refinement(m,closing);old376::report("discard",index,op++,m,closing,discarded,prior.allowances.work_spent,prior.allowances.persistence_spent);}}
  rs_local_prepared_metrics inspected{};error ie{};if(!owner.inspect_prepared_refinement(inspected,ie)){e=ie;return false;}old376::summary(inspected.summary,"closed-inspect",index,op);begin("prepared_closed");n("session",index);n("open",inspected.open);n("live_work",inspected.work);n("live_starts",inspected.starts);n("live_node_class_cells",inspected.node_class_cells);n("live_edge_class_cells",inspected.edge_class_cells);n("usable",usable);n("close_error",uint64_t(closing.code));end();e=call.code!=errc::none&&call.code!=errc::resource_limit?call:closing;
  return usable&&!inspected.open&&(e.code==errc::none||e.code==errc::resource_limit)&&(s.publish?inspected.summary.last.published:inspected.summary.last.discarded);
}
static int run(const char* source,const char* directory,const request& req,const uint64_t* caps){
  funding money{caps};memory_budget codec{req.codec_cap},raw{req.graph_cap},fold{req.fold_cap},selection{req.selection_cap};int result{};
  {target_keys keys{selection};rs_local_domain owner{};rs_fold owned{};error e{};auto body=[&]()->int{
    begin("request");n("protocol_version",2);n("campaign",377);n("recovery_version",3);n("mode",req.mode);n("W_limit",req.W_limit);n("P_limit",req.P_limit);n("carried_W",req.W_spent);n("carried_P",req.P_spent);n("restore_P_prefix",req.restore_P_prefix);n("operations",req.operations);n("initialization_W_cap",req.initialization_W_cap);n("kernel_work",req.kernel_work);n("import_P_cap",req.import_P_cap);n("checkpoint_P_cap",req.checkpoint_P_cap);n("old_history_separate",1);n("large_owner_history_retained",req.mode!=0);end();
    if(req.mode==0){if(!initialize(owner,money,source,req,codec,raw,fold,selection,keys,e))return bad("initialize_large_experiment",e);}else if(!persistence(owner,money,source,directory,nullptr,req,true,e))return bad("restore_large_owner",e);
    if(req.mode==3&&!recover_targets(owner,keys,e))return bad("recover_restored_target_keys",e);
    const char* initial_label=req.mode==0?"initialized":"restored";if(!old375::patterns(owner,e)||!state(owner,req.mode==0?"initialized-gate":"restored-gate",req,e)||!old375::wait(directory,initial_label,e))return bad("input_gate",e);
    uint64_t sessions{},queries{},checkpoints{},executed{};bool usable=true;error call{};
    for(uint64_t i=0;i<req.operations;++i){const auto& op=req.operation[i];++executed;begin("operation_request");n("operation_index",i);n("kind",op.kind);if(op.kind==0){n("target",op.session.target);n("publish",op.session.publish);}else{n("work",op.work);n("prefixes",op.prefixes);}end();
      if(op.kind==0){uint64_t part{};const auto& key=op.session.target?keys.nested:keys.parent;e={};if(!resolve(owner,key,op.session.target,i,part,e))return bad("current_exact_target",e);++sessions;usable=session(owner,money,op.session,i,part,directory,e);call=e;e={};if(!state(owner,"after_prepared_session",req,e))return bad("prepared_state",e);
        if(!op.session.publish){if(!usable)return bad("discard_control_failed",call);continue;}}
      else{rs_local_domain_metrics before{};rs_local_query_basis basis{};e={};if(!owner.inspect(before,e)||!owner.query_basis(basis,e))return bad("query_basis",e);const uint64_t remaining=before.allowances.work_limit-before.allowances.work_spent;const uint64_t effective=op.work<remaining?op.work:remaining;begin("query_admission");n("operation_index",i);n("requested_cap",op.work);n("actual_remaining",remaining);n("effective_work",effective);n("prefixes",op.prefixes);n("before_W",before.allowances.work_spent);n("before_P",before.allowances.persistence_spent);n("basis_generation",basis.generation);n("basis_revision",basis.revision);end();if(!effective)return bad("query_admission",(reject(e,"no actual owner W remains"),e));money.report("budget_before_query");rs_local_query_metrics m{};++queries;const auto outcome=owner.query_and_adopt(basis,old375::request(effective,op.prefixes),m,e);call=e;old375::query_report(outcome,m,call,effective,op.prefixes,before);money.report("budget_after_query");rs_local_query_summary q{};e={};if(!owner.inspect_query(q,e))return bad("query_inspection",e);old371::summary(q,"inspect");usable=m.attempted&&m.retained&&!m.cancelled&&!m.stale&&(call.code==errc::none||call.code==errc::resource_limit);if(!state(owner,"after_query",req,e))return bad("query_state",e);}
      char file[128]{},label[128]{};++checkpoints;snprintf(label,sizeof label,"boundary-%03llu",old371::U(checkpoints));if(i+1==req.operations||!usable)snprintf(file,sizeof file,"final.local");else snprintf(file,sizeof file,"%s.local",label);
      begin("boundary_request");n("operation_index",i);n("checkpoint_ordinal",checkpoints);text("file",file);text("label",label);n("usable",usable);end();e={};if(!persistence(owner,money,nullptr,directory,file,req,false,e)||!state(owner,label,req,e)||!old375::wait(directory,label,e))return bad("saved_operation_boundary",e);if(!usable)break;
    }
    if(req.mode==2){checkpoints=1;e={};if(!persistence(owner,money,nullptr,directory,"final.local",req,false,e)||!state(owner,"boundary-001",req,e)||!old375::wait(directory,"boundary-001",e))return bad("restore_final_boundary",e);}
    if(!usable)return bad("retained_failed_prefix",call);if(!state(owner,"final",req,e)||!histories(owner,"final",false,e))return bad("final_inspection",e);rs_local_domain_metrics output{};if(!owner.finish(owned,output,e))return bad("finish_owned",e);owner.reset();begin("retirement");n("owner_reset",1);n("owned_usable",owned.usable());n("owned_nodes",owned.node_count());n("owned_leaves",owned.observations().leaf_count());n("owned_sites",owned.observations().site_count());n("owned_classes",owned.observations().class_count());n("TOTAL",output.score);n("UA",output.ua);n("extra_score_calls",0);end();if(!owned.usable()||owned.observations().leaf_count()!=33039||owned.observations().site_count()!=29903||owned.observations().class_count()!=14966)return bad("owned_output",(reject(e,"owned full output failed after owner reset"),e));
    money.report("budget");begin("phase_complete");n("protocol_version",2);n("campaign",377);n("recovery_version",3);n("new_experiment",req.mode==0);n("restore_only",req.mode==2);n("restored_continuation",req.mode==3);n("operations_executed",executed);n("prepared_sessions",sessions);n("query_calls",queries);n("checkpoint_calls",checkpoints);n("presearch_checkpoint_calls",0);n("acquisition_calls",0);n("refinement_calls",0);n("fork_calls",0);n("usable",usable);end();return usable?0:bad("retained_failed_prefix",call);
  };result=body();}
  money.report("destroyed_budget");provider("input",codec);provider("input_graph",raw);provider("input_fold",fold);provider("selection",selection);const bool zero=money.empty()&&!codec.current()&&!raw.current()&&!fold.current()&&!selection.current();begin("destroyed");n("result",result);n("providers_zero",zero);end();return result||!zero?1:0;
}
}
int main(int argc,char** argv){setvbuf(stdout,nullptr,_IONBF,0);if(argc!=12)return 2;auto* req=static_cast<science377r3::request*>(calloc(1,sizeof(science377r3::request)));if(!req)return 2;bool okay=science377r3::read_request(argv[3],*req);uint64_t caps[8]{},reserved=10*science377r3::GiB;
  const uint64_t input_caps[]{req->codec_cap,req->graph_cap,req->fold_cap,req->selection_cap};for(auto value:input_caps){if(value>48*science377r3::GiB-reserved){okay=false;break;}reserved+=value;}
  for(unsigned i=0;okay&&i<8;++i){okay=old375::number(argv[4+i],caps[i])&&caps[i]&&caps[i]<=48*science377r3::GiB-reserved;if(okay)reserved+=caps[i];}
  const int result=okay?science377r3::run(argv[1],argv[2],*req,caps):2;free(req);return result;
}
