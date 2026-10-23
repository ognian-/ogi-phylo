#include "structural_merge_fixture.hpp"
#include "final_context_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace sm=structural_merge_test;
namespace fc=final_context_test;
namespace {
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"partition novelty science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m,storage_backend b){return {.memory=&m,.storage=b,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
struct owner_bytes{merge_metrics metrics{};merge_node nodes[32]{};merge_edge edges[64]{};uint64_t n{},e{};
  explicit owner_bytes(const merge_dag& m):metrics{m.metrics},n{m.node_count()},e{m.edge_count()}{
    for(uint64_t i=0;i<n;++i)memcpy(&nodes[i],&m.node_at(i),sizeof(merge_node));for(uint64_t i=0;i<e;++i)memcpy(&edges[i],&m.edge_at(i),sizeof(merge_edge));}
  bool same(const merge_dag& m)const{if(n!=m.node_count()||e!=m.edge_count()||memcmp(&metrics,&m.metrics,sizeof metrics))return false;
    for(uint64_t i=0;i<n;++i)if(memcmp(&nodes[i],&m.node_at(i),sizeof(merge_node)))return false;
    for(uint64_t i=0;i<e;++i)if(memcmp(&edges[i],&m.edge_at(i),sizeof(merge_edge)))return false;return true;}};
fc::model proper(bool holes){fc::model m{};m.nodes=4;m.state[0][0]=1;m.state[1][0]=2;m.name[2]='a';m.name[3]=holes?'c':'b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,7);fc::add(m,1,3,1,8);return m;}
void query(const merge_dag& m,const merge_partition_view& view,const graph& tree,memory_budget& q,
           uint64_t leaves,uint64_t inner,uint64_t novel,uint64_t unknown=0){
  error e{};const owner_bytes before{m};const auto source_budget=observe(*tree.memory);fitch_test::frozen source{tree};merge_partition_novelty_report r{};
  REQUIRE(m.count_novel_tree_partitions(view,tree,q,r,e));CHECK(r.attempted&&r.complete&&r.problem==errc::none&&r.partition_prefix==view.partition_prefix&&
    r.leaves==leaves&&r.inner_nodes==inner&&r.novel_partitions==novel&&r.existing_partitions==inner-novel&&r.unknown_leaves==unknown&&
    !q.current()&&!q.scratch_current()&&q.allocation_count()&&before.same(m)&&source.unchanged(tree)&&same(source_budget,observe(*tree.memory)));}
void science(storage_backend backing){
  memory_budget sources{32*sm::mib},state{32*sm::mib},query_memory{16*sm::mib},output_memory{32*sm::mib},scratch{16*sm::mib};error e{};graph output{};
  {graph b{},c{},genotype{},unknown{},ab{},ac{};auto changed=sm::balanced();changed.state[1]=2;changed.state[2]=changed.state[3]=1;
    auto renamed=sm::balanced();renamed.taxon[5]=26;
    REQUIRE(sm::emit(sm::balanced(),b,options(sources,backing),e)&&sm::emit(sm::caterpillar(),c,options(sources,backing),e)&&
      sm::emit(changed,genotype,options(sources,backing),e)&&sm::emit(renamed,unknown,options(sources,backing),e)&&
      fc::emit(proper(false),ab,options(sources,backing),e)&&fc::emit(proper(true),ac,options(sources,backing),e));
    fitch_test::frozen frozen_b{b},frozen_c{c},frozen_g{genotype},frozen_u{unknown},frozen_ab{ab},frozen_ac{ac};
    merge_dag owner{};REQUIRE(owner.initialize(options(state,backing),e)&&owner.add(b,e));
    const auto current=observe(state);const owner_bytes initial{owner};merge_partition_view entry{};REQUIRE(owner.capture_partition_view(entry,e));
    CHECK(entry.owner==&owner&&entry.partition_prefix&&initial.same(owner)&&same(current,observe(state)));
    // Same full leaf set is insufficient: AB|CD differs from ABC|D and AB|C.
    query(owner,entry,b,query_memory,4,3,0);query(owner,entry,c,query_memory,4,3,2);
    // Genome disagreement contributes zero novelty, including fixed boundaries.
    query(owner,entry,genotype,query_memory,4,3,0);query(owner,entry,ab,query_memory,2,1,0);
    query(owner,entry,ac,query_memory,2,1,1); // dense0/1 -> owner0/2 rank holes.
    query(owner,entry,unknown,query_memory,4,3,2,1); // only AB and its root contain z.
    CHECK(initial.same(owner)&&same(current,observe(state)));
    REQUIRE(owner.add(c,e));const auto grown=observe(state);const owner_bytes after_add{owner};merge_partition_view later{};
    REQUIRE(owner.capture_partition_view(later,e));CHECK(later.partition_prefix>entry.partition_prefix);
    // Earlier-added partitions STILL count novel through the old entry view.
    query(owner,entry,c,query_memory,4,3,2);query(owner,later,c,query_memory,4,3,0);
    CHECK(after_add.same(owner)&&same(grown,observe(state))&&frozen_b.unchanged(b)&&frozen_c.unchanged(c)&&frozen_g.unchanged(genotype)&&
      frozen_u.unchanged(unknown)&&frozen_ab.unchanged(ab)&&frozen_ac.unchanged(ac));
    REQUIRE(owner.snapshot(output,options(output_memory,backing),e));CHECK(sm::science(output,sm::dag(),sm::labels::letters,scratch,e));
  }CHECK(!sources.current()&&!state.current()&&!query_memory.current()&&sm::science(output,sm::dag(),sm::labels::letters,scratch,e));
}
} // namespace
int main(){science(storage_backend::chain);science(storage_backend::cdra);if(!failures)puts("literal partition-only membership, rank holes, unknown containment and read-only entry views pass");return failures?1:0;}
