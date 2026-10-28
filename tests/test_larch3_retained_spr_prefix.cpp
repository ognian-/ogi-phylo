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
void check(bool value,int line){if(!value){fprintf(stderr,"retained strict prefix assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr,const graph* source=nullptr){load_options out{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return out;}
fc::model fixture(){fc::model out{};out.nodes=10;fc::add(out,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){const auto n=2+i;out.name[n]=uint8_t('a'+i);out.state[n][0]=uint8_t(i/2);fc::add(out,1,n,i,float(n));}return out;}
struct truth {rt::model endpoint{};rt::pair last[rt::pair_capacity]{};uint64_t scans{},commits{},counted{},scored{},invalid{},profitable{},ties{},worse{},last_count{},last_end{},score{};
  bool converged{},prefix_stop{},limit{};
  bool initialize(const graph& source,size_t packet,uint64_t maximum){if(!endpoint.initialize(source))return false;constexpr uint64_t src[]{4,6,8},dst[]{5,7,9},index[]{16,32,44},counts[]{56,68,74,74};
    for(uint64_t epoch=0;epoch<maximum;++epoch){uint64_t baseline{},ua{};int32_t assigned[rt::capacity][3]{};if(!endpoint.score(baseline,ua,assigned)||ua)return false;
      size_t count{};if(!endpoint.enumerate(2,last,count)||count!=counts[epoch])return false;last_count=count;last_end=count<packet?count:packet;++scans;counted+=count;score=baseline;
      const bool winning=epoch<3&&index[epoch]<last_end;const auto minimum=winning?5-epoch:baseline;
      for(uint64_t i=0;i<last_end;++i){const auto& pair=last[i];if(!pair.valid){++invalid;continue;}++scored;profitable+=pair.score<baseline;ties+=pair.score==baseline;worse+=pair.score>baseline;
        if(pair.score<minimum)return false;if(winning&&pair.score==minimum&&(pair.src<src[epoch]||(pair.src==src[epoch]&&pair.dst<dst[epoch])))return false;}
      if(!winning){converged=last_end==count;prefix_stop=!converged;return true;}
      const auto& best=last[index[epoch]];if(best.src!=src[epoch]||best.dst!=dst[epoch]||best.score!=minimum||best.ua)return false;
      endpoint.apply(best.src,best.dst);score=minimum;++commits;if(commits==maximum){limit=true;return true;}
    }return true;
  }
};
struct lane_owner{memory_budget work{8*mib},score{16*mib};working_tree tree{};};
struct bank{lane_owner owners[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate pairs[128]{};radius_spr_rank rank{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=&owners[i].tree,.working_memory=&owners[i].work,.memory=&owners[i].score};}
  radius_spr_ranked_packet_job job(const graph& source,working_tree& main,unsigned workers,size_t packet,uint64_t rows){radius_spr_ranked_packet_job out{};auto& scan=out.scan;
    scan.id=222;scan.source=&source;scan.logical_work=&main;scan.logical_score=scan.logical_ua_score=0;scan.options=options(nullptr,&source);scan.algorithm={2,8,1000000};scan.algorithm.support_cache_rows=rows;
    scan.operation={2,128,working_fitch_scoring::affected_ancestors};scan.max_moves=1;scan.lanes=lanes;scan.lane_count=workers;scan.candidates=pairs;scan.candidate_capacity=packet;scan.ranks=&rank;scan.rank_capacity=1;scan.trial_history=spr_trial_history::reuse_scratch;return out;}
};
void observations(const radius_spr_retained_prefix_report& r,const truth& expected,uint64_t rows,size_t packet){CHECK(r.attempted&&r.score_known&&!r.cancelled&&r.initial_score==6&&!r.initial_ua_score&&r.score==expected.score&&!r.ua_score&&
  r.attempted_scans==expected.scans&&r.completed_scans==expected.scans&&r.committed_moves==expected.commits&&r.converged==expected.converged&&r.prefix_no_improvement==expected.prefix_stop&&r.commit_limit_reached==expected.limit&&
  r.counted_pairs==expected.counted&&r.scored_pairs==expected.scored&&r.invalid_pairs==expected.invalid&&r.profitable_pairs==expected.profitable&&r.ties==expected.ties&&r.worse==expected.worse&&
  r.attempted_packets==expected.scans&&r.completed_packets==expected.scans);
  const auto& c=r.cohort;CHECK(c.cache_builds==1&&c.cache_reuses==expected.scans-1&&c.cache_promotions==expected.scans-1&&c.promotions_completed==expected.scans-1&&
    !c.execution.lookup_attempted&&!c.execution.lookup_completed&&!c.execution.lookup_queries&&!c.execution.lookup_pairs&&!c.execution.last_lookup&&c.execution.physical_queries==r.scored_pairs+r.completed_scans);
  const auto& p=c.cache_preparation;CHECK(p.support_cache_rows==rows&&p.support_cache_bytes==(rows?40u:0u));
  if(rows){CHECK(p.support_cache_request_planned&&p.support_cache_plan_pairs==(packet==35?35u:56u)&&p.support_cache_plan_weight==(packet==35?280u:448u));
    if(expected.scans>1)CHECK(c.cache_maintenance.support_cache_old_mask_bytes&&c.cache_maintenance.support_cache_write_cells);}
  const auto cells=p.support_cache_build_cells+r.support_cache_query_cells+c.cache_maintenance.work.support_cache_query_cells+c.cache_maintenance.support_cache_write_cells;
  CHECK(r.support_cache_copy_bytes==cells*4*sizeof(uint64_t));const auto& last=r.last_checkpoint;
  CHECK(last.baseline_score==expected.score+(expected.limit?1:0)&&!last.baseline_ua_score&&last.counted_pairs==expected.last_count&&last.completed_packets==1&&last.available==expected.limit&&
    last.neighborhood_complete==(expected.last_end==expected.last_count)&&last.prefix_limited==(expected.last_end<expected.last_count));
  constexpr uint64_t src[]{4,6,8},dst[]{5,7,9};CHECK(r.last_move.src==src[expected.commits-1]&&r.last_move.dst==dst[expected.commits-1]&&r.last_move.new_parent==9+expected.commits);
}
bool fresh(const working_tree& main,const graph& source,graph& output,memory_budget& memory,uint64_t score){graph projection{};working_fitch_job fit{};fit.input=&main;fit.memory=&memory;fit.options=options(&memory,&source);
  fit.algorithm={2,8,1000000};fit.mode=working_fitch_mode::compact_snapshot;fit.projection=&projection;fit.output=&output;return run_working_fitch(fit)&&fit.score==score&&!fit.ua_score;}
void native(unsigned workers,size_t packet,uint64_t rows,uint64_t maximum,uint64_t& control_nodes,uint64_t& control_edges){memory_budget source_memory{16*mib},working{16*mib},controller{16*mib},output_memory{16*mib};graph source{},output{};working_tree main{};error e{};
  REQUIRE(fc::emit(fixture(),source,options(&source_memory),e)&&main.initialize(source,options(&working,&source),e,{8}));truth expected{};REQUIRE(expected.initialize(source,packet,maximum));fitch_test::frozen frozen{source};
  if(packet==35&&maximum==3)CHECK(expected.commits==2&&expected.scans==3&&expected.score==4&&expected.prefix_stop&&!expected.converged&&expected.last[44].src==8&&expected.last[44].dst==9&&expected.last[44].score==3);
  if(packet==128)CHECK(expected.commits==3&&expected.scans==4&&expected.score==3&&expected.converged&&!expected.prefix_stop);
  sampling_executor executor{};REQUIRE(executor.initialize(workers,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=512*mib},e));bank b{};auto job=b.job(source,main,workers,packet,rows);radius_spr_retained_prefix_report report{};
  REQUIRE(executor.run_radius_spr_retained_prefix(main,job,{maximum,1},report,e));observations(report,expected,rows,packet);CHECK(job.scan.logical_score==expected.score&&!job.scan.logical_ua_score&&main.metrics.trial_committed==expected.commits&&
    main.metrics.trial_started==expected.commits&&main.node_slots()==10+expected.commits&&frozen.unchanged(source));
  if(packet==35&&maximum==3){if(!rows){control_nodes=report.index_node_site_cells;control_edges=report.index_edge_site_cells;}else CHECK(report.index_node_site_cells==control_nodes&&report.index_edge_site_cells<control_edges);}
  for(uint64_t i=0;i<expected.last_end;++i){const auto& actual=b.pairs[i];const auto& want=expected.last[i];CHECK(actual.attempted&&actual.src==want.src&&actual.dst==want.dst&&actual.valid==want.valid&&actual.scored==want.valid);
    if(want.valid)CHECK(actual.score==want.score&&actual.ua_score==want.ua);}
  for(unsigned i=0;i<workers;++i)CHECK(!b.owners[i].tree.memory()&&!b.owners[i].work.current()&&!b.owners[i].score.current());REQUIRE(fresh(main,source,output,output_memory,expected.score));CHECK(rt::exact_output(source,expected.endpoint,output));
}
bool payload(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);return same;}
bool detached(const graph& g,const rt::model& model,uint64_t expected,bool ids=true){uint64_t score{},ua{},dense{},map[rt::capacity]{};int32_t assigned[rt::capacity][3]{};
  if(!model.score(score,ua,assigned)||score!=expected||ua||g.nodes.size()!=model.count||g.edges.size()+1!=model.count||g.mutations.size()!=score||g.alleles.size()!=score||g.samples.size()!=8)return false;
  for(uint64_t n=0;n<model.slots;++n)if(model.nodes[n].active){map[n]=dense;if(ids&&g.nodes[dense].source_id!=int64_t(n))return false;for(unsigned p=0;p<3;++p)if(fitch_test::base(g,dense,int32_t(p+1))!=assigned[n][p])return false;
    if(n>=2&&n<10){const auto& node=g.nodes[dense];if(node.sample_count!=1)return false;const auto name=g.samples[node.samples_begin];if(name.size!=1||g.strings[name.offset]!=uint8_t('a'+n-2))return false;}++dense;}
  uint64_t edge{};for(uint64_t n=0;n<model.slots;++n)if(model.nodes[n].active)for(uint64_t c=0;c<model.nodes[n].degree;++c){const auto child=model.nodes[n].children[c],old=model.nodes[child].incoming;const auto& out=g.edges[edge++];
    if(out.parent!=map[n]||out.child!=map[child]||out.clade!=c||(ids&&out.source_id!=int64_t(old))||memcmp(&out.weight,&model.edges[old].weight,4))return false;uint64_t changes{};
    for(unsigned p=0;p<3;++p)if(assigned[n][p]!=assigned[child][p]){if(changes>=out.mutation_count)return false;const auto& mutation=g.mutations[out.mutation_begin+changes++];
      if(mutation.position!=int32_t(p+1)||mutation.parent!=assigned[n][p]||mutation.allele_count!=1||g.alleles[mutation.alleles_begin]!=assigned[child][p])return false;}if(changes!=out.mutation_count)return false;
  }return edge==g.edges.size();}
void resident(const char* path,const char* directory){memory_budget main{64*mib},scratch{16*mib},writer{8*mib};error e{};auto settings=larch3_test::options(storage_backend::cdra,4);settings.radius_scoring=working_fitch_scoring::affected_ancestors;
  {larch3::workspace workspace{main,settings};larch3::object_handle source{},outputs[2]{};REQUIRE(workspace.load("source",path,source,e));const auto* input=workspace.graph_view(source,e);REQUIRE(input);fitch_test::frozen frozen{*input};truth expected[2]{};
    constexpr size_t packets[]{35,128};constexpr uint64_t maximum[]{3,4};for(unsigned i=0;i<2;++i){REQUIRE(expected[i].initialize(*input,packets[i],maximum[i]));larch3::resident_spr_checkpoint_report report{};
      REQUIRE(workspace.spr_checkpoint(i?"complete":"prefix",source,{2,128,packets[i],1,1,0,maximum[i]},outputs[i],report,e));observations(report.retained,expected[i],1,packets[i]);
      CHECK(report.scanned&&report.verified&&report.improved&&report.published&&report.baseline_score==6&&!report.baseline_ua_score&&report.score==expected[i].score&&!report.ua_score&&
        !report.checkpoint.available&&report.assignment.score==expected[i].score&&report.verification.score==expected[i].score&&!report.controller.current_bytes&&!report.main_working.current_bytes);
      const auto* output=workspace.graph_view(outputs[i],e);REQUIRE(output);CHECK(rt::exact_output(*input,expected[i].endpoint,*output)&&payload(frozen,*input));}
    REQUIRE(workspace.drop_graph(source,e));for(unsigned i=0;i<2;++i){const auto* output=workspace.graph_view(outputs[i],e);REQUIRE(output);CHECK(detached(*output,expected[i].endpoint,expected[i].score)&&
        validate_semantics(*output,options(&scratch,output),e)&&validate_semantics_dense(*output,options(&scratch,output),e));char saved[512]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,i);native_save_metrics metrics{};
      REQUIRE(workspace.save_graph(outputs[i],saved,writer,e,metrics));larch3::object_handle reloaded{};char name[32]{};snprintf(name,sizeof name,"reload%u",i);REQUIRE(workspace.load(name,saved,reloaded,e));const auto* roundtrip=workspace.graph_view(reloaded,e);REQUIRE(roundtrip);
      CHECK(detached(*roundtrip,expected[i].endpoint,expected[i].score,false));REQUIRE(workspace.drop_graph(reloaded,e));CHECK(!unlink(saved));}
  }CHECK(!main.current()&&!scratch.current()&&!writer.current());}
} // namespace
int main(){uint64_t nodes{},edges{};native(1,35,0,3,nodes,edges);native(1,35,1,3,nodes,edges);native(4,35,1,3,nodes,edges);native(4,128,1,4,nodes,edges);native(1,35,1,1,nodes,edges);
  char directory[]="/tmp/ogi-retained-prefix-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget memory{16*mib},writer{8*mib};graph source{};error e{};
    if(!fc::emit(fixture(),source,options(&memory),e)||!save_native(source,path,writer,e))return 1;}resident(path,directory);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("retained strict prefixes preserve exact promoted scores, truthful prefix/full stops and independently verified source-free endpoints");return failures?1:0;}
