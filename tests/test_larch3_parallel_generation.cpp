#include "weighted_refresh_fixture.hpp"
#include "optimizer_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rf=weighted_refresh_test;namespace ac=all_collect_test;namespace os=optimizer_sampling_test;namespace wr=weighted_radii_test;
namespace {
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"resident parallel generation science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
struct inventory{larch3::object_handle h[16]{};};
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,merger,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return true;}
const graph* owned(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,error& e){for(auto h:held.h)if(!w.drop_graph(h,e))return nullptr;
  larch3::object_handle output{};larch3::resident_merger_prepared_publish_report r{};larch3::resident_merger_retire_report retired{};
  if(!w.publish_merger_prepared("owned",merger,output,r,e)||!w.retire_merger(merger,retired,e))return nullptr;return w.graph_view(output,e);}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
void observation(const larch3::resident_merger_auto_best_report& report,const larch3::workspace_options& o,uint64_t count,uint64_t generation,bool active=true){
  const auto& g=report.generation;const auto& v=report.verification;const auto shared=o.fitch_generate_lanes>o.fitch_verify_lanes?o.fitch_generate_lanes:o.fitch_verify_lanes;
  if(o.fitch_generate_lanes==1)CHECK(!g.lanes&&!g.shared_lanes&&!g.lane_reserved_bytes&&!g.attempted&&!g.completed&&!g.scoring.owners&&!g.last.started);
  else CHECK(g.lanes==o.fitch_generate_lanes&&g.shared_lanes==shared&&g.lane_reserved_bytes==shared*o.score_bytes&&g.attempted==count*(generation+1)&&g.completed==g.attempted&&
    g.last_row==count-1&&g.last_generation==generation&&g.last.started&&g.last.prepared&&g.last.lanes_completed&&g.last.completed&&!g.last.failed&&!g.last.cancelled&&
    g.scoring.owners==shared&&g.scoring.limit_bytes==shared*o.score_bytes&&!g.scoring.current_bytes&&(!active||(g.scoring.allocations&&g.scoring.peak_upper_bound_bytes)));
  if(o.fitch_verify_lanes==1)CHECK(!v.lanes&&!v.attempted&&!v.completed&&!v.scoring.owners&&!v.last.started);
  else CHECK(v.lanes==o.fitch_verify_lanes&&v.attempted==count*(generation+1)&&v.completed==v.attempted&&v.last_row==count-1&&v.last_generation==generation&&
    v.last.started&&v.last.prepared&&v.last.completed&&!v.last.failed&&!v.last.cancelled&&v.scoring.owners==(o.fitch_generate_lanes>1?0:shared)&&
    v.scoring.limit_bytes==(o.fitch_generate_lanes>1?0:shared*o.score_bytes)&&!v.scoring.current_bytes);
}
void refresh(const char* path,storage_backend backing,uint32_t workers,uint64_t generate_lanes,uint64_t verify_lanes,uint64_t count){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;o.fitch_generate_lanes=generate_lanes;o.fitch_verify_lanes=verify_lanes;
  o.genome_access=fitch_genome_access::stream_bulk;o.emission=generate_lanes==1&&verify_lanes==1?fitch_emission::two_pass:fitch_emission::transition_journal;
  {larch3::workspace w{main,o};inventory held{};larch3::merger_handle merger{};REQUIRE(open(w,path,merger,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source&&source->memory==&main);
    fitch_test::frozen saved{*source};const auto current=main.current(),held_limits=w.reserved_bytes();larch3::automatic_round_options p{};
    p.sample_seed=1979;p.max_iterations=p.patience=1;p.source_bytes=p.initial_tree_bytes=32*mib;
    p.selection={.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    p.radii.scoring.query_bytes=0;p.radii.scoring.scan_lanes=workers;p.radii.max_stages=3;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(merger,12,size_t(count),p,r,e));const auto& radii=r.last;const auto& c=radii.last.common;const auto& last=radii.last_refresh;
    CHECK(r.completed&&r.completed_iterations==1&&r.iteration_limit_reached&&r.observed_pre_iteration_objective==5&&r.best_observed_objective==5&&
      r.baseline_added==3*count&&r.alternatives_added==2*count&&r.public_add_attempts==5*count&&r.completed_stages==3&&r.refresh_completed==2&&
      r.merge.graphs_added==1+5*count&&r.merge.source_nodes==11+50*count&&r.merge.source_edges==12+45*count&&r.merge.duplicate_nodes==45*count-8&&r.merge.duplicate_edges==45*count-19&&
      r.status.nodes==19&&r.status.edges==31&&r.initial.preparation.minimum_mutations==5&&r.initial.assignment.succeeded==count&&last.assignment.succeeded==count);
    observation(radii.last,o,count,2);if(generate_lanes>1)CHECK(radii.last.generation.last.generation.score==2&&!radii.last.generation.last.generation.ua_score&&
      radii.last.generation.last.generation.nodes==10&&radii.last.generation.last.generation.edges==9&&radii.last.generation.last.generation.active_sites==2&&radii.last.generation.last.generation.journal.entries==2);
    if(verify_lanes>1)CHECK(radii.last.verification.last.validation.score==2&&!radii.last.verification.last.validation.ua_score&&
      radii.last.verification.last.validation.nodes==10&&radii.last.verification.last.validation.edges==9&&radii.last.verification.last.validation.active_sites==2);
    for(uint64_t i=0;i<count;++i)CHECK(r.initial.rows[i].id==12+i&&r.initial.rows[i].sampling.selected_mutations==5&&r.initial.rows[i].score==4&&!r.initial.rows[i].sampling.rng_draws&&
      last.rows[i].id==12+2*count+i&&last.rows[i].sampling.selected_mutations==2&&last.rows[i].score==2&&!last.rows[i].sampling.rng_draws&&radii.source_generation[i]==2&&
      r.initial.rows[i].reassignment.dp_passes==(o.emission==fitch_emission::two_pass?2u:1u)&&
      !r.initial_trees[i].current_bytes&&!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes);
    const auto extra_scan=workers>1?workers*(o.working_bytes+o.score_bytes):0,shared=generate_lanes>verify_lanes?generate_lanes:verify_lanes,extra_verify=shared>1?shared*o.score_bytes:0;
    CHECK(r.reserved_bytes==held_limits+o.controller_bytes+64*mib+count*(32*mib+o.working_bytes+2*o.output_bytes)+extra_scan+extra_verify&&
      !r.initial_source.current_bytes&&!radii.refresh_source.current_bytes&&!c.controller.current_bytes&&unchanged(saved,*source)&&main.current()==current&&
      main.allocation_count()>saved.allocations&&main.tracked_copy_bytes()>=saved.copies&&w.object_count()==16);
    const auto* output=owned(w,merger,held,e);REQUIRE(output);CHECK(ac::science(*output,rf::complete())&&validate_semantics(*output,{.memory=&scratch},e)&&validate_semantics_dense(*output,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void session(const char* path,storage_backend backing,uint32_t workers,uint64_t generate_lanes,uint64_t verify_lanes){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;o.fitch_generate_lanes=generate_lanes;o.fitch_verify_lanes=verify_lanes;
  o.genome_access=fitch_genome_access::stream_bulk;o.emission=fitch_emission::transition_journal;
  {larch3::workspace w{main,o};inventory held{};larch3::merger_handle merger{};REQUIRE(open(w,path,merger,held,e));larch3::automatic_run_options p{};p.total_iterations=6;
    p.rounds.sample_seed=1979;p.rounds.source_bytes=p.rounds.initial_tree_bytes=32*mib;p.rounds.patience=10;p.rounds.sampling_policy=minimum_sampling_policy::full_minimum_trees;
    p.rounds.selection={.iteration=7,.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    p.rounds.radii.max_stages=1;p.rounds.radii.scoring.query_bytes=0;p.rounds.radii.scoring.delta_ceiling=-1;
    constexpr uint64_t caps[]{1,4,1};uint64_t done{},nodes=13,edges=22;
    for(auto cap:caps){larch3::resident_merger_auto_chunk_report r{};if(!done)REQUIRE(w.begin_merger_automatic(merger,3,p,r,e));else REQUIRE(w.step_merger_automatic(merger,cap,r,e));
      CHECK(r.admitted&&r.completed&&r.first_iteration==done&&r.after.next_iteration==done+cap&&r.after.completed_iterations==done+cap&&r.after.public_add_attempts==done+cap&&
        r.after.best_observed_objective==0&&r.after.idle_iterations==done+cap-1&&!r.after.failed&&!r.after.pending_resume&&r.after.terminal==(done+cap==6));
      const auto& c=r.work.rounds;CHECK(c.completed_iterations==cap&&c.public_add_attempts==cap&&c.baseline_added==cap&&!c.alternatives_added&&c.initial.preparation.minimum_trees==4);
      for(uint64_t i=0;i<cap;++i){const auto& t=c.iterations[i];os::mt::tree expected{};REQUIRE(os::oracle(3+done+i,true,expected));nodes+=expected.node_count;edges+=expected.edge_count;
        CHECK(t.iteration==done+i&&t.start==3+done+i&&t.selection_iteration==7+done+i&&t.initial_minimum_trees==4&&t.initial_score[0]==0&&t.initial_sampled_mutations[0]==0);}
      observation(c.last.last,o,1,0,false);if(generate_lanes>1)CHECK(c.last.last.generation.last.started&&c.last.last.generation.last.completed&&
        !c.last.last.generation.last.active_lanes&&!c.last.last.generation.last.submitted&&!c.last.last.generation.last.generation.journal.entries);
      if(verify_lanes>1)CHECK(c.last.last.verification.last.started&&!c.last.last.verification.last.active_lanes&&
        !c.last.last.verification.last.submitted&&!c.last.last.verification.last.validation.active_sites&&!c.last.last.verification.last.validation.score);
      os::mt::tree expected{};REQUIRE(os::oracle(3+done+cap-1,true,expected));CHECK(os::mt::observations(c.initial.rows[0].sampling,expected)&&
        c.merge.graphs_added==1+done+cap&&c.merge.source_nodes==nodes&&c.merge.source_edges==edges&&c.status.nodes==13&&c.status.edges==22);
      done+=cap;
    }
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(merger,status,e));CHECK(status.initialized&&!status.stale&&status.ready&&status.usable&&
      status.state.progress.next_iteration==6&&status.state.progress.iteration_limit_reached&&status.state.progress.terminal&&nodes==61&&edges==64);
    const auto* output=owned(w,merger,held,e);REQUIRE(output);CHECK(wr::science(*output,os::model(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
void number(const char* key,uint64_t value){printf(" %s=%llu",key,static_cast<unsigned long long>(value));}
template<class B>void budget(const char* name,const B& b){printf("budget %s",name);number("limit",b.limit_bytes);number("current",b.current_bytes);number("peak",b.peak_bytes);
  number("scratch_peak",b.scratch_peak_bytes);number("allocations",b.allocations);number("copies",b.tracked_copy_bytes);putchar('\n');}
int benchmark(int argc,char** argv){if(argc!=5||strcmp(argv[1],"--bench")||(strcmp(argv[3],"1")&&strcmp(argv[3],"4")))return 2;
  const auto started=clock_ns();memory_budget main{256*mib},scratch{128*mib},writer{64*mib};error e{};auto o=larch3_test::options(storage_backend::chain,4);
  o.fitch_generate_lanes=!strcmp(argv[3],"1")?1:4;o.fitch_verify_lanes=4;o.max_nodes=o.max_search_nodes=20000;o.max_edges=40000;o.max_search_leaves=10000;
  o.tile_sites=16;o.max_active_sites=1000000;o.max_node_site_work=1000000000;o.controller_bytes=o.output_bytes=128*mib;
  o.working_bytes=o.score_bytes=64*mib;o.merge_bytes=256*mib;o.aggregate_bytes=4096*mib;o.genome_access=fitch_genome_access::stream_bulk;o.emission=fitch_emission::transition_journal;
  larch3::workspace w{main,o};larch3::object_handle raw{};larch3::merger_handle merger{};larch3::resident_merger_begin_report began{};
  if(!w.load("source",argv[2],raw,e))return 1;const auto* input=w.graph_view(raw,e);if(!input||input->nodes.size()!=13299||input->edges.size()!=13298||input->reference_sequence.size!=29903)return 1;
  if(!w.begin_merger("builder",raw,merger,began,e)||!w.drop_graph(raw,e))return 1;const auto preparation_ns=clock_ns()-started;
  larch3::automatic_run_options operation{};auto& p=operation.rounds;operation.total_iterations=1;p.sample_seed=1979;p.max_iterations=p.patience=1;p.source_bytes=p.initial_tree_bytes=128*mib;
  p.selection={.switch_after=0,.min_leaves=32,.max_leaves=64,.selection_seed=1979,.radius=2,.pair_cap=8192};p.radii.max_stages=1;p.radii.scoring.delta_ceiling=-1;p.radii.scoring.query_bytes=0;p.radii.scoring.scan_lanes=4;
  larch3::automatic_run_state state{};larch3::resident_merger_auto_chunk_report report{};const auto at=clock_ns();const bool okay=w.collect_merger_auto_chunk(merger,12,1,operation,state,report,e);const auto api_ns=clock_ns()-at;
  const auto& r=report.work.rounds;const auto& initial=r.initial;const auto& row=initial.rows[0];const auto& f=row.reassignment;const auto& v=row.validation;const auto& c=r.last.last.common;const auto& scan=r.last.last.parallel;const auto& verify=r.last.last.verification;const auto& generated=r.last.last.generation;
  printf("parallel_generation_bench");number("generate_lanes",o.fitch_generate_lanes);number("verify_lanes",o.fitch_verify_lanes);number("completed",okay);number("problem",unsigned(e.code));number("preparation_ns",preparation_ns);number("api_wall_ns",api_ns);
  number("pre_objective",r.observed_pre_iteration_objective);number("sampled",row.sampling.selected_mutations);number("fitch",row.score);number("selected_node",c.rows[0].selection.selected_node);number("selected_leaves",c.rows[0].selection.selected_leaves);number("boundary_entries",c.rows[0].boundary_entries);
  number("pairs",c.phase.jobs[0].search.pairs);number("scored",c.phase.jobs[0].search.scored_pairs);number("queries",c.phase.jobs[0].search.query_count);number("profitable",c.phase.jobs[0].search.profitable_pairs);number("ties",c.phase.jobs[0].search.ties);number("worse",c.phase.jobs[0].search.worse);
  number("scan_total_ns",scan.total_ns);number("scan_joined_ns",scan.score_ns);number("reserved",r.reserved_bytes);number("public_add_attempts",r.public_add_attempts);number("baselines",r.baseline_added);number("alternatives",r.alternatives_added);putchar('\n');
  printf("initial_phases");number("factory_ns",initial.total_ns);number("sampling_batch_ns",initial.sampling.batch_ns);number("assignment_batch_ns",initial.assignment.total_ns);number("fitch_total_ns",f.total_ns);number("fitch_count_ns",f.count_ns);number("fitch_emit_ns",f.emit_ns);
  number("validation_semantics_ns",v.semantics_ns);number("validation_policy_reported_ns",v.policy_ns);number("validation_total_reported_ns",v.total_ns);number("verify_prepare_ns",verify.last.prepare_ns);number("verify_lane_join_ns",verify.last.lane_ns);number("verify_finish_ns",verify.last.finish_ns);number("verify_call_ns",verify.last.total_ns);putchar('\n');
  printf("generation_phases");number("calls",generated.attempted);number("completed",generated.completed);number("prepare_ns",generated.last.prepare_ns);number("lane_join_ns",generated.last.lane_ns);number("materialize_ns",generated.last.materialize_ns);number("call_ns",generated.last.total_ns);
  number("active_lanes",generated.last.active_lanes);number("submitted",generated.last.submitted);number("succeeded",generated.last.succeeded);number("source_task_current",generated.last.source_current_bytes);number("controller_task_current",generated.last.controller_current_bytes);number("output_limit",generated.last.output_limit_bytes);number("native_reserved",generated.last.aggregate_reserved_bytes);putchar('\n');
  printf("generation_work");number("active_sites",f.active_sites);number("tiles",f.tiles);number("dp_passes",f.dp_passes);number("node_site_cells",f.node_site_cells);number("edge_site_cells",f.edge_site_cells);number("source_score",f.source_score);number("score",f.score);number("ua_score",f.ua_score);
  number("journal_limit",f.journal.limit);number("journal_capacity",f.journal.capacity);number("journal_entries",f.journal.entries);number("journal_scattered",f.journal.scattered_records);number("leaf_point_lookups",f.leaf_projection.point_lookups);number("reference_fill_cells",f.leaf_projection.reference_fill_cells);number("sparse_overrides",f.leaf_projection.sparse_overrides);putchar('\n');
  printf("verification_work");number("calls",verify.attempted);number("completed",verify.completed);number("active_lanes",verify.last.active_lanes);number("submitted",verify.last.submitted);number("succeeded",verify.last.succeeded);number("active_sites",v.active_sites);number("tiles",v.tiles);number("node_site_cells",v.node_site_cells);number("edge_site_cells",v.edge_site_cells);
  number("score",v.score);number("ua_score",v.ua_score);number("generation_node_cells",f.node_site_cells);number("generation_dp_passes",f.dp_passes);number("candidate_point_lookups",v.candidate_projection.point_lookups);number("candidate_event_comparisons",v.candidate_projection.event_comparisons);
  number("source_task_current",verify.last.source_current_bytes);number("candidate_task_current",verify.last.candidate_current_bytes);number("controller_task_current",verify.last.controller_current_bytes);number("native_reserved",verify.last.aggregate_reserved_bytes);putchar('\n');
  budget("initial_source",r.initial_source);budget("initial_tree",r.initial_trees[0]);budget("controller",c.controller);budget("main_work",c.working[0]);budget("assigned",c.assigned[0]);
  printf("verification_lane_cost");number("owners",verify.scoring.owners);number("limit",verify.scoring.limit_bytes);number("current",verify.scoring.current_bytes);number("peak_upper_bound",verify.scoring.peak_upper_bound_bytes);number("scratch_peak_upper_bound",verify.scoring.scratch_peak_upper_bound_bytes);number("allocations",verify.scoring.allocations);number("copies",verify.scoring.tracked_copy_bytes);putchar('\n');
  printf("generation_shared_lane_cost");number("lanes",generated.lanes);number("shared_lanes",generated.shared_lanes);number("owners",generated.scoring.owners);number("limit",generated.scoring.limit_bytes);number("current",generated.scoring.current_bytes);number("peak_upper_bound",generated.scoring.peak_upper_bound_bytes);number("scratch_peak_upper_bound",generated.scoring.scratch_peak_upper_bound_bytes);number("allocations",generated.scoring.allocations);number("copies",generated.scoring.tracked_copy_bytes);putchar('\n');
  if(!okay){fprintf(stderr,"parallel generation benchmark: %s\n",e.message);return 1;}larch3::object_handle output{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  if(!w.publish_merger_prepared("owned",merger,output,published,e)||!w.retire_merger(merger,retired,e))return 1;state={};const auto* g=w.graph_view(output,e);
  if(!g||!validate_semantics(*g,{.memory=&scratch},e)||!validate_semantics_dense(*g,{.memory=&scratch},e)||!save_native(*g,argv[4],writer,e))return 1;
  budget("retired_merger",retired.released);budget("owned_output",published.common.output);printf("owned_output");number("nodes",g->nodes.size());number("edges",g->edges.size());number("mutations",g->mutations.size());number("alleles",g->alleles.size());number("before_cleanup_ns",clock_ns()-started);putchar('\n');w.clear();return 0;
}
} // namespace
int main(int argc,char** argv){if(argc>1)return benchmark(argc,argv);CHECK(os::literals());char directory[]="/tmp/ogi-parallel-generation-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?ac::ct::emit(g,{.memory=&memory},e):os::fc::emit(os::model(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  refresh(paths[1],storage_backend::chain,1,1,1,1);refresh(paths[1],storage_backend::chain,4,1,4,2);
  refresh(paths[1],storage_backend::chain,4,4,4,2);refresh(paths[1],storage_backend::cdra,4,4,1,2);
  session(paths[0],storage_backend::chain,1,1,1);session(paths[0],storage_backend::chain,4,4,4);session(paths[0],storage_backend::cdra,4,4,4);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("exact journal initial and refreshed generation, shared phase owners and source-free sessions pass");return failures?1:0;
}
