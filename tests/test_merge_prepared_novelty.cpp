#include "structural_merge_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include <pthread.h>
#include <stdio.h>
using namespace ogi_phylo;
namespace sm=structural_merge_test;
namespace {
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"prepared novelty science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m,storage_backend b){return {.memory=&m,.storage=b,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
struct owner_bytes{merge_metrics metrics{};merge_node nodes[32]{};merge_edge edges[64]{};uint64_t n{},e{};
  explicit owner_bytes(const merge_dag& m):metrics{m.metrics},n{m.node_count()},e{m.edge_count()}{
    for(uint64_t i=0;i<n;++i)memcpy(&nodes[i],&m.node_at(i),sizeof(merge_node));for(uint64_t i=0;i<e;++i)memcpy(&edges[i],&m.edge_at(i),sizeof(merge_edge));}
  bool unchanged(const merge_dag& m)const{if(n!=m.node_count()||e!=m.edge_count()||memcmp(&metrics,&m.metrics,sizeof metrics))return false;
    for(uint64_t i=0;i<n;++i)if(memcmp(&nodes[i],&m.node_at(i),sizeof(merge_node)))return false;
    for(uint64_t i=0;i<e;++i)if(memcmp(&edges[i],&m.edge_at(i),sizeof(merge_edge)))return false;return true;}};
struct slot{memory_budget memory{8*sm::mib};merge_preparation preparation{};};
sm::model star(){sm::model m{};m.nodes=6;for(unsigned n=0;n<4;++n)m.taxon[2+n]=uint8_t(n+1);
  sm::add(m,0,1,0,-0.0f);for(unsigned n=0;n<4;++n)sm::add(m,1,2+n,n,float(21+n));return m;}
// The star and D share only UA and the four AAA leaves: 11N/17E/11M.
sm::model united(){sm::model m{};m.nodes=11;m.state[2]=m.state[3]=1;m.state[4]=m.state[5]=m.state[6]=2;
  for(unsigned n=0;n<4;++n)m.taxon[7+n]=uint8_t(n+1);sm::add(m,0,1,0,-0.0f);
  for(unsigned n=0;n<4;++n)sm::add(m,1,7+n,n,float(21+n));
  constexpr uint64_t map[]{0,2,3,4,5,6,7,8,9,10};const auto d=sm::dag();
  for(uint64_t e=0;e<d.edges;++e){const auto& a=d.arcs[e];sm::add(m,map[a.parent],map[a.child],a.clade,a.weight);}return m;}
struct query_task{memory_budget memory{16*sm::mib};const merge_dag* owner{};merge_partition_view view{};
  const merge_preparation* preparation{};merge_prepared_partition_novelty_report report{};error problem{};bool ok{};};
void* run_query(void* p){auto& t=*static_cast<query_task*>(p);t.ok=t.owner->count_novel_prepared_partitions(t.view,*t.preparation,t.memory,t.report,t.problem);return nullptr;}
void result(const query_task& t,uint64_t nodes,uint64_t names,uint64_t physical,uint64_t unique,uint64_t novel,uint64_t unknown){
  const auto& r=t.report;CHECK(t.ok&&r.attempted&&r.complete&&r.problem==errc::none&&r.partition_prefix==t.view.partition_prefix&&
    r.source_nodes==nodes&&r.prepared_nodes==nodes&&r.names==names&&r.unknown_names==unknown&&r.physical_inner_nodes==physical&&
    r.unique_inner_labels==unique&&r.duplicate_inner_labels==physical-unique&&r.novel_labels==novel&&r.existing_labels==unique-novel&&
    r.payload_bytes>=r.rank_map_bytes&&r.rank_map_bytes>=names*sizeof(uint64_t)&&r.source_branches&&
    !r.query_current_bytes&&r.query_peak_bytes==t.memory.peak()&&!t.memory.current()&&!t.memory.scratch_current()&&t.memory.allocation_count());}
void query(const merge_dag& owner,const merge_partition_view& view,const merge_preparation& preparation,memory_budget& state,
           uint64_t names,uint64_t physical,uint64_t unique,uint64_t novel,uint64_t unknown=0,unsigned parallel=1){
  const auto& source=*preparation.source();fitch_test::frozen frozen{source};const owner_bytes before{owner};
  const auto source_charge=observe(*source.memory),prepared_charge=observe(*preparation.memory()),owner_charge=observe(state);
  unsigned char bytes[sizeof(merge_preparation)]{};memcpy(bytes,&preparation,sizeof preparation);query_task tasks[4]{};
  pthread_t threads[4]{};bool started[4]{};
  for(unsigned i=0;i<parallel;++i){auto& t=tasks[i];t.owner=&owner;t.view=view;t.preparation=&preparation;
    if(parallel==1)run_query(&t);else{started[i]=pthread_create(&threads[i],nullptr,run_query,&t)==0;CHECK(started[i]);}}
  for(unsigned i=0;i<parallel;++i)if(started[i])CHECK(pthread_join(threads[i],nullptr)==0);
  for(unsigned i=0;i<parallel;++i)if(parallel==1||started[i])result(tasks[i],source.nodes.size(),names,physical,unique,novel,unknown);
  CHECK(before.unchanged(owner)&&same(owner_charge,observe(state))&&same(prepared_charge,observe(*preparation.memory()))&&
    same(source_charge,observe(*source.memory))&&frozen.unchanged(source)&&!memcmp(bytes,&preparation,sizeof preparation));
}
void science(storage_backend backing,sm::labels names,unsigned workers){
  memory_budget source_memory{32*sm::mib},balanced_memory{32*sm::mib},state{32*sm::mib},controller{8*sm::mib},
    output_memory{32*sm::mib},scratch{16*sm::mib};error e{};graph output{};
  {
    merge_dag owner{};
    {
      graph balanced{},seed{},sources[6]{};slot slots[6]{};merge_preparation_job jobs[6]{};
      auto same_ac=sm::duplicate(false),distinct_ac=sm::duplicate(true);same_ac.taxon[4]=distinct_ac.taxon[4]=3;
      const sm::model literal[]{sm::dag(),sm::permuted(sm::dag()),same_ac,distinct_ac,sm::duplicate(true),sm::dag()};
      REQUIRE(sm::emit(sm::balanced(),balanced,options(source_memory,backing),e,names)&&sm::emit(star(),seed,options(source_memory,backing),e,names));
      for(unsigned i=0;i<6;++i){REQUIRE(sm::emit(literal[i],sources[i],options(source_memory,backing),e,names));
        // Fourth identity z replaces only d (or binary b), before PREP.
        if(i==5){const auto text=sources[i].nodes[9].compat_sample;REQUIRE(text.size==1);sources[i].strings[text.offset]='z';}
        jobs[i]={.id=10+i,.source=&sources[i],.output=&slots[i].preparation,.options=options(slots[i].memory,backing),.scope=merge_preparation_scope::structural};}
      const auto before_prepare=observe(source_memory);
      {
        sampling_executor executor{};REQUIRE(executor.initialize(6,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=256*sm::mib},e));
        const auto admission=controller.current()+source_memory.current()+6*slots[0].memory.limit();merge_preparation_batch_metrics batch{};
        REQUIRE(executor.run_merge_preparation(jobs,6,batch,e));CHECK(batch.started&&batch.submitted==6&&batch.succeeded==6&&!batch.failed&&!batch.cancelled&&
          batch.workers_used==workers&&batch.aggregate_reserved_bytes==admission&&same(before_prepare,observe(source_memory)));
      }
      CHECK(!controller.current()&&!controller.scratch_current());
      for(unsigned i=0;i<6;++i){const auto& r=jobs[i].report;CHECK(slots[i].preparation.usable()&&r.prepared&&r.scope==merge_preparation_scope::structural&&
        r.source_nodes==literal[i].nodes&&r.source_edges==literal[i].edges&&r.structural_nodes==literal[i].nodes&&
        r.projection_work.edges==literal[i].nodes-1&&r.alternative_checks==literal[i].edges-(literal[i].nodes-1)&&r.structural_payload_bytes);}
      merge_dag known{};REQUIRE(known.initialize(options(balanced_memory,backing),e)&&known.add(balanced,e));merge_partition_view known_view{};
      REQUIRE(known.capture_partition_view(known_view,e));
      // Existing AB membership ignores that source CAA differs from CURRENT's GAA.
      query(known,known_view,slots[0].preparation,balanced_memory,4,5,5,2);
      query(known,known_view,slots[1].preparation,balanced_memory,4,5,5,2);
      query(known,known_view,slots[2].preparation,balanced_memory,2,2,1,1);
      query(known,known_view,slots[3].preparation,balanced_memory,2,2,2,2);
      query(known,known_view,slots[4].preparation,balanced_memory,2,2,2,0);
      // Three ancestors contain z; known AB still matches, while AB|C was already novel.
      query(known,known_view,slots[5].preparation,balanced_memory,4,5,5,4,1);
      // The two CAA roots have different child partitions, so both count.
      REQUIRE(owner.initialize(options(state,backing),e)&&owner.add(seed,e));merge_partition_view entry{};
      REQUIRE(owner.capture_partition_view(entry,e));query(owner,entry,slots[0].preparation,state,4,5,5,5,0,workers);
      merge_prepared_add_report added{};REQUIRE(owner.add_prepared(slots[0].preparation,added,e));
      CHECK(added.added&&added.structural&&owner.node_count()==11&&owner.edge_count()==17&&owner.metrics.graphs_added==2&&
        owner.metrics.source_nodes==16&&owner.metrics.source_edges==17&&owner.metrics.duplicate_nodes==4&&!owner.metrics.duplicate_edges);
      merge_partition_view later{};REQUIRE(owner.capture_partition_view(later,e));CHECK(later.partition_prefix>entry.partition_prefix);
      query(owner,entry,slots[0].preparation,state,4,5,5,5);query(owner,later,slots[0].preparation,state,4,5,5,0,0,workers);
    }
    CHECK(!source_memory.current()&&!balanced_memory.current()&&!controller.current());
    REQUIRE(owner.snapshot(output,options(output_memory,backing),e));CHECK(sm::science(output,united(),names,scratch,e));
  }
  CHECK(!state.current()&&!source_memory.current()&&sm::science(output,united(),names,scratch,e));
}
} // namespace
int main(){science(storage_backend::chain,sm::labels::letters,1);science(storage_backend::cdra,sm::labels::binary,4);
  if(!failures)puts("exact prepared-DAG label multiplicity, frozen membership, parallel readers and source-free payload pass");return failures?1:0;}
