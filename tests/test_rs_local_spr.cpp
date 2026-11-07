#include "rs_local_spr_original_fixture.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace f=local357;
namespace {
uint64_t preparations{},pair_checks{},stem_checks{},sweeps{},incomplete{},denials{},owned_checks{},large_weight_cases{};
struct expected {
  f::moves legal{};unsigned order[256]{};f::tree best{};
  f::objective seed{},optimum{};uint64_t selected_cut{f::none},selected_target{f::none};
};
expected truth(const f::tree& source,const f::data& data,const uint64_t (&ids)[f::max_nodes]) {
  expected out{};out.legal=f::enumerate(source);out.best=source;out.seed=out.optimum=f::score(source,data);
  for(unsigned i=0;i<out.legal.count;++i)out.order[i]=i;
  for(unsigned i=0;i<out.legal.count;++i)for(unsigned j=i+1;j<out.legal.count;++j){
    const auto a=out.legal.rows[out.order[i]],b=out.legal.rows[out.order[j]];
    if(ids[b.cut]<ids[a.cut]||(ids[b.cut]==ids[a.cut]&&ids[b.target]<ids[a.target])){const auto swap=out.order[i];out.order[i]=out.order[j];out.order[j]=swap;}}
  for(unsigned i=0;i<out.legal.count;++i){const auto pair=out.legal.rows[out.order[i]];int bridge{};
    const auto candidate=f::graft(source,f::residual(source,pair.cut,bridge),pair.cut,pair.target);const auto score=f::score(candidate,data);
    if(score.total<out.optimum.total){out.optimum=score;out.best=candidate;out.selected_cut=ids[pair.cut];out.selected_target=ids[pair.target];}}
  return out;
}
void same_preparation(const rs_local_spr_preparation_metrics& a,const rs_local_spr_preparation_metrics& b) {
  CHECK357(a.status==b.status&&a.anchor_cut==b.anchor_cut&&a.nodes==b.nodes&&a.leaves==b.leaves);
  CHECK357(a.classes==b.classes&&a.sites==b.sites&&a.cuts==b.cuts&&a.moves==b.moves);
  CHECK357(a.work==b.work&&a.copy_bytes==b.copy_bytes&&a.tile_classes==b.tile_classes&&a.scratch_bytes==b.scratch_bytes);
  CHECK357(a.prepared==b.prepared&&a.cancelled==b.cancelled);
}
void boundary(const rs_context& context,const f::tree& source,const f::data& data) {
  CHECK357(context.usable());
  for(uint64_t i=0;i<context.row_count();++i){const auto* row=context.row(i);CHECK357(row&&row->representative_site);
    const auto pattern=data.pattern(row->representative_site-1);const auto outside=f::outside(source,data,pattern);
    const auto inside=f::whole_states(source,data,pattern,source.part);
    uint64_t expected_weight{};
    for(unsigned p=0;p<f::pattern_count;++p){bool same=data.reference(p)==data.reference(pattern);
      for(unsigned leaf=0;leaf<source.leaves;++leaf)same=same&&data.mask(leaf,p)==data.mask(leaf,pattern);
      if(same)expected_weight+=data.weights[p];}
    CHECK357(row->weight==expected_weight);
    for(unsigned state=0;state<4;++state){CHECK357(row->incoming[state]==outside.state[state]);CHECK357(row->identity_inside[state]==inside.state[state]);}}
  if(source.leaves==20&&!data.identity_ties){const auto first=f::outside(source,data,0);CHECK357(f::minimum(first)==8&&8>7);}
}
void pairs(rs_local_spr& problem,const f::tree& source,const f::data& data,const expected& oracle,
           const uint64_t (&ids)[f::max_nodes],memory_budget& owner,memory_budget& scratch) {
  const auto owned=owner.current(),temporary=scratch.current();
  const auto owner_allocations=owner.allocation_count(),scratch_allocations=scratch.allocation_count();
  rs_local_spr_preparation_metrics before{};error e{};CHECK357(problem.inspect(before,e));
  constexpr uint64_t widths[]{1,3,64};
  for(unsigned i=0;i<oracle.legal.count;++i){const auto literal=oracle.legal.rows[oracle.order[i]];
    rs_local_spr_pair pair{};CHECK357(problem.pair_at(i,pair,e));
    CHECK357(pair.cut==ids[literal.cut]&&pair.target==ids[literal.target]);
    int bridge{};const auto candidate=f::graft(source,f::residual(source,literal.cut,bridge),literal.cut,literal.target);
    const auto expected=f::score(candidate,data);
    for(auto width:widths){rs_context_limits limits{};limits.tile_classes=width;rs_local_spr_score_metrics scored{};
      CHECK357(problem.score_pair(pair,limits,scored,e)&&scored.completed&&!scored.cancelled);
      CHECK357(scored.pair.cut==pair.cut&&scored.pair.target==pair.target&&scored.contextual_total==expected.total);
      CHECK357(scored.classes_completed==before.classes&&scored.work<=limits.work.max_work);++pair_checks;}
    stem_checks+=literal.stem;
  }
  rs_local_spr_pair absent{};CHECK357(!problem.pair_at(oracle.legal.count,absent,e));++denials;
  CHECK357(owner.current()==owned&&scratch.current()==temporary);
  CHECK357(owner.allocation_count()==owner_allocations&&scratch.allocation_count()==scratch_allocations);
  rs_local_spr_preparation_metrics after{};CHECK357(problem.inspect(after,e));same_preparation(before,after);
  if(oracle.legal.count){rs_local_spr_pair first{};CHECK357(problem.pair_at(0,first,e));
    for(unsigned mode=0;mode<6;++mode){rs_context_limits limits{};ogi::stop_source stop{};
      if(mode==0)limits.work.max_work=0;
      if(mode==1)limits.tile_classes=0;
      if(mode==2)limits.max_classes=before.classes-1;
      if(mode==3){CHECK357(stop.request_stop());limits.cancellation=stop.get_token();}
      if(mode==4)limits.tile_classes=65;
      if(mode==5)limits.tile_classes=f::none;
      rs_local_spr_score_metrics failed{};CHECK357(!problem.score_pair(first,limits,failed,e)&&!failed.completed);
      CHECK357(failed.work<=limits.work.max_work);if(mode==3)CHECK357(failed.cancelled);++denials;
    }
    rs_local_spr_score_metrics invalid{};
    CHECK357(!problem.score_pair({f::none,first.target},{},invalid,e)&&!invalid.completed);++denials;
    CHECK357(!problem.score_pair({ids[unsigned(source.part)],first.target},{},invalid,e)&&!invalid.completed);++denials;
    rs_local_spr_score_metrics repeated{};CHECK357(problem.score_pair(first,{},repeated,e)&&repeated.completed);
    const auto literal=oracle.legal.rows[oracle.order[0]];int bridge{};
    const auto candidate=f::graft(source,f::residual(source,literal.cut,bridge),literal.cut,literal.target);
    const auto first_expected=f::score(candidate,data);CHECK357(repeated.contextual_total==first_expected.total);
    rs_context_limits tiled{};tiled.tile_classes=3;rs_local_spr_score_metrics full{};
    CHECK357(problem.score_pair(first,tiled,full,e)&&full.completed&&full.work>1);
    auto late=tiled;late.work.max_work=full.work-1;rs_local_spr_score_metrics stopped{};
    CHECK357(!problem.score_pair(first,late,stopped,e)&&!stopped.completed&&stopped.work<=late.work.max_work);++denials;
    CHECK357(problem.score_pair(first,tiled,repeated,e)&&repeated.completed&&repeated.contextual_total==first_expected.total);++pair_checks;
    CHECK357(owner.current()==owned&&scratch.current()==temporary);
  }
}
struct sweep_result {rs_local_spr_outcome outcome{};rs_local_spr_metrics metrics{};};
sweep_result sweep(rs_local_spr& problem,const f::tree& source,const f::data& data,const expected& oracle,
                   rs_local_spr_limits limits,bool complete) {
  memory_budget output{64*f::mib};sweep_result result{};error e{};
  {rs_fold point{};result.outcome=problem.sweep(point,{.memory=&output},limits,result.metrics,e);++sweeps;
   const auto& r=result.metrics;CHECK357(r.work<=limits.kernel.work.max_work);
   CHECK357(r.seed_work<=r.work&&r.search_work<=r.work&&r.emit_work<=r.work&&r.verification_work<=r.work);
   CHECK357(result.outcome==(complete?rs_local_spr_outcome::complete:rs_local_spr_outcome::retained_incomplete));
   CHECK357(r.prepared&&r.retained&&r.completed==complete&&r.seed_verification.completed);
   CHECK357(r.seed_verification.score==oracle.seed.total&&r.seed_verification.ua_score==oracle.seed.ua);
   const auto& expected=complete?oracle.optimum:oracle.seed;
   CHECK357(r.score==expected.total&&r.ua_score==expected.ua&&r.retained_is_seed==(expected.total==oracle.seed.total));
   CHECK357(r.improved==(expected.total<oracle.seed.total));
   const auto& topology=complete?oracle.best:source;f::verify(point,topology,data);++owned_checks;
   if(complete){CHECK357(r.moves_scored==oracle.legal.count&&r.cuts_completed==oracle.legal.cuts&&r.no_eligible==!oracle.legal.count);
     if(r.improved){CHECK357(r.selected.cut==oracle.selected_cut&&r.selected.target==oracle.selected_target&&r.verification.completed);
       CHECK357(r.verification.score==expected.total&&r.verification.ua_score==expected.ua);}}
   else{CHECK357(!r.improved&&r.retained_is_seed&&r.moves_scored<=limits.max_trials);++incomplete;}
  }
  CHECK357(!output.current()&&!output.scratch_current());return result;
}
void matrix(bool balanced,unsigned outside_pairs,bool large=false,bool ties=false) {
  f::phase="prepared local pairs versus independent full whole-tree states";
  auto source=f::make_tree(balanced,outside_pairs);f::data data{};data.identity_ties=ties;
  if(large){data.weights[0]=65537;++large_weight_cases;}
  memory_budget observations{512*f::mib},context_owner{256*f::mib},query{256*f::mib},owner{64*f::mib},scratch{16*f::mib};
  {rs_fold fold{};f::initialize(fold,observations,source,data);uint64_t ids[f::max_nodes]{};
   f::coordinates(fold,fold.root(),source,source.root,ids);const auto oracle=truth(source,data,ids);
   CHECK357(oracle.legal.count==(balanced?20u:18u)&&oracle.legal.stems==4);
   if(ties)CHECK357(oracle.optimum.total==oracle.seed.total&&oracle.selected_cut==f::none);
   else CHECK357(oracle.optimum.total<oracle.seed.total);
   rs_context context{};rs_context_metrics context_metrics{};error e{};
   CHECK357(context.initialize(fold,ids[unsigned(source.part)],context_owner,query,{},context_metrics,e));boundary(context,source,data);
   rs_local_spr problem{};rs_local_spr_preparation_metrics prepared{};rs_local_spr_limits limits{};
   CHECK357(problem.initialize(context,owner,scratch,limits,prepared,e)&&problem.usable()&&prepared.prepared);++preparations;
   CHECK357(prepared.anchor_cut==ids[unsigned(source.part)]&&prepared.nodes==7&&prepared.leaves==4&&prepared.moves==oracle.legal.count);
   CHECK357(prepared.classes==fold.observations().class_count()&&prepared.sites==data.sites());
   pairs(problem,source,data,oracle,ids,owner,scratch);
   if(!large){sweep(problem,source,data,oracle,{},true);auto prefix=limits;prefix.max_trials=0;sweep(problem,source,data,oracle,prefix,false);
     prefix.max_trials=1;sweep(problem,source,data,oracle,prefix,false);
     memory_budget output{64*f::mib};
     {rs_fold denied{};rs_local_spr_metrics r{};auto zero=limits;zero.kernel.work.max_work=0;
      CHECK357(problem.sweep(denied,{.memory=&output},zero,r,e)==rs_local_spr_outcome::unavailable&&!denied.usable()&&!r.retained&&!r.completed);++denials;}
     {rs_fold denied{};rs_local_spr_metrics r{};
      CHECK357(problem.sweep(denied,{.memory=&scratch},limits,r,e)==rs_local_spr_outcome::unavailable&&!denied.usable()&&!r.retained);++denials;}
     {rs_fold stopped{};rs_local_spr_metrics r{};auto cancelled=limits;ogi::stop_source stop{};CHECK357(stop.request_stop());
      cancelled.kernel.cancellation=stop.get_token();const auto result=problem.sweep(stopped,{.memory=&output},cancelled,r,e);
      CHECK357(result!=rs_local_spr_outcome::complete&&!r.completed&&r.cancelled&&r.work<=cancelled.kernel.work.max_work);
      if(r.seed_verification.completed){CHECK357(result==rs_local_spr_outcome::retained_incomplete&&r.retained&&r.retained_is_seed&&!r.improved);
        CHECK357(r.score==oracle.seed.total&&r.ua_score==oracle.seed.ua);f::verify(stopped,source,data);++owned_checks;}
      else CHECK357(result==rs_local_spr_outcome::unavailable&&!r.retained&&!stopped.usable());++denials;}
     CHECK357(!output.current());}
   else sweep(problem,source,data,oracle,{},true);
   CHECK357(!query.current());
  }
  CHECK357(!observations.current()&&!context_owner.current()&&!query.current()&&!owner.current()&&!scratch.current());
}
void preparation_failures() {
  f::phase="preparation hard geometry, allocation and cancellation admission";
  const auto source=f::make_tree();const f::data data{};
  memory_budget observations{128*f::mib},context_owner{64*f::mib},query{64*f::mib};
  {rs_fold fold{};f::initialize(fold,observations,source,data);uint64_t ids[f::max_nodes]{};f::coordinates(fold,fold.root(),source,source.root,ids);
   rs_context context{};rs_context_metrics initialized{};error e{};
   CHECK357(context.initialize(fold,ids[unsigned(source.part)],context_owner,query,{},initialized,e));
   for(unsigned mode=0;mode<11;++mode){memory_budget owner{mode==0?0u:64*f::mib},scratch{mode==1?0u:16*f::mib};
     {rs_local_spr problem{};rs_local_spr_limits limits{};ogi::stop_source stop{};
      if(mode==2)limits.max_nodes=6;if(mode==3)limits.max_moves=17;
      if(mode==4)limits.kernel.work.max_work=0;if(mode==5)limits.kernel.tile_classes=0;
      if(mode==6){CHECK357(stop.request_stop());limits.kernel.cancellation=stop.get_token();}
      if(mode==7)limits.kernel.tile_classes=65;if(mode==8)limits.kernel.tile_classes=f::none;
      if(mode==9)limits.max_nodes=0;if(mode==10)limits.max_moves=0;
      rs_local_spr_preparation_metrics failed{};CHECK357(!problem.initialize(context,owner,scratch,limits,failed,e)&&!problem.usable()&&!failed.prepared);
      CHECK357(failed.work<=limits.kernel.work.max_work);if(mode==6)CHECK357(failed.cancelled);++denials;}
     CHECK357(!owner.current()&&!scratch.current());
   }
   memory_budget owner{64*f::mib},scratch{16*f::mib};
   {rs_local_spr problem{};rs_local_spr_limits limits{};limits.kernel.tile_classes=1;rs_local_spr_preparation_metrics prepared{};
    CHECK357(problem.initialize(context,owner,scratch,limits,prepared,e)&&prepared.prepared);++preparations;
    rs_local_spr_pair pair{};CHECK357(problem.pair_at(0,pair,e));rs_context_limits too_wide{};too_wide.tile_classes=3;
    CHECK357((too_wide.tile_classes<prepared.classes?too_wide.tile_classes:prepared.classes)>prepared.tile_classes);
    rs_local_spr_score_metrics failed{};CHECK357(!problem.score_pair(pair,too_wide,failed,e)&&!failed.completed);++denials;
    rs_context_limits exact{};exact.tile_classes=1;CHECK357(problem.score_pair(pair,exact,failed,e)&&failed.completed);}
   CHECK357(!owner.current()&&!scratch.current());
  }
  CHECK357(!observations.current()&&!context_owner.current()&&!query.current());
}
void no_eligible() {
  f::phase="two-leaf local domain complete with zero moves versus trial-limit incompleteness";
  auto source=f::make_tree();source.part=int(source.leaves);const f::data data{};
  memory_budget observations{128*f::mib},context_owner{64*f::mib},query{64*f::mib},owner{64*f::mib},scratch{16*f::mib};
  {rs_fold fold{};f::initialize(fold,observations,source,data);uint64_t ids[f::max_nodes]{};
   f::coordinates(fold,fold.root(),source,source.root,ids);const auto oracle=truth(source,data,ids);
   CHECK357(!oracle.legal.count&&oracle.legal.cuts==2);
   rs_context context{};rs_context_metrics context_metrics{};error e{};
   CHECK357(context.initialize(fold,ids[unsigned(source.part)],context_owner,query,{},context_metrics,e));
   rs_local_spr problem{};rs_local_spr_limits limits{};limits.max_nodes=3;limits.max_trials=0;
   rs_local_spr_preparation_metrics prepared{};CHECK357(problem.initialize(context,owner,scratch,limits,prepared,e));++preparations;
   CHECK357(prepared.prepared&&prepared.nodes==3&&prepared.leaves==2&&!prepared.moves&&prepared.cuts==2);
   sweep(problem,source,data,oracle,limits,true);
  }
  CHECK357(!observations.current()&&!context_owner.current()&&!query.current()&&!owner.current()&&!scratch.current());
}
void retirement() {
  f::phase="retired source/context wrappers and owned winner after prepared-owner destruction";
  const auto source=f::make_tree();const f::data data{};
  memory_budget observations{128*f::mib},context_owner{64*f::mib},query{64*f::mib},owner{64*f::mib},scratch{16*f::mib},output{64*f::mib};
  expected oracle{};
  {rs_fold point{};
   {rs_local_spr problem{};
    {rs_fold fold{};f::initialize(fold,observations,source,data);uint64_t ids[f::max_nodes]{};f::coordinates(fold,fold.root(),source,source.root,ids);
     oracle=truth(source,data,ids);rs_context context{};rs_context_metrics context_metrics{};error e{};
     CHECK357(context.initialize(fold,ids[unsigned(source.part)],context_owner,query,{},context_metrics,e));
     rs_local_spr_preparation_metrics prepared{};CHECK357(problem.initialize(context,owner,scratch,{},prepared,e));++preparations;}
    CHECK357(problem.usable()&&observations.current()>0);
    rs_local_spr_pair first{};rs_local_spr_score_metrics trial{};error e{};CHECK357(problem.pair_at(0,first,e));
    CHECK357(problem.score_pair(first,{},trial,e)&&trial.completed);++pair_checks;
    rs_local_spr_metrics selected{};CHECK357(problem.sweep(point,{.memory=&output},{},selected,e)==rs_local_spr_outcome::complete&&selected.retained&&selected.completed);
    ++sweeps;
   }
   CHECK357(!owner.current()&&!scratch.current()&&!query.current());
   f::verify(point,oracle.best,data);++owned_checks;
   char path[]="/tmp/ogi-local357-owned-XXXXXX";const auto fd=mkstemp(path);CHECK357(fd>=0&&!close(fd)&&!unlink(path));
   memory_budget writer{65552},graph_owner{128*f::mib},fold_owner{128*f::mib};rs_checkpoint_metrics checkpoint{};error e{};
   CHECK357(point.checkpoint_native(path,{&writer,&graph_owner,&fold_owner,&query},{},checkpoint,e));
   CHECK357(checkpoint.completed&&checkpoint.verified&&checkpoint.published&&checkpoint.reload_score.score==oracle.optimum.total&&checkpoint.reload_score.ua_score==oracle.optimum.ua);
   CHECK357(!writer.current()&&!graph_owner.current()&&!fold_owner.current()&&!query.current()&&!unlink(path));
  }
  CHECK357(!observations.current()&&!context_owner.current()&&!query.current()&&!owner.current()&&!scratch.current()&&!output.current());
}
}
int main() {
  matrix(false,8);matrix(true,8);matrix(false,0);matrix(false,8,false,true);matrix(false,8,true);
  preparation_failures();no_eligible();retirement();
  CHECK357(preparations>=8&&pair_checks>=250&&stem_checks>=20&&sweeps>=15&&incomplete>=8&&large_weight_cases==1);
  printf("local357 prepared=%llu pair_checks=%llu stem=%llu sweeps=%llu incomplete=%llu denials=%llu owned=%llu large_weight=%llu PASS\n",
    (unsigned long long)preparations,(unsigned long long)pair_checks,(unsigned long long)stem_checks,
    (unsigned long long)sweeps,(unsigned long long)incomplete,(unsigned long long)denials,
    (unsigned long long)owned_checks,(unsigned long long)large_weight_cases);
}
