#include "final_context_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/radius_spr_prefix.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"parallel initial index assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr,const graph* source=nullptr){load_options out{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return out;}
fc::model fixture(){fc::model out{};out.nodes=10;fc::add(out,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){const auto n=2+i;out.name[n]=uint8_t('a'+i);out.state[n][0]=uint8_t(i/2);out.state[n][1]=1;out.state[n][2]=uint8_t(i==7);fc::add(out,1,n,i,float(n));}return out;}
// Two independent copies of the existing three-site fixture create six
// active sites. Tile1 supplies four nonempty preparation ranges, including
// nonzero stream starts; the existing oracle's scores and UA exactly double.
bool repeated(graph& out,memory_budget& memory,error& e){const auto model=fixture();auto o=options(&memory);if(!out.initialize({.nodes=10,.edges=9,.mutations=30,.alleles=30,.strings=14,.samples=8},o,e))return false;
  for(unsigned p=0;p<6;++p)out.strings[p]='A';out.reference_sequence={0,6};for(unsigned n=0;n<10;++n){out.nodes[n].source_id=n;if(n<2)continue;const auto sample=n-2;out.strings[6+sample]=uint8_t('a'+sample);out.samples[sample]={6+sample,1};
    out.nodes[n].samples_begin=sample;out.nodes[n].sample_count=1;out.nodes[n].compat_sample_present=true;out.nodes[n].compat_sample=out.samples[sample];}
  uint64_t at{};for(unsigned edge=0;edge<9;++edge){const auto child=edge+1,parent=edge?1u:0u;auto& arc=out.edges[edge];arc={.source_id=int64_t(edge),.parent=parent,.child=child,.clade=edge?edge-1:0,.mutation_begin=at,.weight=edge?float(child):-0.0f};
    for(unsigned p=0;p<6;++p){const auto from=model.state[parent][p%3],to=model.state[child][p%3];if(from==to)continue;++arc.mutation_count;out.mutations[at]={.position=int32_t(p+1),.parent=from,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};out.alleles[at++]=to;}}
  return at==30&&finalize_graph(out,o,e);}
struct owner{memory_budget work{8*mib},score{16*mib};working_tree tree{};};
struct bank{owner owned[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate pairs[128]{};radius_spr_rank rank{};bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=&owned[i].tree,.working_memory=&owned[i].work,.memory=&owned[i].score};}
  radius_spr_ranked_packet_job job(const graph& source,unsigned workers,uint64_t rows,size_t capacity){radius_spr_ranked_packet_job out{};auto& j=out.scan;j.id=224;j.source=&source;j.options=options(nullptr,&source);
    j.algorithm={1,8,1000000};j.algorithm.support_cache_rows=rows;j.operation={2,128,working_fitch_scoring::affected_ancestors};j.max_moves=1;j.leaf_access=working_fitch_leaf_access::stream;
    j.lanes=lanes;j.lane_count=workers;j.candidates=pairs;j.candidate_capacity=capacity;j.ranks=&rank;j.rank_capacity=1;j.trial_history=spr_trial_history::reuse_scratch;return out;}};
void dimensions(const working_fitch_index_metrics& m,uint64_t rows){CHECK(m.prepared&&m.active_nodes==10&&m.active_sites==6&&m.mask_cells==60&&m.mask_bytes>=60&&m.baseline_node_site_cells==60&&m.baseline_edge_site_cells==54&&
  m.support_cache_rows==rows&&m.support_cache_bytes==(rows?200u:0u)&&m.support_cache_build_cells==(rows?6u:0u));}
void initial_prefix(){memory_budget small_memory{16*mib},source_memory{16*mib};graph small{},source{};error e{};REQUIRE(fc::emit(fixture(),small,options(&small_memory),e)&&repeated(source,source_memory,e));rt::model model{};
  rt::pair expected[rt::pair_capacity]{};size_t count{};REQUIRE(model.initialize(small)&&model.enumerate(2,expected,count));CHECK(count==56);fitch_test::frozen frozen{source};uint64_t masks{};
  constexpr unsigned workers[]{1,4};for(const auto count_workers:workers)for(uint64_t rows=0;rows<2;++rows){memory_budget controller{16*mib};sampling_executor executor{};REQUIRE(executor.initialize(count_workers,{.memory=&controller,.workers=count_workers,.aggregate_owned_bytes=512*mib},e));
    bank b{};auto job=b.job(source,count_workers,rows,35);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_ranked_prefix(job,1,batch,e));const auto& c=job.checkpoint;const auto& m=job.scan.report.scan.index;dimensions(m,rows);
    if(!masks)masks=m.mask_bytes;CHECK(m.mask_bytes==masks&&c.available&&c.prefix_limited&&!c.neighborhood_complete&&c.baseline_score==16&&c.baseline_ua_score==2&&c.best.candidate_index==16&&c.best.src==4&&c.best.dst==5&&c.best.score==14&&c.best.ua_score==2&&
      c.scored_pairs==35&&m.queries==35&&m.node_site_cells==630&&m.edge_site_cells==(rows?1260u:2100u)&&m.support_cache_query_cells==(rows?210u:0u)&&m.support_cache_delta_cells==(rows?630u:0u)&&!batch.failed&&!batch.cancelled);
    for(unsigned i=0;i<35;++i){const auto& got=b.pairs[i];const auto& want=expected[i];CHECK(got.attempted&&got.src==want.src&&got.dst==want.dst&&got.lca==want.lca&&got.valid==want.valid&&got.scored==want.valid&&got.score==2*want.score&&got.ua_score==2*want.ua);}
    for(unsigned i=0;i<count_workers;++i)CHECK(!b.owned[i].score.current()&&!b.owned[i].tree.trial_pending());CHECK(frozen.unchanged(source));
  }
}
bool exact(const graph& out,const rt::model& model,uint64_t expected,bool ids=true){uint64_t score{},ua{},dense{},map[rt::capacity]{};int32_t assigned[rt::capacity][3]{};
  if(!model.score(score,ua,assigned)||2*score!=expected||ua!=1||out.nodes.size()!=model.count||out.edges.size()+1!=model.count||out.mutations.size()!=expected||out.alleles.size()!=expected||out.reference_sequence.size!=6||out.samples.size()!=8)return false;
  for(unsigned p=0;p<6;++p)if(out.strings[out.reference_sequence.offset+p]!='A')return false;
  for(uint64_t n=0;n<model.slots;++n)if(model.nodes[n].active){map[n]=dense;const auto& node=out.nodes[dense];if(node.kind!=model.nodes[n].kind||(ids&&node.source_id!=int64_t(n)))return false;
    for(unsigned p=0;p<6;++p)if(fitch_test::base(out,dense,int32_t(p+1))!=assigned[n][p%3])return false;
    if(n>=2&&n<10){if(node.sample_count!=1)return false;const auto name=out.samples[node.samples_begin];if(name.size!=1||out.strings[name.offset]!=uint8_t('a'+n-2))return false;}++dense;}
  uint64_t edge{};for(uint64_t n=0;n<model.slots;++n)if(model.nodes[n].active)for(uint64_t c=0;c<model.nodes[n].degree;++c){const auto child=model.nodes[n].children[c],old=model.nodes[child].incoming;const auto& arc=out.edges[edge++];
    if(arc.parent!=map[n]||arc.child!=map[child]||arc.clade!=c||(ids&&arc.source_id!=int64_t(old))||memcmp(&arc.weight,&model.edges[old].weight,4))return false;uint64_t mutations{};
    for(unsigned p=0;p<6;++p)if(assigned[n][p%3]!=assigned[child][p%3]){if(mutations>=arc.mutation_count)return false;const auto& mutation=out.mutations[arc.mutation_begin+mutations++];
      if(mutation.position!=int32_t(p+1)||mutation.parent!=assigned[n][p%3]||mutation.allele_count!=1||out.alleles[mutation.alleles_begin]!=assigned[child][p%3])return false;}if(mutations!=arc.mutation_count)return false;
  }
  return edge==out.edges.size();}
void retained(unsigned workers,uint64_t rows,size_t packet,uint64_t maximum,uint64_t& control_nodes,uint64_t& control_edges){memory_budget source_memory{16*mib},small_memory{16*mib},working{16*mib},controller{16*mib},output_memory{16*mib};
  graph output{};rt::model expected{};error e{};const uint64_t commits=packet==35?2:3,score=packet==35?12:10;
  {graph source{},small{};REQUIRE(repeated(source,source_memory,e)&&fc::emit(fixture(),small,options(&small_memory),e)&&expected.initialize(small));constexpr uint64_t src[]{4,6,8},dst[]{5,7,9};for(uint64_t i=0;i<commits;++i)expected.apply(src[i],dst[i]);
    fitch_test::frozen frozen{source};working_tree main{};REQUIRE(main.initialize(source,options(&working,&source),e,{8}));bank b{};auto job=b.job(source,workers,rows,packet);job.scan.logical_work=&main;sampling_executor executor{};
    REQUIRE(executor.initialize(workers,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=512*mib},e));radius_spr_retained_prefix_report report{};REQUIRE(executor.run_radius_spr_retained_prefix(main,job,{maximum,1},report,e));
    CHECK(report.initial_score==16&&report.initial_ua_score==2&&report.score==score&&report.ua_score==2&&report.committed_moves==commits&&report.completed_scans==maximum&&report.converged==(packet==128)&&report.prefix_no_improvement==(packet==35));
    const auto& cohort=report.cohort;dimensions(cohort.cache_preparation,rows);CHECK(cohort.cache_builds==1&&cohort.cache_reuses==maximum-1&&cohort.cache_promotions==maximum-1&&cohort.cache_preparation.support_cache_plan_pairs==(rows?(packet==35?35u:56u):0u)&&
      !cohort.execution.lookup_attempted&&!cohort.execution.lookup_queries);if(packet==35){if(!rows){control_nodes=report.index_node_site_cells;control_edges=report.index_edge_site_cells;}else CHECK(report.index_node_site_cells==control_nodes&&report.index_edge_site_cells<control_edges);}
    rt::pair last[rt::pair_capacity]{};size_t count{};REQUIRE(expected.enumerate(2,last,count));CHECK(count==74);const auto end=packet<count?packet:count;for(size_t i=0;i<end;++i){const auto& got=b.pairs[i];const auto& want=last[i];CHECK(got.src==want.src&&got.dst==want.dst&&got.valid==want.valid&&got.scored==want.valid);
      if(want.valid)CHECK(got.score==2*want.score&&got.ua_score==2*want.ua);}
    graph projection{};working_fitch_job fit{};fit.input=&main;fit.memory=&output_memory;fit.options=options(&output_memory,&source);fit.algorithm={1,8,1000000};fit.mode=working_fitch_mode::compact_snapshot;fit.projection=&projection;fit.output=&output;
    REQUIRE(run_working_fitch(fit));CHECK(fit.score==score&&fit.ua_score==2&&exact(output,expected,score)&&frozen.unchanged(source));for(unsigned i=0;i<workers;++i)CHECK(!b.owned[i].tree.memory()&&!b.owned[i].work.current()&&!b.owned[i].score.current());
  }
  memory_budget scratch{16*mib};CHECK(exact(output,expected,score)&&validate_semantics(output,options(&scratch,&output),e)&&validate_semantics_dense(output,options(&scratch,&output),e)&&!source_memory.current()&&!small_memory.current());
}
bool payload(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);return same;}
void resident(const char* path,const char* directory){memory_budget main{64*mib},scratch{16*mib},writer{8*mib},small_memory{16*mib};graph small{};error e{};REQUIRE(fc::emit(fixture(),small,options(&small_memory),e));auto settings=larch3_test::options(storage_backend::cdra,4);
  settings.radius_scoring=working_fitch_scoring::affected_ancestors;settings.tile_sites=1;
  {larch3::workspace workspace{main,settings};larch3::object_handle source{},outputs[2]{};REQUIRE(workspace.load("source",path,source,e));const auto* input=workspace.graph_view(source,e);REQUIRE(input);fitch_test::frozen frozen{*input};rt::model expected[2]{};
    constexpr size_t packets[]{35,128};constexpr uint64_t commits[]{2,3},scores[]{12,10},maximum[]{3,4};for(unsigned i=0;i<2;++i){REQUIRE(expected[i].initialize(small));constexpr uint64_t src[]{4,6,8},dst[]{5,7,9};for(uint64_t k=0;k<commits[i];++k)expected[i].apply(src[k],dst[k]);
      larch3::resident_spr_checkpoint_report report{};REQUIRE(workspace.spr_checkpoint(i?"full":"prefix",source,{2,128,packets[i],1,1,0,maximum[i]},outputs[i],report,e));dimensions(report.retained.cohort.cache_preparation,1);
      CHECK(report.retained.cohort.cache_builds==1&&report.retained.cohort.cache_reuses==maximum[i]-1&&report.score==scores[i]&&report.ua_score==2&&report.verified&&report.published&&!report.controller.current_bytes&&!report.main_working.current_bytes&&payload(frozen,*input));}
    REQUIRE(workspace.drop_graph(source,e));for(unsigned i=0;i<2;++i){const auto* output=workspace.graph_view(outputs[i],e);REQUIRE(output);CHECK(exact(*output,expected[i],scores[i])&&validate_semantics(*output,options(&scratch,output),e));char saved[512]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,i);native_save_metrics metrics{};
      REQUIRE(workspace.save_graph(outputs[i],saved,writer,e,metrics));larch3::object_handle reloaded{};char name[32]{};snprintf(name,sizeof name,"reload%u",i);REQUIRE(workspace.load(name,saved,reloaded,e));const auto* roundtrip=workspace.graph_view(reloaded,e);REQUIRE(roundtrip);CHECK(exact(*roundtrip,expected[i],scores[i],false));REQUIRE(workspace.drop_graph(reloaded,e));CHECK(!unlink(saved));}
  }CHECK(!main.current()&&!scratch.current()&&!writer.current());}
} // namespace
int main(){initial_prefix();uint64_t nodes{},edges{};retained(1,0,35,3,nodes,edges);retained(4,1,35,3,nodes,edges);retained(4,1,128,4,nodes,edges);
  char directory[]="/tmp/ogi-parallel-index-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget memory{16*mib},writer{8*mib};graph source{};error e{};if(!repeated(source,memory,e)||!save_native(source,path,writer,e))return 1;}
  resident(path,directory);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("parallel initial index ranges preserve repeated-site candidate scores, cache dimensions and source-free retained endpoints without repeated preparation");return failures?1:0;}
