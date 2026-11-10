// Independent App371 scientific client. Root alone compiles/runs.
// Public declarations and completed independent observers only; no producer
// body/private header/diff/review/ELF was inspected by this author.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_local_contributors.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
namespace science371 {
using U=unsigned long long;
constexpr uint64_t GiB=uint64_t{1}<<30,MiB=uint64_t{1}<<20,cap=600000000000ULL;
constexpr uint64_t input_w=537160245623ULL,input_p=360740404053ULL,rng=5453499955178905265ULL;
static void begin(const char* p){printf("{\"phase\":\"%s\"",p);}
static void n(const char* k,uint64_t v){printf(",\"%s\":%llu",k,U(v));}
static void end(){puts("}");}
static bool reject(error& e,const char* s){return fail(e,errc::invalid_graph,0,s);}
static int bad(const char* p,const error& e){fprintf(stderr,"phase=%s code=%u offset=%llu message=%s\n",p,unsigned(e.code),U(e.offset),e.message);return 1;}
static bool path(char (&out)[4096],const char* dir,const char* leaf,error& e){
  const int k=snprintf(out,sizeof out,"%s/%s",dir,leaf);return (k>=0&&size_t(k)<sizeof out)||reject(e,"path too long");
}
static workspace_options options(){ // unchanged completed scientific mapping
  workspace_options o{};o.workers=4;o.aggregate_bytes=48*GiB;o.controller_bytes=GiB;o.score_bytes=GiB;
  o.output_bytes=o.seed_bytes=o.merge_bytes=512*MiB;o.working_bytes=4*GiB;
  o.max_search_nodes=100000;o.max_search_leaves=40000;o.tile_sites=64;
  o.max_active_sites=1000000;o.max_node_site_work=cap;return o;
}
static rs_chart_persistence_limits persistence_limits(){
  rs_chart_persistence_limits r{};r.work={cap};r.max_bytes=r.max_record_bytes=GiB;return r;
}
static rs_chart_session_limits request(uint64_t work){
  rs_chart_session_limits r{};r.family.kernel.work={work};r.family.kernel.max_classes=1000000;
  r.family.kernel.tile_classes=64;r.family.max_sources=r.family.max_options=64;
  r.family.max_derivations=100000;r.max_prefixes=100000;r.max_extra_witnesses=64;return r;
}
static void roles(const resident_rs_local_domain_report& r){
  static const char* names[]{"controller","domain","observations","context","local_owner","scratch","primary","alternate"};
  for(unsigned i=0;i<8;++i){const auto& b=r.budgets[i];begin("budget");printf(",\"role\":\"%s\"",names[i]);
    n("limit",b.limit_bytes);n("current",b.current_bytes);n("peak",b.peak_bytes);
    n("scratch_peak",b.scratch_peak_bytes);n("allocations",b.allocations);n("copy_bytes",b.tracked_copy_bytes);end();}
  begin("reservation");n("bytes",r.reserved_bytes);n("limit",48*GiB);end();
}
static void summary(const rs_local_query_summary& s,const char* label){
  const auto& r=s.last;const uint64_t cells[]{s.attempts,s.finished,s.failures,s.adoptions,s.work,r.ordinal,
    r.input_revision,r.result_revision,r.loci,r.before_work,r.after_work,r.work,r.before_total,r.before_ua,
    r.after_total,r.after_ua,r.candidate_total,r.candidate_ua,r.rank,uint64_t(r.outcome),uint64_t(r.stop),
    r.verified,r.rank_available,r.search_completed,r.optimal,r.adopted,r.cancelled};
  begin("summary");printf(",\"label\":\"%s\",\"cells\":[",label);
  for(unsigned i=0;i<27;++i){if(i)putchar(',');printf("%llu",U(cells[i]));}puts("]}");
}
static bool state(workspace& w,rs_local_domain_handle h,const char* label,resident_rs_local_domain_report& r,error& e){
  if(!w.inspect_rs_local_domain(h,r,e))return false;const auto& d=r.domain;
  begin("state");printf(",\"label\":\"%s\"",label);n("revision",d.revision);n("TOTAL",d.score);n("UA",d.ua);
  n("W_limit",d.allowances.work_limit);n("W",d.allowances.work_spent);n("P_limit",d.allowances.persistence_limit);
  n("P",d.allowances.persistence_spent);n("loci",d.loci);n("RNG",d.next_rng);n("values",d.logical_local_entries);
  n("ready",d.ready);n("retained",d.retained);end();roles(r);
  return (d.ready&&d.retained&&d.loci==16&&d.next_rng==rng&&d.allowances.work_limit==cap&&
      d.allowances.persistence_limit==cap&&d.allowances.work_spent>=input_w&&d.allowances.work_spent<=cap&&
      d.allowances.persistence_spent>=input_p&&d.allowances.persistence_spent<=cap)||reject(e,"continuing epoch changed");
}
static void persistent(const char* phase,const resident_rs_local_persistence_report& report,uint64_t extra){
  const auto& p=report.persistence;begin(phase);n("work",p.work);n("extra_P",extra);n("bytes",p.bytes);
  n("completed",p.completed);n("published",p.published);n("restored",p.restored);n("cancelled",p.cancelled);
  n("temporary_created",p.temporary_created);n("temporary_cleaned",p.temporary_cleaned);n("copy_bytes",p.copy_bytes);
  n("W",p.domain.allowances.work_spent);n("P",p.domain.allowances.persistence_spent);
  n("source_fresh",p.carrier.source_score.completed);n("source_work",p.carrier.source_score.work);
  n("source_TOTAL",p.carrier.source_score.score);n("source_UA",p.carrier.source_score.ua_score);
  n("reload_fresh",p.carrier.reload_score.completed);n("reload_work",p.carrier.reload_score.work);
  n("reload_TOTAL",p.carrier.reload_score.score);n("reload_UA",p.carrier.reload_score.ua_score);
  n("leaves",p.carrier.logical_leaves);n("sites",p.carrier.sites);n("classes",p.carrier.classes);end();
}
static bool checkpoint(workspace& w,rs_local_domain_handle h,const char* dir,const char* file,error& e){
  char name[4096]{};if(!path(name,dir,file,e))return false;
  resident_rs_local_persistence_report r{};const bool ok=w.checkpoint_rs_local_domain(h,name,persistence_limits(),r,e);
  persistent("checkpoint",r,0);const auto& p=r.persistence;
  if(!ok||!p.completed||!p.published)return false;
  return (p.carrier.source_score.completed&&p.carrier.reload_score.completed&&
      p.carrier.source_score.score==p.domain.score&&p.carrier.source_score.ua_score==p.domain.ua&&
      p.carrier.reload_score.score==p.domain.score&&p.carrier.reload_score.ua_score==p.domain.ua)||
      reject(e,"native checkpoint lacks distinct fresh source/reload DP");
}
static bool patterns(workspace& w,rs_local_domain_handle h,error& e){
  rs_fold_handle alias{};resident_rs_local_domain_report r{};
  if(!w.finish_rs_local_domain("pattern_observer",h,alias,r,e))return false;
  const auto* f=w.rs_fold_view(alias,e);if(!f)return false;const auto& o=f->observations();
  begin("patterns");n("leaves",o.leaf_count());n("sites",o.site_count());printf(",\"classes\":[");
  for(uint64_t i=0;i<o.class_count();++i){const auto* c=o.class_info(i);if(i)putchar(',');
    printf("[%llu,%llu,%llu]",U(c->representative_site),U(c->weight),U(c->reference));}
  printf("],\"site_classes\":[");for(uint64_t i=1;i<=o.site_count();++i){if(i>1)putchar(',');printf("%llu",U(o.site_class(i)));}
  puts("]}");return w.drop_rs_fold(alias,e);
}
static bool await_host(const char* directory,error& e){
  char ready[4096]{},allow[4096]{},refuse[4096]{};
  if(!path(ready,directory,"restored.ready",e)||!path(allow,directory,"allow-query",e)||!path(refuse,directory,"refuse-query",e))return false;
  const int fd=open(ready,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0)return reject(e,"exclusive readiness failed");
  if(close(fd))return reject(e,"readiness close failed");
  for(;;){if(access(refuse,F_OK)==0)return reject(e,"host refused restored state");
    if(access(allow,F_OK)==0)return true;timespec tick{0,100000000};nanosleep(&tick,nullptr);}
}
static void score(const char* label,const rs_score_metrics& r){begin("score");printf(",\"label\":\"%s\"",label);
  n("completed",r.completed);n("work",r.work);n("TOTAL",r.score);n("UA",r.ua_score);end();}
static void query_report(rs_scaffold_outcome outcome,const resident_rs_local_query_report& r,const error& e){
  const auto& q=r.query;begin("query");n("outcome",uint64_t(outcome));n("error",uint64_t(e.code));
#define Q(x) n(#x,uint64_t(q.x))
  Q(work);Q(copy_bytes);Q(search_work);Q(transfer_work);Q(identity_work);Q(rebase_work);Q(compile_work);
  Q(inventory_work);Q(verification_work);Q(control_work);Q(retired_ports);Q(retired_contexts);
  Q(attempted);Q(finished);Q(adopted);Q(retained);Q(published);Q(cancelled);Q(stale);
#undef Q
  end();summary(q.summary,"query");score("source",q.source);score("winner",q.winner);score("round",q.round);score("final",q.final);
  const auto& s=q.search;const auto& p=s.search;begin("search");n("session_phase",uint64_t(s.phase));
  n("session_work",s.work);n("prefixes_completed",s.prefixes_completed);n("active_words",s.active_words);n("active_words_available",s.active_words_available);
#define S(x) n(#x,uint64_t(p.x))
  S(status);S(outcome);S(stop);S(work);S(setup_work);S(control_work);S(restore_work);S(bound_work);S(witness_work);
  S(prefix_transactions);S(dp_attempts);S(bounds_completed);S(pruned_prefixes);S(exact_leaves_completed);S(identity_skipped);
  S(bound_tiles);S(bound_classes_completed);S(bound_node_class_cells);S(provisional_gains);S(witness_attempts);
  S(emission_attempts);S(emissions_completed);S(whole_score_attempts);S(whole_scores_completed);S(improvements);
  S(seed_emission_attempts);S(seed_emissions_completed);S(seed_score_attempts);S(seed_scores_completed);
  S(verification_work);S(lower_bound);S(upper_bound);S(selected_derivation);S(selected_derivation_available);
  S(lower_bound_available);S(returned_identity);S(witness_verified);S(completed);S(optimal);S(improved);S(cancelled);
#undef S
  n("stop_error",uint64_t(p.stop_error.code));end();
  begin("pruning");const auto& b=p.pruning;
#define P(x) n(#x,uint64_t(b.x))
  P(capture_work);P(lookup_work);P(capacity_bytes);P(charge_bytes);P(copy_bytes);P(baseline_classes);P(lookups);
  P(sufficient_prunes);P(last_classes);P(last_lower_bound);P(requested);P(baseline_ready);P(fallback);
  P(last_valid);P(last_exact);P(last_sufficient);
#undef P
  end();begin("compact");const auto& c=p.compact;
#define C(x) n(#x,uint64_t(c.x))
  C(fixed_roots);C(transfer_paths);C(fixed_nodes);C(unary_nodes);C(live_nodes);C(live_arcs);C(classes);
  C(compile_work);C(prepare_work);C(selection_work);C(evaluation_work);
  C(fixed_node_class_cells);C(basis_node_class_cells);C(live_node_class_cells);
  C(encoding_work);C(application_work);C(encodes);C(applications);C(response_reads);
  C(cache_payload_bytes);C(cache_capacity_bytes);C(cache_charge_bytes);C(geometry_capacity_bytes);
  C(preparation_scratch_peak_bytes);C(live_plane_capacity_bytes);C(copy_bytes);
  C(requested);C(plan_ready);C(responses_ready);
#undef C
  end();const auto& last=s.last_prefix;begin("last_bound");n("present",last.present);n("bound_exact",last.bound_exact);
  n("depth",last.depth);n("first",last.first);n("words",last.words);n("lower_bound",last.lower_bound);
  n("first_available",last.first_available);n("words_available",last.words_available);end();
  begin("secondary");n("limit",q.secondary.limit);n("current",q.secondary.current);n("peak",q.secondary.peak);
  n("scratch_peak",q.secondary.scratch_peak);n("allocations",q.secondary.allocations);n("copy_bytes",q.secondary.copy_bytes);end();roles(r.common);
}
static int run(bool querying,const char* input,const char* directory,uint64_t work){
  memory_budget main{2*GiB};int result{};
  {workspace w{main,options()};error e{};auto body=[&]()->int{
    uint64_t extra=0;rs_local_domain_handle h{};resident_rs_local_persistence_report restored{};
    const bool ok=w.restore_rs_local_domain("continuing",input,persistence_limits(),extra,h,restored,e);
    persistent("restore",restored,extra);if(!ok||!restored.persistence.restored)return bad("restore",e);
    resident_rs_local_domain_report before{};rs_local_query_summary prior{};
    if(!state(w,h,"restored",before,e)||!w.inspect_rs_local_query(h,prior,e))return bad("inspect",e);summary(prior,"restored");
    bool usable=true;error query_error{};
    if(querying){
      if(before.domain.allowances.work_spent!=input_w||before.domain.revision!=46||before.domain.logical_local_entries!=577||
          before.domain.score!=59883||before.domain.ua!=2||prior.attempts!=3||prior.finished!=2||prior.failures!=1||prior.work!=157749748486ULL)
        return bad("normal_input",(reject(e,"qualified normal v2 boundary changed"),e));
      if(!patterns(w,h,e)||!checkpoint(w,h,directory,"restored.local",e)||!await_host(directory,e))return bad("before_query",e);
      resident_rs_local_domain_report admitted{};if(!state(w,h,"before_query",admitted,e))return bad("query_admission_state",e);
      resident_rs_local_query_report queried{};
      const auto outcome=w.query_rs_local_domain(h,admitted.domain.revision,request(work),queried,e);
      query_error=e;query_report(outcome,queried,query_error);
      usable=outcome!=rs_scaffold_outcome::unavailable&&queried.query.attempted&&queried.query.finished&&
        queried.query.retained&&!queried.query.cancelled&&!queried.query.stale;
      resident_rs_local_domain_report after{};e={};
      if(!state(w,h,"after_query",after,e))return bad("owner_after_query",e);
    }
    // Even an unavailable outer attempt can retain a usable owner. Preserve
    // its actual failed record/W/P in a native checkpoint, then report failure
    // without promoting the attempt or running another scientific call.
    e={};if(!checkpoint(w,h,directory,"final.local",e))return bad("final_checkpoint",e);
    resident_rs_local_domain_report final{};rs_local_query_summary current{};
    if(!state(w,h,"final",final,e)||!w.inspect_rs_local_query(h,current,e))return bad("final_state",e);
    summary(current,"final");if(!w.drop_rs_local_domain(h,e))return bad("drop_owner",e);
    return usable?0:bad("query_transaction",query_error);
  };result=body();}
  begin("destroyed");n("result",result);n("current_bytes",main.current());n("peak_bytes",main.peak());
  n("allocations",main.allocation_count());n("copy_bytes",main.tracked_copy_bytes());end();return result||main.current()?1:0;
}
}
int main(int argc,char** argv){
  setvbuf(stdout,nullptr,_IONBF,0);if(argc!=5||(strcmp(argv[1],"query")&&strcmp(argv[1],"restore")))return 2;
  char* tail{};errno=0;const auto work=strtoull(argv[4],&tail,10);
  if(errno||!argv[4][0]||argv[4][0]=='-'||!tail||*tail||!work||work>40000000000ULL)return 2;
  return science371::run(!strcmp(argv[1],"query"),argv[2],argv[3],work);
}
