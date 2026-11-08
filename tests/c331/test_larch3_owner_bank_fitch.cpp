// C331 independent complete-consumer original. Authored from public contracts
// and completed C330 fixtures; no current producer body or layout was read.
#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ac=all_collect_test;
namespace rf=weighted_refresh_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"C331 Fitch owner-bank original at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)

struct inventory {larch3::object_handle graphs[16]{};};
bool open(larch3::workspace& w,const char* path,inventory& held,
          larch3::merger_handle& merger,error& e){
  larch3::object_handle input{};larch3::resident_merger_begin_report begun{};
  if(!w.load("seed",path,input,e)||!w.begin_merger("builder",input,merger,begun,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"retained%u",i);
    if(!w.load(name,path,held.graphs[i],e))return false;}
  return true;
}
bool unchanged(const fitch_test::frozen& saved,const graph& g){
  bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&
    !memcmp(&saved.metrics,&g.metrics,sizeof saved.metrics)&&
    !memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof saved.genomes);
}
larch3::workspace_options options(storage_backend storage,uint32_t workers,
                                  uint64_t generate,uint64_t verify){
  auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  o.genome_access=fitch_genome_access::stream_bulk;
  o.emission=fitch_emission::transition_journal;
  o.fitch_generate_lanes=generate;o.fitch_verify_lanes=verify;return o;
}
larch3::automatic_round_options rounds(){
  larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=p.patience=1;
  p.source_bytes=p.initial_tree_bytes=32*mib;
  p.selection={.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
  p.radii.scoring.query_bytes=0;p.radii.scoring.scan_lanes=1;
  p.radii.max_stages=3;p.radii.refresh_whole=true;
  p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;return p;
}
void drained(const larch3::resident_merger_auto_rounds_report& r){
  const auto& best=r.last.last;const auto& common=best.common;
  CHECK(!r.initial_source.current_bytes&&!r.last.refresh_source.current_bytes&&
        !common.controller.current_bytes&&!best.parallel.working.current_bytes&&
        !best.parallel.scoring.current_bytes&&!best.generation.scoring.current_bytes&&
        !best.verification.scoring.current_bytes&&!best.evaluation_waves.working.current_bytes&&
        !best.evaluation_waves.assigned.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.initial_trees[i].current_bytes&&
        !common.extracted[i].current_bytes&&!common.working[i].current_bytes&&
        !common.assigned[i].current_bytes&&!best.query[i].current_bytes);
}
void shared_history(const larch3::resident_merger_auto_best_report& r,
                    const larch3::workspace_options& o,uint64_t count){
  const auto& g=r.generation;const auto& v=r.verification;
  const auto shared=o.fitch_generate_lanes>o.fitch_verify_lanes?o.fitch_generate_lanes:o.fitch_verify_lanes;
  if(o.fitch_generate_lanes>1){
    CHECK(g.lanes==o.fitch_generate_lanes&&g.shared_lanes==shared&&
      g.lane_reserved_bytes==shared*o.score_bytes&&g.attempted==3*count&&g.completed==g.attempted&&
      g.last_row==count-1&&g.last_generation==2&&g.last.started&&g.last.prepared&&
      g.last.lanes_completed&&g.last.completed&&!g.last.cancelled&&!g.last.failed&&
      g.last.submitted&&g.last.submitted==g.last.succeeded&&
      g.scoring.owners==shared&&g.scoring.limit_bytes==shared*o.score_bytes&&
      !g.scoring.current_bytes&&g.scoring.allocations&&g.scoring.peak_upper_bound_bytes);
    CHECK(!v.scoring.owners&&!v.scoring.limit_bytes&&!v.scoring.allocations&&!v.scoring.current_bytes);
    CHECK(g.last.generation.score==2&&!g.last.generation.ua_score&&
      g.last.generation.nodes==10&&g.last.generation.edges==9&&
      g.last.generation.active_sites==2&&g.last.generation.journal.entries==2);
  }else CHECK(!g.lanes&&!g.shared_lanes&&!g.attempted&&!g.completed&&!g.scoring.owners&&!g.last.started);
  if(o.fitch_verify_lanes>1){
    CHECK(v.lanes==o.fitch_verify_lanes&&v.lane_reserved_bytes==o.fitch_verify_lanes*o.score_bytes&&
      v.attempted==3*count&&v.completed==v.attempted&&v.last_row==count-1&&v.last_generation==2&&
      v.last.started&&v.last.prepared&&v.last.completed&&!v.last.failed&&!v.last.cancelled&&
      v.last.submitted&&v.last.submitted==v.last.succeeded&&
      v.last.validation.score==2&&!v.last.validation.ua_score&&
      v.last.validation.nodes==10&&v.last.validation.edges==9&&v.last.validation.active_sites==2);
    if(o.fitch_generate_lanes==1)CHECK(v.scoring.owners==shared&&
      v.scoring.limit_bytes==shared*o.score_bytes&&!v.scoring.current_bytes&&v.scoring.allocations);
  }else CHECK(!v.lanes&&!v.attempted&&!v.completed&&!v.scoring.owners&&!v.last.started);
}
void publish_without_sources(larch3::workspace& w,larch3::merger_handle merger,
    const inventory& held,const ac::projection& expected,const char* directory,
    unsigned sequence,error& e){
  for(auto h:held.graphs)REQUIRE(w.drop_graph(h,e));
  larch3::object_handle out{},restored{};larch3::resident_merger_prepared_publish_report published{};
  larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("detached",merger,out,published,e)&&w.retire_merger(merger,retired,e));
  CHECK(!retired.released.current_bytes&&w.object_count()==1);
  memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(out,e);REQUIRE(g);
  CHECK(ac::science(*g,expected)&&validate_semantics(*g,{.memory=&scratch},e)&&
        validate_semantics_dense(*g,{.memory=&scratch},e));
  char path[640]{};snprintf(path,sizeof path,"%s/detached-%u.pb",directory,sequence);
  native_save_metrics encoded{};
  REQUIRE(w.save_graph(out,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(out,e));
  g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(ac::science(*g,expected)&&validate_semantics(*g,{.memory=&scratch},e)&&
        validate_semantics_dense(*g,{.memory=&scratch},e)&&
        encoded.encoded_bytes==encoded.bytes_written&&!scratch.current()&&!writer.current());
  REQUIRE(w.drop_graph(restored,e));CHECK(!unlink(path)&&!w.object_count());
}
void complete_lifecycle(const char* path,const char* directory,storage_backend storage,
                        uint32_t workers,uint64_t generate,uint64_t verify,unsigned sequence){
  memory_budget main{64*mib};error e{};const auto o=options(storage,workers,generate,verify);
  {larch3::workspace w{main,o};const auto idle=main.current();
    // A second full lifecycle uses the existing workspace/executor after every
    // prior source, merger and published graph has retired.
    for(unsigned reuse=0;reuse<2;++reuse){
      inventory held{};larch3::merger_handle merger{};REQUIRE(open(w,path,held,merger,e));
      const auto* source=w.graph_view(held.graphs[0],e);REQUIRE(source&&source->memory==&main);
      fitch_test::frozen saved{*source};const auto live=main.current(),reserved=w.reserved_bytes();
      auto p=rounds();larch3::resident_merger_auto_rounds_report r{};
      REQUIRE(w.collect_merger_auto_rounds(merger,12,2,p,r,e));
      const auto& ladder=r.last;const auto& best=ladder.last;const auto& common=best.common;
      CHECK(r.completed&&r.completed_iterations==1&&r.iteration_limit_reached&&
        r.observed_pre_iteration_objective==5&&r.best_observed_objective==5&&
        r.baseline_added==6&&r.alternatives_added==4&&r.public_add_attempts==10&&
        r.completed_stages==3&&r.refresh_completed==2&&r.merge.graphs_added==11&&
        r.merge.source_nodes==111&&r.merge.source_edges==102&&
        r.merge.duplicate_nodes==82&&r.merge.duplicate_edges==71&&
        r.status.nodes==19&&r.status.edges==31&&r.initial.preparation.minimum_mutations==5&&
        r.initial.assignment.succeeded==2&&ladder.last_refresh.assignment.succeeded==2);
      CHECK(ladder.completed_stages==3&&ladder.refresh_completed==2&&
        ladder.last_refresh.complete&&ladder.last_refresh.generation==2&&
        ladder.last_refresh.preparation.minimum_mutations==2);
      const uint64_t selected[]{2,2,0},scored[]{24,48,48};
      for(unsigned stage=0;stage<3;++stage){const auto& s=ladder.stages[stage];
        CHECK(s.radius==(uint64_t{2}<<stage)&&s.source_generation[0]==stage&&
          s.source_generation[1]==stage&&s.scored_pairs==scored[stage]&&s.selected==selected[stage]&&
          s.initial_node_slots[0]==10&&s.initial_node_slots[1]==10);}
      for(unsigned i=0;i<2;++i){const auto& initial=r.initial.rows[i];const auto& last=ladder.last_refresh.rows[i];
        CHECK(initial.id==12+i&&initial.score==4&&!initial.ua_score&&
          initial.sampling.selected_mutations==5&&!initial.sampling.rng_draws&&
          initial.reassignment.dp_passes==1&&last.id==16+i&&last.score==2&&!last.ua_score&&
          last.sampling.selected_mutations==2&&!last.sampling.rng_draws&&
          ladder.source_generation[i]==2&&ladder.working_initializations[i]==3&&
          ladder.temporary_initializations[i]==2&&ladder.retired_work[i].generations==2);
      }
      shared_history(best,o,2);drained(r);
      const auto shared=generate>verify?generate:verify;
      CHECK(r.reserved_bytes==reserved+o.controller_bytes+64*mib+
        2*(32*mib+o.working_bytes+2*o.output_bytes)+(shared>1?shared*o.score_bytes:0)&&
        main.current()==live&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(saved,*source));
      // Exact complete DAG records include all terminal states, pattern
      // mutations, directed edges and weights, including the refreshed edge.
      publish_without_sources(w,merger,held,rf::complete(),directory,sequence+reuse,e);
      CHECK(main.current()==idle);
    }
  }CHECK(!main.current());
}
void joined_failure(const char* path,const char* directory,bool verification,bool journal,unsigned sequence){
  memory_budget main{64*mib};error e{};
  auto o=options(storage_backend::cdra,4,verification?1:2,4);
  if(journal)o.max_journal_entries=0;else o.score_bytes=1;
  {larch3::workspace w{main,o};inventory held{};larch3::merger_handle merger{};REQUIRE(open(w,path,held,merger,e));
    const auto* source=w.graph_view(held.graphs[0],e);REQUIRE(source);fitch_test::frozen saved{*source};
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(merger,before,e));
    const auto live=main.current(),reserved=w.reserved_bytes();auto p=rounds();
    larch3::resident_merger_auto_rounds_report r{};
    CHECK(!w.collect_merger_auto_rounds(merger,12,2,p,r,e)&&e.code==errc::resource_limit&&
      !r.completed&&!r.baseline_added&&!r.alternatives_added&&!r.public_add_attempts&&
      r.initial.sampling.succeeded==2&&r.merge.graphs_added==1);
    const auto& g=r.last.last.generation;const auto& v=r.last.last.verification;
    if(verification){
      CHECK(!g.attempted&&v.attempted&&!v.completed&&v.last.started&&v.last.prepared&&
        !v.last.completed&&v.last.submitted&&v.last.failed==v.last.submitted&&
        !v.last.succeeded&&!v.last.cancelled_lanes&&!v.last.cancelled&&
        v.scoring.owners==4&&v.scoring.limit_bytes==4&&!v.scoring.current_bytes);
    }else{
      CHECK(g.attempted&&!g.completed&&g.last.started&&g.last.prepared&&!g.last.completed&&
        g.last.submitted==g.last.succeeded+g.last.failed+g.last.cancelled_lanes&&
        !g.last.cancelled&&!v.attempted&&!v.scoring.owners&&g.scoring.owners==4&&!g.scoring.current_bytes);
      if(!journal)CHECK(g.last.submitted&&g.last.failed==g.last.submitted&&!g.last.succeeded&&!g.last.cancelled_lanes);
    }
    for(unsigned i=0;i<2;++i)CHECK(!r.initial.rows[i].assigned);
    drained(r);REQUIRE(w.inspect_merger(merger,after,e));
    CHECK(after.phase==larch3::merger_phase::ready&&after.nodes==before.nodes&&after.edges==before.edges&&
      main.current()==live&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(saved,*source));
    // Failure has no authority to import partial siblings. The old builder is
    // still independently publishable after all accepted tasks have drained.
    ac::projection base{};for(auto arc:ac::base)base.add(arc);base.finish();
    publish_without_sources(w,merger,held,base,directory,sequence,e);
  }CHECK(!main.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-c331-fitch-owner-bank-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[640]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!ac::ct::emit(g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  complete_lifecycle(path,directory,storage_backend::chain,1,1,1,0);
  complete_lifecycle(path,directory,storage_backend::chain,1,2,4,2);
  complete_lifecycle(path,directory,storage_backend::cdra,4,2,4,4);
  complete_lifecycle(path,directory,storage_backend::chain,4,4,2,6);
  complete_lifecycle(path,directory,storage_backend::cdra,4,1,4,8);
  joined_failure(path,directory,false,false,10);
  joined_failure(path,directory,true,false,11);
  joined_failure(path,directory,false,true,12);
  CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("C331 complete Fitch consumers preserve exact refresh/output, unequal shared prefixes, joined failed siblings and cold/reused/final retirement");
  return failures?1:0;
}
