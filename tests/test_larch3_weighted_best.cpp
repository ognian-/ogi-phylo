#include "weighted_best_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wb=weighted_best_test;
namespace wt=radius_walk_test;
namespace cp=checkpoint_test;
namespace fc=final_context_test;
namespace {
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"weighted best science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
struct inventory{larch3::object_handle h[16]{};size_t count{};void add(larch3::object_handle x){h[count++]=x;}};
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& h,error& e){if(!w.load(name,path,h,e))return false;held.add(h);return true;}
bool assigned(larch3::workspace& w,const char* path,inventory& held,larch3::object_handle& tree,error& e){larch3::object_handle source{},raw{},out[4]{};
  if(!load(w,"source",path,held,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;held.add(raw);
  const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report r{};if(!w.fitch_trees(&request,1,out,r,e))return false;tree=out[0];held.add(tree);return true;}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));
  larch3::object_handle h{};if(!load(w,name,path,held,h,e))return false;}return w.object_count()==16;}
bool publish(larch3::workspace& w,larch3::merger_handle h,inventory& held,larch3::object_handle& out,error& e){
  for(size_t i=0;i<held.count;++i)if(!w.drop_graph(held.h[i],e))return false;larch3::resident_merger_publish_report p{};
  if(!w.publish_merger("survivor",h,out,p,e))return false;larch3::resident_merger_retire_report retired{};return w.retire_merger(h,retired,e);}
void literal_costs(){
  int64_t delta{99},cost{99};error e{};const uint64_t huge=__UINT64_MAX__;
  CHECK(larch3::weighted_collect_detail::cost(huge,huge-1,0,1,0,delta,cost,e)&&delta==-1&&cost==-1);
  CHECK(larch3::weighted_collect_detail::cost(huge-1,huge,0,-1,0,delta,cost,e)&&delta==1&&cost==-1);
  CHECK(larch3::weighted_collect_detail::cost(0,0,uint64_t{1}<<63,0,-1,delta,cost,e)&&delta==0&&cost==(-__INT64_MAX__-1));
  delta=77;cost=88;CHECK(!larch3::weighted_collect_detail::cost(0,0,uint64_t{1}<<63,0,1,delta,cost,e)&&delta==77&&cost==88);
  wb::prediction p{};REQUIRE(wb::predict(wb::six(),3,1,-2,1,false,true,p));
  CHECK(p.pairs==44&&p.valid==42&&p.baseline==2&&p.ua==1&&p.evaluated==42&&p.negative==42);
  const uint64_t src[]{4,4,4,5},dst[]{7,8,9,7},index[]{11,12,13,17};for(unsigned k=0;k<4;++k)CHECK(p.best[k].move.src==src[k]&&p.best[k].move.dst==dst[k]&&p.best[k].index==index[k]&&
    p.best[k].move.score==3&&p.best[k].move.ua==1&&p.best[k].delta==1&&p.best[k].novelty==4&&p.best[k].cost==-7);
  cp::union_model complete{};const auto base=wb::six();REQUIRE(complete.add(base,true)&&complete.add(base,true));
  for(unsigned k=0;k<4;++k){auto candidate=base;candidate.apply(p.best[k].move.src,p.best[k].move.dst);REQUIRE(complete.add(candidate,true));}
  CHECK(complete.nodes==22&&complete.edges==41&&complete.mutations()==12&&complete.inputs==6&&complete.source_nodes==64&&complete.source_edges==58);
  wb::prediction restricted{},negative_pc{};REQUIRE(wb::predict(base,3,1,-2,0,false,true,restricted)&&wb::predict(base,3,-1,0,1,false,true,negative_pc));
  CHECK(restricted.evaluated==18&&restricted.best[0].index==10&&restricted.best[0].move.src==4&&restricted.best[0].move.dst==3&&restricted.best[0].move.score==2&&restricted.best[0].cost==-6&&
    negative_pc.negative==24&&negative_pc.best[0].index==1&&negative_pc.best[0].move.src==2&&negative_pc.best[0].move.dst==7&&negative_pc.best[0].cost==-1);
  wb::prediction proper{};REQUIRE(wb::predict(wb::proper(),3,1,-1,0,false,false,proper));CHECK(proper.baseline==0&&!proper.ua&&proper.negative&&
    proper.best[0].index==2&&proper.best[0].move.src==3&&proper.best[0].move.dst==5&&proper.best[0].move.score==0&&proper.best[0].novelty==2&&proper.best[0].cost==-2);
}
void observations(const larch3::resident_merger_auto_best_report& r,const larch3::workspace_options& o,uint64_t held,uint64_t count,
                  const wb::prediction& p,const larch3::weighted_collect_options& policy){
  const auto selected=p.negative<policy.max_moves?p.negative:policy.max_moves;const auto& c=r.common;const auto batches=policy.novelty_coefficient?p.evaluated:0;
  CHECK(c.attempted&&c.completed&&!c.cancelled&&c.problem==errc::none&&r.evaluation_complete&&
    r.evaluation_batches_attempted==batches&&r.evaluation_batches_verified==batches&&r.evaluation_batches_completed==batches&&
    r.native_cost_completed==(policy.novelty_coefficient?0:count*p.evaluated)&&
    c.baseline_added==count&&c.alternatives_added==count*selected&&c.replay_batches_attempted==selected&&c.replay_batches_verified==selected&&
    c.replay_batches_completed==selected&&c.caller_report_bytes==sizeof(r)&&
    c.reserved_bytes==held+o.controller_bytes+count*(o.working_bytes+2*o.output_bytes+(policy.novelty_coefficient?policy.query_bytes:0))&&
    !c.controller.current_bytes&&!c.phase.preparation.prepared&&!c.phase.sampling.submitted&&r.captured==bool(policy.novelty_coefficient)&&
    r.queries==(policy.novelty_coefficient?count*p.evaluated:0));
  for(uint64_t i=0;i<count;++i){CHECK(r.evaluated[i]==p.evaluated&&r.negative[i]==p.negative&&r.selected_count[i]==selected&&
      !c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!r.query[i].current_bytes&&
      c.phase.jobs[i].working.planned_additional_node_slots==2*c.operation.pair_cap+policy.max_moves);
    if(policy.novelty_coefficient)CHECK(r.partition_prefix&&r.query[i].limit_bytes==policy.query_bytes&&r.query[i].allocations&&r.query[i].peak_bytes);
    else CHECK(!r.partition_prefix&&!r.query[i].limit_bytes&&!r.query[i].allocations&&!r.query[i].peak_bytes);
    for(uint64_t k=0;k<selected;++k){const auto& wanted=p.best[k];const auto& actual=r.selected[i][k];CHECK(actual.move.candidate_index==wanted.index&&
      actual.move.src==wanted.move.src&&actual.move.dst==wanted.move.dst&&actual.move.lca==wanted.move.lca&&actual.move.score==wanted.move.score&&
      actual.move.ua_score==wanted.move.ua&&actual.parsimony_delta==wanted.delta&&actual.cost==wanted.cost&&
      actual.novel_partitions==(policy.novelty_coefficient?wanted.novelty:0));}
    if(p.evaluated){CHECK(r.cost_last[i].attempted&&r.cost_last[i].complete);if(policy.novelty_coefficient)CHECK(r.evaluation_last.jobs[i].selected.candidate_index==p.last&&r.evaluation_last.jobs[i].begun&&r.evaluation_last.jobs[i].rolled_back);
      else CHECK(!r.evaluation_last.eligible&&!r.evaluation_last.jobs[i].assignment.attempted&&r.native_cost_last.recipe.candidate_index==p.last&&r.native_cost_last.baseline_score==p.baseline);}
    if(selected)CHECK(c.last.jobs[i].selected.candidate_index==p.best[selected-1].index&&c.last.jobs[i].begun&&c.last.jobs[i].rolled_back&&
      c.last.jobs[i].assignment.verified&&c.last.jobs[i].assignment.added);
  }
}
void whole(const char* path,storage_backend backing,uint32_t workers,uint64_t count,larch3::weighted_collect_options policy){
  const auto base=wb::six();wb::prediction prediction{};REQUIRE(wb::predict(base,3,policy.parsimony_coefficient,policy.novelty_coefficient,policy.delta_ceiling,policy.all_scored,true,prediction));
  const auto selected=prediction.negative<policy.max_moves?prediction.negative:policy.max_moves;cp::union_model want{};REQUIRE(want.add(base,true));
  for(uint64_t i=0;i<count;++i)REQUIRE(want.add(base,true));for(uint64_t k=0;k<selected;++k)for(uint64_t i=0;i<count;++i){auto candidate=base;
    candidate.apply(prediction.best[k].move.src,prediction.best[k].move.dst);REQUIRE(want.add(candidate,true));}
  memory_budget main{64*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle source{},tree{};REQUIRE(load(w,"base",path,held,source,e));larch3::merger_handle h{};
    larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",source,h,begin,e)&&assigned(w,path,held,tree,e));
    const auto* actual=w.graph_view(tree,e);const auto* literal=w.graph_view(source,e);REQUIRE(actual&&literal);
    // Establish public Fitch/canonical IDs from literal records, never a scout transcript.
    CHECK(wt::exact_output(*literal,base,*actual));REQUIRE(fill(w,path,held,e));fitch_test::frozen frozen{*actual};const auto reserved=w.reserved_bytes();
    const larch3::object_handle inputs[]{tree,tree};const larch3::automatic_clade_options selection{.switch_after=1,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=3,.pair_cap=44};
    larch3::resident_merger_auto_best_report r{};REQUIRE(w.collect_merger_auto_best(h,inputs,size_t(count),12,selection,policy,r,e));observations(r,o,reserved,count,prediction,policy);
    CHECK(w.object_count()==16&&r.common.status.nodes==want.nodes&&r.common.status.edges==want.edges&&
      r.common.merge.graphs_added==want.inputs&&r.common.merge.source_nodes==want.source_nodes&&r.common.merge.source_edges==want.source_edges&&
      r.common.merge.duplicate_nodes==want.source_nodes-want.inputs-(want.nodes-1)&&r.common.merge.duplicate_edges==want.source_edges-want.edges&&frozen.unchanged(*actual));
    for(uint64_t i=0;i<count;++i)CHECK(equal(r.common.rows[i].tree,tree)&&r.common.rows[i].whole&&!r.common.rows[i].proper&&
      r.common.phase.jobs[i].search.pairs==44&&r.common.phase.jobs[i].search.scored_pairs==42&&r.common.phase.jobs[i].search.ranked_moves==0&&
      r.common.phase.jobs[i].search.ties==18&&r.common.phase.jobs[i].search.worse==24&&r.common.baseline[i].score==2&&r.common.baseline[i].ua_score==1&&
      !r.common.phase.jobs[i].working.trial_committed&&r.common.phase.jobs[i].working.trial_started==42+(policy.novelty_coefficient?prediction.evaluated:0)+selected&&
      r.common.phase.jobs[i].working.trial_rolled_back==42+(policy.novelty_coefficient?prediction.evaluated:0)+selected);
    if(policy.parsimony_coefficient==1&&policy.novelty_coefficient==-2&&policy.delta_ceiling==1&&policy.max_moves==4)
      CHECK(r.common.phase.jobs[0].working.node_slots==98&&r.common.phase.jobs[0].working.edge_slots==285);
    larch3::object_handle output{};REQUIRE(publish(w,h,held,output,e));CHECK(want.matches(*w.graph_view(output,e)));w.clear();
  }CHECK(!main.current());
}
void proper(const char* const* paths,storage_backend backing,uint32_t workers){
  const auto model=wb::proper();wb::prediction prediction{};REQUIRE(wb::predict(model,3,1,-1,0,false,false,prediction));
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle c{},g{},tree{};REQUIRE(load(w,"baseC",paths[1],held,c,e)&&load(w,"baseG",paths[2],held,g,e));
    larch3::merger_handle h{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};
    REQUIRE(w.begin_merger("builder",c,h,begin,e)&&w.add_merger(h,g,add,e)&&assigned(w,paths[3],held,tree,e)&&fill(w,paths[1],held,e));
    const auto* source=w.graph_view(tree,e);REQUIRE(source);fitch_test::frozen frozen{*source};const auto reserved=w.reserved_bytes();
    const larch3::automatic_clade_options selection{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=3,.selection_seed=1979,.radius=3,.pair_cap=16};
    const larch3::weighted_collect_options policy{.parsimony_coefficient=1,.novelty_coefficient=-1,.delta_ceiling=0,.max_moves=1,.query_bytes=16*mib};
    larch3::resident_merger_auto_best_report r{};REQUIRE(w.collect_merger_auto_best(h,&tree,1,12,selection,policy,r,e));observations(r,o,reserved,1,prediction,policy);
    const auto& row=r.common.rows[0];CHECK(w.object_count()==16&&row.proper&&!row.whole&&row.extracted&&row.validated&&row.boundary_entries==1&&
      row.selection.selected_node==2&&row.selection.selected_leaves==3&&!row.selection.rng_draws&&r.common.baseline_score[0].score==0&&
      !r.common.baseline_score[0].ua_score&&r.common.fragment_baselines_added==1&&r.common.fragment_alternatives_added==1&&
      !r.common.whole_baselines_added&&!r.common.whole_alternatives_added&&r.common.status.nodes==13&&r.common.status.edges==22&&
      r.common.merge.graphs_added==2&&r.common.merge.source_nodes==16&&r.common.merge.source_edges==14&&r.common.merge.duplicate_nodes==12&&
      r.common.merge.duplicate_edges==4&&r.common.merge.fragment_calls==2&&r.common.merge.fragment_context_attachments==4&&frozen.unchanged(*source));
    larch3::object_handle output{};REQUIRE(publish(w,h,held,output,e));CHECK(fc::science(*w.graph_view(output,e),wb::proper_expected(),scratch,e));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){
  literal_costs();char directory[]="/tmp/ogi-weighted-best-XXXXXX";if(!mkdtemp(directory))return 1;char paths[4][512]{};const char* names[4]{};
  for(unsigned i=0;i<4;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    const load_options o{.memory=&memory};const bool emitted=i==0?budgeted_command_test::source(source,o,e):fc::emit(i==1?wb::proper_base(1):i==2?wb::proper_base(2):wb::proper_source(),source,o,e);
    if(!emitted||!save_native(source,paths[i],writer,e)){fprintf(stderr,"weighted best fixture: %s\n",e.message);return 1;}}
  larch3::weighted_collect_options policy{.parsimony_coefficient=1,.novelty_coefficient=-2,.delta_ceiling=1,.max_moves=4,.query_bytes=16*mib};
  whole(names[0],storage_backend::chain,1,2,policy);whole(names[0],storage_backend::cdra,4,2,policy);
  policy.max_moves=1;whole(names[0],storage_backend::chain,1,1,policy);
  policy.delta_ceiling=0;whole(names[0],storage_backend::chain,1,1,policy); // Default domain excludes the worse winners.
  policy.delta_ceiling=-10;policy.all_scored=true;whole(names[0],storage_backend::chain,1,1,policy); // Explicit all overrides ceiling.
  policy.all_scored=false;policy.delta_ceiling=1;policy.parsimony_coefficient=0;policy.novelty_coefficient=0;policy.query_bytes=0;policy.max_moves=4;
  whole(names[0],storage_backend::chain,1,1,policy); // Equality cost0 selects nothing and acquires no QUERY budget.
  policy.parsimony_coefficient=-1;policy.max_moves=1;whole(names[0],storage_backend::chain,1,1,policy);
  policy.parsimony_coefficient=0;policy.novelty_coefficient=-1;policy.query_bytes=16*mib;whole(names[0],storage_backend::chain,1,1,policy);
  proper(names,storage_backend::chain,1);proper(names,storage_backend::cdra,4);
  for(auto path:names)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("independent signed best-K, public Fitch worse winners, full evaluation and owned proper science pass");return failures?1:0;
}
