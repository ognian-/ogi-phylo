#include "rf_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace rf=rf_sampling_test;
namespace fc=final_context_test;
namespace wr=weighted_radii_test;
namespace ac=all_collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr const char* modes[]{"rf_minsum","rf_minsum_uniform","rf_maxsum","rf_maxsum_uniform"};
int failures{};
void check(bool v,int line) { if (!v) { fprintf(stderr,"RF grammar science assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
byte_view text(const char* p) { return {reinterpret_cast<const uint8_t*>(p),strlen(p)}; }
larch3::workspace_options options(unsigned workers) {
  auto o=larch3_test::options(workers==1 ? storage_backend::chain : storage_backend::cdra,workers); o.aggregate_bytes=2048*mib; return o;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,error& e) {
  larch3::object_handle g{}; larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e) && w.begin_merger("builder",g,merger,r,e) && w.drop_graph(g,e);
}
bool submit(larch3::command_frontend& front,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e) {
  larch3::dispatch_result r{};
  if (!front.begin(text(command),e) || front.refine(workers,e)!=larch3::parse_status::ready || !front.dispatch(w,output,r,e)) {
    fprintf(stderr,"RF grammar submission failed: code=%u offset=%llu message=%s command=%s\n",unsigned(e.code),
      static_cast<unsigned long long>(e.offset),e.message,command); return false;
  }
  return true;
}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]) {
  if (fflush(f) || fseek(f,0,SEEK_SET)) return false; const auto n=strlen(tag);
  while (fgets(line,sizeof line,f)) { if (!strchr(line,'\n')) return false;
    if (!strncmp(line,tag,n) && line[n]==' ' && !ordinal--) return true; } return false;
}
const char* value(const char* line,const char* key) {
  char pattern[128]{}; snprintf(pattern,sizeof pattern," %s=",key); const auto* found=strstr(line,pattern);
  return found ? found+strlen(pattern) : nullptr;
}
bool number(const char* line,const char* key,uint64_t expected) {
  const auto* p=value(line,key); if (!p || *p<'0' || *p>'9') return false; char* end{}; const auto actual=strtoull(p,&end,10);
  return actual==expected && end>p && (!*end || *end==' ' || *end=='\n');
}
bool signed_number(const char* line,const char* key,int64_t expected) {
  const auto* p=value(line,key); if (!p || (*p!='-' && (*p<'0' || *p>'9'))) return false; char* end{}; const auto actual=strtoll(p,&end,10);
  return actual==expected && end>p && (!*end || *end==' ' || *end=='\n');
}
void objective(const char* row,int64_t actual,int64_t best) {
  CHECK(signed_number(row,"observed_sampled_rf_sum",actual) && signed_number(row,"best_sampled_rf_sum",best) &&
    !value(row,"observed_sampled_edge_weight") && !value(row,"best_sampled_edge_weight"));
}
bool science(const graph& g,bool refresh,bool maximum,memory_budget& scratch,error& e) {
  if (!refresh) return wr::science(g,rf::enriched(),scratch,e);
  const auto expected=maximum ? weighted_refresh_test::complete() : wr::fixed_expected(2);
  return ac::science(g,expected) && validate_semantics(g,{.memory=&scratch},e) && validate_semantics_dense(g,{.memory=&scratch},e);
}
uint64_t snapshot(larch3::workspace& w,larch3::merger_handle merger,bool refresh,bool maximum,error& e) {
  larch3::object_handle g{}; larch3::resident_merger_prepared_publish_report p{}; larch3::resident_merger_retire_report retired{};
  if (!w.publish_merger_prepared("owned",merger,g,p,e) || !w.retire_merger(merger,retired,e)) { CHECK(false); return 0; }
  memory_budget scratch{16*mib}; const auto* output=w.graph_view(g,e); if (!output) { CHECK(false); return 0; }
  CHECK(science(*output,refresh,maximum,scratch,e)); sampling_consumer_metrics c{}; CHECK(consume_graph(*output,c,e)); return c.signature;
}
uint64_t source_free(larch3::workspace& w,larch3::command_frontend& front,const char* path,unsigned workers,bool refresh,bool maximum,error& e) {
  static unsigned sequence{}; char unique[600]{},command[2048]{};
  snprintf(unique,sizeof unique,"%s.%u",path,sequence++);
  snprintf(command,sizeof command,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",unique,unique);
  if (!submit(front,w,command,workers,nullptr,e)) { CHECK(false); return 0; }
  larch3::object_handle g{}; if (!w.lookup("restored",g,e)) { CHECK(false); return 0; }
  const auto* output=w.graph_view(g,e); if (!output) { CHECK(false); return 0; }
  memory_budget scratch{16*mib}; CHECK(science(*output,refresh,maximum,scratch,e)); sampling_consumer_metrics c{};
  CHECK(consume_graph(*output,c,e) && w.object_count()==1 && !unlink(unique)); return c.signature;
}
larch3::automatic_round_options typed_policy(unsigned mode,uint64_t iterations,uint64_t stages) {
  larch3::automatic_round_options p{}; p.sample_seed=1979; p.max_iterations=iterations; p.patience=4;
  p.sampling_domain=mode>=2 ? tree_sampling_domain::maximum_rf_sum : tree_sampling_domain::minimum_rf_sum;
  p.sampling_policy=mode%2 ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges;
  p.source_bytes=p.initial_tree_bytes=32*mib; p.selection.switch_after=__UINT64_MAX__; p.selection.selection_seed=1979;
  p.selection.radius=2; p.selection.pair_cap=64; p.radii.max_stages=stages; p.radii.refresh_whole=true;
  p.radii.refresh_seed=1979; p.radii.refresh_source_bytes=32*mib; p.radii.scoring.delta_ceiling=-1; p.radii.scoring.max_moves=1;
  return p;
}
// Both the typed and authored surfaces must agree with the independent literal
// union, not merely with one another's diagnostic fingerprint.
void paired(const char* path,const char* saved,unsigned mode,uint64_t count,unsigned workers,bool refresh) {
  const bool maximum=mode>=2,counted=mode%2; const uint64_t start=refresh ? 11 : 0,iterations=refresh ? 1 : 2;
  memory_budget native_memory{64*mib},script_memory{64*mib},parse{16*mib}; error e{};
  larch3::resident_merger_auto_rounds_report native{}; uint64_t expected_signature{};
  {
    larch3::workspace w{native_memory,options(workers)}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,e));
    auto p=typed_policy(mode,iterations,refresh ? 2 : 1); REQUIRE(w.collect_merger_auto_rounds(merger,start,count,p,native,e));
    CHECK(native.completed_iterations==iterations && native.observed_sampled_rf_sum==(refresh ? 0 : maximum ? 8 : 4) &&
      native.initial.rf_preparation.prepared && !native.initial.preparation.attempted && !native.initial.weight_preparation.attempted);
    expected_signature=snapshot(w,merger,refresh,maximum,e);
  }
  CHECK(!native_memory.current());
  {
    larch3::workspace w{script_memory,options(workers)}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,e));
    larch3::command_frontend front{parse}; char command[1024]{};
    snprintf(command,sizeof command,"const unit=1048576;merger_optimize(builder,1900+79,%llu,%llu,sampling(%s,(16+16)*unit,32*unit),rounds(%llu,4,%llu,8*(4+4),1));",
      static_cast<unsigned long long>(start),static_cast<unsigned long long>(count),modes[mode],
      static_cast<unsigned long long>(iterations),static_cast<unsigned long long>(refresh ? 2 : 1));
    FILE* output=tmpfile(); REQUIRE(output); REQUIRE(submit(front,w,command,workers,output,e)); char row[16384]{};
    REQUIRE(find(output,"merger_optimize",0,row)); objective(row,native.observed_sampled_rf_sum,native.best_sampled_rf_sum);
    CHECK(number(row,"count",count) && number(row,"completed_iterations",iterations) &&
      number(row,"sampling_domain",uint64_t(native.operation.sampling_domain)) && number(row,"sampling_policy",uint64_t(counted)) &&
      number(row,"last_initial_prepared",0) && number(row,"last_initial_rf_prepared",1) && !value(row,"observed_rf_sample_id"));
    const auto& p=native.initial.rf_preparation;
    CHECK(number(row,"last_initial_rf_represented_trees",p.represented_trees) && number(row,"last_initial_rf_optimal_trees",p.optimal_trees) &&
      signed_number(row,"last_initial_strict_optimal_rf_sum",p.optimal_sum) && signed_number(row,"last_initial_rf_shift_sum",p.shift_sum) &&
      signed_number(row,"last_initial_rf_optimal_unshifted_sum",p.optimal_unshifted_sum));
    for (uint64_t i=0;i<iterations;++i) {
      REQUIRE(find(output,"merger_optimize_iteration",i,row)); const auto& t=native.iterations[i]; objective(row,t.observed_sampled_rf_sum,t.best_sampled_rf_sum);
      CHECK(number(row,"iteration",i) && number(row,"start",t.start) && number(row,"observed_rf_sample_id",t.start) &&
        number(row,"observed_pre_iteration_objective",0) && number(row,"best_observed_objective",0) && number(row,"idle_iterations",t.idle_iterations));
      for (uint64_t j=0;j<count;++j) { char key[64]{}; snprintf(key,sizeof key,"sampled_mutations_%llu",static_cast<unsigned long long>(j));
        CHECK(number(row,key,t.initial_sampled_mutations[j])); snprintf(key,sizeof key,"fitch_score_%llu",static_cast<unsigned long long>(j)); CHECK(number(row,key,t.initial_score[j])); }
    }
    for (uint64_t i=0;i<count;++i) {
      REQUIRE(find(output,"merger_optimize_initial",i,row)); CHECK(number(row,"id",native.initial.rows[i].id) &&
        signed_number(row,"sampled_rf_sum",native.initial.rows[i].sampling.selected_rf_sum) &&
        number(row,"sampled_mutations",native.initial.rows[i].sampling.selected_mutations) && number(row,"fitch_score",native.initial.rows[i].score));
    }
    if (refresh) {
      REQUIRE(find(output,"merger_optimize",0,row)); const auto& p=native.last.last_refresh.rf_preparation;
      CHECK(number(row,"refresh_completed",1) && signed_number(row,"last_refresh_strict_optimal_rf_sum",maximum ? 6 : 2) &&
        signed_number(row,"last_refresh_rf_shift_sum",36) && signed_number(row,"last_refresh_rf_optimal_unshifted_sum",maximum ? -30 : -34) &&
        number(row,"last_refresh_rf_represented_trees",4) && number(row,"last_refresh_rf_optimal_trees",p.optimal_trees));
      REQUIRE(find(output,"merger_optimize_refresh_input",0,row)); CHECK(number(row,"id",12) && signed_number(row,"sampled_rf_sum",maximum ? 6 : 2));
    }
    fclose(output); CHECK(source_free(w,front,saved,workers,refresh,maximum,e)==expected_signature);
  }
  CHECK(!script_memory.current() && !parse.current());
}
void session(const char* path,const char* saved,unsigned mode,unsigned workers) {
  const bool maximum=mode>=2; memory_budget main{64*mib},parse{16*mib}; error e{};
  {
    larch3::workspace w{main,options(workers)}; larch3::merger_handle merger{}; REQUIRE(open(w,path,merger,e));
    larch3::command_frontend front{parse}; FILE* output=tmpfile(); REQUIRE(output); char command[1024]{},row[16384]{};
    snprintf(command,sizeof command,"merger_optimize_begin(builder,1979,0,0,sampling(%s,33554432,33554432),rounds(3,4,1,64,0));merger_optimize_status(builder);",modes[mode]);
    REQUIRE(submit(front,w,command,workers,output,e)); larch3::resident_merger_optimize_status_report status{};
    REQUIRE(w.inspect_merger_automatic(merger,status,e)); CHECK(status.state.count==1 && status.state.progress.next_iteration==1 &&
      status.state.progress.observed_sampled_rf_sum==4 && status.state.operation.rounds.sampling_policy==(mode%2 ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges));
    REQUIRE(submit(front,w,"merger_optimize_step(builder,1+1);merger_optimize_status(builder);",workers,output,e));
    REQUIRE(w.inspect_merger_automatic(merger,status,e)); CHECK(status.state.progress.next_iteration==3 && status.state.progress.terminal &&
      status.state.progress.observed_sampled_rf_sum==(maximum ? 8 : 4) && status.state.progress.best_sampled_rf_sum==(maximum ? 8 : 4));
    REQUIRE(find(output,"merger_optimize_begin",0,row)); objective(row,4,4);
    CHECK(signed_number(row,"last_initial_row0_sampled_rf_sum",4) && !value(row,"observed_rf_sample_id"));
    REQUIRE(find(output,"merger_optimize_step",0,row)); objective(row,maximum ? 8 : 4,maximum ? 8 : 4);
    CHECK(signed_number(row,"last_initial_row0_sampled_rf_sum",maximum ? 8 : 4) && !value(row,"observed_rf_sample_id"));
    REQUIRE(find(output,"merger_optimize_status",1,row)); CHECK(number(row,"count",1) && !value(row,"observed_rf_sample_id"));
    REQUIRE(find(output,"optimizer_progress",3,row)); objective(row,maximum ? 8 : 4,maximum ? 8 : 4);
    for (uint64_t i=0;i<3;++i) {
      REQUIRE(find(output,"optimizer_iteration",i,row)); const auto natural=maximum && i ? 8 : 4; objective(row,natural,natural);
      CHECK(number(row,"iteration",i) && number(row,"start",i) && number(row,"observed_rf_sample_id",i) &&
        number(row,"pre_objective",0) && number(row,"best_objective",0));
    }
    // A fresh begin uses a proper two-tip fragment, while its signed
    // observation remains the original whole CURRENT's4/8.
    // Earlier find() calls read the update stream; capture this new command
    // separately rather than switching that stream back to writing mid-file.
    fclose(output); output=tmpfile(); REQUIRE(output);
    snprintf(command,sizeof command,"merger_optimize_begin(builder,1979,0,2,sampling(%s,33554432,33554432),rounds(1,1,2,64,2));",modes[mode]);
    REQUIRE(submit(front,w,command,workers,output,e));
    REQUIRE(find(output,"merger_optimize_begin",0,row));
    objective(row,maximum ? 8 : 4,maximum ? 8 : 4); CHECK(number(row,"last_proper",1) && number(row,"last_selected_leaves",2));
    fclose(output); CHECK(source_free(w,front,saved,workers,false,maximum,e));
  }
  CHECK(!main.current() && !parse.current());
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-rf-grammar-XXXXXX"; if (!mkdtemp(directory)) return 1; char paths[2][512]{},saved[512]{};
  for (unsigned i=0;i<2;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i); memory_budget memory{32*mib},writer{8*mib}; graph g{}; error e{};
    const bool emitted=i ? ac::ct::emit(g,{.memory=&memory},e) : rf::emit(rf::two(),g,{.memory=&memory},e);
    if (!emitted || !save_native(g,paths[i],writer,e)) return 1;
  }
  snprintf(saved,sizeof saved,"%s/owned.pb",directory);
  for (unsigned mode=0;mode<4;++mode) paired(paths[0],saved,mode,mode+1,mode%2 ? 4 : 1,false);
  paired(paths[1],saved,0,1,1,true); paired(paths[1],saved,3,1,4,true);
  session(paths[0],saved,0,1); session(paths[0],saved,3,4);
  for (const auto* path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory)); return failures ? 1 : 0;
}
