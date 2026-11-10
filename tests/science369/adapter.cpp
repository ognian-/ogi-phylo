// Independent App369 science original. Root alone compiles and executes.
// Completed originals and Root's public declarations/English/wire only.
#define main closed_science367_main
#include "../science367/acquire367.cpp"
#undef main
#include <ogi_phylo/rs_local_contributors.hpp>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

// Small public observers copied from completed science368/acquire368.cpp;
// exact source identity is pinned in hostprotocol. No old workflow is called.
namespace science368 {
constexpr uint64_t cap=600000000000ULL;
static void ledger(const rs_local_domain_metrics& r,const char* operation="inspect"){
  begin("ledger");printf(",\"operation\":\"%s\"",operation);n("reported_work",r.work);
  n("W_limit",r.allowances.work_limit);n("W_spent",r.allowances.work_spent);
  n("P_limit",r.allowances.persistence_limit);n("P_spent",r.allowances.persistence_spent);
  n("committed_loci",r.loci);n("next_rng",r.next_rng);n("TOTAL",r.score);n("UA",r.ua);
  n("legacy_donors",r.legacy_donors);n("carrier_handles",r.carrier_handles);n("whole_backings",r.whole_backings);
  n("local_entries",r.logical_local_entries);n("new_contexts",r.new_contexts);n("changed_parts",r.changed_parts);
  n("outside_projections",r.outside_projections);n("retired_ports",r.retired_ports);n("retired_contexts",r.retired_contexts);
  n("ready",r.ready);n("completed",r.completed);n("retained",r.retained);n("published",r.published);n("cancelled",r.cancelled);end();
}
static void roles(const resident_rs_local_domain_report& r){
  static const char* names[]{"controller","domain","observations","context","local_owner","scratch","primary","alternate"};
  for(unsigned i=0;i<8;++i)budget(names[i],r.budgets[i]);
  begin("local_reservation");n("reserved_bytes",r.reserved_bytes);n("aggregate_limit",48*GiB);end();
}
static void persistent(const char* phase,const resident_rs_local_persistence_report& r,uint64_t extra){
  const auto& p=r.persistence;begin(phase);n("attempted",p.attempted);n("completed",p.completed);
  n("published",p.published);n("restored",p.restored);n("cancelled",p.cancelled);n("work",p.work);
  n("bytes",p.bytes);n("identity_work",p.identity_work);n("value_work",p.value_work);
  n("epoch_work",p.epoch_work);n("rebuild_work",p.rebuild_work);n("copy_bytes",p.copy_bytes);
  n("extra_P",extra);n("temporary_created",p.temporary_created);n("temporary_cleaned",p.temporary_cleaned);
  n("source_fresh",p.carrier.source_score.completed);n("source_TOTAL",p.carrier.source_score.score);
  n("source_UA",p.carrier.source_score.ua_score);n("source_work",p.carrier.source_score.work);
  n("reload_fresh",p.carrier.reload_score.completed);n("reload_work",p.carrier.reload_score.work);
  n("reload_TOTAL",p.carrier.reload_score.score);n("reload_UA",p.carrier.reload_score.ua_score);
  n("leaves",p.carrier.logical_leaves);n("sites",p.carrier.sites);n("classes",p.carrier.classes);
  n("W_spent",p.domain.allowances.work_spent);n("P_spent",p.domain.allowances.persistence_spent);end();
  static const char* names[]{"writer","reload_graph","reload_fold","query_aliases_scratch","io"};
  for(unsigned i=0;i<5;++i)budget(names[i],r.temporary[i]);roles(r.common);ledger(p.domain,"persistence");
}
static bool inspect(workspace& w,rs_local_domain_handle h,error& e){
  resident_rs_local_domain_report r{};if(!w.inspect_rs_local_domain(h,r,e))return false;
  ledger(r.domain);roles(r);return true;
}
static bool geometry(workspace& w,rs_local_domain_handle h,const char* label,bool emit_domain,error& e){
  rs_fold_handle alias{};resident_rs_local_domain_report held{};
  if(!w.finish_rs_local_domain("science_current",h,alias,held,e))return false;
  const auto* f=w.rs_fold_view(alias,e);if(!f)return false;
  begin("carrier");printf(",\"label\":\"%s\"",label);n("root",f->root());n("nodes",f->node_count());end();
  for(uint64_t id=0;id<f->node_count();++id){const auto* q=f->node(id);
    begin("carrier_node");printf(",\"label\":\"%s\"",label);n("id",id);n("leaf",q->logical_leaf);
    if(q->logical_leaf==none){if(q->partition_count!=1)return reject(e,"current carrier is not fixed");
      const auto* p=f->partition(q->partitions_begin);if(p->slot_count!=2)return reject(e,"current carrier is not binary");
      for(uint64_t side=0;side<2;++side){const auto* s=f->slot(p->slots_begin+side);
        if(s->alternative_count!=1)return reject(e,"current carrier has alternative choices");
        n(side?"right":"left",f->alternative(s->alternatives_begin));}}
    end();}
  if(emit_domain)domain(*f);return w.drop_rs_fold(alias,e);
}
static bool inventory(workspace& w,rs_local_domain_handle h,const char* phase,error& e,uint64_t minimum,uint64_t maximum=0){
  if(!maximum)maximum=minimum;
  resident_rs_local_retirement_report r{};const bool ok=w.inspect_rs_local_domain_retirement(h,kernel(cap),r,e);
  begin(phase);n("complete_scope",r.completed);n("cancelled",r.cancelled);n("committed_loci",16);
  n("current_root_topologies",r.current_root_topologies);n("all_root_topologies",r.all_root_topologies);
  n("extra_topologies",r.extra_topologies);n("root_handles",r.root_handles);n("backing_records",r.backing_records);
  n("topology_record_capacity_bytes",r.topology_record_capacity_bytes);n("provider_current_bytes",r.provider_current_bytes);
  n("work",r.work);n("reserved_bytes",r.reserved_bytes);n("copy_bytes",r.copy_bytes);end();
  const error saved=e;error observed{};const bool measured=inspect(w,h,observed);
  if(!ok){e=saved;return false;}if(!measured){e=observed;return false;}
  return (r.completed&&!r.cancelled&&r.current_root_topologies>=minimum&&r.current_root_topologies<=maximum&&
      r.all_root_topologies==r.current_root_topologies&&!r.extra_topologies)||reject(e,"physical current/external inventory mismatch");
}
static bool save(workspace& w,rs_local_domain_handle h,const char* directory,const char* file,
    const char* label,error& e){
  char output[4096]{};if(!path(output,directory,file,e))return false;
  resident_rs_local_persistence_report r{};const bool ok=w.checkpoint_rs_local_domain(h,output,chart_archive_limits(),r,e);
  persistent("local_checkpoint",r,0);
  if(!ok||!r.persistence.completed||!r.persistence.published)return false;
  if(!r.persistence.carrier.source_score.completed||!r.persistence.carrier.reload_score.completed||
      r.persistence.carrier.source_score.score!=r.persistence.domain.score||
      r.persistence.carrier.source_score.ua_score!=r.persistence.domain.ua||
      r.persistence.carrier.reload_score.score!=r.persistence.domain.score||
      r.persistence.carrier.reload_score.ua_score!=r.persistence.domain.ua)
    return reject(e,"checkpoint lacks distinct fresh source/reload gates");
  begin("archive_snapshot");printf(",\"label\":\"%s\",\"file\":\"%s\"",label,file);
  n("committed_loci",16);n("TOTAL",r.persistence.domain.score);n("UA",r.persistence.domain.ua);end();return true;
}
}

namespace science369 {
constexpr uint64_t initial_w=379410497137ULL,initial_p=243891300149ULL;
constexpr uint64_t failed_w=466060346225ULL,failed_query_work=86649849088ULL;
constexpr uint64_t final_rng=5453499955178905265ULL;

static bool state(workspace& w,rs_local_domain_handle h,
    resident_rs_local_domain_report& r,const char* label,error& e){
  if(!w.inspect_rs_local_domain(h,r,e))return false;
  begin("state");printf(",\"label\":\"%s\"",label);n("revision",r.domain.revision);
  n("TOTAL",r.domain.score);n("UA",r.domain.ua);n("W_spent",r.domain.allowances.work_spent);
  n("P_spent",r.domain.allowances.persistence_spent);n("loci",r.domain.loci);
  n("local_entries",r.domain.logical_local_entries);n("next_rng",r.domain.next_rng);end();
  science368::ledger(r.domain);science368::roles(r);return true;
}
static bool boundary(const rs_local_domain_metrics& r,error& e){
  return (r.ready&&r.retained&&r.loci==16&&r.next_rng==final_rng&&
    r.allowances.work_limit==science368::cap&&r.allowances.persistence_limit==science368::cap&&
    r.allowances.work_spent>=initial_w&&r.allowances.work_spent<=science368::cap&&
    r.allowances.persistence_spent>=initial_p&&r.allowances.persistence_spent<=science368::cap)||
    reject(e,"scientific epoch/policy/RNG boundary changed");
}
static bool await_query(const char* directory,error& e){
  char ready[4096]{},allow[4096]{},refuse[4096]{};
  if(!path(ready,directory,"imported.ready",e)||!path(allow,directory,"allow-query",e)||
      !path(refuse,directory,"refuse-query",e))return false;
  const int fd=open(ready,O_WRONLY|O_CREAT|O_EXCL,0600);
  if(fd<0)return reject(e,"exclusive query readiness failed");
  if(close(fd))return reject(e,"query readiness close failed");
  for(;;){if(access(refuse,F_OK)==0)return reject(e,"host refused retained failed v2 boundary");
    if(access(allow,F_OK)==0)return true;
    timespec tick{0,100000000};nanosleep(&tick,nullptr);}
}

static bool retire(workspace& w,rs_local_domain_handle h,error& e){
  // An ordinary owned current-carrier alias survives owner retirement. No new
  // uncharged native score is performed: the matching checkpoint already paid
  // P for distinct fresh source and reload DP.
  rs_fold_handle alias{};resident_rs_local_domain_report finished{};
  if(!w.finish_rs_local_domain("retained_current",h,alias,finished,e))return false;
  const auto* before=w.rs_fold_view(alias,e);if(!before)return false;
  const auto nodes=before->node_count(),leaves=before->observations().leaf_count();
  if(!w.drop_rs_local_domain(h,e))return false;
  resident_rs_local_domain_report obsolete{};error stale{};
  const bool accepted=w.inspect_rs_local_domain(h,obsolete,stale);
  const auto* retained=w.rs_fold_view(alias,e);
  begin("owner_retirement");n("owner_dropped",1);n("old_handle_accepted",accepted);
  n("old_handle_error",uint64_t(stale.code));n("alias_ready",retained!=nullptr);
  n("alias_nodes",retained?retained->node_count():0);n("alias_leaves",retained?retained->observations().leaf_count():0);
  n("extra_native_score",0);end();
  if(accepted||stale.code==errc::none||!retained||retained->node_count()!=nodes||
      retained->observations().leaf_count()!=leaves||leaves!=33039)
    return reject(e,"retired owner guard or independently owned carrier alias failed");
  return w.drop_rs_fold(alias,e);
}

static rs_chart_session_limits request(uint64_t work,uint64_t prefixes,uint64_t witnesses){
  rs_chart_session_limits r{};r.family.kernel=kernel(work);r.family.max_sources=64;
  r.family.max_options=64;r.family.max_derivations=100000;
  r.max_prefixes=prefixes;r.max_extra_witnesses=witnesses;return r;
}
static void cells(const rs_local_query_summary& s,uint64_t (&out)[27]){
  const auto& r=s.last;const uint64_t values[]{s.attempts,s.finished,s.failures,s.adoptions,s.work,
    r.ordinal,r.input_revision,r.result_revision,r.loci,r.before_work,r.after_work,r.work,
    r.before_total,r.before_ua,r.after_total,r.after_ua,r.candidate_total,r.candidate_ua,r.rank,
    uint64_t(r.outcome),uint64_t(r.stop),r.verified,r.rank_available,r.search_completed,r.optimal,r.adopted,r.cancelled};
  memcpy(out,values,sizeof values);
}
static void summary(const rs_local_query_summary& s,const char* label){
  uint64_t v[27]{};cells(s,v);begin("query_summary");printf(",\"label\":\"%s\",\"cells\":[",label);
  for(unsigned i=0;i<27;++i){if(i)putchar(',');printf("%llu",U(v[i]));}puts("]}");
}
static bool guarded(workspace& w,rs_local_domain_handle h,rs_chart_session_limits limits,error& e){
  resident_rs_local_domain_report before{},after{};rs_local_query_summary a{},b{};
  if(!w.inspect_rs_local_domain(h,before,e)||!w.inspect_rs_local_query(h,a,e))return false;
  if(before.domain.revision==none)return reject(e,"revision exhausted");
  resident_rs_local_query_report refused{};error expected{};
  const auto outcome=w.query_rs_local_domain(h,before.domain.revision+1,limits,refused,expected);
  if(!w.inspect_rs_local_domain(h,after,e)||!w.inspect_rs_local_query(h,b,e))return false;
  uint64_t av[27]{},bv[27]{};cells(a,av);cells(b,bv);
  begin("revision_guard");n("expected_revision",before.domain.revision+1);n("current_revision",before.domain.revision);
  n("outcome",uint64_t(outcome));n("error",uint64_t(expected.code));n("attempted",refused.query.attempted);
  n("work",refused.query.work);n("before_W",before.domain.allowances.work_spent);n("after_W",after.domain.allowances.work_spent);
  n("before_P",before.domain.allowances.persistence_spent);n("after_P",after.domain.allowances.persistence_spent);end();
  return (outcome==rs_scaffold_outcome::unavailable&&expected.code!=errc::none&&!refused.query.attempted&&
      !refused.query.work&&!memcmp(av,bv,sizeof av)&&
      before.domain.allowances.work_spent==after.domain.allowances.work_spent&&
      before.domain.allowances.persistence_spent==after.domain.allowances.persistence_spent)||
      reject(e,"wrong revision admitted query or changed owner diagnostics/budgets");
}
static void score(const char* label,const rs_score_metrics& r){
  begin("query_score");printf(",\"label\":\"%s\"",label);n("completed",r.completed);
  n("work",r.work);n("TOTAL",r.score);n("UA",r.ua_score);end();
}
static void query_report(rs_scaffold_outcome outcome,const resident_rs_local_query_report& report,const error& e){
  const auto& r=report.query;begin("owner_query");n("outcome",uint64_t(outcome));n("error",uint64_t(e.code));
#define Q(x) n(#x,uint64_t(r.x))
  Q(work);Q(copy_bytes);Q(search_work);Q(transfer_work);Q(identity_work);Q(rebase_work);Q(compile_work);
  Q(inventory_work);Q(verification_work);Q(control_work);Q(retired_ports);Q(retired_contexts);
  Q(attempted);Q(finished);Q(adopted);Q(retained);Q(published);Q(cancelled);Q(stale);
#undef Q
  n("W_spent",r.domain.allowances.work_spent);n("P_spent",r.domain.allowances.persistence_spent);
  n("revision",r.domain.revision);n("local_entries",r.domain.logical_local_entries);end();
  summary(r.summary,"query_result");score("source",r.source);score("winner",r.winner);
  score("round",r.round);score("final",r.final);
  begin("query_secondary");const auto& b=r.secondary;n("limit",b.limit);n("current",b.current);n("peak",b.peak);
  n("scratch_peak",b.scratch_peak);n("allocations",b.allocations);n("copy_bytes",b.copy_bytes);end();
  const auto& s=r.search;begin("query_session");n("session_phase",uint64_t(s.phase));n("version",s.version);
  n("work",s.work);n("admission_work",s.admission_work);n("advances",s.advances);n("prefixes_completed",s.prefixes_completed);
  n("next_port",s.next_port);n("next_local_selector",s.next_local_selector);n("next_rank",s.next_rank);
  n("active_words",s.active_words);n("retained_budget",s.retained_budget);n("next_rank_available",s.next_rank_available);
  n("active_words_available",s.active_words_available);end();
  begin("query_search");const auto& p=s.search;
#define S(x) n(#x,uint64_t(p.x))
  S(status);S(outcome);S(stop);S(max_prefixes);S(max_extra_witnesses);S(work);S(setup_work);S(control_work);S(restore_work);
  S(bound_work);S(witness_work);S(prefix_transactions);S(dp_attempts);S(bounds_completed);S(pruned_prefixes);
  S(exact_leaves_completed);S(identity_skipped);S(max_prefix_depth);S(bound_tiles);S(bound_classes_completed);
  S(bound_node_class_cells);S(provisional_gains);S(witness_attempts);S(emission_attempts);S(emissions_completed);
  S(whole_score_attempts);S(whole_scores_completed);S(improvements);S(seed_emission_attempts);S(seed_emissions_completed);
  S(seed_score_attempts);S(seed_scores_completed);S(verification_work);S(lower_bound);S(upper_bound);S(selected_derivation);
  S(materialized_nodes);S(materialized_clade_members);S(topology_copy_bytes);S(source_copy_bytes);S(extra_copy_bytes);
  S(prefix_trace_rows);S(trace_copy_bytes);S(trace_capacity_bytes);S(trace_charge_bytes);S(selected_derivation_available);
  S(lower_bound_available);S(returned_identity);S(witness_verified);S(completed);S(optimal);S(improved);S(cancelled);
#undef S
  n("stop_error",uint64_t(p.stop_error.code));end();science368::roles(report.common);
}
static int run(bool do_query,const char* checkpoint,const char* directory,
    uint64_t work,uint64_t prefixes,uint64_t witnesses,uint64_t extra){
  memory_budget main{2*GiB};int result{};
  {workspace w{main,options(science368::cap,true)};error e{};auto body=[&]()->int{
    rs_local_domain_handle local{};resident_rs_local_persistence_report restored{};
    const bool ok=w.restore_rs_local_domain("local",checkpoint,chart_archive_limits(),extra,local,restored,e);
    science368::persistent("restore_attempt",restored,extra);
    if(!ok||!restored.persistence.restored||!boundary(restored.persistence.domain,e))return bad("fresh_restore",e);
    resident_rs_local_domain_report initial{};rs_local_query_summary initial_query{};
    if(!state(w,local,initial,"restored",e)||!w.inspect_rs_local_query(local,initial_query,e))return bad("inspect_restored",e);
    summary(initial_query,"restored");
    if(do_query){
      uint64_t actual[27]{};cells(initial_query,actual);
      const uint64_t failed[27]{1,0,1,0,failed_query_work,1,46,46,16,initial_w,failed_w,
        failed_query_work,59883,2,59883,2,0,0,0,0,5,0,0,0,0,0,0};
      if(initial.domain.score!=59883||initial.domain.ua!=2||initial.domain.logical_local_entries!=577||
          initial.domain.revision!=46||initial.domain.allowances.work_spent!=failed_w||
          memcmp(actual,failed,sizeof actual))
        return bad("retained_failed_input",(reject(e,"missing actual prior failed query/debit"),e));
    }
    const auto limits=request(work,prefixes,witnesses);
    if(!guarded(w,local,limits,e))return bad("revision_guard",e);
    if(do_query){
      if(!science368::inventory(w,local,"inventory_imported",e,1)||
          !science368::geometry(w,local,"imported",true,e)||
          !science368::save(w,local,directory,"imported.local","imported",e)||
          !await_query(directory,e))return bad("import_before_query",e);
      resident_rs_local_domain_report before{};if(!state(w,local,before,"before_query",e))return bad("before_query",e);
      resident_rs_local_query_report r{};const auto outcome=w.query_rs_local_domain(local,before.domain.revision,limits,r,e);
      const error call_error=e;query_report(outcome,r,call_error);
      resident_rs_local_domain_report after{};error observe{};
      if(!state(w,local,after,"after_query",observe))return bad("after_query",observe);
      if(outcome==rs_scaffold_outcome::unavailable||!r.query.attempted||!r.query.finished||
          !r.query.retained||r.query.cancelled||r.query.stale||!boundary(after.domain,e))return bad("query_terminal",call_error);
      if(!science368::inventory(w,local,"inventory_final",e,1,r.query.adopted?2:1)||
          !science368::geometry(w,local,"final",false,e))return bad("query_retirement_inventory",e);
    }else{
      if(!science368::inventory(w,local,"inventory_final",e,1)||
          !science368::geometry(w,local,"final",true,e))return bad("fresh_restore_inventory",e);
    }
    if(!science368::save(w,local,directory,"final.local","final",e))return bad("final_checkpoint",e);
    rs_local_query_summary final_query{};if(!w.inspect_rs_local_query(local,final_query,e))return bad("final_summary",e);
    summary(final_query,"final");if(!retire(w,local,e))return bad("owner_and_alias_retirement",e);return 0;
  };result=body();}
  owned_budget("main",main);begin("destroyed");n("result",result);n("current_bytes",main.current());end();
  return result||main.current()?1:0;
}
}
int main(int argc,char** argv){
  setvbuf(stdout,nullptr,_IONBF,0);
  if(argc==8&&(!strcmp(argv[1],"query")||!strcmp(argv[1],"restore")||!strcmp(argv[1],"validate"))){
    uint64_t work{},prefixes{},witnesses{},extra{};
    if(!number(argv[4],work)||!number(argv[5],prefixes)||!number(argv[6],witnesses)||!number(argv[7],extra)||
        !work||work>science368::cap||extra>science368::cap)return 2;
    return science369::run(!strcmp(argv[1],"query"),argv[2],argv[3],work,prefixes,witnesses,extra);
  }
  fputs("usage: science369_adapter validate|query|restore SAME_CP OUTDIR WORK PREFIXES WITNESSES EXTRA_P\n",stderr);return 2;
}
