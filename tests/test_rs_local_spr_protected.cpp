#include "rs_local_protected_original_model.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <unistd.h>
using namespace ogi_phylo;namespace f=protected360;namespace b=descent358;namespace old=local357;
namespace {
uint64_t pairs{},excluded{},remaps{},freshgrafts{},wholecuts{},targets{},searches{},stops{},denials{},retired{};
rs_local_spr_search_limits limits(unsigned starts=4,unsigned sweeps=3,unsigned perturbations=2){rs_local_spr_search_limits l{};l.starts=starts;l.max_sweeps=sweeps;l.perturbations=perturbations;l.max_keys=128;l.max_donors=16;l.local.kernel.work.max_work=1000000000;return l;}
struct prepared {
 memory_budget obs{512*f::mib},context_owner{128*f::mib},query{64*f::mib},owner{64*f::mib},scratch{16*f::mib};
 rs_fold source{};rs_context context{};rs_local_spr problem{};rs_local_spr_preparation_metrics p{};uint64_t ids[old::max_nodes]{};
 prepared(const f::tree& t,const f::data& d,const f::binding& marks,storage_backend storage=storage_backend::chain){
  b::initialize(source,obs,t,d,storage);old::coordinates(source,source.root(),t,t.root,ids);error e{};rs_context_metrics c{};
  REQUIRE360(context.initialize(source,ids[unsigned(t.part)],context_owner,query,{},c,e));uint64_t cuts[64]{};
  for(unsigned i=0;i<marks.count;++i)cuts[i]=ids[unsigned(round359::node_for(t,marks.sets[i]))];
  REQUIRE360(problem.initialize_protected(context,cuts,marks.count,owner,scratch,{},p,e)&&p.prepared);for(auto& cut:cuts)cut=f::none;
  const auto domain=f::enumerate(t,marks);f::protection(p.protection);REQUIRE360(p.moves==domain.raw&&p.protection.requested==marks.count&&p.protection.unique==f::unique(marks));
  REQUIRE360(p.protection.relevant==f::relevant(t,marks)&&p.protection.trivial==p.protection.unique-p.protection.relevant);
  REQUIRE360(p.protection.counts_complete&&p.protection.initial_raw_moves==domain.raw&&p.protection.initial_eligible_moves==domain.count);
  REQUIRE360(p.protection.current_raw_moves==domain.raw&&p.protection.current_eligible_moves==domain.count&&p.protection.work<=p.work);
 }
};
void all_pairs(prepared& p,const f::tree& t,const f::data& d,const f::binding& marks){const auto own_bytes=p.owner.current(),scratch_bytes=p.scratch.current(),own_alloc=p.owner.allocation_count(),scratch_alloc=p.scratch.allocation_count();const auto raw=old::enumerate(t);const auto domain=f::enumerate(t,marks);unsigned order[256]{};unsigned count{};
 for(unsigned i=0;i<raw.count;++i){const auto move=raw.rows[i];const auto candidate=f::apply(t,move);const bool preserve=f::preserves(candidate,marks);rs_local_spr_score_metrics scored{};error e{};
  const bool ok=p.problem.score_pair({p.ids[move.cut],p.ids[move.target]},{},scored,e);REQUIRE360(ok==preserve);
  if(preserve){const auto truth=b::score(candidate,d);REQUIRE360(scored.completed&&scored.contextual_total==truth.total&&scored.classes_completed==p.p.classes);order[count++]=i;++pairs;}
  else{REQUIRE360(!scored.completed&&!scored.contextual_total&&!scored.classes_completed&&!scored.tiles);++excluded;}}
 for(unsigned i=0;i<count;++i)for(unsigned j=i+1;j<count;++j){const auto a=raw.rows[order[i]],z=raw.rows[order[j]];
  if(p.ids[z.cut]<p.ids[a.cut]||(p.ids[z.cut]==p.ids[a.cut]&&p.ids[z.target]<p.ids[a.target])){const auto swap=order[i];order[i]=order[j];order[j]=swap;}}
 for(unsigned i=0;i<count;++i){rs_local_spr_pair actual{};error e{};const auto wanted=raw.rows[order[i]];REQUIRE360(p.problem.pair_at(i,actual,e)&&actual.cut==p.ids[wanted.cut]&&actual.target==p.ids[wanted.target]);}
 REQUIRE360(p.owner.current()==own_bytes&&p.scratch.current()==scratch_bytes&&p.owner.allocation_count()==own_alloc&&p.scratch.allocation_count()==scratch_alloc);
 error e{};rs_local_spr_pair invalid{};REQUIRE360(!p.problem.pair_at(count,invalid,e));REQUIRE360(count==domain.count);remaps+=domain.fresh_roots;freshgrafts+=domain.fresh_grafts;wholecuts+=domain.whole_cuts;targets+=domain.protected_targets;
 rs_local_spr_preparation_metrics after{};REQUIRE360(p.problem.inspect(after,e)&&after.work==p.p.work&&after.moves==p.p.moves&&after.protection.current_eligible_moves==p.p.protection.current_eligible_moves);
 // Frozen outside responses and all four states, including ambiguous terminals,
 // are separately checked against ordinary whole-tree dynamic programming.
 if(t.part!=t.root)for(uint64_t i=0;i<p.context.row_count();++i){const auto* row=p.context.row(i);REQUIRE360(row);const auto pattern=d.pattern(row->representative_site-1);
  const auto boundary=round359::outside_boundary(t,d,pattern);const auto inside=b::states(t,d,pattern,t.part);
  for(unsigned s=0;s<4;++s)REQUIRE360(row->outside[s]==boundary.outside.state[s]&&row->incoming[s]==boundary.incoming.state[s]&&row->identity_inside[s]==inside.state[s]);}
}
rs_local_spr_search_metrics search(prepared& p,const f::tree& t,const f::data& d,const f::binding& marks,uint64_t seed,rs_local_spr_search_limits l,bool exact=true){
 const auto truth=f::predict(t,d,marks,seed,{unsigned(l.starts),unsigned(l.max_sweeps),unsigned(l.perturbations)});memory_budget control{64*f::mib},output{128*f::mib};rs_local_spr_search_metrics m{};error e{};
 {rs_local_spr_collection collection{};const auto status=rs_local_spr_multistart(p.problem,seed,control,{.memory=&output},l,collection,m,e);++searches;
  REQUIRE360(status!=rs_local_spr_outcome::unavailable&&collection.usable()&&m.retained&&m.seed_verification.completed&&m.work<=l.local.kernel.work.max_work);
  f::protection(m.protection);REQUIRE360(m.protection.work<=m.work);REQUIRE360(collection.donor_count()==m.donors);
  for(uint64_t i=0;i<m.donors;++i){const auto* donor=collection.donor_at(i,e);REQUIRE360(donor);const auto actual=b::read(*donor);REQUIRE360(f::preserves(actual,marks));const auto value=b::score(actual,d);b::observations(*donor,t,d);
   memory_budget q{64*f::mib};rs_score_metrics score{};REQUIRE360(donor->score({},score,e,&q)&&score.completed&&score.score==value.total&&score.ua_score==value.ua);
   if(exact)b::verify(*donor,truth.donors[i],d);}
  const auto* best=collection.best_view(e);REQUIRE360(best);const auto actual=b::read(*best);REQUIRE360(f::preserves(actual,marks));const auto value=b::score(actual,d);REQUIRE360(value.total==m.score&&value.ua==m.ua_score);
  if(exact){REQUIRE360(status==(truth.complete?rs_local_spr_outcome::complete:rs_local_spr_outcome::retained_incomplete)&&m.completed==truth.complete);
   b::verify(*best,truth.best,d);REQUIRE360(m.donors==truth.donor_count&&m.best_donor==truth.best_donor&&m.moves_scored==truth.moves&&m.strict_steps==truth.steps);
   REQUIRE360(m.rng_draws==truth.draws&&m.next_rng_state==truth.rng&&m.attempted_rng_state==truth.rng&&m.start_duplicates==truth.start_duplicates&&m.endpoint_duplicates==truth.endpoint_duplicates);
   REQUIRE360(m.sweeps_completed==truth.sweeps&&m.endpoint_materializations==truth.materializations&&m.endpoint_verifications==truth.materializations);
   for(unsigned i=0;i<l.starts;++i){const auto& a=m.start[i];const auto& z=truth.starts[i];
    if(!(a.verified&&a.completed==z.completed&&a.plateau==z.plateau&&a.perturbations==z.perturbations&&a.moves_scored==z.moves&&a.strict_steps==z.steps&&a.initial_rng_state==z.initial&&a.attempted_rng_state==z.attempted&&a.next_rng_state==z.next&&a.rng_draws==z.draws&&a.score==z.value.total&&a.ua_score==z.value.ua)){
     fprintf(stderr,"protected360 start mismatch phase=%s ordinal=%u actual_ordinal=%llu binding_count=%u seed=%llu starts=%llu sweeps=%llu perturbations=%llu flat=%u part=0x%016llx\n",
      f::phase,i,(unsigned long long)a.ordinal,marks.count,(unsigned long long)seed,(unsigned long long)l.starts,(unsigned long long)l.max_sweeps,(unsigned long long)l.perturbations,unsigned(d.flat),(unsigned long long)old::members(t,t.part));
     for(unsigned k=0;k<marks.count;++k)fprintf(stderr,"protected360 binding[%u]=0x%016llx\n",k,(unsigned long long)marks.sets[k]);
     fprintf(stderr,"protected360 actual verified=%u completed=%u plateau=%u no_eligible=%u perturbations=%llu moves=%llu steps=%llu duplicate_of=%llu start_duplicate=%u endpoint_duplicate=%u donor=%llu\n",
      unsigned(a.verified),unsigned(a.completed),unsigned(a.plateau),unsigned(a.no_eligible),(unsigned long long)a.perturbations,(unsigned long long)a.moves_scored,(unsigned long long)a.strict_steps,(unsigned long long)a.duplicate_of,unsigned(a.start_duplicate),unsigned(a.endpoint_duplicate),(unsigned long long)a.donor);
     fprintf(stderr,"protected360 oracle verified=1 completed=%u plateau=%u perturbations=%llu moves=%llu steps=%llu duplicate_of=%llu start_duplicate=%u endpoint_duplicate=%u donor=%llu\n",
      unsigned(z.completed),unsigned(z.plateau),(unsigned long long)z.perturbations,(unsigned long long)z.moves,(unsigned long long)z.steps,(unsigned long long)z.duplicate,unsigned(z.start_duplicate),unsigned(z.endpoint_duplicate),(unsigned long long)z.donor);
     fprintf(stderr,"protected360 actual rng initial=%llu attempted=%llu next=%llu draws=%llu total=%llu ua=%llu\nprotected360 oracle rng initial=%llu attempted=%llu next=%llu draws=%llu total=%llu ua=%llu\n",
      (unsigned long long)a.initial_rng_state,(unsigned long long)a.attempted_rng_state,(unsigned long long)a.next_rng_state,(unsigned long long)a.rng_draws,(unsigned long long)a.score,(unsigned long long)a.ua_score,
      (unsigned long long)z.initial,(unsigned long long)z.attempted,(unsigned long long)z.next,(unsigned long long)z.draws,(unsigned long long)z.value.total,(unsigned long long)z.value.ua);
     fprintf(stderr,"protected360 protection relevant=%llu initial_raw=%llu initial_eligible=%llu current_raw=%llu current_eligible=%llu counts_complete=%u\n",
      (unsigned long long)p.p.protection.relevant,(unsigned long long)p.p.protection.initial_raw_moves,(unsigned long long)p.p.protection.initial_eligible_moves,(unsigned long long)m.protection.current_raw_moves,(unsigned long long)m.protection.current_eligible_moves,unsigned(m.protection.counts_complete));fflush(stderr);
    }
    REQUIRE360(a.verified&&a.completed==z.completed&&a.plateau==z.plateau&&a.perturbations==z.perturbations&&a.moves_scored==z.moves&&a.strict_steps==z.steps);
    REQUIRE360(a.initial_rng_state==z.initial&&a.attempted_rng_state==z.attempted&&a.next_rng_state==z.next&&a.rng_draws==z.draws&&a.score==z.value.total&&a.ua_score==z.value.ua);}}
  else{REQUIRE360(status==rs_local_spr_outcome::retained_incomplete&&!m.completed);uint64_t completed_rng=seed;auto expected=t;auto expected_value=b::score(t,d);bool prefix_ended{};
   for(unsigned i=0;i<m.starts_attempted&&i<16;++i){if(m.start[i].verified){REQUIRE360(!prefix_ended);const auto& independent=truth.starts[i];completed_rng=independent.next;
     REQUIRE360(m.start[i].score==independent.value.total&&m.start[i].ua_score==independent.value.ua&&m.start[i].next_rng_state==independent.next);
     if(independent.value.total<expected_value.total){expected=independent.endpoint;expected_value=independent.value;}}
    else prefix_ended=true;}
   REQUIRE360(m.next_rng_state==completed_rng&&m.score==expected_value.total&&m.ua_score==expected_value.ua);b::verify(*best,expected,d);++stops;}}
 REQUIRE360(!control.current()&&!output.current()&&!control.scratch_current()&&!output.scratch_current());
 rs_local_spr_preparation_metrics unchanged{};REQUIRE360(p.problem.inspect(unchanged,e)&&unchanged.protection.current_eligible_moves==p.p.protection.current_eligible_moves&&unchanged.work==p.p.work);return m;
}
void once(prepared& p,const f::tree& t,const f::data& d,const f::binding& marks){const auto all=old::enumerate(t);unsigned order[256]{};for(unsigned i=0;i<all.count;++i)order[i]=i;
 for(unsigned i=0;i<all.count;++i)for(unsigned j=i+1;j<all.count;++j){const auto a=all.rows[order[i]],z=all.rows[order[j]];if(p.ids[z.cut]<p.ids[a.cut]||(p.ids[z.cut]==p.ids[a.cut]&&p.ids[z.target]<p.ids[a.target])){const auto swap=order[i];order[i]=order[j];order[j]=swap;}}
 auto best=t;auto value=b::score(t,d);uint64_t cut=f::none,target=f::none,eligible{};
 for(unsigned i=0;i<all.count;++i){const auto pair=all.rows[order[i]];const auto candidate=f::apply(t,pair);if(!f::preserves(candidate,marks))continue;++eligible;const auto score=b::score(candidate,d);if(score.total<value.total){best=candidate;value=score;cut=p.ids[pair.cut];target=p.ids[pair.target];}}
 memory_budget output{128*f::mib};{rs_fold point{};rs_local_spr_metrics m{};error e{};REQUIRE360(p.problem.sweep(point,{.memory=&output},{},m,e)==rs_local_spr_outcome::complete&&m.completed&&m.retained&&m.moves_scored==eligible&&m.score==value.total&&m.ua_score==value.ua);
 f::protection(m.protection);REQUIRE360(m.no_eligible==!eligible&&m.selected.cut==cut&&m.selected.target==target);b::verify(point,best,d,false);REQUIRE360(f::preserves(b::read(point),marks));}REQUIRE360(!output.current());}
void compatibility(){f::phase="unprotected prepared/sweep/search additive metrics stay zero";const auto t=b::literal();const f::data d{};prepared protected_owner{t,d,f::mixed()};memory_budget owner{64*f::mib},scratch{16*f::mib},control{64*f::mib},output{128*f::mib};
 {rs_local_spr problem{};rs_local_spr_preparation_metrics p{};error e{};REQUIRE360(problem.initialize(protected_owner.context,owner,scratch,{},p,e)&&!p.protection.enabled&&!p.protection.bound&&!p.protection.work&&!p.protection.requested&&!p.protection.pair_tests&&!p.protection.capacity_bytes);
  rs_local_spr_collection points{};rs_local_spr_search_metrics m{};REQUIRE360(rs_local_spr_multistart(problem,19,control,{.memory=&output},limits(),points,m,e)==rs_local_spr_outcome::complete&&!m.protection.enabled&&!m.protection.bound&&!m.protection.work&&!m.protection.capacity_bytes);
  const auto truth=round359::predict(t,d,19,{4,3,2});b::verify(*points.best_view(e),truth.best,d);}
 REQUIRE360(!owner.current()&&!scratch.current()&&!control.current()&&!output.current());}
void exhaustive(){f::phase="every raw candidate, full logical clades, full weighted four-state scores";const auto t=b::literal();const f::data d{};const f::binding bindings[]{f::binding{},f::mixed(),f::quartet(),f::rich(t),f::complete(t)};
 for(unsigned kind=0;kind<5;++kind){const auto& marks=bindings[kind];prepared p{t,d,marks,kind%2?storage_backend::cdra:storage_backend::chain};all_pairs(p,t,d,marks);once(p,t,d,marks);
  const auto expected=f::predict(t,d,marks,19,{4,3,2});search(p,t,d,marks,19,limits());
  // Rebuild an independent owner at every endpoint and every second-hop
  // admissible perturbation; exact sets must survive changing physical IDs.
  const auto first=f::enumerate(t,marks);for(unsigned i=0;i<first.count;i+=first.count>8?first.count/8:1){const auto step=f::apply(t,first.rows[i]);prepared q{step,d,marks};all_pairs(q,step,d,marks);
   const auto next=f::enumerate(step,marks);if(next.count){const auto second=f::apply(step,next.rows[(i+3)%next.count]);prepared z{second,d,marks};all_pairs(z,second,d,marks);}}
  if(kind==1){REQUIRE360(expected.steps);const auto changed=f::enumerate(expected.best,marks);(void)changed;}
 }
 // Same ordered topology, same cardinality of marks, different exact member
 // sets: interleave calls to ensure no visited/endpoint result crosses owners.
 f::binding a{},z{};a.add(3);z.add(12);prepared p{t,d,a},q{t,d,z};const auto x=search(p,t,d,a,73,limits(6)),y=search(q,t,d,z,73,limits(6));search(p,t,d,a,73,limits(6));REQUIRE360(x.protection.enabled&&y.protection.enabled);
 auto large=d;large.weights[0]=65537;prepared weighted{t,large,a};all_pairs(weighted,t,large,a);search(weighted,t,large,a,0,limits(1,3,0));
}
void empty_plateau_caps(){f::phase="raw empty, protected empty, eligible plateau, count/trial/key/work/cancel stops";const auto t=b::literal();f::data flat{};flat.flat=true;const auto all=f::complete(t);prepared empty{t,flat,all};
 const auto m=search(empty,t,flat,all,73,limits(4,3,64));REQUIRE360(m.completed&&m.no_eligible&&!m.moves_scored&&!m.rng_draws&&m.next_rng_state==73&&!m.protection.raw_empty&&m.protection.no_eligible);
 const auto marks=f::mixed();prepared p{t,flat,marks};const auto plateau=search(p,t,flat,marks,uint64_t{}-0x9e3779b97f4a7c15ULL,limits(8,3,2));REQUIRE360(plateau.completed&&!plateau.no_eligible&&plateau.moves_scored&&plateau.plateaus&&!plateau.improved&&plateau.donors);
 // The independent splitmix rejection control starts with a rejected zero word.
 REQUIRE360(plateau.rng_draws>14);
 prepared singleton{[&]{auto x=t;x.part=0;return x;}(),flat,f::binding{}};REQUIRE360(singleton.p.protection.raw_empty&&singleton.p.protection.no_eligible);
 for(unsigned mode=0;mode<3;++mode){auto l=limits();if(mode==0)l.max_keys=0;if(mode==1)l.local.max_trials=1;if(mode==2)l.max_donors=0;
  memory_budget control{64*f::mib},output{64*f::mib};{rs_local_spr_collection c{};rs_local_spr_search_metrics s{};error e{};const auto status=rs_local_spr_multistart(p.problem,19,control,{.memory=&output},l,c,s,e);
   // Flat runs may reach an existing endpoint before needing a donor; key and
   // trial caps must still report incompleteness rather than a false plateau.
   if(mode<2){REQUIRE360(status==rs_local_spr_outcome::retained_incomplete&&!s.completed&&!s.no_eligible);if(mode==1)REQUIRE360(s.moves_scored<=1);++stops;}}REQUIRE360(!control.current()&&!output.current());}
 prepared strict{t,f::data{},marks};const auto full=search(strict,t,f::data{},marks,7,limits());auto short_l=limits();short_l.local.kernel.work.max_work=full.work-1;search(strict,t,f::data{},marks,7,short_l,false);
 // Raw cap is enforced even when every raw candidate would be excluded.
 for(unsigned mode=0;mode<9;++mode){memory_budget owner{mode==4?0u:64*f::mib},scratch{16*f::mib};rs_local_spr problem{};rs_local_spr_preparation_metrics a{};auto l=rs_local_spr_limits{};ogi::stop_source stop{};uint64_t cuts[64]{};
  for(unsigned i=0;i<all.count;++i)cuts[i]=empty.ids[unsigned(round359::node_for(t,all.sets[i]))];
  if(mode==0)l.max_nodes=10;if(mode==1)l.max_moves=67;if(mode==2)l.kernel.work.max_work=0;if(mode==3){REQUIRE360(stop.request_stop());l.kernel.cancellation=stop.get_token();}
  const uint64_t* selected=mode==5?nullptr:cuts;size_t count=all.count;if(mode==6)cuts[0]=f::none;if(mode==7){l.kernel.work.max_work=empty.p.work-1;}if(mode==8)count=__SIZE_MAX__;
  error e{};REQUIRE360(!problem.initialize_protected(empty.context,selected,count,owner,scratch,l,a,e)&&!problem.usable()&&!a.prepared);if(!a.protection.counts_complete)REQUIRE360(!a.protection.no_eligible&&!a.protection.raw_empty&&!a.protection.current_eligible_moves&&!a.protection.current_raw_moves);if(mode==3)REQUIRE360(a.cancelled);++denials;}
}
void retirement(){f::phase="copied cut array and source/context wrapper retirement";const auto t=b::literal();const f::data d{};auto marks=f::mixed();const auto truth=f::predict(t,d,marks,19,{4,3,2});
 memory_budget observations{512*f::mib},context_owner{128*f::mib},query{64*f::mib},owner{64*f::mib},scratch{16*f::mib},control{64*f::mib},output{128*f::mib};
 {rs_fold held{};{rs_local_spr_collection c{};{rs_local_spr problem{};{rs_fold source{};b::initialize(source,observations,t,d);uint64_t ids[old::max_nodes]{};old::coordinates(source,source.root(),t,t.root,ids);rs_context context{};rs_context_metrics cm{};rs_local_spr_preparation_metrics pm{};error e{};
   REQUIRE360(context.initialize(source,ids[unsigned(t.part)],context_owner,query,{},cm,e));uint64_t cuts[]{ids[unsigned(round359::node_for(t,3))]};REQUIRE360(problem.initialize_protected(context,cuts,1,owner,scratch,{},pm,e));cuts[0]=f::none;}
  rs_local_spr_search_metrics m{};error e{};REQUIRE360(rs_local_spr_multistart(problem,19,control,{.memory=&output},limits(),c,m,e)==rs_local_spr_outcome::complete);REQUIRE360(held.share_from(*c.best_view(e),e));}b::verify(held,truth.best,d);}b::verify(held,truth.best,d);++retired;}
 REQUIRE360(!observations.current()&&!context_owner.current()&&!query.current()&&!owner.current()&&!scratch.current()&&!control.current()&&!output.current());
}
}
int main(){exhaustive();empty_plateau_caps();retirement();compatibility();REQUIRE360(pairs&&excluded&&remaps&&freshgrafts&&wholecuts&&targets&&searches&&stops&&denials==9&&retired);
 printf("protected360 native PASS pairs=%llu excluded=%llu canonical_remaps=%llu fresh_grafts=%llu whole_cuts=%llu targets=%llu searches=%llu stops=%llu denied=%llu retired=%llu\n",(unsigned long long)pairs,(unsigned long long)excluded,(unsigned long long)remaps,(unsigned long long)freshgrafts,(unsigned long long)wholecuts,(unsigned long long)targets,(unsigned long long)searches,(unsigned long long)stops,(unsigned long long)denials,(unsigned long long)retired);}
