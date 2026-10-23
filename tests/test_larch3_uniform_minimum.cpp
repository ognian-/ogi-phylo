#include "uniform_minimum_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/working_fitch.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ut=uniform_minimum_test;namespace mt=minimum_test;
namespace {
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"full minimum uniform science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20,ids[]{0,1,3,14};
constexpr auto full=minimum_sampling_policy::full_minimum_trees,local=minimum_sampling_policy::local_edges;
load_options options(memory_budget& m,storage_backend pool,genome_mode mode){return {.memory=&m,.storage=pool,.genomes=mode,.workers=1,.max_nodes=1024,.max_edges=4096};}
void preparation(const minimum_mutation_report& p,ut::variant kind,uint64_t nodes,uint64_t edges){const bool records=kind==ut::variant::records;
  CHECK(p.prepared&&p.policy==full&&p.minimum_trees==(records?2u:4u)&&p.minimum_mutations==(records?4u:0u)&&
    p.source_nodes==nodes&&p.source_edges==edges&&p.dp_nodes==nodes&&p.dp_edges==edges&&p.payload_bytes>=8*nodes&&
    p.count_payload_bytes>=8*nodes&&p.count_mark_nodes==(records?7u:nodes)&&p.count_nodes==p.count_mark_nodes&&
    p.count_mark_edges==(records?18u:2*edges)&&p.count_edges==p.count_mark_edges&&p.count_clades==(records?7u:12u)&&
    p.budget_current_bytes>=p.payload_bytes+p.count_payload_bytes);}
void work(const working_tree& w,const sampled_tree_view& view,const mt::tree& expected,memory_budget& query,ut::variant kind,error& e){
  REQUIRE(w.validate(e));CHECK(w.node_slots()==expected.node_count&&w.edge_slots()==expected.edge_count&&w.source()==view.source());
  const auto& source=*view.source();for(uint64_t n=0;n<expected.node_count;++n){const auto& a=w.node_at(n);CHECK(a.active&&a.source_node==expected.nodes[n]&&
    a.kind==source.nodes[expected.nodes[n]].kind&&a.child_count==view.outgoing_count(n)&&source.genome_storage.exact_equal(a.genome,source.nodes[expected.nodes[n]].genome));}
  for(uint64_t i=0;i<expected.edge_count;++i){const auto& a=w.edge_at(i);CHECK(a.active&&a.parent==view.edge_parent(i)&&a.child==view.edge_child(i)&&
    larch3_test::float_bits(a.weight)==larch3_test::float_bits(source.edges[expected.edges[i]].weight));}
  working_fitch_metrics score{};REQUIRE(score_working_tree(w,query,{2,8,1000000},score,e));CHECK(score.score==(kind==ut::variant::records?2u:0u)&&!query.current());}
void native(ut::variant kind,storage_backend backing,genome_mode genomes,uint32_t workers){
  memory_budget survivor_memory{32*mib},query{16*mib};graph survivor{};error e{};alignas(fitch_test::frozen) uint8_t bytes[sizeof(fitch_test::frozen)]{};fitch_test::frozen* kept{};
  {memory_budget source_memory{32*mib},controller{16*mib};graph source{};REQUIRE(ut::emit(kind,source,options(source_memory,backing,genomes),e));
    mt::worlds worlds{};REQUIRE(worlds.enumerate(source));CHECK(worlds.count==(kind==ut::variant::records?3u:4u)&&worlds.minimum()==(kind==ut::variant::records?4u:0u));
    fitch_test::frozen frozen{source};memory_budget surviving_memory{16*mib};working_tree surviving_work{};
    {minimum_mutation_plan plan{},old_plan{};minimum_mutation_report p{},old{};
      REQUIRE(plan.initialize(source,options(controller,backing,genomes),full,p,e)&&old_plan.initialize(source,options(controller,backing,genomes),old,e));
      preparation(p,kind,source.nodes.size(),source.edges.size());CHECK(plan.minimum_trees()==(kind==ut::variant::records?2u:4u)&&
        plan.sampling_policy()==full&&old_plan.sampling_policy()==local&&!old_plan.minimum_trees()&&!old.minimum_trees&&!old.count_payload_bytes&&!old.count_nodes&&!old.count_edges);
      tree_sampler sampler{},old_sampler{};REQUIRE(sampler.initialize(plan,e)&&old_sampler.initialize(old_plan,e));
      memory_budget memories[4]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};
      graph outputs[4]{};sampled_tree_view views[4]{};sampling_job jobs[4]{};
      for(unsigned i=0;i<4;++i){jobs[i].id=ids[i];jobs[i].output=&outputs[i];jobs[i].view=&views[i];jobs[i].mode=sampling_output_mode::view_materialized;jobs[i].options=options(memories[i],backing,genomes);}
      sampling_batch_options batch{.memory=&controller,.workers=workers,.aggregate_owned_bytes=1024*mib};sampling_executor_plan geometry{};
      REQUIRE(sampling_executor::requirements(4,batch,geometry,e));const auto reserved=source_memory.current()+controller.current()+64*mib+geometry.owned_bytes;batch.aggregate_owned_bytes=reserved;
      sampling_batch_metrics observed{};REQUIRE(sample_batch(sampler,1979,jobs,4,batch,observed,e));CHECK(observed.succeeded==4&&observed.workers_used==workers&&observed.aggregate_reserved_bytes==reserved);
      for(unsigned i=0;i<4;++i){mt::tree selected{},before{};REQUIRE(ut::oracle(source,worlds,kind,ids[i],true,selected)&&ut::oracle(source,worlds,kind,ids[i],false,before));
        CHECK(mt::exact(source,outputs[i],selected)&&mt::observations(jobs[i].sampling,selected)&&views[i].sampling_policy()==full&&
          views[i].node_count()==selected.node_count&&views[i].edge_count()==selected.edge_count);
        for(uint64_t n=0;n<selected.node_count;++n)CHECK(views[i].source_node_id(n)==selected.nodes[n]);
        for(uint64_t n=0;n<selected.edge_count;++n)CHECK(views[i].source_edge_id(n)==selected.edges[n]);
        REQUIRE(sampler.verify_view(views[i],options(query,backing,genomes),e));
        memory_budget old_memory{16*mib},work_memory{16*mib};graph old_output{};sampling_metrics sampled{};working_tree w{};
        REQUIRE(old_sampler.sample(1979,ids[i],old_output,options(old_memory,backing,genomes),sampled,e));
        CHECK(mt::exact(source,old_output,before)&&mt::observations(sampled,before)&&!old_sampler.verify_view(views[i],options(query,backing,genomes),e));
        REQUIRE(w.initialize(views[i],options(work_memory,backing,genomes),e));work(w,views[i],selected,query,kind,e);
        if(kind!=ut::variant::records){constexpr uint64_t forms[]{1,0,3,2},old_forms[]{1,0,3,0};CHECK(ut::form(selected)==forms[i]&&ut::form(before)==old_forms[i]);}
        else CHECK(selected.cost==4&&selected.draws==1&&selected.choice_groups==1);
        CHECK(frozen.unchanged(source));}
      REQUIRE(surviving_work.initialize(views[3],options(surviving_memory,backing,genomes),e));
      mt::tree expected{};sampling_metrics selected{};REQUIRE(ut::oracle(source,worlds,kind,14,true,expected)&&
        sampler.sample(1979,14,survivor,options(survivor_memory,backing,genomes),selected,e));CHECK(mt::exact(source,survivor,expected));
      kept=::new(bytes) fitch_test::frozen{survivor};
    } // Both plans, all views/private sample owners and executor have retired.
    working_fitch_metrics score{};REQUIRE(surviving_work.validate(e)&&score_working_tree(surviving_work,query,{2,8,1000000},score,e));
    CHECK(score.score==(kind==ut::variant::records?2u:0u)&&!controller.current()&&!query.current()&&frozen.unchanged(source));
  } // Source retires while the independently owned exact output survives.
  CHECK(kept&&kept->unchanged(survivor)&&validate_semantics(survivor,options(query,backing,genomes),e));if(kept)kept->~frozen();
}
bool read(const char* path,graph& g,memory_budget& memory,error& e){input_source input{};const load_options o{.memory=&memory};
  return input.open(path,{},memory,e)&&load_native(input.view(),o,g,e)&&finalize_graph(g,o,e);}
bool payload(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&!memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
void resident(const char* path,ut::variant kind,storage_backend backing,uint32_t workers){
  memory_budget main{64*mib},reference_memory{32*mib},query{16*mib};graph reference{};error e{};REQUIRE(read(path,reference,reference_memory,e));
  mt::worlds worlds{};REQUIRE(worlds.enumerate(reference));auto o=larch3_test::options(backing,workers);o.aggregate_bytes=1024*mib;
  {larch3::workspace w{main,o};larch3::object_handle source{},held[7]{},outputs[2][4]{};REQUIRE(w.load("source",path,source,e));
    for(unsigned i=0;i<7;++i){char name[16]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto* original=w.graph_view(source,e);REQUIRE(original&&original->memory==&main);fitch_test::frozen frozen{*original};
    for(unsigned mode=0;mode<2;++mode){larch3::resident_minimum_sample_report r{};const auto held_limits=w.reserved_bytes();
      if(!mode)REQUIRE(w.sample_min_trees("full",source,1979,12,4,full,outputs[mode],r,e));
      else REQUIRE(w.sample_min_trees("local",source,1979,12,4,outputs[mode],r,e));
      if(!mode)preparation(r.preparation,kind,reference.nodes.size(),reference.edges.size());
      else CHECK(r.preparation.policy==local&&!r.preparation.minimum_trees&&!r.preparation.count_payload_bytes&&!r.preparation.count_ns);
      CHECK(r.common.published==4&&r.common.batch.succeeded==4&&r.common.batch.workers_used==workers&&!r.common.controller.current_bytes&&
        r.common.reserved_bytes==held_limits+o.controller_bytes+4*o.output_bytes&&r.native_source_current_bytes==main.current()&&
        r.native_controller_current_bytes>=r.preparation.payload_bytes+r.preparation.count_payload_bytes);
      uint64_t output_current{};
      for(unsigned i=0;i<4;++i){mt::tree expected{};REQUIRE(ut::oracle(reference,worlds,kind,12+i,!mode,expected));const auto* g=w.graph_view(outputs[mode][i],e);REQUIRE(g);
        CHECK(g->memory!=&main&&mt::exact(reference,*g,expected)&&mt::observations(r.common.jobs[i].sampling,expected));output_current+=g->memory->current();}
      CHECK(r.common.batch.owned_live_bytes==r.native_source_current_bytes+r.native_controller_current_bytes+output_current&&payload(frozen,*original)&&
        main.allocation_count()>frozen.allocations&&main.tracked_copy_bytes()>=frozen.copies);
    }
    CHECK(w.object_count()==16);for(auto g:held)REQUIRE(w.drop_graph(g,e));REQUIRE(w.drop_graph(source,e));
    for(unsigned mode=0;mode<2;++mode)for(unsigned i=0;i<4;++i){mt::tree expected{};REQUIRE(ut::oracle(reference,worlds,kind,12+i,!mode,expected));
      const auto* g=w.graph_view(outputs[mode][i],e);REQUIRE(g);CHECK(mt::exact(reference,*g,expected)&&validate_semantics(*g,{.memory=&query},e));}
    w.clear();
  }CHECK(!main.current()&&!query.current());}
} // namespace
int main(){CHECK(ut::literals());char directory[]="/tmp/ogi-full-minimum-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  constexpr ut::variant variants[]{ut::variant::four,ut::variant::duplicate,ut::variant::records};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    if(!ut::emit(variants[i],source,{.memory=&memory},e)||!save_native(source,paths[i],writer,e))return 1;
    native(variants[i],storage_backend::chain,genome_mode::shared,1);native(variants[i],storage_backend::cdra,genome_mode::copied,4);
    resident(paths[i],variants[i],storage_backend::chain,1);resident(paths[i],variants[i],storage_backend::cdra,4);}
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("independent exact full-minimum probabilities/CDF/physical occurrences, owned-view-WORK and source-free native/resident P1P4 science pass");return failures?1:0;}
