#include "optimizer_uniform_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ua=optimizer_uniform_all_test;namespace mt=minimum_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"uniform ALL science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20,ids[]{0,1,3,14};
constexpr auto local=minimum_sampling_policy::local_edges,full_min=minimum_sampling_policy::full_minimum_trees;
constexpr auto all_scope=tree_count_scope::all;
load_options options(memory_budget& b,storage_backend storage){return {.memory=&b,.storage=storage,.genomes=storage==storage_backend::chain?genome_mode::shared:genome_mode::copied};}
void native(storage_backend storage,unsigned workers,bool duplicate){
  memory_budget survivor_memory{32*mib},scratch{16*mib};graph survivor{};error e{};
  {memory_budget source_memory{32*mib},controller{16*mib};graph source{};REQUIRE(ua::fc::emit(ua::source(duplicate),source,options(source_memory,storage),e));
    mt::worlds worlds{};REQUIRE(worlds.enumerate(source));CHECK(worlds.count==(duplicate?5u:4u)&&worlds.minimum()==0);
    uint64_t zero{},worse{};for(uint64_t i=0;i<worlds.count;++i){zero+=worlds.values[i].cost==0;worse+=worlds.values[i].cost==3;}
    CHECK(zero==1&&worse==(duplicate?4u:3u));fitch_test::frozen frozen{source};minimum_mutation_plan plan{};minimum_mutation_report p{};
    REQUIRE(plan.initialize(source,options(controller,storage),local,all_scope,p,e));
    CHECK(p.prepared&&p.minimum_mutations==0&&p.count_scope==all_scope&&p.all_trees==(duplicate?5u:4u)&&!p.minimum_trees&&
      plan.all_trees()==p.all_trees&&!plan.minimum_trees()&&plan.count_scope()==all_scope&&p.count_nodes==source.nodes.size()&&
      p.count_mark_edges==source.edges.size()&&p.count_edges==source.edges.size()&&p.count_clades==(duplicate?21u:19u)&&
      p.payload_bytes>=8*source.nodes.size()&&p.count_payload_bytes>=8*source.nodes.size());
    tree_sampler sampler{};REQUIRE(sampler.initialize(plan,tree_sampling_domain::all_uniform,e));
    CHECK(!sampler.minimum_policy()&&sampler.preparation_memory()==&controller&&sampler.sampling_domain()==tree_sampling_domain::all_uniform);
    memory_budget memories[4]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};
    graph outputs[4]{};sampled_tree_view views[4]{};sampling_job jobs[4]{};
    for(unsigned i=0;i<4;++i){jobs[i].id=ids[i];jobs[i].output=&outputs[i];jobs[i].view=&views[i];jobs[i].mode=sampling_output_mode::view_materialized;jobs[i].options=options(memories[i],storage);}
    sampling_batch_options batch{.memory=&controller,.workers=workers,.aggregate_owned_bytes=1024*mib};sampling_executor_plan geometry{};
    REQUIRE(sampling_executor::requirements(4,batch,geometry,e));const auto reserved=source_memory.current()+controller.current()+64*mib+geometry.owned_bytes;batch.aggregate_owned_bytes=reserved;
    sampling_batch_metrics observed{};REQUIRE(sample_batch(sampler,1979,jobs,4,batch,observed,e));
    CHECK(observed.succeeded==4&&observed.workers_used==workers&&observed.aggregate_reserved_bytes==reserved);
    for(unsigned i=0;i<4;++i){mt::tree expected{};REQUIRE(ua::oracle(ids[i],ua::rule::uniform,expected,duplicate));
      CHECK(mt::observations(jobs[i].sampling,expected)&&mt::exact(source,outputs[i],expected)&&views[i].sampling_domain()==tree_sampling_domain::all_uniform&&
        !views[i].minimum_policy()&&views[i].node_count()==expected.node_count&&views[i].edge_count()==expected.edge_count);
      REQUIRE(sampler.verify_view(views[i],options(scratch,storage),e)&&sampler.verify(outputs[i],options(scratch,storage),e));
      for(uint64_t n=0;n<expected.node_count;++n)CHECK(views[i].source_node_id(n)==expected.nodes[n]);
      memory_budget working_memory{16*mib};working_tree working{};working_fitch_metrics score{};
      REQUIRE(working.initialize(views[i],options(working_memory,storage),e)&&score_working_tree(working,scratch,{2,8,1000000},score,e));
      CHECK(!score.score&&!score.ua_score&&frozen.unchanged(source));}
    memory_budget old_memory{16*mib};minimum_mutation_plan minimum{};minimum_mutation_report old{};
    REQUIRE(minimum.initialize(source,options(old_memory,storage),full_min,old,e));
    CHECK(old.count_scope==tree_count_scope::minimum&&old.minimum_trees==1&&!old.all_trees&&old.minimum_mutations==0&&old.count_nodes==6&&old.count_edges==12);
    tree_sampler equal{},best{};REQUIRE(equal.initialize(plan,tree_sampling_domain::all_local,e)&&best.initialize(minimum,e));
    constexpr ua::rule modes[]{ua::rule::local,ua::rule::minimum};
    for(auto mode:modes){memory_budget memory{16*mib};graph output{};sampling_metrics sampled{};mt::tree expected{};
      const auto& chosen=mode==ua::rule::local?equal:best;REQUIRE(ua::oracle(4,mode,expected,duplicate)&&chosen.sample(1979,4,output,options(memory,storage),sampled,e));
      CHECK(mt::observations(sampled,expected)&&mt::exact(source,output,expected)&&!chosen.verify_view(views[0],options(scratch,storage),e));}
    if(duplicate){bool topology[4]{};uint64_t unique{};for(uint64_t i=0;i<worlds.count;++i){auto form=ua::form(worlds.values[i]);if(form==4)form=1;
      REQUIRE(form<4);if(!topology[form]){topology[form]=true;++unique;}}CHECK(unique==4&&worlds.count==5);}
    sampling_metrics copied{};mt::tree expected{};REQUIRE(ua::oracle(14,ua::rule::uniform,expected,duplicate)&&
      sampler.sample(1979,14,survivor,options(survivor_memory,storage),copied,e));CHECK(mt::exact(source,survivor,expected)&&frozen.unchanged(source));
  }
  CHECK(survivor.nodes.size()==8&&survivor.edges.size()==7&&survivor.mutations.size()==3&&fitch_test::base(survivor,1,1)==1&&
    validate_semantics(survivor,options(scratch,storage),e)&&validate_semantics_dense(survivor,options(scratch,storage),e)&&!scratch.current());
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
bool unchanged(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);
  return same&&before.live==g.memory->current()&&!memcmp(&before.metrics,&g.metrics,sizeof before.metrics)&&!memcmp(&before.genomes,&g.genome_storage.metrics(),sizeof before.genomes);}
void ordinary(const char* path,storage_backend storage,unsigned workers,ua::rule mode){
  const bool uniform=mode==ua::rule::uniform,minimum=mode==ua::rule::minimum;const uint64_t source_nodes=uniform?45:minimum?37:41,source_edges=uniform?50:minimum?42:46;
  const auto expected=ua::merged(mode);memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    const auto* source=w.graph_view(held[0],e);REQUIRE(source&&source->memory==&main);fitch_test::frozen frozen{*source};const auto current=main.current(),held_limits=w.reserved_bytes();
    auto p=policy();if(!minimum)p.sampling_domain=uniform?tree_sampling_domain::all_uniform:tree_sampling_domain::all_local;
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(h,3,4,p,r,e));const auto& t=r.iterations[0];const auto& prep=r.initial.preparation;
    CHECK(r.completed&&r.completed_iterations==1&&r.iteration_limit_reached&&r.observed_pre_iteration_objective==0&&prep.minimum_mutations==0&&
      prep.count_scope==(uniform?all_scope:tree_count_scope::none)&&prep.all_trees==(uniform?4u:0u)&&!prep.minimum_trees&&
      t.initial_count_scope==prep.count_scope&&t.initial_all_trees==prep.all_trees&&!t.initial_minimum_trees&&t.initial_count_nodes==(uniform?13u:0u)&&t.initial_count_edges==(uniform?22u:0u));
    for(unsigned i=0;i<4;++i){mt::tree literal{};REQUIRE(ua::oracle(3+i,mode,literal));CHECK(mt::observations(r.initial.rows[i].sampling,literal)&&
      t.initial_sampled_mutations[i]==literal.cost&&!t.initial_score[i]&&!t.initial_ua_score[i]&&r.initial.rows[i].nodes==literal.node_count);}
    CHECK((uniform?prep.count_payload_bytes>=104:!prep.count_payload_bytes)&&r.public_add_attempts==4&&r.baseline_added==4&&!r.alternatives_added&&
      r.completed_stages==1&&!r.refresh_completed&&r.merge.graphs_added==5&&r.merge.source_nodes==source_nodes&&r.merge.source_edges==source_edges&&
      r.merge.duplicate_nodes==source_nodes-5-(expected.nodes-1)&&r.merge.duplicate_edges==source_edges-expected.edges&&!r.merge.add_failures);
    CHECK(r.reserved_bytes==held_limits+o.controller_bytes+p.source_bytes+4*(p.initial_tree_bytes+o.working_bytes+2*o.output_bytes)&&
      !r.initial_source.current_bytes&&!r.last.last.common.controller.current_bytes&&w.object_count()==16&&w.reserved_bytes()==held_limits&&
      main.current()==current&&unchanged(frozen,*source)&&main.allocation_count()>frozen.allocations&&main.tracked_copy_bytes()>=frozen.copies);
    for(unsigned i=0;i<4;++i)CHECK(!r.initial_trees[i].current_bytes&&!r.last.last.common.working[i].current_bytes&&!r.last.last.common.assigned[i].current_bytes);
    const auto* out=owned(w,h,held,e);REQUIRE(out);CHECK(weighted_radii_test::science(*out,expected,scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
void refresh(const char* path,storage_backend storage,unsigned workers){
  namespace ac=all_collect_test;namespace wr=weighted_radii_test;const auto prefix=wr::fixed_expected(1),expected=wr::fixed_expected(2);
  uint64_t values[16]{},count{},minimum=__UINT64_MAX__,minima{};REQUIRE(ac::world_scores(prefix,0,values,count));
  for(uint64_t i=0;i<count;++i)if(values[i]<minimum)minimum=values[i];for(uint64_t i=0;i<count;++i)minima+=values[i]==minimum;
  CHECK(count==4&&minimum==3&&minima==1&&expected.nodes==19&&expected.count==31&&expected.mutations==20);
  // ALL root CDF at BCDE is[2,1,1], then original DE has[1,1].
  constexpr uint64_t step=0x9e3779b97f4a7c15ULL;const auto state=1979^mt::mix(2+step);
  CHECK(mt::mix(state+step)==2443636203354207632ULL&&mt::mix(state+step)%4==0&&
    mt::mix(state+step+step)==5390752221253482010ULL&&mt::mix(state+step+step)%2==0);
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    const auto* source=w.graph_view(held[0],e);REQUIRE(source&&source->memory==&main);fitch_test::frozen frozen{*source};const auto current=main.current(),held_limits=w.reserved_bytes();
    auto p=policy();p.sampling_domain=tree_sampling_domain::all_uniform;p.radii.scoring.parsimony_coefficient=1;p.radii.max_stages=2;
    p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(h,1,1,p,r,e));const auto& ladder=r.last;const auto& refreshed=ladder.last_refresh;const auto& row=refreshed.rows[0];
    CHECK(r.completed&&r.observed_pre_iteration_objective==4&&r.iterations[0].initial_sampled_mutations[0]==5&&r.iterations[0].initial_score[0]==4&&
      r.iterations[0].initial_count_scope==all_scope&&r.iterations[0].initial_all_trees==2&&!r.iterations[0].initial_minimum_trees&&
      r.initial.preparation.all_trees==2&&!r.initial.preparation.minimum_trees&&r.initial.rows[0].sampling.rng_draws==1);
    CHECK(ladder.refresh_completed==1&&ladder.completed_stages==2&&ladder.source_generation[0]==1&&refreshed.complete&&refreshed.snapshot.nodes==17&&refreshed.snapshot.edges==26&&
      refreshed.preparation.count_scope==all_scope&&refreshed.preparation.all_trees==4&&!refreshed.preparation.minimum_trees&&refreshed.preparation.minimum_mutations==3&&
      refreshed.preparation.count_nodes==17&&refreshed.preparation.count_mark_edges==26&&refreshed.preparation.count_edges==26&&refreshed.preparation.count_clades==23&&
      refreshed.preparation.count_payload_bytes>=136&&row.id==2&&row.sampling.selected_mutations==5&&row.sampling.rng_draws==2&&row.score==4&&!row.ua_score);
    CHECK(ladder.last.selected[0][0].move.candidate_index==12&&ladder.last.selected[0][0].move.src==4&&ladder.last.selected[0][0].move.dst==9&&
      r.public_add_attempts==4&&r.baseline_added==2&&r.alternatives_added==2&&r.merge.graphs_added==5&&r.merge.source_nodes==51&&r.merge.source_edges==48&&
      r.merge.duplicate_nodes==28&&r.merge.duplicate_edges==17&&ladder.retired_work[0].node_slots==35&&ladder.retired_work[0].edge_slots==109&&
      ladder.last.common.phase.jobs[0].working.node_slots==55&&ladder.last.common.phase.jobs[0].working.edge_slots==189);
    CHECK(r.reserved_bytes==held_limits+o.controller_bytes+p.source_bytes+p.radii.refresh_source_bytes+p.initial_tree_bytes+o.working_bytes+2*o.output_bytes&&
      !r.initial_source.current_bytes&&!r.initial_trees[0].current_bytes&&!ladder.refresh_source.current_bytes&&!ladder.last.common.controller.current_bytes&&
      w.object_count()==16&&main.current()==current&&w.reserved_bytes()==held_limits&&unchanged(frozen,*source));
    uint64_t allocations{},copies{};const auto sum=[&](const auto& b){allocations+=b.allocations;copies+=b.tracked_copy_bytes;};
    sum(r.initial_source);sum(r.initial_trees[0]);sum(ladder.refresh_source);sum(ladder.last.common.controller);
    sum(ladder.last.common.extracted[0]);sum(ladder.last.common.working[0]);sum(ladder.last.common.assigned[0]);sum(ladder.last.query[0]);
    CHECK(r.temporary_allocations==allocations&&r.temporary_tracked_copy_bytes==copies&&r.iterations[0].temporary_allocations==allocations&&r.iterations[0].temporary_tracked_copy_bytes==copies);
    const auto* out=owned(w,h,held,e);REQUIRE(out);CHECK(ac::science(*out,expected)&&validate_semantics(*out,{.memory=&scratch},e)&&validate_semantics_dense(*out,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
void proper(const char* path,storage_backend storage,unsigned workers){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    auto p=policy();p.sampling_domain=tree_sampling_domain::all_uniform;p.selection.switch_after=0;p.selection.min_leaves=p.selection.max_leaves=2;
    p.radii.refresh_whole=true;p.radii.max_stages=2;p.radii.refresh_source_bytes=32*mib;larch3::resident_merger_auto_rounds_report r{};
    REQUIRE(w.collect_merger_auto_rounds(h,4,1,p,r,e));const auto& row=r.last.last.common.rows[0];
    CHECK(r.completed&&r.iterations[0].initial_sampled_mutations[0]==3&&!r.iterations[0].initial_score[0]&&r.initial.preparation.all_trees==4&&
      row.proper&&!row.whole&&row.selection.selected_node==4&&row.selection.selected_leaves==2&&!row.selection.rng_draws&&row.boundary_entries==0&&
      r.last.completed_stages==1&&r.last.radius_bound_reached&&!r.last.refresh_attempts&&!r.last.refresh_completed&&r.last.source_generation[0]==0&&
      r.public_add_attempts==1&&r.baseline_added==1&&!r.alternatives_added&&r.merge.graphs_added==1&&r.merge.source_nodes==13&&r.merge.source_edges==22&&
      r.merge.fragment_local_nodes==3&&r.merge.fragment_internal_edges==2&&r.merge.fragment_context_attachments==1&&r.merge.duplicate_nodes==3&&r.merge.duplicate_edges==3);
    const auto* out=owned(w,h,held,e);REQUIRE(out);CHECK(weighted_radii_test::science(*out,ua::source(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){CHECK(ua::literals());char directory[]="/tmp/ogi-optimizer-all-uniform-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?all_collect_test::ct::emit(g,{.memory=&memory},e):ua::fc::emit(ua::source(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  native(storage_backend::chain,1,false);native(storage_backend::cdra,4,false);native(storage_backend::chain,1,true);native(storage_backend::cdra,4,true);
  constexpr ua::rule modes[]{ua::rule::minimum,ua::rule::local,ua::rule::uniform};for(auto mode:modes){ordinary(paths[0],storage_backend::chain,1,mode);ordinary(paths[0],storage_backend::cdra,4,mode);}
  refresh(paths[1],storage_backend::chain,1);refresh(paths[1],storage_backend::cdra,4);proper(paths[0],storage_backend::chain,1);proper(paths[0],storage_backend::cdra,4);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("exact ALL physical-tree CDF, owned-view-WORK and canonical optimizer initial/refresh/proper source-free P1P4 science passed");return failures?1:0;}
