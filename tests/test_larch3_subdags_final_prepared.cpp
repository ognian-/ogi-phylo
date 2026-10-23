#include "selected_dag_prepared_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ps=selected_dag_prepared_test;
namespace {
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"resident prepared selected DAG science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool unchanged(const graph& g,const fitch_test::frozen& saved){bool same=saved.count==fitch_test::frozen::size(g);
  if(same)saved.transfer(g,nullptr,same);return same&&!memcmp(&g.metrics,&saved.metrics,sizeof g.metrics)&&
    !memcmp(&g.genome_storage.metrics(),&saved.genomes,sizeof saved.genomes);}
load_options native_options(memory_budget& m){return {.memory=&m,.max_nodes=64,.max_edges=128};}
void reference(){memory_budget source{32*ps::mib},state{64*ps::mib},output{32*ps::mib},scratch{32*ps::mib};graph out{};error e{};
  {merge_dag owner{};REQUIRE(owner.initialize(native_options(state),e));
    {graph base{},a{},b{};REQUIRE(ps::fc::emit(ps::sd::base(),base,native_options(source),e)&&ps::fc::emit(ps::sf::first(),a,native_options(source),e)&&
        ps::fc::emit(ps::sf::second(),b,native_options(source),e)&&owner.add(base,e));ps::identity ids{};REQUIRE(ids.capture(owner));
      const subdag_context_request requests[]{{&a,8},{&b,6},{&a,8}};subdag_context_final_report r{};
      REQUIRE(owner.add_subdags_final_contexts(requests,3,r,e));CHECK(ids.counts(owner,true,2,1)&&owner.metrics.duplicate_nodes==8&&owner.metrics.duplicate_edges==3);
    }CHECK(!source.current());REQUIRE(owner.snapshot(out,native_options(output),e));
  }CHECK(!state.current()&&ps::sd::science(out,ps::sf::expected(),scratch,e));
}
void resident(const char* const* paths,storage_backend storage,uint32_t workers,unsigned scenario){
  const bool boundary=scenario==2;const uint64_t unique=scenario==1?3:2;
  memory_budget main{64*ps::mib},scratch{32*ps::mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=1024*ps::mib;o.merge_preparation_bytes=16*ps::mib;
  {larch3::workspace w{main,o};larch3::object_handle held[15]{};const char* labels[]{"base","A","B","copy","D"};
    const unsigned source_path[]{0,1,2,1,3};for(unsigned i=0;i<5;++i)REQUIRE(w.load(labels[i],paths[source_path[i]],held[i],e));
    for(unsigned i=5;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,paths[0],held[i],e));}
    const auto base=held[0],a=boundary?held[4]:held[1],b=boundary?held[4]:held[2],third=scenario==1?held[3]:a;
    const larch3::resident_subdag_request requests[]{{a,boundary?1u:8u},{b,boundary?4u:6u},{third,boundary?1u:8u}};
    const auto* ga=w.graph_view(a,e);const auto* gb=w.graph_view(b,e);const auto* gc=w.graph_view(third,e);const auto* gbase=w.graph_view(base,e);REQUIRE(ga&&gb&&gc&&gbase);
    fitch_test::frozen fa{*ga},fb{*gb},fc{*gc},fbase{*gbase};const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),held_limit=w.reserved_bytes();
    CHECK(!equal(held[1],held[3]));larch3::object_handle result{};larch3::resident_subdag_prepared_final_report r{};
    REQUIRE(w.merge_subdags_final_prepared("owned",base,requests,3,result,r,e));const auto& c=r.common;const auto& f=r.subdags.common;
    CHECK(w.object_count()==16&&c.count==4&&c.added==4&&c.published==1&&c.workers_requested==workers&&c.workers_used==1&&
      c.snapshot_attempted&&c.snapshot_complete&&c.validated&&!c.cancelled&&c.output_nodes==(boundary?14u:15u)&&
      c.output_edges==(boundary?21u:23u)&&c.output_mutations==(boundary?22u:23u)&&c.output_alleles==c.output_mutations&&
      !c.merger.current_bytes&&c.output.current_bytes&&!r.controller.current_bytes&&r.unique_preparations==unique&&
      c.reserved_bytes==held_limit+o.merge_bytes+o.output_bytes+o.controller_bytes+unique*o.merge_preparation_bytes&&
      r.batch.started&&r.batch.submitted==unique&&r.batch.succeeded==unique&&!r.batch.failed&&!r.batch.cancelled&&
      r.batch.workers_used==(workers<unique?workers:unique)&&r.source_current_bytes>=current&&r.controller_current_bytes&&
      r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+unique*o.merge_preparation_bytes);
    CHECK(equal(c.inputs[0].source,base)&&c.inputs[0].attempted&&c.inputs[0].added&&f.attempted&&f.complete&&f.count==3&&
      f.stage_attempted==3&&f.staged==3&&f.attach_attempted==3&&f.attached==3&&f.final_prefix_nodes==(boundary?14u:15u)&&
      f.work.local_nodes==(boundary?24u:12u)&&f.work.internal_edges==(boundary?27u:11u)&&
      f.work.context_attachments==(boundary?6u:3u)&&f.work.context_node_scans==(boundary?39u:42u));
    for(unsigned i=0;i<3;++i){const uint64_t mapped=i==2&&unique==2?0:i;const auto& in=c.inputs[i+1];const auto& s=r.subdags.stages[i];
      const uint64_t n=boundary?8:i==1?6:3,edges=boundary?10:i==1?8:3,leaves=boundary?4:i==1?3:2;
      CHECK(r.input_to_preparation[i]==mapped&&equal(in.source,requests[i].donor)&&in.attempted&&in.added&&
        in.add_ns==f.inputs[i].stage_ns+f.inputs[i].attach_ns&&s.source_edge==requests[i].source_edge&&
        s.selected_nodes==n&&s.selected_edges==edges&&s.selected_leaves==leaves&&s.transfer_roots==n&&s.structural_nodes==n&&
        s.work.local_nodes==n&&s.work.internal_edges==edges-1&&!s.work.projection.edges&&!s.work.validation_ns&&
        s.rank_map_bytes==leaves*sizeof(uint64_t));}
    for(uint64_t i=0;i<unique;++i){const auto& p=r.preparations[i];const auto& selection=p.preparation.selection;
      CHECK(equal(p.request.donor,requests[i].donor)&&p.request.source_edge==requests[i].source_edge&&p.input_index==i+1&&
        p.status==merge_preparation_status::succeeded&&p.preparation.prepared&&p.preparation.kind==merge_preparation_kind::selected_dag&&
        p.preparation.scope==merge_preparation_scope::structural&&selection.source_validated&&selection.selection_complete&&
        selection.source_edge==requests[i].source_edge&&p.memory.limit_bytes==o.merge_preparation_bytes&&!p.memory.current_bytes&&p.memory.peak_bytes);}
    CHECK(c.merge.graphs_added==1&&c.merge.source_nodes==11&&c.merge.source_edges==12&&c.merge.add_calls==1&&c.merge.snapshot_calls==1&&
      c.merge.duplicate_nodes==(boundary?21u:8u)&&c.merge.duplicate_edges==(boundary?24u:3u)&&
      unchanged(*ga,fa)&&unchanged(*gb,fb)&&unchanged(*gc,fc)&&unchanged(*gbase,fbase)&&
      main.allocation_count()>allocations&&main.tracked_copy_bytes()>=copies);
    const auto expected=boundary?ps::sd::expected(-3.5f):ps::sf::expected();const auto* out=w.graph_view(result,e);REQUIRE(out);
    CHECK(ps::sd::science(*out,expected,scratch,e));for(auto h:held)REQUIRE(w.drop_graph(h,e));
    CHECK(w.object_count()==1&&ps::sd::science(*out,expected,scratch,e));larch3::resident_validation_report validation{};
    REQUIRE(w.validate_graphs(&result,1,validation,e));REQUIRE(w.drop_graph(result,e));CHECK(!w.object_count()&&!w.owned_bytes());w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){reference();char directory[]="/tmp/ogi-resident-selected-XXXXXX";if(!mkdtemp(directory))return 1;
  char paths[4][512]{};const char* names[4]{};const ps::sd::model literals[]{ps::sd::base(),ps::sf::first(),ps::sf::second(),ps::sd::donor()};
  for(unsigned i=0;i<4;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*ps::mib},writer{8*ps::mib};graph g{};error e{};
    if(!ps::fc::emit(literals[i],g,native_options(memory),e)||!save_native(g,paths[i],writer,e))return 1;}
  resident(names,storage_backend::chain,1,0);resident(names,storage_backend::cdra,4,0);resident(names,storage_backend::cdra,4,1);
  resident(names,storage_backend::chain,1,2);resident(names,storage_backend::cdra,4,2);
  for(auto name:names)CHECK(!unlink(name));CHECK(!rmdir(directory));
  if(!failures)puts("resident selected-DAG U/N/selector identity, raw-reference occurrences, full payload and owned P1P4 survivors pass");return failures?1:0;}
