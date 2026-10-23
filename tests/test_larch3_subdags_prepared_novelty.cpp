#include "selected_dag_prepared_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ps=selected_dag_prepared_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"resident selected-DAG novelty science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool unchanged(const graph& g,const fitch_test::frozen& saved){bool same=saved.count==fitch_test::frozen::size(g);
  if(same)saved.transfer(g,nullptr,same);return same&&!memcmp(&g.metrics,&saved.metrics,sizeof g.metrics)&&!memcmp(&g.genome_storage.metrics(),&saved.genomes,sizeof saved.genomes);}
load_options native_options(memory_budget& m){return {.memory=&m,.max_nodes=64,.max_edges=128};}
// BASE: ABCD|E, ABC|D, AB|C, A|B. A has AAT A|C; B has
// ACA AC|B plus CAA A|C and GAA A|C. BASE novelty is therefore1/3.
void resident(const char* const* paths,storage_backend backing,unsigned workers,unsigned scenario,bool enabled){
  const bool selectors=scenario==2;const uint64_t unique=scenario==1?3:2;
  memory_budget main{64*ps::mib},scratch{32*ps::mib};error e{};auto o=larch3_test::options(backing,workers);
  o.aggregate_bytes=1024*ps::mib;o.merge_preparation_bytes=16*ps::mib;
  {
    larch3::workspace w{main,o};larch3::object_handle held[15]{};const char* labels[]{"base","A","B","copy","D"};
    constexpr unsigned source_path[]{0,1,2,1,3};for(unsigned i=0;i<5;++i)REQUIRE(w.load(labels[i],paths[source_path[i]],held[i],e));
    for(unsigned i=5;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,paths[0],held[i],e));}
    const auto base=held[0],a=selectors?held[4]:held[1],b=selectors?held[4]:held[2],third=scenario==1?held[3]:a;
    const larch3::resident_subdag_request requests[]{{a,selectors?1u:8u},{b,selectors?4u:6u},{third,selectors?1u:8u}};
    const auto* ga=w.graph_view(a,e);const auto* gb=w.graph_view(b,e);const auto* gc=w.graph_view(third,e);const auto* gbase=w.graph_view(base,e);REQUIRE(ga&&gb&&gc&&gbase);
    CHECK(ga->memory==&main&&gb->memory==&main&&gc->memory==&main&&gbase->memory==&main&&!equal(held[1],held[3]));
    fitch_test::frozen fa{*ga},fb{*gb},fc{*gc},fbase{*gbase};const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),held_limit=w.reserved_bytes();
    larch3::object_handle result{};larch3::resident_subdag_prepared_final_report r{};
    const larch3::subdag_novelty_options diagnostic{.enabled=true,.query_bytes=16*ps::mib};
    if(enabled)REQUIRE(w.merge_subdags_final_prepared("owned",base,requests,3,diagnostic,result,r,e));
    else REQUIRE(w.merge_subdags_final_prepared("owned",base,requests,3,result,r,e));
    const auto& c=r.common;const auto& f=r.subdags.common;const auto& d=r.novelty;
    CHECK(w.object_count()==16&&r.caller_report_bytes==sizeof(r)&&c.count==4&&c.added==4&&c.published==1&&c.workers_used==1&&
      c.snapshot_attempted&&c.snapshot_complete&&c.validated&&!c.cancelled&&c.output_nodes==(selectors?14u:15u)&&
      c.output_edges==(selectors?21u:23u)&&c.output_mutations==(selectors?22u:23u)&&c.output_alleles==c.output_mutations&&
      !c.merger.current_bytes&&c.output.current_bytes&&!r.controller.current_bytes&&r.unique_preparations==unique&&
      c.reserved_bytes==held_limit+o.merge_bytes+o.output_bytes+o.controller_bytes+unique*o.merge_preparation_bytes+(enabled?diagnostic.query_bytes:0)&&
      r.batch.started&&r.batch.submitted==unique&&r.batch.succeeded==unique&&!r.batch.failed&&!r.batch.cancelled&&
      r.batch.workers_used==(workers<unique?workers:unique)&&r.source_current_bytes>=current&&
      r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+unique*o.merge_preparation_bytes);
    CHECK(equal(c.inputs[0].source,base)&&c.inputs[0].added&&f.attempted&&f.complete&&f.count==3&&f.staged==3&&f.attached==3&&
      f.stage_attempted==3&&f.attach_attempted==3&&f.final_prefix_nodes==(selectors?14u:15u)&&
      f.work.local_nodes==(selectors?24u:12u)&&f.work.internal_edges==(selectors?27u:11u)&&f.work.context_attachments==(selectors?6u:3u));
    for(unsigned i=0;i<3;++i){const auto mapped=i==2&&unique==2?0u:i;const auto& in=c.inputs[i+1];const auto& s=r.subdags.stages[i];
      CHECK(r.input_to_preparation[i]==mapped&&equal(in.source,requests[i].donor)&&in.attempted&&in.added&&
        s.source_edge==requests[i].source_edge&&s.selected_nodes==(selectors?8u:i==1?6u:3u)&&
        s.selected_edges==(selectors?10u:i==1?8u:3u)&&!s.work.projection.edges&&!s.work.validation_ns);}
    if(enabled){CHECK(d.operation.enabled&&d.operation.query_bytes==diagnostic.query_bytes&&d.attempted&&d.captured&&d.complete&&!d.cancelled&&
        d.problem==errc::none&&d.partition_prefix&&d.attempted_queries==unique&&d.completed_queries==unique&&
        d.unique_novel_labels==(selectors?0u:unique==2?4u:5u)&&d.logical_novel_labels==(selectors?0u:5u)&&
        d.query.limit_bytes==diagnostic.query_bytes&&!d.query.current_bytes&&d.query.peak_bytes&&d.query.allocations);
      for(uint64_t i=0;i<unique;++i){const auto& q=d.queries[i];const uint64_t physical=selectors?4:i==1?3:1,novel=selectors?0:physical;
        CHECK(q.attempted&&q.complete&&q.problem==errc::none&&q.partition_prefix==d.partition_prefix&&
          q.source_nodes==(selectors||i==1?12u:11u)&&q.prepared_nodes==(selectors?8u:i==1?6u:3u)&&q.names==(selectors?4u:i==1?3u:2u)&&
          !q.unknown_names&&q.physical_inner_nodes==physical&&q.unique_inner_labels==physical&&!q.duplicate_inner_labels&&
          q.novel_labels==novel&&q.existing_labels==physical-novel&&!q.query_current_bytes&&q.query_peak_bytes<=d.query.peak_bytes&&
          q.payload_bytes>=q.rank_map_bytes&&q.transfer_roots&&q.lookup_roots);}}
    else{const larch3::resident_merge_budget empty{};CHECK(!d.operation.enabled&&!d.attempted&&!d.captured&&!d.complete&&!d.cancelled&&
        !d.partition_prefix&&!d.attempted_queries&&!d.completed_queries&&!d.unique_novel_labels&&!d.logical_novel_labels&&!d.total_ns&&
        !memcmp(&d.query,&empty,sizeof empty));}
    for(uint64_t i=enabled?unique:0;i<3;++i)CHECK(!d.queries[i].attempted&&!d.queries[i].complete&&!d.queries[i].total_ns);
    for(uint64_t i=0;i<unique;++i){const auto& p=r.preparations[i];CHECK(equal(p.request.donor,requests[i].donor)&&p.request.source_edge==requests[i].source_edge&&
        p.input_index==i+1&&p.status==merge_preparation_status::succeeded&&p.preparation.prepared&&
        p.preparation.kind==merge_preparation_kind::selected_dag&&p.preparation.scope==merge_preparation_scope::structural&&
        p.memory.limit_bytes==o.merge_preparation_bytes&&!p.memory.current_bytes&&p.memory.peak_bytes);}
    CHECK(c.merge.graphs_added==1&&c.merge.source_nodes==11&&c.merge.source_edges==12&&c.merge.add_calls==1&&c.merge.snapshot_calls==1&&
      c.merge.duplicate_nodes==(selectors?21u:8u)&&c.merge.duplicate_edges==(selectors?24u:3u)&&
      unchanged(*ga,fa)&&unchanged(*gb,fb)&&unchanged(*gc,fc)&&unchanged(*gbase,fbase)&&
      main.allocation_count()>allocations&&main.tracked_copy_bytes()>=copies);
    const auto expected=selectors?ps::sd::expected(-3.5f):ps::sf::expected();const auto* out=w.graph_view(result,e);REQUIRE(out);
    CHECK(ps::sd::science(*out,expected,scratch,e));for(auto h:held)REQUIRE(w.drop_graph(h,e));
    CHECK(w.object_count()==1&&ps::sd::science(*out,expected,scratch,e)&&d.logical_novel_labels==(enabled&&!selectors?5u:0u));
    larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(&result,1,validation,e));
    REQUIRE(w.drop_graph(result,e));CHECK(!w.object_count()&&!w.owned_bytes());w.clear();
  }
  CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-selected-novelty-XXXXXX";if(!mkdtemp(directory))return 1;
  char paths[4][512]{};const char* names[4]{};const ps::sd::model literals[]{ps::sd::base(),ps::sf::first(),ps::sf::second(),ps::sd::donor()};
  for(unsigned i=0;i<4;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*ps::mib},writer{8*ps::mib};graph g{};error e{};
    if(!ps::fc::emit(literals[i],g,native_options(memory),e)||!save_native(g,paths[i],writer,e))return 1;}
  resident(names,storage_backend::chain,1,0,false);resident(names,storage_backend::chain,1,0,true);
  resident(names,storage_backend::cdra,4,0,true);resident(names,storage_backend::cdra,4,1,true);resident(names,storage_backend::cdra,4,2,true);
  for(auto name:names)CHECK(!unlink(name));CHECK(!rmdir(directory));
  if(!failures)puts("resident prepared-DAG BASE-prefix U/N novelty, unchanged ordered payload and source-free ownership pass");return failures?1:0;}
