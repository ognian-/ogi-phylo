#include "final_context_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace fc=final_context_test;
namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"cached checkpoint assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr,const graph* source=nullptr){load_options out{.memory=memory,.storage=storage_backend::cdra,
  .genomes=genome_mode::shared,.force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};
  if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return out;}
fc::model fixture(){fc::model out{};out.nodes=10;fc::add(out,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){const auto n=2+i;
  out.name[n]=uint8_t('a'+i);out.state[n][0]=uint8_t(i/2);out.state[n][1]=1;out.state[n][2]=uint8_t(i==7);fc::add(out,1,n,i,float(n));}return out;}
bool payload(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);return same;}
void witness(const radius_spr_ranked_checkpoint& c){CHECK(c.attempted&&c.available&&c.prefix_limited&&!c.neighborhood_complete&&!c.cancelled&&c.max_completed_packets==4&&
  c.completed_packets==4&&c.counted_pairs==56&&c.scored_pairs==20&&c.baseline_score==8&&c.baseline_ua_score==1&&c.best.candidate_index==16&&
  c.best.src==4&&c.best.dst==5&&c.best.lca==1&&c.best.score==7&&c.best.ua_score==1);}
void costs(const working_fitch_index_metrics& m,bool cached){CHECK(m.prepared&&m.active_nodes==10&&m.active_sites==3&&m.mask_cells==30&&m.mask_bytes>=30&&m.queries==20&&
  m.node_site_cells==180&&m.edge_site_cells==(cached?360u:600u)&&m.support_cache_rows==uint64_t(cached)&&m.support_cache_bytes==(cached?104u:0u)&&
  m.support_cache_build_cells==(cached?3u:0u)&&m.support_cache_query_cells==(cached?60u:0u)&&m.support_cache_delta_cells==(cached?180u:0u));}
struct bank {memory_budget work[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}},
  score[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate pairs[5]{};radius_spr_rank rank{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};}
};
void native(unsigned workers){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};REQUIRE(fc::emit(fixture(),source,options(&source_memory),e));
  rt::model model{};rt::pair expected[rt::pair_capacity]{};size_t count{};REQUIRE(model.initialize(source)&&model.enumerate(2,expected,count));CHECK(count==56&&source.mutations.size()==15);
  for(unsigned i=0;i<20;++i)CHECK(expected[i].valid&&expected[i].score==(i==16?7u:8u));CHECK(expected[16].src==4&&expected[16].dst==5&&expected[16].ua==1);
  fitch_test::frozen frozen{source};sampling_executor executor{};REQUIRE(executor.initialize(workers,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=256*mib},e));
  for(unsigned mode=0;mode<3;++mode){bank b{};radius_spr_ranked_packet_job job{};auto& scan=job.scan;scan.source=&source;scan.options=options(nullptr,&source);scan.algorithm={2,8,1000000};
    scan.algorithm.support_cache_rows=mode==2?1:0;scan.operation={2,56,mode?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree};scan.max_moves=1;
    scan.lanes=b.lanes;scan.lane_count=workers;scan.candidates=b.pairs;scan.candidate_capacity=5;scan.ranks=&b.rank;scan.rank_capacity=1;scan.trial_history=spr_trial_history::reuse_scratch;
    sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_ranked_prefix(job,4,batch,e));witness(job.checkpoint);CHECK(scan.status==sampling_job_status::succeeded&&
      !scan.report.scan.complete&&scan.report.scan.incomplete&&scan.report.scan.query_count==21&&!scan.report.scan.ranked_moves&&b.rank.candidate_index==spr_no_id&&
      job.packets.completed_packets==4&&job.packets.last_begin==15&&job.packets.last_end==20&&!batch.failed&&!batch.cancelled);
    if(mode)costs(scan.report.scan.index,mode==2);else CHECK(!scan.report.scan.index.prepared&&!scan.report.scan.index.support_cache_rows);
    for(unsigned i=0;i<workers;++i)CHECK(!b.score[i].current()&&!b.trees[i].trial_pending()&&!b.trees[i].metrics.trial_committed&&b.trees[i].node_slots()==10&&b.trees[i].edge_slots()==9);
    CHECK(frozen.unchanged(source));
  }
}
// The established independent model supplies scores and assignments; this
// reads the owned endpoint after its source owner has been destroyed.
bool detached(const graph& g,const rt::model& m,bool ids=true){uint64_t score{},ua{},dense{},map[rt::capacity]{};int32_t assigned[rt::capacity][3]{};
  if(!m.score(score,ua,assigned)||score!=7||ua!=1||g.nodes.size()!=11||g.edges.size()!=10||g.mutations.size()!=7||g.alleles.size()!=7||g.samples.size()!=8)return false;
  for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){map[n]=dense;const auto& out=g.nodes[dense];if(out.kind!=m.nodes[n].kind||(ids&&out.source_id!=int64_t(n)))return false;
    for(unsigned p=0;p<3;++p)if(fitch_test::base(g,dense,int32_t(p+1))!=assigned[n][p])return false;
    if(n>=2&&n<10){if(out.sample_count!=1||!out.compat_sample_present)return false;const auto name=g.samples[out.samples_begin];
      if(name.size!=1||g.strings[name.offset]!=uint8_t('a'+n-2)||out.compat_sample.size!=1||g.strings[out.compat_sample.offset]!=uint8_t('a'+n-2))return false;
    }else if(out.sample_count||out.compat_sample_present)return false;++dense;
  }
  uint64_t edge{};for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active)for(uint64_t c=0;c<m.nodes[n].degree;++c){const auto child=m.nodes[n].children[c],old=m.nodes[child].incoming;const auto& out=g.edges[edge++];
    if(out.parent!=map[n]||out.child!=map[child]||out.clade!=c||(ids&&out.source_id!=int64_t(old))||memcmp(&out.weight,&m.edges[old].weight,4))return false;
    uint64_t changes{};for(unsigned p=0;p<3;++p)if(assigned[n][p]!=assigned[child][p]){if(changes>=out.mutation_count)return false;const auto& mutation=g.mutations[out.mutation_begin+changes++];
      if(mutation.position!=int32_t(p+1)||mutation.parent!=assigned[n][p]||mutation.allele_count!=1||g.alleles[mutation.alleles_begin]!=assigned[child][p])return false;
    }if(changes!=out.mutation_count)return false;
  }return edge==g.edges.size();
}
bool field(const char* response,const char* key,uint64_t expected){char needle[96]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(response,needle);if(!at)return false;
  char* end{};const auto actual=strtoull(at+strlen(needle),&end,10);return end>at+strlen(needle)&&(*end==' '||*end=='\n'||!*end)&&actual==expected;}
bool submit(larch3::command_frontend& front,larch3::workspace& workspace,const char* command,unsigned workers,char (&response)[8192],error& e){FILE* output=tmpfile();if(!output)return false;
  larch3::dispatch_result dispatched{};const bool okay=front.begin({reinterpret_cast<const uint8_t*>(command),strlen(command)},e)&&front.refine(workers,e)==larch3::parse_status::ready&&
    front.dispatch(workspace,output,dispatched,e)&&dispatched.committed_commands==1&&!fflush(output)&&!fseek(output,0,SEEK_SET);
  bool read{};if(okay){const auto bytes=fread(response,1,sizeof(response)-1,output);read=!ferror(output)&&bytes<sizeof(response)-1;response[bytes]=0;}
  return !fclose(output)&&okay&&read;
}
void final_queries(const larch3::resident_spr_checkpoint_report& r,unsigned generation,unsigned verification,unsigned workers){
  const auto& g=r.parallel_generation;const auto& v=r.parallel_verification;
  CHECK(g.started==(generation>1)&&v.started==(verification>1));
  CHECK(r.assignment.score==7&&r.assignment.ua_score==1&&r.verification.score==7&&r.verification.ua_score==1);
  const auto lanes=generation>verification?generation:verification,extra=lanes>workers?lanes-workers:0;
  CHECK(r.extra_score_lanes==extra&&r.extra_scoring.limit_bytes==extra*8*mib&&!r.extra_scoring.current_bytes);
  const auto used=workers<3?workers:3;
  if(generation>1)CHECK(g.prepared&&g.lanes_completed&&g.completed&&!g.cancelled&&g.lanes==generation&&g.active_lanes==3&&g.submitted==3&&g.succeeded==3&&
    !g.failed&&!g.cancelled_lanes&&g.workers_requested==workers&&g.workers_used==used&&g.generation.score==7&&g.generation.ua_score==1&&
    g.generation.journal.entries==7&&g.generation.dp_passes==1);
  if(verification>1)CHECK(v.prepared&&v.completed&&!v.cancelled&&v.lanes==verification&&v.active_lanes==3&&v.submitted==3&&v.succeeded==3&&
    !v.failed&&!v.cancelled_lanes&&v.workers_requested==workers&&v.workers_used==used&&v.validation.score==7&&v.validation.ua_score==1);
}
void resident(const char* path,const char* directory,unsigned workers,unsigned generation=1,unsigned verification=1){memory_budget main{64*mib},parse{16*mib},scratch{16*mib},writer{8*mib};error e{};auto settings=larch3_test::options(storage_backend::cdra,workers);
  settings.radius_scoring=working_fitch_scoring::affected_ancestors;settings.aggregate_bytes=512*mib;
  settings.fitch_generate_lanes=generation;settings.fitch_verify_lanes=verification;
  if(generation>1)settings.emission=fitch_emission::transition_journal;
  if(generation>1||verification>1)settings.tile_sites=1;
  {larch3::workspace workspace{main,settings};larch3::command_frontend front{parse};larch3::object_handle source{},outputs[3]{};REQUIRE(workspace.load("source",path,source,e));
    const auto* input=workspace.graph_view(source,e);REQUIRE(input);rt::model model{};REQUIRE(model.initialize(*input));model.apply(4,5);fitch_test::frozen frozen{*input};
    larch3::resident_spr_checkpoint_report report{};REQUIRE(workspace.spr_checkpoint("typed",source,{2,56,5,4,1},outputs[0],report,e));witness(report.checkpoint);costs(report.scan.scan.index,true);
    CHECK(report.operation.support_cache_rows==1&&report.support_cache_copy_bytes==2016&&report.verified&&report.published&&report.score==7&&report.ua_score==1&&
      !report.controller.current_bytes&&!report.main_working.current_bytes);for(unsigned i=0;i<workers;++i)CHECK(!report.lane_working[i].current_bytes&&!report.lane_scoring[i].current_bytes);
    final_queries(report,generation,verification,workers);
    constexpr const char* commands[]{"spr_checkpoint(authored,source,2,56,5,4,1);","spr_checkpoint(legacy,source,2,56,5,4);"};
    for(unsigned i=0;i<2;++i){char response[8192]{};REQUIRE(submit(front,workspace,commands[i],workers,response,e));const bool cached=i==0;
      CHECK(field(response,"support_cache_rows_requested",uint64_t(cached))&&field(response,"support_cache_rows",uint64_t(cached))&&field(response,"support_cache_bytes",cached?104:0)&&
        field(response,"support_cache_build_cells",cached?3:0)&&field(response,"support_cache_query_cells",cached?60:0)&&field(response,"support_cache_delta_cells",cached?180:0)&&
        field(response,"support_cache_copy_bytes",cached?2016:0)&&field(response,"index_node_site_cells",180)&&field(response,"index_edge_site_cells",cached?360:600)&&
        field(response,"best_index",16)&&field(response,"baseline_score",8)&&field(response,"baseline_ua_score",1)&&field(response,"score",7)&&field(response,"ua_score",1)&&
        field(response,"prefix_limited",1)&&field(response,"neighborhood_complete",0)&&field(response,"verified",1)&&field(response,"published",1));
      const auto lanes=generation>verification?generation:verification;
      CHECK(field(response,"final_generation_lanes",generation>1?generation:0)&&field(response,"final_generation_completed",generation>1)&&
        field(response,"final_verification_lanes",verification>1?verification:0)&&field(response,"final_verification_completed",verification>1)&&
        field(response,"final_extra_score_lanes",lanes>workers?lanes-workers:0)&&field(response,"final_extra_scoring_current_bytes",0));
      REQUIRE(workspace.lookup(cached?"authored":"legacy",outputs[i+1],e));
    }
    for(auto output:outputs){const auto* value=workspace.graph_view(output,e);REQUIRE(value);CHECK(rt::exact_output(*input,model,*value)&&payload(frozen,*input));}
    REQUIRE(workspace.drop_graph(source,e));CHECK(workspace.object_count()==3);final_queries(report,generation,verification,workers);
    for(unsigned i=0;i<3;++i){const auto* value=workspace.graph_view(outputs[i],e);REQUIRE(value);CHECK(detached(*value,model)&&validate_semantics(*value,options(&scratch,value),e)&&validate_semantics_dense(*value,options(&scratch,value),e));
      char saved[512]{};snprintf(saved,sizeof saved,"%s/owned-%u-%u.pb",directory,workers,i);native_save_metrics metrics{};REQUIRE(workspace.save_graph(outputs[i],saved,writer,e,metrics));
      larch3::object_handle reloaded{};char name[32]{};snprintf(name,sizeof name,"reload%u",i);REQUIRE(workspace.load(name,saved,reloaded,e));const auto* roundtrip=workspace.graph_view(reloaded,e);REQUIRE(roundtrip);CHECK(detached(*roundtrip,model,false));
      REQUIRE(workspace.drop_graph(reloaded,e));CHECK(!unlink(saved));
    }
    const auto* first=workspace.graph_view(outputs[0],e);const auto* second=workspace.graph_view(outputs[1],e);const auto* legacy=workspace.graph_view(outputs[2],e);REQUIRE(first&&second&&legacy);
    CHECK(fitch_test::payload(*first,*second)&&fitch_test::payload(*first,*legacy));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current()&&!writer.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-cached-checkpoint-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{16*mib},writer{8*mib};graph source{};error e{};if(!fc::emit(fixture(),source,options(&memory),e)||!save_native(source,path,writer,e))return 1;}
  constexpr unsigned counts[]{1,4};for(const auto workers:counts){native(workers);resident(path,directory,workers);
    resident(path,directory,workers,1,4);resident(path,directory,workers,4,4);
    resident(path,directory,workers,8,8);resident(path,directory,workers,4,1);
  }CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("authored optional checkpoint support caching shares one bounded cache and preserves exact verified source-free owned output");return failures?1:0;
}
