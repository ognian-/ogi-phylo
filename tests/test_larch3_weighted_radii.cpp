#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wr=weighted_radii_test;namespace wb=weighted_best_test;namespace wt=radius_walk_test;
namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"weighted radii science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
struct inventory{larch3::object_handle h[16]{};size_t count{};void add(larch3::object_handle x){h[count++]=x;}};
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& h,error& e){
  if(!w.load(name,path,h,e))return false;held.add(h);return true;}
bool assigned(larch3::workspace& w,const char* path,inventory& held,larch3::object_handle& tree,error& e){
  char sn[24]{},rn[24]{},tn[24]{};snprintf(sn,sizeof sn,"source%u",unsigned(held.count));
  snprintf(rn,sizeof rn,"raw%u",unsigned(held.count));snprintf(tn,sizeof tn,"tree%u",unsigned(held.count));
  larch3::object_handle source{},raw{},out[4]{};if(!load(w,sn,path,held,source,e)||!w.sample(rn,source,1979,12,raw,e))return false;
  held.add(raw);const larch3::resident_fitch_request request{raw,tn};larch3::resident_fitch_report r{};
  if(!w.fitch_trees(&request,1,out,r,e))return false;tree=out[0];held.add(tree);return true;}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));
  larch3::object_handle h{};if(!load(w,name,path,held,h,e))return false;}return w.object_count()==16;}
bool publish(larch3::workspace& w,larch3::merger_handle merger,inventory& held,larch3::object_handle& output,error& e){
  for(size_t i=0;i<held.count;++i)if(!w.drop_graph(held.h[i],e))return false;larch3::resident_merger_publish_report p{};
  if(!w.publish_merger("survivor",merger,output,p,e))return false;larch3::resident_merger_retire_report r{};return w.retire_merger(merger,r,e);}
void retired(const larch3::resident_merger_auto_radii_report& r,const larch3::workspace_options& o,uint64_t held,uint64_t count,bool query){
  const auto& c=r.last.common;CHECK(r.completed&&!r.cancelled&&c.completed&&!c.cancelled&&c.problem==errc::none&&
    c.caller_report_bytes==sizeof(r)&&!c.phase.preparation.prepared&&!c.phase.sampling.submitted&&
    c.reserved_bytes==held+o.controller_bytes+count*(o.working_bytes+2*o.output_bytes+(query?r.operation.scoring.query_bytes:0))&&
    !c.controller.current_bytes&&c.baseline_score_batch.submitted==count);
  for(uint64_t i=0;i<count;++i)CHECK(!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes&&
    !r.last.query[i].current_bytes&&r.last.query[i].limit_bytes==(query?r.operation.scoring.query_bytes:0)&&
    c.phase.jobs[i].working.planned_additional_node_slots==r.operation.max_stages*(2*c.operation.pair_cap+r.operation.scoring.max_moves));
}
void fixed(const char* const* paths,storage_backend backing,uint32_t workers,uint64_t stages,bool legacy=false){
  const auto model=wr::fixed();wr::membership unused{};const larch3::weighted_collect_options policy{.max_moves=1,.query_bytes=0};
  const uint64_t n=stages<3?stages:3,radius[]{2,4,8},pairs[]{20,32,32},valid[]{12,24,24},allowed[]{12,20,20},negative[]{2,6,6},
    slots[]{10,35,80,125},edges[]{9,109,289,469},index[]{6,12,12},dst[]{7,9,9};
  wt::pair scored[wt::pair_capacity]{};size_t pair_count{};REQUIRE(model.enumerate(4,scored,pair_count)&&pair_count==32);
  const uint64_t worse[]{5,6,27,31};for(auto i:worse)CHECK(scored[i].valid&&scored[i].score==5); // delta+1 is outside the SAME default domain.
  for(unsigned s=0;s<3;++s){wb::prediction p{};REQUIRE(wr::predict(model,radius[s],unused,policy,p));
    CHECK(p.baseline==4&&!p.ua&&p.pairs==pairs[s]&&p.valid==valid[s]&&p.evaluated==allowed[s]&&p.negative==negative[s]&&
      p.best[0].index==index[s]&&p.best[0].move.src==4&&p.best[0].move.dst==dst[s]&&p.best[0].move.score==(s?2:3));}
  const auto expected=wr::fixed_expected(unsigned(n));CHECK(expected.nodes==(n==1?17:19)&&expected.count==(n==1?26:31)&&expected.mutations==(n==1?18:20));
  uint64_t worlds[16]{},count{},minimum=__UINT64_MAX__;REQUIRE(ac::world_scores(expected,0,worlds,count));
  for(uint64_t i=0;i<count;++i)if(worlds[i]<minimum)minimum=worlds[i];CHECK(minimum==(n==1?3:2));
  memory_budget main{64*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle base{},tree{};REQUIRE(load(w,"base",paths[0],held,base,e));
    larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",base,merger,begin,e)&&assigned(w,paths[1],held,tree,e));
    const auto* source=w.graph_view(tree,e);const auto* original=w.graph_view(held.h[1],e);REQUIRE(source&&original);
    CHECK(wt::exact_output(*original,model,*source));fitch_test::frozen frozen{*source};REQUIRE(fill(w,paths[0],held,e));const auto held_bytes=w.reserved_bytes();
    const larch3::automatic_clade_options selection{.switch_after=1,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    const larch3::weighted_radius_options operation{.scoring=policy,.max_stages=stages};larch3::resident_merger_auto_radii_report r{};
    if(legacy){REQUIRE(w.collect_merger_auto_best(merger,&tree,1,12,selection,policy,r.last,e));}
    else{REQUIRE(w.collect_merger_auto_radii(merger,&tree,1,12,selection,operation,r,e));retired(r,o,held_bytes,1,false);
      CHECK(r.depth[0]==4&&r.radius_bound[0]==8&&r.completed_stages==n&&r.attempted_stages==n&&r.completed_per_row[0]==n&&
        r.row_complete[0]==(stages>=3)&&r.radius_bound_reached==(stages>=3)&&r.stage_limit_reached==(stages<3)&&
        r.baseline_added==n&&r.alternatives_added==n&&r.public_add_attempts==2*n);
      for(uint64_t s=0;s<n;++s){const auto& t=r.stages[s];CHECK(t.index==s&&t.radius==radius[s]&&t.active_count==1&&t.active[0]&&t.attempted&&t.completed&&
        !t.cancelled&&t.baseline_added==1&&t.alternatives_added==1&&t.public_add_attempts==2&&t.pairs==pairs[s]&&t.scored_pairs==valid[s]&&
        t.scan_queries==valid[s]+1&&t.evaluated==allowed[s]&&t.negative==negative[s]&&t.selected==1&&t.evaluation_batches==allowed[s]&&
        t.import_batches==1&&!t.novelty_queries&&!t.partition_prefix&&t.initial_node_slots[0]==slots[s]&&t.final_node_slots[0]==slots[s+1]);}}
    const auto& c=r.last.common;const auto& search=c.phase.jobs[0].search;const auto& work=c.phase.jobs[0].working;
    CHECK(w.object_count()==16&&c.operation.radius==2&&c.phase.radius==radius[n-1]&&c.baseline[0].score==4&&!c.baseline[0].ua_score&&
      c.baseline_score[0].score==4&&!c.baseline_score[0].ua_score&&search.baseline_score==4&&!search.baseline_ua_score&&
      r.last.selected[0][0].move.candidate_index==index[n-1]&&r.last.selected[0][0].move.src==4&&r.last.selected[0][0].move.dst==dst[n-1]&&
      c.merge.graphs_added==1+2*n&&c.merge.source_nodes==11+20*n&&c.merge.source_edges==12+18*n&&c.status.nodes==expected.nodes&&c.status.edges==expected.count&&
      c.merge.duplicate_nodes==c.merge.source_nodes-c.merge.graphs_added-(expected.nodes-1)&&c.merge.duplicate_edges==c.merge.source_edges-expected.count&&
      work.node_slots==slots[n]&&work.edge_slots==edges[n]&&!work.trial_committed&&work.trial_started==slots[n]-10&&work.trial_rolled_back==work.trial_started&&
      !c.rows[0].selection.attempted&&!c.rows[0].selection.rng_draws&&c.rows[0].whole&&!c.rows[0].extracted&&frozen.unchanged(*source));
    larch3::object_handle out{};REQUIRE(publish(w,merger,held,out,e));CHECK(ac::science(*w.graph_view(out,e),expected));w.clear();
  }CHECK(!main.current());
}
void proper(const char* const* paths,storage_backend backing,uint32_t workers){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle c{},g{},tree{};REQUIRE(load(w,"baseC",paths[2],held,c,e)&&load(w,"baseG",paths[3],held,g,e));
    larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};
    REQUIRE(w.begin_merger("builder",c,merger,begin,e)&&w.add_merger(merger,g,add,e)&&assigned(w,paths[4],held,tree,e)&&fill(w,paths[2],held,e));
    const auto* source=w.graph_view(tree,e);REQUIRE(source);fitch_test::frozen frozen{*source};const auto held_bytes=w.reserved_bytes();
    const larch3::automatic_clade_options selection{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=3,.selection_seed=1979,.radius=2,.pair_cap=16};
    const larch3::weighted_radius_options operation{.scoring={.parsimony_coefficient=1,.novelty_coefficient=-1,.max_moves=1,.query_bytes=16*mib},.max_stages=2};
    wr::membership membership{};const auto model=wb::proper();REQUIRE(membership.add(model,true));
    for(unsigned s=0;s<2;++s){wb::prediction p{};REQUIRE(wr::predict(model,s?4:2,membership,operation.scoring,p,true));
      CHECK(p.pairs==8&&p.valid==4&&p.evaluated==4&&!p.baseline&&!p.ua&&p.negative==(s?2:4)&&p.best[0].index==(s?4:2)&&
        p.best[0].move.src==(s?4:3)&&p.best[0].move.dst==5&&p.best[0].novelty==2&&p.best[0].cost==-2);
      auto candidate=model;candidate.apply(p.best[0].move.src,p.best[0].move.dst);REQUIRE(membership.add(candidate,true));}
    larch3::resident_merger_auto_radii_report r{};REQUIRE(w.collect_merger_auto_radii(merger,&tree,1,12,selection,operation,r,e));retired(r,o,held_bytes,1,true);
    const auto& a=r.last.common;CHECK(r.completed_stages==2&&r.radius_bound_reached&&!r.stage_limit_reached&&r.depth[0]==2&&r.radius_bound[0]==4&&
      r.baseline_added==2&&r.alternatives_added==2&&r.public_add_attempts==4&&r.stages[0].partition_prefix&&r.stages[1].partition_prefix>r.stages[0].partition_prefix&&
      r.stages[0].negative==4&&r.stages[1].negative==2&&r.stages[0].novelty_queries==4&&r.stages[1].novelty_queries==4&&
      r.last.selected[0][0].move.candidate_index==4&&r.last.selected[0][0].move.src==4&&r.last.selected[0][0].move.dst==5&&r.last.selected[0][0].novel_partitions==2&&
      a.rows[0].proper&&a.rows[0].extracted&&a.rows[0].boundary_entries==1&&!a.rows[0].selection.rng_draws&&a.rows[0].selection.selected_node==2&&
      a.merge.graphs_added==2&&a.merge.source_nodes==16&&a.merge.source_edges==14&&a.merge.fragment_calls==4&&a.merge.fragment_context_attachments==8&&
      a.merge.duplicate_nodes==20&&a.merge.duplicate_edges==10&&a.status.nodes==15&&a.status.edges==28&&
      a.phase.jobs[0].working.node_slots==24&&a.phase.jobs[0].working.edge_slots==77&&r.stages[0].initial_node_slots[0]==6&&r.stages[0].final_node_slots[0]==15&&
      r.stages[1].initial_node_slots[0]==15&&r.stages[1].final_node_slots[0]==24&&frozen.unchanged(*source)&&w.object_count()==16);
    larch3::object_handle out{};REQUIRE(publish(w,merger,held,out,e));CHECK(wr::science(*w.graph_view(out,e),wr::proper_complete(),scratch,e));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
void packed(const char* const* paths,storage_backend backing,uint32_t workers){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle base{},star{},binary{};REQUIRE(load(w,"base",paths[5],held,base,e));
    larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",base,merger,begin,e)&&
      assigned(w,paths[6],held,star,e)&&assigned(w,paths[5],held,binary,e)&&fill(w,paths[5],held,e));const auto held_bytes=w.reserved_bytes();
    const larch3::object_handle inputs[]{star,binary,binary};const larch3::automatic_clade_options selection{.switch_after=1,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=16};
    const larch3::weighted_radius_options operation{.scoring={.query_bytes=0},.max_stages=3};larch3::resident_merger_auto_radii_report r{};
    REQUIRE(w.collect_merger_auto_radii(merger,inputs,3,40,selection,operation,r,e));retired(r,o,held_bytes,3,false);
    const auto& c=r.last.common;CHECK(r.completed_stages==2&&r.radius_bound_reached&&!r.stage_limit_reached&&r.baseline_added==5&&!r.alternatives_added&&r.public_add_attempts==5&&
      r.depth[0]==1&&r.depth[1]==2&&r.depth[2]==2&&r.completed_per_row[0]==1&&r.completed_per_row[1]==2&&r.completed_per_row[2]==2&&
      r.stages[0].active_count==3&&r.stages[1].active_count==2&&!r.stages[1].active[0]&&r.stages[1].active[1]&&r.stages[1].active[2]&&
      r.stages[0].pairs==22&&r.stages[0].scored_pairs==14&&r.stages[0].evaluated==14&&r.stages[1].pairs==16&&r.stages[1].scored_pairs==8&&r.stages[1].evaluated==8&&
      !r.stages[0].negative&&!r.stages[1].negative&&c.phase.jobs[1].id==41&&c.phase.jobs[2].id==42&&c.baseline[1].added&&c.baseline[2].added&&!c.baseline[0].attempted&&
      c.merge.graphs_added==6&&c.merge.source_nodes==35&&c.merge.source_edges==29&&c.merge.duplicate_nodes==23&&c.merge.duplicate_edges==20&&
      c.status.nodes==7&&c.status.edges==9&&c.phase.jobs[0].working.node_slots==17&&c.phase.jobs[1].working.node_slots==22&&c.phase.jobs[2].working.node_slots==22&&w.object_count()==16);
    for(unsigned i=0;i<3;++i)CHECK(r.row_complete[i]&&!c.rows[i].selection.attempted&&!c.rows[i].selection.rng_draws&&!c.rows[i].extracted);
    larch3::object_handle out{};REQUIRE(publish(w,merger,held,out,e));CHECK(wr::science(*w.graph_view(out,e),wr::tiny_mixed(),scratch,e));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-weighted-radii-XXXXXX";if(!mkdtemp(directory))return 1;char paths[7][512]{};const char* names[7]{};
  for(unsigned i=0;i<7;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    const load_options options{.memory=&memory};const bool emitted=i==0?ac::ct::emit(source,options,e):i==1?ac::ct::selected_tree(source,options,e):
      fc::emit(i==2?wb::proper_base(1):i==3?wb::proper_base(2):i==4?wb::proper_source():wr::tiny(i==6),source,options,e);
    if(!emitted||!save_native(source,paths[i],writer,e)){fprintf(stderr,"weighted radii fixture: %s\n",e.message);return 1;}}
  fixed(names,storage_backend::chain,1,3);fixed(names,storage_backend::cdra,4,3);
  fixed(names,storage_backend::chain,1,2);fixed(names,storage_backend::chain,1,1);fixed(names,storage_backend::chain,1,1,true);
  proper(names,storage_backend::chain,1);proper(names,storage_backend::cdra,4);
  packed(names,storage_backend::chain,1);packed(names,storage_backend::cdra,4);
  for(auto path:names)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("independent fixed-source radii, refreshed CURRENT novelty, logical packing and owned science pass");return failures?1:0;
}
