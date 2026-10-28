#include "score_histogram_fixture.hpp"
#include "edge_penalty_fixture.hpp"
#include "minimum_sampling_fixture.hpp"
#include "fitch_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace sh=score_histogram_test;namespace ep=edge_penalty_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,work_limit=10000;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"ALL record histogram science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool payload(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);return same;}
void literals(const sh::oracle& expected,bool exclude){constexpr uint64_t include_scores[]{4,8,9,13},include_counts[]{2,2,2,2},exclude_scores[]{3,7,11},exclude_counts[]{2,4,2};CHECK(expected.total==8&&expected.support==(exclude?3u:4u));
  for(uint64_t i=0;i<expected.support;++i)CHECK(expected.rows[i].score==(exclude?exclude_scores[i]:include_scores[i])&&expected.rows[i].multiplicity==(exclude?exclude_counts[i]:include_counts[i]));for(bool kind:expected.kinds)CHECK(kind);
  // Each a-depth shape occurs four times (root contexts2 × identical b-paths2).
  // Equal topology is not deduplicated, and nonoptimal scores remain present.
  uint64_t cheap{},expensive{};for(uint64_t i=0;i<expected.worlds.count;++i){bool unary{};for(uint64_t e=0;e<expected.worlds.values[i].edge_count;++e)unary|=expected.worlds.values[i].edges[e]==7;(unary?expensive:cheap)++;}CHECK(cheap==4&&expensive==4);}
void observed(const record_histogram_report& r,const sh::oracle& expected,bool exclude){CHECK(r.attempted&&r.complete&&!r.cancelled&&r.root_policy==(exclude?mutation_record_root_policy::exclude_ua:mutation_record_root_policy::include_ua)&&r.max_support==expected.support&&r.max_work==work_limit&&r.source_nodes==10&&r.source_edges==13&&r.total_trees==8&&r.support==expected.support&&r.minimum_score==expected.rows[0].score&&r.maximum_score==expected.rows[expected.support-1].score);
  const auto accounted=r.dp_nodes+r.dp_clades+r.edge_visits+r.coefficient_visits+r.coefficient_products+r.key_comparisons+r.row_moves;CHECK(r.work_units==accounted&&r.work_units<=work_limit&&r.dp_nodes&&r.coefficient_products&&r.payload_bytes>=expected.support*sizeof(record_score_count));}
void projected_penalties(const graph& source,const sh::oracle& expected,bool exclude,record_edge_score (&rows)[13]){for(auto& row:rows)row.constrained_min=__UINT64_MAX__;
  for(uint64_t i=0;i<expected.worlds.count;++i){const auto& world=expected.worlds.values[i];uint64_t score{};for(uint64_t e=0;e<world.edge_count;++e){const auto id=world.edges[e];if(!exclude||source.edges[id].parent!=source.root)score+=source.edges[id].mutation_count;}for(uint64_t e=0;e<world.edge_count;++e){auto& row=rows[world.edges[e]];if(score<row.constrained_min)row.constrained_min=score;}}
  for(auto& row:rows)row.penalty=row.constrained_min-expected.rows[0].score;}
void native(bool exclude,storage_backend storage){memory_budget source_memory{32*mib},prepare{16*mib},query{16*mib},output_memory{32*mib},projection_query{16*mib},weighted_prepare{16*mib};error e{};sh::oracle expected{};
  {buffer<record_score_count> answers[3]{};
    {graph weighted{};
      {graph source{};REQUIRE(sh::emit(source,ep::options(source_memory,storage),e)&&expected.initialize(source,exclude));literals(expected,exclude);fitch_test::frozen frozen{source};mutation_record_plan plans[2]{};
        for(unsigned direction=0;direction<2;++direction){mutation_record_report prepared{};REQUIRE(plans[direction].initialize(source,ep::options(prepare,storage,&source),direction?mutation_record_objective::maximum:mutation_record_objective::minimum,exclude?mutation_record_root_policy::exclude_ua:mutation_record_root_policy::include_ua,minimum_sampling_policy::local_edges,tree_count_scope::none,prepared,e));CHECK(plans[direction].optimal_mutations()==expected.rows[direction?expected.support-1:0].score);
          record_histogram_report report{};REQUIRE(plans[direction].score_histogram(answers[direction],ep::options(query,storage,&source),{expected.support,work_limit},report,e));observed(report,expected,exclude);CHECK(sh::exact(answers[direction],expected)&&report.budget_current_bytes==query.current());}
        buffer<record_edge_score> table{};penalty_graph_report projection{};REQUIRE(plans[0].penalty_graph(weighted,ep::options(output_memory,storage,&source),projection_query,table,projection,e));record_edge_score penalty_rows[13]{};projected_penalties(source,expected,exclude,penalty_rows);CHECK(ep::same_except_weights(source,weighted,penalty_rows)&&larch3_test::float_bits(source.edges[1].weight)==0x80000000u&&larch3_test::float_bits(weighted.edges[1].weight)==0&&frozen.unchanged(source));
      }CHECK(!source_memory.current()&&!prepare.current()&&!projection_query.current());CHECK(sh::exact(answers[0],expected)&&sh::exact(answers[1],expected));
      {fitch_test::frozen frozen{weighted};mutation_record_plan plan{};mutation_record_report prepared{};REQUIRE(plan.initialize(weighted,ep::options(weighted_prepare,storage,&weighted),exclude?mutation_record_root_policy::exclude_ua:mutation_record_root_policy::include_ua,prepared,e));record_histogram_report report{};REQUIRE(plan.score_histogram(answers[2],ep::options(query,storage,&weighted),{expected.support,work_limit},report,e));observed(report,expected,exclude);CHECK(sh::exact(answers[2],expected)&&frozen.unchanged(weighted));}
    }CHECK(!output_memory.current()&&!weighted_prepare.current()); // Every graph and preparation owner is gone.
    for(const auto& answer:answers)CHECK(sh::exact(answer,expected));
  }CHECK(!query.current());}
struct rows{record_score_count values[4]{};uint64_t count{};};
bool row(void* context,const record_score_count& value,error& e)noexcept{auto& out=*static_cast<rows*>(context);if(out.count==4)return fail(e,errc::invalid_graph,value.score,"too many scientific score bins");out.values[out.count++]=value;return true;}
void exact_rows(const rows& got,const sh::oracle& expected){CHECK(got.count==expected.support);if(got.count!=expected.support)return;for(uint64_t i=0;i<got.count;++i)CHECK(got.values[i].score==expected.rows[i].score&&got.values[i].multiplicity==expected.rows[i].multiplicity);}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool submit(larch3::command_frontend& front,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e){larch3::dispatch_result result{};if(!front.begin(text(command),e)||front.refine(workers,e)!=larch3::parse_status::ready||!front.dispatch(w,output,result,e)){fprintf(stderr,"histogram command %s: %s\n",command,e.message);return false;}return result.committed_commands==1;}
void resident(const char* path,bool authored){memory_budget main{64*mib},parse{16*mib};error e{};const unsigned workers=authored?4:1;rows copied{};sh::oracle expected{};FILE* response=authored?tmpfile():nullptr;if(authored)REQUIRE(response);
  {auto o=larch3_test::options(authored?storage_backend::cdra:storage_backend::chain,workers);o.aggregate_bytes=1024*mib;larch3::workspace w{main,o};larch3::command_frontend front{parse};larch3::object_handle source{};REQUIRE(w.load("source",path,source,e));const auto* input=w.graph_view(source,e);REQUIRE(input&&expected.initialize(*input,false));fitch_test::frozen frozen{*input};const auto* stable=&input->nodes[input->root];
    if(authored){REQUIRE(submit(front,w,"score_histogram(source,4,10000);",workers,response,e));}
    else{larch3::resident_record_histogram_report report{};REQUIRE(w.score_histogram(source,{4,work_limit},{row,&copied},report,e));CHECK(report.attempted&&report.analyzed&&report.completed&&!report.cancelled&&report.rows_emitted==4&&!report.controller.current_bytes&&!report.score.current_bytes);observed(report.analysis,expected,false);exact_rows(copied,expected);}
    CHECK(payload(frozen,*input)&&&input->nodes[input->root]==stable&&w.object_count()==1);REQUIRE(w.drop_graph(source,e));CHECK(!w.object_count());
  }CHECK(!main.current()&&!parse.current());
  if(authored){REQUIRE(!fflush(response)&&!fseek(response,0,SEEK_SET));char line[8192]{};while(fgets(line,sizeof line,response)){unsigned long long score{},multiplicity{};if(sscanf(line,"score_histogram_row source score=%llu multiplicity=%llu",&score,&multiplicity)==2){REQUIRE(copied.count<4);copied.values[copied.count++]={uint64_t(score),uint64_t(multiplicity)};}}CHECK(!fclose(response));}exact_rows(copied,expected);}
}
int main(){char directory[]="/tmp/ogi-score-histogram-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};if(!sh::emit(source,ep::options(memory),e)||!save_native(source,path,writer,e))return 1;}
  native(false,storage_backend::chain);native(true,storage_backend::cdra);resident(path,false);resident(path,true);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("exact ALL physical record histograms, sibling convolution, shared-context score coalescing and source-free owned rows pass");return failures?1:0;}
