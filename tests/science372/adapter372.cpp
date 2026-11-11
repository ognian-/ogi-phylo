// Independent Science372 experiment client; Root alone compiles/executes.
// Reuse completed public event formatters, never its main/query workflow.
#define main closed_science371_main
#include "../science371/adapter371.cpp"
#undef main
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/graph.hpp>
namespace science372 {
using science371::begin;using science371::n;using science371::end;
using science371::bad;using science371::reject;using science371::path;
constexpr uint64_t GiB=uint64_t{1}<<30,MiB=uint64_t{1}<<20,ceiling=600000000000ULL,none=~uint64_t{};
struct funding {
  memory_budget controller,domain,observations,context,local,scratch,primary,alternate;
  explicit funding(const uint64_t* c):controller{c[0]},domain{c[1]},observations{c[2]},context{c[3]},local{c[4]},scratch{c[5]},primary{c[6]},alternate{c[7]}{}
  rs_local_domain_budgets roles(){return {&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate};}
  load_options output(){load_options o{};o.memory=&primary;o.max_nodes=100000;o.max_edges=200000;o.max_record_bytes=GiB;return o;}
  void report(const char* phase){
    memory_budget* b[]{&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate};
    const char* names[]{"controller","domain","observations","context","local_owner","scratch","primary","alternate"};
    for(unsigned i=0;i<8;++i){begin(phase);printf(",\"role\":\"%s\"",names[i]);n("limit",b[i]->limit());n("current",b[i]->current());n("peak",b[i]->peak());n("scratch",b[i]->scratch_current());n("scratch_peak",b[i]->scratch_peak());n("allocations",b[i]->allocation_count());n("copy_bytes",b[i]->tracked_copy_bytes());end();}
  }
  bool empty(){return !controller.current()&&!domain.current()&&!observations.current()&&!context.current()&&!local.current()&&!scratch.current()&&!primary.current()&&!alternate.current();}
};
struct geometry_node {uint64_t left{none},right{none},preorder{},count{};};
static bool add(uint64_t& spent,uint64_t value,uint64_t limit,error& e){if(value>limit-spent)return fail(e,errc::resource_limit,spent,"explicit admission allowance exhausted");spent+=value;return true;}
static bool absorb(uint64_t& spent,uint64_t value,uint64_t limit,error& e){if(value>none-spent)return fail(e,errc::overflow,spent,"actual admission cost overflow; reported inner work retained");spent+=value;return spent<=limit||fail(e,errc::resource_limit,spent,"actual admission cost exceeded limit");}
static void text(const char* key,const char* value){printf(",\"%s\":\"",key);if(value)for(const unsigned char* p=reinterpret_cast<const unsigned char*>(value);*p;++p){if(*p=='"'||*p=='\\')printf("\\%c",*p);else if(*p<32)printf("\\u%04x",unsigned(*p));else putchar(*p);}putchar('"');}
static void provider(const char* name,const memory_budget& b){begin("provider");printf(",\"role\":\"%s\"",name);n("limit",b.limit());n("current",b.current());n("peak",b.peak());n("allocations",b.allocation_count());n("copy_bytes",b.tracked_copy_bytes());end();}
// Literal process-local diagnostics; availability flags travel with every count.
// This record neither creates a durable locus nor adds any W/P debit.
static void attempt_record(const rs_local_attempt_metrics& a,const char* origin,const char* label,uint64_t call=0){
  begin("attempt");text("origin",origin);text("label",label);n("call",call);n("attempt_phase",uint64_t(a.phase));
#define A(x) n(#x,uint64_t(a.x))
  A(search_outcome);A(search_stop);A(source_error);A(search_error);A(failure_code);
  A(locus_ordinal);A(input_revision);A(work_before_spent);A(work_after_spent);
  A(source_work);A(context_work);A(preparation_work);A(search_work);
  A(member_count);A(local_nodes);A(classes);A(active_classes);A(invariant_classes);
  A(starts_attempted);A(starts_finished);A(start_duplicates);A(sweeps_attempted);A(sweeps_completed);A(moves_scored);
  A(local_endpoints);A(selected_endpoints);
  A(present);A(phase_completed);A(selected);A(context_entered);A(context_complete);
  A(preparation_entered);A(preparation_complete);A(profile_complete);
  A(search_entered);A(search_returned);A(search_retained);A(committed);A(cancelled);
#undef A
  end();
}
static bool state(rs_local_domain& owner,const char* label,error& e){
  rs_local_domain_metrics m{};if(!owner.inspect(m,e))return false;
  begin("state");printf(",\"label\":\"%s\"",label);n("W_limit",m.allowances.work_limit);n("W",m.allowances.work_spent);n("P_limit",m.allowances.persistence_limit);n("P",m.allowances.persistence_spent);n("TOTAL",m.score);n("UA",m.ua);n("revision",m.revision);n("loci",m.loci);n("RNG",m.next_rng);n("moves",m.moves);n("starts",m.starts);n("adoptions",m.adoptions);n("values",m.logical_local_entries);n("new_contexts",m.new_contexts);n("changed_parts",m.changed_parts);n("ready",m.ready);n("retained",m.retained);end();attempt_record(m.attempt,"inspect",label);return m.ready&&m.retained;
}
static bool policy(rs_local_domain& owner,error& e){
  rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};if(!owner.inspect_policy(p,g,e))return false;
  begin("policy");
#define F(k,v) n(k,uint64_t(v))
  F("max_loci",p.max_loci);F("domain",p.domain);F("storage",p.endpoint_storage);F("experiment",p.experiment);
  F("min_leaves",p.whole.min_leaves);F("max_leaves",p.whole.max_leaves);F("retain",p.whole.retain_per_locus);
  F("starts",p.search.starts);F("sweeps",p.search.max_sweeps);F("perturbations",p.search.perturbations);F("keys",p.search.max_keys);F("donors",p.search.max_donors);
  F("nodes",p.search.local.max_nodes);F("raw_moves",p.search.local.max_moves);F("trials",p.search.local.max_trials);F("workers",p.search.local.workers);F("factor",p.search.local.factor_invariant_patterns);F("batch",p.search.local.cut_batch);
  F("kernel_work",p.search.local.kernel.work.max_work);F("classes",p.search.local.kernel.max_classes);F("tile",p.search.local.kernel.tile_classes);
  F("geometry_nodes",g.local_nodes);F("geometry_raw",g.raw_moves);F("geometry_per_locus_trials",g.per_locus_trials);F("geometry_cumulative_trials",g.cumulative_trials);F("geometry_history",g.maximum_history_members);
#undef F
  end();return true;
}
static void input_cost(const char* operation,bool okay,uint64_t p,uint64_t inner){begin("input_phase");printf(",\"operation\":\"%s\"",operation);n("okay",okay);n("entered_P",1);n("inner_work",inner);n("P",p);end();}
static void input_enter(const char* operation,uint64_t p){begin("input_enter");text("operation",operation);n("charged_P",1);n("P",p);end();}
static bool input_cancel(const char* directory,error& e){char marker[4096]{};if(!path(marker,directory,"cancel-input",e))return false;if(access(marker,F_OK))return true;begin("input_cancelled");n("additional_P",0);end();return fail(e,errc::resource_limit,0,"Root requested input admission cancellation");}
static bool members(const rs_fold& f,uint64_t id,uint64_t& work,uint64_t cap,error& e){
  auto cursor=f.begin_clade(id);printf("[");uint64_t rank{},count{};
  for(;;){if(!add(work,1,cap,e))return false;if(!f.next_clade(cursor,rank))break;if(count++)putchar(',');printf("%llu",science371::U(rank));}printf("]");return true;
}
static bool select(const rs_fold& f,memory_budget& memory,uint64_t& work,uint64_t cap,
    buffer<rs_conditional_port_spec>& plan,buffer<uint64_t>& protection,uint64_t& primary,error& e){
  const auto size=f.node_count();const auto leaves=f.observations().leaf_count();if(!size||size>100000||!leaves||leaves>33039)return reject(e,"source node/leaf cap");
  buffer<geometry_node> nodes{memory};buffer<uint64_t> stack{memory};buffer<uint8_t> active{memory};
  if(!nodes.resize(size,e)||!stack.reserve(size,e)||!active.resize(leaves,e))return false;
  for(uint64_t i=0;i<size;++i){if(!add(work,1,cap,e))return false;const auto* x=f.node(i);if(!x)return reject(e,"source node absent");nodes[i].count=x->clade.count;
    if(x->logical_leaf==none){if(x->partition_count!=1)return reject(e,"nonfixed source");if(!add(work,1,cap,e))return false;const auto* part=f.partition(x->partitions_begin);if(!part||part->slot_count!=2)return reject(e,"nonbinary source");
      for(unsigned side=0;side<2;++side){if(!add(work,2,cap,e))return false;const auto* slot=f.slot(part->slots_begin+side);if(!slot||slot->alternative_count!=1)return reject(e,"source alternatives");const auto child=f.alternative(slot->alternatives_begin);if(child>=size)return reject(e,"source child out of range");(side?nodes[i].right:nodes[i].left)=child;}}
  }
  auto push=[&](uint64_t id){if(!add(work,1,cap,e))return false;return stack.push(id,e);};
  uint64_t preorder{};if(!push(f.root()))return false;
  while(stack.size()){const auto id=stack[stack.size()-1];stack.pop();if(!add(work,1,cap,e))return false;nodes[id].preorder=preorder++;if(nodes[id].left!=none){if(!push(nodes[id].right)||!push(nodes[id].left))return false;}}
  if(preorder!=size)return reject(e,"source traversal is not a fixed tree");
  const auto& root=nodes[f.root()];if(root.left==none)return reject(e,"source root leaf");primary=nodes[root.left].count>=nodes[root.right].count?root.left:root.right;
  if(primary==f.root()||nodes[primary].count>=leaves||nodes[primary].count<101)return reject(e,"PRIMARY not proper moderate domain");
  if(!protection.push(primary,e)||!push(primary))return false;
  begin("geometry");n("root",f.root());n("source_nodes",size);n("primary",primary);n("primary_preorder",nodes[primary].preorder);n("primary_leaves",nodes[primary].count);printf(",\"primary_members\":");if(!members(f,primary,work,cap,e))return false;end();
  while(stack.size()){const auto id=stack[stack.size()-1];stack.pop();if(!add(work,1,cap,e))return false;const auto count=nodes[id].count;
    if(count<101)continue;
    if(count>300){if(nodes[id].left==none)return reject(e,"large leaf");if(!push(nodes[id].right)||!push(nodes[id].left))return false;continue;}
    if(!plan.push({id,rs_conditional_port_role::mandatory},e))return false;
    if(id!=primary&&!protection.push(id,e))return false;
    begin("plan_port");n("ordinal",plan.size()-1);n("cut",id);n("preorder",nodes[id].preorder);n("leaves",count);n("mandatory",1);printf(",\"members\":");if(!members(f,id,work,cap,e))return false;end();
    auto cursor=f.begin_clade(id);uint64_t rank{};for(;;){if(!add(work,1,cap,e))return false;if(!f.next_clade(cursor,rank))break;if(rank>=leaves||active[rank])return reject(e,"PLAN not disjoint");active[rank]=1;}
  }
  if(!plan.size())return reject(e,"no moderate PLAN clades");
  begin("frozen");n("plan_count",plan.size());n("protection_count",protection.size());printf(",\"members\":[");bool comma{};
  for(uint64_t i=0;i<leaves;++i){if(!add(work,1,cap,e))return false;if(!active[i]){if(comma)putchar(',');printf("%llu",science371::U(i));comma=true;}}printf("]");end();
  return true;
}
static void patterns(const rs_fold& f){const auto& o=f.observations();begin("patterns");n("leaves",o.leaf_count());n("sites",o.site_count());printf(",\"classes\":[");for(uint64_t i=0;i<o.class_count();++i){const auto* c=o.class_info(i);if(i)putchar(',');printf("[%llu,%llu,%llu]",science371::U(c->representative_site),science371::U(c->weight),science371::U(c->reference));}printf("],\"site_classes\":[");for(uint64_t s=1;s<=o.site_count();++s){if(s>1)putchar(',');printf("%llu",science371::U(o.site_class(s)));}puts("]}");}
static bool current_patterns(rs_local_domain& owner,error& e){rs_fold alias{};rs_local_domain_metrics m{};if(!owner.finish(alias,m,e))return false;patterns(alias);return true;}
static bool checkpoint(rs_local_domain& owner,funding& money,const char* dir,const char* file,error& e){
  memory_budget writer{GiB},graph{4*GiB},fold{4*GiB},io{GiB};char target[4096]{};if(!path(target,dir,file,e))return false;
  rs_chart_persistence_limits limits{};limits.work={ceiling};limits.max_bytes=limits.max_record_bytes=GiB;
  rs_local_domain_persistence_metrics p{};const bool okay=owner.checkpoint(target,{&writer,&graph,&fold,&money.scratch},io,limits,p,e);
  resident_rs_local_persistence_report bridge{};bridge.persistence=p;science371::persistent("checkpoint",bridge,0);
  begin("persistence_components");text("operation","checkpoint");n("identity_work",p.identity_work);n("value_work",p.value_work);n("epoch_work",p.epoch_work);n("rebuild_work",p.rebuild_work);n("copy_bytes",p.copy_bytes);n("source_reused",p.carrier.source_score_reused);end();
  begin("snapshot");printf(",\"file\":\"%s\"",file);n("okay",okay);end();
  provider("cp_writer",writer);provider("cp_reload_graph",graph);provider("cp_reload_fold",fold);provider("cp_io",io);
  return okay&&p.completed&&p.published&&!writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&!money.scratch.current()&&!p.carrier.source_score_reused&&p.carrier.source_score.completed&&p.carrier.reload_score.completed&&p.carrier.source_score.score==p.domain.score&&p.carrier.reload_score.score==p.domain.score&&p.carrier.source_score.ua_score==p.domain.ua&&p.carrier.reload_score.ua_score==p.domain.ua;
}
static bool wait(const char* dir,const char* label,error& e){char ready[4096]{},allow[4096]{},refuse[4096]{},leaf[128]{};
  snprintf(leaf,sizeof leaf,"%s.ready",label);if(!path(ready,dir,leaf,e))return false;snprintf(leaf,sizeof leaf,"allow-%s",label);if(!path(allow,dir,leaf,e))return false;snprintf(leaf,sizeof leaf,"refuse-%s",label);if(!path(refuse,dir,leaf,e))return false;
  const int fd=open(ready,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0||close(fd))return reject(e,"exclusive native readiness failed");
  for(;;){if(!access(refuse,F_OK))return reject(e,"host refused boundary");if(!access(allow,F_OK))return true;timespec t{0,100000000};nanosleep(&t,nullptr);}
}
static bool locus(rs_local_domain& owner,uint64_t index,error& e){rs_local_locus_metrics r{};if(!owner.inspect_locus(index,r,e))return false;const auto& s=r.search;
  begin("locus");n("ordinal",index+1);n("initial_rng",r.initial_rng);n("next_rng",r.next_rng);n("member_count",r.member_count);n("selected_count",r.selection.part_leaves);n("eligible",r.selection.eligible_loci);n("selected_ordinal",r.selection.selected_ordinal);n("cut",r.selection.selected_cut);n("whole_locus",r.selection.whole_locus);n("committed",r.committed);n("adopted",r.adopted);n("outside_changed",r.outside_changed);n("no_change",r.no_change);n("detail_available",r.detail_available);n("moves",r.moves);n("starts",r.starts);n("new_contexts",r.new_contexts);n("changed_parts",r.changed_parts);n("TOTAL",r.score);n("UA",r.ua);n("local_error",uint64_t(s.stop_error.code));text("local_error_message",s.stop_error.message);
#define X(x) n(#x,uint64_t(s.x))
  X(starts_attempted);X(starts_finished);X(start_duplicates);X(endpoint_duplicates);X(sweeps_attempted);X(sweeps_completed);X(strict_steps);X(moves_scored);X(local_endpoints);X(selected_endpoints);X(endpoint_materializations);X(endpoint_verifications);X(keys);X(visited_duplicates);X(donors);X(work);X(seed_work);X(start_work);X(sweep_work);X(key_work);X(publication_work);X(tiles);X(copy_bytes);X(completed);X(cancelled);X(stop);
#undef X
  n("pattern_classes",s.patterns.classes);n("active_classes",s.patterns.active_classes);n("invariant_classes",s.patterns.invariant_classes);n("constant_total",s.patterns.constant_total);n("patterns_prepared",s.patterns.prepared);n("patterns_enabled",s.patterns.enabled);
  n("raw_moves",s.protection.initial_raw_moves);n("eligible_moves",s.protection.initial_eligible_moves);n("current_raw_moves",s.protection.current_raw_moves);n("current_eligible_moves",s.protection.current_eligible_moves);n("excluded_pairs",s.protection.excluded_pairs);n("protection_complete",s.protection.counts_complete);
  n("batch_requested",s.batch.requested);n("batch_max_cuts",s.batch.max_cuts_used);n("batch_started",s.batch.batches_started);n("batch_completed",s.batch.batches_completed);n("target_class_leases",s.batch.target_rows);n("freezes",s.batch.freezes);n("cut_replays",s.batch.cut_replays);
  n("workers_requested",s.execution.workers_requested);n("workers_used",s.execution.workers_used);n("submitted",s.execution.submitted);n("joined",s.execution.joined);n("drained",s.execution.drained);
  printf(",\"members\":[");for(uint64_t j=0;j<r.member_count;++j){uint64_t rank{};if(!owner.inspect_locus_member(index,j,rank,e))return false;if(j)putchar(',');printf("%llu",science371::U(rank));}printf("]");end();
  for(uint64_t i=0;i<s.starts_attempted&&i<16;++i){const auto& x=s.start[i];begin("start");n("locus",index+1);n("ordinal",x.ordinal);n("duplicate_of",x.duplicate_of);n("initial_rng",x.initial_rng_state);n("attempted_rng",x.attempted_rng_state);n("next_rng",x.next_rng_state);n("rng_draws",x.rng_draws);n("perturbations",x.perturbations);n("sweeps",x.sweeps);n("moves",x.moves_scored);n("strict_steps",x.strict_steps);n("attempted",x.attempted);n("completed",x.completed);n("start_duplicate",x.start_duplicate);n("endpoint_duplicate",x.endpoint_duplicate);n("verified",x.verified);n("objective_status",uint64_t(x.objective_status));n("contextual_total",x.contextual_total);n("TOTAL",x.score);n("UA",x.ua_score);n("donor",x.donor);n("selected_donor",x.selected_donor);n("stop",uint64_t(x.stop));end();}
  for(uint64_t part=0;part<r.changed_parts;++part){uint64_t count{};if(!owner.changed_member_count(index,part,count,e))return false;begin("changed_part");n("locus",index+1);n("part",part);printf(",\"members\":[");for(uint64_t j=0;j<count;++j){uint64_t rank{};if(!owner.inspect_changed_member(index,part,j,rank,e))return false;if(j)putchar(',');printf("%llu",science371::U(rank));}printf("]");end();}return true;
}
static bool initialize(rs_local_domain& owner,funding& money,const char* source,const char* directory,uint64_t W,uint64_t P,uint64_t seed,uint64_t clade_limit,
    memory_budget& codec,memory_budget& graph_memory,memory_budget& fold_memory,memory_budget& selection,error& e){
  uint64_t spentP{},spentW{};bool okay{};
  struct record {uint64_t& W;uint64_t& P;~record(){putchar('\n');begin("input_cost_final");n("geometry_W",W);n("input_P",P);end();}} final_cost{spentW,spentP};
  {input_source input{};graph raw{};rs_fold carrier{};rs_fold_metrics preparation{};rs_score_metrics scored{};
    if(!add(spentP,1,P,e))return false;input_enter("open",spentP);okay=input.open(source,{},codec,e);input_cost("open",okay,spentP,0);if(!okay||!input_cancel(directory,e))return false;
    load_options load{};load.memory=&graph_memory;load.max_nodes=100000;load.max_edges=200000;load.max_record_bytes=GiB;load.max_native_clade_work=clade_limit;
    if(!add(spentP,1,P,e))return false;input_enter("load_native",spentP);okay=load_native(input.view(),load,raw,e);input_cost("load_native",okay,spentP,0);
    begin("input_metrics");n("source_bytes",input.metrics().source_bytes);n("decoded_bytes",input.metrics().decoded_bytes);n("mapped_bytes",input.metrics().mapped_bytes);n("native_clade_work",raw.metrics.native_clade_repair_work);n("native_clade_limit",clade_limit);end();if(!okay||!input_cancel(directory,e))return false;
    if(!add(spentP,1,P,e))return false;input_enter("finalize_graph",spentP);okay=finalize_graph(raw,load,e);input_cost("finalize_graph",okay,spentP,0);
    begin("native_clade");n("work",raw.metrics.native_clade_repair_work);n("limit",clade_limit);n("groups",raw.metrics.native_clade_groups_repaired);n("edges",raw.metrics.native_clade_edges_reassigned);n("finalized",okay);end();if(!okay||!input_cancel(directory,e))return false;
    load_options prepared=load;prepared.memory=&fold_memory;
    if(!add(spentP,1,P,e))return false;input_enter("initialize_checkpoint",spentP);okay=carrier.initialize_checkpoint(raw,prepared,rs_normalization::explicit_binary,{P-spentP},preparation,e);
    const bool preparation_fits=absorb(spentP,preparation.work,P,e);input_cost("initialize_checkpoint",okay,spentP,preparation.work);if(!preparation_fits||!okay||!input_cancel(directory,e))return false;
    if(!add(spentP,1,P,e))return false;input_enter("fresh_score",spentP);okay=carrier.score({P-spentP},scored,e,&money.scratch);
    const bool score_fits=absorb(spentP,scored.work,P,e);input_cost("fresh_score",okay,spentP,scored.work);if(!score_fits||!okay||!scored.completed||!input_cancel(directory,e))return false;
    if(scored.score!=59883||scored.ua_score!=2||carrier.observations().leaf_count()!=33039||carrier.observations().site_count()!=29903||carrier.observations().class_count()!=14966)return reject(e,"qualified PB initial objective/dimensions changed");
    buffer<rs_conditional_port_spec> plan{selection};buffer<uint64_t> protected_cuts{selection};uint64_t primary{};
    if(!select(carrier,selection,spentW,W,plan,protected_cuts,primary,e))return false;
    rs_context_limits kernel{};kernel.work={W};kernel.max_classes=1000000;kernel.tile_classes=64;rs_locus_trajectory_limits limits{};
    if(!rs_moderate_locus_policy(16,kernel,limits,e))return false;
    begin("admission");n("initial_W",spentW);n("initial_P",spentP);n("W_limit",W);n("P_limit",P);n("seed",seed);n("old_checkpoint_imported",0);n("old_language_union",0);n("plan_count",plan.size());n("protection_count",protected_cuts.size());end();
    rs_local_domain_metrics m{};okay=owner.initialize_experiment(carrier,plan.data(),plan.size(),{101,300},primary,protected_cuts.data(),protected_cuts.size(),seed,limits,{W,spentW,P,spentP},money.roles(),money.output(),m,e);
    begin("initialize");n("okay",okay);n("reported_work",m.work);n("copy_bytes",m.copy_bytes);n("W",m.allowances.work_spent);n("P",m.allowances.persistence_spent);end();if(!okay)return false;
  }
  // Wrappers and temporary selection arrays are gone. The source provider may
  // still fund legitimately pinned immutable observations until owner reset.
  begin("source_wrappers_retired");n("file",1);n("graph",1);n("carrier",1);n("selection_and_PLAN",1);n("physical_backing_drain_claim",0);end();
  provider("input",codec);provider("input_graph",graph_memory);provider("input_fold",fold_memory);provider("geometry",selection);
  return !codec.current()&&!graph_memory.current()&&!selection.current()&&state(owner,"initialized",e)&&policy(owner,e);
}
static bool restore(rs_local_domain& owner,funding& money,const char* source,error& e){
  memory_budget writer{GiB},graph{4*GiB},fold{4*GiB},io{GiB};rs_local_domain_persistence_metrics p{};uint64_t extra{};
  rs_chart_persistence_limits limits{};limits.work={ceiling};limits.max_bytes=limits.max_record_bytes=GiB;
  const bool okay=owner.restore(source,money.roles(),money.output(),{&writer,&graph,&fold,&money.scratch},io,limits,extra,p,e);
  resident_rs_local_persistence_report bridge{};bridge.persistence=p;science371::persistent("restore",bridge,extra);
  begin("persistence_components");text("operation","restore");n("identity_work",p.identity_work);n("value_work",p.value_work);n("epoch_work",p.epoch_work);n("rebuild_work",p.rebuild_work);n("copy_bytes",p.copy_bytes);end();
  provider("restore_writer",writer);provider("restore_reload_graph",graph);provider("restore_reload_fold",fold);provider("restore_io",io);
  return okay&&p.restored&&p.completed&&extra==p.work&&!writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&!money.scratch.current()&&state(owner,"restored",e)&&policy(owner,e);
}
static int run(const char* mode,const char* input,const char* directory,uint64_t W,uint64_t P,uint64_t seed,uint64_t count,uint64_t clade,const uint64_t* caps){
  funding money{caps};memory_budget codec{512*MiB},raw{4*GiB},fold{4*GiB},geometry{256*MiB};int result{};
  {rs_local_domain owner{};error e{};auto body=[&]()->int{
    const bool starting=!strcmp(mode,"start");if(!(starting?initialize(owner,money,input,directory,W,P,seed,clade,codec,raw,fold,geometry,e):restore(owner,money,input,e)))return bad("admit_owner",e);
    rs_local_domain_metrics before{};if(!owner.inspect(before,e)||before.allowances.work_limit!=W||before.allowances.persistence_limit!=P)return bad("owner_limits",(reject(e,"grant and native retained allowance differ"),e));
    if(!current_patterns(owner,e)||!checkpoint(owner,money,directory,count?"prepared.local":"final.local",e)||!state(owner,"prepared",e)||!wait(directory,"prepared",e))return bad("pre_acquisition",e);
    bool stopped{};
    for(uint64_t attempt=0;attempt<count;++attempt){
      if(!owner.inspect(before,e))return bad("before_advance",e);rs_local_domain_metrics m{};e={};const auto outcome=owner.advance(1,m,e);const auto saved_error=e;
      attempt_record(m.attempt,"advance_return","advance",attempt+1);
      begin("advance");n("call",attempt+1);n("outcome",uint64_t(outcome));n("error",uint64_t(e.code));text("error_message",e.message);n("stop",uint64_t(m.stop));n("stop_error",uint64_t(m.stop_error.code));text("stop_error_message",m.stop_error.message);n("reported_work",m.work);n("copy_bytes",m.copy_bytes);n("before_W",before.allowances.work_spent);n("before_P",before.allowances.persistence_spent);n("before_loci",before.loci);n("W",m.allowances.work_spent);n("P",m.allowances.persistence_spent);n("loci",m.loci);n("retained",m.retained);n("cancelled",m.cancelled);end();
      rs_local_domain_metrics after{};if(!owner.inspect(after,e))return bad("post_advance_state",e);
      attempt_record(after.attempt,"inspect","after_advance",attempt+1);
      if(after.loci<before.loci||after.loci-before.loci>1)return bad("locus_boundary",(reject(e,"one-call locus count invalid"),e));
      if(after.loci>before.loci&&!locus(owner,after.loci-1,e))return bad("locus_details",e);
      else if(after.loci==before.loci){begin("uncommitted_attempt");n("loci",after.loci);n("start_detail_available",0);n("attempt_diagnostic_available",after.attempt.present);n("partial_diagnostic_only",1);end();}
      const bool terminal=m.stop==rs_locus_trajectory_stop::no_eligible||m.stop==rs_locus_trajectory_stop::trial_limit||m.stop==rs_locus_trajectory_stop::donor_limit||m.stop==rs_locus_trajectory_stop::source_limit||m.stop==rs_locus_trajectory_stop::work_limit||m.stop==rs_locus_trajectory_stop::cancelled||m.stop==rs_locus_trajectory_stop::invalid||m.stop==rs_locus_trajectory_stop::final_verification;
      stopped=terminal||after.loci>=16||after.moves>=12672320||outcome==rs_local_spr_outcome::unavailable||after.loci==before.loci||m.cancelled||m.stop_error.code!=errc::none;
      char file[128]{},label[64]{};if(stopped||attempt+1==count)snprintf(file,sizeof file,"final.local");else snprintf(file,sizeof file,"boundary-%03llu.local",science371::U(attempt+1));snprintf(label,sizeof label,"boundary-%03llu",science371::U(attempt+1));
      if(!checkpoint(owner,money,directory,file,e)||!state(owner,label,e)||!wait(directory,label,e))return bad("saved_boundary",e);
      if(stopped){begin("bounded_stop");n("outcome",uint64_t(outcome));n("error",uint64_t(saved_error.code));n("committed_loci",after.loci);n("additional_acquisition_allowed",0);end();break;}
    }
    if(!state(owner,"final",e))return bad("final_state",e);money.report("budget");
    begin("phase_complete");n("bounded_stop",stopped);n("requested_loci",count);n("query_calls",0);n("old_history_credit",0);end();owner.reset();return 0;
  };result=body();}
  money.report("destroyed_budget");provider("input",codec);provider("input_graph",raw);provider("input_fold",fold);provider("geometry",geometry);
  begin("destroyed");n("result",result);n("providers_zero",money.empty()&&!codec.current()&&!raw.current()&&!fold.current()&&!geometry.current());end();return result||!money.empty()||codec.current()||raw.current()||fold.current()||geometry.current()?1:0;
}
static bool number(const char* text,uint64_t& value){char* tail{};errno=0;value=strtoull(text,&tail,10);return !errno&&text[0]&&text[0]!='-'&&tail&&!*tail;}
}
int main(int argc,char** argv){
  setvbuf(stdout,nullptr,_IONBF,0);if(argc!=17||(strcmp(argv[1],"start")&&strcmp(argv[1],"continue")&&strcmp(argv[1],"restore")))return 2;
  uint64_t W{},P{},seed{},count{},clade{},caps[8]{},reserved=75*(uint64_t{1}<<28);
  if(!science372::number(argv[4],W)||!science372::number(argv[5],P)||!science372::number(argv[6],seed)||!science372::number(argv[7],count)||!science372::number(argv[8],clade)||!W||W>science372::ceiling||!P||P>science372::ceiling||!clade||clade>science372::ceiling||count>16||(!strcmp(argv[1],"restore")&&count))return 2;
  for(unsigned i=0;i<8;++i){if(!science372::number(argv[9+i],caps[i])||!caps[i]||caps[i]>48*science372::GiB-reserved)return 2;reserved+=caps[i];}
  return science372::run(argv[1],argv[2],argv[3],W,P,seed,count,clade,caps);
}
