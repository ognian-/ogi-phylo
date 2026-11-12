#include "fixture.hpp"
namespace t=prep376;namespace fault=app370_fault;using namespace ogi_phylo;
namespace {
void unchanged(t::fixture& f,const rs_local_domain_metrics& before){t::old::canonical(before,t::inspect(f.owner));t::verify(f);}
void close_if_open(t::fixture& f){if(t::prepared(f.owner).open)t::discard(f);A376(!f.memory.context.current()&&!f.memory.scratch.current());}
void same_progress(const rs_local_prepared_metrics& a,const rs_local_prepared_metrics& b){t::same_live(a,b);
 A376(a.work==b.work&&a.preparation_work==b.preparation_work&&a.search_work==b.search_work&&a.staging_work==b.staging_work&&a.verification_work==b.verification_work&&a.control_work==b.control_work&&a.copy_bytes==b.copy_bytes);
 A376(a.active_start==b.active_start&&a.node_class_cells==b.node_class_cells&&a.edge_class_cells==b.edge_class_cells&&a.active_classes==b.active_classes&&a.invariant_classes==b.invariant_classes&&a.tiles==b.tiles);
 A376(a.open==b.open&&a.attempted==b.attempted&&a.published==b.published&&a.adopted==b.adopted&&a.cancelled==b.cancelled);
 const auto& x=a.summary;const auto& y=b.summary;A376(x.attempts==y.attempts&&x.finished==y.finished&&x.failures==y.failures&&x.discards==y.discards&&x.adoptions==y.adoptions&&x.work==y.work&&x.candidates_scored==y.candidates_scored&&x.seed_evaluations==y.seed_evaluations&&x.starts_started==y.starts_started&&x.starts_completed==y.starts_completed&&x.accepted_nni==y.accepted_nni&&x.accepted_spr==y.accepted_spr&&x.retained==y.retained);
}
void invalid(){for(unsigned mode=0;mode<17;++mode){t::fixture f{};const auto before=t::inspect(f.owner);auto declarations=t::declarations();auto limits=t::limits();size_t count=1;uint64_t port=0;const rs_local_prepared_start* rows=declarations.rows;
  if(mode<4)declarations.rows[0].kind=static_cast<rs_local_refinement_seed_kind>(mode==3?6:mode+1);
  if(mode==4)declarations.rows[0].generator_seed=1;if(mode==5)declarations.rows[0].generator_depth=1;
  if(mode==6)declarations.rows[0]={rs_local_refinement_seed_kind::independent,7,1};
  if(mode==7)declarations.rows[0]={rs_local_refinement_seed_kind::perturbed,7,0};
  if(mode==8)declarations.rows[0]={rs_local_refinement_seed_kind::perturbed,7,65};
  if(mode==9)count=0;if(mode==10){count=1;rows=nullptr;}if(mode==11)port=UINT64_MAX;
  if(mode==12)limits.max_neighborhoods=0;if(mode==13)limits.max_neighborhoods=513;
  if(mode==14)limits.max_spr_escapes=129;if(mode==15)limits.retain=0;if(mode==16)limits.retain=17;
  rs_local_prepared_metrics m{};error e{};A376(!f.owner.begin_prepared_refinement(t::basis(f.owner),port,rows,count,limits,m,e)&&e.code!=errc::none&&!m.open&&!m.published&&!m.adopted);
  unchanged(f,before);A376(!f.memory.context.current()&&!f.memory.scratch.current());}
 // Count nine uses a real nine-element buffer, so it is a range refusal and
 // cannot accidentally turn the fixture itself into an out-of-bounds test.
 t::fixture f{};rs_local_prepared_start rows[9]{};rs_local_prepared_metrics m{};error e{};const auto before=t::inspect(f.owner);
 A376(!f.owner.begin_prepared_refinement(t::basis(f.owner),0,rows,9,t::limits(),m,e)&&!m.open);unchanged(f,before);
}
void currentness_and_fences(const char* directory){t::fixture f{},foreign{};const rs_local_prepared_start start{};const auto before=t::inspect(f.owner);
 rs_local_prepared_metrics m{};error e{};A376(!f.owner.begin_prepared_refinement(t::basis(foreign.owner),0,&start,1,t::limits(),m,e)&&m.stale&&!m.work);unchanged(f,before);
 t::begin(f,&start,1);const auto good=t::basis(f.owner);f.retire();const auto live=t::prepared(f.owner);const auto live_domain=t::inspect(f.owner);auto stale=good;++stale.revision;
 for(unsigned mode=0;mode<4;++mode){rs_local_prepared_metrics rejected{};const auto bad=mode%2?stale:t::basis(foreign.owner);
  const auto out=mode<2?f.owner.advance_prepared_refinement(bad,1,t::calls(),rejected,e):f.owner.publish_prepared_refinement(bad,t::calls(),rejected,e);
  // Reports carry session-total counters, including the already spent begin.
  // An unadmitted stale/foreign operation preserves that exact progress.
  A376(out==rs_local_refinement_outcome::unavailable&&rejected.stale&&rejected.work==live.work&&!rejected.published);same_progress(rejected,live);const auto now=t::prepared(f.owner);
  A376(now.open);same_progress(now,live);t::old::canonical(live_domain,t::inspect(f.owner),true);}
 rs_local_prepared_metrics double_begin{};A376(!f.owner.begin_prepared_refinement(good,0,&start,1,t::limits(),double_begin,e));
 rs_local_domain_metrics acquisition{};A376(f.owner.advance(1,acquisition,e)==rs_local_spr_outcome::unavailable);
 rs_local_refinement_metrics old{};A376(f.owner.refine_part(good,0,{},t::old::limits(),old,e)==rs_local_refinement_outcome::unavailable&&!old.published);
 rs_chart_session_limits query{};query.family=t::old::family();rs_local_query_metrics qm{};A376(f.owner.query_and_adopt(good,query,qm,e)==rs_scaffold_outcome::unavailable&&!qm.published);
 char path[1024]{};t::old::path(path,directory,"open-checkpoint-must-not-exist.bin");t::io_roles io{};rs_local_domain_persistence_metrics pm{};
 A376(!f.owner.checkpoint(path,io.budgets(f.memory.scratch),io.io,t::persistence(),pm,e)&&!pm.published&&::access(path,F_OK)!=0&&io.empty());
 A376(t::prepared(f.owner).open&&t::basis(f.owner).revision==good.revision);t::step(f,good);const auto spent=t::inspect(f.owner).allowances.work_spent;
 const auto discarded=t::discard(f);A376(discarded.summary.discards==1&&discarded.summary.last.discarded&&!discarded.summary.last.published&&discarded.summary.last.work>=96);
 unchanged(f,before);A376(t::inspect(f.owner).allowances.work_spent>=spent&&!f.memory.context.current()&&!f.memory.scratch.current());
 const auto restart=t::begin(f,&start,1);A376(restart.work&&restart.preparation_work);t::step(f,t::basis(f.owner));t::discard(f);
}
void cancellation(){for(unsigned mode=0;mode<2;++mode){t::fixture f{};f.retire();const auto before=t::inspect(f.owner);const rs_local_prepared_start start{};ogi::stop_source stop{};error e{};rs_local_prepared_metrics m{};
  if(!mode){A376(stop.request_stop());A376(!f.owner.begin_prepared_refinement(t::basis(f.owner),0,&start,1,t::limits(),m,e,stop.get_token()));}
  else{t::begin(f,&start,1);const auto b=t::basis(f.owner);const auto prefix=t::step(f,b,1);const auto work_prefix=prefix.work;A376(stop.request_stop());
   A376(f.owner.advance_prepared_refinement(b,1,t::calls(),m,e,stop.get_token())==rs_local_refinement_outcome::unavailable&&m.work>=work_prefix&&m.cancelled);}
  A376(!m.open&&!m.published&&!m.adopted);unchanged(f,before);close_if_open(f);
  const auto attempts=t::prepared(f.owner).summary.attempts;const auto prior=t::inspect(f.owner).allowances.work_spent;
  t::begin(f,&start,1);t::step(f,t::basis(f.owner));t::discard(f);A376(t::prepared(f.owner).summary.attempts==attempts+1&&t::inspect(f.owner).allowances.work_spent>prior);}}
void small_trials_and_operation_work(){t::fixture f{false,false,3};const auto before=t::inspect(f.owner);const rs_local_prepared_start start{};
 t::begin(f,&start,1);const auto b=t::basis(f.owner);auto m=t::complete(f,b,512);A376(m.candidates_scored+m.seed_evaluations<=3&&m.start[0].stop==rs_local_refinement_stop::trial_limit);
 const auto spent=m.work,trials=m.candidates_scored+m.seed_evaluations;rs_local_prepared_metrics repeat{};error e{};
 A376(f.owner.advance_prepared_refinement(b,512,t::calls(),repeat,e)==rs_local_refinement_outcome::unavailable);const auto after=t::prepared(f.owner);A376(after.open&&after.work==spent&&after.candidates_scored+after.seed_evaluations==trials);same_progress(after,m);same_progress(repeat,m);
 if(after.retained){const auto closed=t::publish(f,b);t::accounting(before,closed,f);t::verify(f);}else t::discard(f);
 t::fixture open{};t::begin(open,&start,1);const auto current=t::prepared(open.owner);rs_local_prepared_metrics refused{};
 A376(open.owner.advance_prepared_refinement(t::basis(open.owner),1,t::calls(1),refused,e)==rs_local_refinement_outcome::unavailable);
 const auto still=t::prepared(open.owner);A376(still.open&&still.work==current.work&&still.candidates_scored==current.candidates_scored);t::discard(open);
}
enum class operation {begin,advance,publish};
fault::control invoke(t::fixture& f,operation op,uint64_t allocation,rs_local_prepared_metrics& m,bool corrupt_ua=false,uint64_t refuse_score=0){const rs_local_prepared_start start{};error e{};
 if(op!=operation::begin){t::begin(f,&start,1);if(op==operation::publish)A376(t::complete(f,t::basis(f.owner),512).completed);}
 fault::control inject{};inject.fail_allocation=allocation;inject.refuse_score=refuse_score;if(corrupt_ua)inject.change_ua_score=refuse_score;
 if(corrupt_ua)inject.refuse_score=0;fault::arm(inject);
 if(op==operation::begin)f.owner.begin_prepared_refinement(t::basis(f.owner),0,&start,1,t::limits(),m,e);
 if(op==operation::advance)f.owner.advance_prepared_refinement(t::basis(f.owner),1,t::calls(),m,e);
 if(op==operation::publish)f.owner.publish_prepared_refinement(t::basis(f.owner),t::calls(),m,e);
 return fault::disarm();}
void allocations_and_whole_gates(){uint64_t sampled{},score_refusals{};
 for(const auto op:{operation::begin,operation::advance,operation::publish}){t::fixture baseline{};baseline.retire();rs_local_prepared_metrics normal{};const auto observed=invoke(baseline,op,0,normal);A376(observed.allocations&&observed.allocations<=fault::event_limit);close_if_open(baseline);
  const uint64_t positions[]{1,(observed.allocations+1)/2,observed.allocations};for(unsigned i=0;i<3;++i){if(i&&positions[i]==positions[i-1])continue;t::fixture f{};f.retire();const auto before=t::inspect(f.owner);rs_local_prepared_metrics failed{};
   const auto trace=invoke(f,op,positions[i],failed);A376(trace.allocation_hit);++sampled;if(!failed.published)unchanged(f,before);A376(!failed.adopted||failed.published);close_if_open(f);}
  if(op==operation::publish){A376(observed.scores);for(uint64_t score=1;score<=observed.scores;++score)for(bool ua:{false,true}){t::fixture f{};f.retire();const auto before=t::inspect(f.owner);rs_local_prepared_metrics m{};
    invoke(f,op,0,m,ua,score);A376(!m.published&&!m.adopted&&!m.open);unchanged(f,before);close_if_open(f);++score_refusals;}}
 }
 // Public provider pressure is applied separately from malloc interception.
 uint64_t pressure{};for(unsigned role=0;role<8;++role){t::fixture f{};f.retire();memory_budget* roles[]{&f.memory.control,&f.memory.domain,&f.memory.observations,&f.memory.context,&f.memory.local,&f.memory.scratch,&f.memory.primary,&f.memory.alternate};
  error e{};const auto held=roles[role]->limit()-roles[role]->current();A376(roles[role]->charge(held,e));rs_local_prepared_metrics m{};const rs_local_prepared_start start{};
  const auto ok=f.owner.begin_prepared_refinement(t::basis(f.owner),0,&start,1,t::limits(),m,e);roles[role]->uncharge(held);if(!ok){++pressure;A376(!m.open&&!m.published);}close_if_open(f);}
 A376(pressure&&sampled&&score_refusals);::printf("App376 ORIGINAL refusal samples=%llu publication_whole_gate_refusals=%llu provider_pressure_failures=%llu\n",(unsigned long long)sampled,(unsigned long long)score_refusals,(unsigned long long)pressure);
}
}
int main(int argc,char** argv){A376(argc==2);t::phase="declaration-limits-and-currentness";invalid();t::phase="open-owner-fences-and-discard";currentness_and_fences(argv[1]);
 t::phase="cancel-and-charged-recovery";cancellation();t::phase="saved-smaller-trials-and-no-operation-refill";small_trials_and_operation_work();
 t::phase="allocation-role-pressure-and-fresh-whole-gate-rollback";allocations_and_whole_gates();::puts("App376 ORIGINAL refusals PASS");}
