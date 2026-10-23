#include "structural_merge_fixture.hpp"
#include "final_context_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include "../src/leaf_set_transfer.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace sm=structural_merge_test;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,unknown=__UINT64_MAX__;
using transfer=merge_detail::leaf_set_transfer;
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"prepared novelty guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m,storage_backend b=storage_backend::chain){return {.memory=&m,.storage=b,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
template<class T>struct bytes{unsigned char data[sizeof(T)]{};explicit bytes(const T& value){memcpy(data,&value,sizeof value);}
  bool same(const T& value)const{return !memcmp(data,&value,sizeof value);}};
struct owner_bytes{merge_metrics metrics;merge_node nodes[32]{};merge_edge edges[64]{};uint64_t n{},e{};
  explicit owner_bytes(const merge_dag& m):metrics{m.metrics},n{m.node_count()},e{m.edge_count()}{for(uint64_t i=0;i<n;++i)memcpy(&nodes[i],&m.node_at(i),sizeof(merge_node));for(uint64_t i=0;i<e;++i)memcpy(&edges[i],&m.edge_at(i),sizeof(merge_edge));}
  bool same(const merge_dag& m)const{if(n!=m.node_count()||e!=m.edge_count()||memcmp(&metrics,&m.metrics,sizeof metrics))return false;
    for(uint64_t i=0;i<n;++i)if(memcmp(&nodes[i],&m.node_at(i),sizeof(merge_node)))return false;
    for(uint64_t i=0;i<e;++i)if(memcmp(&edges[i],&m.edge_at(i),sizeof(merge_edge)))return false;return true;}};
bool members(const leaf_set_store& store,leaf_set_handle h){const uint64_t expected[]{0,100,101};auto cursor=store.begin(h);uint64_t rank{};
  for(auto value:expected)if(!store.next(cursor,rank)||rank!=value)return false;return !store.next(cursor,rank);}
void known_rank_helper(){memory_budget source_memory{8*mib},destination{8*mib};storage_pool destination_pool{};leaf_set_store sink{};error e{};leaf_set_handle survivor{};
  REQUIRE(destination_pool.initialize(destination,storage_backend::chain,e)&&sink.initialize(destination,destination_pool,e,true));
  {storage_pool source_pool{};leaf_set_store source{};REQUIRE(source_pool.initialize(source_memory,storage_backend::chain,e)&&source.initialize(source_memory,source_pool,e,true));
    leaf_set_handle a{},b{},c{},d{},ac{},acd{},all{};bool overlap{};
    REQUIRE(source.singleton(0,a,e)&&source.singleton(1,b,e)&&source.singleton(2,c,e)&&source.singleton(3,d,e)&&
      source.unite(a,c,ac,overlap,e)&&!overlap&&source.unite(ac,d,acd,overlap,e)&&!overlap&&source.unite(acd,b,all,overlap,e)&&!overlap);
    const auto old=observe(source_memory);const auto metrics=source.metrics();const uint64_t ranks[]{0,unknown,100,101};
    const uint64_t invalid[][4]{{0,unknown,0,101},{0,unknown,101,100},{0,unknown,uint64_t{1}<<63,unknown}};
    for(const auto& map:invalid){transfer rejected{};const auto before=observe(destination);
      CHECK(!rejected.prepare_known_ranks(source,sink,map,4,e)&&e.code==errc::invalid_graph&&same(before,observe(destination)));}
    {transfer strict{};const auto before=observe(destination);CHECK(!strict.prepare_remapped(source,sink,ranks,4,e)&&same(before,observe(destination)));}
    {transfer rejected{};const auto before=observe(destination);CHECK(!rejected.prepare_known_ranks(source,sink,nullptr,1,e)&&same(before,observe(destination)));}
    {transfer rejected{};const auto before=observe(destination);CHECK(!rejected.prepare_known_ranks(source,sink,ranks,__SIZE_MAX__,e)&&same(before,observe(destination)));}
    {transfer rejected{};CHECK(!rejected.prepare_known_ranks(source,source,ranks,4,e)&&same(old,observe(source_memory)));}
    {transfer known{};REQUIRE(known.prepare_known_ranks(source,sink,ranks,4,e)&&known.import(acd,survivor,e));
      const auto branches=known.branches,unions=known.union_calls;leaf_set_handle repeated{};REQUIRE(known.import(acd,repeated,e));
      CHECK(sink.exact_equal(survivor,repeated)&&members(sink,survivor)&&known.branches==branches&&known.union_calls==unions&&
        branches<=source.stored_nodes()&&branches==unions&&known.memo_hits&&!known.intern_attempts&&known.map_bytes()>=8*source.stored_nodes());
      leaf_set_handle unchanged{123,7};CHECK(!known.import(all,unchanged,e)&&unchanged.id==123&&unchanged.count==7);
      CHECK(!known.import(acd,unchanged,e)&&unchanged.id==123&&unchanged.count==7);}
    {const uint64_t maximum[]{unknown,uint64_t(__INT64_MAX__)};transfer known{};leaf_set_handle out{};
      REQUIRE(known.prepare_known_ranks(source,sink,maximum,2,e)&&known.import(b,out,e));CHECK(out.id==__UINT64_MAX__&&out.count==1);}
    {const uint64_t absent[]{unknown,unknown,unknown,unknown};transfer known{};leaf_set_handle out{123,7};
      REQUIRE(known.prepare_known_ranks(source,sink,absent,4,e)&&known.import({},out,e));CHECK(!out.id&&!out.count);
      out={123,7};CHECK(!known.import(a,out,e)&&out.id==123&&out.count==7);}
    {transfer short_map{};leaf_set_handle out{123,7};REQUIRE(short_map.prepare_known_ranks(source,sink,ranks,2,e));CHECK(!short_map.import(c,out,e)&&out.id==123&&out.count==7);}
    {transfer once{};leaf_set_handle out{123,7};REQUIRE(once.prepare_known_ranks(source,sink,ranks,4,e));
      CHECK(!once.prepare_known_ranks(source,sink,ranks,4,e)&&!once.import(acd,out,e)&&out.id==123&&out.count==7);}
    CHECK(same(old,observe(source_memory))&&!memcmp(&metrics,&source.metrics(),sizeof metrics)&&ranks[0]==0&&ranks[1]==unknown&&ranks[2]==100&&ranks[3]==101&&!destination.scratch_current());
  }CHECK(!source_memory.current()&&members(sink,survivor));
}
fc::model fragment(){fc::model m{};m.nodes=4;m.state[0][0]=1;m.state[1][0]=2;m.name[2]='a';m.name[3]='c';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,7);fc::add(m,1,3,1,8);return m;}
void query_guards(storage_backend backing){memory_budget output_memory{32*mib},scratch{16*mib};graph output{};error e{};
  merge_prepared_partition_novelty_report retained{};
  {memory_budget sources{32*mib},preparations{32*mib},state{32*mib},other_state{32*mib},query{16*mib},tiny{1},failed_memory{1};
    graph base{},donor{},anchored{},dag{},renamed{};auto ac=sm::duplicate(true);ac.taxon[4]=3;auto az=sm::duplicate(true);az.taxon[4]=26;
    const auto source_options=options(sources,backing),prep_options=options(preparations,backing),owner_options=options(state,backing);
    REQUIRE(sm::emit(sm::balanced(),base,source_options,e)&&sm::emit(ac,donor,source_options,e)&&fc::emit(fragment(),anchored,source_options,e)&&
      sm::emit(sm::dag(),dag,source_options,e)&&sm::emit(az,renamed,source_options,e));
    merge_preparation ready{},old{},anchor{},selected{},unknown_prep{},fresh{},failed{};merge_preparation_report p{};
    REQUIRE(ready.initialize(donor,prep_options,merge_preparation_scope::structural,p,e)&&old.initialize(donor,prep_options,p,e)&&
      anchor.initialize_fragment(anchored,prep_options,p,e)&&selected.initialize_subdag(dag,2,prep_options,p,e)&&
      unknown_prep.initialize(renamed,prep_options,merge_preparation_scope::structural,p,e));
    CHECK(!failed.initialize(donor,options(failed_memory,backing),merge_preparation_scope::structural,p,e)&&!failed.usable()&&!failed_memory.current());
    merge_dag owner{},other{};merge_partition_view entry{},foreign{};
    REQUIRE(owner.initialize(owner_options,e)&&owner.add(base,e)&&owner.capture_partition_view(entry,e)&&
      other.initialize(options(other_state,backing),e)&&other.add(base,e)&&other.capture_partition_view(foreign,e));
    // Freeze shared source/PREP budgets only after every actual owner exists.
    const auto source_ledger=observe(sources),prep_ledger=observe(preparations),owner_ledger=observe(state);const owner_bytes before{owner};
    const bytes ready_bytes{ready},old_bytes{old},anchor_bytes{anchor},selected_bytes{selected},unknown_bytes{unknown_prep};
    fitch_test::frozen source{donor},original{base},boundary{anchored},selected_source{dag},unknown_source{renamed};
    const auto unchanged=[&](){return owner.usable()&&ready.usable()&&before.same(owner)&&same(source_ledger,observe(sources))&&
      same(prep_ledger,observe(preparations))&&same(owner_ledger,observe(state))&&ready_bytes.same(ready)&&old_bytes.same(old)&&
      anchor_bytes.same(anchor)&&selected_bytes.same(selected)&&unknown_bytes.same(unknown_prep)&&source.unchanged(donor)&&original.unchanged(base)&&
      boundary.unchanged(anchored)&&selected_source.unchanged(dag)&&unknown_source.unchanged(renamed)&&!query.current()&&!query.scratch_current();};
    const auto rejected=[&](const merge_partition_view& view,const merge_preparation& prep,memory_budget& budget,errc code){
      merge_prepared_partition_novelty_report r{};r.unique_inner_labels=77;const bytes saved{r};const auto ledger_before=observe(budget);
      CHECK(!owner.count_novel_prepared_partitions(view,prep,budget,r,e)&&e.code==code&&saved.same(r)&&same(ledger_before,observe(budget))&&unchanged());};
    rejected({},ready,query,errc::invalid_graph);rejected(foreign,ready,query,errc::invalid_graph);
    auto invalid=entry;invalid.partition_prefix=unknown;rejected(invalid,ready,query,errc::invalid_graph);
    rejected(entry,fresh,query,errc::invalid_graph);rejected(entry,failed,query,errc::invalid_graph);rejected(entry,old,query,errc::unsupported);
    rejected(entry,ready,sources,errc::invalid_graph);rejected(entry,ready,preparations,errc::invalid_graph);rejected(entry,ready,state,errc::invalid_graph);
    merge_prepared_partition_novelty_report r{};REQUIRE(owner.count_novel_prepared_partitions(entry,ready,query,r,e));
    CHECK(r.attempted&&r.complete&&r.problem==errc::none&&r.partition_prefix==entry.partition_prefix&&r.source_nodes==5&&r.prepared_nodes==5&&
      r.names==2&&!r.unknown_names&&r.physical_inner_nodes==2&&r.unique_inner_labels==2&&!r.duplicate_inner_labels&&r.novel_labels==2&&!r.existing_labels&&
      r.rank_map_bytes>=16&&r.payload_bytes>=r.rank_map_bytes&&!r.query_current_bytes&&r.query_peak_bytes==query.peak()&&query.allocation_count()&&unchanged());
    CHECK(!owner.count_novel_prepared_partitions(entry,ready,tiny,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.complete&&
      r.problem==errc::resource_limit&&!r.query_current_bytes&&!tiny.current()&&!tiny.scratch_current()&&unchanged());
    REQUIRE(owner.count_novel_prepared_partitions(entry,anchor,query,r,e));
    CHECK(r.complete&&r.physical_inner_nodes==1&&r.unique_inner_labels==1&&r.novel_labels==1&&!r.existing_labels&&r.names==2&&!r.unknown_names&&unchanged());
    REQUIRE(owner.count_novel_prepared_partitions(entry,selected,query,r,e));
    CHECK(r.complete&&r.source_nodes==10&&r.prepared_nodes==3&&r.physical_inner_nodes==1&&r.unique_inner_labels==1&&
      r.existing_labels==1&&!r.novel_labels&&r.names==2&&!r.unknown_names&&unchanged());
    REQUIRE(owner.count_novel_prepared_partitions(entry,unknown_prep,query,r,e));
    CHECK(r.complete&&r.unknown_names==1&&r.physical_inner_nodes==2&&r.unique_inner_labels==2&&r.novel_labels==2&&!r.existing_labels&&
      !r.transfer_roots&&!r.lookup_roots&&unchanged());retained=r;
    merge_partition_novelty_report old_query{};REQUIRE(owner.count_novel_tree_partitions(entry,base,query,old_query,e));
    CHECK(old_query.complete&&old_query.inner_nodes==3&&old_query.existing_partitions==3&&!old_query.novel_partitions&&unchanged());
    REQUIRE(owner.snapshot(output,options(output_memory,backing),e));
    CHECK(sm::science(output,sm::balanced(),sm::labels::letters,scratch,e));
  }
  CHECK(retained.complete&&retained.novel_labels==2&&retained.unknown_names==1&&sm::science(output,sm::balanced(),sm::labels::letters,scratch,e));
}
} // namespace
int main(){known_rank_helper();query_guards(storage_backend::chain);query_guards(storage_backend::cdra);
  if(!failures)puts("prepared novelty guards pass: strict/known-rank holes and sentinels, const budgets/roles/views/quota/no poison/source-free");return failures?1:0;}
