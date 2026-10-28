#include "final_context_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,huge_ms=18446744073709ULL,huge_ns=18446744073709000000ULL;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"scan budget assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr,const graph* source=nullptr){load_options out{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return out;}
fc::model fixture(){fc::model out{};out.nodes=18;fc::add(out,0,1,0,-0.0f);fc::add(out,1,2,0,2);fc::add(out,1,3,1,3);
  for(unsigned n=4;n<18;++n){out.name[n]=uint8_t('a'+n-4);for(unsigned p=0;p<3;++p)out.state[n][p]=uint8_t(n<6);fc::add(out,n<10?2:3,n,n<10?n-4:n-10,float(n));}return out;}
struct bank{memory_budget work[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}},score[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate pairs[32]{};radius_spr_rank rank{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};}
  radius_spr_ranked_packet_job job(const graph& source,unsigned workers,uint64_t rows=1){radius_spr_ranked_packet_job out{};auto& scan=out.scan;scan.source=&source;scan.options=options(nullptr,&source);
    scan.algorithm={2,8,1000000};scan.algorithm.support_cache_rows=rows;scan.operation={2,128,working_fitch_scoring::affected_ancestors};scan.max_moves=1;scan.lanes=lanes;scan.lane_count=workers;
    scan.candidates=pairs;scan.candidate_capacity=32;scan.ranks=&rank;scan.rank_capacity=1;scan.trial_history=spr_trial_history::reuse_scratch;return out;}
};
void winner(const radius_spr_rank& rank){CHECK(rank.candidate_index==16&&rank.src==4&&rank.dst==5&&rank.lca==2&&rank.score==3&&!rank.ua_score);}
void joined(const bank& b,unsigned workers){for(unsigned i=0;i<workers;++i)CHECK(!b.score[i].current()&&!b.score[i].scratch_current()&&!b.trees[i].trial_pending()&&!b.trees[i].metrics.trial_committed);}
void native(){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};REQUIRE(fc::emit(fixture(),source,options(&source_memory),e));rt::model model{};
  rt::pair oracle[rt::pair_capacity]{};size_t count{};REQUIRE(model.initialize(source)&&model.enumerate(2,oracle,count));CHECK(count==116&&oracle[16].score==3&&!oracle[16].ua);
  fitch_test::frozen frozen{source};sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
  {bank b{};auto job=b.job(source,1,0);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_ranked_packets(job,batch,e));winner(b.rank);
    CHECK(job.scan.report.scan.complete&&job.scan.report.scan.scored_pairs==114&&!job.checkpoint.attempted&&!job.checkpoint.max_scan_ns&&!job.checkpoint.budget_exhausted);joined(b,1);}
  // Omitted and explicit zero preserve the finite completed-packet contract.
  for(unsigned explicit_zero=0;explicit_zero<2;++explicit_zero){bank b{};auto job=b.job(source,1);sampling_spr_batch_metrics batch{};
    REQUIRE(explicit_zero?executor.run_radius_spr_ranked_prefix(job,1,batch,e,0):executor.run_radius_spr_ranked_prefix(job,1,batch,e));const auto& c=job.checkpoint;
    winner(c.best);CHECK(c.available&&c.prefix_limited&&!c.neighborhood_complete&&!c.budget_exhausted&&!c.max_scan_ns&&c.max_completed_packets==1&&c.completed_packets==1&&
      c.scored_pairs==30&&c.scan_elapsed_ns==job.scan.report.scan.total_ns&&!job.scan.report.scan.ranked_moves);joined(b,1);}
  {bank b{};auto job=b.job(source,4);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_ranked_prefix(job,0,batch,e,__UINT64_MAX__));const auto& c=job.checkpoint;
    winner(c.best);winner(b.rank);CHECK(c.available&&!c.prefix_limited&&c.neighborhood_complete&&!c.budget_exhausted&&!c.max_completed_packets&&c.max_scan_ns==__UINT64_MAX__&&
      c.completed_packets==4&&c.counted_pairs==116&&c.scored_pairs==114&&job.scan.report.scan.complete&&!job.scan.report.scan.incomplete&&c.scan_elapsed_ns==job.scan.report.scan.total_ns);joined(b,4);}
  {bank b{};auto job=b.job(source,1);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_ranked_prefix(job,0,batch,e,1));const auto& c=job.checkpoint;
    CHECK(job.scan.status==sampling_job_status::succeeded&&c.attempted&&!c.available&&c.prefix_limited&&!c.neighborhood_complete&&c.budget_exhausted&&!c.cancelled&&c.max_scan_ns==1&&
      c.scan_elapsed_ns>=c.max_scan_ns&&c.scan_elapsed_ns==job.scan.report.scan.total_ns&&!c.completed_packets&&c.counted_pairs==116&&!c.scored_pairs&&c.baseline_score==6&&!c.baseline_ua_score&&
      !job.packets.attempted_packets&&!job.packets.completed_packets&&job.packets.enumeration_complete&&!batch.started&&!batch.submitted&&job.scan.report.scan.query_count==1&&
      job.scan.report.scan.incomplete&&!job.scan.report.scan.complete&&!job.scan.report.scan.ranked_moves&&b.rank.candidate_index==spr_no_id);joined(b,1);}
  CHECK(frozen.unchanged(source));
}
void empty_completion(){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};fc::model m{};m.nodes=2;m.name[1]='a';m.state[1][0]=1;fc::add(m,0,1,0,-0.0f);
  REQUIRE(fc::emit(m,source,options(&source_memory),e));rt::model independent{};rt::pair pairs[rt::pair_capacity]{};size_t count{};REQUIRE(independent.initialize(source)&&independent.enumerate(2,pairs,count));CHECK(!count);
  sampling_executor executor{};REQUIRE(executor.initialize(1,{.memory=&controller,.workers=1,.aggregate_owned_bytes=128*mib},e));bank b{};auto job=b.job(source,1,0);sampling_spr_batch_metrics batch{};
  REQUIRE(executor.run_radius_spr_ranked_prefix(job,0,batch,e,1));const auto& c=job.checkpoint;CHECK(c.attempted&&!c.available&&!c.prefix_limited&&c.neighborhood_complete&&!c.budget_exhausted&&
    c.max_scan_ns==1&&c.scan_elapsed_ns>=1&&!c.counted_pairs&&!c.scored_pairs&&!c.completed_packets&&c.baseline_score==1&&c.baseline_ua_score==1&&job.scan.report.scan.complete&&!job.scan.report.scan.incomplete&&!batch.started);joined(b,1);
}
bool payload(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);return same;}
bool detached(const graph& g,const rt::model& m,bool ids=true){uint64_t total{},ua{},dense{},map[rt::capacity]{};int32_t assigned[rt::capacity][3]{};
  if(!m.score(total,ua,assigned)||total!=3||ua||g.nodes.size()!=19||g.edges.size()!=18||g.mutations.size()!=3||g.alleles.size()!=3||g.samples.size()!=14)return false;
  for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){map[n]=dense;const auto& out=g.nodes[dense];if(out.kind!=m.nodes[n].kind||(ids&&out.source_id!=int64_t(n)))return false;
    for(unsigned p=0;p<3;++p)if(fitch_test::base(g,dense,int32_t(p+1))!=assigned[n][p])return false;if(n>=4&&n<18){if(out.sample_count!=1)return false;const auto name=g.samples[out.samples_begin];
      if(name.size!=1||g.strings[name.offset]!=uint8_t('a'+n-4))return false;}++dense;}
  uint64_t edge{};for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active)for(uint64_t c=0;c<m.nodes[n].degree;++c){const auto child=m.nodes[n].children[c],old=m.nodes[child].incoming;const auto& out=g.edges[edge++];
    if(out.parent!=map[n]||out.child!=map[child]||out.clade!=c||(ids&&out.source_id!=int64_t(old))||memcmp(&out.weight,&m.edges[old].weight,4))return false;uint64_t changes{};
    for(unsigned p=0;p<3;++p)if(assigned[n][p]!=assigned[child][p]){if(changes>=out.mutation_count)return false;const auto& mutation=g.mutations[out.mutation_begin+changes++];
      if(mutation.position!=int32_t(p+1)||mutation.parent!=assigned[n][p]||mutation.allele_count!=1||g.alleles[mutation.alleles_begin]!=assigned[child][p])return false;}if(changes!=out.mutation_count)return false;
  }return edge==g.edges.size();}
bool field(const char* response,const char* key,uint64_t wanted){char needle[96]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(response,needle);if(!at)return false;char* end{};
  const auto actual=strtoull(at+strlen(needle),&end,10);return end>at+strlen(needle)&&(*end==' '||*end=='\n'||!*end)&&actual==wanted;}
void resident(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib},scratch{16*mib},writer{8*mib};error e{};auto settings=larch3_test::options(storage_backend::cdra,4);
  settings.radius_scoring=working_fitch_scoring::affected_ancestors;settings.max_search_leaves=16;settings.aggregate_bytes=512*mib;
  {larch3::workspace workspace{main,settings};larch3::command_frontend front{parse};larch3::object_handle source{},outputs[2]{};REQUIRE(workspace.load("source",path,source,e));const auto* input=workspace.graph_view(source,e);REQUIRE(input);
    rt::model model{};REQUIRE(model.initialize(*input));model.apply(4,5);fitch_test::frozen frozen{*input};larch3::resident_spr_checkpoint_report report{};
    REQUIRE(workspace.spr_checkpoint("typed",source,{2,128,32,0,1,huge_ns},outputs[0],report,e));winner(report.checkpoint.best);CHECK(report.checkpoint.neighborhood_complete&&!report.checkpoint.budget_exhausted&&
      report.checkpoint.max_scan_ns==huge_ns&&!report.checkpoint.max_completed_packets&&report.checkpoint.completed_packets==4&&report.checkpoint.scored_pairs==114&&report.verified&&report.published&&
      report.assignment.score==3&&!report.assignment.ua_score&&!report.controller.current_bytes&&!report.main_working.current_bytes);
    FILE* response=tmpfile();REQUIRE(response);char command[160]{};snprintf(command,sizeof command,"spr_checkpoint(authored,source,2,128,32,0,1,%llu);",(unsigned long long)huge_ms);larch3::dispatch_result dispatched{};
    REQUIRE(front.begin({reinterpret_cast<const uint8_t*>(command),strlen(command)},e)&&front.refine(4,e)==larch3::parse_status::ready&&front.dispatch(workspace,response,dispatched,e));REQUIRE(!fflush(response)&&!fseek(response,0,SEEK_SET));
    char bytes[8192]{};const auto size=fread(bytes,1,sizeof(bytes)-1,response);CHECK(!ferror(response)&&size<sizeof(bytes)-1);CHECK(!fclose(response));
    CHECK(dispatched.committed_commands==1&&field(bytes,"max_scan_ns",huge_ns)&&field(bytes,"budget_exhausted",0)&&field(bytes,"max_completed_packets",0)&&field(bytes,"completed_packets",4)&&
      field(bytes,"neighborhood_complete",1)&&field(bytes,"prefix_limited",0)&&field(bytes,"scored_pairs",114)&&field(bytes,"best_index",16)&&field(bytes,"verified_score",3)&&field(bytes,"published",1));
    REQUIRE(workspace.lookup("authored",outputs[1],e));for(auto output:outputs){const auto* value=workspace.graph_view(output,e);REQUIRE(value);CHECK(rt::exact_output(*input,model,*value)&&payload(frozen,*input));}REQUIRE(workspace.drop_graph(source,e));
    for(unsigned i=0;i<2;++i){const auto* value=workspace.graph_view(outputs[i],e);REQUIRE(value);CHECK(detached(*value,model)&&validate_semantics(*value,options(&scratch,value),e)&&validate_semantics_dense(*value,options(&scratch,value),e));
      char saved[512]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,i);native_save_metrics metrics{};REQUIRE(workspace.save_graph(outputs[i],saved,writer,e,metrics));larch3::object_handle reloaded{};char name[32]{};
      snprintf(name,sizeof name,"reload%u",i);REQUIRE(workspace.load(name,saved,reloaded,e));const auto* roundtrip=workspace.graph_view(reloaded,e);REQUIRE(roundtrip);CHECK(detached(*roundtrip,model,false));REQUIRE(workspace.drop_graph(reloaded,e));CHECK(!unlink(saved));}
  }CHECK(!main.current()&&!parse.current()&&!scratch.current()&&!writer.current());}
} // namespace
int main(){native();empty_completion();char directory[]="/tmp/ogi-scan-budget-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{16*mib},writer{8*mib};graph source{};error e{};if(!fc::emit(fixture(),source,options(&memory),e)||!save_native(source,path,writer,e))return 1;}resident(path,directory);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("soft scan budgets retain finite controls, observe pre-packet expiry, prefer full completion and publish exact verified owned outputs");return failures?1:0;}
