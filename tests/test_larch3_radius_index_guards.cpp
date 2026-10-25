#include "radius_spr_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"resident radius index guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return !memcmp(&a,&b,sizeof a);}
larch3::workspace_options options(bool index=true){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;
  o.max_nodes=128;o.max_edges=512;o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;if(index)o.radius_scoring=working_fitch_scoring::affected_ancestors;return o;}
bool source(larch3::workspace& w,const char* path,larch3::object_handle& tree,error& e){larch3::object_handle loaded{},raw{},assigned[4]{};larch3::resident_fitch_report r{};
  if(!w.load("loaded",path,loaded,e)||!w.sample("raw",loaded,1979,12,raw,e))return false;const larch3::resident_fitch_request request{raw,"source"};
  if(!w.fitch_trees(&request,1,assigned,r,e)||!w.drop_graph(raw,e)||!w.drop_graph(loaded,e))return false;tree=assigned[0];return true;}
void row_budget(const larch3::resident_spr_budget& b,uint64_t limit,bool used){CHECK(b.limit_bytes==limit&&!b.current_bytes);
  if(used)CHECK(b.allocations&&b.peak_bytes&&b.scratch_peak_bytes);else CHECK(!b.allocations&&!b.peak_bytes&&!b.scratch_peak_bytes&&!b.tracked_copy_bytes);}
void best_admission(const char* path,bool index,bool enough,uint64_t score_limit=8*mib){auto o=options(index);o.score_bytes=score_limit;
  // MAIN64 + source OUTPUT16 + CTRL16 +4*(WORK8+OUTPUT16+[SCORE8]) =224/192MiB.
  const auto exact=(index?224u:192u)*mib;o.aggregate_bytes=exact-uint64_t(!enough);memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::object_handle input{};REQUIRE(source(w,path,input,e));const auto* original=w.graph_view(input,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    CHECK(w.reserved_bytes()==80*mib);larch3::object_handle outputs[4]{};for(auto& h:outputs)h=input;const auto saved=observe(main);const auto held=w.reserved_bytes();larch3::resident_minimum_best_spr_report r{};
    CHECK(w.spr_min_best_trees("best",input,1979,12,4,2,8,outputs,r,e)==enough&&r.reserved_bytes==exact&&frozen.unchanged(*original));
    if(!enough){CHECK(e.code==errc::resource_limit&&!r.published&&same(saved,observe(main))&&w.reserved_bytes()==held&&w.object_count()==1);for(auto h:outputs)CHECK(h.slot==input.slot&&h.generation==input.generation&&h.owner==input.owner);}
    else{CHECK(r.published==4&&w.object_count()==5&&w.reserved_bytes()==held+64*mib);for(unsigned i=0;i<4;++i){const auto* g=w.graph_view(outputs[i],e);REQUIRE(g);
        CHECK(g->memory->limit()==16*mib&&g->memory!=original->memory&&r.jobs[i].publication_status==sampling_job_status::succeeded&&r.jobs[i].validation.nodes==g->nodes.size());
        row_budget(r.jobs[i].scoring_budget,index?8*mib:0,index);CHECK(r.jobs[i].search.index.prepared==index&&r.jobs[i].output_budget.limit_bytes==16*mib);}
      REQUIRE(w.drop_graph(input,e));for(auto h:outputs){const auto* g=w.graph_view(h,e);REQUIRE(g);CHECK(validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));REQUIRE(w.drop_graph(h,e));}
      CHECK(!w.object_count()&&w.reserved_bytes()==64*mib);}
  }CHECK(!main.current()&&!scratch.current());}
void invalid_and_cancel(const char* path,bool cancel){auto o=options();ogi::stop_source stop{};o.cancellation=stop.get_token();if(!cancel)o.radius_scoring=working_fitch_scoring(255);
  memory_budget main{64*mib};error e{};{larch3::workspace w{main,o};larch3::object_handle input{};REQUIRE(source(w,path,input,e));if(cancel)REQUIRE(stop.request_stop());
    const auto saved=observe(main);const auto held=w.reserved_bytes();larch3::object_handle outputs[4]{input,input,input,input};larch3::resident_minimum_best_spr_report r{};
    CHECK(!w.spr_min_best_trees("best",input,1979,12,4,2,8,outputs,r,e)&&!r.published&&e.code!=errc::none&&same(saved,observe(main))&&w.reserved_bytes()==held&&w.object_count()==1);
    for(auto h:outputs)CHECK(h.slot==input.slot&&h.generation==input.generation&&h.owner==input.owner);for(const auto& row:r.jobs)CHECK(!row.scoring_budget.current_bytes&&!row.scoring_budget.allocations&&!row.search.index.prepared);
  }CHECK(!main.current());}
bool retained(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  return source(w,path,input,e)&&w.begin_merger("builder",input,h,r,e)&&w.drop_graph(input,e);}
void failed_search_prefix(const char* path){auto o=options();o.score_bytes=1;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(retained(w,path,h,e));const auto held=w.reserved_bytes();larch3::resident_merger_collect_report r{};
    CHECK(!w.collect_merger(h,1979,12,2,2,8,2,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.completed&&r.baseline_added==2&&!r.alternatives_added);
    CHECK(r.merge.graphs_added==3&&w.reserved_bytes()==held&&!w.object_count());for(unsigned i=0;i<2;++i){row_budget(r.phase.jobs[i].scoring_budget,1,false);CHECK(!r.phase.jobs[i].search.index.prepared);}
    larch3::merger_stats s{};REQUIRE(w.inspect_merger(h,s,e));CHECK(s.phase==larch3::merger_phase::ready);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
  }CHECK(!main.current());}
void explicit_fanout(const char* path,bool normal_index,bool fanout_index){auto o=options(normal_index);memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(retained(w,path,h,e));larch3::resident_merger_walk_fanout_report r{};
    r.common.operation={2,8,1,2718,0,0};r.fanout.operation={2,8,2};r.fanout.operation.scoring=fanout_index?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree;
    // Both operation references deliberately borrow the report that is reset.
    REQUIRE(w.walk_merger_fanout(h,1979,12,1,r.common.operation,r.fanout.operation,r,e));CHECK(r.common.completed&&r.fanout.completed&&r.common.baseline_added==1&&r.fanout.jobs[0].search.index.prepared==fanout_index);
    row_budget(r.fanout.jobs[0].scoring_budget,fanout_index?8*mib:0,fanout_index);larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));const auto saved=observe(main);
    r.fanout.operation.scoring=working_fitch_scoring(255);const auto prior=r;CHECK(!w.walk_merger_fanout(h,1979,12,1,r.common.operation,r.fanout.operation,r,e)&&e.code==errc::invalid_graph&&!memcmp(&r,&prior,sizeof r)&&same(saved,observe(main)));
    REQUIRE(w.inspect_merger(h,after,e));CHECK(before.nodes==after.nodes&&before.edges==after.edges&&before.phase==after.phase);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
  }CHECK(!main.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-radius-index-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget input{16*mib},writer{8*mib};graph g{};error e{};if(!radius_test::fixture(g,{.memory=&input},e)||!save_native(g,path,writer,e))return 1;}
  best_admission(path,true,true);best_admission(path,true,false);best_admission(path,false,true,0);best_admission(path,false,true,__UINT64_MAX__);
  invalid_and_cancel(path,false);invalid_and_cancel(path,true);failed_search_prefix(path);explicit_fanout(path,true,false);explicit_fanout(path,false,true);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("resident radius index guards pass: held serial SCORE exact/minus1, default full, publication owners, early enum/cancel, retained baseline failure prefix, independent explicit fanout and source-free outputs");return failures?1:0;}
