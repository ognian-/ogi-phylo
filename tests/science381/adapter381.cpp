// CLEAN ORIGINAL SCIENCE381. Root alone builds, imports, executes and scores.
// Public API only. No private DTO/helper, producer, Source-peer or ELF read.
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <stdint.h>
#include "transport381.hpp"
namespace science381 {
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
using science379::begin;using science379::n;using science379::end;
using science379::bad;using science379::reject;using science379::path;
using science379::text;using science379::funding;
constexpr uint64_t none=~uint64_t{},T=2000000000000ULL,OP=600000000000ULL;
constexpr size_t max_parts=64,max_members=1300;
struct key {uint64_t count{},member[max_members]{};};
struct plan_row {uint64_t node{},role{};key members{};};
struct request {
  uint64_t mode{},W_limit{},P_limit{},W_spent{},P_spent{},total{},ua{},rng{};
  uint64_t cp_work{},cp_bytes{},cp_record{},cp_caps[4]{},selection_cap{},role_caps[8]{};
  uint64_t plans{},old_parts{};plan_row plan[max_parts]{};key old[max_parts]{};
  uint64_t kind{},query_work{},prefixes{},query_sources{},query_options{},query_derivations{},query_witnesses{},target{};
  science379::session_request prepared{};
};
static bool get(FILE* f,uint64_t& out){char token[32]{};if(fscanf(f,"%31s",token)!=1||token[0]<'0'||token[0]>'9')return false;char* tail{};errno=0;const auto v=strtoull(token,&tail,10);if(errno||!tail||*tail)return false;out=v;return true;}
static bool read_key(FILE* f,key& k){if(!get(f,k.count)||k.count<2||k.count>max_members)return false;for(uint64_t i=0;i<k.count;++i)if(!get(f,k.member[i])||k.member[i]>=33039||(i&&k.member[i]<=k.member[i-1]))return false;return true;}
static bool read_request(const char* file,request& r){
  FILE* f=fopen(file,"r");if(!f)return false;uint64_t v{};bool ok=get(f,v)&&v==381;
  uint64_t* fields[]{&r.mode,&r.W_limit,&r.P_limit,&r.W_spent,&r.P_spent,&r.total,&r.ua,&r.rng,&r.cp_work,&r.cp_bytes,&r.cp_record,&r.selection_cap};
  for(auto* x:fields)if(ok)ok=get(f,*x);for(auto& x:r.cp_caps)if(ok)ok=get(f,x);for(auto& x:r.role_caps)if(ok)ok=get(f,x);
  ok=ok&&r.mode>=1&&r.mode<=2&&r.W_limit&&r.W_limit<=T&&r.P_limit&&r.P_limit<=T&&r.W_spent<=r.W_limit&&r.P_spent<r.P_limit&&r.ua<=r.total&&r.cp_work&&r.cp_work<=OP&&r.cp_record&&r.cp_record<=r.cp_bytes&&r.cp_bytes<=(uint64_t{1}<<30)&&r.selection_cap;
  for(auto x:r.cp_caps)ok=ok&&x;for(auto x:r.role_caps)ok=ok&&x;
  if(ok)ok=get(f,r.plans)&&r.plans&&r.plans<=max_parts;
  for(uint64_t i=0;ok&&i<r.plans;++i){auto& p=r.plan[i];ok=get(f,p.node)&&get(f,p.role)&&p.role<=1&&read_key(f,p.members)&&p.members.count>=101;}
  if(ok)ok=get(f,r.old_parts)&&r.old_parts&&r.old_parts<=max_parts;for(uint64_t i=0;ok&&i<r.old_parts;++i)ok=read_key(f,r.old[i]);
  if(ok&&r.mode==1){ok=get(f,r.kind)&&(r.kind==2||r.kind==3);
    if(ok&&r.kind==3)ok=get(f,r.query_work)&&get(f,r.prefixes)&&get(f,r.query_sources)&&get(f,r.query_options)&&get(f,r.query_derivations)&&get(f,r.query_witnesses)&&r.query_work&&r.query_work<=OP&&r.prefixes&&r.prefixes<=100000&&r.query_sources&&r.query_sources<=64&&r.query_options&&r.query_options<=64&&r.query_derivations&&r.query_derivations<=100000&&r.query_witnesses&&r.query_witnesses<=64;
    if(ok&&r.kind==2){auto& s=r.prepared;uint64_t* q[]{&r.target,&s.work,&s.neighborhoods,&s.spr,&s.retain,&s.publish,&s.starts,&s.advances,&s.publish_work,&s.spr_policy,&s.require_terminal_bank};for(auto* x:q)if(ok)ok=get(f,*x);s.target=r.target;s.fences=0;
      ok=ok&&r.target<r.plans&&s.work&&s.work<=OP&&s.neighborhoods&&s.neighborhoods<=512&&s.spr<=128&&s.retain&&s.retain<=16&&s.publish<=1&&s.starts&&s.starts<=8&&s.advances&&s.advances<=science379::maximum_advances&&s.publish_work&&s.publish_work<=s.work&&s.spr_policy<=1&&s.require_terminal_bank==0;
      for(uint64_t i=0;ok&&i<s.starts;++i){auto& a=s.start[i];uint64_t kind{};ok=get(f,kind)&&get(f,a.generator_seed)&&get(f,a.generator_depth)&&get(f,a.terminal_attempt)&&get(f,a.terminal_index)&&(kind==0||kind==4||kind==5||kind==6);if(kind==0||kind==6)ok=ok&&!a.generator_seed&&!a.generator_depth;if(kind==4)ok=ok&&!a.generator_depth;if(kind==5)ok=ok&&a.generator_depth&&a.generator_depth<=64;if(kind==6)ok=ok&&a.terminal_attempt&&a.terminal_index<8;else ok=ok&&!a.terminal_attempt&&!a.terminal_index;a.kind=rs_local_refinement_seed_kind(kind);}
      uint64_t prior{};bool seen[8]{};for(uint64_t i=0;ok&&i<s.advances;++i){auto& a=s.advance[i];ok=get(f,a.start)&&get(f,a.neighborhoods)&&get(f,a.spr_cuts)&&get(f,a.dispatch)&&get(f,a.work)&&a.start<s.starts&&a.start>=prior&&a.neighborhoods&&a.neighborhoods<=512&&a.spr_cuts<=100000&&a.dispatch<=1&&(a.dispatch||!a.spr_cuts)&&a.work&&a.work<=s.work;if(ok){prior=a.start;seen[a.start]=true;}}for(uint64_t i=0;ok&&i<s.starts;++i)ok=seen[i];
    }
  }
  if(ok){char tail[2]{};ok=fscanf(f,"%1s",tail)==EOF;}return fclose(f)==0&&ok;
}
static rs_chart_persistence_limits cp_limits(const request& r){rs_chart_persistence_limits p{};p.work={r.cp_work};p.max_bytes=r.cp_bytes;p.max_record_bytes=r.cp_record;return p;}
static void domain(const char* label,const rs_local_domain_metrics& d){begin("state");text("label",label);
#define D(x) n(#x,uint64_t(d.x))
 D(revision);D(leaves);D(sites);D(classes);D(ports);D(partitions);D(contexts);D(logical_local_entries);D(loci);D(moves);D(starts);D(adoptions);D(next_rng);D(score);D(ua);D(changed_parts);D(new_contexts);D(no_change);D(outside_projections);D(retired_ports);D(retired_contexts);D(work);D(copy_bytes);D(ready);D(completed);D(retained);D(published);D(cancelled);D(outcome);D(stop);
#undef D
 n("W_limit",d.allowances.work_limit);n("W",d.allowances.work_spent);n("P_limit",d.allowances.persistence_limit);n("P",d.allowances.persistence_spent);end();}
static bool full(const rs_local_domain_metrics& d,error& e){return (d.ready&&d.retained&&d.leaves==33039&&d.sites==29903&&d.classes==14966&&d.allowances.work_spent<=d.allowances.work_limit&&d.allowances.persistence_spent<=d.allowances.persistence_limit)||reject(e,"usable complete observation domain required");}
static bool persistence(rs_local_domain& owner,funding& money,const char* source,const char* dir,const request& r,bool restoring,error& e,const char* filename="final.local",const char* label="final"){
 memory_budget writer{r.cp_caps[0]},graph{r.cp_caps[1]},fold{r.cp_caps[2]},io{r.cp_caps[3]};rs_local_domain_persistence_metrics p{};uint64_t extra{};char file[4096]{};if(!restoring&&!path(file,dir,filename,e))return false;
 const bool ok=restoring?owner.restore(source,money.roles(),money.output(),{&writer,&graph,&fold,&money.scratch},io,cp_limits(r),extra,p,e):owner.checkpoint(file,{&writer,&graph,&fold,&money.scratch},io,cp_limits(r),p,e);old375::persistence(restoring?"restore":"checkpoint",p,extra);old375::provider("persistence_writer",writer);old375::provider("persistence_reload_graph",graph);old375::provider("persistence_reload_fold",fold);old375::provider("persistence_io",io);if(!restoring){begin("snapshot");text("file",filename);text("label",label);n("okay",ok);end();}
 const bool common=ok&&p.completed&&!p.cancelled&&!writer.current()&&!graph.current()&&!fold.current()&&!io.current()&&!money.scratch.current()&&!p.carrier.source_score_reused&&p.carrier.reload_score.completed&&p.carrier.reload_score.score==p.domain.score&&p.carrier.reload_score.ua_score==p.domain.ua;
 return common&&(restoring?(p.restored&&extra==p.work&&p.domain.allowances.work_spent==r.W_spent&&p.domain.allowances.persistence_spent==r.P_spent+extra&&p.domain.score==r.total&&p.domain.ua==r.ua):(p.published&&p.carrier.source_score.completed&&p.carrier.source_score.score==p.domain.score&&p.carrier.source_score.ua_score==p.domain.ua));
}
static bool language(rs_local_domain& owner,const request& req,const char* label,error& e){const auto* l=owner.language_view(e);if(!l)return false;rs_conditional_chart_metrics m{};if(!l->inspect(m,e))return false;begin("language");text("label",label);n("active_words",m.active_words);n("active_words_available",m.active_words_available);n("mandatory_ports",m.mandatory_ports);n("optional_ports",m.optional_ports);end();rs_local_domain_metrics d{};if(!owner.inspect(d,e))return false;for(uint64_t p=0;p<d.ports;++p){rs_conditional_port_metrics port{};if(!l->inspect_port(p,port,e))return false;begin("actual_port");text("label",label);n("part",p);n("role",uint64_t(port.role));n("parent",port.parent);n("depth",port.depth);n("partitions",port.partitions);n("contexts",port.local_selectors);printf(",\"members\":[");for(uint64_t j=0;j<port.leaves;++j){uint64_t rank{};if(!l->inspect_member(p,j,rank,e))return false;if(j)putchar(',');printf("%llu",old371::U(rank));}puts("]}");}return true;}
static int continued(const char* source,const char* dir,const request& r){funding money{r.role_caps};memory_budget selection{r.selection_cap};int result{};{
 rs_local_domain owner{};rs_fold owned{};error e{};auto body=[&]()->int{
  if(!persistence(owner,money,source,dir,r,true,e))return bad("normal_restore",e);rs_local_domain_metrics before{},after{};if(!owner.inspect(before,e)||!full(before,e)||before.next_rng!=r.rng)return bad("source_state",e);domain("restored",before);if(!old375::patterns(owner,e)||!science379::policy(owner,"restored",e)||!language(owner,r,"restored",e)||!science379::overview(owner,"restored",none,e)||!old375::wait(dir,"restored",e))return bad("restored_gate",e);
  bool usable=true,captured=false;error call{};
  if(r.mode==1&&r.kind==2){buffer<uint64_t> keybuf{selection};for(uint64_t i=0;i<r.plan[r.target].members.count;++i)if(!keybuf.push(r.plan[r.target].members.member[i],e))return bad("target_copy",e);uint64_t part{};if(!science379::resolve(owner,keybuf,r.target,0,part,e))return bad("complete_key_resolution",e);usable=science379::prepared(owner,money,r.prepared,0,part,dir,captured,e);call=e;
  }else if(r.mode==1&&r.kind==3){rs_local_query_summary old{};rs_local_query_basis b{};if(!owner.inspect_query(old,e)||!owner.query_basis(b,e))return bad("query_basis",e);if(old.attempts&&old.last.result_revision==before.revision)return bad("unchanged_language",(reject(e,"no repeated query of unchanged closed/current language"),e));rs_context_limits k{};uint64_t effective{};if(!science379::current_kernel(owner,r.query_work,k,effective,e))return bad("query_work",e);rs_chart_session_limits limits{};limits.family.kernel=k;limits.family.max_sources=r.query_sources;limits.family.max_options=r.query_options;limits.family.max_derivations=r.query_derivations;limits.max_prefixes=r.prefixes;limits.max_extra_witnesses=r.query_witnesses;rs_local_query_metrics q{};const auto out=owner.query_and_adopt(b,limits,q,e);call=e;old375::query_report(out,q,call,effective,r.prefixes,before);usable=q.attempted&&q.retained&&!q.cancelled&&!q.stale&&(call.code==errc::none||call.code==errc::resource_limit);
  }
  if(!owner.inspect(after,e)||!full(after,e)||!language(owner,r,"after",e)||!science379::overview(owner,"after",none,e))return bad("actual_paid_prefix",e);domain("after",after);if(!persistence(owner,money,nullptr,dir,r,false,e)||!old375::wait(dir,"final",e))return bad("final_checkpoint_gate",e);
  if(!owner.finish(owned,after,e))return bad("owned_finish",e);owner.reset();begin("retirement");n("owner_reset",1);n("owned_usable",owned.usable());n("owned_leaves",owned.observations().leaf_count());n("owned_sites",owned.observations().site_count());n("owned_classes",owned.observations().class_count());end();money.report("budget");begin("phase_complete");n("campaign",381);n("mode",r.mode);n("operation",r.kind);n("usable",usable);n("terminal_bank_captured",captured);n("required_terminal_bank",0);n("boundary_gate_complete",usable);end();return usable?0:bad("retained_failed_prefix",call);
 };result=body();}money.report("destroyed_budget");old375::provider("selection",selection);begin("destroyed");n("result",result);n("providers_zero",money.empty()&&!selection.current());n("client_request_bytes",sizeof(request));end();return result||!money.empty()||selection.current()?1:0;}
}
int main(int argc,char** argv){setvbuf(stdout,nullptr,_IONBF,0);if(argc!=4)return 2;auto* req=static_cast<science381::request*>(calloc(1,sizeof(science381::request)));if(!req)return 2;const bool ok=science381::read_request(argv[3],*req);int result=2;if(ok){science381::begin("request");science381::n("campaign",381);science381::n("mode",req->mode);science381::n("kind",req->kind);science381::end();result=science381::continued(argv[1],argv[2],*req);}free(req);return result;}
