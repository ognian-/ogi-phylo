#include "structural_merge_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace sm=structural_merge_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"structural merge science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& memory,storage_backend backing,genome_mode mode){
  return {.memory=&memory,.storage=backing,.genomes=mode,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};
}
struct charge{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
enum class path{serial,genomes,structural};
struct private_slot{memory_budget memory{16*sm::mib};merge_preparation value{};merge_preparation_report report{};};

// Capture only literal edge paths while D first exists. Genome representatives
// are REAL CAA/GAA/AAA nodes, never native UA.genome's unused placeholder.
// Snapshot source_id is presentation order, not a native owner identity.
struct owner_identity{
  uint64_t seed[10]{};
  bool capture(const merge_dag& owner,float first){
    if(owner.node_count()!=10||owner.edge_count()!=12)return false;
    for(auto& n:seed)n=sm::none;seed[0]=0;
    const auto edge=[&](unsigned p,unsigned c,float weight){uint64_t found=sm::none;
      for(uint64_t e=0;e<owner.edge_count();++e){const auto& a=owner.edge_at(e);if(a.parent!=seed[p]||sm::bits(a.weight)!=sm::bits(weight))continue;
        if(found!=sm::none)return false;found=a.child;}
      if(found==sm::none||(seed[c]!=sm::none&&seed[c]!=found))return false;seed[c]=found;return true;};
    if(!edge(0,1,first)||!edge(0,2,11)||!edge(1,3,2)||!edge(1,4,3)||!edge(2,5,12)||!edge(2,9,13)||
       !edge(5,3,14)||!edge(5,8,15)||!edge(3,6,4)||!edge(3,7,5)||!edge(4,8,6)||!edge(4,9,7))return false;
    for(unsigned n=0;n<10;++n){if(seed[n]>=10)return false;for(unsigned k=0;k<n;++k)if(seed[n]==seed[k])return false;}return true;
  }
  bool matches(const merge_dag& owner,bool extra,float first)const{
    const auto m=sm::dag(first);if(owner.node_count()!=10||owner.edge_count()!=12)return false;
    uint64_t wanted[16]{},actual[16]{},map[16]{};bool used[10]{},seen[12]{};sm::masks(m,wanted);
    for(unsigned r=6;r<10;++r)actual[seed[r]]=uint64_t{1}<<(r-6);
    for(uint64_t e=0;e<12;++e)if(owner.edge_at(e).parent>=10||owner.edge_at(e).child>=10)return false;
    for(unsigned pass=0;pass<10;++pass)for(uint64_t e=0;e<12;++e){const auto& a=owner.edge_at(e);actual[a.parent]|=actual[a.child];}
    for(uint64_t n=0;n<10;++n){const auto& a=owner.node_at(n);uint64_t parts[2]{},degree{};
      for(uint64_t e=0;e<12;++e)if(owner.edge_at(e).parent==n){const auto bits=actual[owner.edge_at(e).child];uint64_t k{};
        while(k<degree&&parts[k]!=bits)++k;if(k==degree){if(degree==2)return false;parts[degree++]=bits;}}
      unsigned r{};for(;r<10;++r){if(used[r]||a.kind!=(r==0?node_kind::ua:m.taxon[r]?node_kind::leaf:node_kind::inner)||actual[n]!=wanted[r])continue;
        uint64_t expected_parts[2]{},size{};for(uint64_t e=0;e<12;++e)if(m.arcs[e].parent==r){const auto bits=wanted[m.arcs[e].child];uint64_t k{};
          while(k<size&&expected_parts[k]!=bits)++k;if(k==size)expected_parts[size++]=bits;}
        bool equal=degree==size;for(uint64_t k=0;k<degree;++k)equal&=parts[k]==expected_parts[0]||(size==2&&parts[k]==expected_parts[1]);
        const auto representative=m.state[r]==0?6u:m.state[r]==1?1u:3u;
        if(!equal||(r&&a.genome!=owner.node_at(seed[representative]).genome)||((!r||m.taxon[r])&&n!=seed[r]))continue;break;}
      if(r==10||a.source_count!=sm::node_occurrences[r]+uint64_t(extra))return false;used[r]=true;map[n]=r;}
    for(uint64_t e=0;e<12;++e){const auto& a=owner.edge_at(e);unsigned k{};
      while(k<12&&(seen[k]||m.arcs[k].parent!=map[a.parent]||m.arcs[k].child!=map[a.child]))++k;
      if(k==12||a.source_count!=sm::edge_occurrences[k]+uint64_t(extra)||sm::bits(a.weight)!=sm::bits(m.arcs[k].weight))return false;seen[k]=true;}
    return true;
  }
};
void report(const merge_preparation_report& r,const graph& source,const memory_budget& memory,path route,sm::labels names){
  const bool structural=route==path::structural;const auto n=source.nodes.size(),e=source.edges.size();
  CHECK(r.attempted&&r.prepared&&!r.cancelled&&r.problem==errc::none&&r.source_nodes==n&&r.source_edges==e&&
    r.scope==(structural?merge_preparation_scope::structural:merge_preparation_scope::genomes_only)&&
    r.projection_work.edges==n-1&&r.alternative_scanned_edges==e&&r.alternative_checks==e-(n-1)&&
    r.alternative_work.edges==e-(n-1)&&r.projection_work.mutation_records+r.alternative_work.mutation_records==source.mutations.size()&&
    r.payload_bytes>=n*sizeof(genome_handle)&&r.budget_current_bytes==memory.current()&&r.budget_peak_bytes==memory.peak()&&!memory.scratch_current());
  if(structural)CHECK(r.structural_names==4&&r.structural_unique_names==4&&r.structural_generated_names==(names==sm::labels::anonymous?4u:0u)&&
    r.structural_nodes==n&&r.structural_clade_edges==e&&r.structural_partition_entries==(n==10?15u:11u)&&
    r.structural_payload_bytes>0&&r.structural_payload_bytes<=memory.current()&&r.structural_leaf_branches>0&&r.structural_leaf_index_bytes>0);
  else CHECK(!r.structural_names&&!r.structural_generated_names&&!r.structural_unique_names&&!r.structural_nodes&&!r.structural_clade_edges&&
    !r.structural_partition_entries&&!r.names_ns&&!r.ranks_ns&&!r.structure_ns&&!r.structural_payload_bytes&&!r.structural_leaf_branches);
}
void imported(const merge_prepared_add_report& r,const merge_preparation_report& prepared,path route,bool first){
  CHECK(r.attempted&&r.added&&r.problem==errc::none&&r.source_nodes==prepared.source_nodes&&r.source_edges==prepared.source_edges&&
    r.transfer_roots==prepared.source_nodes-1&&r.structural==(route==path::structural));
  if(route==path::structural)CHECK(r.structural_nodes==prepared.source_nodes&&r.structural_partition_entries==prepared.structural_partition_entries-(first?0u:4u)&&
    r.leaf_transfer_roots>0&&r.leaf_transfer_source_branches==prepared.structural_leaf_branches&&
    r.leaf_transfer_branches<=r.leaf_transfer_source_branches&&r.leaf_transfer_map_bytes>0);
  else CHECK(!r.structural_nodes&&!r.structural_partition_entries&&!r.structure_ns&&!r.leaf_transfer_roots&&!r.leaf_transfer_map_bytes&&!r.leaf_transfer_branches);
}
void history(const merge_metrics& m,path route,bool extra){
  CHECK(m.graphs_added==4+uint64_t(extra)&&m.source_nodes==34+10*uint64_t(extra)&&m.source_edges==33+12*uint64_t(extra)&&
    m.duplicate_nodes==21+9*uint64_t(extra)&&m.duplicate_edges==21+12*uint64_t(extra)&&
    m.add_calls==4+uint64_t(extra)&&m.add_successes==m.add_calls&&!m.add_failures);
  if(route==path::serial)CHECK(m.add_projection_work.edges>0&&m.add_rank_sort_calls==1&&m.leaf_multiway_calls>0);
  else CHECK(!m.add_projection_work.edges&&!m.add_alternative_work.edges);
  if(route==path::structural)CHECK(!m.add_generated_names&&!m.add_rank_sort_calls&&!m.add_clade_edges&&!m.leaf_multiway_calls);
}
void sequence(path route,storage_backend backing,genome_mode mode,uint32_t workers,sm::labels names,bool permutation=false,bool positive_first=false,bool extra=false){
  memory_budget destination_memory{32*sm::mib},output_memory{32*sm::mib},scratch{16*sm::mib},source_memory{32*sm::mib},controller{16*sm::mib};
  graph output{};error err{};const auto first=positive_first?0.0f:-0.0f;owner_identity identity{};
  {merge_dag owner{};REQUIRE(owner.initialize(options(destination_memory,backing,mode),err));
    {graph sources[3]{};private_slot slots[3]{};
      const sm::model models[]{sm::dag(),sm::balanced(positive_first?0.0f:-0.0f),sm::caterpillar()};
      for(unsigned i=0;i<3;++i){const auto input=permutation?sm::permuted(models[i]):models[i];
        REQUIRE(sm::emit(input,sources[i],options(source_memory,backing,mode),err,names,true));}
      fitch_test::frozen d{sources[0]},b{sources[1]},c{sources[2]};const auto frozen=observe(source_memory);
      if(route==path::structural){sampling_executor executor{};merge_preparation_job jobs[3]{};merge_preparation_batch_metrics batch{};
        const sampling_batch_options plan{.memory=&controller,.workers=workers,.aggregate_owned_bytes=128*sm::mib};
        REQUIRE(executor.initialize(3,plan,err));const auto current=controller.current();
        for(unsigned i=0;i<3;++i){jobs[i].id=900+i;jobs[i].source=&sources[i];jobs[i].output=&slots[i].value;
          jobs[i].options=options(slots[i].memory,backing,mode);jobs[i].scope=merge_preparation_scope::structural;}
        REQUIRE(executor.run_merge_preparation(jobs,3,batch,err));
        CHECK(batch.started&&batch.submitted==3&&batch.succeeded==3&&!batch.failed&&!batch.cancelled&&batch.workers_requested==workers&&
          batch.workers_used==(workers<3?workers:3)&&batch.aggregate_reserved_bytes==frozen.current+current+48*sm::mib);
        for(unsigned i=0;i<3;++i){CHECK(jobs[i].status==merge_preparation_status::succeeded);slots[i].report=jobs[i].report;report(slots[i].report,sources[i],slots[i].memory,route,names);}}
      else if(route==path::genomes)for(unsigned j=0;j<3;++j){const auto i=2-j;REQUIRE(slots[i].value.initialize(sources[i],options(slots[i].memory,backing,mode),slots[i].report,err));
        report(slots[i].report,sources[i],slots[i].memory,route,names);}
      charge retained[3]{};for(unsigned i=0;i<3;++i)retained[i]=observe(slots[i].memory);
      const unsigned order[]{positive_first?1u:0u,positive_first?0u:1u,2,1};
      for(unsigned row=0;row<4+unsigned(extra);++row){const auto i=row==4?0u:order[row];
        if(route==path::serial)REQUIRE(owner.add(sources[i],err));
        else{merge_prepared_add_report added{};REQUIRE(owner.add_prepared(slots[i].value,added,err));imported(added,slots[i].report,route,row==0);}
        if(i==0&&row<2)REQUIRE(identity.capture(owner,first));}
      history(owner.metrics,route,extra);CHECK(identity.matches(owner,extra,first));
      CHECK(d.unchanged(sources[0])&&b.unchanged(sources[1])&&c.unchanged(sources[2])&&same(frozen,observe(source_memory)));
      for(unsigned i=0;i<3;++i)CHECK(same(retained[i],observe(slots[i].memory)));
    } // All borrowed sources/preparations are gone BEFORE snapshot emission.
    CHECK(!source_memory.current()&&!controller.current()&&identity.matches(owner,extra,first));
    REQUIRE(owner.snapshot(output,options(output_memory,backing,mode),err));CHECK(sm::science(output,sm::dag(first),names,scratch,err));
  } // The owned snapshot survives native MERGE as well as all inputs.
  CHECK(!destination_memory.current()&&sm::science(output,sm::dag(first),names,scratch,err));
}
void physical_collapse(storage_backend backing,genome_mode mode,bool distinct,bool reverse){
  memory_budget state{16*sm::mib},output_memory{16*sm::mib},source_memory{16*sm::mib},private_memory{16*sm::mib},scratch{16*sm::mib};
  graph output{};error err{};
  {merge_dag owner{};REQUIRE(owner.initialize(options(state,backing,mode),err));
    {graph source{};const auto literal=sm::duplicate(distinct,reverse);REQUIRE(sm::emit(literal,source,options(source_memory,backing,mode),err));
      fitch_test::frozen frozen{source};const auto charged=observe(source_memory);merge_preparation p{};merge_preparation_report prepared{};
      REQUIRE(p.initialize(source,options(private_memory,backing,mode),merge_preparation_scope::structural,prepared,err));
      CHECK(prepared.structural_names==2&&prepared.structural_unique_names==2&&prepared.structural_nodes==5&&prepared.structural_clade_edges==6&&prepared.structural_partition_entries==7);
      merge_prepared_add_report added{};REQUIRE(owner.add_prepared(p,added,err));
      CHECK(owner.node_count()==(distinct?5u:4u)&&owner.edge_count()==(distinct?6u:3u)&&owner.metrics.graphs_added==1&&owner.metrics.source_nodes==5&&owner.metrics.source_edges==6&&
        owner.metrics.duplicate_nodes==(distinct?0u:1u)&&owner.metrics.duplicate_edges==(distinct?0u:3u));
      for(uint64_t n=0;n<owner.node_count();++n)CHECK(owner.node_at(n).source_count==uint64_t(!distinct&&owner.node_at(n).kind==node_kind::inner?2:1));
      for(uint64_t e=0;e<owner.edge_count();++e)CHECK(owner.edge_at(e).source_count==(distinct?1u:2u));
      CHECK(frozen.unchanged(source)&&same(charged,observe(source_memory)));}
    CHECK(!source_memory.current()&&!private_memory.current());REQUIRE(owner.snapshot(output,options(output_memory,backing,mode),err));}
  CHECK(sm::science(output,distinct?sm::duplicate(true,reverse):sm::collapsed(reverse),sm::labels::letters,scratch,err)&&!state.current());
}
} // namespace
int main(){
  CHECK(sm::mutations(sm::balanced())==7&&sm::mutations(sm::caterpillar())==6&&sm::mutations(sm::dag())==11);
  uint64_t nodes{},edges{};for(auto n:sm::node_occurrences)nodes+=n;for(auto e:sm::edge_occurrences)edges+=e;CHECK(nodes==34&&edges==33&&34-4-(10-1)==21&&33-12==21);
  sequence(path::serial,storage_backend::chain,genome_mode::shared,1,sm::labels::letters);
  sequence(path::genomes,storage_backend::chain,genome_mode::shared,1,sm::labels::letters,false,false,true);
  sequence(path::structural,storage_backend::chain,genome_mode::shared,1,sm::labels::letters,false,false,true);
  sequence(path::structural,storage_backend::cdra,genome_mode::shared,4,sm::labels::binary,true,true);
  sequence(path::structural,storage_backend::chain,genome_mode::copied,4,sm::labels::anonymous);
  physical_collapse(storage_backend::chain,genome_mode::shared,false,false);
  physical_collapse(storage_backend::cdra,genome_mode::copied,false,true);
  physical_collapse(storage_backend::chain,genome_mode::shared,true,false);
  if(!failures)puts("structural preparation preserves literal partitions, physical history, binary/generated identities and source-free survivors");
  return failures?1:0;
}
