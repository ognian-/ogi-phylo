#include "rs_local_protected_original_model.hpp"
#include "rs_preparation_reuse_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/rs_local_spr_search.hpp>
#include <unistd.h>
using namespace ogi_phylo;namespace f=round359;namespace b=descent358;namespace p=preparation356;namespace l=ogi_phylo::larch3;namespace prot=protected360;
namespace {
bool armed{},allocation_hit{};uint64_t allocation_target{},allocation_calls{};
uint64_t rounds{},adoptions{},ties{},incomplete{},rollbacks{},late_failures{},changed_outside{},remapped{},retired{},quota_checks{},allocation_failures{};
struct files {char source[3][768]{},outside[2][768]{},best[2][768]{},control[768]{},point[768]{},bank[768]{},builder[768]{},before[768]{},after[768]{};
 explicit files(const char* dir){for(unsigned i=0;i<3;++i)CHECK358(snprintf(source[i],sizeof source[i],"%s/source-%u.pb",dir,i)>0);
  for(unsigned i=0;i<2;++i){CHECK358(snprintf(outside[i],sizeof outside[i],"%s/outside-%u.pb",dir,i)>0);CHECK358(snprintf(best[i],sizeof best[i],"%s/best-%u.pb",dir,i)>0);}
  CHECK358(snprintf(control,sizeof control,"%s/unprotected-best.pb",dir)>0);
  CHECK358(snprintf(point,sizeof point,"%s/point.pb",dir)>0&&snprintf(bank,sizeof bank,"%s/current.bank",dir)>0&&snprintf(builder,sizeof builder,"%s/current.builder",dir)>0);
  CHECK358(snprintf(before,sizeof before,"%s/before.bank",dir)>0&&snprintf(after,sizeof after,"%s/after.bank",dir)>0);}};
void emit(const files& q){f::data d{};b::write(q.control,f::predict(f::literal(),d,19,{1,3,1}).best,d);b::write(q.source[0],f::literal(),d);b::write(q.outside[0],f::outside_donor(),d);
 auto flat=d;flat.flat=true;b::write(q.source[1],f::literal(),flat);b::write(q.outside[1],f::outside_donor(),flat);
 b::write(q.source[2],f::marked_survivor(),d);b::write(q.best[0],prot::predict(f::literal(),d,prot::mixed(),19,{1,3,1}).best,d);
 prot::binding pure{};pure.add(5);b::write(q.best[1],prot::predict(f::marked_survivor(),d,pure,19,{1,3,1}).best,d);}
l::workspace_options options(storage_backend storage=storage_backend::chain){auto out=p::options(storage);out.aggregate_bytes=1024*f::mib;
 out.controller_bytes=out.seed_bytes=out.working_bytes=out.score_bytes=out.merge_bytes=out.output_bytes=16*f::mib;return out;}
rs_local_spr_search_limits limits(unsigned starts=1,unsigned sweeps=3){rs_local_spr_search_limits out{};out.starts=starts;out.max_sweeps=sweeps;out.perturbations=1;out.max_keys=128;out.max_donors=8;out.local.kernel.work.max_work=1000000000;return out;}
uint64_t members(const rs_fold& fold,uint64_t id){uint64_t result{},leaf{};auto cursor=fold.begin_clade(id);while(fold.next_clade(cursor,leaf)){CHECK358(leaf<32);result|=uint64_t{1}<<leaf;}return result;}
uint64_t cut(const rs_fold& fold,uint64_t set){uint64_t result=f::none;for(uint64_t id=0;id<fold.node_count();++id)if(members(fold,id)==set){CHECK358(result==f::none);result=id;}CHECK358(result!=f::none&&result!=fold.root());return result;}
l::rs_part_bank_stats stats(l::workspace& w,l::rs_part_bank_handle bank){l::rs_part_bank_stats out{};error e{};CHECK358(w.inspect_rs_part_bank(bank,out,e));return out;}
void same_bank(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& c){CHECK358(a.version==c.version&&a.donor_count==c.donor_count&&a.anchor_cut==c.anchor_cut&&a.family.seed_score==c.family.seed_score&&a.family.seed_ua_score==c.family.seed_ua_score&&a.family.derivations==c.family.derivations&&a.cursor_available==c.cursor_available&&a.next_rng_state==c.next_rng_state&&a.lineage_rounds==c.lineage_rounds);}
void save_bank(l::workspace& w,l::rs_part_bank_handle bank,const char* path){l::resident_rs_part_bank_checkpoint_report r{};error e{};CHECK358(w.checkpoint_rs_part_bank(bank,path,{},r,e)&&r.completed&&r.published);}
void identical_files(const char* a,const char* c){FILE* x=fopen(a,"rb"),*y=fopen(c,"rb");CHECK358(x&&y);unsigned char one[4096]{},two[4096]{};
 for(;;){const auto n=fread(one,1,sizeof one,x),m=fread(two,1,sizeof two,y);CHECK358(n==m&&!memcmp(one,two,n));if(!n)break;}CHECK358(!ferror(x)&&!ferror(y)&&!fclose(x)&&!fclose(y));}
struct setup {l::rs_fold_handle source{};l::rs_part_bank_handle bank{};l::rs_conditional_chart_builder_handle builder{};l::rs_conditional_chart_session_handle old{};
 l::resident_rs_conditional_session_report history{};l::rs_conditional_accumulation_info stream{};uint64_t marked[4]{},port_count{};rs_conditional_port_role roles[4]{};f::tree carrier{};f::data data{};bool strict{};};
setup begin(l::workspace& w,const files& q,unsigned kind=0,bool optimal=false,uint64_t optional=3,uint64_t ceiling=64,bool strict=false){setup s{};s.strict=strict;s.data.flat=kind==1;s.carrier=kind==2?f::marked_survivor():f::literal();error e{};
 s.source=p::load(w,"carrier",q.source[kind]);const auto donor=p::load(w,"donor",optimal?q.best[kind==2?1:0]:q.outside[kind==1?1:0]);const auto* source=w.rs_fold_view(s.source,e);CHECK358(source);
 rs_part_family_limits policy{};policy.max_sources=ceiling;policy.kernel.work.max_work=1000000000;l::resident_rs_part_bank_report begun{};
 CHECK358(w.begin_rs_part_bank("bank",s.source,{p::text("descent358-leaf-022"),2},policy,strict?l::rs_part_bank_mode::strict:l::rs_part_bank_mode::partitioned,s.bank,begun,e));
 l::resident_rs_part_bank_chart_add_report added{};CHECK358(w.add_rs_part_bank_chart(s.bank,donor,32,32,{},added,e)&&added.published&&added.source_added&&w.drop_rs_fold(donor,e));
 s.marked[0]=f::a_anchor;s.marked[1]=f::a_part;s.port_count=2;if(optional){s.marked[s.port_count]=optional;s.roles[s.port_count++]=rs_conditional_port_role::optional;}
 s.marked[s.port_count++]=f::b_anchor;rs_conditional_port_spec plan[4]{};for(unsigned i=0;i<s.port_count;++i)plan[i]={cut(*source,s.marked[i]),s.roles[i]};
 l::resident_rs_conditional_builder_report built{};const bool ok=w.begin_rs_conditional_chart_builder("builder",s.bank,plan,s.port_count,{optional?2u:6u,7},policy,s.builder,built,e);
 if(!ok)fprintf(stderr,"protected360_workspace builder setup code=%u: %s\n",unsigned(e.code),e.message?e.message:"");CHECK358(ok);
 CHECK358(w.begin_rs_conditional_chart_search("old",s.builder,{},s.old,s.history,e));
 if(optimal){CHECK358(s.history.progress.phase==rs_chart_session_phase::paused&&s.history.progress.search.lower_bound<s.history.progress.search.upper_bound&&s.history.progress.search.upper_bound==b::score(s.carrier,s.data).total);}
 l::resident_rs_conditional_accumulation_report configured{};CHECK358(w.begin_rs_conditional_chart_accumulation(s.builder,123,1,{6,6},{},configured,e));
 CHECK358(w.inspect_rs_conditional_chart_accumulation(s.builder,s.stream,e));return s;}
prot::binding marks(const setup& s){prot::binding out{};for(unsigned i=0;i<s.port_count;++i)out.add(s.marked[i]);out.add(f::primary);if(s.strict){out.add(uint64_t{1}<<22);out.add(uint64_t{1}<<23);}return out;}
f::model oracle(const setup& s,const f::tree& t,uint64_t seed,b::model_limits limits){return prot::predict(t,s.data,marks(s),seed,limits);}
void old_history(l::workspace& w,const setup& s){l::resident_rs_conditional_session_report now{};l::rs_conditional_accumulation_info stream{};error e{};
 CHECK358(w.inspect_rs_conditional_chart_session(s.old,now,e)&&now.progress.phase==s.history.progress.phase&&now.progress.version==s.history.progress.version&&now.progress.work==s.history.progress.work&&now.progress.prefixes_completed==s.history.progress.prefixes_completed&&now.progress.search.upper_bound==s.history.progress.search.upper_bound);
 CHECK358(w.inspect_rs_conditional_chart_accumulation(s.builder,stream,e)&&stream.stream.next_rng_state==s.stream.stream.next_rng_state&&stream.stream.work==s.stream.stream.work&&stream.stream.batches_committed==s.stream.stream.batches_committed&&stream.stream.sources_committed==s.stream.stream.sources_committed);}
void verify_plan(l::workspace& w,const setup& s,const rs_fold& carrier){rs_conditional_chart_metrics owner{};error e{};CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,owner,e)&&owner.owner.ports==s.port_count);
 for(unsigned i=0;i<s.port_count;++i){rs_conditional_port_metrics port{};CHECK358(w.inspect_rs_conditional_chart_builder_port(s.builder,i,port,e));
  CHECK358(port.ordinal==i&&port.role==s.roles[i]&&members(carrier,port.carrier_cut)==s.marked[i]&&port.carrier_cut==cut(carrier,s.marked[i]));
  const auto parent=i==1?uint64_t{0}:(i==2&&s.port_count==4)?uint64_t{1}:f::none;CHECK358(port.parent==parent&&port.depth==(parent==f::none?1u:parent==0?2u:3u));++remapped;}}
void context(l::workspace& w,l::rs_fold_handle source,const f::tree& expected,const f::data& data,bool second){error e{};const auto* actual=w.rs_fold_view(source,e);CHECK358(actual);const auto selected=f::select(expected,second);
 memory_budget owner{64*f::mib},query{64*f::mib};{rs_context value{};rs_context_metrics r{};CHECK358(value.initialize(*actual,cut(*actual,second?f::b_part:f::a_part),owner,query,{},r,e)&&r.prepared);
  const auto total=b::score(expected,data);CHECK358(r.baseline_total==total.total&&r.identity_total==total.total&&r.baseline_ua==total.ua);
  for(uint64_t i=0;i<value.row_count();++i){const auto* row=value.row(i);CHECK358(row&&row->representative_site);const auto p=data.pattern(row->representative_site-1);const auto truth=f::outside_boundary(selected,data,p);const auto inside=b::states(selected,data,p,selected.part);
   for(unsigned state=0;state<4;++state)CHECK358(row->outside[state]==truth.outside.state[state]&&row->incoming[state]==truth.incoming.state[state]&&row->identity_inside[state]==inside.state[state]);}}
 CHECK358(!owner.current()&&!query.current());}
struct outcome {l::rs_fold_handle point{};l::resident_rs_locus_round_report r{};rs_local_spr_outcome status{};error failure{};uint64_t allocations{};bool hit{};};
outcome invoke(l::workspace& w,const setup& s,l::rs_fold_handle source,bool second,uint64_t seed,rs_local_spr_search_limits policy,const char* name,uint64_t fault=0){outcome out{};error e{};
 CHECK358(!armed);allocation_calls=0;allocation_target=fault;allocation_hit=false;armed=true;
 out.status=w.create_rs_locus_round_protected(name,source,s.builder,{p::text(second?"descent358-leaf-007":"descent358-leaf-000"),7},second?1:0,seed,policy,out.point,out.r,e);
 armed=false;out.failure=e;out.allocations=allocation_calls;out.hit=allocation_hit;++rounds;
 if(out.status==rs_local_spr_outcome::unavailable)fprintf(stderr,"protected360_workspace stopped phase=%s code=%u reason=%s work=%llu search=%llu map=%llu rebase=%llu refresh=%llu final=%llu\n",b::phase,unsigned(e.code),e.message?e.message:"",(unsigned long long)out.r.work,(unsigned long long)out.r.search.work,(unsigned long long)out.r.mapping_work,(unsigned long long)out.r.rebase_work,(unsigned long long)out.r.builder_refresh_work,(unsigned long long)out.r.final_work);
 CHECK358(out.r.work<=policy.local.kernel.work.max_work);CHECK358(out.r.work==out.r.search.work+out.r.mapping_work+out.r.rebase_work+out.r.builder_refresh_work+out.r.final_work);
 return out;}
void published(l::workspace& w,const setup& s,const outcome& out,const f::model& truth,uint64_t before_version,uint64_t before_donors,uint64_t builder_version){error e{};const auto& r=out.r;
 CHECK358(out.status==(truth.complete?rs_local_spr_outcome::complete:rs_local_spr_outcome::retained_incomplete)&&r.search.published&&r.search.domains_committed&&out.point.generation&&r.final_verification.completed);
 CHECK358(r.search.optimization.strict_steps==truth.steps&&r.search.optimization.moves_scored==truth.moves&&r.search.optimization.sweeps_completed==truth.sweeps&&r.search.optimization.donors==truth.donor_count);
 CHECK358(r.search.optimization.completed==truth.complete&&r.search.next_rng_state==truth.rng&&r.search.attempted_rng_state==truth.rng&&r.final_verification.score==truth.optimum.total&&r.final_verification.ua_score==truth.optimum.ua);
 const auto* point=w.rs_fold_view(out.point,e);CHECK358(point);b::verify(*point,truth.best,s.data);
 prot::protection(r.search.preparation.protection);prot::protection(r.search.optimization.protection);
 const auto literal=b::read(*point);CHECK358(prot::preserves(literal,marks(s)));
 const auto* source=w.rs_fold_view(r.search.source,e);CHECK358(source);auto initial=f::select(b::read(*source),r.search.slot==1);const auto eligible=prot::enumerate(initial,marks(s));CHECK358(r.search.preparation.moves==eligible.raw&&r.search.preparation.protection.initial_eligible_moves==eligible.count);
 const auto binding=marks(s);const auto& protection=r.search.preparation.protection;CHECK358(protection.requested==binding.count&&protection.unique==prot::unique(binding)&&protection.relevant==prot::relevant(initial,binding)&&protection.trivial==protection.unique-protection.relevant);
 CHECK358(binding.count==s.port_count+1+uint64_t(s.strict?2:0));const auto after=stats(w,s.bank);rs_conditional_chart_metrics builder{};CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,builder,e));
 const bool adopted=truth.optimum.total<truth.seed.total;CHECK358(r.adopted==adopted&&r.context_rebuilt==adopted&&r.plan_remapped==adopted&&r.old_carrier_retained==adopted);
 CHECK358(r.logical_sources_added==r.search.donors_published+uint64_t(adopted)&&after.donor_count==before_donors+r.logical_sources_added&&after.version==before_version+r.logical_sources_added);
 CHECK358(builder.owner.donors==after.donor_count&&builder.owner.version==builder_version+r.logical_sources_added&&r.search.after.version==after.version&&r.search.after.donor_count==after.donor_count&&r.search.update.update.after.version==builder.owner.version);
 if(adopted){CHECK358(r.rebase_preparation.prepared&&r.rebase_preparation.seed_verified&&r.builder_refresh.update.completed&&r.marked_ports==s.port_count&&members(*point,r.rebased_cut)==f::primary&&after.anchor_cut==r.rebased_cut);
  CHECK358(after.family.seed_score==truth.optimum.total&&after.family.seed_ua_score==truth.optimum.ua&&r.rebase_work&&r.builder_refresh_work);++adoptions;}
 else{CHECK358(r.rebased_cut==f::none&&!r.marked_ports&&!r.mapping_work&&!r.rebase_work&&!r.builder_refresh_work&&!r.rebase_preparation.prepared);++ties;}
 if(!truth.complete)++incomplete;verify_plan(w,s,*point);old_history(w,s);}
void failed(l::workspace& w,const setup& s,const outcome& out,const l::rs_part_bank_stats& before,const rs_conditional_chart_metrics& builder){error e{};
 CHECK358(out.status==rs_local_spr_outcome::unavailable&&!out.point.generation&&!out.r.search.published&&!out.r.search.domains_committed&&!out.r.adopted&&!out.r.context_rebuilt&&!out.r.plan_remapped&&!out.r.old_carrier_retained&&!out.r.logical_sources_added);
 CHECK358(out.r.search.next_rng_state==out.r.search.initial_rng_state);same_bank(before,stats(w,s.bank));rs_conditional_chart_metrics after{};CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,after,e)&&after.owner.version==builder.owner.version&&after.owner.donors==builder.owner.donors&&after.owner.ports==builder.owner.ports);
 old_history(w,s);++rollbacks;late_failures+=out.r.rebase_work||out.r.builder_refresh_work||out.r.final_work;allocation_failures+=out.hit;}
void finish(l::workspace& w,const setup& s,const files& q,const l::rs_fold_handle* points,unsigned count,bool persist=false){error e{};
 if(persist){save_bank(w,s.bank,q.bank);l::resident_rs_conditional_persistence_report r{};CHECK358(w.checkpoint_rs_conditional_chart_builder(s.builder,q.builder,{},r,e)&&r.persistence.published);}
 CHECK358(w.drop_rs_fold(s.source,e)&&w.drop_rs_conditional_chart_builder(s.builder,e)&&w.retire_rs_part_bank(s.bank,e));
 for(unsigned i=0;i<count;++i){const auto* point=w.rs_fold_view(points[i],e);CHECK358(point);b::observations(*point,s.carrier,s.data);l::resident_rs_checkpoint_report r{};CHECK358(w.rs_checkpoint(points[i],q.point,{},r,e)&&r.checkpoint.verified&&r.checkpoint.published);
  CHECK358(w.drop_rs_fold(points[i],e));const auto loaded=p::load(w,"reload",q.point);const auto* fresh=w.rs_fold_view(loaded,e);CHECK358(fresh);b::observations(*fresh,s.carrier,s.data);CHECK358(w.drop_rs_fold(loaded,e)&&!unlink(q.point));++retired;}
 l::rs_fold_handle old{};l::resident_rs_conditional_session_report r{};CHECK358(w.finish_rs_conditional_chart_session("old_seed",s.old,old,r,e));const auto* point=w.rs_fold_view(old,e);CHECK358(point);b::verify(*point,s.carrier,s.data);
 CHECK358(w.drop_rs_conditional_chart_session(s.old,e)&&w.drop_rs_fold(old,e));l::workspace_snapshot snapshot{};CHECK358(w.list_objects(snapshot,e)&&!w.object_count()&&!snapshot.has_part_bank&&!snapshot.private_owned_bytes&&!snapshot.private_reserved_bytes);}
void chain(const files& q,storage_backend storage){b::phase="A strict adoption then fresh B changed-O round";memory_budget memory{128*f::mib};
 {l::workspace w{memory,options(storage)};auto s=begin(w,q,0,false,3,64,storage==storage_backend::cdra);const auto before=stats(w,s.bank);rs_conditional_chart_metrics builder{};error e{};CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,builder,e));
  context(w,s.source,s.carrier,s.data,true);const auto a=oracle(s,s.carrier,19,{1,3,1});const auto first=invoke(w,s,s.source,false,19,limits(),"A");published(w,s,first,a,before.version,before.donor_count,builder.owner.version);
  context(w,first.point,a.best,s.data,true);const auto old_b=f::select(s.carrier,true),new_b=f::select(a.best,true);unsigned differences{};
  for(unsigned p=0;p<b::patterns;++p){const auto old=f::outside_boundary(old_b,s.data,p),fresh=f::outside_boundary(new_b,s.data,p);for(unsigned state=0;state<4;++state)differences+=old.outside.state[state]!=fresh.outside.state[state];}CHECK358(differences);++changed_outside;
  const auto current=stats(w,s.bank);CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,builder,e));const auto stale=invoke(w,s,s.source,false,29,limits(),"stale");failed(w,s,stale,current,builder);
  const auto expected=oracle(s,new_b,73,{3,3,1});const auto second=invoke(w,s,first.point,true,73,limits(3),"B");published(w,s,second,expected,current.version,current.donor_count,builder.owner.version);
  const l::rs_fold_handle points[]{first.point,second.point};finish(w,s,q,points,2,true);CHECK358(!unlink(q.bank)&&!unlink(q.builder));}
 CHECK358(!memory.current());}
void discarded(const files& q){b::phase="zero donor cap never rescues provisional strict candidate";memory_budget memory{128*f::mib};
 {l::workspace w{memory,options()};auto s=begin(w,q);const auto before=stats(w,s.bank);rs_conditional_chart_metrics owner{};error e{};CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,owner,e));
  auto policy=limits();policy.max_donors=0;const auto result=invoke(w,s,s.source,false,19,policy,"seed");
  CHECK358(result.status==rs_local_spr_outcome::retained_incomplete&&result.r.search.published&&!result.r.adopted&&result.r.search.optimization.retained_is_seed&&!result.r.search.donors_published&&!result.r.logical_sources_added&&result.r.final_verification.completed);
  const auto* point=w.rs_fold_view(result.point,e);const auto* source=w.rs_fold_view(s.source,e);CHECK358(point&&source&&point->shares_backing(*source));b::verify(*point,s.carrier,s.data);same_bank(before,stats(w,s.bank));old_history(w,s);++incomplete;const l::rs_fold_handle points[]{result.point};finish(w,s,q,points,1);}
 CHECK358(!memory.current());}
void special(const files& q,unsigned mode){b::phase="tie, incomplete checkpoint, optional remap and old-slot ceiling";memory_budget memory{128*f::mib};
 {l::workspace w{memory,options()};const bool optional_missing=mode==2,marked=mode==3,quota=mode==4,flat=mode==0;
  auto s=begin(w,q,flat?1:marked?2:0,optional_missing||marked||quota,optional_missing?3:marked?5:3,quota?2:64);
  const auto before=stats(w,s.bank);rs_conditional_chart_metrics builder{};error e{};CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,builder,e));auto policy=limits(mode==0||mode==2?3:1,mode==1?1:3);
  const auto truth=oracle(s,s.carrier,19,{unsigned(policy.starts),unsigned(policy.max_sweeps),1});const auto result=invoke(w,s,s.source,false,19,policy,"result");
  if(optional_missing){CHECK358(result.status!=rs_local_spr_outcome::unavailable);}
  {published(w,s,result,truth,before.version,before.donor_count,builder.owner.version);if(flat){const auto* a=w.rs_fold_view(s.source,e),*z=w.rs_fold_view(result.point,e);CHECK358(a&&z&&z->shares_backing(*a)&&!result.r.adopted&&result.r.search.donors_published>0);}
   if(quota){CHECK358(stats(w,s.bank).donor_count==2&&result.r.search.donors_published==0&&result.r.search.whole_duplicates==1);const auto capped_before=stats(w,s.bank);CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,builder,e));
    const auto denied=invoke(w,s,result.point,false,91,limits(),"full");failed(w,s,denied,capped_before,builder);CHECK358(!denied.r.search.optimization.starts_attempted&&denied.failure.code==errc::resource_limit);++quota_checks;}
   const l::rs_fold_handle points[]{result.point};finish(w,s,q,points,1);}
}
 CHECK358(!memory.current());}
struct measured {uint64_t work{},allocations{},rebase{},refresh{},final{};bool published{};};
measured failure_case(const files& q,uint64_t fault,uint64_t work,bool cancel=false){b::phase="coupled cold-rebase late WORK/cancel/allocation rollback";memory_budget memory{128*f::mib};measured result{};
 {l::workspace w{memory,options()};auto s=begin(w,q);error e{};const auto before=stats(w,s.bank);rs_conditional_chart_metrics owner{};CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,owner,e));
  save_bank(w,s.bank,q.before);auto policy=limits(3);policy.local.kernel.work.max_work=work;ogi::stop_source stop{};if(cancel){CHECK358(stop.request_stop());policy.local.kernel.cancellation=stop.get_token();}
  const auto observed=invoke(w,s,s.source,false,73,policy,"candidate",fault);if(cancel)CHECK358(observed.status==rs_local_spr_outcome::unavailable);result={observed.r.work,observed.allocations,observed.r.rebase_work,observed.r.builder_refresh_work,observed.r.final_work,observed.r.search.published};
  if(observed.status==rs_local_spr_outcome::unavailable){failed(w,s,observed,before,owner);save_bank(w,s.bank,q.after);identical_files(q.before,q.after);CHECK358(!unlink(q.after));finish(w,s,q,nullptr,0);}
  else{CHECK358(observed.r.search.published&&observed.r.final_verification.completed);const auto* point=w.rs_fold_view(observed.point,e);CHECK358(point);b::observations(*point,s.carrier,s.data);
   const auto truth=oracle(s,s.carrier,73,{3,3,1});auto retained=s.carrier;auto expected=b::score(retained,s.data);uint64_t checkpoint_rng=73;bool prefix_ended{};
   for(unsigned i=0;i<3;++i){if(observed.r.search.optimization.start[i].verified){CHECK358(!prefix_ended);const auto& candidate=truth.starts[i];checkpoint_rng=candidate.next;
     if(candidate.value.total<expected.total){retained=candidate.endpoint;expected=candidate.value;}}
    else prefix_ended=true;}
   b::verify(*point,retained,s.data);CHECK358(observed.r.search.next_rng_state==checkpoint_rng&&observed.r.search.optimization.next_rng_state==checkpoint_rng);
   CHECK358(expected.total==observed.r.final_verification.score&&expected.ua==observed.r.final_verification.ua_score&&observed.r.adopted==(expected.total<b::score(s.carrier,s.data).total));
   const l::rs_fold_handle points[]{observed.point};finish(w,s,q,points,1);}
  CHECK358(!unlink(q.before));}
 CHECK358(!memory.current()&&!armed);return result;}
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){if(armed){++allocation_calls;if(allocation_target&&allocation_calls==allocation_target){allocation_hit=true;return nullptr;}}return __real_malloc(bytes);}
int main(int argc,char** argv){if(argc==3&&!strcmp(argv[1],"--emit")){files q{argv[2]};emit(q);return 0;}CHECK358(argc==1);f::literal_controls();
 char dir[]="/tmp/ogi-protected360_workspace-XXXXXX";CHECK358(mkdtemp(dir));files q{dir};emit(q);chain(q,storage_backend::chain);chain(q,storage_backend::cdra);for(unsigned i=0;i<5;++i)special(q,i);discarded(q);
 const auto full=failure_case(q,0,1000000000);CHECK358(full.work>1&&full.allocations);const auto short_work=failure_case(q,0,full.work-1);CHECK358(short_work.work<=full.work-1&&!short_work.published&&(short_work.rebase||short_work.refresh||short_work.final));const auto no_work=failure_case(q,0,0);CHECK358(!no_work.published&&!no_work.work);failure_case(q,0,1000000000,true);
 const auto prefix=full.allocations<24?full.allocations:24;for(uint64_t i=1;i<=prefix;++i)failure_case(q,i,1000000000);
 const auto start=full.allocations>24?full.allocations-23:prefix+1;for(uint64_t i=start;i<=full.allocations;++i)if(i>prefix)failure_case(q,i,1000000000);failure_case(q,full.allocations+1,1000000000);
 CHECK358(adoptions&&ties&&incomplete&&rollbacks&&late_failures&&allocation_failures&&changed_outside==2&&quota_checks==1&&remapped&&retired);
 printf("protected360_workspace PASS rounds=%llu adopted=%llu ties=%llu incomplete=%llu rollback=%llu late=%llu allocation_failures=%llu changedO=%llu remapped=%llu retired=%llu quota=%llu artifacts=%s\n",(unsigned long long)rounds,(unsigned long long)adoptions,(unsigned long long)ties,(unsigned long long)incomplete,(unsigned long long)rollbacks,(unsigned long long)late_failures,(unsigned long long)allocation_failures,(unsigned long long)changed_outside,(unsigned long long)remapped,(unsigned long long)retired,(unsigned long long)quota_checks,dir);}
