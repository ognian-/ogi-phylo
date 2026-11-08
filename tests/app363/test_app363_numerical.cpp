#include "app363_numerical_original.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <initializer_list>
using namespace ogi_phylo;namespace q=app363;
namespace {
uint64_t candidates{},sweeps{},searches{},tails{},faults{},stops{},retirements{},byte_caps{},nominal_sweeps{},worker64_admissions{};
struct prepared {
 memory_budget backing{256*q::mib},boundary_owner{128*q::mib},query{64*q::mib},owner{64*q::mib},scratch{64*q::mib};
 rs_fold source{};rs_context boundary{};rs_local_spr problem{};rs_local_spr_preparation_metrics metrics{};uint64_t ids[q::old::max_nodes]{};
 prepared(const q::old::tree& t,const q::data& d,storage_backend backend=storage_backend::chain){q::initialize(source,backing,t,d,backend);q::old::coordinates(source,source.root(),t,t.root,ids);error e{};rs_context_metrics c{};
  REQUIRE363(boundary.initialize(source,ids[unsigned(t.part)],boundary_owner,query,{},c,e)&&c.prepared);
  const auto truth=q::score(t,d);REQUIRE363(c.baseline_total==truth.total&&c.baseline_ua==truth.ua);
  rs_local_spr_limits l{};l.kernel.tile_classes=64;REQUIRE363(problem.initialize(boundary,owner,scratch,l,metrics,e)&&metrics.prepared&&metrics.classes==q::patterns);
 }
};
struct truth {q::old::moves legal{};unsigned order[256]{};q::old::tree best{};q::objective seed{},optimum{};rs_local_spr_pair selected{};};
truth independent(const q::old::tree& t,const q::data& d,const uint64_t (&ids)[q::old::max_nodes]){truth out{};out.legal=q::old::enumerate(t);out.seed=out.optimum=q::score(t,d);out.best=t;
 for(unsigned i=0;i<out.legal.count;++i)out.order[i]=i;
 for(unsigned i=0;i<out.legal.count;++i)for(unsigned j=i+1;j<out.legal.count;++j){const auto a=out.legal.rows[out.order[i]],b=out.legal.rows[out.order[j]];if(ids[b.cut]<ids[a.cut]||(ids[b.cut]==ids[a.cut]&&ids[b.target]<ids[a.target])){const auto tmp=out.order[i];out.order[i]=out.order[j];out.order[j]=tmp;}}
 for(unsigned k=0;k<out.legal.count;++k){const auto p=out.legal.rows[out.order[k]];int bridge{};const auto trial=q::old::graft(t,q::old::residual(t,p.cut,bridge),p.cut,p.target);const auto v=q::score(trial,d);if(v.total<out.optimum.total){out.optimum=v;out.best=trial;out.selected={ids[p.cut],ids[p.target]};}}return out;
}
void all_candidates(prepared& a,const q::old::tree& t,const q::data& d,const truth& oracle){q::phase="all 67-pattern candidates and complete four-state context";bool large{},ambiguous{},weighted{};
 for(uint64_t i=0;i<a.boundary.row_count();++i){const auto* r=a.boundary.row(i);REQUIRE363(r&&r->representative_site);const auto p=d.pattern(r->representative_site-1);const auto outside=q::outside(t,d,p),incoming=q::incoming(t,d,p),inside=q::states(t,d,p,t.part);
  REQUIRE363(r->weight==d.weights[p]);for(unsigned s=0;s<4;++s)REQUIRE363(r->outside[s]==outside.state[s]&&r->incoming[s]==incoming.state[s]&&r->identity_inside[s]==inside.state[s]);large=large||q::minimum(incoming)>a.metrics.nodes;weighted=weighted||r->weight>1;for(unsigned leaf=0;leaf<t.leaves;++leaf){const auto mask=d.mask(leaf,p);ambiguous=ambiguous||bool(mask&(mask-1));}}
 REQUIRE363(large&&ambiguous&&weighted&&oracle.legal.stems);
 const auto owned=a.owner.current(),scratch=a.scratch.current(),alloc=a.owner.allocation_count()+a.scratch.allocation_count();error e{};
 for(unsigned k=0;k<oracle.legal.count;++k){const auto p=oracle.legal.rows[oracle.order[k]];rs_local_spr_pair actual{};REQUIRE363(a.problem.pair_at(k,actual,e)&&actual.cut==a.ids[p.cut]&&actual.target==a.ids[p.target]);int bridge{};const auto trial=q::old::graft(t,q::old::residual(t,p.cut,bridge),p.cut,p.target);const auto expected=q::score(trial,d);
  for(uint64_t width:{uint64_t{1},uint64_t{7},uint64_t{64}}){rs_context_limits l{};l.tile_classes=width;rs_local_spr_score_metrics r{};REQUIRE363(a.problem.score_pair(actual,l,r,e)&&r.completed&&r.classes_completed==q::patterns&&r.contextual_total==expected.total);++candidates;}}
 REQUIRE363(owned==a.owner.current()&&scratch==a.scratch.current()&&alloc==a.owner.allocation_count()+a.scratch.allocation_count());rs_local_spr_pair absent{};REQUIRE363(!a.problem.pair_at(oracle.legal.count,absent,e));
}
rs_local_spr_metrics sweep(prepared& a,const q::old::tree& t,const q::data& d,const truth& oracle,rs_local_spr_limits limits,uint64_t fault=0,bool expect_parallel=true){memory_budget output{64*q::mib};rs_local_spr_metrics r{};error e{};
 {rs_fold point{};q::arm(fault);const auto status=a.problem.sweep(point,{.memory=&output},limits,r,e);q::disarm();++sweeps;faults+=q::allocation_hit;REQUIRE363(r.work<=limits.kernel.work.max_work&&r.moves_scored<=limits.max_trials);q::execution(r.execution,r.work,limits.workers,expect_parallel&&status==rs_local_spr_outcome::complete&&limits.workers>1&&!fault&&!limits.kernel.cancellation.stop_possible()&&limits.kernel.work.max_work==1000000000&&limits.max_trials>1);
  // The completed serial contract charges one admission/control unit before
  // the named phase buckets. Emission and final verification are disjoint.
  const auto phase_work=r.seed_work+r.search_work+r.emit_work+r.verification_work;
  const auto admission_work=r.work?uint64_t{1}:uint64_t{0};
  if(r.work!=admission_work+phase_work)fprintf(stderr,"App363 sweep WORK workers=%u cap=%llu outcome=%u prepared=%u retained=%u total=%llu admission=%llu seed=%llu search=%llu emit=%llu verification=%llu planning=%llu kernel=%llu reduction=%llu\n",limits.workers,(unsigned long long)limits.kernel.work.max_work,unsigned(status),unsigned(r.prepared),unsigned(r.retained),(unsigned long long)r.work,(unsigned long long)admission_work,(unsigned long long)r.seed_work,(unsigned long long)r.search_work,(unsigned long long)r.emit_work,(unsigned long long)r.verification_work,(unsigned long long)r.execution.planning_work,(unsigned long long)r.execution.kernel_work,(unsigned long long)r.execution.reduction_work);
  REQUIRE363(r.work==admission_work+phase_work);
  if(status==rs_local_spr_outcome::complete){REQUIRE363(r.completed&&r.retained&&r.moves_scored==oracle.legal.count&&r.score==oracle.optimum.total&&r.ua_score==oracle.optimum.ua);q::verify(point,oracle.best,d);if(r.improved)REQUIRE363(r.selected.cut==oracle.selected.cut&&r.selected.target==oracle.selected.target);}
  else if(status==rs_local_spr_outcome::retained_incomplete){REQUIRE363(!r.completed&&r.retained&&r.retained_is_seed&&!r.improved&&r.score==oracle.seed.total&&r.ua_score==oracle.seed.ua);q::verify(point,t,d);++stops;}
  else{REQUIRE363(!point.usable()&&!r.retained&&!r.completed);++stops;}
  tails+=r.execution.serial_tail_tiles;
 }REQUIRE363(!output.current()&&!output.scratch_current());return r;
}
rs_local_spr_metrics nominal(prepared& a,const q::old::tree& t,const q::data& d,const truth& oracle,rs_local_spr_limits limits){const auto r=sweep(a,t,d,oracle,limits);REQUIRE363(r.outcome==rs_local_spr_outcome::complete&&r.completed&&r.retained);++nominal_sweeps;return r;}
void sweep_matrix(){const q::data data{};for(unsigned balanced=0;balanced<2;++balanced){const auto t=q::old::make_tree(balanced,8);prepared a{t,data,balanced?storage_backend::cdra:storage_backend::chain};const auto oracle=independent(t,data,a.ids);all_candidates(a,t,data,oracle);rs_local_spr_limits l{};l.kernel.work.max_work=1000000000;l.kernel.tile_classes=7;
  const auto serial=nominal(a,t,data,oracle,l);for(unsigned workers:{2u,4u}){l.workers=workers;const auto r=nominal(a,t,data,oracle,l);const auto repeat=nominal(a,t,data,oracle,l);REQUIRE363(r.work==repeat.work&&r.score==serial.score&&r.ua_score==serial.ua_score);q::same_execution(r.execution,repeat.execution);}
  l.workers=4;const auto full=nominal(a,t,data,oracle,l);const auto allocations=q::allocation_count;const uint64_t caps[]{0,full.seed_work-1,full.seed_work,full.seed_work+1,full.work/3,full.work/2,full.work-1};for(auto cap:caps){auto low=l;low.kernel.work.max_work=cap;const auto r=sweep(a,t,data,oracle,low);const auto again=sweep(a,t,data,oracle,low);REQUIRE363(r.work==again.work&&r.outcome==again.outcome&&r.moves_scored==again.moves_scored);q::same_execution(r.execution,again.execution);}
  auto trial=l;trial.max_trials=1;sweep(a,t,data,oracle,trial);for(unsigned worker:{0u,65u}){auto bad=l;bad.workers=worker;const auto r=sweep(a,t,data,oracle,bad);REQUIRE363(!r.retained&&!r.completed);}
  ogi::stop_source before{};REQUIRE363(before.request_stop());auto stopped=l;stopped.kernel.cancellation=before.get_token();const auto early=sweep(a,t,data,oracle,stopped);REQUIRE363(early.cancelled&&!early.execution.submitted);
  ogi::stop_source after{};q::cancel_seen=0;q::cancel_after_dispatch=&after;stopped=l;stopped.kernel.cancellation=after.get_token();const auto late=sweep(a,t,data,oracle,stopped);q::cancel_after_dispatch=nullptr;REQUIRE363(after.stop_requested()&&late.cancelled&&late.execution.submitted&&late.execution.joined&&late.execution.drained&&!late.improved);
  for(uint64_t fault=1;fault<=allocations;++fault)sweep(a,t,data,oracle,l,fault);
  auto wide=l;wide.kernel.tile_classes=64;const auto max_tile=nominal(a,t,data,oracle,wide);REQUIRE363(max_tile.score==serial.score&&max_tile.ua_score==serial.ua_score);
  for(uint64_t spare:{uint64_t{1},uint64_t{4096}}){const auto occupied=a.scratch.current();const auto charge=a.scratch.limit()-occupied-spare;error e{};REQUIRE363(a.scratch.charge(charge,e));sweep(a,t,data,oracle,l,0,false);REQUIRE363(a.scratch.current()==occupied+charge);a.scratch.uncharge(charge);++byte_caps;}
 }}
void worker64(){q::phase="requested64 admission with one actual class and at most one lane";const auto t=q::old::make_tree();q::old::data d{};d.identity_ties=true;memory_budget backing{128*q::mib},context_owner{64*q::mib},query{64*q::mib},owner{64*q::mib},scratch{64*q::mib},output{64*q::mib};{
 rs_fold source{};q::old::initialize(source,backing,t,d);REQUIRE363(source.observations().class_count()==1);uint64_t ids[q::old::max_nodes]{};q::old::coordinates(source,source.root(),t,t.root,ids);rs_context context{};rs_context_metrics cm{};rs_local_spr problem{};rs_local_spr_preparation_metrics pm{};error e{};REQUIRE363(context.initialize(source,ids[unsigned(t.part)],context_owner,query,{},cm,e)&&problem.initialize(context,owner,scratch,{},pm,e));rs_local_spr_limits l{};l.workers=64;l.kernel.work.max_work=1000000000;rs_local_spr_metrics r{};rs_fold point{};
 REQUIRE363(problem.sweep(point,{.memory=&output},l,r,e)==rs_local_spr_outcome::complete&&r.completed&&r.retained&&r.retained_is_seed&&!r.improved);REQUIRE363(r.execution.workers_used<=1&&r.execution.lanes_peak<=1);q::execution(r.execution,r.work,64);q::old::verify(point,t,d);++worker64_admissions;
 }REQUIRE363(!backing.current()&&!context_owner.current()&&!query.current()&&!owner.current()&&!scratch.current()&&!output.current());}
rs_local_spr_search_limits search_limits(unsigned workers){rs_local_spr_search_limits l{};l.local.workers=workers;l.local.kernel.tile_classes=3;l.local.kernel.work.max_work=1000000000;l.starts=4;l.max_sweeps=64;l.perturbations=2;l.max_keys=128;l.max_donors=16;return l;}
void compare(const rs_local_spr_search_metrics& r,const q::b::model& m,uint64_t seed){
 REQUIRE363(r.completed==m.complete&&r.initial_rng_state==seed&&r.next_rng_state==m.rng&&r.attempted_rng_state==m.rng&&r.rng_draws==m.draws&&r.keys==m.key_count&&r.donors==m.donor_count&&r.best_donor==m.best_donor);
 REQUIRE363(r.moves_scored==m.moves&&r.strict_steps==m.steps&&r.sweeps_completed==m.sweeps&&r.start_duplicates==m.start_duplicates&&r.endpoint_duplicates==m.endpoint_duplicates&&r.endpoint_materializations==m.materializations);
 REQUIRE363(r.score==m.optimum.total&&r.ua_score==m.optimum.ua);
 for(unsigned i=0;i<4;++i){const auto& a=r.start[i];const auto& b=m.starts[i];REQUIRE363(a.verified&&a.completed==b.completed&&a.start_duplicate==b.start_duplicate&&a.endpoint_duplicate==b.endpoint_duplicate&&a.duplicate_of==b.duplicate&&a.donor==b.donor&&a.initial_rng_state==b.initial&&a.attempted_rng_state==b.attempted&&a.next_rng_state==b.next&&a.rng_draws==b.draws&&a.moves_scored==b.moves&&a.strict_steps==b.steps&&a.score==b.value.total&&a.ua_score==b.value.ua);}
}
void search_accounting(const rs_local_spr_search_metrics& r,unsigned workers){
 // Completed multistart phase_charge scopes include their own control units;
 // the sweep's standalone admission unit must not be added to this report.
 const auto phases=r.seed_work+r.start_work+r.sweep_work+r.key_work+r.publication_work;
 if(r.work!=phases)fprintf(stderr,"App363 search WORK workers=%u total=%llu seed=%llu start=%llu sweep=%llu key=%llu publication=%llu\n",workers,(unsigned long long)r.work,(unsigned long long)r.seed_work,(unsigned long long)r.start_work,(unsigned long long)r.sweep_work,(unsigned long long)r.key_work,(unsigned long long)r.publication_work);
 REQUIRE363(r.work==phases);
}
void search_matrix(){q::phase="protected multistart exact donors keys RNG and retirement";const auto t=q::b::literal();const q::b::data d{};const auto marks=q::p::mixed();const auto expected=q::p::predict(t,d,marks,19,{4,64,2});REQUIRE363(expected.complete);
 memory_budget backing{512*q::mib},boundary_owner{128*q::mib},query{64*q::mib},owner{64*q::mib},scratch{64*q::mib},control{64*q::mib},output{128*q::mib};
 {rs_fold held{};
  {rs_local_spr problem{};
   {rs_fold source{};q::b::initialize(source,backing,t,d);uint64_t ids[q::old::max_nodes]{};q::old::coordinates(source,source.root(),t,t.root,ids);rs_context boundary{};rs_context_metrics c{};error e{};REQUIRE363(boundary.initialize(source,ids[unsigned(t.part)],boundary_owner,query,{},c,e));uint64_t cuts[]{ids[unsigned(round359::node_for(t,3))]};rs_local_spr_preparation_metrics p{};REQUIRE363(problem.initialize_protected(boundary,cuts,1,owner,scratch,{},p,e));cuts[0]=q::none;
    auto domain=q::p::enumerate(t,marks,false);for(unsigned i=0;i<domain.count;++i)for(unsigned j=i+1;j<domain.count;++j){const auto a=domain.rows[i],z=domain.rows[j];if(ids[z.cut]<ids[a.cut]||(ids[z.cut]==ids[a.cut]&&ids[z.target]<ids[a.target])){domain.rows[i]=z;domain.rows[j]=a;}}
    for(unsigned i=0;i<domain.count;++i){rs_local_spr_pair pair{};rs_local_spr_score_metrics scored{};REQUIRE363(problem.pair_at(i,pair,e)&&pair.cut==ids[domain.rows[i].cut]&&pair.target==ids[domain.rows[i].target]&&problem.score_pair(pair,{},scored,e)&&scored.completed&&scored.contextual_total==q::b::score(q::p::apply(t,domain.rows[i]),d).total);++candidates;}
   }
   rs_local_spr_search_metrics serial{};
   for(unsigned workers:{1u,2u,4u}){rs_local_spr_search_metrics previous{};for(unsigned repeat=0;repeat<2;++repeat){rs_local_spr_collection points{};auto l=search_limits(workers);rs_local_spr_search_metrics r{};error e{};const auto status=rs_local_spr_multistart(problem,19,control,{.memory=&output},l,points,r,e);++searches;REQUIRE363(status==rs_local_spr_outcome::complete&&r.completed&&points.usable());compare(r,expected,19);q::p::protection(r.protection);q::execution(r.execution,r.work,workers,workers>1);search_accounting(r,workers);
     for(uint64_t donor=0;donor<points.donor_count();++donor){const auto* fold=points.donor_at(donor,e);REQUIRE363(fold);q::b::verify(*fold,expected.donors[donor],d);}const auto* best=points.best_view(e);REQUIRE363(best);q::b::verify(*best,expected.best,d);
     if(workers==1)serial=r;else REQUIRE363(r.score==serial.score&&r.keys==serial.keys&&r.next_rng_state==serial.next_rng_state&&r.donors==serial.donors);
     if(repeat){REQUIRE363(r.work==previous.work&&r.moves_scored==previous.moves_scored);q::same_execution(r.execution,previous.execution);}previous=r;
    }REQUIRE363(!control.current()&&!output.current());}
   for(unsigned mode=0;mode<5;++mode){auto l=search_limits(4);if(mode==0)l.max_keys=0;if(mode==1)l.max_keys=1;if(mode==2)l.max_donors=0;if(mode==3)l.local.max_trials=1;if(mode==4)l.local.kernel.work.max_work=serial.seed_work+1;rs_local_spr_collection points{};rs_local_spr_search_metrics r{};error e{};const auto status=rs_local_spr_multistart(problem,19,control,{.memory=&output},l,points,r,e);REQUIRE363(status!=rs_local_spr_outcome::complete&&!r.completed&&r.work<=l.local.kernel.work.max_work&&r.moves_scored<=l.local.max_trials&&r.keys<=l.max_keys&&r.donors<=l.max_donors);if(points.usable()){REQUIRE363(r.retained&&r.retained_is_seed&&r.next_rng_state==19&&!r.donors);q::b::verify(*points.best_view(e),t,d);}++stops;}
   {rs_local_spr_collection points{};rs_local_spr_search_metrics r{};error e{};REQUIRE363(rs_local_spr_multistart(problem,19,control,{.memory=&output},search_limits(4),points,r,e)==rs_local_spr_outcome::complete&&held.share_from(*points.best_view(e),e));}
  }REQUIRE363(!owner.current()&&!scratch.current()&&!control.current());q::b::verify(held,expected.best,d);++retirements;
 }REQUIRE363(!backing.current()&&!boundary_owner.current()&&!query.current()&&!owner.current()&&!scratch.current()&&!control.current()&&!output.current());
}
}
int main(){q::setup_thread();sweep_matrix();worker64();search_matrix();REQUIRE363(candidates>=100&&sweeps&&searches&&nominal_sweeps==14&&worker64_admissions==1&&retirements&&byte_caps==4&&faults&&stops&&q::dispatches&&q::joined_jobs&&!ogi::atomic_load(&q::worker_allocations,ogi::memory_order::relaxed));printf("App363 numerical PASS all_candidates=%llu sweeps=%llu searches=%llu nominal_complete=%llu requested64_admission=%llu tails=%llu fault_hits=%llu dispatches=%llu jobs=%llu retirement=%llu byte_caps=%llu\n",(unsigned long long)candidates,(unsigned long long)sweeps,(unsigned long long)searches,(unsigned long long)nominal_sweeps,(unsigned long long)worker64_admissions,(unsigned long long)tails,(unsigned long long)faults,(unsigned long long)q::dispatches,(unsigned long long)q::joined_jobs,(unsigned long long)retirements,(unsigned long long)byte_caps);}
