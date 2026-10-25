#include "weighted_refresh_fixture.hpp"
#include "optimizer_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rf=weighted_refresh_test; namespace ac=all_collect_test; namespace os=optimizer_sampling_test; namespace wr=weighted_radii_test; namespace wb=weighted_best_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20; int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"CURRENT radius index assertion %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
byte_view text(const char* s) { return {reinterpret_cast<const uint8_t*>(s),strlen(s)}; }
struct inventory { larch3::object_handle h[16]{}; };
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e) {
  larch3::object_handle input{}; larch3::resident_merger_begin_report began{};
  if (!w.load("input",path,input,e) || !w.begin_merger("builder",input,merger,began,e) || !w.drop_graph(input,e)) return false;
  for (unsigned i=0;i<16;++i) { char name[24]{}; snprintf(name,sizeof name,"held%u",i); if (!w.load(name,path,held.h[i],e)) return false; } return true;
}
const graph* publish(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,error& e,merge_metrics* history=nullptr) {
  for (auto h:held.h) if (!w.drop_graph(h,e)) return nullptr; larch3::object_handle output{}; larch3::resident_merger_prepared_publish_report r{}; larch3::resident_merger_retire_report retired{};
  if (!w.publish_merger_prepared("owned",merger,output,r,e) || !w.retire_merger(merger,retired,e)) return nullptr; if (history) *history=r.common.merge; return w.graph_view(output,e);
}
bool unchanged(const fitch_test::frozen& saved,const graph& source) {
  bool same=saved.count==fitch_test::frozen::size(source); if (same) saved.transfer(source,nullptr,same);
  return same && saved.live==source.memory->current() && !memcmp(&saved.metrics,&source.metrics,sizeof(saved.metrics)) && !memcmp(&saved.genomes,&source.genome_storage.metrics(),sizeof(saved.genomes));
}
larch3::workspace_options options(storage_backend backing,unsigned workers,bool indexed) {
  auto o=larch3_test::options(backing,workers); o.aggregate_bytes=2048*mib; o.radius_scoring=indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree;
  o.genome_access=fitch_genome_access::stream_bulk; o.emission=fitch_emission::transition_journal; o.fitch_generate_lanes=o.fitch_verify_lanes=workers; return o;
}
void observed(const larch3::resident_merger_auto_best_report& r,const larch3::workspace_options& o,uint64_t count) {
  const bool indexed=o.radius_scoring==working_fitch_scoring::affected_ancestors,serial=r.operation.scan_lanes==1;
  for (uint64_t i=0;i<count;++i) { const auto& job=r.common.phase.jobs[i]; const auto& b=job.scoring_budget;
    CHECK(job.search.index.prepared==indexed && !b.current_bytes);
    if (indexed && serial) CHECK(b.limit_bytes==o.score_bytes && b.allocations && b.peak_bytes && b.scratch_peak_bytes);
    else CHECK(!b.limit_bytes && !b.allocations && !b.peak_bytes && !b.tracked_copy_bytes);
  }
  if (!serial) CHECK(r.parallel.scoring.owners==r.operation.scan_lanes && r.parallel.scoring.limit_bytes==r.operation.scan_lanes*o.score_bytes && !r.parallel.scoring.current_bytes && r.parallel.last.scan.index.prepared==indexed);
}
void refresh(const char* path,storage_backend backing,unsigned workers,bool indexed,uint64_t count) {
  memory_budget main{64*mib},scratch{16*mib}; error e{}; const auto o=options(backing,workers,indexed);
  { larch3::workspace w{main,o}; inventory held{}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,held,e)); const auto* source=w.graph_view(held.h[0],e); REQUIRE(source&&source->memory==&main);
    fitch_test::frozen saved{*source}; const auto before=main.current(),reserved=w.reserved_bytes(); larch3::automatic_round_options p{};
    p.sample_seed=1979; p.max_iterations=p.patience=1; p.source_bytes=p.initial_tree_bytes=32*mib;
    p.selection={.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    p.radii.scoring.query_bytes=0; p.radii.scoring.scan_lanes=workers; p.radii.max_stages=3; p.radii.refresh_whole=true; p.radii.refresh_seed=1979; p.radii.refresh_source_bytes=32*mib;
    larch3::resident_merger_auto_rounds_report r{}; REQUIRE(w.collect_merger_auto_rounds(merger,12,size_t(count),p,r,e)); const auto& radii=r.last; const auto& c=radii.last.common; const auto& last=radii.last_refresh;
    CHECK(r.completed && r.completed_iterations==1 && r.observed_pre_iteration_objective==5 && r.best_observed_objective==5 && r.baseline_added==3*count && r.alternatives_added==2*count &&
      r.public_add_attempts==5*count && r.completed_stages==3 && r.refresh_completed==2 && r.merge.graphs_added==1+5*count && r.merge.source_nodes==11+50*count && r.merge.source_edges==12+45*count &&
      r.merge.duplicate_nodes==45*count-8 && r.merge.duplicate_edges==45*count-19 && r.status.nodes==19 && r.status.edges==31 && r.initial.preparation.minimum_mutations==5 && last.preparation.minimum_mutations==2);
    const uint64_t scored[]{12,24,24},evaluated[]{12,10,4}; for (unsigned g=0;g<3;++g) CHECK(radii.stages[g].radius==(uint64_t{2}<<g) && radii.stages[g].source_generation[0]==g && radii.stages[g].scored_pairs==count*scored[g] && radii.stages[g].evaluated==count*evaluated[g] && radii.stages[g].selected==(g==2?0u:count));
    for (uint64_t i=0;i<count;++i) CHECK(r.initial.rows[i].id==12+i && r.initial.rows[i].sampling.selected_mutations==5 && r.initial.rows[i].score==4 && !r.initial.rows[i].sampling.rng_draws &&
      last.rows[i].id==12+2*count+i && last.rows[i].sampling.selected_mutations==2 && last.rows[i].score==2 && !last.rows[i].sampling.rng_draws && radii.source_generation[i]==2 && !c.working[i].current_bytes && !c.assigned[i].current_bytes);
    observed(radii.last,o,count); const auto parallel=workers>1?workers*(o.working_bytes+o.score_bytes):0,gv=workers>1?workers*o.score_bytes:0,serial=indexed&&workers==1?count*o.score_bytes:0;
    CHECK(r.reserved_bytes==reserved+o.controller_bytes+64*mib+count*(32*mib+o.working_bytes+2*o.output_bytes)+parallel+gv+serial && !r.initial_source.current_bytes && !radii.refresh_source.current_bytes &&
      unchanged(saved,*source) && main.current()==before && main.allocation_count()>saved.allocations && main.tracked_copy_bytes()>=saved.copies && w.object_count()==16);
    const auto* output=publish(w,merger,held,e); REQUIRE(output); CHECK(ac::science(*output,rf::complete()) && validate_semantics(*output,{.memory=&scratch},e) && validate_semantics_dense(*output,{.memory=&scratch},e));
  } CHECK(!main.current()&&!scratch.current());
}
bool submit(larch3::workspace& w,memory_budget& parse,unsigned workers,const char* command,uint64_t count,error& e,const char* suffix=nullptr) {
  larch3::command_frontend front{parse}; larch3::dispatch_result d{};
  if (!front.begin(text(command),e)) return false;
  if (suffix && (front.refine(workers,e)!=larch3::parse_status::need_input || !front.append(text(suffix),e))) return false;
  if (front.refine(workers,e)!=larch3::parse_status::ready || !front.dispatch(w,nullptr,d,e) || d.committed_commands!=count) return false;
  if (!front.dispatch(w,nullptr,d,e) || d.committed_commands!=count) return false; return true;
}
void session(const char* path,const char* saved,storage_backend backing,unsigned workers,bool indexed,bool script) {
  memory_budget main{64*mib},parse{16*mib},scratch{16*mib},writer{8*mib}; error e{}; const auto o=options(backing,workers,indexed);
  { larch3::workspace w{main,o}; inventory held{}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,held,e)); const auto* source=w.graph_view(held.h[0],e); REQUIRE(source&&source->memory==&main);
    fitch_test::frozen frozen{*source}; const auto current=main.current(); larch3::automatic_run_options p{}; p.total_iterations=6; p.rounds.sample_seed=1979; p.rounds.max_iterations=1; p.rounds.patience=10;
    p.rounds.source_bytes=p.rounds.initial_tree_bytes=32*mib; p.rounds.sampling_policy=minimum_sampling_policy::full_minimum_trees;
    p.rounds.selection={.switch_after=__UINT64_MAX__,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    p.rounds.radii.max_stages=1; p.rounds.radii.refresh_whole=true; p.rounds.radii.refresh_seed=1979; p.rounds.radii.refresh_source_bytes=32*mib; p.rounds.radii.scoring.delta_ceiling=-1; p.rounds.radii.scoring.query_bytes=0;
    constexpr uint64_t caps[]{1,4,1}; uint64_t done{},nodes=13,edges=22;
    for (unsigned call=0;call<3;++call) { larch3::resident_merger_auto_chunk_report r{};
      if (script) { if (!call) REQUIRE(submit(w,parse,workers,"const unit=1048576;merger_optimize_begin(builder,1900+79,1+2,0,sampling(minimum_uniform,32*unit,",1,e,"(16+16)*unit),rounds(2*3,2*5,1,8*8,0));"));
        else REQUIRE(submit(w,parse,workers,call==1?"const cap=2*2;merger_optimize_step(builder,cap);":"merger_optimize_step(builder,2-1);",1,e));
      } else { REQUIRE(call?w.step_merger_automatic(merger,caps[call],r,e):w.begin_merger_automatic(merger,3,p,r,e));
        CHECK(r.completed && r.admitted && r.first_iteration==done && r.after.next_iteration==done+caps[call] && r.work.rounds.completed_iterations==caps[call]);
        for (uint64_t i=0;i<caps[call];++i) { const auto& t=r.work.rounds.iterations[i]; CHECK(t.iteration==done+i && t.start==3+done+i && t.initial_minimum_trees==4 && !t.initial_score[0] && !t.initial_sampled_mutations[0] && t.idle_iterations==done+i); }
        os::mt::tree expected{}; REQUIRE(os::oracle(3+done+caps[call]-1,true,expected)); CHECK(os::mt::observations(r.work.rounds.initial.rows[0].sampling,expected)); observed(r.work.rounds.last.last,o,1);
      }
      for (uint64_t i=0;i<caps[call];++i) { os::mt::tree expected{}; REQUIRE(os::oracle(3+done+i,true,expected)); nodes+=expected.node_count; edges+=expected.edge_count; }
      done+=caps[call]; larch3::resident_merger_optimize_status_report status{}; REQUIRE(w.inspect_merger_automatic(merger,status,e));
      CHECK(status.initialized && !status.stale && status.ready && status.usable && status.state.progress.next_iteration==done && status.state.progress.completed_iterations==done && status.state.progress.public_add_attempts==done &&
        status.state.progress.terminal==(done==6) && !status.state.progress.failed && !status.state.progress.pending_resume && !status.state.progress.best_observed_objective && status.state.progress.idle_iterations==done-1 &&
        status.status.nodes==13 && status.status.edges==22 && unchanged(frozen,*source) && main.current()==current && w.object_count()==16);
      if (script) REQUIRE(submit(w,parse,workers,"merger_optimize_status(builder);",0,e));
    }
    CHECK(nodes==61 && edges==64); merge_metrics history{}; const auto* output=publish(w,merger,held,e,&history); REQUIRE(output); CHECK(history.graphs_added==7 && history.source_nodes==61 && history.source_edges==64 && wr::science(*output,os::model(),scratch,e) && save_native(*output,saved,writer,e));
  } CHECK(!main.current()&&!parse.current()&&!scratch.current()&&!writer.current());
}
void proper(const char* const* paths,storage_backend backing,unsigned workers,bool indexed) {
  memory_budget main{64*mib},scratch{16*mib}; error e{}; const auto o=options(backing,workers,indexed); wb::prediction expected{};
  REQUIRE(wb::predict(wb::proper(),3,1,-1,0,false,false,expected)); CHECK(expected.pairs==8 && expected.valid==4 && expected.evaluated==4 && expected.best[0].index==2);
  { larch3::workspace w{main,o}; inventory held{}; larch3::merger_handle merger{}; larch3::resident_merger_begin_report began{}; larch3::resident_merger_add_report added{};
    REQUIRE(w.load("C",paths[0],held.h[0],e) && w.load("G",paths[1],held.h[1],e) && w.load("tree",paths[2],held.h[2],e) &&
      w.begin_merger("builder",held.h[0],merger,began,e) && w.add_merger(merger,held.h[1],added,e) && w.sample("raw",held.h[2],1979,12,held.h[3],e));
    const larch3::resident_fitch_request request{held.h[3],"assigned"}; larch3::object_handle assigned[4]{}; larch3::resident_fitch_report assignment{};
    REQUIRE(w.fitch_trees(&request,1,assigned,assignment,e)); held.h[4]=assigned[0];
    for (unsigned i=5;i<16;++i) { char name[24]{}; snprintf(name,sizeof name,"held%u",i); REQUIRE(w.load(name,paths[0],held.h[i],e)); }
    const auto* source=w.graph_view(assigned[0],e); REQUIRE(source); fitch_test::frozen frozen{*source};
    larch3::automatic_clade_options select{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=3,.selection_seed=1979,.radius=3,.pair_cap=16};
    larch3::weighted_collect_options policy{.parsimony_coefficient=1,.novelty_coefficient=-1,.max_moves=1,.query_bytes=16*mib}; policy.scan_lanes=workers;
    larch3::resident_merger_auto_best_report r{}; REQUIRE(w.collect_merger_auto_best(merger,assigned,1,12,select,policy,r,e)); const auto& c=r.common;
    observed(r,o,1); CHECK(r.evaluation_complete && r.evaluated[0]==expected.evaluated && r.negative[0]==expected.negative && r.selected_count[0]==1 && r.selected[0][0].move.candidate_index==2 &&
      r.selected[0][0].move.src==expected.best[0].move.src && r.selected[0][0].move.dst==expected.best[0].move.dst && r.selected[0][0].cost==expected.best[0].cost && r.selected[0][0].novel_partitions==expected.best[0].novelty &&
      c.rows[0].proper && c.rows[0].boundary_entries==1 && c.rows[0].selection.selected_node==2 && !c.rows[0].selection.rng_draws && !c.phase.jobs[0].search.profitable_pairs &&
      c.fragment_baselines_added==1 && c.fragment_alternatives_added==1 && c.merge.graphs_added==2 && c.merge.source_nodes==16 && c.merge.source_edges==14 &&
      c.merge.fragment_context_attachments==4 && c.status.nodes==13 && c.status.edges==22 && unchanged(frozen,*source) && w.object_count()==16);
    const auto* result=publish(w,merger,held,e); REQUIRE(result); CHECK(wr::science(*result,wb::proper_expected(),scratch,e));
  } CHECK(!main.current()&&!scratch.current());
}
bool same_file(const char* a,const char* b) {
  FILE* x=fopen(a,"rb"); FILE* y=fopen(b,"rb"); if (!x || !y) { if(x)fclose(x);if(y)fclose(y);return false; }
  bool equal=true; for (;;) { unsigned char left[4096]{},right[4096]{}; const auto n=fread(left,1,sizeof left,x),m=fread(right,1,sizeof right,y); if (n!=m || memcmp(left,right,n)) { equal=false; break; } if (!n) break; }
  equal=equal&&!ferror(x)&&!ferror(y); fclose(x);fclose(y);return equal;
}
void number(const char* key,uint64_t value){printf(" %s=%llu",key,static_cast<unsigned long long>(value));}
template<class B>void budget(const char* name,const B& b){printf("budget %s",name);number("limit",b.limit_bytes);number("current",b.current_bytes);number("peak",b.peak_bytes);
  number("scratch_peak",b.scratch_peak_bytes);number("allocations",b.allocations);number("copies",b.tracked_copy_bytes);putchar('\n');}
int benchmark(int argc,char** argv){if(argc!=5||strcmp(argv[1],"--bench")||(strcmp(argv[3],"full")&&strcmp(argv[3],"index")))return 2;
  const auto started=clock_ns();memory_budget main{256*mib},scratch{128*mib},writer{64*mib};error e{};auto o=larch3_test::options(storage_backend::chain,4);
  o.fitch_generate_lanes=o.fitch_verify_lanes=4;o.radius_scoring=!strcmp(argv[3],"index")?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree;o.max_nodes=o.max_search_nodes=20000;o.max_edges=40000;o.max_search_leaves=10000;
  o.tile_sites=16;o.max_active_sites=1000000;o.max_node_site_work=1000000000;o.controller_bytes=o.output_bytes=128*mib;
  o.working_bytes=o.score_bytes=64*mib;o.merge_bytes=256*mib;o.aggregate_bytes=4096*mib;o.genome_access=fitch_genome_access::stream_bulk;o.emission=fitch_emission::transition_journal;
  larch3::workspace w{main,o};larch3::object_handle raw{};larch3::merger_handle merger{};larch3::resident_merger_begin_report began{};
  if(!w.load("source",argv[2],raw,e))return 1;const auto* input=w.graph_view(raw,e);if(!input||input->nodes.size()!=13299||input->edges.size()!=13298||input->reference_sequence.size!=29903)return 1;
  if(!w.begin_merger("builder",raw,merger,began,e)||!w.drop_graph(raw,e))return 1;const auto preparation_ns=clock_ns()-started;
  larch3::automatic_run_options operation{};auto& p=operation.rounds;operation.total_iterations=1;p.sample_seed=1979;p.max_iterations=p.patience=1;p.source_bytes=p.initial_tree_bytes=128*mib;
  p.selection={.switch_after=0,.min_leaves=32,.max_leaves=64,.selection_seed=1979,.radius=2,.pair_cap=8192};p.radii.max_stages=1;p.radii.scoring.delta_ceiling=-1;p.radii.scoring.query_bytes=0;p.radii.scoring.scan_lanes=4;
  larch3::automatic_run_state state{};larch3::resident_merger_auto_chunk_report report{};const auto at=clock_ns();const bool okay=w.collect_merger_auto_chunk(merger,12,1,operation,state,report,e);const auto api_ns=clock_ns()-at;
  const auto& r=report.work.rounds;const auto& initial=r.initial;const auto& row=initial.rows[0];const auto& f=row.reassignment;const auto& v=row.validation;const auto& c=r.last.last.common;const auto& scan=r.last.last.parallel;const auto& verify=r.last.last.verification;const auto& generated=r.last.last.generation;
  printf("CURRENT_radius_index_bench");number("radius_scoring",unsigned(o.radius_scoring));number("generate_lanes",o.fitch_generate_lanes);number("verify_lanes",o.fitch_verify_lanes);number("completed",okay);number("problem",unsigned(e.code));number("preparation_ns",preparation_ns);number("api_wall_ns",api_ns);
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
  const auto& index=scan.last.scan.index;printf("radius_index_work");number("prepared",index.prepared);number("active_nodes",index.active_nodes);number("active_sites",index.active_sites);number("mask_cells",index.mask_cells);number("mask_bytes",index.mask_bytes);number("baseline_node_site_cells",index.baseline_node_site_cells);number("baseline_edge_site_cells",index.baseline_edge_site_cells);number("query_attempts",index.query_attempts);number("queries",index.queries);number("affected_nodes",index.affected_nodes);number("node_site_cells",index.node_site_cells);number("edge_site_cells",index.edge_site_cells);number("workspace_bytes",index.workspace_bytes);number("query_workspace_bytes",index.query_workspace_bytes);number("prepare_ns",index.prepare_ns);number("query_work_SUM_ns",index.query_ns);number("outer_query_work_SUM_ns",scan.last.scan.query_ns);putchar('\n');
  budget("serial_row_SCORE",c.phase.jobs[0].scoring_budget);
  printf("scan_lane_cost");number("owners",scan.scoring.owners);number("limit",scan.scoring.limit_bytes);number("current",scan.scoring.current_bytes);number("peak_upper_bound",scan.scoring.peak_upper_bound_bytes);number("scratch_peak_upper_bound",scan.scoring.scratch_peak_upper_bound_bytes);number("allocations",scan.scoring.allocations);number("copies",scan.scoring.tracked_copy_bytes);putchar('\n');
  budget("initial_source",r.initial_source);budget("initial_tree",r.initial_trees[0]);budget("controller",c.controller);budget("main_work",c.working[0]);budget("assigned",c.assigned[0]);
  printf("verification_lane_cost");number("owners",verify.scoring.owners);number("limit",verify.scoring.limit_bytes);number("current",verify.scoring.current_bytes);number("peak_upper_bound",verify.scoring.peak_upper_bound_bytes);number("scratch_peak_upper_bound",verify.scoring.scratch_peak_upper_bound_bytes);number("allocations",verify.scoring.allocations);number("copies",verify.scoring.tracked_copy_bytes);putchar('\n');
  printf("generation_shared_lane_cost");number("lanes",generated.lanes);number("shared_lanes",generated.shared_lanes);number("owners",generated.scoring.owners);number("limit",generated.scoring.limit_bytes);number("current",generated.scoring.current_bytes);number("peak_upper_bound",generated.scoring.peak_upper_bound_bytes);number("scratch_peak_upper_bound",generated.scoring.scratch_peak_upper_bound_bytes);number("allocations",generated.scoring.allocations);number("copies",generated.scoring.tracked_copy_bytes);putchar('\n');
  if(!okay){fprintf(stderr,"parallel generation benchmark: %s\n",e.message);return 1;}larch3::object_handle output{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  if(!w.publish_merger_prepared("owned",merger,output,published,e)||!w.retire_merger(merger,retired,e))return 1;state={};const auto* g=w.graph_view(output,e);
  if(!g||!validate_semantics(*g,{.memory=&scratch},e)||!validate_semantics_dense(*g,{.memory=&scratch},e)||!save_native(*g,argv[4],writer,e))return 1;
  budget("retired_merger",retired.released);budget("owned_output",published.common.output);printf("owned_output");number("nodes",g->nodes.size());number("edges",g->edges.size());number("mutations",g->mutations.size());number("alleles",g->alleles.size());number("before_cleanup_ns",clock_ns()-started);putchar('\n');w.clear();return 0;
}
}
int main(int argc,char** argv) {
  if (argc>1) return benchmark(argc,argv); CHECK(os::literals()); char directory[]="/tmp/ogi-CURRENT-radius-index-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char paths[5][512]{},outputs[8][512]{}; const char* proper_paths[3]{};
  for (unsigned i=0;i<5;++i) { snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i); memory_budget memory{32*mib},writer{8*mib}; graph g{}; error e{};
    const bool made=i==0?ac::ct::emit(g,{.memory=&memory},e):os::fc::emit(i==1?os::model():i==2?wb::proper_base(1):i==3?wb::proper_base(2):wb::proper_source(),g,{.memory=&memory},e);
    if (!made || !save_native(g,paths[i],writer,e)) return 1;
  }
  for (unsigned i=0;i<3;++i) proper_paths[i]=paths[i+2]; unsigned next{};
  const unsigned workers[]{1,4}; const bool modes[]{false,true};
  for (auto n:workers) for (auto indexed:modes) { const auto storage=n==1?storage_backend::chain:storage_backend::cdra;
    refresh(paths[0],storage,n,indexed,2); proper(proper_paths,storage,n,indexed);
    for (auto script:modes) { snprintf(outputs[next],sizeof outputs[next],"%s/output%u.pb",directory,next); session(paths[1],outputs[next],storage,n,indexed,script); if (next) CHECK(same_file(outputs[0],outputs[next])); ++next; }
  }
  for (const auto& path:outputs) CHECK(!unlink(path)); for (const auto& path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory)); return failures?1:0;
}
