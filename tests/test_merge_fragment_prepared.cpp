#include "prepared_fragment_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace pf=prepared_fragment_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"prepared fragment science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m,storage_backend backing,genome_mode mode){return {.memory=&m,.storage=backing,.genomes=mode,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};}
struct charge{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
struct prepared_slot{memory_budget memory{16*pf::mib};merge_preparation value{};merge_preparation_report report{};};
struct identity{
  uint64_t seed[13]{};
  bool capture(const merge_dag& owner){
    if(owner.node_count()!=13||owner.edge_count()!=14)return false;for(auto& n:seed)n=pf::none;seed[0]=0;
    const auto edge=[&](unsigned p,unsigned c,float weight){uint64_t found=pf::none;
      for(uint64_t e=0;e<owner.edge_count();++e){const auto& a=owner.edge_at(e);if(a.parent!=seed[p]||pf::bits(a.weight)!=pf::bits(weight))continue;
        if(found!=pf::none)return false;found=a.child;}
      if(found==pf::none||(seed[c]!=pf::none&&seed[c]!=found))return false;seed[c]=found;return true;};
    if(!edge(0,1,11)||!edge(0,2,12)||!edge(1,3,0.0f)||!edge(1,4,14)||!edge(2,3,-0.0f)||!edge(2,4,16)||
       !edge(3,5,2)||!edge(3,6,3)||!edge(4,7,4)||!edge(4,8,5)||!edge(6,9,6)||!edge(6,10,7)||!edge(8,11,8)||!edge(8,12,9))return false;
    for(unsigned r=0;r<13;++r){if(seed[r]>=13)return false;for(unsigned k=0;k<r;++k)if(seed[r]==seed[k])return false;}return true;
  }
  bool matches(const merge_dag& owner,uint64_t calls,bool minus_first)const{
    const auto m=pf::expected(calls,minus_first);if(owner.node_count()!=m.nodes||owner.edge_count()!=m.edges)return false;
    uint64_t wanted[32]{},actual[32]{},mapping[32]{};bool used[32]{},seen[64]{};pf::masks(m,wanted);
    for(unsigned r=0;r<13;++r)if(m.name[r])actual[seed[r]]=uint64_t{1}<<(m.name[r]-'a');
    for(uint64_t e=0;e<m.edges;++e)if(owner.edge_at(e).parent>=m.nodes||owner.edge_at(e).child>=m.nodes)return false;
    for(uint64_t pass=0;pass<m.nodes;++pass)for(uint64_t e=0;e<m.edges;++e){const auto& a=owner.edge_at(e);actual[a.parent]|=actual[a.child];}
    for(uint64_t n=0;n<m.nodes;++n){const auto& a=owner.node_at(n);uint64_t parts[2]{},degree{};
      for(uint64_t e=0;e<m.edges;++e)if(owner.edge_at(e).parent==n){const auto bits=actual[owner.edge_at(e).child];uint64_t k{};
        while(k<degree&&parts[k]!=bits)++k;if(k==degree){if(degree==2)return false;parts[degree++]=bits;}}
      uint64_t r{};for(;r<m.nodes;++r){if(used[r]||a.kind!=(r==0?node_kind::ua:m.name[r]?node_kind::leaf:node_kind::inner)||actual[n]!=wanted[r])continue;
        uint64_t expected[2]{},count{};for(uint64_t e=0;e<m.edges;++e)if(m.arcs[e].parent==r){const auto bits=wanted[m.arcs[e].child];uint64_t k{};
          while(k<count&&expected[k]!=bits)++k;if(k==count)expected[count++]=bits;}
        bool equal=degree==count;for(uint64_t k=0;k<degree;++k)equal&=parts[k]==expected[0]||(count==2&&parts[k]==expected[1]);
        // UA.genome is an unused placeholder. AAA anchors to a REAL old root.
        const auto representative=m.state[r][0]==0?3u:m.state[r][0]==1?1u:2u;
        if(!equal||(r&&a.genome!=owner.node_at(seed[representative]).genome)||((!r||m.name[r])&&n!=seed[r]))continue;break;}
      if(r==m.nodes||a.source_count!=pf::node_occurrence(r,calls))return false;mapping[n]=r;used[r]=true;}
    for(uint64_t e=0;e<m.edges;++e){const auto& a=owner.edge_at(e);uint64_t r{};
      while(r<m.edges&&(seen[r]||m.arcs[r].parent!=mapping[a.parent]||m.arcs[r].child!=mapping[a.child]))++r;
      if(r==m.edges||a.source_count!=pf::edge_occurrence(r,calls)||pf::bits(a.weight)!=pf::bits(m.arcs[r].weight))return false;seen[r]=true;}
    return true;
  }
};
void preparation(const merge_preparation_report& r,const graph& source,const memory_budget& memory,bool empty){
  CHECK(r.attempted&&r.prepared&&!r.cancelled&&r.problem==errc::none&&r.scope==merge_preparation_scope::structural&&r.kind==merge_preparation_kind::anchored_tree&&
    r.source_nodes==6&&r.source_edges==5&&r.boundary_entries==uint64_t(!empty)&&r.validation.tree_fast_path&&r.validation.nodes_checked==6&&r.validation.edges_checked==5&&
    r.projection_work.edges==5&&r.projection_work.mutation_records==(empty?4u:3u)&&r.alternative_scanned_edges==5&&!r.alternative_checks&&
    r.structural_names==3&&r.structural_unique_names==3&&!r.structural_generated_names&&r.structural_nodes==6&&r.structural_clade_edges==5&&r.structural_partition_entries==8&&
    r.budget_current_bytes==memory.current()&&r.budget_peak_bytes==memory.peak()&&r.structural_payload_bytes>0&&source.nodes[0].genome.count==uint64_t(!empty));
}
void imported(const merge_prepared_fragment_report& r,const merge_preparation_report& p,uint64_t prefix,bool empty){
  CHECK(r.attempted&&r.local_staged&&r.attached&&r.problem==errc::none&&r.source_nodes==6&&r.source_edges==5&&r.boundary_entries==uint64_t(!empty)&&
    r.context_prefix_nodes==prefix&&r.rank_map_bytes==3*sizeof(uint64_t)&&r.transfer_roots==5&&r.structural_nodes==5&&r.structural_partition_entries==4&&
    r.leaf_transfer_source_branches==p.structural_leaf_branches&&r.leaf_transfer_branches<=r.leaf_transfer_source_branches&&r.leaf_transfer_union_calls>0&&
    r.work.local_nodes==5&&r.work.internal_edges==4&&r.work.context_attachments==2&&r.work.context_node_scans==prefix-1&&!r.work.validation_ns&&
    !r.work.projection.edges&&!r.work.projection.mutation_records&&!r.work.projection.allele_values&&!r.work.projection.shared_updates&&
    !r.work.projection.copied_materializations&&!r.work.projection.copied_builds);
}
void history(const merge_metrics& m,bool prepared){
  CHECK(m.graphs_added==2&&m.source_nodes==24&&m.source_edges==22&&m.add_calls==2&&m.add_successes==2&&!m.add_failures&&
    m.fragment_calls==4&&m.fragment_successes==4&&!m.fragment_failures&&m.fragment_local_nodes==20&&m.fragment_internal_edges==16&&
    m.fragment_context_attachments==8&&m.fragment_context_node_scans==54&&m.duplicate_nodes==28&&m.duplicate_edges==26&&
    m.fragment_projection_work.edges==(prepared?0u:20u)&&m.fragment_projection_work.mutation_records==(prepared?0u:13u));
}
void science(bool prepared,storage_backend backing,genome_mode mode,uint32_t workers,bool minus_first=false){
  memory_budget merge_memory{32*pf::mib},source_memory{32*pf::mib},output_memory{32*pf::mib},control{8*pf::mib},scratch{16*pf::mib};graph output{};error err{};identity native{};
  {merge_dag owner{};REQUIRE(owner.initialize(options(merge_memory,backing,mode),err));
    {graph c{},g{};REQUIRE(pf::emit(pf::whole(1),c,options(source_memory,backing,mode),err)&&pf::emit(pf::whole(2),g,options(source_memory,backing,mode),err)&&owner.add(c,err)&&owner.add(g,err));}
    REQUIRE(native.capture(owner));CHECK(native.matches(owner,0,minus_first));
    {graph sources[3]{};prepared_slot slots[3]{};const pf::model models[]{pf::fragment(),pf::fragment(false,true,true),pf::fragment(true)};
      for(unsigned i=0;i<3;++i)REQUIRE(pf::emit(models[i],sources[i],options(source_memory,backing,mode),err));
      fitch_test::frozen a{sources[0]},b{sources[1]},empty{sources[2]};const auto frozen=observe(source_memory);
      if(prepared&&workers==1)for(unsigned k=0;k<3;++k){const auto i=2-k;REQUIRE(slots[i].value.initialize_fragment(sources[i],options(slots[i].memory,backing,mode),slots[i].report,err));
        preparation(slots[i].report,sources[i],slots[i].memory,i==2);}
      else if(prepared){sampling_executor executor{};merge_preparation_job jobs[3]{};merge_preparation_batch_metrics batch{};
        const sampling_batch_options plan{.memory=&control,.workers=workers,.aggregate_owned_bytes=128*pf::mib};REQUIRE(executor.initialize(3,plan,err));const auto current=control.current();
        for(unsigned i=0;i<3;++i){jobs[i].id=31+i;jobs[i].source=&sources[i];jobs[i].output=&slots[i].value;jobs[i].options=options(slots[i].memory,backing,mode);
          jobs[i].scope=merge_preparation_scope::structural;jobs[i].kind=merge_preparation_kind::anchored_tree;}
        REQUIRE(executor.run_merge_preparation(jobs,3,batch,err));CHECK(batch.started&&batch.succeeded==3&&!batch.failed&&!batch.cancelled&&batch.workers_used==3&&
          batch.aggregate_reserved_bytes==frozen.current+current+48*pf::mib);
        for(unsigned i=0;i<3;++i){CHECK(jobs[i].status==merge_preparation_status::succeeded);slots[i].report=jobs[i].report;preparation(slots[i].report,sources[i],slots[i].memory,i==2);}}
      CHECK(!owner.metrics.fragment_calls&&owner.metrics.graphs_added==2&&a.unchanged(sources[0])&&b.unchanged(sources[1])&&empty.unchanged(sources[2])&&same(frozen,observe(source_memory)));
      charge private_before[3]{};for(unsigned i=0;i<3;++i)private_before[i]=observe(slots[i].memory);
      const unsigned order[]{minus_first?1u:0u,minus_first?0u:1u,minus_first?1u:0u,2};
      for(unsigned row=0;row<4;++row){const auto i=order[row];const auto prefix=owner.node_count();
        if(prepared){merge_prepared_fragment_report r{};REQUIRE(owner.add_fragment_prepared_contexts(slots[i].value,r,err));imported(r,slots[i].report,prefix,i==2);}
        else REQUIRE(owner.add_fragment_contexts(sources[i],err));}
      history(owner.metrics,prepared);CHECK(native.matches(owner,4,minus_first)&&a.unchanged(sources[0])&&b.unchanged(sources[1])&&empty.unchanged(sources[2])&&same(frozen,observe(source_memory)));
      for(unsigned i=0;i<3;++i)CHECK(same(private_before[i],observe(slots[i].memory)));
    } // EVERY borrowed fragment, its boundary and all preparations retire.
    CHECK(!source_memory.current()&&!control.current()&&native.matches(owner,4,minus_first));REQUIRE(owner.snapshot(output,options(output_memory,backing,mode),err));
    CHECK(pf::science(output,pf::expected(4,minus_first),scratch,err));}
  CHECK(!merge_memory.current()&&pf::science(output,pf::expected(4,minus_first),scratch,err));
}
} // namespace
int main(){
  CHECK(pf::mutations(pf::whole(1))==6&&pf::mutations(pf::whole(2))==6&&pf::mutations(pf::expected(0))==9&&
    pf::mutations(pf::fragment())==3&&pf::mutations(pf::fragment(true))==4&&pf::mutations(pf::expected(4))==13);
  uint64_t local[32]{},global[32]{};pf::masks(pf::fragment(),local);pf::masks(pf::expected(4),global);
  CHECK(local[1]==49&&global[13]==49&&global[14]==48); // symbolic a/e/f bits; actual local ranks are dense0/1/2.
  science(false,storage_backend::chain,genome_mode::shared,1);
  science(true,storage_backend::chain,genome_mode::shared,1);
  science(true,storage_backend::cdra,genome_mode::shared,4,true);
  science(true,storage_backend::chain,genome_mode::copied,4);
  if(!failures)puts("prepared fixed-boundary a/e/f rank holes preserve all contexts, occurrences, weights and source-free science");
  return failures?1:0;
}
