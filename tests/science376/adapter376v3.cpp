// ORIGINAL source-only Science376 V3 public client. Root alone builds/runs.
// Derived from the immutable ORIGINAL Science376 V2 client; no V1/V2 file changed.
// Reuses CLOSED Science375/371 transport in an isolated namespace, including
// its actual native restore/source-reload metrics and final checkpoint scoring.
// V3 gates the restored owner, the actual warm checkpoint and the final checkpoint.
// Root declares all scientific inputs; actual remaining owner W clamps query WORK.
// No current producer/private implementation or current peer material consulted.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_local_refinement.hpp>
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
// Include all its public/system headers globally first. The CLOSED source's
// nested main macro is then harmless; its ordinary main lives in this namespace.
namespace closed_science375_transport {
#include "../science375/adapter375.cpp"
}
namespace science371=closed_science375_transport::science371;
namespace science375=closed_science375_transport::science375;

namespace science376v3 {
using namespace ogi_phylo;
using science371::begin;using science371::n;using science371::end;
using science371::bad;using science371::reject;using science371::path;
using science375::text;using science375::funding;
constexpr uint64_t W0=334510732842ULL,P0=488351837113ULL;
constexpr uint64_t maximum_sessions=9,maximum_advances=512;
struct advance_request {uint64_t start{},neighborhoods{},work{};};
struct session_request {
  uint64_t publish{},part{},work{},neighborhoods{},spr{},retain{},starts{},advances{},publish_work{},fences{};
  rs_local_prepared_start start[8]{};advance_request advance[maximum_advances]{};
};
struct request {uint64_t mode{},query_cap{},prefixes{},sessions{};session_request session[maximum_sessions]{};};
static bool get(FILE* f,uint64_t& out){unsigned long long value{};if(fscanf(f,"%llu",&value)!=1)return false;out=value;return true;}
static bool read_request(const char* filename,request& r){
  FILE* f=fopen(filename,"r");if(!f)return false;bool okay=true;
  uint64_t version{};okay=get(f,version)&&version==3&&get(f,r.mode)&&(r.mode==0||r.mode==2)&&get(f,r.query_cap)&&get(f,r.prefixes)&&get(f,r.sessions);
  okay=okay&&r.query_cap>0&&r.query_cap<=science375::W_limit&&r.prefixes>0&&r.prefixes<=512&&r.sessions<=maximum_sessions;
  if(okay)okay=(r.mode==0?r.sessions==3:r.sessions==0&&r.query_cap==1&&r.prefixes==1);
  for(uint64_t i=0;okay&&i<r.sessions;++i){auto& s=r.session[i];
    uint64_t* fields[]{&s.publish,&s.part,&s.work,&s.neighborhoods,&s.spr,&s.retain,&s.starts,&s.advances,&s.publish_work,&s.fences};
    for(auto* field:fields)if(!get(f,*field)){okay=false;break;}
    okay=okay&&s.publish<=1&&s.part<79&&s.work>0&&s.work<=science375::W_limit&&s.neighborhoods>0&&s.neighborhoods<=512&&s.spr<=128&&s.retain>0&&s.retain<=16&&s.starts>0&&s.starts<=8&&s.advances>0&&s.advances<=maximum_advances&&s.publish_work>0&&s.publish_work<=s.work&&s.fences<=1;
    if(s.publish&&i+1!=r.sessions)okay=false; // Every possible gain has its own final whole gate.
    for(uint64_t j=0;okay&&j<s.starts;++j){uint64_t kind{};auto& start=s.start[j];
      okay=get(f,kind)&&get(f,start.generator_seed)&&get(f,start.generator_depth)&&(kind==0||kind==4||kind==5);
      if(kind==0)okay=okay&&!start.generator_seed&&!start.generator_depth;
      if(kind==4)okay=okay&&!start.generator_depth;
      if(kind==5)okay=okay&&start.generator_depth>0&&start.generator_depth<=64;
      start.kind=rs_local_refinement_seed_kind(kind);
    }
    uint64_t prior{};
    for(uint64_t j=0;okay&&j<s.advances;++j){auto& a=s.advance[j];
      okay=get(f,a.start)&&get(f,a.neighborhoods)&&get(f,a.work)&&a.start<s.starts&&a.start>=prior&&a.neighborhoods>0&&a.neighborhoods<=512&&a.work>0&&a.work<=s.work;
      prior=a.start;
    }
  }
  if(okay&&r.mode==0){const auto& cold_current=r.session[0];const auto& cold_perturbed=r.session[1];const auto& warm=r.session[2];
    okay=!cold_current.publish&&!cold_perturbed.publish&&warm.publish&&cold_current.starts==1&&cold_perturbed.starts==1&&warm.starts==2;
    okay=okay&&cold_current.start[0].kind==rs_local_refinement_seed_kind::current&&cold_perturbed.start[0].kind==rs_local_refinement_seed_kind::perturbed&&warm.start[0].kind==rs_local_refinement_seed_kind::current&&warm.start[1].kind==rs_local_refinement_seed_kind::perturbed;
    okay=okay&&warm.start[1].generator_seed==cold_perturbed.start[0].generator_seed&&warm.start[1].generator_depth==cold_perturbed.start[0].generator_depth;
  }
  if(okay){int tail{};do{tail=fgetc(f);}while(tail==' '||tail=='\n'||tail=='\r'||tail=='\t');okay=tail==EOF;}
  return fclose(f)==0&&okay;
}
static rs_context_limits kernel(uint64_t work){rs_context_limits k{};k.work={work};k.max_classes=14966;k.tile_classes=64;return k;}
static bool state(rs_local_domain& owner,const char* label,error& e){
  if(!science375::state(owner,label,e))return false;rs_local_domain_metrics m{};
  return owner.inspect(m,e)&&m.allowances.work_spent>=W0&&m.allowances.persistence_spent>=P0;
}
static void record(const rs_local_refinement_record& r,uint64_t session,uint64_t op,uint64_t index){
  begin("prepared_start");n("session",session);n("op",op);n("index",index);
#define R(x) n(#x,uint64_t(r.x))
  R(ordinal);R(input_revision);R(result_revision);R(part);R(before_work);R(after_work);R(work);R(before_total);R(before_ua);R(seed_total);R(seed_ua);R(endpoint_total);R(endpoint_ua);R(after_total);R(after_ua);R(nni_attempted);R(nni_completed);R(spr_attempted);R(spr_completed);R(candidates_scored);R(accepted_nni);R(accepted_spr);R(selected_endpoints);R(new_contexts);R(retired_ports);R(retired_contexts);R(stop);R(outcome);R(error_code);R(seed_kind);R(seed_identity);R(finished);R(adopted);R(cancelled);R(nni_plateau);R(spr_plateau);R(seed_ready);R(prefix_ready);R(prefix_completed);R(member_count);R(choice_count);R(endpoint_choice_count);R(seed_key_words);R(endpoint_key_words);R(generator_seed);R(generator_next_rng);R(generator_depth);R(generator_draws);R(generator_edits);R(constructions);R(duplicate_starts);R(seed_evaluations);R(required_groups);R(structural_retention);
#undef R
  end();
}
static void summary(const rs_local_prepared_summary& s,const char* origin,uint64_t session,uint64_t op){
  begin("prepared_summary");text("origin",origin);n("session",session);n("op",op);
#define S(x) n(#x,uint64_t(s.x))
  S(attempts);S(finished);S(failures);S(discards);S(adoptions);S(work);S(candidates_scored);S(seed_evaluations);S(starts_started);S(starts_completed);S(accepted_nni);S(accepted_spr);S(retained);
#undef S
  end();const auto& r=s.last;begin("prepared_last");text("origin",origin);n("session",session);n("op",op);
#define R(x) n(#x,uint64_t(r.x))
  R(ordinal);R(input_revision);R(result_revision);R(part);R(before_work);R(after_work);R(work);R(before_total);R(before_ua);R(after_total);R(after_ua);R(starts);R(starts_started);R(starts_completed);R(candidates_scored);R(seed_evaluations);R(accepted_nni);R(accepted_spr);R(retained);R(new_contexts);R(retired_ports);R(retired_contexts);R(max_neighborhoods);R(max_spr_escapes);R(retain_limit);R(published);R(adopted);R(cancelled);R(discarded);R(error_code);
#undef R
  printf(",\"declared\":[");for(unsigned i=0;i<8;++i){if(i)putchar(',');printf("[%llu,%llu,%llu]",science371::U(uint64_t(r.declared[i].kind)),science371::U(r.declared[i].generator_seed),science371::U(r.declared[i].generator_depth));}puts("]}");
}
static void report(const char* operation,uint64_t session,uint64_t op,const rs_local_prepared_metrics& m,const error& e,uint64_t outcome,uint64_t before_w,uint64_t before_p){
  begin("prepared_operation");text("operation",operation);n("session",session);n("op",op);n("outcome",outcome);n("error",uint64_t(e.code));text("error_message",e.message);n("before_W",before_w);n("before_P",before_p);
#define M(x) n(#x,uint64_t(m.x))
  M(work);M(preparation_work);M(search_work);M(staging_work);M(verification_work);M(control_work);M(copy_bytes);M(starts);M(starts_started);M(starts_completed);M(active_start);M(candidates_scored);M(seed_evaluations);M(accepted_nni);M(accepted_spr);M(retained);M(node_class_cells);M(edge_class_cells);M(active_classes);M(invariant_classes);M(tiles);M(open);M(attempted);M(completed);M(published);M(adopted);M(cancelled);M(stale);M(next_spr);
#undef M
  n("W",m.domain.allowances.work_spent);n("P",m.domain.allowances.persistence_spent);end();
  summary(m.summary,"returned",session,op);
  for(uint64_t i=0;i<m.starts&&i<8;++i)record(m.start[i],session,op,i);
  // Public metrics expose lengths, not live exact key banks. No key equality is claimed.
  if(!strcmp(operation,"publish")){science371::score("source",m.source);science371::score("winner",m.winner);science371::score("round",m.round);science371::score("final",m.final);}
}
static bool same_allowances(const rs_local_domain_metrics& a,const rs_local_domain_metrics& b){
  return a.allowances.work_limit==b.allowances.work_limit&&a.allowances.work_spent==b.allowances.work_spent&&a.allowances.persistence_limit==b.allowances.persistence_limit&&a.allowances.persistence_spent==b.allowances.persistence_spent;
}
static bool same_inventory(const rs_local_domain_metrics& a,const rs_local_domain_metrics& b){
  // Compare stable public inventory/history explicitly; diagnostic metrics can
  // be cumulative and structure padding has no equality semantics.
#define SAME(x) if(a.x!=b.x)return false
  SAME(revision);SAME(leaves);SAME(sites);SAME(classes);SAME(ports);SAME(partitions);SAME(contexts);
  SAME(logical_local_entries);SAME(legacy_donors);SAME(carrier_handles);SAME(whole_backings);
  SAME(loci);SAME(moves);SAME(starts);SAME(adoptions);SAME(next_rng);SAME(score);SAME(ua);
  SAME(changed_parts);SAME(new_contexts);SAME(no_change);SAME(outside_projections);SAME(retired_ports);SAME(retired_contexts);
#undef SAME
  return true;
}
static bool fences(rs_local_domain& owner,funding& money,rs_local_query_basis basis,uint64_t part,uint64_t session,const char* directory,error& e){
  rs_local_domain_metrics before{},after{};if(!owner.inspect(before,e))return false;
  error qe{},re{},ae{},ce{};rs_local_query_metrics q{};rs_local_refinement_metrics r{};rs_local_domain_metrics a{};
  const auto qo=owner.query_and_adopt(basis,science375::request(1,1),q,qe);
  const auto ro=owner.refine_part(basis,part,{},rs_local_refinement_limits{.kernel=kernel(1)},r,re);
  const auto ao=owner.advance(1,a,ae);
  memory_budget writer{science375::GiB},graph{4*science375::GiB},fold{4*science375::GiB},io{science375::GiB};char target[4096]{};
  if(!path(target,directory,"fenced.local",e))return false;rs_local_domain_persistence_metrics cp{};rs_chart_persistence_limits lim{};lim.work={1};lim.max_bytes=lim.max_record_bytes=science375::GiB;
  const bool checkpoint=owner.checkpoint(target,{&writer,&graph,&fold,&money.scratch},io,lim,cp,ce);
  if(!owner.inspect(after,e))return false;
  const bool allowances_unchanged=same_allowances(before,after),inventory_unchanged=same_inventory(before,after);
  // advance returns domain metrics: a.work is cumulative owner work, not the
  // debit of this refused call. Query/refinement/checkpoint work is call-local.
  const uint64_t acquire_work_debit=after.allowances.work_spent-before.allowances.work_spent;
  begin("open_fences");n("session",session);text("scope","open_owner_refusal_observation_with_WORK1");n("fence_order_proven",0);n("query_outcome",uint64_t(qo));n("refine_outcome",uint64_t(ro));n("acquire_outcome",uint64_t(ao));n("query_error",uint64_t(qe.code));n("refine_error",uint64_t(re.code));n("acquire_error",uint64_t(ae.code));n("checkpoint_error",uint64_t(ce.code));n("checkpoint_okay",checkpoint);n("query_work",q.work);n("refine_work",r.work);n("acquire_metric_work",a.work);n("acquire_work_debit",acquire_work_debit);n("checkpoint_work",cp.work);n("before_W",before.allowances.work_spent);n("after_W",after.allowances.work_spent);n("before_P",before.allowances.persistence_spent);n("after_P",after.allowances.persistence_spent);n("allowances_unchanged",allowances_unchanged);n("inventory_unchanged",inventory_unchanged);n("checkpoint_file",!access(target,F_OK));end();
  return qe.code!=errc::none&&re.code!=errc::none&&ae.code!=errc::none&&ce.code!=errc::none&&!checkpoint&&!q.work&&!r.work&&!acquire_work_debit&&!cp.work&&allowances_unchanged&&inventory_unchanged&&!writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&access(target,F_OK)!=0;
}
static bool session(rs_local_domain& owner,funding& money,const session_request& s,uint64_t index,const char* directory,error& e){
  if(!science375::target(owner,s.part,e))return false;rs_local_query_basis basis{};rs_local_domain_metrics before{};
  if(!owner.query_basis(basis,e)||!owner.inspect(before,e))return false;
  rs_locus_trajectory_limits saved_policy{};rs_local_experiment_geometry geometry{};
  rs_local_refinement_summary old{};rs_local_prepared_metrics completed{};
  if(!owner.inspect_policy(saved_policy,geometry,e)||!owner.inspect_refinement(old,e)||!owner.inspect_prepared_refinement(completed,e))return false;
  const uint64_t held=saved_policy.search.local.max_trials<science375::trials_limit?saved_policy.search.local.max_trials:science375::trials_limit;
  const uint64_t joint=science375::acquired+old.candidates_scored+old.seed_evaluations+completed.summary.candidates_scored+completed.summary.seed_evaluations;
  begin("prepared_admission");n("session",index);n("saved_local_trial_ceiling",saved_policy.search.local.max_trials);n("effective_trial_ceiling",held);n("joint_actual_trials",joint);n("remaining_trials",joint<=held?held-joint:0);end();
  if(joint>=held)return reject(e,"held cumulative trial allowance exhausted before prepared admission");
  begin("prepared_request");n("session",index);n("part",s.part);n("session_work",s.work);n("neighborhoods",s.neighborhoods);n("spr",s.spr);n("retain",s.retain);n("starts",s.starts);n("advances",s.advances);n("publish",s.publish);n("publish_work",s.publish_work);n("basis_generation",basis.generation);n("basis_revision",basis.revision);end();
  rs_local_prepared_limits limits{};limits.kernel=kernel(s.work);limits.max_neighborhoods=s.neighborhoods;limits.max_spr_escapes=s.spr;limits.retain=s.retain;
  rs_local_prepared_metrics m{};uint64_t op{};const bool opened=owner.begin_prepared_refinement(basis,s.part,s.start,size_t(s.starts),limits,m,e);error call=e;
  report("begin",index,op++,m,call,opened,before.allowances.work_spent,before.allowances.persistence_spent);
  bool usable=opened&&m.open&&call.code==errc::none;
  if(usable&&s.fences){e={};if(!fences(owner,money,basis,s.part,index,directory,e)){usable=false;if(e.code==errc::none)reject(e,"open refusal probe changed owner or spent work");call=e;}}
  for(uint64_t i=0;usable&&i<s.advances;++i){const auto& a=s.advance[i];
    // Root supplies the complete finite schedule. Completed starts skip only
    // their unused declared rows; no adaptive extra quantum is appended.
    if(m.completed||m.starts_completed>a.start){begin("prepared_advance_skipped");n("session",index);n("row",i);n("start",a.start);n("completed",m.completed);n("starts_completed",m.starts_completed);end();continue;}
    if(m.active_start>a.start){reject(e,"declared advance active start passed without completion");call=e;usable=false;break;}
    if(m.active_start<a.start&&m.starts_started>m.starts_completed){reject(e,"declared schedule exhausted an unfinished start");call=e;usable=false;break;}
    rs_local_domain_metrics prior{};if(!owner.inspect(prior,e)){usable=false;call=e;break;}e={};
    const auto outcome=owner.advance_prepared_refinement(basis,a.neighborhoods,kernel(a.work),m,e);call=e;
    begin("prepared_advance_request");n("session",index);n("op",op);n("row",i);n("start",a.start);n("neighborhoods",a.neighborhoods);n("work",a.work);end();
    report("advance",index,op++,m,call,uint64_t(outcome),prior.allowances.work_spent,prior.allowances.persistence_spent);
    if(!m.open||m.cancelled||m.stale||(call.code!=errc::none&&call.code!=errc::resource_limit)){usable=false;break;}
    // A successful quantum may report a terminal numerical resource stop
    // through its public per-start record with error==none. It must never
    // receive another quantum as if its partial scan were resumable.
    const auto stop=m.start[a.start].stop;
    if(stop==rs_local_refinement_stop::trial_limit||stop==rs_local_refinement_stop::work_limit||stop==rs_local_refinement_stop::key_limit){
      begin("prepared_schedule_stop");n("session",index);n("op",op-1);n("row",i);n("start",a.start);n("stop",uint64_t(stop));n("error",uint64_t(call.code));n("next_unexecuted_row",i+1);n("unexecuted_tail",s.advances-i-1);end();break;
    }
    // Preserve an explicit error prefix too; only an actual public terminal
    // record can qualify an omitted declared tail in the independent checker.
    if(call.code==errc::resource_limit)break;
  }
  rs_local_domain_metrics prior{};error closing{};if(!owner.inspect(prior,closing)){e=closing;return false;}
  if(m.open){
    if(s.publish&&usable){const auto outcome=owner.publish_prepared_refinement(basis,kernel(s.publish_work),m,closing);report("publish",index,op++,m,closing,uint64_t(outcome),prior.allowances.work_spent,prior.allowances.persistence_spent);}
    else{const bool discarded=owner.discard_prepared_refinement(m,closing);report("discard",index,op++,m,closing,discarded,prior.allowances.work_spent,prior.allowances.persistence_spent);}
  }
  rs_local_prepared_metrics inspected{};error inspect_error{};if(!owner.inspect_prepared_refinement(inspected,inspect_error)){e=inspect_error;return false;}
  summary(inspected.summary,"closed-inspect",index,op);begin("prepared_closed");n("session",index);n("open",inspected.open);n("live_work",inspected.work);n("live_starts",inspected.starts);n("live_node_class_cells",inspected.node_class_cells);n("live_edge_class_cells",inspected.edge_class_cells);n("usable",usable);n("close_error",uint64_t(closing.code));end();
  e=call.code!=errc::none&&call.code!=errc::resource_limit?call:closing;
  return usable&&!inspected.open&&(e.code==errc::none||e.code==errc::resource_limit);
}
static int run(const char* input,const char* directory,const request& req,const uint64_t* caps){
  funding money{caps};int result{};{rs_local_domain owner{};rs_fold owned{};error e{};auto body=[&]()->int{
    if(!science375::restore(owner,money,input,e)||!state(owner,"input",e))return bad("restore_current_owner",e);
    rs_local_query_summary prior_query{};rs_local_refinement_summary prior_refine{};rs_local_prepared_metrics prior_prepared{};
    if(!owner.inspect_query(prior_query,e)||!owner.inspect_refinement(prior_refine,e)||!owner.inspect_prepared_refinement(prior_prepared,e))return bad("inspect_input",e);
    science371::summary(prior_query,"before");science375::refinement_summary(prior_refine,"before");summary(prior_prepared.summary,"before",0,0);
    if(prior_prepared.open||!science375::patterns(owner,e)||!state(owner,"restored-gate",e)||!science375::wait(directory,"restored",e))return bad("restored_boundary",e);
    bool usable=true;error call{};uint64_t sessions{},warm_checkpoint_calls{},query_calls{};
    if(req.mode==0)for(uint64_t i=0;i<req.sessions;++i){e={};++sessions;if(!session(owner,money,req.session[i],i,directory,e)){usable=false;call=e;break;}if(!state(owner,"after_prepared_session",e)){usable=false;call=e;break;}}
    if(req.mode==0&&usable){
      e={};if(!science375::checkpoint(owner,money,directory,"warm.local",e))return bad("warm_checkpoint",e);++warm_checkpoint_calls;
      if(!state(owner,"warm-boundary",e)||!science375::wait(directory,"warm",e))return bad("warm_boundary",e);
      rs_local_domain_metrics before{};e={};if(!owner.inspect(before,e))return bad("query_admission",e);
      if(before.allowances.work_spent>before.allowances.work_limit)return bad("query_admission",(reject(e,"owner work exceeds its saved allowance"),e));
      const uint64_t remaining=before.allowances.work_limit-before.allowances.work_spent;
      const uint64_t effective_work=req.query_cap<remaining?req.query_cap:remaining;
      begin("query_admission");n("requested_cap",req.query_cap);n("actual_remaining",remaining);n("effective_work",effective_work);n("prefixes",req.prefixes);n("before_W",before.allowances.work_spent);n("before_P",before.allowances.persistence_spent);end();
      if(!effective_work)return bad("query_admission",(reject(e,"no actual owner work remains for query"),e));
      // This fresh basis is obtained only after the host releases the actual
      // warm checkpoint. No prior session basis supplies query authority.
      rs_local_query_basis basis{};if(!owner.query_basis(basis,e))return bad("query_basis",e);money.report("budget_before_query");rs_local_query_metrics m{};++query_calls;
      const auto outcome=owner.query_and_adopt(basis,science375::request(effective_work,req.prefixes),m,e);call=e;science375::query_report(outcome,m,call,effective_work,req.prefixes,before);money.report("budget_after_query");
      rs_local_query_summary inspected{};e={};if(!owner.inspect_query(inspected,e))return bad("query_inspection",e);science371::summary(inspected,"inspect");usable=m.attempted&&m.retained&&!m.cancelled&&!m.stale&&(call.code==errc::none||call.code==errc::resource_limit);}
    e={};if(!science375::checkpoint(owner,money,directory,"final.local",e)||!state(owner,"boundary-001",e)||!science375::wait(directory,"boundary-001",e)||!state(owner,"final",e))return bad("final_boundary",e);
    rs_local_query_summary final_query{};rs_local_refinement_summary final_refine{};rs_local_prepared_metrics final_prepared{};rs_local_domain_metrics output{};
    if(!owner.inspect_query(final_query,e)||!owner.inspect_refinement(final_refine,e)||!owner.inspect_prepared_refinement(final_prepared,e)||!owner.finish(owned,output,e))return bad("finish_owned",e);
    science371::summary(final_query,"final");science375::refinement_summary(final_refine,"final");summary(final_prepared.summary,"final",sessions,0);owner.reset();
    begin("retirement");n("owner_reset",1);n("owned_usable",owned.usable());n("owned_nodes",owned.node_count());n("owned_leaves",owned.observations().leaf_count());n("owned_sites",owned.observations().site_count());n("owned_classes",owned.observations().class_count());n("TOTAL",output.score);n("UA",output.ua);n("extra_score_calls",0);end();
    if(!owned.usable()||owned.observations().leaf_count()!=33039||owned.observations().site_count()!=29903||owned.observations().class_count()!=14966)return bad("retired_owned_output",(reject(e,"owned output failed after domain reset"),e));
    money.report("budget");begin("phase_complete");n("protocol_version",3);n("presearch_checkpoint_calls",0);n("warm_checkpoint_calls",warm_checkpoint_calls);n("query_calls",query_calls);n("restore_only",req.mode==2);n("prepared_sessions",sessions);n("acquisition_calls",0);n("refinement_calls",0);n("fork_calls",0);n("usable",usable);end();return usable?0:bad("retained_failed_prefix",call);
  };result=body();}money.report("destroyed_budget");begin("destroyed");n("result",result);n("providers_zero",money.empty());end();return result||!money.empty()?1:0;
}
}
int main(int argc,char** argv){setvbuf(stdout,nullptr,_IONBF,0);if(argc!=12)return 2;
  auto* req=static_cast<science376v3::request*>(calloc(1,sizeof(science376v3::request)));if(!req)return 2;
  uint64_t caps[8]{},reserved=75*(uint64_t{1}<<28);bool okay=science376v3::read_request(argv[3],*req);
  for(unsigned i=0;okay&&i<8;++i){okay=science375::number(argv[4+i],caps[i])&&caps[i]&&caps[i]<=48*science375::GiB-reserved;if(okay)reserved+=caps[i];}
  const int result=okay?science376v3::run(argv[1],argv[2],*req,caps):2;free(req);return result;
}
