// Standalone benchmark adapter, not a new optimizer/scorer. INPUT must be the
// COMMON externally Fitch-normalized native TREE used by both implementations.
// Complete strict K1 packet scans precede the existing compiled replay leaf.
// The private header is used only for the exact existing cursor/replay seams.
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/compact_snapshot.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <ogi_phylo/save_native.hpp>
#include "../src/radius_spr_internal.hpp"
#include <pthread.h>
#include <stdio.h>
#include <errno.h>
#include <sys/resource.h>
#include <sys/stat.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,gib=uint64_t{1}<<30;
constexpr uint64_t aggregate_limit=32*gib,packet_capacity=8192;
struct configuration {const char* input{};const char* output{};uint64_t seconds{600},radius{2};uint32_t workers{4};};
bool number(const char* text,uint64_t& value) noexcept {
  if(!text||!*text)return false;
  value=0;
  for(;*text;++text){if(*text<'0'||*text>'9'||value>(__UINT64_MAX__-uint64_t(*text-'0'))/10)return false;value=value*10+uint64_t(*text-'0');}
  return true;
}
bool arguments(int argc,char** argv,configuration& out) noexcept {
  for(int at=1;at<argc;++at){const auto* arg=argv[at];
    if(!strcmp(arg,"--output")){if(++at==argc)return false;out.output=argv[at];}
    else if(!strcmp(arg,"--seconds")||!strcmp(arg,"--workers")||!strcmp(arg,"--radius")){
      uint64_t value{};if(++at==argc||!number(argv[at],value)||!value)return false;
      if(!strcmp(arg,"--seconds"))out.seconds=value;
      else if(!strcmp(arg,"--radius"))out.radius=value;
      else{if(value>4)return false;out.workers=uint32_t(value);}
    }else if(arg[0]=='-'||out.input)return false;
    else out.input=arg;
  }
  return out.input&&out.output&&out.seconds<=__UINT64_MAX__/1000000000ULL;
}
load_options options(memory_budget* memory,const graph* source=nullptr) noexcept {
  load_options out{.memory=memory,.storage=storage_backend::chain,.genomes=genome_mode::shared,
    .workers=1,.max_nodes=100000000,.max_edges=400000000};
  if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};
  return out;
}
fitch_options algorithm() noexcept {
  return {.tile_sites=16,.max_active_sites=1000000,.max_node_site_work=10000000000ULL,
    .genome_access=fitch_genome_access::stream_bulk,.emission=fitch_emission::transition_journal,
    .max_journal_entries=100000000};
}
struct timer_state {ogi::stop_source* stop{};uint64_t deadline{};bool finished{};};
void* timer_main(void* opaque) noexcept {
  auto& state=*static_cast<timer_state*>(opaque);
  while(!__atomic_load_n(&state.finished,__ATOMIC_ACQUIRE)){
    if(clock_ns()>=state.deadline){state.stop->request_stop();break;}
    timespec pause{0,10000000};while(nanosleep(&pause,&pause)&&errno==EINTR){}
  }
  return nullptr;
}
struct deadline_timer {
  timer_state state{};pthread_t thread{};bool live{};
  ~deadline_timer(){finish();}
  bool start(ogi::stop_source& stop,uint64_t deadline,error& err) noexcept {
    state.stop=&stop;state.deadline=deadline;
    const auto code=pthread_create(&thread,nullptr,timer_main,&state);
    if(code)return fail(err,errc::resource_limit,uint64_t(code),"benchmark deadline thread creation failed");
    live=true;return true;
  }
  void finish() noexcept {
    if(!live)return;
    __atomic_store_n(&state.finished,true,__ATOMIC_RELEASE);pthread_join(thread,nullptr);live=false;
  }
};
struct lane_owner {
  memory_budget work{gib},score;working_tree tree{};
  explicit lane_owner(uint64_t bytes) noexcept:score{bytes}{}
  void retire() noexcept {tree.~working_tree();::new(static_cast<void*>(&tree))working_tree{};}
};
struct lane_scope {
  lane_owner* owners{};size_t count{};
  ~lane_scope(){for(size_t i=0;i<count;++i)owners[i].retire();}
};
struct observations {
  uint64_t nodes{},edges{},leaves{},reference_bytes{},initial_records{},initial_score{},initial_ua{},committed_score{},committed_ua{};
  uint64_t attempted_sweeps{},complete_sweeps{},cancelled_sweeps{},accepted{},pairs_enumerated{},pairs_counted{},invalid{},scored{},profitable{},ties{},worse{},queries{},packets{};
  uint64_t best_observed{},partial_last_packet_scored{},index_builds{},index_cells{},scratch_initializations{},scratch_resets{};
  bool best_covers_all{true},converged{},deadline{},saved{},final_verified{};
  uint64_t load_ns{},working_ns{},runtime_ns{},search_ns{},compact_ns{},enumeration_ns{},scan_ns{},replay_ns{},final_assign_ns{},save_ns{};
  uint64_t final_score{},final_ua{},final_records{},source_peak{},main_peak{},current_peak{},controller_peak{},output_peak{},all_current{};
  uint64_t lane_work_peak[4]{},lane_score_peak[4]{};
  errc search_problem{errc::none};uint64_t search_problem_offset{};
};
bool add(uint64_t& total,uint64_t value,error& err) noexcept {
  return checked_add(total,value,total)||fail(err,errc::overflow,0,"benchmark observation counter overflows");
}
bool search(const configuration& config,const graph& source,working_tree& main,memory_budget& controller,
    memory_budget& current_memory,lane_owner* owners,observations& out,error& err) noexcept {
  ogi::stop_source stop{};deadline_timer timer{};
  uint64_t deadline{};const auto started=clock_ns();
  if(!checked_add(started,config.seconds*1000000000ULL,deadline))return fail(err,errc::overflow,0,"benchmark deadline overflows");
  if(!timer.start(stop,deadline,err))return false;
  const auto finish=[&](bool okay) noexcept {
    out.search_ns=clock_ns()-started;out.deadline=stop.stop_requested()||clock_ns()>=deadline;
    timer.finish();if(!okay){out.search_problem=err.code;out.search_problem_offset=err.offset;}
    return okay;
  };
  sampling_executor executor{};auto began=clock_ns();
  if(!executor.initialize(config.workers,{.memory=&controller,.workers=config.workers,
      .aggregate_owned_bytes=aggregate_limit,.cancellation=stop.get_token()},err))return finish(false);
  buffer<radius_spr_candidate> candidates{controller};
  if(!candidates.resize(packet_capacity,err))return finish(false);
  out.runtime_ns=clock_ns()-began;
  while(!stop.stop_requested()&&clock_ns()<deadline){
    fprintf(stderr,"progress phase=before_sweep sweep=%llu elapsed=%.6f committed_score=%llu accepted=%llu\n",
      (unsigned long long)out.attempted_sweeps,double(clock_ns()-started)/1e9,
      (unsigned long long)out.committed_score,(unsigned long long)out.accepted);fflush(stderr);
    ++out.attempted_sweeps;uint64_t cap{};began=clock_ns();
    radius_spr_detail::lateral_cursor cursor{main,config.radius};radius_spr_detail::lateral_pair pair{};
    while(cursor.next(pair)){
      if(stop.stop_requested()||clock_ns()>=deadline)break;
      if(!checked_add(cap,1,cap))return finish(fail(err,errc::overflow,0,"benchmark unfiltered neighborhood upper bound overflows"));
    }
    out.enumeration_ns+=clock_ns()-began;
    if(!add(out.pairs_enumerated,cap,err))return finish(false);
    if(stop.stop_requested()||clock_ns()>=deadline)break;
    if(!cap){out.converged=true;break;}
    {
      graph current{};lane_scope retired{owners,config.workers};compact_snapshot_metrics compact{};
      began=clock_ns();const bool snapped=snapshot_working_tree_compact(main,current,options(&current_memory,&source),compact,err);
      out.compact_ns+=clock_ns()-began;if(!snapped)return finish(false);
      if(stop.stop_requested()||clock_ns()>=deadline)break;
      fprintf(stderr,"progress phase=before_scan sweep=%llu elapsed=%.6f pair_cap_unfiltered_upper_bound=%llu packet_capacity=%llu\n",
        (unsigned long long)(out.attempted_sweeps-1),double(clock_ns()-started)/1e9,
        (unsigned long long)cap,(unsigned long long)packet_capacity);fflush(stderr);
      radius_spr_parallel_lane lanes[4]{};for(size_t i=0;i<config.workers;++i)
        lanes[i]={.working=&owners[i].tree,.working_memory=&owners[i].work,.memory=&owners[i].score};
      radius_spr_rank rank{};radius_spr_ranked_packet_job packet{};auto& job=packet.scan;
      job.id=out.attempted_sweeps-1;job.source=&current;job.logical_work=&main;
      job.logical_score=out.committed_score;job.logical_ua_score=out.committed_ua;
      job.options=options(nullptr,&current);job.algorithm=algorithm();job.operation={config.radius,cap,working_fitch_scoring::affected_ancestors};
      job.max_moves=1;job.lanes=lanes;job.lane_count=config.workers;job.candidates=candidates.data();job.candidate_capacity=candidates.size();
      job.ranks=&rank;job.rank_capacity=1;job.trial_history=spr_trial_history::reuse_scratch;
      // Match larch2's exact-genome sibling-leaf SOURCE condensation; all taxa
      // and destinations remain. The unfiltered cursor count is a conservative
      // CAP upper bound; the native filtered counting pass reports actual pairs.
      job.source_policy=radius_spr_source_policy::identical_sibling_leaves;
      sampling_spr_batch_metrics batch{};began=clock_ns();const bool scanned=executor.run_radius_spr_ranked_packets(packet,batch,err);
      out.scan_ns+=clock_ns()-began;const auto& r=job.report.scan;
      if(!add(out.pairs_counted,r.pairs,err)||!add(out.invalid,r.invalid_pairs,err)||!add(out.scored,r.scored_pairs,err)||
         !add(out.profitable,r.profitable_pairs,err)||!add(out.ties,r.ties,err)||!add(out.worse,r.worse,err)||
         !add(out.queries,r.query_count,err)||!add(out.packets,packet.packets.attempted_packets,err)||
         !add(out.index_cells,r.index.baseline_node_site_cells,err)||!add(out.scratch_initializations,r.index.scratch_initialized_entries,err)||
         !add(out.scratch_resets,r.index.scratch_reset_entries,err))return finish(false);
      if(r.index.prepared)++out.index_builds;
      if(!scanned){
        // The API intentionally publishes no cross-packet rank on failure.
        // LAST packet scored records are diagnostic observations only.
        out.best_covers_all=false;
        uint64_t width=packet.packets.last_end>=packet.packets.last_begin?packet.packets.last_end-packet.packets.last_begin:0;
        if(width>candidates.size())width=candidates.size();
        for(uint64_t i=0;i<width;++i)if(candidates[size_t(i)].scored){++out.partial_last_packet_scored;
          if(candidates[size_t(i)].score<out.best_observed)out.best_observed=candidates[size_t(i)].score;}
        fprintf(stderr,"progress phase=incomplete_scan elapsed=%.6f committed_score=%llu best_available_score=%llu scored=%llu invalid=%llu\n",
          double(clock_ns()-started)/1e9,(unsigned long long)out.committed_score,(unsigned long long)out.best_observed,
          (unsigned long long)out.scored,(unsigned long long)out.invalid);fflush(stderr);
        if(stop.stop_requested()&&(job.status==sampling_job_status::cancelled||r.cancelled)){++out.cancelled_sweeps;break;}
        return finish(false);
      }
      ++out.complete_sweeps;
      if(r.baseline_score!=out.committed_score||r.baseline_ua_score!=out.committed_ua)
        return finish(fail(err,errc::invalid_graph,job.id,"common normalized/committed score disagrees with scan baseline"));
      if(!r.ranked_moves){out.converged=true;break;}
      if(rank.score<out.best_observed)out.best_observed=rank.score;
      if(stop.stop_requested()||clock_ns()>=deadline)break;
      if(rank.score>=out.committed_score)return finish(fail(err,errc::invalid_graph,job.id,"strict K1 rank is not improving"));
      radius_spr_detail::replay_result replay{};began=clock_ns();
      const bool applied=radius_spr_detail::replay(main,rank.src,rank.dst,job.id,replay,err,stop.get_token());
      out.replay_ns+=clock_ns()-began;
      if(!applied){if(stop.stop_requested()&&replay.cancelled)break;return finish(false);}
      if(!replay.committed)return finish(fail(err,errc::invalid_graph,job.id,"successful benchmark replay did not commit"));
      out.committed_score=rank.score;out.committed_ua=rank.ua_score;++out.accepted;
    }
    fprintf(stderr,"progress phase=completed_sweep sweeps=%llu elapsed=%.6f committed_score=%llu accepted=%llu scored=%llu\n",
      (unsigned long long)out.complete_sweeps,double(clock_ns()-started)/1e9,(unsigned long long)out.committed_score,
      (unsigned long long)out.accepted,(unsigned long long)out.scored);fflush(stderr);
  }
  // Cancellation is an expected timed-search outcome. No cancelled token is
  // passed into the later independent assignment/verification/file writer.
  err={};return finish(true);
}

bool run(const configuration& config,observations& out,error& err) noexcept {
  struct stat existing{};
  if(!lstat(config.output,&existing)||errno!=ENOENT)return fail(err,errc::io,0,"benchmark output must be a new path");
  memory_budget input_memory{256*mib},source_memory{4*gib},main_memory{2*gib},current_memory{4*gib};
  memory_budget controller{512*mib},output_memory{4*gib},writer{128*1024};
  lane_owner owners[4]{lane_owner{8*gib},lane_owner{2*gib},lane_owner{2*gib},lane_owner{2*gib}};
  bool okay{};
  {
    graph source{};auto began=clock_ns();
    {input_source input{};if(!input.open(config.input,{},input_memory,err)||!load_native(input.view(),options(&source_memory),source,err)||
        !finalize_graph(source,options(&source_memory),err))return false;}
    out.load_ns=clock_ns()-began;out.nodes=source.nodes.size();out.edges=source.edges.size();out.reference_bytes=source.reference_sequence.size;
    out.initial_records=source.mutations.size();
    for(uint64_t i=0;i<source.nodes.size();++i)out.leaves+=source.nodes[i].kind==node_kind::leaf;
    for(uint64_t i=0;i<source.edges.size();++i){if(!checked_add(out.initial_score,source.edges[i].mutation_count,out.initial_score))return fail(err,errc::overflow,i,"initial common score overflows");
      if(source.edges[i].parent==source.root&&!checked_add(out.initial_ua,source.edges[i].mutation_count,out.initial_ua))return fail(err,errc::overflow,i,"initial common UA score overflows");}
    out.committed_score=out.best_observed=out.initial_score;out.committed_ua=out.initial_ua;
    working_tree main{};began=clock_ns();if(!main.initialize(source,options(&main_memory,&source),err,{4096}))return false;
    out.working_ns=clock_ns()-began;
    began=clock_ns();okay=search(config,source,main,controller,current_memory,owners,out,err);
    // Include timer join and all search-local SOURCE/WORK/runtime retirement.
    out.search_ns=clock_ns()-began;
    const auto search_error=err;
    fprintf(stderr,"progress phase=final_assignment search_seconds=%.6f committed_score=%llu accepted=%llu\n",
      double(out.search_ns)/1e9,(unsigned long long)out.committed_score,(unsigned long long)out.accepted);fflush(stderr);
    graph assigned{};
    {
      graph projection{};working_fitch_job fit{};fit.input=&main;fit.memory=&output_memory;
      fit.options=options(&output_memory,&source);fit.algorithm=algorithm();fit.mode=working_fitch_mode::compact_snapshot;
      fit.projection=&projection;fit.output=&assigned;began=clock_ns();const bool fitted=run_working_fitch(fit);
      out.final_assign_ns=clock_ns()-began;
      if(!fitted){err=fit.problem;okay=false;}
      else{out.final_score=fit.score;out.final_ua=fit.ua_score;out.final_records=assigned.mutations.size();
        if(fit.score!=out.committed_score||fit.ua_score!=out.committed_ua||out.final_records!=fit.score){
          fail(err,errc::invalid_graph,0,"final independent Fitch disagrees with committed endpoint");okay=false;
        }else out.final_verified=true;
      }
    }
    if(out.final_verified){began=clock_ns();out.saved=save_native(assigned,config.output,writer,err);out.save_ns=clock_ns()-began;if(!out.saved)okay=false;}
    if(okay)err={};else if(err.code==errc::none)err=search_error;
  }
  out.source_peak=source_memory.peak();out.main_peak=main_memory.peak();out.current_peak=current_memory.peak();out.controller_peak=controller.peak();out.output_peak=output_memory.peak();
  out.all_current=input_memory.current()+source_memory.current()+main_memory.current()+current_memory.current()+controller.current()+output_memory.current()+writer.current();
  for(size_t i=0;i<4;++i){out.lane_work_peak[i]=owners[i].work.peak();out.lane_score_peak[i]=owners[i].score.peak();out.all_current+=owners[i].work.current()+owners[i].score.current();}
  if(out.all_current)return fail(err,errc::invalid_graph,out.all_current,"benchmark owners did not drain");
  return okay;
}
void print(const configuration& config,const observations& r,bool okay,const error& err) noexcept {
  const auto scalar=[](const char* key,uint64_t value){printf("%s\t%llu\n",key,(unsigned long long)value);};
  puts("schema\togi-phylo-strict-greedy-packet-spr-benchmark-v1");
  printf("status\t%s\n",okay?(r.converged?"converged":r.deadline?"deadline":"completed"):"error");
  puts("policy\tcomplete_radius_strict_K1_affected_ancestors_identical_sibling_leaf_sources_packet_reuse_scratch");
  puts("pair_cap_policy\tunfiltered_cursor_count_conservative_upper_bound_for_condensed_native_scan");
  puts("input_contract\texternally_common_fitch_normalized_native_TREE");
  puts("best_observed_scope\tcompleted_scans_and_diagnostic_LAST_packet_on_failure");
  scalar("workers",config.workers);scalar("radius",config.radius);scalar("requested_seconds",config.seconds);
  scalar("packet_capacity",packet_capacity);scalar("aggregate_limit_bytes",aggregate_limit);
  scalar("max_active_sites",algorithm().max_active_sites);scalar("max_node_site_work",algorithm().max_node_site_work);
#define VALUE(name) scalar(#name,r.name)
  VALUE(nodes);VALUE(edges);VALUE(leaves);VALUE(reference_bytes);VALUE(initial_records);VALUE(initial_score);VALUE(initial_ua);
  VALUE(committed_score);VALUE(committed_ua);VALUE(attempted_sweeps);VALUE(complete_sweeps);VALUE(cancelled_sweeps);VALUE(accepted);VALUE(pairs_enumerated);VALUE(pairs_counted);
  VALUE(invalid);VALUE(scored);VALUE(profitable);VALUE(ties);VALUE(worse);VALUE(queries);VALUE(packets);VALUE(best_observed);VALUE(best_covers_all);
  VALUE(partial_last_packet_scored);VALUE(index_builds);VALUE(index_cells);VALUE(scratch_initializations);VALUE(scratch_resets);
  VALUE(converged);VALUE(deadline);VALUE(saved);VALUE(final_verified);VALUE(final_score);VALUE(final_ua);VALUE(final_records);
  VALUE(load_ns);VALUE(working_ns);VALUE(runtime_ns);VALUE(search_ns);VALUE(compact_ns);VALUE(enumeration_ns);VALUE(scan_ns);VALUE(replay_ns);VALUE(final_assign_ns);VALUE(save_ns);
  VALUE(source_peak);VALUE(main_peak);VALUE(current_peak);VALUE(controller_peak);VALUE(output_peak);VALUE(all_current);
#undef VALUE
  scalar("search_problem",uint64_t(r.search_problem));scalar("search_problem_offset",r.search_problem_offset);
  scalar("problem",uint64_t(err.code));scalar("problem_offset",err.offset);printf("problem_message\t%s\n",err.message);
  for(unsigned i=0;i<config.workers;++i){char key[64]{};snprintf(key,sizeof key,"lane%u_work_peak_bytes",i);scalar(key,r.lane_work_peak[i]);snprintf(key,sizeof key,"lane%u_score_peak_bytes",i);scalar(key,r.lane_score_peak[i]);}
  rusage usage{};if(!getrusage(RUSAGE_SELF,&usage))scalar("process_peak_rss_kib",uint64_t(usage.ru_maxrss));
  fflush(stdout);
}
}
int main(int argc,char** argv){configuration config{};
  if(!arguments(argc,argv,config)){fprintf(stderr,"usage: benchmark_spr_larch3 [--seconds N] [--workers 1..4] [--radius N] --output NEW.pb INPUT.native.pb[.gz]\n");return 2;}
  observations result{};error err{};const bool okay=run(config,result,err);print(config,result,okay,err);return okay?0:1;
}
