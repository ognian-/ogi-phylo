// Independent scientific client. Root alone installs, compiles and executes.
// Reuse the completed formatter translation unit; its main is renamed.
// Science372's own main is unguarded across an inner #undef, so its small
// public persistence/client utilities are copied below instead of included.
#define main completed_science371_main
#include "../science371/adapter371.cpp"
#undef main
#include <ogi_phylo/rs_local_refinement.hpp>
namespace science372 {
using science371::begin;using science371::n;using science371::end;
using science371::bad;using science371::reject;using science371::path;
constexpr uint64_t GiB=uint64_t{1}<<30,MiB=uint64_t{1}<<20,ceiling=600000000000ULL,none=~uint64_t{};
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
static void provider(const char* name,const memory_budget& b){begin("provider");printf(",\"role\":\"%s\"",name);n("limit",b.limit());n("current",b.current());n("peak",b.peak());n("allocations",b.allocation_count());n("copy_bytes",b.tracked_copy_bytes());end();}
static bool state(rs_local_domain& owner,const char* label,error& e){rs_local_domain_metrics m{};if(!owner.inspect(m,e))return false;
  begin("state");text("label",label);n("W_limit",m.allowances.work_limit);n("W",m.allowances.work_spent);n("P_limit",m.allowances.persistence_limit);n("P",m.allowances.persistence_spent);n("TOTAL",m.score);n("UA",m.ua);n("revision",m.revision);n("loci",m.loci);n("RNG",m.next_rng);n("moves",m.moves);n("starts",m.starts);n("adoptions",m.adoptions);n("values",m.logical_local_entries);n("new_contexts",m.new_contexts);n("changed_parts",m.changed_parts);n("ready",m.ready);n("retained",m.retained);end();return m.ready&&m.retained;}
static bool current_patterns(rs_local_domain& owner,error& e){rs_fold alias{};rs_local_domain_metrics m{};if(!owner.finish(alias,m,e))return false;
  const auto& o=alias.observations();begin("patterns");n("leaves",o.leaf_count());n("sites",o.site_count());printf(",\"classes\":[");
  for(uint64_t i=0;i<o.class_count();++i){const auto* c=o.class_info(i);if(i)putchar(',');printf("[%llu,%llu,%llu]",science371::U(c->representative_site),science371::U(c->weight),science371::U(c->reference));}
  printf("],\"site_classes\":[");for(uint64_t s=1;s<=o.site_count();++s){if(s>1)putchar(',');printf("%llu",science371::U(o.site_class(s)));}puts("]}");return true;}
static bool checkpoint(rs_local_domain& owner,funding& money,const char* dir,const char* file,error& e){
  memory_budget writer{GiB},graph{4*GiB},fold{4*GiB},io{GiB};char target[4096]{};if(!path(target,dir,file,e))return false;
  rs_chart_persistence_limits limits{};limits.work={ceiling};limits.max_bytes=limits.max_record_bytes=GiB;
  rs_local_domain_persistence_metrics p{};const bool okay=owner.checkpoint(target,{&writer,&graph,&fold,&money.scratch},io,limits,p,e);
  resident_rs_local_persistence_report bridge{};bridge.persistence=p;science371::persistent("checkpoint",bridge,0);
  begin("snapshot");text("file",file);n("okay",okay);end();provider("cp_writer",writer);provider("cp_reload_graph",graph);provider("cp_reload_fold",fold);provider("cp_io",io);
  return okay&&p.completed&&p.published&&!writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&!money.scratch.current()&&!p.carrier.source_score_reused&&p.carrier.source_score.completed&&p.carrier.reload_score.completed&&p.carrier.source_score.score==p.domain.score&&p.carrier.reload_score.score==p.domain.score&&p.carrier.source_score.ua_score==p.domain.ua&&p.carrier.reload_score.ua_score==p.domain.ua;}
static bool restore(rs_local_domain& owner,funding& money,const char* source,error& e){
  memory_budget writer{GiB},graph{4*GiB},fold{4*GiB},io{GiB};rs_local_domain_persistence_metrics p{};uint64_t extra{};
  rs_chart_persistence_limits limits{};limits.work={ceiling};limits.max_bytes=limits.max_record_bytes=GiB;
  const bool okay=owner.restore(source,money.roles(),money.output(),{&writer,&graph,&fold,&money.scratch},io,limits,extra,p,e);
  resident_rs_local_persistence_report bridge{};bridge.persistence=p;science371::persistent("restore",bridge,extra);
  provider("restore_writer",writer);provider("restore_reload_graph",graph);provider("restore_reload_fold",fold);provider("restore_io",io);
  return okay&&p.restored&&p.completed&&extra==p.work&&!writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&!money.scratch.current()&&state(owner,"restored",e);}
static bool wait(const char* dir,const char* label,error& e){char ready[4096]{},allow[4096]{},refuse[4096]{},leaf[128]{};
  snprintf(leaf,sizeof leaf,"%s.ready",label);if(!path(ready,dir,leaf,e))return false;snprintf(leaf,sizeof leaf,"allow-%s",label);if(!path(allow,dir,leaf,e))return false;snprintf(leaf,sizeof leaf,"refuse-%s",label);if(!path(refuse,dir,leaf,e))return false;
  const int fd=open(ready,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0||close(fd))return reject(e,"exclusive native readiness failed");
  for(;;){if(!access(refuse,F_OK))return reject(e,"host refused boundary");if(!access(allow,F_OK))return true;timespec t{0,100000000};nanosleep(&t,nullptr);}}
static bool number(const char* value,uint64_t& out){char* tail{};errno=0;out=strtoull(value,&tail,10);return !errno&&value[0]&&value[0]!='-'&&tail&&!*tail;}
}
namespace science373 {
using namespace ogi_phylo;
using science372::begin;using science372::n;using science372::end;
using science372::bad;using science372::reject;
constexpr uint64_t parent_W=54875951213ULL,parent_P=67666195449ULL;
constexpr uint64_t added_W=500000000000ULL,child_limit=560000000000ULL;
constexpr uint64_t P_limit=600000000000ULL,trials_limit=12672320;

static void summary(const rs_local_refinement_summary& s,const char* origin){
  begin("refinement_summary");science372::text("origin",origin);
#define S(x) n(#x,uint64_t(s.x))
  S(attempts);S(finished);S(failures);S(adoptions);S(work);S(nni_attempted);S(nni_completed);
  S(spr_attempted);S(spr_completed);S(candidates_scored);S(accepted_steps);S(new_contexts);S(retired_ports);S(retired_contexts);
#undef S
  end();const auto& r=s.last;begin("refinement_last");science372::text("origin",origin);
#define R(x) n(#x,uint64_t(r.x))
  R(ordinal);R(input_revision);R(result_revision);R(part);R(before_work);R(after_work);R(work);
  R(before_total);R(before_ua);R(seed_total);R(seed_ua);R(endpoint_total);R(endpoint_ua);R(after_total);R(after_ua);
  R(nni_attempted);R(nni_completed);R(spr_attempted);R(spr_completed);R(candidates_scored);R(accepted_nni);R(accepted_spr);R(selected_endpoints);
  R(new_contexts);R(retired_ports);R(retired_contexts);R(stop);R(outcome);R(error_code);R(seed_kind);R(seed_identity);
  R(finished);R(adopted);R(cancelled);R(nni_plateau);R(spr_plateau);R(seed_ready);R(prefix_ready);R(prefix_completed);
  R(member_count);R(choice_count);R(endpoint_choice_count);R(seed_key_words);R(endpoint_key_words);
#undef R
  end();
}
static bool target(rs_local_domain& owner,uint64_t& found,error& e){
  rs_local_locus_metrics old{};if(!owner.inspect_locus(0,old,e))return false;
  if(old.member_count!=209)return reject(e,"qualified parent locus0 member extent changed");
  const auto* language=owner.language_view(e);if(!language)return false;
  rs_conditional_chart_metrics m{};if(!language->inspect(m,e))return false;
  uint64_t matches{};found=science372::none;
  for(uint64_t p=0;p<m.owner.ports;++p){rs_conditional_port_metrics r{};
    if(!language->inspect_port(p,r,e))return false;if(r.leaves!=old.member_count)continue;
    bool same=true;for(uint64_t j=0;j<old.member_count;++j){uint64_t a{},b{};
      if(!owner.inspect_locus_member(0,j,a,e)||!language->inspect_member(p,j,b,e))return false;
      if(a!=b)same=false;}
    if(same){found=p;++matches;}
  }
  if(matches!=1)return reject(e,"current PLAN lacks one exact historical member-set match");
  begin("target");n("current_part",found);n("historical_locus",0);printf(",\"members\":[");
  for(uint64_t j=0;j<old.member_count;++j){uint64_t rank{};if(!owner.inspect_locus_member(0,j,rank,e))return false;
    if(j)putchar(',');printf("%llu",science371::U(rank));}printf("]");end();return true;
}
static bool fork(rs_local_domain& owner,science372::funding& money,const char* input,uint64_t actual,error& e){
  memory_budget writer{science372::GiB},graph{4*science372::GiB},fold{4*science372::GiB},io{science372::GiB};
  rs_chart_persistence_limits limits{};limits.work={P_limit};limits.max_bytes=limits.max_record_bytes=science372::GiB;
  uint64_t extra_P{};rs_local_fork_metrics m{};
  const bool okay=owner.fork_checkpoint(input,{added_W,actual,0},money.roles(),money.output(),
    {&writer,&graph,&fold,&money.scratch},io,limits,extra_P,m,e);
  rs_local_domain_metrics after{};const bool inspected=okay&&m.published&&owner.inspect(after,e);
  resident_rs_local_persistence_report bridge{};bridge.persistence=m.persistence;science371::persistent("fork_import",bridge,extra_P);
  const auto& r=m.lineage;begin("fork_lineage");n("okay",okay);n("published",m.published);n("extra_P",extra_P);
#define L(x) n(#x,uint64_t(r.x))
  L(parent_archive_bytes);L(parent_archive_checksum64);L(parent_work_limit);L(parent_work_spent);
  L(parent_persistence_limit);L(parent_persistence_spent);L(parent_revision);L(parent_rng);L(parent_loci);L(parent_entries);
  L(extra_parent_work);L(added_work);L(import_work);L(parent_actual_trials);
#undef L
  n("inherited_actual_trials",m.inherited_actual_trials);n("inspected",inspected);
  n("W",after.allowances.work_spent);n("P",after.allowances.persistence_spent);end();
  science372::provider("fork_writer",writer);science372::provider("fork_reload_graph",graph);
  science372::provider("fork_reload_fold",fold);science372::provider("fork_io",io);
  if(!inspected)return false;
  return r.parent_work_limit==60000000000ULL&&r.parent_work_spent==parent_W&&r.parent_persistence_limit==P_limit&&
    r.parent_persistence_spent==parent_P&&r.parent_entries==161&&r.parent_loci==1&&r.parent_revision==4&&
    r.extra_parent_work==0&&r.added_work==added_W&&r.parent_actual_trials==actual&&m.inherited_actual_trials==actual&&
    r.import_work==extra_P&&r.import_work>=18&&r.import_work<=P_limit-parent_P&&
    after.allowances.work_limit==child_limit&&after.allowances.work_spent==parent_W&&
    after.allowances.persistence_limit==P_limit&&after.allowances.persistence_spent==parent_P+r.import_work&&
    !writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&!money.scratch.current();
}
static bool eligible(const rs_local_refinement_summary& s,uint64_t revision){const auto& r=s.last;
  return s.attempts&&r.result_revision==revision&&r.finished&&r.seed_ready&&r.prefix_ready&&r.endpoint_choice_count&&
    !r.cancelled&&r.outcome==rs_local_refinement_outcome::retained_incomplete&&r.stop!=rs_local_refinement_stop::no_eligible;
}
static int run(const char* mode,const char* input,const char* directory,uint64_t requested,uint64_t inherited,const uint64_t* caps){
  science372::funding money{caps};int result{};
  {rs_local_domain owner{};error e{};auto body=[&]()->int{
    const bool first=!strcmp(mode,"fork"),last=!strcmp(mode,"last");
    if(!(first?fork(owner,money,input,inherited,e):science372::restore(owner,money,input,e)))return bad("admit_child",e);
    rs_local_domain_metrics before{};rs_local_refinement_summary prior{};
    if(!owner.inspect(before,e)||!owner.inspect_refinement(prior,e))return bad("inspect_child",e);
    if(before.allowances.work_limit!=child_limit||before.allowances.work_spent>child_limit||before.allowances.persistence_limit!=P_limit||before.loci!=1||
       before.next_rng!=5232703935550177304ULL||inherited>trials_limit||prior.candidates_scored>trials_limit-inherited)
      return bad("child_lineage",(reject(e,"child limits/history/trial binding changed"),e));
    summary(prior,"before");
    if(!science372::current_patterns(owner,e)||!science372::checkpoint(owner,money,directory,"prepared.local",e)||
       !science372::state(owner,"prepared",e)||!science372::wait(directory,"prepared",e))return bad("prepared",e);
    if(!owner.inspect(before,e))return bad("before_refine",e);
    bool called{},finished{},adopted{};uint64_t part=science372::none;
    const uint64_t remaining=child_limit-before.allowances.work_spent;
    const uint64_t trial_remaining=trials_limit-inherited-prior.candidates_scored;
    const bool permit=strcmp(mode,"restore")&&remaining&&trial_remaining&&(!last||eligible(prior,before.revision));
    if(permit){
      if(!target(owner,part,e))return bad("target",e);
      rs_local_query_basis basis{};if(!owner.query_basis(basis,e))return bad("fresh_basis",e);
      rs_local_refinement_limits limits{};limits.kernel.work={requested<remaining?requested:remaining};
      limits.kernel.max_classes=1000000;limits.kernel.tile_classes=64;
      limits.max_neighborhoods=64;limits.max_spr_escapes=3;limits.max_trials=trial_remaining;limits.retain=2;
      rs_local_refinement_seed seed{};if(last)seed.kind=rs_local_refinement_seed_kind::last;
      rs_local_refinement_metrics m{};e={};
      const auto outcome=owner.refine_part(basis,last?science372::none:part,seed,limits,m,e);const auto saved=e;
      called=true;finished=m.finished;adopted=m.adopted;begin("refinement");
      n("outcome",uint64_t(outcome));n("error",uint64_t(saved.code));science372::text("error_message",saved.message);
      n("requested_work",requested);n("call_work_limit",limits.kernel.work.max_work);n("max_trials",limits.max_trials);
      n("max_neighborhoods",limits.max_neighborhoods);n("max_spr_escapes",limits.max_spr_escapes);n("seed_kind",uint64_t(seed.kind));
#define M(x) n(#x,uint64_t(m.x))
      M(work);M(copy_bytes);M(preparation_work);M(search_work);M(staging_work);M(verification_work);M(control_work);
      M(node_class_cells);M(edge_class_cells);M(active_classes);M(invariant_classes);M(tiles);
      M(attempted);M(finished);M(adopted);M(retained);M(published);M(cancelled);M(stale);
#undef M
      n("before_W",before.allowances.work_spent);n("before_P",before.allowances.persistence_spent);
      n("W",m.domain.allowances.work_spent);n("P",m.domain.allowances.persistence_spent);end();summary(m.summary,"returned");
      science371::score("source",m.source);science371::score("winner",m.winner);
      science371::score("round",m.round);science371::score("final",m.final);
      rs_local_refinement_summary inspected{};if(!owner.inspect_refinement(inspected,e))return bad("passive_refinement",e);summary(inspected,"inspect");
      if(!m.retained||m.cancelled||m.stale||(saved.code!=errc::none&&saved.code!=errc::resource_limit))return bad("unusable_refinement",saved);
    }else{begin("refinement_skipped");n("requested_restore",!strcmp(mode,"restore"));n("LAST_eligible",eligible(prior,before.revision));
      n("remaining_work",remaining);n("remaining_trials",trial_remaining);end();}
    if(!science372::checkpoint(owner,money,directory,"final.local",e)||!science372::state(owner,"boundary-001",e)||
       !science372::wait(directory,"boundary-001",e)||!science372::state(owner,"final",e))return bad("saved_final",e);
    rs_local_refinement_summary final{};if(!owner.inspect_refinement(final,e))return bad("final_refinement",e);summary(final,"final");
    money.report("budget");begin("phase_complete");n("refinement_calls",called);n("finished",finished);n("adopted",adopted);
    n("acquisition_calls",0);n("query_calls",0);n("fork",first);n("restore_only",!strcmp(mode,"restore"));end();owner.reset();return 0;
  };result=body();}
  money.report("destroyed_budget");begin("destroyed");n("result",result);n("providers_zero",money.empty());end();return result||!money.empty()?1:0;
}
}
int main(int argc,char** argv){
  setvbuf(stdout,nullptr,_IONBF,0);if(argc!=14||(strcmp(argv[1],"fork")&&strcmp(argv[1],"last")&&strcmp(argv[1],"restore")))return 2;
  uint64_t work{},trials{},caps[8]{},reserved=75*(uint64_t{1}<<28);
  if(!science372::number(argv[4],work)||!work||work>60000000000ULL||!science372::number(argv[5],trials)||trials>science373::trials_limit)return 2;
  for(unsigned i=0;i<8;++i){if(!science372::number(argv[6+i],caps[i])||!caps[i]||caps[i]>48*science372::GiB-reserved)return 2;reserved+=caps[i];}
  return science373::run(argv[1],argv[2],argv[3],work,trials,caps);
}
