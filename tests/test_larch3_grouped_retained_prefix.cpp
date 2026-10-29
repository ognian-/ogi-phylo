#include "final_context_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/radius_spr_prefix.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,huge_ms=18446744073709ULL,huge_ns=18446744073709000000ULL;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"grouped retained prefix assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr,const graph* source=nullptr){load_options out{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return out;}
fc::model fixture(){fc::model out{};out.nodes=10;fc::add(out,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){const auto n=2+i;out.name[n]=uint8_t('a'+i);out.state[n][0]=uint8_t(i/2);fc::add(out,1,n,i,float(n));}return out;}
bool endpoint(const graph& source,rt::model& model,uint64_t commits,uint64_t score){if(!model.initialize(source))return false;constexpr uint64_t src[]{4,6,8},dst[]{5,7,9};
  for(uint64_t i=0;i<commits;++i){if(!model.valid(src[i],dst[i]))return false;model.apply(src[i],dst[i]);}uint64_t actual{},ua{};int32_t assigned[rt::capacity][3]{};return model.score(actual,ua,assigned)&&actual==score&&!ua;}
struct owner{memory_budget work{8*mib},score{16*mib};working_tree tree{};};
struct bank{owner owned[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate pairs[128]{};radius_spr_rank rank{};bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=&owned[i].tree,.working_memory=&owned[i].work,.memory=&owned[i].score};}
  radius_spr_ranked_packet_job job(const graph& source,working_tree& main,size_t packet){radius_spr_ranked_packet_job out{};auto& j=out.scan;j.id=223;j.source=&source;j.logical_work=&main;j.options=options(nullptr,&source);
    j.algorithm={2,8,1000000};j.algorithm.support_cache_rows=1;j.operation={2,128,working_fitch_scoring::affected_ancestors};j.max_moves=1;j.lanes=lanes;j.lane_count=1;
    j.candidates=pairs;j.candidate_capacity=packet;j.ranks=&rank;j.rank_capacity=1;j.trial_history=spr_trial_history::reuse_scratch;return out;}};
void native(){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};REQUIRE(fc::emit(fixture(),source,options(&source_memory),e));fitch_test::frozen frozen{source};
  sampling_executor executor{};REQUIRE(executor.initialize(1,{.memory=&controller,.workers=1,.aggregate_owned_bytes=512*mib},e));
  constexpr size_t packets[]{35,128};constexpr uint64_t limits[]{3,4},commits[]{2,3},scores[]{4,3},scans[]{3,4};
  for(unsigned kind=0;kind<2;++kind)for(unsigned timed=0;timed<2;++timed){memory_budget working{16*mib};working_tree main{};REQUIRE(main.initialize(source,options(&working,&source),e,{8}));bank b{};auto job=b.job(source,main,packets[kind]);
    const auto budget=timed?__UINT64_MAX__:0;radius_spr_retained_prefix_report r{};REQUIRE(executor.run_radius_spr_retained_prefix(main,job,{limits[kind],1,budget},r,e));
    CHECK(r.attempted&&r.score_known&&!r.cancelled&&!r.budget_exhausted&&r.max_scan_ns==budget&&r.scan_elapsed_ns==r.total_ns&&r.initial_score==6&&!r.initial_ua_score&&r.score==scores[kind]&&!r.ua_score&&
      r.completed_scans==scans[kind]&&r.committed_moves==commits[kind]&&r.converged==bool(kind)&&r.prefix_no_improvement==!bool(kind)&&!r.commit_limit_reached&&!r.last_checkpoint.available&&
      r.cohort.cache_builds==1&&r.cohort.cache_reuses==scans[kind]-1&&r.cohort.cache_promotions==scans[kind]-1&&!r.cohort.execution.lookup_queries);
    rt::model expected{};REQUIRE(endpoint(source,expected,commits[kind],scores[kind]));working_fitch_metrics full{};memory_budget scratch{8*mib};REQUIRE(score_working_tree(main,scratch,{2,8,1000000},working_fitch_leaf_access::stream,full,e));
    CHECK(full.score==scores[kind]&&!full.ua_score&&main.metrics.trial_committed==commits[kind]&&frozen.unchanged(source)&&!b.owned[0].tree.memory()&&!b.owned[0].score.current());
  }
  {memory_budget working{16*mib};working_tree main{};REQUIRE(main.initialize(source,options(&working,&source),e,{8}));bank b{};auto job=b.job(source,main,35);radius_spr_retained_prefix_report r{};
    REQUIRE(executor.run_radius_spr_retained_prefix(main,job,{3,1,1},r,e));CHECK(r.attempted&&r.budget_exhausted&&r.max_scan_ns==1&&r.scan_elapsed_ns>=1&&!r.score_known&&!r.cancelled&&
      !r.converged&&!r.prefix_no_improvement&&!r.commit_limit_reached&&!r.attempted_scans&&!r.completed_scans&&!r.committed_moves&&!r.last_checkpoint.available&&!job.checkpoint.available&&
      !r.cohort.execution.trajectory.submitted&&!r.cohort.cache_builds&&!main.metrics.trial_started&&!main.metrics.trial_committed&&main.node_slots()==10&&main.edge_slots()==9&&frozen.unchanged(source));
    CHECK(!b.owned[0].tree.memory()&&!b.owned[0].work.current()&&!b.owned[0].score.current());}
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
const char* row(const char* text,const char* name){char tag[96]{};snprintf(tag,sizeof tag,"spr_checkpoint %s ",name);return strstr(text,tag);}
bool number(const char* line,const char* key,uint64_t& actual){if(!line)return false;const auto* finish=strchr(line,'\n');if(!finish)finish=line+strlen(line);char needle[96]{};snprintf(needle,sizeof needle," %s=",key);
  const auto* at=strstr(line,needle);if(!at||at>=finish)return false;char* end{};actual=strtoull(at+strlen(needle),&end,10);return end>at+strlen(needle)&&end<=finish&&(*end==' '||*end=='\n'||!*end);}
bool field(const char* line,const char* key,uint64_t expected){uint64_t actual{};return number(line,key,actual)&&actual==expected;}
void resident(const char* path,const char* directory,bool parallel=false){memory_budget main{64*mib},parse{16*mib},scratch{16*mib},writer{8*mib};error e{};auto settings=larch3_test::options(storage_backend::cdra,4);settings.radius_scoring=working_fitch_scoring::affected_ancestors;
  if(parallel){settings.fitch_generate_lanes=settings.fitch_verify_lanes=4;settings.emission=fitch_emission::transition_journal;}
  {larch3::workspace workspace{main,settings};larch3::command_frontend front{parse};larch3::object_handle source{},outputs[4]{};REQUIRE(workspace.load("source",path,source,e));const auto* input=workspace.graph_view(source,e);REQUIRE(input);fitch_test::frozen frozen{*input};
    {larch3::object_handle untouched=source;larch3::resident_spr_checkpoint_report r{};REQUIRE(workspace.spr_checkpoint("early",source,{2,128,35,1,1,1,3},untouched,r,e));
      CHECK(r.retained.budget_exhausted&&!r.retained.score_known&&!r.retained.committed_moves&&!r.published&&!r.verified&&!r.improved&&untouched.slot==source.slot&&untouched.generation==source.generation&&
        workspace.object_count()==1&&payload(frozen,*input)&&!r.controller.current_bytes&&!r.main_working.current_bytes&&!r.output.current_bytes);}
    char program[768]{};snprintf(program,sizeof program,"spr_checkpoint(zero,source,scan(2,128,35,1),retain(3,1));spr_checkpoint(huge,source,scan(2,128,35,1),retain(3,1,%llu));spr_checkpoint(full,source,scan(2,128,128,1),retain(4,1,%llu));spr_checkpoint(flat,source,2,128,35,1,1);",(unsigned long long)huge_ms,(unsigned long long)huge_ms);
    FILE* response=tmpfile();REQUIRE(response);larch3::dispatch_result dispatched{};REQUIRE(front.begin({reinterpret_cast<const uint8_t*>(program),strlen(program)},e)&&front.refine(4,e)==larch3::parse_status::ready&&front.dispatch(workspace,response,dispatched,e));
    REQUIRE(!fflush(response)&&!fseek(response,0,SEEK_SET));char bytes[32768]{};const auto count=fread(bytes,1,sizeof(bytes)-1,response);CHECK(!ferror(response)&&count<sizeof(bytes)-1);CHECK(!fclose(response));CHECK(dispatched.committed_commands==4);
    constexpr const char* names[]{"zero","huge","full","flat"};constexpr uint64_t commits[]{2,2,3,1},scores[]{4,4,3,5},limits[]{3,3,4,1};rt::model expected[4]{};
    for(unsigned i=0;i<4;++i){const auto* line=row(bytes,names[i]);CHECK(field(line,"max_commits",limits[i])&&field(line,"score",scores[i])&&field(line,"ua_score",0)&&field(line,"verified_score",scores[i])&&field(line,"published",1));
      CHECK(field(line,"final_generation_lanes",parallel?4:0)&&field(line,"final_generation_completed",parallel)&&
        field(line,"final_verification_lanes",parallel?4:0)&&field(line,"final_verification_completed",parallel)&&
        field(line,"final_extra_score_lanes",0)&&field(line,"final_extra_scoring_current_bytes",0));
      if(i<3)CHECK(field(line,"score_known",1)&&field(line,"retained_scans",i==2?4:3)&&field(line,"committed_moves",commits[i])&&field(line,"converged",i==2)&&field(line,"prefix_no_improvement",i!=2)&&
        field(line,"budget_exhausted",0)&&field(line,"commit_limit_reached",0)&&field(line,"max_scan_ns",i?huge_ns:0));
      if(i<3){uint64_t prepared{},planned{},total{};const uint64_t promotions=i==2?3:2;
        CHECK(field(line,"retained_initial_cache_rows",1)&&field(line,"retained_initial_cache_bytes",40)&&field(line,"retained_initial_cache_build_cells",1)&&
          field(line,"retained_initial_cache_request_planned",1)&&field(line,"retained_initial_cache_plan_pairs",i==2?56:35)&&
          field(line,"retained_initial_cache_plan_weight",i==2?448:280)&&field(line,"retained_initial_cache_plan_bytes",80)&&field(line,"retained_initial_cache_plan_entries",10)&&
          field(line,"retained_initial_cache_plan_ancestor_visits",i==2?112:70)&&number(line,"retained_initial_cache_prepare_ns",prepared)&&number(line,"retained_initial_cache_plan_ns",planned)&&
          number(line,"total_ns",total)&&prepared<=total&&planned<=total);
        // Each promoted same-parent sibling pair removes two old one-site
        // masks and writes the one retained support row; its degree stays>=4.
        CHECK(field(line,"retained_cache_old_mask_bytes",2*promotions)&&field(line,"retained_cache_write_cells",promotions)&&field(line,"retained_cache_evicted_rows",0));
      }else CHECK(field(line,"retained_initial_cache_rows",0)&&field(line,"retained_initial_cache_bytes",0)&&field(line,"retained_initial_cache_build_cells",0)&&
        field(line,"retained_initial_cache_request_planned",0)&&field(line,"retained_initial_cache_plan_pairs",0)&&field(line,"retained_initial_cache_plan_weight",0)&&
        field(line,"retained_initial_cache_prepare_ns",0)&&field(line,"retained_initial_cache_plan_ns",0)&&field(line,"retained_initial_cache_plan_bytes",0)&&
        field(line,"retained_initial_cache_plan_entries",0)&&field(line,"retained_initial_cache_plan_ancestor_visits",0)&&field(line,"retained_cache_old_mask_bytes",0)&&
        field(line,"retained_cache_write_cells",0)&&field(line,"retained_cache_evicted_rows",0));
      REQUIRE(workspace.lookup(names[i],outputs[i],e)&&endpoint(*input,expected[i],commits[i],scores[i]));const auto* output=workspace.graph_view(outputs[i],e);REQUIRE(output);CHECK(rt::exact_output(*input,expected[i],*output)&&payload(frozen,*input));}
    REQUIRE(workspace.drop_graph(source,e));for(unsigned i=0;i<4;++i){const auto* output=workspace.graph_view(outputs[i],e);REQUIRE(output);CHECK(detached(*output,expected[i],scores[i])&&
        validate_semantics(*output,options(&scratch,output),e)&&validate_semantics_dense(*output,options(&scratch,output),e));char saved[512]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,i);native_save_metrics metrics{};
      REQUIRE(workspace.save_graph(outputs[i],saved,writer,e,metrics));larch3::object_handle reloaded{};char name[32]{};snprintf(name,sizeof name,"reload%u",i);REQUIRE(workspace.load(name,saved,reloaded,e));const auto* roundtrip=workspace.graph_view(reloaded,e);REQUIRE(roundtrip);CHECK(detached(*roundtrip,expected[i],scores[i],false));REQUIRE(workspace.drop_graph(reloaded,e));CHECK(!unlink(saved));}
  }CHECK(!main.current()&&!parse.current()&&!scratch.current()&&!writer.current());}
} // namespace
int main(){native();char directory[]="/tmp/ogi-grouped-prefix-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget memory{16*mib},writer{8*mib};graph source{};error e{};
    if(!fc::emit(fixture(),source,options(&memory),e)||!save_native(source,path,writer,e))return 1;}resident(path,directory);resident(path,directory,true);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("grouped retained scan options preserve finite controls, soft total-budget truth and independently verified source-free endpoints");return failures?1:0;}
