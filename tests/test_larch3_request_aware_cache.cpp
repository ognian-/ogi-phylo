#include "final_context_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/working_fitch_internal.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace fc=final_context_test;namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"request-aware cache assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr,const graph* source=nullptr){load_options out{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return out;}
fitch_options algorithm(uint64_t rows=0){fitch_options out{2,8,1000000};out.support_cache_rows=rows;return out;}
fc::model fixture(){fc::model out{};out.nodes=18;fc::add(out,0,1,0,-0.0f);fc::add(out,1,2,0,2);fc::add(out,1,3,1,3);
  for(unsigned n=4;n<18;++n){out.name[n]=uint8_t('a'+n-4);for(unsigned p=0;p<3;++p)out.state[n][p]=uint8_t(n<6);
    fc::add(out,n<10?2:3,n,n<10?n-4:n-10,float(n));}return out;}
bool payload(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);return same;}
void oracle(const rt::model& model,const rt::pair* pairs,size_t count){uint64_t total{},ua{},invalid{},internal{},hot{},hot_hits{},cold_hits{};int32_t assigned[rt::capacity][3]{};
  REQUIRE(model.score(total,ua,assigned));CHECK(total==6&&!ua&&count==116);
  for(unsigned i=0;i<32;++i){const auto& pair=pairs[i];if(!pair.valid){++invalid;continue;}
    internal+=pair.src<4;hot+=pair.src>=4&&pair.src<10;auto changed=model;const auto move=changed.apply(pair.src,pair.dst);bool touched[rt::capacity]{};
    const auto mark=[&](const rt::model& m,uint64_t n){for(;n!=rt::none;n=m.nodes[n].parent)touched[n]=true;};mark(model,move.old_parent);mark(model,move.old_destination_parent);
    hot_hits+=touched[2];cold_hits+=touched[3];CHECK(pair.score==((pair.src==4&&pair.dst==5)||(pair.src==5&&pair.dst==4)?3u:6u)&&!pair.ua);
  }
  CHECK(invalid==2&&internal==14&&hot==16&&hot_hits==22&&cold_hits==8&&pairs[16].src==4&&pairs[16].dst==5&&pairs[16].score==3);
}
void witness(const radius_spr_ranked_checkpoint& c,size_t packet){CHECK(c.attempted&&c.prefix_limited&&!c.neighborhood_complete&&!c.cancelled&&c.max_completed_packets==1&&
  c.completed_packets==1&&c.counted_pairs==116&&c.scored_pairs==(packet==32?30u:4u)&&c.baseline_score==6&&!c.baseline_ua_score&&c.available==(packet==32));
  if(packet==32)CHECK(c.best.candidate_index==16&&c.best.src==4&&c.best.dst==5&&c.best.lca==2&&c.best.score==3&&!c.best.ua_score);}
void costs(const working_fitch_index_metrics& m,bool planned,size_t packet=32){CHECK(m.prepared&&m.active_nodes==18&&m.active_sites==3&&m.mask_cells==54&&m.mask_bytes>=54&&
  m.queries==(packet==32?30u:4u)&&m.node_site_cells==(packet==32?318u:36u)&&m.edge_site_cells==(planned?(packet==32?726u:60u):(packet==32?906u:132u))&&
  m.support_cache_rows==uint64_t(planned)&&m.support_cache_bytes==(planned?104u:0u)&&m.support_cache_build_cells==(planned?3u:0u)&&
  m.support_cache_query_cells==(planned?(packet==32?66u:12u):0u)&&m.support_cache_delta_cells==(planned?(packet==32?168u:24u):0u)&&
  m.support_cache_request_planned==planned&&m.support_cache_plan_pairs==(planned?packet:0)&&m.support_cache_plan_weight==(planned?(packet==32?132u:32u):0u));
  if(planned)CHECK(m.support_cache_plan_entries==18&&m.support_cache_plan_bytes==144&&m.support_cache_plan_ancestor_visits==(packet==32?90u:12u));}
struct bank{memory_budget work[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}},score[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate pairs[32]{};radius_spr_rank rank{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};}};
void global_control(const graph& source,const rt::pair* pairs){memory_budget working{16*mib},retained{8*mib},scratch{8*mib};working_tree tree{};error e{};
  REQUIRE(tree.initialize(source,options(&working,&source),e,{1}));working_fitch_detail::scan_index index{retained};working_fitch_detail::scan_index::query_lane lane{};
  working_fitch_index_metrics prepared{},queries{};REQUIRE(index.prepare(tree,algorithm(1),working_fitch_leaf_access::stream,prepared,e)&&index.bind_lane(tree,scratch,lane,e));
  CHECK(prepared.support_cache_rows==1&&prepared.support_cache_bytes==104&&!prepared.support_cache_request_planned);
  for(unsigned i=0;i<32;++i)if(pairs[i].valid){spr_result move{};spr_trial_token token{};REQUIRE(tree.begin_trial(pairs[i].src,pairs[i].dst,move,token,e));uint64_t total{},ua{};
    REQUIRE(lane.score_trial(tree,move,algorithm(1),queries,total,ua,e));CHECK(total==pairs[i].score&&ua==pairs[i].ua);REQUIRE(tree.rollback_scratch_trial(token,e));}
  CHECK(queries.queries==30&&queries.node_site_cells==318&&queries.edge_site_cells==762&&queries.support_cache_query_cells==24&&queries.support_cache_delta_cells==48);
  lane={};index.release();CHECK(!retained.current()&&!scratch.current());
}
void native(unsigned workers){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};REQUIRE(fc::emit(fixture(),source,options(&source_memory),e));
  rt::model model{};rt::pair expected[rt::pair_capacity]{};size_t count{};REQUIRE(model.initialize(source)&&model.enumerate(2,expected,count));oracle(model,expected,count);fitch_test::frozen frozen{source};
  if(workers==1)global_control(source,expected);sampling_executor executor{};REQUIRE(executor.initialize(workers,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=256*mib},e));
  for(unsigned mode=0;mode<4;++mode){const size_t packet=mode==3?5:32;bank b{};radius_spr_ranked_packet_job job{};auto& scan=job.scan;scan.source=&source;scan.options=options(nullptr,&source);
    scan.algorithm=algorithm(mode>=2?1:0);scan.operation={2,128,mode?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree};scan.max_moves=1;scan.lanes=b.lanes;scan.lane_count=workers;
    scan.candidates=b.pairs;scan.candidate_capacity=packet;scan.ranks=&b.rank;scan.rank_capacity=1;scan.trial_history=spr_trial_history::reuse_scratch;sampling_spr_batch_metrics batch{};
    REQUIRE(executor.run_radius_spr_ranked_prefix(job,1,batch,e));witness(job.checkpoint,packet);CHECK(scan.status==sampling_job_status::succeeded&&!scan.report.scan.complete&&scan.report.scan.incomplete&&
      scan.report.scan.pairs==116&&scan.report.scan.invalid_pairs==(packet==32?2u:1u)&&!scan.report.scan.ranked_moves&&b.rank.candidate_index==spr_no_id&&job.packets.last_begin==0&&job.packets.last_end==packet);
    if(mode)costs(scan.report.scan.index,mode>=2,packet);else CHECK(!scan.report.scan.index.prepared);
    for(size_t i=0;i<packet;++i){const auto& actual=b.pairs[i];const auto& want=expected[i];CHECK(actual.attempted&&actual.src==want.src&&actual.dst==want.dst&&actual.valid==want.valid&&actual.scored==want.valid);
      if(want.valid)CHECK(actual.score==want.score&&actual.ua_score==want.ua);}
    for(unsigned i=0;i<workers;++i)CHECK(!b.score[i].current()&&!b.trees[i].trial_pending()&&!b.trees[i].metrics.trial_committed);CHECK(frozen.unchanged(source));
  }
}
bool detached(const graph& g,const rt::model& m,bool ids=true){uint64_t total{},ua{},dense{},map[rt::capacity]{};int32_t assigned[rt::capacity][3]{};
  if(!m.score(total,ua,assigned)||total!=3||ua||g.nodes.size()!=19||g.edges.size()!=18||g.mutations.size()!=3||g.alleles.size()!=3||g.samples.size()!=14)return false;
  for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){map[n]=dense;const auto& out=g.nodes[dense];if(out.kind!=m.nodes[n].kind||(ids&&out.source_id!=int64_t(n)))return false;
    for(unsigned p=0;p<3;++p)if(fitch_test::base(g,dense,int32_t(p+1))!=assigned[n][p])return false;
    if(n>=4&&n<18){if(out.sample_count!=1||!out.compat_sample_present)return false;const auto name=g.samples[out.samples_begin];if(name.size!=1||g.strings[name.offset]!=uint8_t('a'+n-4))return false;}
    else if(out.sample_count||out.compat_sample_present)return false;++dense;}
  uint64_t edge{};for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active)for(uint64_t c=0;c<m.nodes[n].degree;++c){const auto child=m.nodes[n].children[c],old=m.nodes[child].incoming;const auto& out=g.edges[edge++];
    if(out.parent!=map[n]||out.child!=map[child]||out.clade!=c||(ids&&out.source_id!=int64_t(old))||memcmp(&out.weight,&m.edges[old].weight,4))return false;
    uint64_t changes{};for(unsigned p=0;p<3;++p)if(assigned[n][p]!=assigned[child][p]){if(changes>=out.mutation_count)return false;const auto& mutation=g.mutations[out.mutation_begin+changes++];
      if(mutation.position!=int32_t(p+1)||mutation.parent!=assigned[n][p]||mutation.allele_count!=1||g.alleles[mutation.alleles_begin]!=assigned[child][p])return false;}if(changes!=out.mutation_count)return false;
  }return edge==g.edges.size();}
bool field(const char* response,const char* key,uint64_t wanted){char needle[96]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(response,needle);if(!at)return false;char* end{};
  const auto actual=strtoull(at+strlen(needle),&end,10);return end>at+strlen(needle)&&(*end==' '||*end=='\n'||!*end)&&actual==wanted;}
void resident(const char* path,const char* directory,unsigned workers){memory_budget main{64*mib},parse{16*mib},scratch{16*mib},writer{8*mib};error e{};auto settings=larch3_test::options(storage_backend::cdra,workers);
  settings.radius_scoring=working_fitch_scoring::affected_ancestors;settings.max_search_leaves=16;settings.aggregate_bytes=512*mib;
  {larch3::workspace workspace{main,settings};larch3::command_frontend front{parse};larch3::object_handle source{},outputs[2]{};REQUIRE(workspace.load("source",path,source,e));const auto* input=workspace.graph_view(source,e);REQUIRE(input);
    rt::model model{};REQUIRE(model.initialize(*input));model.apply(4,5);fitch_test::frozen frozen{*input};larch3::resident_spr_checkpoint_report report{};
    REQUIRE(workspace.spr_checkpoint("typed",source,{2,128,32,1,1},outputs[0],report,e));witness(report.checkpoint,32);costs(report.scan.scan.index,true);CHECK(report.support_cache_copy_bytes==2208&&report.score==3&&!report.ua_score&&report.verified&&report.published&&
      !report.controller.current_bytes&&!report.main_working.current_bytes);for(unsigned i=0;i<workers;++i)CHECK(!report.lane_working[i].current_bytes&&!report.lane_scoring[i].current_bytes);
    FILE* response=tmpfile();REQUIRE(response);constexpr char command[]="spr_checkpoint(authored,source,2,128,32,1,1);";larch3::dispatch_result dispatched{};
    REQUIRE(front.begin({reinterpret_cast<const uint8_t*>(command),sizeof(command)-1},e)&&front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(workspace,response,dispatched,e));
    REQUIRE(!fflush(response)&&!fseek(response,0,SEEK_SET));char bytes[8192]{};const auto size=fread(bytes,1,sizeof(bytes)-1,response);CHECK(!ferror(response)&&size<sizeof(bytes)-1);CHECK(!fclose(response));
    CHECK(dispatched.committed_commands==1&&field(bytes,"support_cache_request_planned",1)&&field(bytes,"support_cache_plan_pairs",32)&&field(bytes,"support_cache_plan_weight",132)&&
      field(bytes,"support_cache_query_cells",66)&&field(bytes,"support_cache_delta_cells",168)&&field(bytes,"support_cache_copy_bytes",2208)&&field(bytes,"index_node_site_cells",318)&&field(bytes,"index_edge_site_cells",726)&&
      field(bytes,"best_index",16)&&field(bytes,"score",3)&&field(bytes,"ua_score",0)&&field(bytes,"verified",1)&&field(bytes,"published",1));REQUIRE(workspace.lookup("authored",outputs[1],e));
    for(auto output:outputs){const auto* value=workspace.graph_view(output,e);REQUIRE(value);CHECK(rt::exact_output(*input,model,*value)&&payload(frozen,*input));}REQUIRE(workspace.drop_graph(source,e));
    for(unsigned i=0;i<2;++i){const auto* value=workspace.graph_view(outputs[i],e);REQUIRE(value);CHECK(detached(*value,model)&&validate_semantics(*value,options(&scratch,value),e)&&validate_semantics_dense(*value,options(&scratch,value),e));
      char saved[512]{};snprintf(saved,sizeof saved,"%s/owned-%u-%u.pb",directory,workers,i);native_save_metrics metrics{};REQUIRE(workspace.save_graph(outputs[i],saved,writer,e,metrics));larch3::object_handle reloaded{};
      char name[32]{};snprintf(name,sizeof name,"reload%u",i);REQUIRE(workspace.load(name,saved,reloaded,e));const auto* roundtrip=workspace.graph_view(reloaded,e);REQUIRE(roundtrip);CHECK(detached(*roundtrip,model,false));REQUIRE(workspace.drop_graph(reloaded,e));CHECK(!unlink(saved));}
  }CHECK(!main.current()&&!parse.current()&&!scratch.current()&&!writer.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-request-aware-cache-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{16*mib},writer{8*mib};graph source{};error e{};if(!fc::emit(fixture(),source,options(&memory),e)||!save_native(source,path,writer,e))return 1;}
  constexpr unsigned counts[]{1,4};for(const auto workers:counts){native(workers);resident(path,directory,workers);}CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("first-packet cache plans preserve exact scores and owned outputs while selecting useful rows with explicit planning/read/copy costs");return failures?1:0;}
