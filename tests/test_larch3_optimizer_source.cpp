#include "optimizer_source_fixture.hpp"
#include "minimum_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace os=optimizer_source_test;namespace mt=minimum_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"optimizer source science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr auto all=tree_sampling_domain::all_local,minimum=tree_sampling_domain::minimum_records;
load_options options(memory_budget& b,storage_backend storage,unsigned workers=1){return {.memory=&b,.storage=storage,.workers=workers};}
bool unchanged(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);
  return same&&before.live==g.memory->current()&&!memcmp(&before.metrics,&g.metrics,sizeof before.metrics)&&!memcmp(&before.genomes,&g.genome_storage.metrics(),sizeof before.genomes);}
void native(storage_backend storage,unsigned workers,bool unrestricted){
  memory_budget output_memory{32*mib},scratch{16*mib};graph output{};error e{};
  {memory_budget source_memory{32*mib},control{16*mib},view_memory{16*mib};graph source{};
    REQUIRE(os::fc::emit(os::source(),source,options(source_memory,storage),e));fitch_test::frozen frozen{source};
    mt::worlds worlds{};REQUIRE(worlds.enumerate(source));CHECK(worlds.count==2&&worlds.values[0].cost==0&&worlds.values[1].cost==3&&worlds.minimum()==0);
    minimum_mutation_plan plan{};minimum_mutation_report prepared{};REQUIRE(plan.initialize(source,options(control,storage),prepared,e));
    tree_sampler sampler{};REQUIRE(sampler.initialize(plan,unrestricted?all:minimum,e));
    CHECK(prepared.minimum_mutations==0&&!prepared.count_payload_bytes&&sampler.minimum_policy()!=unrestricted&&sampler.preparation_memory()==(unrestricted?nullptr:&control));
    mt::tree expected{};REQUIRE(mt::oracle(source,worlds,1979,0,expected,!unrestricted));
    CHECK(expected.cost==(unrestricted?3u:0u)&&expected.draws==uint64_t(unrestricted)&&expected.node_count==8&&expected.edge_count==7&&expected.edges[0]==uint64_t(unrestricted));
    sampling_metrics sampled{};REQUIRE(sampler.sample(1979,0,output,options(output_memory,storage,workers),sampled,e));
    CHECK(mt::observations(sampled,expected)&&mt::exact(source,output,expected)&&sampler.verify(output,options(scratch,storage),e));
    sampled_tree_view view{};sampling_metrics planned{},emitted{};memory_budget materialized_memory{16*mib};graph materialized{};
    REQUIRE(sampler.sample_view(1979,0,view,options(view_memory,storage,workers),planned,e)&&sampler.verify_view(view,options(scratch,storage),e)&&
      sampler.materialize_view(view,materialized,options(materialized_memory,storage,workers),emitted,e));
    CHECK(mt::observations(planned,expected)&&mt::observations(emitted,expected)&&mt::exact(source,materialized,expected)&&frozen.unchanged(source));
  }
  CHECK(output.nodes.size()==8&&output.edges.size()==7&&output.mutations.size()==(unrestricted?3u:0u)&&
    validate_semantics(output,options(scratch,storage),e)&&validate_semantics_dense(output,options(scratch,storage),e)&&!scratch.current());
}
larch3::automatic_round_options policy(){larch3::automatic_round_options p{};p.selection={.switch_after=100,.min_leaves=2,.max_leaves=8,.radius=2,.pair_cap=64};
  p.radii.scoring.parsimony_coefficient=p.radii.scoring.novelty_coefficient=0;p.radii.scoring.query_bytes=0;p.radii.max_stages=1;
  p.sample_seed=1979;p.max_iterations=p.patience=1;p.source_bytes=p.initial_tree_bytes=32*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,larch3::object_handle (&held)[16],error& e){
  larch3::object_handle input{};larch3::resident_merger_begin_report b{};if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,b,e)||!w.drop_graph(input,e))return false;
  for(unsigned n=0;n<16;++n){char name[24]{};snprintf(name,sizeof name,"held%u",n);if(!w.load(name,path,held[n],e))return false;}return true;}
const graph* owned(larch3::workspace& w,larch3::merger_handle h,larch3::object_handle (&held)[16],error& e){
  for(auto g:held)if(!w.drop_graph(g,e))return nullptr;larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  if(!w.publish_merger_prepared("owned",h,out,p,e)||!w.retire_merger(h,retired,e))return nullptr;return w.graph_view(out,e);}
void ordinary(const char* path,storage_backend storage,unsigned workers,bool unrestricted){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    const auto* source=w.graph_view(held[0],e);REQUIRE(source&&source->memory==&main);fitch_test::frozen frozen{*source};const auto current=main.current(),held_limits=w.reserved_bytes();
    auto p=policy();if(unrestricted)p.sampling_domain=all;larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(h,0,2,p,r,e));
    CHECK(r.completed&&r.completed_iterations==1&&r.iteration_limit_reached&&!r.patience_triggered&&r.observed_pre_iteration_objective==0&&
      r.iterations[0].initial_sampled_mutations[0]==(unrestricted?3u:0u)&&!r.iterations[0].initial_sampled_mutations[1]&&
      !r.iterations[0].initial_score[0]&&!r.iterations[0].initial_score[1]&&!r.iterations[0].initial_ua_score[0]&&!r.iterations[0].initial_ua_score[1]);
    CHECK(r.initial.preparation.minimum_mutations==0&&r.initial.snapshot.nodes==11&&r.initial.snapshot.edges==14&&!r.initial.preparation.count_payload_bytes&&
      r.initial.rows[0].sampling.selected_mutations==(unrestricted?3u:0u)&&!r.initial.rows[1].sampling.selected_mutations&&
      r.initial.rows[0].sampling.rng_draws==uint64_t(unrestricted)&&r.initial.rows[1].sampling.rng_draws==uint64_t(unrestricted));
    CHECK(r.public_add_attempts==2&&r.baseline_added==2&&!r.alternatives_added&&r.completed_stages==1&&!r.refresh_completed&&
      r.merge.graphs_added==3&&r.merge.source_nodes==27&&r.merge.source_edges==28&&r.merge.duplicate_nodes==(unrestricted?13u:14u)&&
      r.merge.duplicate_edges==(unrestricted?11u:14u)&&!r.merge.add_failures&&r.caller_report_bytes==sizeof r);
    CHECK(r.reserved_bytes==held_limits+o.controller_bytes+p.source_bytes+2*(p.initial_tree_bytes+o.working_bytes+2*o.output_bytes)&&
      !r.initial_source.current_bytes&&!r.initial_trees[0].current_bytes&&!r.initial_trees[1].current_bytes&&
      !r.last.last.common.controller.current_bytes&&w.object_count()==16&&w.reserved_bytes()==held_limits&&main.current()==current&&
      unchanged(frozen,*source)&&main.allocation_count()>frozen.allocations&&main.tracked_copy_bytes()>=frozen.copies);
    const auto* out=owned(w,h,held,e);REQUIRE(out);CHECK(os::wr::science(*out,unrestricted?os::enriched():os::source(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
void refresh(const char* path,storage_backend storage,unsigned workers){
  namespace ac=all_collect_test;namespace wr=weighted_radii_test;namespace wb=weighted_best_test;
  const auto fixed=wr::fixed();wr::membership unused{};larch3::weighted_collect_options scoring{};scoring.query_bytes=0;
  wb::prediction first{},second{};REQUIRE(wr::predict(fixed,2,unused,scoring,first)&&wr::predict(fixed,4,unused,scoring,second));
  CHECK(first.baseline==4&&first.best[0].index==6&&first.best[0].move.src==4&&first.best[0].move.dst==7&&first.best[0].move.score==3&&
    second.baseline==4&&second.best[0].index==12&&second.best[0].move.src==4&&second.best[0].move.dst==9&&second.best[0].move.score==2);
  const auto expected=wr::fixed_expected(2);CHECK(expected.nodes==19&&expected.count==31&&expected.mutations==20);
  CHECK(os::first_raw(1)==15071871524804306724ULL&&os::first_raw(1)%2==0&&os::first_raw(2)==2443636203354207632ULL&&os::first_raw(2)%3==2);
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    const auto* source=w.graph_view(held[0],e);REQUIRE(source&&source->memory==&main);fitch_test::frozen frozen{*source};const auto current=main.current(),held_limits=w.reserved_bytes();
    auto p=policy();p.sampling_domain=all;p.radii.scoring=scoring;p.radii.max_stages=2;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(h,1,1,p,r,e));const auto& ladder=r.last;const auto& refreshed=ladder.last_refresh;const auto& row=refreshed.rows[0];
    CHECK(r.completed&&r.completed_iterations==1&&r.iteration_limit_reached&&r.observed_pre_iteration_objective==4&&r.iterations[0].initial_sampled_mutations[0]==5&&
      r.iterations[0].initial_score[0]==4&&r.initial.rows[0].sampling.selected_mutations==5&&r.initial.rows[0].sampling.rng_draws==1&&r.initial.preparation.minimum_mutations==5);
    CHECK(ladder.refresh_completed==1&&ladder.completed_stages==2&&ladder.stage_limit_reached&&ladder.source_generation[0]==1&&
      ladder.working_initializations[0]==2&&ladder.temporary_initializations[0]==1&&refreshed.complete&&refreshed.generation==1&&refreshed.snapshot.nodes==17&&
      refreshed.snapshot.edges==26&&refreshed.preparation.minimum_mutations==3&&!refreshed.preparation.count_payload_bytes&&row.id==2&&row.generation==1&&
      row.sampling.selected_mutations==4&&row.sampling.rng_draws==1&&row.score==4&&!row.ua_score&&row.old_depth==4&&row.new_depth==4&&row.new_bound==8);
    const uint64_t pairs[]{20,32},valid[]{12,24},allowed[]{12,20},negative[]{2,6};
    CHECK(first.evaluated==allowed[0]&&second.evaluated==allowed[1]&&first.negative==negative[0]&&second.negative==negative[1]);
    for(unsigned s=0;s<2;++s){const auto& t=ladder.stages[s];CHECK(t.completed&&t.radius==(uint64_t{2}<<s)&&t.pairs==pairs[s]&&t.scored_pairs==valid[s]&&
      t.evaluated==1&&t.negative==1&&t.selected==1&&t.source_generation[0]==s&&t.baseline_added==1&&t.alternatives_added==1);}
    CHECK(ladder.last.selected[0][0].move.candidate_index==12&&ladder.last.selected[0][0].move.src==4&&ladder.last.selected[0][0].move.dst==9&&
      r.public_add_attempts==4&&r.baseline_added==2&&r.alternatives_added==2&&r.merge.graphs_added==5&&r.merge.source_nodes==51&&r.merge.source_edges==48&&
      r.merge.duplicate_nodes==28&&r.merge.duplicate_edges==17&&!r.merge.add_failures&&ladder.retired_work[0].node_slots==23&&
      ladder.retired_work[0].edge_slots==61&&ladder.last.common.phase.jobs[0].working.node_slots==35&&ladder.last.common.phase.jobs[0].working.edge_slots==109);
    CHECK(r.reserved_bytes==held_limits+o.controller_bytes+p.source_bytes+p.radii.refresh_source_bytes+p.initial_tree_bytes+o.working_bytes+2*o.output_bytes&&
      !r.initial_source.current_bytes&&!r.initial_trees[0].current_bytes&&!ladder.refresh_source.current_bytes&&!ladder.last.common.controller.current_bytes&&
      w.object_count()==16&&w.reserved_bytes()==held_limits&&main.current()==current&&unchanged(frozen,*source));
    uint64_t allocations{},copies{};const auto sum=[&](const auto& b){allocations+=b.allocations;copies+=b.tracked_copy_bytes;};
    sum(r.initial_source);sum(r.initial_trees[0]);sum(ladder.refresh_source);sum(ladder.last.common.controller);
    sum(ladder.last.common.extracted[0]);sum(ladder.last.common.working[0]);sum(ladder.last.common.assigned[0]);sum(ladder.last.query[0]);
    CHECK(r.temporary_allocations==allocations&&r.temporary_tracked_copy_bytes==copies&&r.iterations[0].temporary_allocations==allocations&&
      r.iterations[0].temporary_tracked_copy_bytes==copies&&main.allocation_count()>frozen.allocations&&main.tracked_copy_bytes()>=frozen.copies);
    const auto* out=owned(w,h,held,e);REQUIRE(out);CHECK(ac::science(*out,expected)&&validate_semantics(*out,{.memory=&scratch},e)&&validate_semantics_dense(*out,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
void proper(const char* path,storage_backend storage,unsigned workers){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    auto p=policy();p.sampling_domain=all;p.selection.switch_after=0;p.selection.min_leaves=p.selection.max_leaves=2;p.selection.selection_seed=1;
    p.radii.refresh_whole=true;p.radii.max_stages=2;p.radii.refresh_source_bytes=32*mib;larch3::resident_merger_auto_rounds_report r{};
    REQUIRE(w.collect_merger_auto_rounds(h,0,1,p,r,e));const auto& c=r.last.last.common;const auto& row=c.rows[0];
    CHECK(r.completed&&r.iterations[0].initial_sampled_mutations[0]==3&&!r.iterations[0].initial_score[0]&&row.proper&&!row.whole&&row.extracted&&
      row.selection.selected_node==2&&row.selection.selected_leaves==2&&row.selection.ticket==0&&row.selection.rng_draws==1&&row.boundary_entries==0&&
      r.last.completed_stages==1&&r.last.radius_bound_reached&&!r.last.refresh_attempts&&!r.last.refresh_completed&&r.last.source_generation[0]==0&&
      r.public_add_attempts==1&&r.baseline_added==1&&!r.alternatives_added&&c.fragment_baselines_added==1&&!c.whole_baselines_added&&
      r.merge.graphs_added==1&&r.merge.source_nodes==11&&r.merge.source_edges==14&&r.merge.fragment_local_nodes==3&&
      r.merge.fragment_internal_edges==2&&r.merge.fragment_context_attachments==1&&r.merge.duplicate_nodes==2&&!r.merge.duplicate_edges);
    const auto* out=owned(w,h,held,e);REQUIRE(out);CHECK(os::wr::science(*out,os::enriched(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){CHECK(os::literals());char directory[]="/tmp/ogi-optimizer-source-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?all_collect_test::ct::emit(g,{.memory=&memory},e):os::fc::emit(os::source(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  for(unsigned domain=0;domain<2;++domain){native(storage_backend::chain,1,domain);native(storage_backend::cdra,4,domain);
    ordinary(paths[0],storage_backend::chain,1,domain);ordinary(paths[0],storage_backend::cdra,4,domain);}
  refresh(paths[1],storage_backend::chain,1);refresh(paths[1],storage_backend::cdra,4);
  proper(paths[0],storage_backend::chain,1);proper(paths[0],storage_backend::cdra,4);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("independent minimum/all-local source records, fresh Fitch, genuine refresh/proper selection and owned source-free P1P4 science passed");return failures?1:0;}
