#include "spr_min_collect_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ct=collect_test;
namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"best checkpoint assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)

load_options options(memory_budget* memory=nullptr,const graph* source=nullptr,storage_backend storage=storage_backend::cdra){
  load_options out{.memory=memory,.storage=storage,.genomes=genome_mode::shared,
    .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};
  if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};
  return out;
}
bool rank_equal(const radius_spr_rank& a,const radius_spr_rank& b){return a.candidate_index==b.candidate_index&&
  a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.score==b.score&&a.ua_score==b.ua_score;}
bool rank_is(const radius_spr_rank& a,unsigned index){const auto& b=ct::ranked[index];return a.candidate_index==b.index&&
  a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.score==b.score&&!a.ua_score;}
struct owner {memory_budget work{8*mib},score{8*mib};working_tree tree{};};
struct bank {
  owner owned[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[5]{};radius_spr_rank ranks[1]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=&owned[i].tree,.working_memory=&owned[i].work,.memory=&owned[i].score};}
  radius_spr_ranked_packet_job job(const graph& source,unsigned workers,working_fitch_scoring scoring){
    radius_spr_ranked_packet_job out{};auto& scan=out.scan;scan.id=216;scan.source=&source;scan.options=options(nullptr,&source);
    scan.algorithm={2,8,1000000};scan.operation={3,28,scoring};scan.max_moves=1;scan.lanes=lanes;scan.lane_count=workers;
    scan.candidates=candidates;scan.candidate_capacity=5;scan.ranks=ranks;scan.rank_capacity=1;scan.trial_history=spr_trial_history::reuse_scratch;
    return out;
  }
};
void joined(const bank& b,unsigned workers,const graph& source){for(unsigned i=0;i<workers;++i){const auto& owner=b.owned[i];const auto& lane=b.lanes[i];
    CHECK(!owner.score.current()&&!owner.score.scratch_current()&&!owner.tree.trial_pending()&&lane.status!=sampling_job_status::running);
    if(!lane.initialized)continue;const auto& tree=owner.tree;CHECK(tree.usable()&&tree.source()==&source&&tree.root()==source.root&&
      tree.node_slots()==source.nodes.size()&&tree.edge_slots()==source.edges.size()&&tree.live_node_count()==source.nodes.size()&&tree.live_edge_count()==source.edges.size()&&
      tree.metrics.trial_started==tree.metrics.trial_rolled_back&&!tree.metrics.trial_committed);
  }}
void literals(){
  // These finite observations precede all production calls. In particular,
  // the first strict winner is in packet two; packet four overwrites it.
  CHECK(ct::scores[8]==3&&ct::src[8]==4&&ct::dst[8]==7&&ct::scores[10]==2&&ct::src[10]==4&&ct::dst[10]==9);
  for(unsigned i=0;i<8;++i)CHECK(ct::scores[i]==ct::none||ct::scores[i]>=4);
  for(unsigned i=15;i<20;++i)CHECK(ct::scores[i]==ct::none||ct::scores[i]>2);
}
// Reuse the established independent ordered-parent/Sankoff oracle. This
// check reads only the owned result and copied model after source retirement.
bool detached(const graph& g,const rt::model& model,bool native_metadata=true){
  uint64_t score{},ua{},dense{},map[rt::capacity]{};int32_t assigned[rt::capacity][3]{};
  if(!model.score(score,ua,assigned)||ua||!g.finalized||g.nodes.size()!=model.count||g.edges.size()+1!=model.count||
      g.mutations.size()!=score||g.alleles.size()!=score||g.samples.size()!=5||g.reference_sequence.size!=3||g.reference_id.size!=3)return false;
  for(unsigned p=0;p<3;++p)if(g.strings[g.reference_sequence.offset+p]!='A'||g.strings[g.reference_id.offset+p]!=uint8_t("ref"[p]))return false;
  for(uint64_t n=0;n<model.slots;++n)if(model.nodes[n].active){map[n]=dense;const auto& out=g.nodes[dense];
    if((native_metadata&&out.source_id!=int64_t(n))||out.kind!=model.nodes[n].kind||out.label.size||out.annotation_count)return false;
    for(unsigned p=0;p<3;++p)if(fitch_test::base(g,dense,int32_t(p+1))!=assigned[n][p])return false;
    if(model.nodes[n].kind==node_kind::leaf){unsigned sample{};constexpr uint64_t names[5]{2,4,6,8,9};while(sample<5&&names[sample]!=n)++sample;
      if(sample==5||out.sample_count!=1||!out.compat_sample_present)return false;const auto ref=g.samples[out.samples_begin];
      if(ref.size!=1||g.strings[ref.offset]!=uint8_t('a'+sample)||out.compat_sample.size!=1||g.strings[out.compat_sample.offset]!=uint8_t('a'+sample))return false;
    }else if(out.sample_count||out.compat_sample_present)return false;
    ++dense;
  }
  if(g.root!=map[model.root])return false;
  uint64_t edge{};for(uint64_t n=0;n<model.slots;++n)if(model.nodes[n].active)for(uint64_t c=0;c<model.nodes[n].degree;++c){
    const auto child=model.nodes[n].children[c],old=model.nodes[child].incoming;const auto& arc=g.edges[edge++];
    if(arc.parent!=map[n]||arc.child!=map[child]||arc.clade!=c||(native_metadata&&arc.source_id!=int64_t(old))||memcmp(&arc.weight,&model.edges[old].weight,4))return false;
    uint64_t changes{};for(unsigned p=0;p<3;++p){const auto from=assigned[n][p],to=assigned[child][p];if(from==to)continue;
      if(changes>=arc.mutation_count)return false;const auto& mutation=g.mutations[arc.mutation_begin+changes++];
      if(mutation.position!=int32_t(p+1)||mutation.parent!=from||mutation.reference||mutation.allele_count!=1||mutation.chromosome.size||g.alleles[mutation.alleles_begin]!=to)return false;
      if(native_metadata&&!mutation.has_reference)return false;
    }if(changes!=arc.mutation_count)return false;
  }
  return edge==g.edges.size();
}
bool payload(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);return same;}
bool field(const char* response,const char* key,uint64_t expected){char needle[96]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(response,needle);
  if(!at)return false;char* end{};const auto actual=strtoull(at+strlen(needle),&end,10);
  return end>at+strlen(needle)&&(*end==' '||*end=='\n'||!*end)&&actual==expected;
}
void checkpoint(const radius_spr_ranked_checkpoint& actual,uint64_t limit){
  const auto packets=limit<6?limit:6,end=packets<6?packets*5:28;uint64_t scored{};
  for(uint64_t i=0;i<end;++i)scored+=ct::scores[i]!=ct::none;
  CHECK(actual.attempted&&!actual.cancelled&&actual.max_completed_packets==limit&&actual.completed_packets==packets&&
    actual.counted_pairs==28&&actual.scored_pairs==scored&&actual.baseline_score==4&&!actual.baseline_ua_score&&
    actual.prefix_limited==(packets<6)&&actual.neighborhood_complete==(packets==6)&&actual.available==(packets>1));
  if(packets>1)CHECK(rank_is(actual.best,packets==2?1:0));
  else CHECK(actual.best.candidate_index==spr_no_id&&actual.best.src==spr_no_id);
}
void native(unsigned workers,working_fitch_scoring scoring){
  memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};
  REQUIRE(ct::selected_tree(source,options(&source_memory),e));rt::model model{};REQUIRE(model.initialize(source)&&ct::literal_scan(model));
  fitch_test::frozen frozen{source};
  {sampling_executor executor{};REQUIRE(executor.initialize(workers,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=256*mib},e));
    radius_spr_rank complete{};
    {bank b{};auto job=b.job(source,workers,scoring);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_ranked_packets(job,batch,e));
      const auto& scan=job.scan.report.scan;CHECK(scan.complete&&!scan.incomplete&&!scan.cancelled&&scan.baseline_score==4&&!scan.baseline_ua_score&&
        scan.pairs==28&&scan.scored_pairs==20&&scan.invalid_pairs==8&&scan.query_count==21&&scan.ranked_moves==1&&rank_is(b.ranks[0],0));
      complete=b.ranks[0];joined(b,workers,source);
    }
    constexpr uint64_t limits[]{1,2,3,4,6,7};for(const auto limit:limits){bank b{};auto job=b.job(source,workers,scoring);sampling_spr_batch_metrics batch{};
      REQUIRE(executor.run_radius_spr_ranked_prefix(job,limit,batch,e));checkpoint(job.checkpoint,limit);
      const auto packets=limit<6?limit:6,end=packets<6?5*packets:28;const auto& scan=job.scan.report.scan;const auto& report=job.packets;
      uint64_t valid{},strict{};for(uint64_t i=0;i<end;++i)if(ct::scores[i]!=ct::none){++valid;strict+=ct::scores[i]<4;}
      CHECK(job.scan.status==sampling_job_status::succeeded&&scan.attempted&&scan.baseline_scored&&scan.complete==(packets==6)&&scan.incomplete==(packets<6)&&
        !scan.cancelled&&scan.pairs==28&&scan.scored_pairs==valid&&scan.invalid_pairs==end-valid&&scan.query_count==valid+1&&scan.profitable_pairs==strict&&
        !job.scan.report.journal_complete&&report.enumeration_complete&&report.attempted_packets==packets&&report.completed_packets==packets&&
        report.last_begin==(packets-1)*5&&report.last_end==end&&report.peak_packet_pairs==5&&batch.started&&!batch.failed&&!batch.cancelled);
      if(packets>=3)CHECK(rank_equal(job.checkpoint.best,complete));
      if(packets==6)CHECK(scan.ranked_moves==1&&rank_equal(b.ranks[0],complete));
      else CHECK(!scan.ranked_moves&&b.ranks[0].candidate_index==spr_no_id&&b.ranks[0].src==spr_no_id);
      for(uint64_t i=0;i<end-report.last_begin;++i){const auto index=report.last_begin+i;const auto& actual=b.candidates[i];const bool valid_pair=ct::scores[index]!=ct::none;
        CHECK(actual.attempted&&actual.src==ct::src[index]&&actual.dst==ct::dst[index]&&actual.valid==valid_pair&&actual.scored==valid_pair);
        if(valid_pair)CHECK(actual.score==ct::scores[index]&&actual.ua_score==ct::uas[index]);
      }
      // The packet storage now contains indices15..19. The retained index10
      // and score2 must come from the coordinator witness, not the last packet.
      if(limit==4)CHECK(job.checkpoint.best.candidate_index<report.last_begin&&job.checkpoint.best.score==2);
      joined(b,workers,source);CHECK(frozen.unchanged(source));
    }
  }CHECK(!controller.current()&&frozen.unchanged(source));
}
void private_drained(const larch3::resident_spr_checkpoint_report& report,unsigned workers){
  CHECK(!report.controller.current_bytes&&!report.main_working.current_bytes);
  for(unsigned i=0;i<workers;++i)CHECK(!report.lane_working[i].current_bytes&&!report.lane_scoring[i].current_bytes);
}
void resident(const char* path,const char* directory,unsigned workers,working_fitch_scoring scoring){
  memory_budget main{64*mib},scratch{16*mib},writer{8*mib};error e{};auto settings=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);
  settings.radius_scoring=scoring;settings.aggregate_bytes=512*mib;
  {larch3::workspace workspace{main,settings};larch3::object_handle source{};REQUIRE(workspace.load("source",path,source,e));
    const auto* input=workspace.graph_view(source,e);REQUIRE(input);rt::model original{};REQUIRE(original.initialize(*input)&&ct::literal_scan(original));fitch_test::frozen frozen{*input};
    const auto source_reservation=workspace.reserved_bytes();
    {larch3::object_handle unchanged=source;larch3::resident_spr_checkpoint_report report{};
      REQUIRE(workspace.spr_checkpoint("no_winner",source,{3,28,5,1},unchanged,report,e));checkpoint(report.checkpoint,1);
      CHECK(report.attempted&&report.scanned&&!report.verified&&!report.published&&!report.improved&&!report.cancelled&&
        unchanged.slot==source.slot&&unchanged.generation==source.generation&&unchanged.owner==source.owner&&workspace.object_count()==1&&
        workspace.reserved_bytes()==source_reservation&&payload(frozen,*input));private_drained(report,workers);CHECK(!report.output.current_bytes);
    }
    constexpr uint64_t limits[]{2,3,4,6};larch3::object_handle outputs[4]{};rt::model models[4]{};
    for(unsigned i=0;i<4;++i){char name[32]{};snprintf(name,sizeof name,"best%u",i);larch3::resident_spr_checkpoint_report report{};
      REQUIRE(workspace.spr_checkpoint(name,source,{3,28,5,limits[i]},outputs[i],report,e));checkpoint(report.checkpoint,limits[i]);
      CHECK(report.attempted&&report.scanned&&report.verified&&report.published&&report.improved&&!report.cancelled&&report.baseline_score==4&&
        !report.baseline_ua_score&&report.score==(i?2u:3u)&&!report.ua_score&&report.assignment.score==report.score&&report.output.current_bytes);
      models[i]=original;models[i].apply(report.checkpoint.best.src,report.checkpoint.best.dst);
      const auto* output=workspace.graph_view(outputs[i],e);REQUIRE(output);CHECK(rt::exact_output(*input,models[i],*output)&&detached(*output,models[i]));
      larch3::object_stats stats{};REQUIRE(workspace.inspect(outputs[i],stats,e));CHECK(stats.kind==larch3::object_kind::fitch_tree&&stats.mutations==report.score);
      private_drained(report,workers);CHECK(payload(frozen,*input));
    }
    {memory_budget parse{16*mib};larch3::command_frontend frontend{parse};larch3::dispatch_result dispatched{};
      constexpr char command[]="spr_checkpoint(authored,source,3,28,5,4);";
      FILE* response=tmpfile();REQUIRE(response);
      REQUIRE(frontend.begin({reinterpret_cast<const uint8_t*>(command),sizeof(command)-1},e)&&
        frontend.refine(workers,e)==larch3::parse_status::ready&&frontend.dispatch(workspace,response,dispatched,e));
      REQUIRE(!fflush(response)&&!fseek(response,0,SEEK_SET));char bytes[8192]{};const auto count=fread(bytes,1,sizeof(bytes)-1,response);CHECK(!ferror(response)&&count<sizeof(bytes)-1);CHECK(!fclose(response));
      CHECK(!strncmp(bytes,"spr_checkpoint authored ",24)&&field(bytes,"checkpoint_available",1)&&field(bytes,"prefix_limited",1)&&field(bytes,"neighborhood_complete",0)&&
        field(bytes,"counted_pairs",28)&&field(bytes,"completed_packets",4)&&field(bytes,"best_index",10)&&field(bytes,"baseline_score",4)&&field(bytes,"score",2)&&
        field(bytes,"assigned_score",2)&&field(bytes,"verified_score",2)&&field(bytes,"scanned",1)&&field(bytes,"verified",1)&&field(bytes,"published",1)&&field(bytes,"improved",1)&&
        field(bytes,"scan_complete",0)&&field(bytes,"scan_incomplete",1));
      CHECK(dispatched.committed_commands==1);larch3::object_handle authored{};REQUIRE(workspace.lookup("authored",authored,e));
      const auto* output=workspace.graph_view(authored,e);REQUIRE(output);CHECK(detached(*output,models[2])&&payload(frozen,*input));
      REQUIRE(workspace.drop_graph(authored,e));
    }
    CHECK(workspace.object_count()==5);REQUIRE(workspace.drop_graph(source,e));CHECK(workspace.object_count()==4);
    for(unsigned i=0;i<4;++i){const auto* output=workspace.graph_view(outputs[i],e);REQUIRE(output);CHECK(detached(*output,models[i])&&
        validate_semantics(*output,options(&scratch,output),e)&&validate_semantics_dense(*output,options(&scratch,output),e));
      char saved[512]{};snprintf(saved,sizeof saved,"%s/owned-%u-%u-%u.pb",directory,workers,unsigned(scoring),i);native_save_metrics metrics{};
      REQUIRE(workspace.save_graph(outputs[i],saved,writer,e,metrics));CHECK(!writer.current());fitch_test::frozen before{*output};
      larch3::object_handle reloaded{};char name[32]{};snprintf(name,sizeof name,"reload%u",i);REQUIRE(workspace.load(name,saved,reloaded,e));
      const auto* roundtrip=workspace.graph_view(reloaded,e);REQUIRE(roundtrip);CHECK(detached(*roundtrip,models[i],false)&&payload(before,*output));
      REQUIRE(workspace.drop_graph(reloaded,e));CHECK(!unlink(saved));
    }
    const auto* third=workspace.graph_view(outputs[1],e);const auto* fourth=workspace.graph_view(outputs[2],e);const auto* complete=workspace.graph_view(outputs[3],e);
    REQUIRE(third&&fourth&&complete);CHECK(fitch_test::payload(*third,*fourth)&&fitch_test::payload(*third,*complete));
  }CHECK(!main.current()&&!scratch.current()&&!writer.current());
}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-best-checkpoint-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{16*mib},writer{8*mib};graph source{};error e{};if(!ct::selected_tree(source,options(&memory),e)||!save_native(source,path,writer,e))return 1;}
  constexpr unsigned workers[]{1,4};constexpr working_fitch_scoring scoring[]{working_fitch_scoring::full_tree,working_fitch_scoring::affected_ancestors};
  for(const auto count:workers)for(const auto mode:scoring){native(count,mode);resident(path,directory,count,mode);}
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("finite ranked packet checkpoints retain exact strict winners, complete controls and source-free verified owned results through native projection reload");return failures?1:0;
}
