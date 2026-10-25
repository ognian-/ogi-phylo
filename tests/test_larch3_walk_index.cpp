#include "merger_checkpoints_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wt=radius_walk_test; namespace cp=checkpoint_test; namespace bt=budgeted_command_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,golden=0x9e3779b97f4a7c15ULL;
constexpr double half_temperature=1.4426950408889634;
int failures{}; void check(bool v,int line) { if (!v) { fprintf(stderr,"cached retained walk assertion %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options options(memory_budget& m,storage_backend storage,genome_mode mode,const graph* source=nullptr) {
  load_options out{.memory=&m,.storage=storage,.genomes=mode,.max_nodes=256,.max_edges=1024};
  if (source) out.root_boundary={&source->genome_storage,source->nodes[source->root].genome}; return out;
}
struct witness { cp::step value{}; double before{},after{}; uint64_t cooling_before{},cooling_after{},nodes{}; };
// Pure ordered topology/Sankoff plus an independent rational CDF enclosure.
// Only unequal positive-T weights1 and approximately1/2 occur here. Require
// one bucket over the entire [.499999,.500001] interval, not an exp() oracle.
bool advance(wt::model& m,uint64_t& rng,uint64_t& spent,double& temperature,uint64_t& cooling,const radius_spr_walk_options& o,witness& out) {
  out={}; auto& p=out.value; auto& x=p.scan; out.before=out.after=temperature; out.cooling_before=out.cooling_after=cooling; out.nodes=m.count;
  x.initial_rng=rng; x.initial_nodes=m.slots; x.initial_edges=m.edge_slots; int32_t assigned[wt::capacity][3]{}; size_t count{};
  if (!m.score(x.baseline,x.ua,assigned) || !m.enumerate(o.radius,x.pairs,count) || count>o.pair_cap) return false;
  x.complete=true; x.count=count; x.best_score=x.baseline; x.best_ua=x.ua; p.spent_before=p.spent_after=spent; p.score=x.baseline; p.ua=x.ua;
  uint64_t eligible[wt::pair_capacity]{};
  for (uint64_t i=0;i<count;++i) { const auto& a=x.pairs[i]; if (!a.valid) { ++x.invalid; continue; }
    const auto before=m; m.apply(a.src,a.dst); const auto n=m.slots,e=m.edge_slots; m=before; m.slots=n; m.edge_slots=e; ++x.scored;
    if (a.score<x.baseline) ++x.improving; else if (a.score==x.baseline) ++x.ties; else ++x.worse;
    if (a.score<=x.baseline || a.score-x.baseline<=o.accept_threshold) eligible[x.eligible++]=i;
    if (a.score<x.best_score || (x.best!=wt::none && a.score==x.best_score && (a.src<x.pairs[x.best].src || (a.src==x.pairs[x.best].src && a.dst<x.pairs[x.best].dst)))) { x.best=i; x.best_score=a.score; x.best_ua=a.ua; }
  }
  x.scan_nodes=m.slots; x.scan_edges=m.edge_slots;
  if (x.eligible) { const bool weighted=o.selection==radius_spr_walk_selection::random_weighted;
    bool equal=true; const auto cost=[&](uint64_t i) { const auto score=x.pairs[eligible[i]].score; return score>x.baseline?score-x.baseline:0; };
    for (uint64_t i=1;i<x.eligible;++i) equal=equal&&cost(i)==cost(0);
    if (weighted && temperature<1e-10) { x.ordinal=0; for (uint64_t i=1;i<x.eligible;++i) { const auto& a=x.pairs[eligible[i]]; const auto& b=x.pairs[eligible[x.ordinal]];
        if (a.score<b.score || (a.score==b.score && (a.src<b.src || (a.src==b.src && a.dst<b.dst)))) x.ordinal=i; }
    } else if (!weighted || equal) x.ordinal=wt::choose(rng,x.eligible,x.draws);
    else { if (temperature!=half_temperature) return false; double lo{},hi{}; for (uint64_t i=0;i<x.eligible;++i) { if (cost(i)>1) return false; lo+=cost(i)?.499999:1; hi+=cost(i)?.500001:1; }
      rng+=golden; x.draws=1; const double u=double(wt::mix(rng)>>11)/9007199254740992.0; double a{},b{}; bool found{};
      for (uint64_t i=0;i<x.eligible;++i) { const double next_a=a+(cost(i)?.499999:1),next_b=b+(cost(i)?.500001:1); if (u*lo>=b && u*hi<next_a) { x.ordinal=i; found=true; } a=next_a; b=next_b; } if (!found) return false;
    }
    x.chosen=eligible[x.ordinal]; const auto& a=x.pairs[x.chosen]; p.delta=a.score>x.baseline?a.score-x.baseline:0;
    if (p.delta>o.worsening_budget-spent) p.blocked=true;
    else { x.move=m.apply(a.src,a.dst); x.committed=true; spent+=p.delta; p.spent_after=spent; p.score=a.score; p.ua=a.ua; if (weighted) { temperature*=o.cooling_rate; ++cooling; } }
  }
  x.final_rng=rng; x.final_nodes=m.slots; x.final_edges=m.edge_slots; out.after=temperature; out.cooling_after=cooling; return true;
}
void step(const radius_spr_walk_step& a,const witness& w,bool indexed,uint64_t sites) {
  const auto& p=w.value; const auto& x=p.scan; const auto& s=a.scan;
  CHECK(a.attempted && a.completed && a.selected==(x.chosen!=wt::none) && a.committed==x.committed && a.eligible==x.eligible && a.chosen_index==x.chosen && a.chosen_ordinal==x.ordinal &&
    a.initial_rng_state==x.initial_rng && a.final_rng_state==x.final_rng && a.rng_draws==x.draws && a.budget_blocked==p.blocked && a.worsening_delta==p.delta && a.worsening_spent_before==p.spent_before && a.worsening_spent_after==p.spent_after &&
    a.temperature==w.before && a.cooling_step==w.cooling_before && s.complete && s.baseline_scored && s.baseline_score==x.baseline && s.baseline_ua_score==x.ua && s.pairs==x.count && s.scored_pairs==x.scored &&
    s.invalid_pairs==x.invalid && s.query_count==1+x.scored && s.improving==x.improving && s.ties==x.ties && s.worse==x.worse && s.best_index==x.best && s.best_score==x.best_score && s.best_ua_score==x.best_ua &&
    s.initial_node_slots==x.initial_nodes && s.node_slots==x.scan_nodes && s.initial_edge_slots==x.initial_edges && s.edge_slots==x.scan_edges);
  if (x.chosen!=wt::none) { const auto& q=x.pairs[x.chosen]; CHECK(a.src==q.src && a.dst==q.dst && a.lca==q.lca && a.chosen_score==q.score && a.chosen_ua_score==q.ua); }
  const auto& index=s.index; CHECK(index.prepared==indexed);
  if (indexed) CHECK(index.active_nodes==w.nodes && index.active_sites==sites && index.mask_cells==w.nodes*sites && index.baseline_node_site_cells==w.nodes*sites && index.query_attempts==x.scored && index.queries==x.scored);
  else CHECK(!index.mask_cells && !index.mask_bytes && !index.query_attempts && !index.queries && !index.baseline_node_site_cells && !index.node_site_cells);
}
struct walk_owner { memory_budget work{32*mib},score{16*mib}; working_tree tree{}; radius_spr_candidate pairs[128]{}; radius_spr_walk_step steps[3]{}; };
struct output_owner { memory_budget memory{32*mib}; graph value{}; };
radius_spr_walk_job job(walk_owner& o,const graph& source,storage_backend storage,genome_mode mode,uint64_t id,const radius_spr_walk_options& policy,bool indexed) {
  radius_spr_walk_job j{.id=id,.working=&o.tree,.memory=&o.score,.options=options(o.score,storage,mode,&source),.algorithm={2,8,1000000},.operation=policy,
    .leaf_access=storage==storage_backend::chain?working_fitch_leaf_access::point:working_fitch_leaf_access::stream,.candidates=o.pairs,.candidate_capacity=128,.steps=o.steps,.step_capacity=3};
  j.scoring=indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree; return j;
}
bool live(const working_tree& t,const wt::model& m) {
  if (!t.usable() || t.trial_pending() || t.node_slots()!=m.slots || t.edge_slots()!=m.edge_slots || t.live_node_count()!=m.count) return false;
  for (uint64_t n=0;n<m.slots;++n) { const auto& a=t.node_at(n); const auto& b=m.nodes[n]; if (a.active!=b.active) return false; if (!a.active) continue;
    if (a.kind!=b.kind || a.child_count!=b.degree || (n!=m.root && a.parent_edge!=b.incoming)) return false; auto e=a.first_child;
    for (uint64_t c=0;c<b.degree;++c) { if(e==spr_no_id || t.edge_at(e).child!=b.children[c])return false; e=t.edge_at(e).next; } if(e!=spr_no_id)return false;
  }
  for(uint64_t e=0;e<m.edge_slots;++e){const auto& a=t.edge_at(e);const auto& b=m.edges[e];if(a.active!=b.active || (a.active&&(a.parent!=b.parent||a.child!=b.child||final_context_test::bits(a.weight)!=final_context_test::bits(b.weight))))return false;}return true;
}
void journal(const radius_spr_candidate* actual,const witness& w) {
  for (uint64_t i=0;i<w.value.scan.count;++i) { const auto& a=actual[i]; const auto& b=w.value.scan.pairs[i];
    CHECK(a.attempted && a.src==b.src && a.dst==b.dst && a.lca==b.lca && a.valid==b.valid && a.scored==b.valid);
    if (b.valid) CHECK(a.score==b.score && a.ua_score==b.ua);
  }
}
bool assigned(walk_owner& owner,output_owner& out,const graph& source,const wt::model& expected,storage_backend storage,genome_mode mode,error& e) {
  graph projection{}; working_fitch_job j{.input=&owner.tree,.memory=&out.memory,.options=options(out.memory,storage,mode),.algorithm={2,8,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&out.value};
  return run_working_fitch(j)&&wt::exact_output(source,expected,out.value);
}
void native(unsigned kind,bool weighted,storage_backend storage,genome_mode mode,unsigned workers) {
  output_owner outputs[6]{}; memory_budget validation{16*mib}; error e{};
  { memory_budget source_memory{32*mib},control{16*mib}; graph source{};
    REQUIRE(kind==1?bt::source(source,options(source_memory,storage,mode),e):radius_test::fixture(source,options(source_memory,storage,mode),e,kind==3?1:0,kind==2));
    const uint64_t id=kind==1?(weighted?9:4):12,steps=kind==0?1:3;
    radius_spr_walk_options policy{kind==1?3u:2u,kind==1?64u:8u,steps,2718,kind==1?1u:0u,kind==1?1u:0u};
    if(weighted){policy.selection=radius_spr_walk_selection::random_weighted;policy.initial_temperature=half_temperature;policy.cooling_rate=0;}
    wt::model expected{},models[3]{}; REQUIRE(expected.initialize(source)); witness predicted[3]{};
    uint64_t rng=wt::keyed(2718,id),spent{},cooling{},sites{}; double temperature=weighted?half_temperature:0;
    for(unsigned p=1;p<=3;++p){bool active=fitch_test::base(source,source.root,int32_t(p))!=0;for(uint64_t n=0;n<source.nodes.size();++n)if(source.nodes[n].kind==node_kind::leaf)active=active||fitch_test::base(source,n,int32_t(p))!=0;sites+=active;}
    for(uint64_t s=0;s<steps;++s){REQUIRE(advance(expected,rng,spent,temperature,cooling,policy,predicted[s]));models[s]=expected;}
    if(kind==0)CHECK(predicted[0].value.scan.baseline==2&&predicted[0].value.score==1&&!predicted[0].value.ua&&predicted[0].value.scan.chosen==3);
    if(kind==1&&!weighted){constexpr uint64_t score[]{2,3,2},chosen[]{22,35,25};for(unsigned s=0;s<3;++s)CHECK(predicted[s].value.score==score[s]&&predicted[s].value.scan.chosen==chosen[s]);CHECK(spent==1);}
    if(kind==1&&weighted)CHECK(predicted[0].value.score==3&&predicted[1].value.score==2&&predicted[1].value.scan.chosen==12&&spent==1&&cooling==3&&temperature==0);
    walk_owner owners[6]{}; for(auto& o:owners)REQUIRE(o.tree.initialize(source,options(o.work,storage,mode,&source),e,{steps*(policy.pair_cap+1)}));
    fitch_test::frozen frozen{source}; sampling_executor executor{}; REQUIRE(executor.initialize(4,{.memory=&control,.workers=workers,.aggregate_owned_bytes=1024*mib},e)); sampling_spr_batch_metrics batch{};
    radius_spr_walk_job mono[2]{job(owners[0],source,storage,mode,id,policy,false),job(owners[1],source,storage,mode,id,policy,true)};
    // Equal keyed controls belong to separate batches: IDs are unique within
    // one batch. Keep the SAME scientific RNG key for every scoring mode.
    for(auto& j:mono){REQUIRE(executor.run_radius_spr_walk(&j,1,batch,e));CHECK(batch.succeeded==1&&batch.workers_used==1);}
    for(unsigned m=0;m<2;++m){for(uint64_t s=0;s<steps;++s)step(owners[m].steps[s],predicted[s],m,sites);journal(owners[m].pairs,predicted[steps-1]);CHECK(live(owners[m].tree,expected)&&!owners[m].score.current()&&frozen.unchanged(source));}
    radius_spr_walk_job split[4]{}; auto segment=policy;segment.max_steps=1;
    for(unsigned m=0;m<4;++m){split[m]=job(owners[m+2],source,storage,mode,id,segment,m==1||m==3);split[m].continuation.enabled=true;}
    for(uint64_t s=0;s<steps;++s){for(unsigned m=0;m<4;++m){split[m].status=sampling_job_status::pending;const bool indexed=m==1||(m==2&&s==1)||(m==3&&s!=1);split[m].scoring=indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree;}
      for(auto& j:split){REQUIRE(executor.run_radius_spr_walk(&j,1,batch,e));CHECK(batch.succeeded==1&&batch.workers_used==1);}
      for(unsigned m=0;m<4;++m){const auto& j=split[m];const auto& p=predicted[s];const bool indexed=j.scoring==working_fitch_scoring::affected_ancestors;
        step(owners[m+2].steps[0],p,indexed,sites);journal(owners[m+2].pairs,p);CHECK(live(owners[m+2].tree,models[s])&&!owners[m+2].score.current()&&j.report.score==p.value.score&&j.report.ua_score==p.value.ua&&
          j.continuation.rng_state==p.value.scan.final_rng&&j.continuation.worsening_spent==p.value.spent_after&&j.continuation.temperature==p.after&&j.continuation.cooling_step==p.cooling_after&&frozen.unchanged(source));
      }
    }
    for(unsigned m=0;m<6;++m)REQUIRE(assigned(owners[m],outputs[m],source,expected,storage,mode,e));CHECK(frozen.unchanged(source));
  }
  for(unsigned m=0;m<6;++m)CHECK(validate_semantics(outputs[m].value,options(validation,storage,mode,&outputs[m].value),e)&&larch3_test::same_graph(outputs[0].value,outputs[m].value));
}
void retained(const char* path,const graph& source,bool six,bool weighted,bool checkpoints,storage_backend storage,unsigned workers,bool indexed) {
  const uint64_t count=4,steps=six?2:3,start=six?9:12; radius_spr_walk_options policy{six?3u:2u,six?64u:8u,steps,2718,six?1u:0u,six?1u:0u};
  if(weighted){policy.selection=radius_spr_walk_selection::random_weighted;policy.initial_temperature=six?half_temperature:.75;policy.cooling_rate=six?0:.5;}
  wt::model trees[4]{},initial{}; witness expected[3][4]{}; uint64_t rng[4]{},spent[4]{},cooling[4]{}; double temperature[4]{}; cp::union_model all{};
  REQUIRE(initial.initialize(source)&&all.add(initial,six));
  for(unsigned i=0;i<count;++i){trees[i]=initial;rng[i]=wt::keyed(2718,start+i);temperature[i]=weighted?policy.initial_temperature:0;REQUIRE(all.add(initial,six));}
  for(uint64_t s=0;s<steps;++s)for(unsigned i=0;i<count;++i){REQUIRE(advance(trees[i],rng[i],spent[i],temperature[i],cooling[i],policy,expected[s][i]));REQUIRE(expected[s][i].value.scan.committed);if(checkpoints)REQUIRE(all.add(trees[i],six));}
  if(!checkpoints)for(auto& tree:trees)REQUIRE(all.add(tree,six));
  if(six)CHECK(expected[0][0].value.score==3&&expected[1][0].value.score==2&&expected[1][0].value.scan.chosen==12&&spent[0]==1&&cooling[0]==2&&rng[0]==5333878299629433087ULL);
  memory_budget main{64*mib},validation{16*mib}; error e{}; auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;o.radius_scoring=indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree;
  {larch3::workspace w{main,o};larch3::object_handle raw{},prior{},held[15]{},out{};larch3::merger_handle h{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.load("input",path,raw,e)&&w.begin_merger("builder",raw,h,begin,e)&&w.drop_graph(raw,e)&&w.publish_merger_prepared("prior",h,prior,publication,e));
    const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    for(unsigned i=0;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto held_limits=w.reserved_bytes(),main_current=main.current();larch3::resident_merger_walk_report final{};larch3::resident_merger_walk_checkpoints_report checkpoints_report{};
    REQUIRE(checkpoints?w.walk_merger_checkpoints(h,1979,start,count,policy,checkpoints_report,e):w.walk_merger(h,1979,start,count,policy,final,e));
    const auto& phase=checkpoints?checkpoints_report.phase:final.phase;const auto& merge=checkpoints?checkpoints_report.merge:final.merge;const auto reserve=checkpoints?checkpoints_report.reserved_bytes:final.reserved_bytes;
    CHECK(phase.search.succeeded==4&&phase.search.workers_used==workers&&merge.graphs_added==all.inputs&&merge.source_nodes==all.source_nodes&&merge.source_edges==all.source_edges&&
      reserve==held_limits+o.output_bytes+o.controller_bytes+count*(o.working_bytes+o.output_bytes+(indexed?o.score_bytes:0))&&w.object_count()==16&&main.current()==main_current&&frozen.unchanged(*original));
    for(unsigned i=0;i<count;++i){const auto& r=phase.jobs[i].search;const auto& last=expected[steps-1][i];const auto& budget=phase.jobs[i].scoring_budget;
      CHECK(r.score==last.value.score&&r.ua_score==last.value.ua&&r.final_rng_state==rng[i]&&r.trajectory_spent_after==spent[i]&&r.temperature_after==temperature[i]&&r.cooling_step_after==cooling[i]&&!budget.current_bytes);
      if(indexed)CHECK(budget.limit_bytes==o.score_bytes&&budget.allocations&&budget.peak_bytes);else CHECK(!budget.limit_bytes&&!budget.allocations&&!budget.peak_bytes);
      if(checkpoints){CHECK(checkpoints_report.final[i].rng_state==rng[i]&&checkpoints_report.final[i].checkpoint_added==steps);for(uint64_t s=0;s<steps;++s){const auto& row=checkpoints_report.level[s].jobs[i];CHECK(row.active&&row.segment.last.scan.index.prepared==indexed&&row.segment.last.chosen_index==expected[s][i].value.scan.chosen&&row.segment.final_rng_state==expected[s][i].value.scan.final_rng);}}
      else CHECK(r.accepted_steps==steps&&r.last.scan.index.prepared==indexed);
    }
    REQUIRE(w.drop_graph(held[0],e)&&w.publish_merger_prepared("owned",h,out,publication,e));const auto* result=w.graph_view(out,e);REQUIRE(result);fitch_test::frozen owned{*result};
    for(unsigned i=1;i<15;++i)REQUIRE(w.drop_graph(held[i],e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(owned.unchanged(*result)&&frozen.unchanged(*original)&&all.matches(*result)&&validate_semantics(*result,{.memory=&validation},e)&&validate_semantics_dense(*result,{.memory=&validation},e));
  }CHECK(!main.current()&&!validation.current());
}
}
int main(){
  const storage_backend storage[]{storage_backend::chain,storage_backend::cdra};
  for(auto backing:storage){const auto mode=backing==storage_backend::chain?genome_mode::shared:genome_mode::copied;const unsigned workers=backing==storage_backend::chain?1:4;
    native(0,false,backing,mode,workers);native(1,false,backing,mode,workers);native(1,true,backing,mode,workers);native(2,false,backing,mode,workers);native(3,false,backing,mode,workers);
    char directory[]="/tmp/ogi-cached-walk-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};memory_budget memory{32*mib},writer{8*mib};graph sources[2]{};error e{};
    for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);if(!(i?bt::source(sources[i],options(memory,backing,mode),e):cp::tiny_source(sources[i],options(memory,backing,mode),e,true))||!save_native(sources[i],paths[i],writer,e))return 1;}
    const bool policies[]{false,true};for(auto indexed:policies)for(auto checkpoint:policies){retained(paths[0],sources[0],false,true,checkpoint,backing,workers,indexed);retained(paths[1],sources[1],true,true,checkpoint,backing,workers,indexed);}
    for(const auto& path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  }return failures?1:0;
}
