#include "rs_local_descent_original_model.hpp"
#include <ogi_phylo/rs_local_spr_search.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <unistd.h>
using namespace ogi_phylo;namespace f=descent358;
namespace {
uint64_t searches{},complete{},capped{},donor_checks{},denials{},retained{},budget_stops{};
rs_local_spr_search_limits limits(unsigned starts=4,unsigned sweeps=3,unsigned perturbations=1){rs_local_spr_search_limits out{};
 out.starts=starts;out.max_sweeps=sweeps;out.perturbations=perturbations;out.max_keys=128;out.max_donors=16;out.local.kernel.work.max_work=1000000000;return out;}
struct prepared {
 memory_budget observations{512*f::mib},context_owner{128*f::mib},query{64*f::mib},owner{64*f::mib},scratch{16*f::mib};
 rs_fold source{};rs_context context{};rs_local_spr problem{};rs_local_spr_preparation_metrics preparation{};
 explicit prepared(const f::tree& t,const f::data& d,storage_backend backend=storage_backend::chain){f::initialize(source,observations,t,d,backend);
  uint64_t ids[f::old::max_nodes]{};f::old::coordinates(source,source.root(),t,t.root,ids);error e{};rs_context_metrics r{};
  CHECK358(context.initialize(source,ids[unsigned(t.part)],context_owner,query,{},r,e));
  CHECK358(problem.initialize(context,owner,scratch,{},preparation,e)&&preparation.prepared&&preparation.nodes==11&&preparation.moves==68);}
};
void collection(const rs_local_spr_collection& points,const rs_local_spr_search_metrics& r,const f::model& truth,const f::data& d,bool exact){error e{};
 CHECK358(points.usable()&&r.retained&&r.seed_verification.completed&&r.seed_verification.score==truth.seed.total&&r.seed_verification.ua_score==truth.seed.ua);
 CHECK358(points.donor_count()==r.donors&&r.donors<=truth.donor_count);
 for(uint64_t i=0;i<r.donors;++i){const auto* point=points.donor_at(i,e);CHECK358(point);f::verify(*point,truth.donors[i],d);++donor_checks;}
 CHECK358(!points.donor_at(r.donors,e));const auto* best=points.best_view(e);CHECK358(best);
 if(exact){CHECK358(r.donors==truth.donor_count&&r.best_donor==truth.best_donor&&r.score==truth.optimum.total&&r.ua_score==truth.optimum.ua);
   f::verify(*best,truth.best,d);}
 else{const auto topology=f::read(*best);const auto value=f::score(topology,d);CHECK358(value.total==r.score&&value.ua==r.ua_score);
   if(r.best_donor==f::none){f::verify(*best,f::literal(),d);CHECK358(r.retained_is_seed);}
   else{CHECK358(r.best_donor<r.donors);f::verify(*best,truth.donors[r.best_donor],d);}}
 CHECK358(r.improved==(r.score<truth.seed.total)&&r.retained_is_seed==(r.best_donor==f::none));
}
rs_local_spr_search_metrics run(prepared& p,const f::data& d,uint64_t seed,rs_local_spr_search_limits l,bool exact=true){
 const auto truth=f::predict(f::literal(),d,seed,{unsigned(l.starts),unsigned(l.max_sweeps),unsigned(l.perturbations)});
 memory_budget control{64*f::mib},output{128*f::mib};rs_local_spr_search_metrics r{};error e{};
 {rs_local_spr_collection points{};const auto result=rs_local_spr_multistart(p.problem,seed,control,{.memory=&output},l,points,r,e);++searches;
  CHECK358(r.work<=l.local.kernel.work.max_work&&r.prepared);CHECK358(result!=rs_local_spr_outcome::unavailable);
  collection(points,r,truth,d,exact);
  if(exact){CHECK358(result==(truth.complete?rs_local_spr_outcome::complete:rs_local_spr_outcome::retained_incomplete)&&r.completed==truth.complete);
    truth.complete?++complete:++capped;
    CHECK358(r.initial_rng_state==seed&&r.attempted_rng_state==truth.rng&&r.next_rng_state==truth.rng&&r.rng_draws==truth.draws);
    CHECK358(r.starts_attempted==l.starts&&r.starts_finished==l.starts&&r.start_duplicates==truth.start_duplicates&&r.endpoint_duplicates==truth.endpoint_duplicates);
    CHECK358(r.sweeps_attempted==truth.sweeps&&r.sweeps_completed==truth.sweeps&&r.moves_scored==truth.moves&&r.strict_steps==truth.steps&&r.plateaus==truth.plateaus);
    CHECK358(r.keys==truth.key_count&&r.endpoint_materializations==truth.materializations&&r.endpoint_verifications==truth.materializations);
    CHECK358(r.stop==(truth.complete?rs_local_spr_search_stop::none:rs_local_spr_search_stop::sweep_limit)&&r.stop_error.code==errc::none);
    for(unsigned i=0;i<l.starts;++i){const auto& a=r.start[i];const auto& b=truth.starts[i];
      CHECK358(a.ordinal==i&&a.attempted&&a.verified&&a.completed==b.completed&&a.plateau==b.plateau);
      CHECK358(a.start_duplicate==b.start_duplicate&&a.endpoint_duplicate==b.endpoint_duplicate&&a.duplicate_of==b.duplicate&&a.donor==b.donor);
      CHECK358(a.initial_rng_state==b.initial&&a.attempted_rng_state==b.attempted&&a.next_rng_state==b.next&&a.rng_draws==b.draws&&a.perturbations==b.perturbations);
      CHECK358(a.sweeps==b.sweeps&&a.moves_scored==b.moves&&a.strict_steps==b.steps&&a.contextual_total==b.value.total&&a.score==b.value.total&&a.ua_score==b.value.ua);
      CHECK358(a.stop==(b.completed?rs_local_spr_search_stop::none:rs_local_spr_search_stop::sweep_limit));}
  }else{CHECK358(result==rs_local_spr_outcome::retained_incomplete&&!r.completed);++budget_stops;
    uint64_t checkpoint=seed;for(unsigned i=0;i<r.starts_attempted&&i<16;++i)if(r.start[i].verified){checkpoint=r.start[i].next_rng_state;CHECK358(r.start[i].score==truth.starts[i].value.total);}
    CHECK358(r.next_rng_state==checkpoint);}
  CHECK358(r.seed_work<=r.work&&r.start_work<=r.work&&r.sweep_work<=r.work&&r.key_work<=r.work&&r.publication_work<=r.work);
  CHECK358(r.key_bytes<=r.key_peak_bytes&&r.key_peak_bytes<=control.peak()&&r.topology_rebuilds>=r.strict_steps);
  const auto count=points.donor_count();const auto* best=points.best_view(e);rs_local_spr_search_metrics denied{};
  CHECK358(rs_local_spr_multistart(p.problem,seed,control,{.memory=&output},l,points,denied,e)==rs_local_spr_outcome::unavailable);
  CHECK358(points.usable()&&points.donor_count()==count&&points.best_view(e)==best);++denials;
 }
 CHECK358(!control.current()&&!output.current()&&!control.scratch_current()&&!output.scratch_current());
 rs_local_spr_preparation_metrics unchanged{};CHECK358(p.problem.inspect(unchanged,e)&&unchanged.work==p.preparation.work&&unchanged.moves==68&&unchanged.nodes==11);
 return r;
}
void matrix(){f::phase="canonical multistart trajectories and exact endpoint/checkpoint collection";f::literal_controls();const auto t=f::literal();const f::data d{};
 {prepared p{t,d};const auto r=run(p,d,0,limits());CHECK358(r.start[0].strict_steps==2&&r.start[0].sweeps==3&&r.start[0].plateau);
  run(p,d,0,limits(5,3,0));const auto cap=run(p,d,0,limits(3,1,0));CHECK358(!cap.completed&&cap.starts_finished==3&&cap.start_duplicates==2&&cap.strict_steps==1&&cap.next_rng_state==0);
  auto wide=limits();wide.local.kernel.tile_classes=1;const auto width1=run(p,d,0,wide);wide.local.kernel.tile_classes=3;const auto width3=run(p,d,0,wide);CHECK358(width1.score==width3.score&&width1.next_rng_state==width3.next_rng_state);
  auto short_work=limits();short_work.local.kernel.work.max_work=r.work-1;run(p,d,0,short_work,false);
  // The held one-sweep consumer must still start from the original topology.
  memory_budget output{64*f::mib};{rs_fold point{};rs_local_spr_metrics once{};error e{};
    CHECK358(p.problem.sweep(point,{.memory=&output},{},once,e)==rs_local_spr_outcome::complete);
    CHECK358(once.score+14==f::score(t,d).total);const auto observed=f::read(point);f::observations(point,t,d);CHECK358(f::score(observed,d).total==once.score);}
  CHECK358(!output.current());}
 {prepared p{t,d,storage_backend::cdra};run(p,d,0,limits());}
 {auto flat=d;flat.flat=true;prepared p{t,flat,storage_backend::cdra};const uint64_t rejection_seed=uint64_t{}-0x9e3779b97f4a7c15ULL;
  const auto r=run(p,flat,rejection_seed,limits(8,3,2));CHECK358(r.rng_draws>14&&!r.improved&&r.retained_is_seed&&r.donors>1);
  auto identity=limits(1,3,0);identity.max_donors=0;const auto only=run(p,flat,0,identity);CHECK358(only.completed&&!only.donors);}
 {auto large=d;large.weights[0]=65537;prepared p{t,large};run(p,large,0,limits(1,3,0));}
}
void valid_stops(){f::phase="key/trial/donor valid stops retain only verified seed";const auto t=f::literal();const f::data d{};prepared p{t,d};
 for(unsigned mode=0;mode<4;++mode){auto l=limits();if(mode==0)l.max_keys=0;if(mode==1)l.max_keys=1;if(mode==2)l.local.max_trials=1;if(mode==3)l.max_donors=0;
  memory_budget control{64*f::mib},output{64*f::mib};{rs_local_spr_collection points{};rs_local_spr_search_metrics r{};error e{};
   CHECK358(rs_local_spr_multistart(p.problem,19,control,{.memory=&output},l,points,r,e)==rs_local_spr_outcome::retained_incomplete);
   CHECK358(points.usable()&&r.retained&&r.retained_is_seed&&!r.completed&&!r.improved&&!r.donors&&r.next_rng_state==19&&r.seed_verification.completed);
   CHECK358(r.stop==(mode<2?rs_local_spr_search_stop::key_limit:mode==2?rs_local_spr_search_stop::trial_limit:rs_local_spr_search_stop::donor_limit));
   f::verify(*points.best_view(e),t,d);++retained;}
  CHECK358(!control.current()&&!output.current());}
}
void admission(){f::phase="initial caps/aliases/overflow/control/cancel reject without collection";const auto t=f::literal();const f::data d{};prepared p{t,d};
 for(unsigned mode=0;mode<17;++mode){auto l=limits();memory_budget control{mode==14?0u:64*f::mib},output{64*f::mib};ogi::stop_source stop{};
  if(mode==0)l.starts=0;if(mode==1)l.starts=17;if(mode==2)l.max_sweeps=0;if(mode==3)l.max_sweeps=65;if(mode==4)l.perturbations=65;if(mode==5)l.max_donors=17;
  if(mode==6)l.local.max_nodes=10;if(mode==7)l.local.max_moves=67;if(mode==8)l.local.kernel.tile_classes=0;if(mode==9)l.local.kernel.tile_classes=65;
  if(mode==10)l.local.kernel.work.max_work=0;if(mode==11)l.max_keys=f::none;if(mode==12)l.local.kernel.max_classes=0;
  if(mode==15){CHECK358(stop.request_stop());l.local.kernel.cancellation=stop.get_token();}
  {rs_local_spr absent{};auto& problem=mode==16?absent:p.problem;rs_local_spr_collection points{};rs_local_spr_search_metrics r{};error e{};
   CHECK358(rs_local_spr_multistart(problem,0,control,{.memory=mode==13?&control:&output},l,points,r,e)==rs_local_spr_outcome::unavailable);
   CHECK358(!points.usable()&&!points.donor_count()&&!r.retained&&!r.completed);++denials;
   CHECK358(rs_local_spr_multistart(p.problem,0,control,{.memory=&output},limits(),points,r,e)==rs_local_spr_outcome::unavailable&&!points.usable());}
  CHECK358(!control.current()&&!output.current());}
}
void retirement(){f::phase="source/context/problem/collection wrapper retirement with provider domains alive";const auto t=f::literal();const f::data d{};const auto truth=f::predict(t,d,7,{4,3,1});
 memory_budget observations{512*f::mib},context_owner{128*f::mib},query{64*f::mib},owner{64*f::mib},scratch{16*f::mib},control{64*f::mib},output{128*f::mib};
 {rs_fold held{};
  {rs_local_spr_collection points{};
   {rs_local_spr problem{};
    {rs_fold source{};f::initialize(source,observations,t,d);uint64_t ids[f::old::max_nodes]{};f::old::coordinates(source,source.root(),t,t.root,ids);
     rs_context context{};rs_context_metrics r{};rs_local_spr_preparation_metrics prepared{};error e{};
     CHECK358(context.initialize(source,ids[unsigned(t.part)],context_owner,query,{},r,e)&&problem.initialize(context,owner,scratch,{},prepared,e));}
    rs_local_spr_search_metrics r{};error e{};CHECK358(rs_local_spr_multistart(problem,7,control,{.memory=&output},limits(),points,r,e)==rs_local_spr_outcome::complete);
    collection(points,r,truth,d,true);CHECK358(held.share_from(*points.best_view(e),e));}
   f::verify(held,truth.best,d);}
  f::verify(held,truth.best,d);++retained;
  char path[]="/tmp/ogi-descent358-owned-XXXXXX";const auto fd=mkstemp(path);CHECK358(fd>=0&&!close(fd)&&!unlink(path));
  memory_budget writer{65552},raw{128*f::mib},fold{128*f::mib};rs_checkpoint_metrics checkpoint{};error e{};
  CHECK358(held.checkpoint_native(path,{&writer,&raw,&fold,&query},{},checkpoint,e)&&checkpoint.completed&&checkpoint.verified&&checkpoint.published);
  CHECK358(checkpoint.reload_score.score==truth.optimum.total&&checkpoint.reload_score.ua_score==truth.optimum.ua&&!unlink(path));
  CHECK358(!writer.current()&&!raw.current()&&!fold.current()&&!query.current());}
 CHECK358(!observations.current()&&!context_owner.current()&&!query.current()&&!owner.current()&&!scratch.current()&&!control.current()&&!output.current());
}
void no_eligible(){f::phase="one-leaf local problem has no perturbation draws and complete identity-only collection";const auto t=f::literal();const f::data d{};
 memory_budget observations{128*f::mib},context_owner{64*f::mib},query{64*f::mib},owner{64*f::mib},scratch{16*f::mib},control{64*f::mib},output{64*f::mib};
 {rs_fold source{};f::initialize(source,observations,t,d);uint64_t ids[f::old::max_nodes]{};f::old::coordinates(source,source.root(),t,t.root,ids);rs_context context{};rs_context_metrics c{};error e{};
  CHECK358(context.initialize(source,ids[0],context_owner,query,{},c,e));rs_local_spr problem{};rs_local_spr_preparation_metrics p{};CHECK358(problem.initialize(context,owner,scratch,{},p,e)&&p.nodes==1&&!p.moves);
  auto policy=limits(3,1,64);policy.max_donors=0;policy.max_keys=1;rs_local_spr_collection points{};rs_local_spr_search_metrics r{};
  CHECK358(rs_local_spr_multistart(problem,73,control,{.memory=&output},policy,points,r,e)==rs_local_spr_outcome::complete);
  CHECK358(r.completed&&r.no_eligible&&r.retained_is_seed&&!r.donors&&!r.moves_scored&&!r.rng_draws&&r.next_rng_state==73&&r.attempted_rng_state==73);
  CHECK358(r.starts_finished==3&&r.start_duplicates==2&&r.endpoint_duplicates==3&&!r.endpoint_materializations&&!r.endpoint_verifications);
  for(unsigned i=0;i<3;++i)CHECK358(r.start[i].completed&&r.start[i].verified&&r.start[i].no_eligible&&!r.start[i].perturbations&&!r.start[i].rng_draws);
  f::verify(*points.best_view(e),t,d);++searches;++complete;}
 CHECK358(!observations.current()&&!context_owner.current()&&!query.current()&&!owner.current()&&!scratch.current()&&!control.current()&&!output.current());
}
}
int main(){matrix();valid_stops();admission();retirement();no_eligible();CHECK358(searches>=10&&complete&&capped&&donor_checks&&denials>=20&&retained>=5&&budget_stops);
 printf("descent358 native PASS searches=%llu complete=%llu capped=%llu donors=%llu denied=%llu retained=%llu workstops=%llu\n",(unsigned long long)searches,(unsigned long long)complete,(unsigned long long)capped,(unsigned long long)donor_checks,(unsigned long long)denials,(unsigned long long)retained,(unsigned long long)budget_stops);}
