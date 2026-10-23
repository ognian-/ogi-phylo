#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rf=weighted_refresh_test;namespace wr=weighted_radii_test;namespace wt=radius_walk_test;
namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"weighted refresh science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
struct inventory{larch3::object_handle h[16]{};size_t count{};void add(larch3::object_handle x){h[count++]=x;}};
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& h,error& e){
  if(!w.load(name,path,h,e))return false;held.add(h);return true;}
bool assigned(larch3::workspace& w,const char* path,inventory& held,larch3::object_handle& tree,error& e){
  larch3::object_handle source{},raw{},out[4]{};if(!load(w,"source",path,held,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;
  held.add(raw);const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report r{};
  if(!w.fitch_trees(&request,1,out,r,e))return false;tree=out[0];held.add(tree);return true;}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));
  larch3::object_handle h{};if(!load(w,name,path,held,h,e))return false;}return w.object_count()==16;}
bool publish(larch3::workspace& w,larch3::merger_handle merger,inventory& held,larch3::object_handle& out,error& e){
  for(size_t i=0;i<held.count;++i)if(!w.drop_graph(held.h[i],e))return false;larch3::resident_merger_publish_report p{};
  if(!w.publish_merger("survivor",merger,out,p,e))return false;larch3::resident_merger_retire_report r{};return w.retire_merger(merger,r,e);}
void ownership(const larch3::resident_merger_auto_radii_report& r,const larch3::workspace_options& o,uint64_t held){
  const auto& c=r.last.common;CHECK(r.completed&&!r.cancelled&&c.completed&&c.caller_report_bytes==sizeof(r)&&
    c.reserved_bytes==held+o.controller_bytes+o.working_bytes+2*o.output_bytes+
      (r.operation.scoring.novelty_coefficient?r.operation.scoring.query_bytes:0)+(r.operation.refresh_whole?r.operation.refresh_source_bytes:0)&&
    !c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&!c.extracted[0].current_bytes&&!r.refresh_source.current_bytes&&
    r.refresh_source.limit_bytes==(r.operation.refresh_whole?r.operation.refresh_source_bytes:0)&&!c.phase.preparation.prepared&&!c.phase.sampling.submitted);
}
void core(const char* const* paths,storage_backend backing,uint32_t workers,bool enabled,uint64_t stages){
  const larch3::weighted_collect_options scoring{.query_bytes=0};wr::membership unused{};
  const uint64_t baseline[]{4,3,2},allowed[]{12,10,4},negative[]{2,2,0},index[]{6,18,0},src[]{4,6,0},dst[]{7,9,0};
  for(unsigned g=0;g<3;++g){rf::named_tree literal{};REQUIRE(rf::generation(g,literal));weighted_best_test::prediction p{};
    REQUIRE(wr::predict(literal.tree,uint64_t{2}<<g,unused,scoring,p));CHECK(p.baseline==baseline[g]&&!p.ua&&p.valid==(g?24:12)&&p.evaluated==allowed[g]&&p.negative==negative[g]);
    if(g<2)CHECK(p.best[0].index==index[g]&&p.best[0].move.src==src[g]&&p.best[0].move.dst==dst[g]&&p.best[0].move.score==baseline[g+1]);
    if(g==1)CHECK(literal.names[5]=='c'&&literal.names[6]=='b'&&literal.tree.nodes[4].bases[0]==1);
    if(g==2)CHECK(literal.names[7]=='d'&&literal.names[8]=='b'&&literal.tree.nodes[4].bases[0]==0&&literal.tree.nodes[4].bases[1]==1);}
  memory_budget main{64*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle base{},tree{};REQUIRE(load(w,"base",paths[0],held,base,e));
    larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",base,merger,begin,e)&&assigned(w,paths[1],held,tree,e));
    const auto* source=w.graph_view(tree,e);const auto* raw=w.graph_view(held.h[1],e);REQUIRE(source&&raw);CHECK(wt::exact_output(*raw,wr::fixed(),*source));
    fitch_test::frozen frozen{*source};REQUIRE(fill(w,paths[0],held,e));const auto held_bytes=w.reserved_bytes();
    const larch3::automatic_clade_options selection{.switch_after=1,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    const larch3::weighted_radius_options operation{.scoring=scoring,.max_stages=stages,.refresh_whole=enabled,.refresh_seed=1979,.refresh_source_bytes=32*mib};
    larch3::resident_merger_auto_radii_report r{};REQUIRE(w.collect_merger_auto_radii(merger,&tree,1,12,selection,operation,r,e));ownership(r,o,held_bytes);
    const auto& c=r.last.common;const auto generations=enabled?stages-1:0;
    CHECK(r.completed_stages==stages&&r.refresh_attempts==generations&&r.refresh_completed==generations&&r.source_generation[0]==generations&&
      r.working_initializations[0]==1+generations&&r.temporary_initializations[0]==generations&&r.private_whole_source[0]==enabled&&
      r.working_ready[0]&&r.depth[0]==4&&r.radius_bound[0]==8&&r.baseline_added==stages&&r.alternatives_added==(enabled?2:stages)&&
      r.public_add_attempts==r.baseline_added+r.alternatives_added&&c.baseline_score[0].score==(enabled?baseline[stages-1]:4)&&
      c.phase.jobs[0].search.baseline_score==(enabled?baseline[stages-1]:4)&&w.object_count()==16&&frozen.unchanged(*source));
    for(uint64_t s=0;s<stages;++s)CHECK(r.stages[s].source_generation[0]==(enabled?s:0)&&r.stages[s].initial_node_slots[0]==(enabled?10:s==0?10:s==1?35:80)&&
      r.stages[s].scored_pairs==(s?24:12)&&r.stages[s].evaluated==(enabled?allowed[s]:s?20:12)&&r.stages[s].selected==(enabled&&s==2?0:1));
    if(stages==2)CHECK(r.last.selected[0][0].move.candidate_index==(enabled?18:12)&&r.last.selected[0][0].move.src==(enabled?6:4)&&r.last.selected[0][0].move.dst==9);
    const uint64_t imports=1+stages+(enabled?2:stages);CHECK(c.merge.graphs_added==imports&&c.merge.source_nodes==11+10*(imports-1)&&
      c.merge.source_edges==12+9*(imports-1)&&c.status.nodes==19&&c.status.edges==31&&c.merge.duplicate_nodes==c.merge.source_nodes-imports-18&&
      c.merge.duplicate_edges==c.merge.source_edges-31);
    if(enabled){const auto& last=r.last_refresh;const auto& row=last.rows[0];CHECK(last.complete&&last.count==1&&last.generation==generations&&
      last.snapshot.complete&&last.snapshot.validated&&last.preparation.prepared&&last.preparation.minimum_mutations==baseline[stages-1]&&
      row.assigned&&row.initialized&&row.controlled&&row.id==12+generations&&row.score==baseline[stages-1]&&!row.ua_score&&
      row.sampling.selected_nodes==10&&row.sampling.selected_edges==9&&row.sampling.selected_mutations==baseline[stages-1]&&!row.sampling.rng_draws&&
      row.old_depth==4&&row.new_depth==4&&row.old_bound==8&&row.new_bound==8&&row.temporary_working.node_slots==10&&!row.temporary_working.trial_started&&
      r.retired_work[0].generations==generations&&r.retired_work[0].node_slots==(stages==2?35:80)&&r.retired_work[0].edge_slots==(stages==2?109:258)&&
      r.retired_work[0].trial_started==(stages==2?25:60)&&c.phase.jobs[0].working.node_slots==(stages==2?45:38)&&
      c.phase.jobs[0].working.edge_slots==(stages==2?149:121)&&c.extracted[0].allocations&&r.refresh_source.allocations);}
    else CHECK(!r.last_refresh.attempted&&!r.refresh_source.allocations&&!c.extracted[0].allocations&&c.phase.jobs[0].working.node_slots==80&&c.phase.jobs[0].working.edge_slots==289);
    larch3::object_handle out{};REQUIRE(publish(w,merger,held,out,e));CHECK(ac::science(*w.graph_view(out,e),enabled?rf::complete():wr::fixed_expected(2)));w.clear();
  }
  CHECK(!main.current());
}
void shrink(const char* const* paths,storage_backend backing,uint32_t workers){
  constexpr uint64_t golden=0x9e3779b97f4a7c15ULL;const auto state=uint64_t{1979}^wt::mix(uint64_t{13}+golden),raw=wt::mix(state+golden);
  CHECK(state==14180207640020094276ULL&&raw==12912118647699176559ULL&&raw%3==0); // STAR, AB|C, AC|B canonical minimum alternatives.
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle base{},tree{};REQUIRE(load(w,"base",paths[2],held,base,e));
    larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",base,merger,begin,e)&&assigned(w,paths[3],held,tree,e)&&fill(w,paths[2],held,e));
    const auto* source=w.graph_view(tree,e);REQUIRE(source);fitch_test::frozen frozen{*source};const auto held_bytes=w.reserved_bytes();
    const larch3::automatic_clade_options selection{.switch_after=1,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=16};
    const larch3::weighted_radius_options operation{.scoring={.parsimony_coefficient=0,.novelty_coefficient=-1,.max_moves=1,.query_bytes=16*mib},
      .max_stages=2,.refresh_whole=true,.refresh_seed=1979,.refresh_source_bytes=32*mib};
    larch3::resident_merger_auto_radii_report r{};REQUIRE(w.collect_merger_auto_radii(merger,&tree,1,12,selection,operation,r,e));ownership(r,o,held_bytes);
    const auto& c=r.last.common;const auto& refresh=r.last_refresh;const auto& row=refresh.rows[0];
    CHECK(r.attempted_stages==1&&r.completed_stages==1&&r.radius_bound_reached&&!r.stage_limit_reached&&r.row_complete[0]&&
      r.depth[0]==1&&r.radius_bound[0]==2&&r.source_generation[0]==1&&r.stages[0].source_generation[0]==0&&
      r.baseline_added==1&&r.alternatives_added==1&&r.public_add_attempts==2&&r.refresh_completed==1&&r.working_initializations[0]==2&&r.temporary_initializations[0]==1&&
      r.last.selected[0][0].move.candidate_index==2&&r.last.selected[0][0].move.src==3&&r.last.selected[0][0].move.dst==4&&
      refresh.complete&&refresh.next_radius==4&&refresh.preparation.minimum_mutations==0&&row.score==0&&row.ua_score==0&&row.id==13&&
      row.old_depth==2&&row.new_depth==1&&row.old_bound==4&&row.new_bound==2&&row.sampling.choice_groups==1&&row.sampling.rng_draws==1&&
      row.sampling.selected_nodes==5&&row.sampling.selected_edges==4&&row.sampling.selected_mutations==0&&row.nodes==5&&row.edges==4&&
      r.retired_work[0].node_slots==15&&r.retired_work[0].edge_slots==41&&r.retired_work[0].trial_started==9&&
      c.phase.jobs[0].working.node_slots==5&&c.phase.jobs[0].working.edge_slots==4&&!c.phase.jobs[0].working.trial_started&&
      c.merge.graphs_added==3&&c.merge.source_nodes==17&&c.merge.source_edges==14&&c.merge.duplicate_nodes==6&&!c.merge.duplicate_edges&&
      c.status.nodes==9&&c.status.edges==14&&frozen.unchanged(*source)&&w.object_count()==16);
    larch3::object_handle out{};REQUIRE(publish(w,merger,held,out,e));CHECK(wr::science(*w.graph_view(out,e),rf::shrink(),scratch,e));w.clear();
  }
  CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-weighted-refresh-XXXXXX";if(!mkdtemp(directory))return 1;char paths[4][512]{};const char* names[4]{};
  for(unsigned i=0;i<4;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    const load_options options{.memory=&memory};const bool emitted=i==0?ac::ct::emit(source,options,e):i==1?ac::ct::selected_tree(source,options,e):fc::emit(wr::tiny(i==2),source,options,e);
    if(!emitted||!save_native(source,paths[i],writer,e)){fprintf(stderr,"weighted refresh fixture: %s\n",e.message);return 1;}}
  core(names,storage_backend::chain,1,false,2);core(names,storage_backend::chain,1,true,2);core(names,storage_backend::cdra,4,true,2);
  core(names,storage_backend::chain,1,true,3);shrink(names,storage_backend::chain,1);shrink(names,storage_backend::cdra,4);
  for(auto path:names)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("independent CURRENT refresh generations, keyed bound shrink and source-free science pass");return failures?1:0;}
