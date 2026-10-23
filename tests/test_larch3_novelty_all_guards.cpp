#include "auto_clade_fixture.hpp"
#include "fragment_collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace aa=all_collect_test;
namespace fa=fragment_all_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"novelty ALL guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
template<class T>struct frozen_bytes{unsigned char bytes[sizeof(T)]{};
  explicit frozen_bytes(const T& value){memcpy(bytes,&value,sizeof value);}
  bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}};
bool same_owner(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&
  a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&a.problem==b.problem&&a.problem_offset==b.problem_offset&&
  a.retained.dirty==b.retained.dirty&&a.retained.intent_count==b.retained.intent_count&&
  a.merger.current_bytes==b.merger.current_bytes&&a.merger.peak_bytes==b.merger.peak_bytes&&
  a.merger.allocations==b.merger.allocations&&a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
larch3::workspace_options options(uint32_t workers){
  larch3::workspace_options o{};o.storage=workers==1?storage_backend::chain:storage_backend::cdra;o.workers=workers;
  o.max_nodes=128;o.max_edges=512;o.aggregate_bytes=512*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;
  o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
larch3::automatic_clade_options operation(uint64_t penalty=0,uint64_t query=16*mib){
  larch3::automatic_clade_options o{};o.switch_after=1;o.selection_seed=1979;o.min_leaves=2;o.max_leaves=8;
  o.radius=3;o.pair_cap=28;o.novelty={penalty,query};return o;
}
struct inputs{larch3::merger_handle merger{};larch3::object_handle tree{};};
bool setup(larch3::workspace& w,const char* base_path,const char* source_path,inputs& h,error& e){
  larch3::object_handle base{},source{},raw{},out[4]{};larch3::resident_merger_begin_report began{};
  if(!w.load("base",base_path,base,e)||!w.begin_merger("builder",base,h.merger,began,e)||!w.drop_graph(base,e)||
     !w.load("source",source_path,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;
  const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report assigned{};
  if(!w.fitch_trees(&request,1,out,assigned,e)||!w.drop_graph(source,e)||!w.drop_graph(raw,e))return false;
  h.tree=out[0];return true;
}
void released(const larch3::resident_merger_auto_all_report& r){
  CHECK(r.caller_report_bytes==sizeof r&&!r.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.extracted[i].current_bytes&&!r.working[i].current_bytes&&
    !r.assigned[i].current_bytes&&!r.novelty.query[i].current_bytes);
}
void no_query(const larch3::resident_all_novelty_report& n){
  CHECK(!n.captured&&!n.queries&&!n.novel_partitions&&!n.admitted&&!n.filtered);
  for(unsigned i=0;i<4;++i)CHECK(!n.last[i].attempted&&!n.query[i].current_bytes&&!n.query[i].peak_bytes&&
    !n.query[i].allocations&&!n.query[i].tracked_copy_bytes);
}
bool emit_prefix(graph& g,const load_options& o,error& e){
  // Literal BASE+one independently authored candidate topology, not a native
  // collector run. Its two new partitions are ALREADY present on entry.
  const auto p=aa::prefix(1);fa::model m{};uint64_t map[25]{};
  for(unsigned i=0;i<25;++i)if(p.present[i]){map[i]=m.nodes;auto n=m.nodes++;
    m.name[n]=aa::roles[i].name;for(unsigned s=0;s<3;++s)m.state[n][s]=aa::roles[i].states[s];}
  for(uint64_t i=0;i<p.count;++i){const auto& a=p.edges[i];uint64_t clade{};
    for(auto part:aa::roles[a.parent].parts)if(part&&aa::less(part,aa::mask(a.child)))++clade;
    fa::add(m,map[a.parent],map[a.child],clade,a.weight);}
  return fa::emit(m,g,o,e);
}
void query_aliases_and_owner_immutability(){
  memory_budget source_memory{32*mib},tree_memory{32*mib},owner_memory{32*mib},query{8*mib},tiny{1};
  graph source{},tree{};merge_dag owner{};error e{};
  REQUIRE(collect_test::emit(source,{.memory=&source_memory},e)&&collect_test::selected_tree(tree,{.memory=&tree_memory},e)&&
    owner.initialize({.memory=&owner_memory},e)&&owner.add(source,e));
  const auto source_ledger=observe(source_memory),tree_ledger=observe(tree_memory),merger_ledger=observe(owner_memory);
  const frozen_bytes metrics{owner.metrics};fitch_test::frozen original{source},donor{tree};merge_partition_view view{};
  REQUIRE(owner.capture_partition_view(view,e));CHECK(metrics.matches(owner.metrics)&&same(merger_ledger,observe(owner_memory)));
  memory_budget* aliases[]{&tree_memory,&owner_memory};
  for(auto* budget:aliases){merge_partition_novelty_report r{};
    CHECK(!owner.count_novel_tree_partitions(view,tree,*budget,r,e)&&!r.complete&&e.code!=errc::none&&
      metrics.matches(owner.metrics)&&same(source_ledger,observe(source_memory))&&same(tree_ledger,observe(tree_memory))&&same(merger_ledger,observe(owner_memory)));}
  merge_partition_novelty_report r{};REQUIRE(owner.count_novel_tree_partitions(view,tree,query,r,e));
  CHECK(r.attempted&&r.complete&&r.inner_nodes==4&&r.existing_partitions==4&&!r.novel_partitions&&!r.unknown_leaves&&
    !query.current()&&!query.scratch_current()&&query.allocation_count()&&metrics.matches(owner.metrics));
  CHECK(!owner.count_novel_tree_partitions(view,tree,tiny,r,e)&&!r.complete&&!tiny.current()&&!tiny.scratch_current()&&metrics.matches(owner.metrics));
  CHECK(original.unchanged(source)&&donor.unchanged(tree)&&same(source_ledger,observe(source_memory))&&
    same(tree_ledger,observe(tree_memory))&&same(merger_ledger,observe(owner_memory)));
}
void cheap_admission(const char* base,const char* path){
  auto o=options(1);memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,path,h,e));const larch3::object_handle sources[]{h.tree,h.tree};
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));
    for(unsigned mode=0;mode<3;++mode){auto op=operation(1,mode==0?0:__UINT64_MAX__);
      if(mode==2)op.pair_cap=0;const auto saved=observe(main);const auto held=w.reserved_bytes();larch3::resident_merger_auto_all_report r{};
      CHECK(!w.collect_merger_auto_all(h.merger,sources,2,12,op,r,e)&&!r.attempted&&!r.baseline_added&&!r.alternatives_added&&
        !r.baseline_batch.started&&!r.last.batch.started&&same(saved,observe(main))&&held==w.reserved_bytes());
      REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same_owner(before,after));released(r);}
  }CHECK(!main.current());
}
void default_zero_full_slots(const char* base,const char* path,uint32_t workers){
  auto o=options(workers);o.aggregate_bytes=208*mib;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,path,h,e));const auto* source=w.graph_view(h.tree,e);REQUIRE(source);
    fitch_test::frozen frozen{*source};
    larch3::resident_merger_auto_all_report r{};r.sources[0]=r.sources[1]=h.tree;r.operation=operation(0,__UINT64_MAX__);
    REQUIRE(w.collect_merger_auto_all(h.merger,r.sources,2,12,r.operation,r,e));
    CHECK(r.completed&&r.reserved_bytes==208*mib&&r.baseline_added==2&&r.alternatives_added==12&&r.novelty.operation.query_bytes==__UINT64_MAX__);
    released(r);no_query(r.novelty);CHECK(frozen.unchanged(*source));
  }CHECK(!main.current());
  // Exercise full16 separately from the exact-budget boundary above.
  o.aggregate_bytes=uint64_t{4}<<30;
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,path,h,e));
    for(unsigned i=0;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);larch3::object_handle held{};REQUIRE(w.load(name,path,held,e));}
    const auto current=main.current(),reserved=w.reserved_bytes();const larch3::object_handle sources[]{h.tree,h.tree};larch3::resident_merger_auto_all_report r{};
    REQUIRE(w.collect_merger_auto_all(h.merger,sources,2,12,operation(0,0),r,e));
    CHECK(w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved&&r.completed&&r.alternatives_added==12);released(r);no_query(r.novelty);
  }CHECK(!main.current());
}
void held_query_limits(const char* base,const char* path,bool enough){
  auto o=options(4);o.aggregate_bytes=240*mib-!enough;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,path,h,e));larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));
    const auto saved=observe(main);const auto reserved=w.reserved_bytes();const larch3::object_handle sources[]{h.tree,h.tree};larch3::resident_merger_auto_all_report r{};
    CHECK(w.collect_merger_auto_all(h.merger,sources,2,12,operation(1),r,e)==enough);
    CHECK(r.reserved_bytes==240*mib&&w.reserved_bytes()==reserved&&main.current()==saved.current);released(r);
    if(!enough){CHECK(!r.attempted&&!r.baseline_added&&!r.novelty.captured&&!r.novelty.queries&&same(saved,observe(main)));
      REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same_owner(before,after));}
    else{CHECK(r.completed&&r.baseline_added==2&&!r.alternatives_added&&r.replay_batches_attempted==6&&r.replay_batches_verified==6&&r.replay_batches_completed==6&&
        r.novelty.captured&&r.novelty.queries==12&&r.novelty.filtered==12&&!r.novelty.admitted&&r.novelty.novel_partitions==32);
      for(unsigned i=0;i<2;++i)CHECK(r.novelty.last[i].attempted&&!r.novelty.last[i].admitted&&r.novelty.last[i].query.complete&&
        r.novelty.last[i].query.novel_partitions==3&&r.novelty.query[i].limit_bytes==16*mib&&r.novelty.query[i].allocations);}
  }CHECK(!main.current());
}
void incomplete_before_query(const char* base,const char* source){
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(4)};inputs h{};REQUIRE(setup(w,base,source,h,e));
    const larch3::object_handle sources[]{h.tree,h.tree};auto op=operation(1);op.pair_cap=27;larch3::resident_merger_auto_all_report r{};
    CHECK(!w.collect_merger_auto_all(h.merger,sources,2,12,op,r,e)&&r.attempted&&!r.completed&&r.baseline_added==2&&
      !r.alternatives_added&&r.phase.search.failed==2&&!r.replay_batches_attempted&&r.novelty.captured&&!r.novelty.queries&&
      r.status.phase==larch3::merger_phase::ready&&r.status.nodes==14&&r.status.edges==19);
    for(unsigned i=0;i<2;++i)CHECK(r.phase.jobs[i].search.incomplete&&!r.last.jobs[i].begun&&
      !r.novelty.query[i].allocations&&!r.novelty.query[i].peak_bytes);
    released(r);
  }CHECK(!main.current());
}
void ordinal_failures(const char* base,const char* source,bool overflow,bool prior,uint32_t workers){
  auto o=options(workers);memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen original{*donor};
    const auto current=main.current(),reserved=w.reserved_bytes();const larch3::object_handle sources[]{h.tree,h.tree};larch3::resident_merger_auto_all_report r{};
    const uint64_t completed=prior?1:0;
    CHECK(!w.collect_merger_auto_all(h.merger,sources,2,12,operation(overflow?__UINT64_MAX__:1,overflow?16*mib:1),r,e)&&
      r.attempted&&!r.completed&&r.baseline_added==2&&r.alternatives_added==2*completed&&
      r.replay_batches_attempted==completed+1&&r.replay_batches_verified==completed+1&&r.replay_batches_completed==completed&&
      r.last.rank==completed&&r.last.batch.succeeded==2&&!r.last.added&&r.status.phase==larch3::merger_phase::ready&&
      e.code==(overflow?errc::overflow:errc::resource_limit)&&main.current()==current&&w.reserved_bytes()==reserved);
    for(unsigned i=0;i<2;++i)CHECK(r.last.jobs[i].begun&&r.last.jobs[i].rolled_back&&r.last.jobs[i].assignment.verified&&!r.last.jobs[i].assignment.add_attempted);
    CHECK(r.novelty.captured&&r.novelty.last[0].attempted&&r.novelty.last[0].query.complete==overflow&&original.unchanged(*donor));released(r);
    REQUIRE(w.drop_graph(h.tree,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("prefix",h.merger,out,p,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));
    CHECK(aa::science(*g,aa::prefix(prior?1:0))&&validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-novelty-all-guards-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[512]{},tree[512]{},prior[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  snprintf(tree,sizeof tree,"%s/tree.pb",directory);snprintf(prior,sizeof prior,"%s/prior.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    if(!collect_test::emit(source,{.memory=&memory},e)||!save_native(source,path,writer,e))return 1;}
  {memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    if(!collect_test::selected_tree(source,{.memory=&memory},e)||!save_native(source,tree,writer,e))return 1;}
  {memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    if(!emit_prefix(source,{.memory=&memory},e)||!save_native(source,prior,writer,e))return 1;}
  query_aliases_and_owner_immutability();cheap_admission(path,tree);held_query_limits(path,tree,false);held_query_limits(path,tree,true);
  incomplete_before_query(path,tree);
  constexpr uint32_t workers[]{1,4};for(auto count:workers){default_zero_full_slots(path,tree,count);ordinal_failures(path,tree,false,false,count);
    ordinal_failures(path,tree,true,false,count);ordinal_failures(prior,tree,true,true,count);}
  CHECK(!unlink(path)&&!unlink(tree)&&!unlink(prior)&&!rmdir(directory));
  if(!failures)puts("novelty ALL guards passed: zero-no-work/full16/QUERY-alias+immutability/held-limits/ordinal-rollback/overflow/prefix");
  return failures?1:0;
}
