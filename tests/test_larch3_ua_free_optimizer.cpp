#include "ua_free_optimizer_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace uo=ua_free_optimizer_test;
namespace fc=final_context_test;
namespace wr=weighted_radii_test;
namespace ac=all_collect_test;
namespace mt=minimum_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr auto exclude=mutation_record_root_policy::exclude_ua;
int failures{};
void check(bool v,int line) { if (!v) { fprintf(stderr,"UA-free optimizer science assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
larch3::workspace_options options(unsigned workers) {
  auto o=larch3_test::options(workers==1 ? storage_backend::chain : storage_backend::cdra,workers); o.aggregate_bytes=2048*mib; return o;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle g{}; larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e) && w.begin_merger("builder",g,h,r,e) && w.drop_graph(g,e);
}
larch3::automatic_round_options policy(bool counted,uint64_t iterations,bool profitable) {
  larch3::automatic_round_options p{}; p.root_policy=exclude; p.sample_seed=1979; p.max_iterations=iterations; p.patience=2;
  p.sampling_policy=counted ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges;
  p.source_bytes=p.initial_tree_bytes=32*mib; p.selection.switch_after=__UINT64_MAX__; p.selection.selection_seed=1979;
  p.selection.radius=2; p.selection.pair_cap=64; p.radii.max_stages=1; p.radii.refresh_whole=true;
  p.radii.refresh_seed=1979; p.radii.refresh_source_bytes=32*mib; p.radii.scoring.parsimony_coefficient=profitable;
  p.radii.scoring.novelty_coefficient=0; p.radii.scoring.delta_ceiling=-1; return p;
}
void retired(const larch3::resident_merger_auto_rounds_report& r,uint64_t count) {
  CHECK(!r.initial_source.current_bytes && !r.last.refresh_source.current_bytes && !r.last.last.common.controller.current_bytes);
  for (uint64_t i=0;i<count;++i) CHECK(!r.initial_trees[i].current_bytes && !r.last.last.common.extracted[i].current_bytes &&
    !r.last.last.common.working[i].current_bytes && !r.last.last.common.assigned[i].current_bytes && !r.last.last.query[i].current_bytes);
}
void factory(const larch3::resident_merger_auto_rounds_report& r,uint64_t count,unsigned workers,uint64_t nodes,uint64_t edges,
             uint64_t selected,uint64_t full,uint64_t optima,bool counted) {
  const auto& initial=r.initial; const auto& p=initial.preparation;
  CHECK(initial.complete && initial.count==count && initial.snapshot.nodes==nodes && initial.snapshot.edges==edges && initial.snapshot.validated &&
    p.prepared && p.root_policy==exclude && p.minimum_mutations==selected && p.minimum_mutations_including_ua==full &&
    p.dp_nodes==nodes && p.dp_edges==edges && p.payload_bytes==nodes*sizeof(uint64_t) && p.minimum_trees==(counted ? optima : 0) &&
    !initial.weight_preparation.attempted && !initial.rf_preparation.attempted);
  CHECK(initial.sampling.workers_used==workers && initial.sampling.submitted==count && initial.sampling.succeeded==count &&
    initial.assignment.submitted==count && initial.assignment.succeeded==count);
  for (uint64_t i=0;i<count;++i) CHECK(initial.rows[i].assigned && initial.rows[i].sample_status==sampling_job_status::succeeded &&
    !initial.rows[i].sampling.selected_rf_sum && !initial.rows[i].sampling.selected_edge_weight);
  retired(r,count);
}
bool science(const graph& g,bool profitable,bool refresh,memory_budget& scratch,error& e) {
  if (!refresh) return wr::science(g,uo::model(true,profitable,profitable),scratch,e);
  return ac::science(g,weighted_refresh_test::complete()) && validate_semantics(g,{.memory=&scratch},e) && validate_semantics_dense(g,{.memory=&scratch},e);
}
uint64_t source_free(larch3::workspace& w,larch3::merger_handle h,const char* saved,bool profitable,bool refresh,error& e) {
  static unsigned sequence{}; char unique[600]{}; snprintf(unique,sizeof unique,"%s.%u",saved,sequence++);
  larch3::object_handle out{},restored{}; larch3::resident_merger_prepared_publish_report p{}; larch3::resident_merger_retire_report retired{};
  if (!w.publish_merger_prepared("owned",h,out,p,e) || !w.retire_merger(h,retired,e)) { CHECK(false); return 0; }
  memory_budget scratch{16*mib},writer{8*mib}; const auto* g=w.graph_view(out,e); if (!g) { CHECK(false); return 0; }
  CHECK(science(*g,profitable,refresh,scratch,e)); sampling_consumer_metrics before{},after{}; native_save_metrics encoded{};
  if (!consume_graph(*g,before,e) || !w.save_graph(out,unique,writer,e,encoded) || !w.load("restored",unique,restored,e) || !w.drop_graph(out,e)) { CHECK(false); return 0; }
  g=w.graph_view(restored,e); if (!g) { CHECK(false); return 0; }
  CHECK(science(*g,profitable,refresh,scratch,e) && consume_graph(*g,after,e) && before.signature==after.signature && w.object_count()==1);
  CHECK(!unlink(unique)); return after.signature;
}
// With pc0, fresh Fitch alone adds the CAA star: selected5 stays distinct
// from raw8/6, fresh6 and the CURRENT full minimum7→6.
void pure(const char* path,const char* saved,bool counted,uint64_t count,unsigned workers,bool chunks,uint64_t& signature) {
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,options(workers)}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    auto p=policy(counted,4,false); larch3::automatic_run_options run{}; run.rounds=p; run.total_iterations=4;
    larch3::automatic_run_state state{}; uint64_t done{};
    do {
      larch3::resident_merger_auto_rounds_report normal{}; larch3::resident_merger_auto_chunk_report part{};
      if (chunks) { run.rounds.max_iterations=done ? 3 : 1; REQUIRE(w.collect_merger_auto_chunk(h,0,count,run,state,part,e)); }
      else REQUIRE(w.collect_merger_auto_rounds(h,0,count,p,normal,e));
      const auto& r=chunks ? part.work.rounds : normal;
      CHECK(r.completed && r.objective_observed && r.observed_pre_iteration_objective==5 && r.best_observed_objective==5);
      for (uint64_t i=0;i<r.completed_iterations;++i) {
        const auto global=done+i; const auto& t=r.iterations[i];
        CHECK(t.iteration==global && t.start==global*count && t.observed_pre_iteration_objective==5 && t.best_observed_objective==5 && t.idle_iterations==global);
        for (uint64_t row=0;row<count;++row) {
          constexpr uint64_t step=0x9e3779b97f4a7c15ULL;
          const auto word=mt::mix((1979^mt::mix(global*count+row+step))+step);
          const auto raw=global ? (word%2 ? 8u : 6u) : 8u;
          CHECK(t.initial_sampled_mutations[row]==raw && t.initial_score[row]==6 && t.initial_ua_score[row]==1);
        }
      }
      done+=r.completed_iterations; factory(r,count,workers,done>1 ? 8 : 7,done>1 ? 15 : 10,5,done>1 ? 6 : 7,done>1 ? 2 : 1,counted);
      CHECK(r.status.nodes==8 && r.status.edges==15 && r.merge.graphs_added==1+done*count);
      if (chunks) CHECK(part.after.next_iteration==done && part.after.best_observed_objective==5 && part.after.idle_iterations==done-1 && state.operation.rounds.root_policy==exclude);
      if (r.patience_triggered) { CHECK(done==3); if (chunks) CHECK(part.run_completed && part.after.terminal); break; }
      REQUIRE(chunks);
    } while (done<4);
    CHECK(done==3); signature=source_free(w,h,saved,false,false,e);
  }
  CHECK(!main.current());
}
byte_view text(const char* p) { return {reinterpret_cast<const uint8_t*>(p),strlen(p)}; }
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,unsigned workers,FILE* out,error& e) {
  if (out && fseek(out,0,SEEK_END)) return false;
  larch3::dispatch_result r{};
  if (!f.begin(text(command),e) || f.refine(workers,e)!=larch3::parse_status::ready || !f.dispatch(w,out,r,e)) {
    fprintf(stderr,"UA-free submission code=%u offset=%llu message=%s command=%s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command); return false; }
  return true;
}
bool find(FILE* out,const char* tag,uint64_t index,char (&line)[16384]) {
  if (fflush(out) || fseek(out,0,SEEK_SET)) return false; const auto n=strlen(tag);
  while (fgets(line,sizeof line,out)) { if (!strchr(line,'\n')) return false;
    if (!strncmp(line,tag,n) && line[n]==' ' && !index--) return true; } return false;
}
bool number(const char* line,const char* key,uint64_t expected) {
  char pattern[128]{}; snprintf(pattern,sizeof pattern," %s=",key); const auto* p=strstr(line,pattern); if (!p) return false; p+=strlen(pattern);
  if (*p<'0' || *p>'9') return false; char* end{}; const auto actual=strtoull(p,&end,10);
  return actual==expected && end>p && (!*end || *end==' ' || *end=='\n');
}
void paired(const char* path,const char* saved,bool counted,uint64_t count,unsigned workers,bool refresh) {
  memory_budget native_memory{64*mib},script_memory{64*mib},parse{16*mib}; error e{};
  larch3::resident_merger_auto_rounds_report native{}; uint64_t signature{}; const uint64_t start=refresh ? 11 : 0;
  {
    larch3::workspace w{native_memory,options(workers)}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    auto p=policy(counted,refresh ? 1 : 2,true); p.patience=4; p.radii.max_stages=refresh ? 2 : 1;
    REQUIRE(w.collect_merger_auto_rounds(h,start,count,p,native,e));
    factory(native,count,workers,refresh ? 11 : 10,refresh ? 12 : 21,refresh ? 5 : 3,refresh ? 5 : 4,1,counted);
    CHECK(native.iterations[0].observed_pre_iteration_objective==5 && native.iterations[0].initial_sampled_mutations[0]==(refresh ? 5u : 8u) &&
      native.iterations[0].initial_score[0]==(refresh ? 4u : 6u));
    if (refresh) CHECK(native.last.last_refresh.preparation.root_policy==exclude && native.last.last_refresh.preparation.minimum_mutations==3 &&
      native.last.last_refresh.preparation.minimum_mutations_including_ua==3 && native.observed_pre_iteration_objective==5);
    else CHECK(native.observed_pre_iteration_objective==3 && native.status.nodes==12 && native.status.edges==26);
    signature=source_free(w,h,saved,true,refresh,e);
  }
  {
    larch3::workspace w{script_memory,options(workers)}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    larch3::command_frontend f{parse}; char command[1024]{},row[16384]{};
    snprintf(command,sizeof command,"const unit=1048576;merger_optimize(builder,1979,%llu,%llu,sampling(minimum_ua_free%s,32*unit,32*unit),rounds(%u,4,%u,64,1));",
      static_cast<unsigned long long>(start),static_cast<unsigned long long>(count),counted ? "_uniform" : "",refresh ? 1 : 2,refresh ? 2 : 1);
    FILE* out=tmpfile(); REQUIRE(out); REQUIRE(submit(f,w,command,workers,out,e)); REQUIRE(find(out,"merger_optimize",0,row));
    CHECK(number(row,"root_policy",1) && number(row,"count",count) && number(row,"observed_pre_iteration_objective",refresh ? 5 : 3) &&
      number(row,"last_initial_minimum_mutations_including_ua",refresh ? 5 : 4));
    for (uint64_t i=0;i<native.completed_iterations;++i) {
      REQUIRE(find(out,"merger_optimize_iteration",i,row)); const auto& t=native.iterations[i];
      CHECK(number(row,"root_policy",1) && number(row,"start",t.start) && number(row,"observed_pre_iteration_objective",t.observed_pre_iteration_objective));
      for (uint64_t j=0;j<count;++j) { char key[64]{}; snprintf(key,sizeof key,"sampled_mutations_%llu",static_cast<unsigned long long>(j)); CHECK(number(row,key,t.initial_sampled_mutations[j]));
        snprintf(key,sizeof key,"fitch_score_%llu",static_cast<unsigned long long>(j)); CHECK(number(row,key,t.initial_score[j])); }
    }
    if (refresh) {
      REQUIRE(find(out,"merger_optimize",0,row)); CHECK(number(row,"last_refresh_minimum_mutations_including_ua",3));
      REQUIRE(find(out,"merger_optimize_refresh",0,row)); CHECK(number(row,"root_policy",1) && number(row,"minimum_mutations",3) && number(row,"minimum_mutations_including_ua",3));
    }
    fclose(out); CHECK(source_free(w,h,saved,true,refresh,e)==signature);
  }
  CHECK(!native_memory.current() && !script_memory.current() && !parse.current());
}
void session(const char* path,const char* saved,bool counted) {
  memory_budget main{64*mib},parse{16*mib}; error e{};
  {
    larch3::workspace w{main,options(4)}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); larch3::command_frontend f{parse};
    char command[1024]{},row[16384]{}; FILE* out=tmpfile(); REQUIRE(out);
    snprintf(command,sizeof command,"merger_optimize_begin(builder,1979,0,0,sampling(minimum_ua_free%s,33554432,33554432),rounds(5,2,1,64,0));merger_optimize_status(builder);",counted ? "_uniform" : "");
    REQUIRE(submit(f,w,command,4,out,e)); larch3::resident_merger_optimize_status_report status{}; REQUIRE(w.inspect_merger_automatic(h,status,e));
    CHECK(status.state.count==1 && status.state.operation.rounds.root_policy==exclude && status.state.progress.best_observed_objective==5);
    REQUIRE(find(out,"merger_optimize_begin",0,row)); CHECK(number(row,"root_policy",1) && number(row,"last_initial_minimum_mutations_including_ua",7));
    REQUIRE(submit(f,w,"merger_optimize_step(builder,1);merger_optimize_status(builder);",4,out,e));
    REQUIRE(w.inspect_merger_automatic(h,status,e)); CHECK(status.state.progress.next_iteration==2 && status.state.progress.best_observed_objective==3);
    REQUIRE(submit(f,w,"merger_optimize_step(builder,2);merger_optimize_status(builder);",4,out,e));
    REQUIRE(w.inspect_merger_automatic(h,status,e)); CHECK(status.state.progress.next_iteration==4 && status.state.progress.terminal && status.state.progress.patience_triggered &&
      status.state.operation.rounds.root_policy==exclude && status.state.progress.best_observed_objective==3);
    REQUIRE(find(out,"merger_optimize_step",0,row)); CHECK(number(row,"last_initial_minimum_mutations_including_ua",4));
    REQUIRE(find(out,"merger_optimize_step",1,row)); CHECK(number(row,"root_policy",1) && number(row,"last_initial_minimum_mutations_including_ua",3));
    for (uint64_t i=0;i<4;++i) { REQUIRE(find(out,"optimizer_iteration",i,row)); CHECK(number(row,"root_policy",1) && number(row,"pre_objective",i ? 3 : 5)); }
    fclose(out); CHECK(source_free(w,h,saved,true,false,e));
  }
  CHECK(!main.current() && !parse.current());
}
} // namespace
int main() {
  CHECK(uo::witness()); char directory[]="/tmp/ogi-ua-free-optimizer-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char paths[2][512]{},saved[512]{};
  for (unsigned i=0;i<2;++i) { snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i); memory_budget memory{32*mib},writer{8*mib}; graph g{}; error e{};
    const bool ready=i ? ac::ct::emit(g,{.memory=&memory},e) : fc::emit(uo::model(false),g,{.memory=&memory},e); if (!ready || !save_native(g,paths[i],writer,e)) return 1; }
  snprintf(saved,sizeof saved,"%s/owned.pb",directory);
  uint64_t mono{},chunks{};
  pure(paths[0],saved,false,1,1,false,mono); pure(paths[0],saved,false,1,1,true,chunks); CHECK(mono==chunks);
  pure(paths[0],saved,true,4,4,false,mono); pure(paths[0],saved,true,4,4,true,chunks); CHECK(mono==chunks);
  paired(paths[0],saved,false,2,1,false); paired(paths[0],saved,true,3,4,false);
  paired(paths[1],saved,false,1,1,true); paired(paths[1],saved,true,4,4,true);
  session(paths[0],saved,false); session(paths[0],saved,true);
  for (const auto* path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory)); return failures ? 1 : 0;
}
