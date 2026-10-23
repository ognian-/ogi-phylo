#include "prepared_fragment_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include "../src/leaf_set_transfer.hpp"
#include <stdio.h>

using namespace ogi_phylo;
namespace pf=prepared_fragment_test;
namespace {
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"prepared fragment guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m){return {.memory=&m,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
void roles_and_local_failures(){
  memory_budget source_memory{16*pf::mib},private_memory{16*pf::mib},destination{32*pf::mib};error e{};
  graph source{},empty{},whole{},bad{};REQUIRE(pf::emit(pf::fragment(),source,options(source_memory),e)&&
    pf::emit(pf::fragment(true),empty,options(source_memory),e)&&pf::emit(pf::whole(),whole,options(source_memory),e)&&
    pf::emit(pf::fragment(),bad,options(source_memory),e));bad.nodes[2].genome=bad.nodes[3].genome;
  fitch_test::frozen frozen{source},empty_frozen{empty},corrupt{bad};
  {merge_preparation old{};merge_preparation_report r{};REQUIRE(old.initialize(whole,options(private_memory),r,e));
    CHECK(r.kind==merge_preparation_kind::complete&&r.scope==merge_preparation_scope::genomes_only);}
  {merge_preparation wrong{};merge_preparation_report r{};CHECK(!wrong.initialize(source,options(private_memory),r,e)&&
    r.attempted&&!r.prepared&&!private_memory.current()&&frozen.unchanged(source));}
  {merge_preparation anchored{};merge_preparation_report r{};REQUIRE(anchored.initialize_fragment(empty,options(private_memory),r,e));
    CHECK(r.kind==merge_preparation_kind::anchored_tree&&r.scope==merge_preparation_scope::structural&&!r.boundary_entries);
    merge_dag owner{};REQUIRE(owner.initialize(options(destination),e));merge_prepared_add_report add{};
    CHECK(!owner.add_prepared(anchored,add,e)&&add.attempted&&!add.added&&!owner.usable()&&
      owner.metrics.add_calls==1&&owner.metrics.add_failures==1&&!owner.metrics.graphs_added&&empty_frozen.unchanged(empty));}
  {merge_preparation wrong{};merge_preparation_report r{};auto o=options(private_memory);o.root_boundary={&source.genome_storage,source.nodes[0].genome};
    CHECK(!wrong.initialize_fragment(source,o,r,e)&&r.attempted&&!r.prepared&&!private_memory.current()&&frozen.unchanged(source));}
  {ogi::stop_source stop{};REQUIRE(stop.request_stop());merge_preparation stopped{};merge_preparation_report r{};
    CHECK(!stopped.initialize_fragment(source,options(private_memory),r,e,stop.get_token())&&r.attempted&&r.cancelled&&
      !r.prepared&&!private_memory.current()&&frozen.unchanged(source));}
  // Deliberately stale absolute cache in a caller-owned finalized TREE.
  {merge_preparation rejected{};merge_preparation_report r{};CHECK(!rejected.initialize_fragment(bad,options(private_memory),r,e)&&
    r.attempted&&!r.prepared&&!private_memory.current()&&corrupt.unchanged(bad));}
  CHECK(frozen.unchanged(source)&&empty_frozen.unchanged(empty));
}
void batch_barrier(uint32_t workers){
  memory_budget source_memory{16*pf::mib},controller{8*pf::mib},destination{32*pf::mib};
  memory_budget private_memory[2]{memory_budget{16*pf::mib},memory_budget{16*pf::mib}};error e{};
  graph good{},bad{};REQUIRE(pf::emit(pf::fragment(),good,options(source_memory),e)&&pf::emit(pf::fragment(),bad,options(source_memory),e));
  bad.nodes[2].genome=bad.nodes[3].genome;fitch_test::frozen first{good},second{bad};merge_dag owner{};
  REQUIRE(owner.initialize(options(destination),e));const auto before=owner.metrics;const auto owned=observe(destination);
  {merge_preparation artifacts[2]{};merge_preparation_job jobs[2]{};
    for(unsigned i=0;i<2;++i)jobs[i]={.id=70+i,.source=i?&bad:&good,.output=&artifacts[i],.options=options(private_memory[i]),
      .scope=merge_preparation_scope::structural,.kind=merge_preparation_kind::anchored_tree};
    sampling_executor executor{};REQUIRE(executor.initialize(2,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=64*pf::mib},e));
    merge_preparation_batch_metrics report{};
    // Invalid role combinations reject the entire record span before reset/work.
    for(unsigned fault=0;fault<2;++fault){jobs[1].kind=fault?merge_preparation_kind::anchored_tree:static_cast<merge_preparation_kind>(255);
      jobs[1].scope=fault?merge_preparation_scope::genomes_only:merge_preparation_scope::structural;
      unsigned char saved[sizeof jobs]{};memcpy(saved,jobs,sizeof jobs);uint64_t admitted{};
      CHECK(!merge_preparation_detail::check_jobs(jobs,2,&controller,64*pf::mib,admitted,e)&&!memcmp(saved,jobs,sizeof jobs)&&
        artifacts[0].fresh()&&artifacts[1].fresh()&&!private_memory[0].current()&&!private_memory[1].current());}
    jobs[1].kind=merge_preparation_kind::anchored_tree;jobs[1].scope=merge_preparation_scope::structural;
    const auto control=controller.current();const auto source=source_memory.current();const bool joined=executor.run_merge_preparation(jobs,2,report,e);
    CHECK(!joined&&report.started&&report.succeeded==1&&report.failed==1&&!report.cancelled&&
      report.workers_used==(workers<2?workers:2)&&report.aggregate_reserved_bytes==control+source+32*pf::mib&&
      artifacts[0].usable()&&!artifacts[1].usable()&&jobs[0].status==merge_preparation_status::succeeded&&jobs[1].status==merge_preparation_status::failed);
    // Caller admits no import after any private preparation fails.
    if(joined){merge_prepared_fragment_report unexpected{};CHECK(owner.add_fragment_prepared_contexts(artifacts[0],unexpected,e));}
    CHECK(owner.usable()&&!memcmp(&before,&owner.metrics,sizeof before)&&same(owned,observe(destination))&&first.unchanged(good)&&second.unchanged(bad));
  }CHECK(!controller.current()&&!private_memory[0].current()&&!private_memory[1].current());
}
bool members(const leaf_set_store& store,leaf_set_handle h){const uint64_t expected[]{0,100,101};auto cursor=store.begin(h);uint64_t rank{};
  for(auto value:expected)if(!store.next(cursor,rank)||rank!=value)return false;return !store.next(cursor,rank);}
void sparse_rank_transfer(){
  memory_budget source_memory{8*pf::mib},destination{8*pf::mib};storage_pool destination_pool{};leaf_set_store sink{};error e{};leaf_set_handle survivor{};
  REQUIRE(destination_pool.initialize(destination,storage_backend::chain,e)&&sink.initialize(destination,destination_pool,e,true));
  {storage_pool source_pool{};leaf_set_store source{};REQUIRE(source_pool.initialize(source_memory,storage_backend::chain,e)&&source.initialize(source_memory,source_pool,e,true));
    leaf_set_handle a{},b{},c{},ab{},abc{};bool overlap{};REQUIRE(source.singleton(0,a,e)&&source.singleton(1,b,e)&&source.singleton(2,c,e)&&
      source.unite(a,b,ab,overlap,e)&&!overlap&&source.unite(ab,c,abc,overlap,e)&&!overlap);
    const auto source_budget=observe(source_memory);const auto metrics=source.metrics();const uint64_t map[]{0,100,101};
    const uint64_t invalid[][3]{{0,100,100},{0,101,100},{0,100,__UINT64_MAX__}};
    for(const auto& ranks:invalid){merge_detail::leaf_set_transfer rejected{};const auto frozen=observe(destination);
      CHECK(!rejected.prepare_remapped(source,sink,ranks,3,e)&&same(frozen,observe(destination)));}
    {merge_detail::leaf_set_transfer transfer{};REQUIRE(transfer.prepare_remapped(source,sink,map,3,e)&&transfer.import(abc,survivor,e));
      const auto visits=transfer.branches;const auto unions=transfer.union_calls;leaf_set_handle repeated{};REQUIRE(transfer.import(abc,repeated,e));
      CHECK(sink.exact_equal(repeated,survivor)&&members(sink,survivor)&&visits==source.stored_nodes()&&transfer.branches==visits&&
        transfer.memo_hits&&unions==visits&&transfer.union_calls==unions&&!transfer.intern_attempts&&transfer.new_branches>visits&&
        transfer.union_visits>=transfer.union_calls&&map[0]==0&&map[1]==100&&map[2]==101&&
        same(source_budget,observe(source_memory))&&!memcmp(&metrics,&source.metrics(),sizeof metrics));}
    // Truncated borrowed map is valid at binding, but cannot resolve source rank2.
    {merge_detail::leaf_set_transfer short_map{};REQUIRE(short_map.prepare_remapped(source,sink,map,2,e));leaf_set_handle unchanged{123,7};
      CHECK(!short_map.import(abc,unchanged,e)&&unchanged.id==123&&unchanged.count==7);}
    CHECK(!destination.scratch_current());
  }CHECK(!source_memory.current()&&members(sink,survivor));
}
void destination_failure(unsigned fault){
  memory_budget source_memory{16*pf::mib},private_memory{16*pf::mib},bad_memory{16*pf::mib},destination{32*pf::mib},output_memory{32*pf::mib},scratch{16*pf::mib};
  graph survivor{};error e{};
  {merge_dag owner{};auto o=options(destination);if(fault==2)o.max_nodes=14;REQUIRE(owner.initialize(o,e));
    graph c{},g{},fragment{},bad{};REQUIRE(pf::emit(pf::whole(1,fault==0?1:0),c,options(source_memory),e)&&
      pf::emit(pf::whole(2,fault==0?1:0),g,options(source_memory),e)&&owner.add(c,e)&&owner.add(g,e));
    REQUIRE(pf::emit(fault==1?pf::full_fragment():pf::fragment(),fragment,options(source_memory),e));
    if(fault==3){auto incompatible=pf::fragment();incompatible.state[4][0]=2;REQUIRE(pf::emit(incompatible,bad,options(source_memory),e));}
    fitch_test::frozen frozen{fragment};merge_preparation prepared{};merge_preparation_report prep{};
    REQUIRE(prepared.initialize_fragment(fragment,options(private_memory),prep,e));const auto retained=observe(private_memory);merge_prepared_fragment_report add{};
    if(fault<3){CHECK(!owner.add_fragment_prepared_contexts(prepared,add,e)&&add.attempted&&!add.attached&&!owner.usable()&&
        owner.metrics.fragment_calls==1&&owner.metrics.fragment_failures==1&&!owner.metrics.fragment_successes&&
        owner.metrics.graphs_added==2&&owner.metrics.source_nodes==24&&owner.metrics.source_edges==22&&
        !add.work.context_attachments&&!destination.scratch_current()&&frozen.unchanged(fragment)&&same(retained,observe(private_memory)));
      CHECK((fault==0)==add.local_staged);}
    else{REQUIRE(owner.add_fragment_prepared_contexts(prepared,add,e)&&owner.snapshot(survivor,options(output_memory),e));
      fitch_test::frozen saved{survivor};merge_preparation conflict{};merge_preparation_report bad_prep{};
      REQUIRE(conflict.initialize_fragment(bad,options(bad_memory),bad_prep,e));merge_prepared_fragment_report failed{};
      CHECK(!owner.add_fragment_prepared_contexts(conflict,failed,e)&&failed.attempted&&!failed.local_staged&&!failed.attached&&
        !owner.usable()&&owner.metrics.fragment_calls==2&&owner.metrics.fragment_successes==1&&owner.metrics.fragment_failures==1&&
        owner.metrics.graphs_added==2&&owner.node_count()==15&&owner.edge_count()==20&&saved.unchanged(survivor)&&
        frozen.unchanged(fragment)&&same(retained,observe(private_memory))&&!destination.scratch_current());}
  }
  CHECK(!source_memory.current()&&!private_memory.current()&&!bad_memory.current()&&!destination.current());
  if(fault==3)CHECK(pf::science(survivor,pf::expected(1,false,false),scratch,e));
}
} // namespace
int main(){
  roles_and_local_failures();batch_barrier(1);batch_barrier(4);sparse_rank_transfer();
  for(unsigned fault=0;fault<4;++fault)destination_failure(fault);
  if(!failures)puts("prepared fragment roles, private barriers, sparse rank remap and honest context prefixes pass");
  return failures?1:0;
}
