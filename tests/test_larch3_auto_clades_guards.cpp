#include "auto_clade_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=auto_clade_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"automatic clade guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
using report_type=larch3::resident_merger_auto_all_report;
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&
  a.handle.generation==b.handle.generation&&a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.retained.dirty==b.retained.dirty&&
  a.retained.intent_count==b.retained.intent_count&&a.merger.current_bytes==b.merger.current_bytes&&
  a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&
  a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
larch3::workspace_options options(storage_backend storage=storage_backend::chain){
  larch3::workspace_options o{};o.storage=storage;o.workers=4;o.max_nodes=128;o.max_edges=512;
  o.aggregate_bytes=512*ac::mib;o.merge_bytes=32*ac::mib;o.output_bytes=16*ac::mib;
  o.controller_bytes=16*ac::mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*ac::mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
larch3::automatic_clade_options operation(){
  larch3::automatic_clade_options o{};o.iteration=0;o.switch_after=1;o.selection_seed=1979;
  o.min_leaves=2;o.max_leaves=6;o.radius=1;o.pair_cap=128;return o;
}
bool assigned(larch3::workspace& w,const char* path,const char* prefix,larch3::object_handle& result,
              larch3::object_handle* raw,error& e){
  char source[32]{},sample[32]{},name[32]{};snprintf(source,sizeof source,"%s_source",prefix);
  snprintf(sample,sizeof sample,"%s_sample",prefix);snprintf(name,sizeof name,"%s_fitch",prefix);
  larch3::object_handle donor{},tree{},outputs[4]{};
  if(!w.load(source,path,donor,e)||!w.sample(sample,donor,1979,12,tree,e))return false;
  const larch3::resident_fitch_request request{tree,name};larch3::resident_fitch_report r{};
  if(!w.fitch_trees(&request,1,outputs,r,e)||!w.drop_graph(donor,e))return false;
  result=outputs[0];if(raw)*raw=tree;else if(!w.drop_graph(tree,e))return false;return true;
}
struct inputs{larch3::merger_handle merger{};larch3::object_handle tree{},sample{};};
bool setup(larch3::workspace& w,const char* path,inputs& h,error& e,bool raw=false,const char* base_path=nullptr){
  larch3::object_handle base{};larch3::resident_merger_begin_report began{};
  return w.load("base",base_path?base_path:path,base,e)&&w.begin_merger("builder",base,h.merger,began,e)&&w.drop_graph(base,e)&&
    assigned(w,path,"input",h.tree,raw?&h.sample:nullptr,e);
}
void released(const report_type& r){
  CHECK(!r.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.extracted[i].current_bytes&&!r.working[i].current_bytes&&!r.assigned[i].current_bytes);
}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,
    const larch3::object_handle* trees,size_t count,uint64_t start,const larch3::automatic_clade_options& o){
  larch3::merger_stats before{},after{};error e{};REQUIRE(w.inspect_merger(h,before,e));
  const auto memory=observe(main);const auto held=w.reserved_bytes(),objects=w.object_count();report_type r{};r.attempted=true;
  CHECK(!w.collect_merger_auto_all(h,trees,count,start,o,r,e)&&!r.attempted&&!r.baseline_added&&!r.alternatives_added&&
    !r.baseline_batch.started&&!r.last.batch.started&&same(memory,observe(main))&&held==w.reserved_bytes()&&objects==w.object_count());
  REQUIRE(w.inspect_merger(h,after,e));CHECK(same(before,after));released(r);
}
void aliases_roles_and_full_slots(const char* path){
  memory_budget main{64*ac::mib},foreign_memory{64*ac::mib};error e{};
  {larch3::workspace w{main,options()},foreign{foreign_memory,options()};inputs h{};REQUIRE(setup(w,path,h,e,true));
    const larch3::object_handle requested[]{h.tree,h.tree};auto o=operation();
    cheap(w,main,h.merger,requested,0,12,o);cheap(w,main,h.merger,requested,5,12,o);
    cheap(w,main,h.merger,nullptr,1,12,o);cheap(w,main,h.merger,requested,2,__UINT64_MAX__,o);
    auto bad=o;bad.radius=0;cheap(w,main,h.merger,requested,2,12,bad);
    bad=o;bad.pair_cap=0;cheap(w,main,h.merger,requested,2,12,bad);
    bad=o;bad.min_leaves=7;bad.max_leaves=6;cheap(w,main,h.merger,requested,2,12,bad);
    larch3::object_handle loaded{},outsider{};REQUIRE(w.load("loaded",path,loaded,e)&&foreign.load("foreign",path,outsider,e));
    const larch3::object_handle invalid[]{{},loaded,h.sample,outsider,{99,1,&w}};
    for(auto source:invalid)cheap(w,main,h.merger,&source,1,12,o);
    REQUIRE(w.drop_graph(loaded,e));cheap(w,main,h.merger,&loaded,1,12,o);
    // Both repeated handles and all options are borrowed from the reset report.
    report_type r{};r.sources[0]=r.sources[1]=h.tree;r.operation=o;r.before.handle=h.merger;
    REQUIRE(w.collect_merger_auto_all(r.before.handle,r.sources,2,12,r.operation,r,e));
    CHECK(r.completed&&r.baseline_added==2&&r.whole_baselines_added==2&&!r.fragment_baselines_added&&
      r.sources[0].slot==h.tree.slot&&r.sources[1].generation==h.tree.generation&&r.operation.radius==1&&
      r.operation.pair_cap==128&&r.operation.switch_after==1);released(r);
    REQUIRE(w.drop_graph(h.sample,e));
    while(w.object_count()<16){char name[24]{};snprintf(name,sizeof name,"held%llu",(unsigned long long)w.object_count());
      larch3::object_handle held{};REQUIRE(w.load(name,path,held,e));}
    const auto objects=w.object_count(),reserved=w.reserved_bytes();const auto current=main.current();
    REQUIRE(w.collect_merger_auto_all(h.merger,requested,2,20,o,r,e));
    CHECK(r.completed&&r.baseline_added==2&&w.object_count()==objects&&objects==16&&
      w.reserved_bytes()==reserved&&main.current()==current);released(r);
  }CHECK(!main.current()&&!foreign_memory.current());
}
void held_limits(const char* path,bool enough){
  auto o=options(storage_backend::cdra);constexpr uint64_t inventory=112*ac::mib,exact=208*ac::mib;
  o.aggregate_bytes=exact-!enough;memory_budget main{64*ac::mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,path,h,e));CHECK(w.reserved_bytes()==inventory);
    const larch3::object_handle requested[]{h.tree,h.tree};const auto source=w.graph_view(h.tree,e);REQUIRE(source);
    const auto before=observe(main);larch3::merger_stats initial{},after{};REQUIRE(w.inspect_merger(h.merger,initial,e));
    report_type r{};CHECK(w.collect_merger_auto_all(h.merger,requested,2,12,operation(),r,e)==enough);
    CHECK(r.reserved_bytes==exact&&r.caller_report_bytes==sizeof r&&w.reserved_bytes()==inventory&&main.current()==before.current);released(r);
    if(!enough){CHECK(e.code==errc::resource_limit&&!r.attempted&&!r.baseline_added&&!r.baseline_batch.started&&same(before,observe(main)));
      REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same(initial,after));}
    else{
      CHECK(r.completed&&r.count==2&&r.baseline_added==2&&r.whole_baselines_added==2&&!r.fragment_baselines_added&&
        !r.alternatives_added&&!r.rows[0].extracted&&!r.rows[1].extracted&&
        r.baseline_source_current_bytes==source->memory->current()&&
        r.baseline_batch.aggregate_reserved_bytes==r.baseline_source_current_bytes+r.baseline_controller_current_bytes+
          2*(o.working_bytes+o.output_bytes));
      for(unsigned i=0;i<2;++i)CHECK(r.rows[i].before_switch&&r.rows[i].whole&&!r.rows[i].proper&&
        !r.extracted[i].peak_bytes&&r.extracted[i].limit_bytes==o.output_bytes);
      REQUIRE(w.drop_graph(h.tree,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
      REQUIRE(w.publish_merger_prepared("owned",h.merger,out,p,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
      larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));
      memory_budget scratch{16*ac::mib};CHECK(g->nodes.size()==12&&g->edges.size()==11&&validate_semantics(*g,{.memory=&scratch},e));
    }
  }CHECK(!main.current());
}
void preadd_bounds_and_stop(const char* path,bool stopped){
  auto o=options();if(!stopped)o.max_search_leaves=5;ogi::stop_source stop{};o.cancellation=stop.get_token();
  memory_budget main{64*ac::mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,path,h,e));if(stopped)REQUIRE(stop.request_stop());
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));
    const auto current=main.current(),reserved=w.reserved_bytes(),objects=w.object_count();report_type r{};
    const larch3::object_handle requested[]{h.tree,h.tree};
    CHECK(!w.collect_merger_auto_all(h.merger,requested,2,12,operation(),r,e)&&!r.baseline_added&&!r.alternatives_added&&
      !r.baseline_batch.started&&!r.last.batch.started&&r.cancelled==stopped&&w.reserved_bytes()==reserved&&
      main.current()==current&&w.object_count()==objects);released(r);
    REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same(before,after)&&after.phase==larch3::merger_phase::ready);
    if(stopped)CHECK(!r.attempted);else CHECK(r.attempted&&r.rows[0].before_switch&&r.rows[0].whole);
  }CHECK(!main.current());
}
void native_prefix_and_survivor(const char* const* paths){
  auto o=options(storage_backend::cdra);memory_budget main{64*ac::mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths[0],h,e,false,paths[1]));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("prior",h.merger,prior,publication,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);
    fitch_test::frozen frozen{*old};const auto current=main.current(),reserved=w.reserved_bytes(),objects=w.object_count();
    const larch3::object_handle requested[]{h.tree,h.tree};auto select=operation();select.iteration=1;select.switch_after=0;
    select.min_leaves=select.max_leaves=3;report_type r{};
    CHECK(!w.collect_merger_auto_all(h.merger,requested,2,2,select,r,e)&&r.attempted&&!r.completed&&
      r.rows[0].proper&&r.rows[1].proper&&r.rows[0].selection.selected_node==2&&r.rows[1].selection.selected_node==3&&
      r.rows[0].validated&&r.rows[1].validated&&r.baseline_batch.succeeded==2&&r.baseline_added==1&&
      !r.whole_baselines_added&&r.fragment_baselines_added==1&&!r.alternatives_added&&!r.replay_batches_attempted&&
      r.status.phase==larch3::merger_phase::failed&&r.merge.graphs_added==1&&r.merge.fragment_calls==2&&
      r.merge.fragment_failures==1&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==objects);
    released(r);CHECK(frozen.unchanged(*old));const auto poison=r.status;const auto memory=observe(main);
    CHECK(!w.collect_merger_auto_all(h.merger,requested,2,2,select,r,e)&&!r.attempted&&same(poison,r.status)&&same(memory,observe(main)));
    larch3::object_handle absent{};larch3::resident_merger_publish_report denied{};
    CHECK(!w.publish_merger("never",h.merger,absent,denied,e)&&!absent.owner);
    REQUIRE(w.drop_graph(h.tree,e));larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h.merger,retired,e));CHECK(frozen.unchanged(*old));
    memory_budget scratch{16*ac::mib};CHECK(old->nodes.size()==12&&old->edges.size()==11&&validate_semantics(*old,{.memory=&scratch},e));
  }CHECK(!main.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-auto-clade-guards-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}
  char names[2][512]{};const char* paths[2]{};
  for(unsigned i=0;i<2;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];
    const auto model=i?prepared_fragment_test::whole():ac::constant_source();
    memory_budget source{32*ac::mib},writer{1*ac::mib};graph g{};error e{};
    if(!ac::emit(model,g,{.memory=&source},e)||!save_native(g,paths[i],writer,e))return 1;}
  aliases_roles_and_full_slots(paths[0]);held_limits(paths[0],false);held_limits(paths[0],true);
  preadd_bounds_and_stop(paths[0],false);preadd_bounds_and_stop(paths[0],true);native_prefix_and_survivor(paths);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)printf("automatic clade guards passed: aliases/FITCH-role/full16/LIMIT-CURRENT/preadd/native-prefix/poison/cleanup; caller=%zu bytes\n",sizeof(report_type));
  return failures?1:0;
}
