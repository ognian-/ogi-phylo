#include "automatic_repeated_drift_fixture.hpp"
#include "optimizer_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=repeated_drift_test;namespace os=optimizer_sampling_test;namespace rf=weighted_refresh_test;namespace ac=all_collect_test;namespace wr=weighted_radii_test;
namespace {
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"resumable rounds science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
struct inventory{larch3::object_handle h[16]{};};
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e){
  larch3::object_handle input{};larch3::resident_merger_begin_report r{};if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,merger,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;
}
const graph* owned(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,error& e){
  for(auto input:held.h)if(!w.drop_graph(input,e))return nullptr;larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  if(!w.publish_merger_prepared("owned",merger,out,p,e)||!w.retire_merger(merger,retired,e))return nullptr;return w.graph_view(out,e);
}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
larch3::automatic_round_options normal(){larch3::automatic_round_options p{};p.sample_seed=1979;p.source_bytes=p.initial_tree_bytes=32*mib;
  p.selection={.iteration=7,.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};p.radii.scoring.query_bytes=0;return p;}
void literals(){CHECK(os::literals()&&rt::dt::global_witness());rt::cp::union_model expected{};CHECK(rt::early(expected)&&expected.nodes==19&&expected.edges==31&&expected.mutations()==20);
  constexpr uint64_t signatures[]{1876412828502310577ULL,1876412828502310577ULL,12373849138702139367ULL,1876412828502310577ULL,12373849138702139367ULL,12373849138702139367ULL};
  uint64_t source_nodes=13,source_edges=22;for(uint64_t i=0;i<6;++i){os::mt::tree t{};REQUIRE(os::oracle(3+i,true,t));CHECK(t.node_count==8&&t.draws==2&&t.signature==signatures[i]);source_nodes+=t.node_count;source_edges+=t.edge_count;}
  CHECK(source_nodes==61&&source_edges==64);
}
void counted(const char* path,storage_backend backing,uint32_t workers,uint64_t total,uint64_t cap,bool old_driver=false){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source&&source->memory==&main);
    fitch_test::frozen saved{*source};const auto current=main.current(),held_limits=w.reserved_bytes();auto p=normal();p.radii.scoring.parsimony_coefficient=0;p.radii.max_stages=1;
    p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.patience=total==4?4:10;p.max_iterations=cap;p.radii.scoring.scan_lanes=workers;
    larch3::automatic_run_options operation{};operation.rounds=p;operation.total_iterations=total;larch3::automatic_run_state state{};
    uint64_t done{},source_nodes=13,source_edges=22;
    do{const auto first=done;const auto number=old_driver?total:(total-done<cap?total-done:cap);larch3::resident_merger_auto_chunk_report r{};larch3::resident_merger_auto_rounds_report old{};
      if(old_driver){REQUIRE(total==4&&w.collect_merger_auto_rounds(merger,3,1,p,old,e));}
      else{REQUIRE(w.collect_merger_auto_chunk(merger,3,1,operation,state,r,e));CHECK(r.admitted&&r.completed&&!r.cancelled&&r.problem==errc::none&&r.first_iteration==first&&
        r.before.next_iteration==first&&r.after.next_iteration==first+number&&r.after.initialized&&!r.after.failed&&!r.after.pending_resume&&
        r.after.completed_iterations==first+number&&r.after.attempted_iterations==first+number&&r.after.public_add_attempts==first+number&&
        r.after.best_observed_objective==0&&r.after.idle_iterations==first+number-1&&r.after.objective_observed&&r.after.mutation_revision>r.before.mutation_revision&&
        r.run_completed==(first+number==total)&&r.chunk_limit_reached==(first+number<total)&&!r.resumed_previous&&
        r.after.terminal==(first+number==total)&&r.after.iteration_limit_reached==(first+number==total)&&!r.after.patience_triggered);}
      const auto& c=old_driver?old:r.work.rounds;CHECK(c.attempted_iterations==number&&c.completed_iterations==number&&c.baseline_added==number&&!c.alternatives_added&&
        c.public_add_attempts==number&&c.completed_stages==number&&!c.refresh_completed&&c.reserved_bytes==held_limits+o.controller_bytes+p.source_bytes+p.initial_tree_bytes+o.working_bytes+2*o.output_bytes+(workers>1?workers*(o.working_bytes+o.score_bytes):0));
      for(uint64_t i=0;i<number;++i){const auto global=first+i;const auto& t=c.iterations[i];CHECK(t.iteration==global&&t.start==3+global&&t.selection_iteration==7+global&&t.completed&&t.objective_observed&&
        t.observed_pre_iteration_objective==0&&t.best_observed_objective==0&&t.idle_iterations==global&&t.initial_score[0]==0&&t.initial_sampled_mutations[0]==0&&
        t.initial_minimum_trees==4&&t.initial_count_scope==tree_count_scope::minimum&&t.baseline_added==1&&!t.alternatives_added);
        os::mt::tree literal{};REQUIRE(os::oracle(3+global,true,literal));source_nodes+=literal.node_count;source_edges+=literal.edge_count;}
      done+=number;os::mt::tree last{};REQUIRE(os::oracle(3+done-1,true,last));CHECK(os::mt::observations(c.initial.rows[0].sampling,last)&&c.initial.rows[0].id==3+done-1&&
        c.initial.preparation.minimum_trees==4&&c.initial.rows[0].sampling.rng_draws==2&&c.merge.graphs_added==1+done&&c.merge.source_nodes==source_nodes&&c.merge.source_edges==source_edges&&
        c.merge.duplicate_nodes==source_nodes-(1+done)-12&&c.merge.duplicate_edges==source_edges-22&&c.status.nodes==13&&c.status.edges==22&&
        !c.initial_source.current_bytes&&!c.initial_trees[0].current_bytes&&!c.last.last.common.controller.current_bytes&&!c.last.last.common.working[0].current_bytes&&
        unchanged(saved,*source)&&main.current()==current&&w.object_count()==16&&main.allocation_count()>saved.allocations&&main.tracked_copy_bytes()>=saved.copies);
    }while(done<total);
    state={};const auto* output=owned(w,merger,held,e);REQUIRE(output);CHECK(wr::science(*output,os::model(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
void patience(const char* path,storage_backend backing,uint32_t workers,bool old_driver){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));auto p=normal();p.patience=1;p.max_iterations=old_driver?4:1;
    p.radii.max_stages=2;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;p.radii.scoring.scan_lanes=workers;
    larch3::automatic_run_options operation{};operation.rounds=p;operation.total_iterations=4;larch3::automatic_run_state state{};uint64_t done{};
    do{larch3::resident_merger_auto_chunk_report r{};larch3::resident_merger_auto_rounds_report old{};
      if(old_driver)REQUIRE(w.collect_merger_auto_rounds(merger,12,1,p,old,e));else{REQUIRE(w.collect_merger_auto_chunk(merger,12,1,operation,state,r,e));
        CHECK(r.first_iteration==done&&r.completed&&r.after.next_iteration==done+1&&r.after.public_add_attempts==4+2*done&&
          r.after.best_observed_objective==(done?2u:5u)&&r.after.idle_iterations==uint64_t(done==2)&&!r.after.pending_resume&&
          r.after.terminal==(done==2)&&r.after.patience_triggered==(done==2)&&!r.after.iteration_limit_reached&&r.run_completed==(done==2));}
      const auto& c=old_driver?old:r.work.rounds;const auto rows=old_driver?3:1;for(uint64_t i=0;i<rows;++i){const auto global=old_driver?i:done;const auto& t=c.iterations[i];
        CHECK(t.iteration==global&&t.start==12+2*global&&t.selection_iteration==7+global&&t.completed&&t.observed_pre_iteration_objective==(global?2u:5u)&&
          t.initial_sampled_mutations[0]==(global?2u:5u)&&t.initial_score[0]==(global?2u:4u)&&t.idle_iterations==uint64_t(global==2)&&t.public_add_attempts==(global?2u:4u)&&t.refresh_completed==uint64_t(!global));}
      done+=rows;CHECK(c.merge.graphs_added==1+4+2*(done-1)&&c.merge.source_nodes==11+10*(4+2*(done-1))&&c.merge.source_edges==12+9*(4+2*(done-1))&&
        c.status.nodes==19&&c.status.edges==31&&!c.initial.rows[0].sampling.rng_draws&&!c.initial_source.current_bytes&&!c.initial_trees[0].current_bytes&&!c.last.last.common.controller.current_bytes);
    }while(done<3);state={};const auto* output=owned(w,merger,held,e);REQUIRE(output);
    CHECK(ac::science(*output,rf::complete())&&validate_semantics(*output,{.memory=&scratch},e)&&validate_semantics_dense(*output,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void drift_boundary(const char* path,storage_backend backing,uint32_t workers,bool old_driver,bool checkpoint=false){
  rt::cp::union_model expected{};REQUIRE(rt::early(expected));memory_budget main{64*mib},scratch{16*mib};error e{};
  auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));auto p=normal();p.max_iterations=old_driver?4:3;p.patience=1;
    p.radii.scoring.parsimony_coefficient=0;p.radii.max_stages=1;p.radii.scoring.scan_lanes=workers;larch3::automatic_drift_options d{};
    d.enabled=true;d.every_step=checkpoint;d.sample_seed=1979;d.objective_source_bytes=32*mib;d.walk={3,64,1,2718,0,0};d.fanout={8,64,1};
    larch3::automatic_run_options operation{};operation.rounds=p;operation.drift=d;operation.total_iterations=4;larch3::automatic_run_state state{};
    larch3::resident_merger_auto_chunk_report first{},second{};larch3::resident_merger_auto_drift_report old{};
    if(old_driver)REQUIRE(w.collect_merger_auto_rounds(merger,18,1,p,d,old,e));
    else{REQUIRE(w.collect_merger_auto_chunk(merger,18,1,operation,state,first,e));CHECK(first.completed&&first.chunk_limit_reached&&!first.run_completed&&!first.resumed_previous&&
        first.after.next_iteration==3&&first.after.completed_iterations==3&&first.after.public_add_attempts==6&&first.after.pending_resume&&!first.after.terminal&&!first.after.failed&&
        first.after.best_observed_objective==4&&!first.after.idle_iterations&&first.work.rounds.completed_iterations==3&&first.work.public_add_attempts==6&&
        !first.work.resumed_iterations&&first.work.attempts[2][0].escaped&&!first.work.attempts[2][0].resumed);
      operation.rounds.max_iterations=1;REQUIRE(w.collect_merger_auto_chunk(merger,18,1,operation,state,second,e));
      CHECK(second.completed&&second.run_completed&&second.resumed_previous&&!second.chunk_limit_reached&&second.first_iteration==3&&second.before.pending_resume&&
        second.after.next_iteration==4&&second.after.completed_iterations==4&&second.after.public_add_attempts==7&&second.after.terminal&&!second.after.pending_resume&&!second.after.failed&&
        second.after.iteration_limit_reached&&second.after.best_observed_objective==2&&!second.after.idle_iterations&&second.work.rounds.completed_iterations==1&&
        second.work.public_add_attempts==1&&!second.work.attempted_drifts&&!second.work.resumed_iterations&&!first.work.attempts[2][0].resumed);
      const auto& resumed=second.work.rounds.iterations[0];CHECK(resumed.iteration==3&&resumed.start==21&&resumed.selection_iteration==10&&resumed.observed_pre_iteration_objective==2&&
        resumed.initial_sampled_mutations[0]==2&&resumed.initial_score[0]==2&&resumed.baseline_added==1&&!resumed.alternatives_added);}
    const auto& work=old_driver?old:first.work;CHECK(work.attempted_drifts==1&&work.completed_drifts==1&&work.escapes==1&&work.resumed_iterations==uint64_t(old_driver));
    for(uint64_t i=0;i<(old_driver?4u:3u);++i){const auto& t=work.rounds.iterations[i];CHECK(t.iteration==i&&t.start==18+i&&t.selection_iteration==7+i&&t.completed&&
      t.observed_pre_iteration_objective==(i==0?5u:i==3?2u:4u)&&t.initial_score[0]==(i==3?2u:4u)&&t.baseline_added==1&&!t.alternatives_added);}
    const auto& trace=work.attempts[2][0];const auto& row=work.last[0];CHECK(trace.iteration==2&&trace.start==24&&trace.completed&&trace.entry_objective==4&&trace.post_objective==2&&
      trace.escaped&&trace.resumed==old_driver&&trace.source_nodes==14&&trace.source_edges==19&&trace.source_mutations==15&&
      trace.post_nodes==19&&trace.post_edges==31&&trace.post_mutations==20&&trace.public_add_attempts==3&&trace.baseline_added==1&&trace.alternatives_added==1&&
      trace.endpoint_added==uint64_t(!checkpoint)&&trace.checkpoint_added==uint64_t(checkpoint)&&row.id==24&&row.sample_rng_draws==0&&row.rng_draws==1&&
      row.initial_rng_state==9109387391542208827ULL&&row.final_rng_state==2063358137155855696ULL&&row.last.chosen_ordinal==5&&row.last.chosen_index==8&&
      row.last.src==4&&row.last.dst==7&&row.initial_score==4&&row.score==3&&!row.ua_score&&row.fanout_added==1&&!row.worsening_spent);
    const auto& final=old_driver?old:second.work;CHECK(final.rounds.merge.graphs_added==8&&final.rounds.merge.source_nodes==81&&final.rounds.merge.source_edges==75&&
      final.rounds.status.nodes==19&&final.rounds.status.edges==31&&!final.rounds.initial_source.current_bytes&&!final.rounds.initial_trees[0].current_bytes&&
      !final.rounds.last.last.common.controller.current_bytes&&!final.rounds.last.last.common.working[0].current_bytes&&w.object_count()==16);
    state={};const auto* output=owned(w,merger,held,e);REQUIRE(output);CHECK(expected.matches(*output)&&validate_semantics(*output,{.memory=&scratch},e)&&validate_semantics_dense(*output,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void number(const char* key,uint64_t value){printf(" %s=%llu",key,static_cast<unsigned long long>(value));}
template<class B>void budget(const char* name,const B& b){printf("budget %s",name);number("limit",b.limit_bytes);number("current",b.current_bytes);number("peak",b.peak_bytes);
  number("scratch_peak",b.scratch_peak_bytes);number("allocations",b.allocations);number("copies",b.tracked_copy_bytes);putchar('\n');}
int benchmark(int argc,char** argv){if(argc!=5||strcmp(argv[1],"--bench")||(strcmp(argv[3],"point")&&strcmp(argv[3],"bulk")&&strcmp(argv[3],"events")))return 2;
  const auto started=clock_ns();memory_budget main{256*mib},scratch{128*mib},writer{64*mib};error e{};auto o=larch3_test::options(storage_backend::chain,4);
  o.max_nodes=o.max_search_nodes=20000;o.max_edges=40000;o.max_search_leaves=10000;o.tile_sites=16;o.max_active_sites=1000000;o.max_node_site_work=1000000000;
  o.controller_bytes=o.output_bytes=128*mib;o.working_bytes=o.score_bytes=64*mib;o.merge_bytes=256*mib;o.aggregate_bytes=4096*mib;
  if(strcmp(argv[3],"point")){o.genome_access=!strcmp(argv[3],"bulk")?fitch_genome_access::stream_bulk:fitch_genome_access::stream_events;o.emission=fitch_emission::transition_journal;}
  larch3::workspace w{main,o};larch3::object_handle raw{};larch3::merger_handle merger{};larch3::resident_merger_begin_report began{};
  if(!w.load("source",argv[2],raw,e))return 1;const auto* input=w.graph_view(raw,e);if(!input||input->nodes.size()!=13299||input->edges.size()!=13298||input->reference_sequence.size!=29903)return 1;
  if(!w.begin_merger("builder",raw,merger,began,e)||!w.drop_graph(raw,e))return 1;const auto preparation_ns=clock_ns()-started;
  larch3::automatic_run_options operation{};auto& p=operation.rounds;p.sample_seed=1979;p.max_iterations=1;p.patience=1;p.source_bytes=p.initial_tree_bytes=128*mib;operation.total_iterations=1;
  p.selection={.switch_after=0,.min_leaves=32,.max_leaves=64,.selection_seed=1979,.radius=2,.pair_cap=8192};p.radii.max_stages=1;p.radii.scoring.delta_ceiling=-1;p.radii.scoring.query_bytes=0;p.radii.scoring.scan_lanes=4;
  larch3::automatic_run_state state{};larch3::resident_merger_auto_chunk_report report{};const auto at=clock_ns();const bool okay=w.collect_merger_auto_chunk(merger,12,1,operation,state,report,e);const auto api_ns=clock_ns()-at;
  const auto& r=report.work.rounds;const auto& initial=r.initial;const auto& row=initial.rows[0];const auto& f=row.reassignment;const auto& v=row.validation;const auto& c=r.last.last.common;const auto& scan=r.last.last.parallel;
  printf("resumable_policy_bench policy=%s",argv[3]);number("completed",okay);number("problem",unsigned(e.code));number("preparation_ns",preparation_ns);number("api_wall_ns",api_ns);number("run_completed",report.run_completed);number("next_iteration",report.after.next_iteration);
  number("pre_objective",r.observed_pre_iteration_objective);number("sampled",row.sampling.selected_mutations);number("fitch",row.score);number("selected_node",c.rows[0].selection.selected_node);number("selected_leaves",c.rows[0].selection.selected_leaves);number("boundary_entries",c.rows[0].boundary_entries);
  number("pairs",c.phase.jobs[0].search.pairs);number("scored",c.phase.jobs[0].search.scored_pairs);number("queries",c.phase.jobs[0].search.query_count);number("profitable",c.phase.jobs[0].search.profitable_pairs);number("ties",c.phase.jobs[0].search.ties);number("worse",c.phase.jobs[0].search.worse);
  number("scan_total_ns",scan.total_ns);number("scan_joined_ns",scan.score_ns);number("scan_query_work_ns",scan.last.scan.query_ns);number("reserved",r.reserved_bytes);number("public_add_attempts",r.public_add_attempts);number("baselines",r.baseline_added);number("alternatives",r.alternatives_added);putchar('\n');
  printf("initial_phases");number("factory_ns",initial.total_ns);number("snapshot_ns",initial.snapshot.snapshot_ns);number("snapshot_validation_ns",initial.snapshot.validation_ns);number("minimum_validation_ns",initial.preparation.validation_ns);number("minimum_dp_ns",initial.preparation.dp_ns);
  number("sampling_batch_ns",initial.sampling.batch_ns);number("sample_plan_ns",row.sampling.plan_ns);number("sample_emit_ns",row.sampling.emit_ns);number("sample_finalize_ns",row.sampling.finalize_ns);number("sample_verify_ns",row.sample_validation.total_ns);
  number("assignment_batch_ns",initial.assignment.total_ns);number("temporary_initialize_ns",row.temporary_initialize_ns);number("main_initialize_ns",row.initialize_ns);number("fitch_discovery_ns",f.discovery_ns);number("fitch_count_ns",f.count_ns);number("fitch_emit_ns",f.emit_ns);number("fitch_finalize_ns",f.finalize_ns);number("fitch_total_ns",f.total_ns);
  number("verify_semantics_ns",v.semantics_ns);number("verify_policy_ns",v.policy_ns);number("verify_total_ns",v.total_ns);number("normal_factory_ns",c.phase.total_ns);number("baseline_assignment_ns",c.baseline[0].assignment_ns);putchar('\n');
  printf("initial_work");number("access",unsigned(o.genome_access));number("emission",unsigned(o.emission));number("active_sites",f.active_sites);number("dp_passes",f.dp_passes);number("node_site_cells",f.node_site_cells);number("leaf_point_lookups",f.leaf_projection.point_lookups);
  number("candidate_point_lookups",v.candidate_projection.point_lookups);number("candidate_event_comparisons",v.candidate_projection.event_comparisons);number("reference_fill_cells",f.leaf_projection.reference_fill_cells);number("sparse_overrides",f.leaf_projection.sparse_overrides);number("journal_capacity",f.journal.capacity);number("journal_entries",f.journal.entries);number("journal_scattered",f.journal.scattered_records);putchar('\n');
  budget("initial_source",r.initial_source);budget("initial_tree",r.initial_trees[0]);budget("controller",c.controller);budget("extracted",c.extracted[0]);budget("main_work",c.working[0]);budget("assigned",c.assigned[0]);
  printf("lane_cost");number("working_owners",scan.working.owners);number("scoring_owners",scan.scoring.owners);number("limit",scan.lane_reserved_bytes);number("work_current",scan.working.current_bytes);number("score_current",scan.scoring.current_bytes);number("allocations",scan.working.allocations+scan.scoring.allocations);number("copies",scan.working.tracked_copy_bytes+scan.scoring.tracked_copy_bytes);putchar('\n');
  if(!okay){fprintf(stderr,"resumable policy benchmark: %s\n",e.message);return 1;}larch3::object_handle output{};larch3::resident_merger_prepared_publish_report publication{};larch3::resident_merger_retire_report retired{};
  if(!w.publish_merger_prepared("owned",merger,output,publication,e)||!w.retire_merger(merger,retired,e))return 1;state={};const auto* g=w.graph_view(output,e);
  if(!g||!validate_semantics(*g,{.memory=&scratch},e)||!validate_semantics_dense(*g,{.memory=&scratch},e)||!save_native(*g,argv[4],writer,e))return 1;
  budget("retired_merger",retired.released);budget("owned_output",publication.common.output);printf("owned_output");number("nodes",g->nodes.size());number("edges",g->edges.size());number("mutations",g->mutations.size());number("alleles",g->alleles.size());number("before_cleanup_ns",clock_ns()-started);putchar('\n');w.clear();return main.current()?1:0;
}
} // namespace
int main(int argc,char** argv){if(argc>1)return benchmark(argc,argv);literals();char directory[]="/tmp/ogi-resumable-rounds-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?ac::ct::emit(g,{.memory=&memory},e):os::fc::emit(os::model(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  counted(paths[0],storage_backend::chain,1,4,4,true);counted(paths[0],storage_backend::chain,1,4,1);
  counted(paths[0],storage_backend::chain,1,6,1);counted(paths[0],storage_backend::cdra,4,6,4);
  patience(paths[1],storage_backend::chain,1,true);patience(paths[1],storage_backend::cdra,4,false);
  drift_boundary(paths[1],storage_backend::chain,1,true);drift_boundary(paths[1],storage_backend::chain,1,false);drift_boundary(paths[1],storage_backend::cdra,4,false,true);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("independent global keyed chunks, six iterations, patience and pending drift escape with source-free scientific outputs pass");return failures?1:0;
}
