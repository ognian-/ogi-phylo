#include "diverse_sampling_fixture.hpp"
#include "fitch_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/diverse_sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace dt=diverse_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"diverse pool science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool payload(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);return same;}
void oracle_literals(){uint64_t calls{};for(uint64_t i=0;i<dt::pool_size;++i)CHECK(dt::draw(dt::start+i,calls)==dt::physical_draws[i]);CHECK(calls==12&&dt::first_ids[0]==20&&dt::first_families[0]==5);
  for(unsigned a=0;a<5;++a)for(unsigned b=0;b<5;++b)CHECK(dt::rf(a,b)==dt::distances[a][b]);dt::selection all{},filtered{};REQUIRE(dt::choose(dt::fixture(),6,0,all)&&dt::choose(dt::fixture(3),2,2,filtered));
  constexpr unsigned chosen[]{4,1,3,2,0};for(unsigned i=0;i<5;++i)CHECK(all.types[i]==chosen[i]);CHECK(all.count==5&&all.retained==5&&!all.cutoff&&all.minimum[2]==4&&all.sum[2]==8);
  CHECK(dt::rf(2,4)+dt::rf(2,1)==8&&dt::rf(2,1)==2&&dt::first_ids[2]<dt::first_ids[3]); // A max-SUM shortcut picks the wrong third tree.
  CHECK(filtered.count==2&&filtered.retained==4&&filtered.cutoff==1&&filtered.types[0]==3&&filtered.types[1]==1&&!filtered.included[4]);
  for(unsigned t=0;t<5;++t){dt::tree expected{};REQUIRE(dt::assigned(dt::fixture(3),dt::first_families[t],expected));CHECK(expected.score==(t==4?2u:1u));}}
void observations(const diverse_sampling_report& report,const dt::selection& expected,uint64_t requested,uint64_t keep){CHECK(report.attempted&&report.completed&&!report.cancelled&&report.requested_trees==requested&&report.effective_keep==(keep?keep:(2*requested>20?2*requested:20))&&report.pool_size==12&&report.sampled==12&&report.unique_topologies==5&&report.duplicates==7&&report.retained==expected.retained&&report.selected==expected.count&&report.completed_outputs==expected.count&&report.shortfall==requested-expected.count&&report.cutoff_score==expected.cutoff);
  CHECK(report.fitch_evaluations==5&&report.fitch_completed==5&&report.regenerations==expected.count&&report.preparation.prepared&&report.preparation.objective==mutation_record_objective::minimum&&report.preparation.minimum_mutations==9&&report.preparation.policy==minimum_sampling_policy::local_edges&&report.preparation.count_scope==tree_count_scope::none);
  CHECK(!report.controller.current_bytes&&!report.working.current_bytes&&!report.score.current_bytes&&report.controller.peak_bytes&&report.working.peak_bytes&&report.score.peak_bytes);}
template<class Job>void selected(const Job& job,const dt::model& model,const dt::selection& expected,unsigned i){const auto type=expected.types[i];dt::tree assigned{};REQUIRE(dt::assigned(model,dt::first_families[type],assigned));CHECK(job.complete&&job.logical_id==dt::first_ids[type]&&job.pool_index==dt::first_ids[type]-dt::start&&job.fitch_score==assigned.score&&job.total_rf==expected.total[i]&&job.minimum_rf_to_selected==expected.minimum[i]&&job.sum_rf_to_selected==expected.sum[i]);
  CHECK(job.sampling.selected_nodes==10&&job.sampling.selected_edges==9&&job.sampling.selected_mutations==9&&job.sampling.rng_draws==1&&job.reassignment.score==assigned.score&&job.validation.score==assigned.score&&job.reassignment.ua_score==assigned.ua&&job.validation.ua_score==assigned.ua);}
void native(unsigned leaf_mask,uint64_t requested,uint64_t keep){memory_budget source_memory{32*mib},control{32*mib},scratch{16*mib};memory_budget output_memory[6]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};error e{};const auto literal=dt::fixture(leaf_mask);dt::selection expected{};REQUIRE(dt::choose(literal,requested,keep,expected));
  {graph outputs[6]{};diverse_sampling_job jobs[6]{};
    {graph source{};REQUIRE(dt::emit(literal,source,dt::options(source_memory),e));CHECK(source.nodes.size()==30&&source.edges.size()==54&&source.mutations.size()==54);fitch_test::frozen frozen{source};
      for(unsigned i=0;i<requested;++i){jobs[i].output=&outputs[i];jobs[i].options=dt::options(output_memory[i],storage_backend::chain,&source);}
      diverse_sampling_options options{};options.memory=&control;options.graphs=dt::options(control,storage_backend::chain,&source);options.seed=dt::seed;options.start=dt::start;options.pool_size=dt::pool_size;options.requested_trees=requested;options.keep_target=keep;options.working_bytes=8*mib;options.score_bytes=8*mib;options.aggregate_owned_bytes=1024*mib;options.algorithm={2,8,1000000};diverse_sampling_report report{};
      REQUIRE(extract_diverse_trees(source,options,jobs,6,report,e));observations(report,expected,requested,keep);CHECK(frozen.unchanged(source)&&!control.current());for(unsigned i=0;i<expected.count;++i){selected(jobs[i],literal,expected,i);CHECK(dt::content(outputs[i],literal,dt::first_families[expected.types[i]]));}
      for(unsigned i=unsigned(expected.count);i<requested;++i)CHECK(!jobs[i].complete&&!outputs[i].memory&&!output_memory[i].current());
    }CHECK(!source_memory.current()&&!control.current());
    for(unsigned i=0;i<expected.count;++i){const auto family=dt::first_families[expected.types[i]];CHECK(dt::content(outputs[i],literal,family));REQUIRE(validate_semantics(outputs[i],dt::options(scratch,storage_backend::chain,&outputs[i]),e)&&validate_semantics_dense(outputs[i],dt::options(scratch,storage_backend::chain,&outputs[i]),e));}
  }for(auto& budget:output_memory)CHECK(!budget.current());CHECK(!scratch.current());}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool submit(larch3::command_frontend& front,larch3::workspace& w,const char* command,unsigned workers,error& e){larch3::dispatch_result result{};if(!front.begin(text(command),e)||front.refine(workers,e)!=larch3::parse_status::ready||!front.dispatch(w,nullptr,result,e)){fprintf(stderr,"diverse command %s: %s\n",command,e.message);return false;}return result.committed_commands==1;}
void resident(const char* path,unsigned leaf_mask,uint64_t requested,uint64_t keep,bool authored){memory_budget main{64*mib},parse{16*mib};error e{};const auto literal=dt::fixture(leaf_mask);dt::selection expected{};REQUIRE(dt::choose(literal,requested,keep,expected));const unsigned workers=authored?4:1;
  {auto o=larch3_test::options(authored?storage_backend::cdra:storage_backend::chain,workers);o.aggregate_bytes=1024*mib;larch3::workspace w{main,o};larch3::command_frontend front{parse};larch3::object_handle source{},outputs[4]{};REQUIRE(w.load("source",path,source,e));const auto* input=w.graph_view(source,e);REQUIRE(input);fitch_test::frozen frozen{*input};const auto* stable=&input->nodes[input->root];
    if(authored){char command[160]{};snprintf(command,sizeof command,"sample_diverse_many(picks,source,1979,19,12,%llu,%llu);",static_cast<unsigned long long>(requested),static_cast<unsigned long long>(keep));REQUIRE(submit(front,w,command,workers,e));for(unsigned i=0;i<expected.count;++i){char name[32]{};snprintf(name,sizeof name,"picks_%u",i);REQUIRE(w.lookup(name,outputs[i],e));}}
    else{larch3::resident_diverse_sample_report report{};REQUIRE(w.sample_diverse_trees("picks",source,dt::seed,dt::start,dt::pool_size,size_t(requested),keep,outputs,report,e));CHECK(report.attempted&&report.completed&&!report.cancelled&&report.published==expected.count&&report.count==requested);observations(report.extraction,expected,requested,keep);for(unsigned i=0;i<expected.count;++i){selected(report.jobs[i],literal,expected,i);CHECK(report.jobs[i].output.current_bytes);}}
    CHECK(payload(frozen,*input)&&&input->nodes[input->root]==stable);const graph* graphs[4]{};for(unsigned i=0;i<expected.count;++i){graphs[i]=w.graph_view(outputs[i],e);REQUIRE(graphs[i]);CHECK(dt::content(*graphs[i],literal,dt::first_families[expected.types[i]]));}REQUIRE(w.drop_graph(source,e));
    for(unsigned i=0;i<expected.count;++i)CHECK(dt::content(*graphs[i],literal,dt::first_families[expected.types[i]]));
    // Actual existing consumer admission: diverse outputs are assigned TREEs.
    larch3::object_handle checked{};if(authored){REQUIRE(submit(front,w,"fitch(checked,picks_0);",workers,e)&&w.lookup("checked_0",checked,e));}else{larch3::resident_fitch_request request{outputs[0],"checked_0"};larch3::object_handle out[4]{};larch3::resident_fitch_report report{};REQUIRE(w.fitch_trees(&request,1,out,report,e));checked=out[0];}
    const auto* verified=w.graph_view(checked,e);REQUIRE(verified);CHECK(dt::content(*verified,literal,dt::first_families[expected.types[0]]));for(unsigned i=0;i<expected.count;++i)REQUIRE(w.drop_graph(outputs[i],e));CHECK(dt::content(*verified,literal,dt::first_families[expected.types[0]]));REQUIRE(w.drop_graph(checked,e));CHECK(!w.object_count());
  }CHECK(!main.current()&&!parse.current());}
}
int main(){char directory[]="/tmp/ogi-diverse-science-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};for(unsigned i=0;i<2;++i)snprintf(paths[i],sizeof paths[i],"%s/source-%u.pb",directory,i);
  {memory_budget memory{64*mib},writer{8*mib};graph plain{},cut{};error e{};if(!dt::emit(dt::fixture(),plain,dt::options(memory),e)||!dt::emit(dt::fixture(3),cut,dt::options(memory),e)||!save_native(plain,paths[0],writer,e)||!save_native(cut,paths[1],writer,e))return 1;}
  oracle_literals();native(0,6,0);native(3,2,2);resident(paths[0],0,3,0,false);resident(paths[1],3,2,2,true);CHECK(!unlink(paths[0])&&!unlink(paths[1])&&!rmdir(directory));if(!failures)puts("diverse exact local pool, topology dedup, fresh Fitch cutoff ties, true max-min selection and caller-owned output lifetimes pass");return failures?1:0;}
