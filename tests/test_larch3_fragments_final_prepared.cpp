#include "prepared_final_fragment_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling.hpp>
#include <unistd.h>
#include <stdio.h>
using namespace ogi_phylo;
namespace pf=prepared_final_test;
namespace {
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"prepared final science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m,storage_backend b=storage_backend::chain,genome_mode g=genome_mode::shared){return {.memory=&m,.storage=b,.genomes=g,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};}
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
struct charge{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
void history(const merge_metrics& m){CHECK(m.graphs_added==1&&m.source_nodes==8&&m.source_edges==7&&m.add_calls==1&&m.add_successes==1&&!m.add_failures&&
  m.duplicate_nodes==8&&m.duplicate_edges==3&&!m.fragment_calls&&!m.fragment_successes&&!m.fragment_failures&&!m.fragment_local_nodes&&!m.fragment_internal_edges);}
void common(const fragment_context_batch_report& r,bool prepared){CHECK(r.attempted&&r.complete&&r.count==3&&r.stage_attempted==3&&r.staged==3&&
  r.attach_attempted==3&&r.attached==3&&r.final_prefix_nodes==11&&r.problem==errc::none&&r.work.local_nodes==11&&r.work.internal_edges==8&&
  r.work.context_attachments==3&&r.work.context_node_scans==30&&r.work.projection.edges==(prepared?0u:11u)&&
  r.work.projection.mutation_records==(prepared?0u:18u)&&final_context_test::timing(r));
  for(const auto& row:r.inputs)CHECK(row.stage_attempted&&row.staged&&row.attach_attempted&&row.attached&&row.problem==errc::none);}
void stages(const prepared_fragment_context_batch_report& r){common(r.common,true);for(unsigned i=0;i<3;++i){const auto& s=r.stages[i];const bool provider=i==1;
  CHECK(s.source_nodes==(provider?6u:4u)&&s.source_edges==(provider?5u:3u)&&s.boundary_entries==(provider?1u:2u)&&
    s.rank_map_bytes==(provider?3u:2u)*sizeof(uint64_t)&&s.transfer_roots==(provider?5u:3u)&&s.structural_nodes==(provider?5u:3u)&&
    s.structural_partition_entries==(provider?4u:2u)&&s.work.local_nodes==(provider?5u:3u)&&s.work.internal_edges==(provider?4u:2u)&&
    !s.work.validation_ns&&!s.work.context_attachments&&!s.work.context_node_scans&&!s.work.projection.edges&&
    s.leaf_transfer_branches<=s.leaf_transfer_source_branches&&s.leaf_transfer_union_calls>0);}}
struct identities{
  uint64_t ids[11]{};
  bool seed(const merge_dag& m){if(m.node_count()!=8||m.edge_count()!=7)return false;ids[0]=0;const auto b=pf::base();
    for(uint64_t a=0;a<b.edges;++a){const auto& arc=b.arcs[a];uint64_t found=pf::none;
      for(uint64_t e=0;e<m.edge_count();++e)if(m.edge_at(e).parent==ids[arc.parent]&&pf::bits(m.edge_at(e).weight)==pf::bits(arc.weight)){
        if(found!=pf::none)return false;found=m.edge_at(e).child;}
      if(found==pf::none)return false;ids[arc.child]=found;}return true;}
  bool final(const merge_dag& m,bool minus){if(m.node_count()!=11||m.edge_count()!=15)return false;
    ids[8]=ids[9]=ids[10]=pf::none;for(uint64_t e=0;e<m.edge_count();++e){const auto& a=m.edge_at(e);
      if(a.parent==ids[1]&&a.child!=ids[2]&&a.child!=ids[7]){if(ids[8]!=pf::none)return false;ids[8]=a.child;}}
    if(ids[8]==pf::none)return false;for(uint64_t e=0;e<m.edge_count();++e){const auto& a=m.edge_at(e);if(a.parent!=ids[8])continue;
      if(pf::bits(a.weight)==pf::bits(17.0f))ids[9]=a.child;else if(pf::bits(a.weight)==pf::bits(minus?-0.0f:0.0f))ids[10]=a.child;}
    uint64_t map[11]{};bool used[11]{},seen[15]{};const auto expected=pf::expected(minus);
    for(unsigned role=0;role<11;++role){const auto n=ids[role];if(n>=11||used[n]||m.node_at(n).source_count!=pf::node_occurrence(role)||
        m.node_at(n).kind!=(role==0?node_kind::ua:expected.name[role]?node_kind::leaf:node_kind::inner))return false;map[n]=role;used[n]=true;}
    for(uint64_t e=0;e<15;++e){const auto& a=m.edge_at(e);uint64_t role{};while(role<15&&(seen[role]||expected.arcs[role].parent!=map[a.parent]||
      expected.arcs[role].child!=map[a.child]))++role;if(role==15||a.source_count!=pf::edge_occurrence(role)||pf::bits(a.weight)!=pf::bits(expected.arcs[role].weight))return false;seen[role]=true;}return true;
  }
};
struct slot{memory_budget memory{16*pf::mib};merge_preparation artifact{};merge_preparation_report report{};};
void native(unsigned mode,storage_backend backing,genome_mode genomes,uint32_t workers,bool minus=false){
  memory_budget source_memory{32*pf::mib},state{32*pf::mib},out_memory{32*pf::mib},scratch{16*pf::mib},controller{8*pf::mib};graph output{};error e{};
  {merge_dag owner{};REQUIRE(owner.initialize(options(state,backing,genomes),e));identities identity{};
    {graph base{},sources[3]{};REQUIRE(pf::emit(pf::base(),base,options(source_memory,backing,genomes),e)&&owner.add(base,e)&&identity.seed(owner));
      REQUIRE(pf::emit(pf::needed(),sources[0],options(source_memory,backing,genomes),e)&&pf::emit(pf::provider(),sources[1],options(source_memory,backing,genomes),e)&&
        pf::emit(pf::needed(true),sources[2],options(source_memory,backing,genomes),e));
      fitch_test::frozen a{sources[0]},b{sources[1]},c{sources[2]};const unsigned order[]{minus?2u:0u,1,0};const uint64_t unique=minus?3:2;
      if(mode==0){CHECK(!owner.add_fragment_contexts(sources[order[0]],e)&&!owner.usable()&&owner.metrics.fragment_calls==1&&
          owner.metrics.fragment_failures==1&&a.unchanged(sources[0])&&b.unchanged(sources[1])&&c.unchanged(sources[2]));return;}
      if(mode==1){const graph* inputs[]{&sources[order[0]],&sources[1],&sources[order[2]]};fragment_context_batch_report report{};
        REQUIRE(owner.add_fragments_final_contexts(inputs,3,report,e));common(report,false);}
      else{slot prepared[3]{};const auto source_charge=observe(source_memory);
        if(workers==1){for(uint64_t i=0;i<unique;++i){const auto at=minus?order[i]:unsigned(i);REQUIRE(prepared[at].artifact.initialize_fragment(sources[at],
            options(prepared[at].memory,backing,genomes),prepared[at].report,e));}}
        else{sampling_executor executor{};merge_preparation_job jobs[3]{};merge_preparation_batch_metrics batch{};
          REQUIRE(executor.initialize(size_t(unique),{.memory=&controller,.workers=workers,.aggregate_owned_bytes=128*pf::mib},e));const auto control=controller.current();
          for(uint64_t i=0;i<unique;++i){const auto at=minus?order[i]:unsigned(i);jobs[i]={.id=90+i,.source=&sources[at],.output=&prepared[at].artifact,
            .options=options(prepared[at].memory,backing,genomes),.scope=merge_preparation_scope::structural,.kind=merge_preparation_kind::anchored_tree};}
          REQUIRE(executor.run_merge_preparation(jobs,size_t(unique),batch,e));CHECK(batch.succeeded==unique&&batch.workers_used==unique&&
            batch.aggregate_reserved_bytes==source_charge.current+control+unique*16*pf::mib);
          for(uint64_t i=0;i<unique;++i)prepared[minus?order[i]:unsigned(i)].report=jobs[i].report;}
        CHECK(owner.node_count()==8&&owner.edge_count()==7&&owner.metrics.graphs_added==1&&same(source_charge,observe(source_memory)));
        charge private_charge[3]{};for(unsigned i=0;i<3;++i)private_charge[i]=observe(prepared[i].memory);
        const merge_preparation* inputs[]{&prepared[order[0]].artifact,&prepared[1].artifact,&prepared[order[2]].artifact};prepared_fragment_context_batch_report report{};
        REQUIRE(owner.add_fragments_prepared_final_contexts(inputs,3,report,e));stages(report);
        for(unsigned i=0;i<3;++i)CHECK(same(private_charge[i],observe(prepared[i].memory)));}
      history(owner.metrics);CHECK(identity.final(owner,minus)&&a.unchanged(sources[0])&&b.unchanged(sources[1])&&c.unchanged(sources[2]));
    } // ALL source/boundary/preparation owners retire before publication.
    CHECK(!source_memory.current()&&!controller.current()&&identity.final(owner,minus));REQUIRE(owner.snapshot(output,options(out_memory,backing,genomes),e));CHECK(pf::science(output,minus,scratch,e));
  }CHECK(!state.current()&&pf::science(output,minus,scratch,e));
}
struct donor{larch3::object_handle source{},tree{},fragment{};};
uint64_t genotype(const graph& g,uint8_t a,uint8_t b,uint8_t c){for(uint64_t n=1;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::inner&&
  fitch_test::base(g,n,1)==a&&fitch_test::base(g,n,2)==b&&fitch_test::base(g,n,3)==c)return n;return pf::none;}
bool extracted(larch3::workspace& w,const char* path,unsigned index,bool provider,donor& d,error& e){char name[32]{};
  snprintf(name,sizeof name,"source%u",index);if(!w.load(name,path,d.source,e))return false;
  snprintf(name,sizeof name,"tree%u",index);if(!w.sample(name,d.source,1979,12,d.tree,e))return false;
  const auto* tree=w.graph_view(d.tree,e);if(!tree)return false;const auto root=provider?genotype(*tree,3,1,0):genotype(*tree,0,0,3);
  larch3::resident_extraction_report report{};snprintf(name,sizeof name,"fragment%u",index);
  return root!=pf::none&&w.extract_clade(name,d.tree,root,d.fragment,report,e);
}
bool payload_unchanged(const graph& g,const fitch_test::frozen& f){bool same=f.count==fitch_test::frozen::size(g);if(same)f.transfer(g,nullptr,same);
  return same&&!memcmp(&f.metrics,&g.metrics,sizeof g.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
void resident(const char* const* paths,storage_backend backing,uint32_t workers,bool minus){
  memory_budget main{64*pf::mib},scratch{16*pf::mib};error e{};auto o=larch3_test::options(backing,workers);o.merge_preparation_bytes=16*pf::mib;o.aggregate_bytes=1024*pf::mib;
  {larch3::workspace w{main,o};larch3::object_handle held[16]{},base{};size_t count{};donor input[3]{};
    REQUIRE(w.load("base",paths[0],base,e));held[count++]=base;
    for(unsigned i=0;i<3;++i){REQUIRE(extracted(w,paths[i+1],i,i==1,input[i],e));held[count++]=input[i].source;held[count++]=input[i].tree;held[count++]=input[i].fragment;}
    while(count<15){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(count));REQUIRE(w.load(name,paths[0],held[count],e));++count;}
    REQUIRE(w.object_count()==15);const unsigned order[]{minus?2u:0u,1,0};const uint64_t unique=minus?3:2;
    const larch3::object_handle requested[]{input[order[0]].fragment,input[1].fragment,input[order[2]].fragment};
    fitch_test::frozen base_before{*w.graph_view(base,e)},a{*w.graph_view(input[0].fragment,e)},b{*w.graph_view(input[1].fragment,e)},c{*w.graph_view(input[2].fragment,e)};
    // Existing ordered mode REALLY cannot rescue the first missing AC context.
    if(workers==1&&!minus){larch3::object_handle result{99,777,nullptr};const auto sentinel=result;larch3::resident_merge_report failed{};
      CHECK(!w.merge_fragments("ordered",base,requested,3,result,failed,e)&&equal(result,sentinel)&&!failed.published&&failed.added==1&&w.object_count()==15);
      larch3::resident_fragment_final_report raw{};REQUIRE(w.merge_fragments_final("raw_final",base,requested,3,result,raw,e));common(raw.fragments,false);
      history(raw.common.merge);CHECK(pf::science(*w.graph_view(result,e),false,scratch,e));REQUIRE(w.drop_graph(result,e));}
    const auto held_limits=w.reserved_bytes();uint64_t donor_current{};for(uint64_t i=0;i<unique;++i){const auto at=minus?order[i]:unsigned(i);donor_current+=w.graph_view(input[at].fragment,e)->memory->current();}
    larch3::object_handle output{};larch3::resident_fragment_prepared_final_report report{};
    REQUIRE(w.merge_fragments_final_prepared("prepared_final",base,requested,3,output,report,e));const auto& r=report.common;stages(report.fragments);history(r.merge);
    CHECK(w.object_count()==16&&r.count==4&&r.added==4&&r.published==1&&r.workers_requested==workers&&r.workers_used==1&&
      r.snapshot_attempted&&r.snapshot_complete&&r.validated&&!r.cancelled&&r.output_nodes==11&&r.output_edges==15&&r.output_mutations==16&&r.output_alleles==16&&
      !r.merger.current_bytes&&r.output.current_bytes&&!report.controller.current_bytes&&report.unique_sources==unique&&
      r.reserved_bytes==held_limits+o.merge_bytes+o.output_bytes+o.controller_bytes+unique*o.merge_preparation_bytes&&
      report.batch.started&&report.batch.submitted==unique&&report.batch.succeeded==unique&&!report.batch.failed&&!report.batch.cancelled&&
      report.batch.workers_used==(workers<unique?workers:unique)&&report.source_current_bytes==donor_current&&
      report.batch.aggregate_reserved_bytes==donor_current+report.controller_current_bytes+unique*o.merge_preparation_bytes);
    CHECK(equal(r.inputs[0].source,base)&&r.inputs[0].attempted&&r.inputs[0].added);
    for(unsigned i=0;i<3;++i){CHECK(equal(r.inputs[i+1].source,requested[i])&&r.inputs[i+1].attempted&&r.inputs[i+1].added&&
      report.input_to_preparation[i]==(minus?i:i==2?0:i)&&r.inputs[i+1].add_ns==report.fragments.common.inputs[i].stage_ns+report.fragments.common.inputs[i].attach_ns);}
    for(uint64_t i=0;i<unique;++i){const auto& p=report.preparations[i];const auto at=minus?order[i]:unsigned(i);
      CHECK(equal(p.source,input[at].fragment)&&p.input_index==i+1&&p.status==merge_preparation_status::succeeded&&p.preparation.prepared&&
        p.preparation.kind==merge_preparation_kind::anchored_tree&&p.preparation.scope==merge_preparation_scope::structural&&
        p.preparation.source_nodes==(at==1?6u:4u)&&p.preparation.source_edges==(at==1?5u:3u)&&p.preparation.boundary_entries==(at==1?1u:2u)&&
        p.memory.limit_bytes==o.merge_preparation_bytes&&!p.memory.current_bytes&&p.memory.peak_bytes);}
    CHECK(payload_unchanged(*w.graph_view(base,e),base_before)&&a.unchanged(*w.graph_view(input[0].fragment,e))&&
      b.unchanged(*w.graph_view(input[1].fragment,e))&&c.unchanged(*w.graph_view(input[2].fragment,e))&&pf::science(*w.graph_view(output,e),minus,scratch,e));
    for(size_t i=0;i<count;++i)REQUIRE(w.drop_graph(held[i],e));CHECK(w.object_count()==1&&pf::science(*w.graph_view(output,e),minus,scratch,e));
    larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(&output,1,validation,e));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){
  CHECK(pf::mutations(pf::base())==3&&pf::mutations(pf::needed())==5&&pf::mutations(pf::provider())==8&&pf::mutations(pf::expected())==16&&
    !pf::child_clade(pf::base(),5)&&pf::child_clade(pf::provider(),5));
  native(0,storage_backend::chain,genome_mode::shared,1);native(1,storage_backend::chain,genome_mode::shared,1);
  native(2,storage_backend::chain,genome_mode::shared,1);native(2,storage_backend::cdra,genome_mode::shared,4,true);
  native(2,storage_backend::chain,genome_mode::copied,4);
  char paths[4][64]{};const char* names[4]{};const pf::model models[]{pf::base(),pf::needed_tree(),pf::provider_tree(),pf::needed_tree(true)};
  for(unsigned i=0;i<4;++i){snprintf(paths[i],sizeof paths[i],"/tmp/ogi-prepared-final-%u-XXXXXX",i);const auto fd=mkstemp(paths[i]);
    if(fd<0){perror("mkstemp");return 1;}close(fd);unlink(paths[i]);names[i]=paths[i];memory_budget memory{16*pf::mib};graph source{};error e{};
    if(!pf::emit(models[i],source,options(memory),e)||!save_native(source,paths[i],memory,e)){fprintf(stderr,"prepared final fixture: %s\n",e.message);return 1;}}
  resident(names,storage_backend::chain,1,false);resident(names,storage_backend::cdra,4,true);
  for(auto path:names)CHECK(!unlink(path));if(!failures)puts("literal missing-AC rescue, prepared U/N stages, all occurrences and source-free outputs pass");
  return failures?1:0;
}
