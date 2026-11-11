// Independent original client: Root alone installs, compiles and executes.
// Only public declarations and completed ORIGINAL utilities were consulted.
#define main completed_science371_main
#include "../science371/adapter371.cpp"
#undef main
#include <ogi_phylo/rs_local_refinement.hpp>
namespace science374 {
using namespace ogi_phylo;
using science371::begin;using science371::n;using science371::end;
using science371::bad;using science371::reject;using science371::path;
constexpr uint64_t GiB=uint64_t{1}<<30,P_limit=600000000000ULL,W_limit=560000000000ULL;
constexpr uint64_t initial_W=75509975725ULL,initial_P=120248892155ULL,RNG=5232703935550177304ULL;
struct funding {
  memory_budget controller,domain,observations,context,local,scratch,primary,alternate;
  explicit funding(const uint64_t* c):controller{c[0]},domain{c[1]},observations{c[2]},context{c[3]},local{c[4]},scratch{c[5]},primary{c[6]},alternate{c[7]}{}
  rs_local_domain_budgets roles(){return {&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate};}
  load_options output(){load_options o{};o.memory=&primary;o.max_nodes=100000;o.max_edges=200000;o.max_record_bytes=GiB;return o;}
  void report(const char* phase){memory_budget* b[]{&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate};
    const char* names[]{"controller","domain","observations","context","local_owner","scratch","primary","alternate"};
    for(unsigned i=0;i<8;++i){begin(phase);printf(",\"role\":\"%s\"",names[i]);n("limit",b[i]->limit());n("current",b[i]->current());n("peak",b[i]->peak());n("scratch",b[i]->scratch_current());n("scratch_peak",b[i]->scratch_peak());n("allocations",b[i]->allocation_count());n("copy_bytes",b[i]->tracked_copy_bytes());end();}}
  bool empty(){return !controller.current()&&!domain.current()&&!observations.current()&&!context.current()&&!local.current()&&!scratch.current()&&!primary.current()&&!alternate.current();}
};
static void text(const char* key,const char* value){printf(",\"%s\":\"",key);if(value)for(const unsigned char* p=reinterpret_cast<const unsigned char*>(value);*p;++p){if(*p=='"'||*p=='\\')printf("\\%c",*p);else if(*p<32)printf("\\u%04x",unsigned(*p));else putchar(*p);}putchar('"');}
static void provider(const char* name,const memory_budget& b){begin("provider");text("role",name);n("limit",b.limit());n("current",b.current());n("peak",b.peak());n("allocations",b.allocation_count());n("copy_bytes",b.tracked_copy_bytes());end();}
static bool state(rs_local_domain& owner,const char* label,error& e){rs_local_domain_metrics m{};if(!owner.inspect(m,e))return false;
  begin("state");text("label",label);n("W_limit",m.allowances.work_limit);n("W",m.allowances.work_spent);n("P_limit",m.allowances.persistence_limit);n("P",m.allowances.persistence_spent);n("TOTAL",m.score);n("UA",m.ua);n("revision",m.revision);n("loci",m.loci);n("RNG",m.next_rng);n("moves",m.moves);n("starts",m.starts);n("adoptions",m.adoptions);n("values",m.logical_local_entries);n("retired_ports",m.retired_ports);n("retired_contexts",m.retired_contexts);n("ready",m.ready);n("retained",m.retained);end();
  return (m.ready&&m.retained&&m.allowances.work_limit==W_limit&&m.allowances.persistence_limit==P_limit&&m.allowances.work_spent>=initial_W&&m.allowances.work_spent<=W_limit&&m.allowances.persistence_spent>=initial_P&&m.allowances.persistence_spent<=P_limit&&m.loci==1&&m.next_rng==RNG)||reject(e,"existing child allowance/history changed");}
static void persistence(const char* phase,const rs_local_domain_persistence_metrics& p,uint64_t extra){
  resident_rs_local_persistence_report r{};r.persistence=p;science371::persistent(phase,r,extra);
  begin("source_policy");text("operation",phase);n("source_score_reused",p.carrier.source_score_reused);end();}
static bool checkpoint(rs_local_domain& owner,funding& money,const char* dir,const char* file,error& e){
  memory_budget writer{GiB},graph{4*GiB},fold{4*GiB},io{GiB};char target[4096]{};if(!path(target,dir,file,e))return false;
  rs_chart_persistence_limits limits{};limits.work={P_limit};limits.max_bytes=limits.max_record_bytes=GiB;
  rs_local_domain_persistence_metrics p{};const bool okay=owner.checkpoint(target,{&writer,&graph,&fold,&money.scratch},io,limits,p,e);
  persistence("checkpoint",p,0);begin("snapshot");text("file",file);n("okay",okay);end();
  provider("cp_writer",writer);provider("cp_reload_graph",graph);provider("cp_reload_fold",fold);provider("cp_io",io);
  return okay&&p.completed&&p.published&&!writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&!money.scratch.current()&&!p.carrier.source_score_reused&&p.carrier.source_score.completed&&p.carrier.reload_score.completed&&p.carrier.source_score.score==p.domain.score&&p.carrier.reload_score.score==p.domain.score&&p.carrier.source_score.ua_score==p.domain.ua&&p.carrier.reload_score.ua_score==p.domain.ua;}
static bool restore(rs_local_domain& owner,funding& money,const char* source,error& e){
  memory_budget writer{GiB},graph{4*GiB},fold{4*GiB},io{GiB};rs_local_domain_persistence_metrics p{};uint64_t extra{};
  rs_chart_persistence_limits limits{};limits.work={P_limit};limits.max_bytes=limits.max_record_bytes=GiB;
  const bool okay=owner.restore(source,money.roles(),money.output(),{&writer,&graph,&fold,&money.scratch},io,limits,extra,p,e);
  persistence("restore",p,extra);provider("restore_writer",writer);provider("restore_reload_graph",graph);provider("restore_reload_fold",fold);provider("restore_io",io);
  return okay&&p.restored&&p.completed&&extra==p.work&&!writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&!money.scratch.current()&&state(owner,"restored",e);}
static bool wait(const char* dir,const char* label,error& e){char ready[4096]{},allow[4096]{},refuse[4096]{},leaf[128]{};
  snprintf(leaf,sizeof leaf,"%s.ready",label);if(!path(ready,dir,leaf,e))return false;snprintf(leaf,sizeof leaf,"allow-%s",label);if(!path(allow,dir,leaf,e))return false;snprintf(leaf,sizeof leaf,"refuse-%s",label);if(!path(refuse,dir,leaf,e))return false;
  const int fd=open(ready,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0||close(fd))return reject(e,"exclusive native readiness failed");
  for(;;){if(!access(refuse,F_OK))return reject(e,"host refused boundary");if(!access(allow,F_OK))return true;timespec t{0,100000000};nanosleep(&t,nullptr);}}
static bool patterns(rs_local_domain& owner,error& e){rs_fold alias{};rs_local_domain_metrics m{};if(!owner.finish(alias,m,e))return false;
  const auto& o=alias.observations();begin("patterns");n("leaves",o.leaf_count());n("sites",o.site_count());printf(",\"classes\":[");
  for(uint64_t i=0;i<o.class_count();++i){const auto* c=o.class_info(i);if(i)putchar(',');printf("[%llu,%llu,%llu]",science371::U(c->representative_site),science371::U(c->weight),science371::U(c->reference));}
  printf("],\"site_classes\":[");for(uint64_t s=1;s<=o.site_count();++s){if(s>1)putchar(',');printf("%llu",science371::U(o.site_class(s)));}puts("]}");return true;}
static rs_chart_session_limits request(uint64_t work,uint64_t prefixes){rs_chart_session_limits r{};
  r.family.kernel.work={work};r.family.kernel.max_classes=14966;r.family.kernel.tile_classes=64;
  r.family.max_sources=r.family.max_options=64;r.family.max_derivations=100000;r.max_prefixes=prefixes;r.max_extra_witnesses=64;return r;}
static void query_report(rs_scaffold_outcome outcome,const rs_local_query_metrics& q,const error& e,uint64_t requested,uint64_t prefixes,const rs_local_domain_metrics& before){
  begin("query");n("outcome",uint64_t(outcome));n("error",uint64_t(e.code));text("error_message",e.message);n("requested_work",requested);n("requested_prefixes",prefixes);n("before_W",before.allowances.work_spent);n("before_P",before.allowances.persistence_spent);
#define Q(x) n(#x,uint64_t(q.x))
  Q(work);Q(copy_bytes);Q(search_work);Q(transfer_work);Q(identity_work);Q(rebase_work);Q(compile_work);Q(inventory_work);Q(verification_work);Q(control_work);Q(retired_ports);Q(retired_contexts);Q(attempted);Q(finished);Q(adopted);Q(retained);Q(published);Q(cancelled);Q(stale);
#undef Q
  n("W",q.domain.allowances.work_spent);n("P",q.domain.allowances.persistence_spent);end();
  science371::summary(q.summary,"returned");science371::score("source",q.source);science371::score("winner",q.winner);science371::score("round",q.round);science371::score("final",q.final);
  const auto& s=q.search;const auto& p=s.search;begin("search");n("session_phase",uint64_t(s.phase));n("session_work",s.work);n("prefixes_completed",s.prefixes_completed);n("active_words",s.active_words);n("active_words_available",s.active_words_available);
#define S(x) n(#x,uint64_t(p.x))
  S(status);S(outcome);S(stop);S(max_prefixes);S(max_extra_witnesses);S(work);S(setup_work);S(control_work);S(restore_work);S(bound_work);S(witness_work);S(prefix_transactions);S(dp_attempts);S(bounds_completed);S(pruned_prefixes);S(exact_leaves_completed);S(identity_skipped);S(max_prefix_depth);S(bound_tiles);S(bound_classes_completed);S(bound_node_class_cells);S(provisional_gains);S(witness_attempts);S(emission_attempts);S(emissions_completed);S(whole_score_attempts);S(whole_scores_completed);S(improvements);S(seed_emission_attempts);S(seed_emissions_completed);S(seed_score_attempts);S(seed_scores_completed);S(verification_work);S(lower_bound);S(upper_bound);S(selected_derivation);S(selected_derivation_available);S(lower_bound_available);S(returned_identity);S(witness_verified);S(completed);S(optimal);S(improved);S(cancelled);
#undef S
  n("stop_error",uint64_t(p.stop_error.code));end();begin("pruning");const auto& b=p.pruning;
#define P(x) n(#x,uint64_t(b.x))
  P(capture_work);P(lookup_work);P(capacity_bytes);P(charge_bytes);P(copy_bytes);P(baseline_classes);P(lookups);P(sufficient_prunes);P(last_classes);P(last_lower_bound);P(requested);P(baseline_ready);P(fallback);P(last_valid);P(last_exact);P(last_sufficient);
#undef P
  end();begin("compact");const auto& c=p.compact;
#define C(x) n(#x,uint64_t(c.x))
  C(fixed_roots);C(transfer_paths);C(fixed_nodes);C(unary_nodes);C(live_nodes);C(live_arcs);C(classes);C(compile_work);C(prepare_work);C(selection_work);C(evaluation_work);C(fixed_node_class_cells);C(basis_node_class_cells);C(live_node_class_cells);C(encoding_work);C(application_work);C(encodes);C(applications);C(response_reads);C(cache_payload_bytes);C(cache_capacity_bytes);C(cache_charge_bytes);C(geometry_capacity_bytes);C(preparation_scratch_peak_bytes);C(live_plane_capacity_bytes);C(copy_bytes);
  C(reuse_dependency_arcs);C(reuse_cached_operations);C(reuse_classes);C(reuse_capacity_bytes);C(reuse_charge_bytes);C(reuse_dirty_operations);C(reuse_dirty_arcs);C(reuse_reads);C(reuse_writes);C(reuse_miss_tiles);C(reuse_committed_tiles);
  C(requested);C(plan_ready);C(responses_ready);C(reuse_requested);C(reuse_ready);C(reuse_fallback);C(reuse_withdrawn);
#undef C
  end();const auto& last=s.last_prefix;begin("last_bound");n("present",last.present);n("bound_exact",last.bound_exact);n("depth",last.depth);n("first",last.first);n("words",last.words);n("lower_bound",last.lower_bound);n("first_available",last.first_available);n("words_available",last.words_available);end();
  begin("secondary");n("limit",q.secondary.limit);n("current",q.secondary.current);n("peak",q.secondary.peak);n("scratch_peak",q.secondary.scratch_peak);n("allocations",q.secondary.allocations);n("copy_bytes",q.secondary.copy_bytes);end();}
static bool number(const char* value,uint64_t& out){char* tail{};errno=0;out=strtoull(value,&tail,10);return !errno&&value[0]&&value[0]!='-'&&tail&&!*tail;}
static int run(bool querying,const char* input,const char* directory,uint64_t work,uint64_t prefixes,const uint64_t* caps){
  funding money{caps};int result{};
  {rs_local_domain owner{};rs_fold owned{};error e{};auto body=[&]()->int{
    if(!restore(owner,money,input,e))return bad("restore_existing_child",e);
    rs_local_domain_metrics before{};rs_local_query_summary prior{};
    if(!owner.inspect(before,e)||!owner.inspect_query(prior,e))return bad("inspect_input",e);science371::summary(prior,"before");
    if(querying&&(before.allowances.work_spent!=initial_W||before.revision!=5||before.logical_local_entries!=162||before.score!=59882||before.ua!=2||prior.attempts))return bad("qualified_input",(reject(e,"qualified CURRENT162 boundary changed"),e));
    if(!patterns(owner,e)||!checkpoint(owner,money,directory,"prepared.local",e)||!state(owner,"prepared",e)||!wait(directory,"prepared",e))return bad("prepared",e);
    bool called{},usable=true;error query_error{};
    if(querying){
      if(!owner.inspect(before,e))return bad("before_query",e);money.report("budget_before_query");
      rs_local_query_basis basis{};if(!owner.query_basis(basis,e))return bad("fresh_basis",e);
      rs_local_query_metrics m{};const auto outcome=owner.query_and_adopt(basis,request(work,prefixes),m,e);query_error=e;called=true;
      query_report(outcome,m,query_error,work,prefixes,before);money.report("budget_after_query");
      rs_local_query_summary inspected{};e={};if(!owner.inspect_query(inspected,e))return bad("passive_query",e);science371::summary(inspected,"inspect");
      usable=m.attempted&&m.retained&&!m.cancelled&&!m.stale&&(query_error.code==errc::none||query_error.code==errc::resource_limit);
      e={};if(!state(owner,"after_query",e))return bad("retained_after_query",e);
    }
    // Preserve an honestly failed retained resource prefix before returning.
    e={};if(!checkpoint(owner,money,directory,"final.local",e)||!state(owner,"boundary-001",e)||!wait(directory,"boundary-001",e)||!state(owner,"final",e))return bad("saved_final",e);
    rs_local_query_summary final{};rs_local_domain_metrics output{};
    if(!owner.inspect_query(final,e)||!owner.finish(owned,output,e))return bad("owned_finish",e);science371::summary(final,"final");
    owner.reset();begin("retirement");n("owner_reset",1);n("owned_usable",owned.usable());n("owned_nodes",owned.node_count());n("owned_leaves",owned.observations().leaf_count());n("owned_sites",owned.observations().site_count());n("owned_classes",owned.observations().class_count());n("TOTAL",output.score);n("UA",output.ua);n("extra_score_calls",0);end();
    if(!owned.usable()||owned.observations().leaf_count()!=33039||owned.observations().site_count()!=29903||owned.observations().class_count()!=14966)return bad("retired_output",(reject(e,"owned final did not survive retirement"),e));
    money.report("budget");begin("phase_complete");n("query_calls",called);n("restore_only",!querying);n("acquisition_calls",0);n("refinement_calls",0);n("fork_calls",0);n("usable",usable);end();return usable?0:bad("query_transaction",query_error);
  };result=body();}
  money.report("destroyed_budget");begin("destroyed");n("result",result);n("providers_zero",money.empty());end();return result||!money.empty()?1:0;
}
}
int main(int argc,char** argv){setvbuf(stdout,nullptr,_IONBF,0);
  if(argc!=14||(strcmp(argv[1],"query")&&strcmp(argv[1],"restore")))return 2;
  uint64_t work{},prefixes{},caps[8]{},reserved=75*(uint64_t{1}<<28);
  if(!science374::number(argv[4],work)||!work||work>60000000000ULL||!science374::number(argv[5],prefixes)||!prefixes||prefixes>512)return 2;
  for(unsigned i=0;i<8;++i){if(!science374::number(argv[6+i],caps[i])||!caps[i]||caps[i]>48*science374::GiB-reserved)return 2;reserved+=caps[i];}
  return science374::run(!strcmp(argv[1],"query"),argv[2],argv[3],work,prefixes,caps);
}
