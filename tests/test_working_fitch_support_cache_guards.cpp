#include "final_context_fixture.hpp"
#include "fitch_fixture.hpp"
#include "../src/working_fitch_internal.hpp"
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wd=working_fitch_detail;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"support cache guard %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m){return {.memory=&m,.storage=storage_backend::chain,.workers=1,.max_nodes=128,.max_edges=512};}
fitch_options algorithm(uint64_t rows=0,uint64_t sites=8){fitch_options a{1,sites,1000000};a.support_cache_rows=rows;return a;}
bool star(graph& g,memory_budget& m,uint64_t sites,error& e){if(!g.initialize({.nodes=10,.edges=9,.mutations=6*sites,.alleles=6*sites,.strings=sites+8,.samples=8},options(m),e))return false;
  for(uint64_t p=0;p<sites;++p)g.strings[p]='A';g.reference_sequence={0,sites};for(unsigned n=0;n<10;++n)g.nodes[n].source_id=n;
  for(unsigned i=0;i<8;++i){g.strings[sites+i]=uint8_t('a'+i);g.samples[i]={sites+i,1};auto& n=g.nodes[2+i];n.compat_sample_present=true;n.compat_sample=g.samples[i];n.samples_begin=i;n.sample_count=1;}
  g.edges[0]={.source_id=0,.parent=0,.child=1,.clade=0,.weight=-0.0f};uint64_t at{};
  for(unsigned i=0;i<8;++i){auto& edge=g.edges[1+i];edge={.source_id=int64_t(1+i),.parent=1,.child=2+i,.clade=i,.mutation_begin=at,.weight=float(i+2)};const auto base=int32_t(i/2);if(base)for(uint64_t p=0;p<sites;++p){g.mutations[at]={.position=int32_t(p+1),.parent=0,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=base;++edge.mutation_count;}}
  return at==6*sites&&finalize_graph(g,options(m),e);}
void quota_and_bound(){memory_budget sm{32*mib},wm{16*mib},score{16*1024};graph source{};working_tree work{};error e{};
  REQUIRE(star(source,sm,512,e)&&work.initialize(source,options(wm),e,{1}));fitch_test::frozen frozen{source};
  {wd::scan_index index{score};working_fitch_index_metrics report{};CHECK(!index.prepare(work,algorithm(17,512),working_fitch_leaf_access::point,report,e)&&e.code==errc::invalid_graph&&!index.prepared()&&!score.current());
    REQUIRE(index.prepare(work,algorithm(0,512),working_fitch_leaf_access::point,report,e));CHECK(report.prepared&&report.active_sites==512&&!report.support_cache_rows&&!report.support_cache_bytes&&index.baseline_score()==3072);index.release();CHECK(!score.current());
    // The immutable support row alone needs512*4*8=16384 bytes, before
    // its row ID/headers. This SAME budget just proved the uncached control.
    CHECK(!index.prepare(work,algorithm(16,512),working_fitch_leaf_access::point,report,e)&&e.code==errc::resource_limit&&!index.prepared());index.release();CHECK(!score.current()&&!score.scratch_current());
    REQUIRE(index.prepare(work,algorithm(0,512),working_fitch_leaf_access::point,report,e));CHECK(index.prepared()&&!report.support_cache_rows);index.release();CHECK(!score.current()&&frozen.unchanged(source));
  }}
void binary_fallback(){memory_budget sm{16*mib},wm{16*mib},plain{8*mib},requested{8*mib};graph source{};working_tree work{};error e{};fc::model m{};m.nodes=6;m.name[3]='c';m.name[4]='a';m.name[5]='b';for(unsigned p=0;p<2;++p)m.state[3][p]=m.state[5][p]=1;fc::add(m,0,1,0,0);fc::add(m,1,2,0,1);fc::add(m,1,3,1,1);fc::add(m,2,4,0,1);fc::add(m,2,5,1,1);
  REQUIRE(fc::emit(m,source,options(sm),e)&&work.initialize(source,options(wm),e,{1}));fitch_test::frozen frozen{source};
  {wd::scan_index a{plain},b{requested};working_fitch_index_metrics x{},y{};REQUIRE(a.prepare(work,algorithm(),working_fitch_leaf_access::point,x,e)&&b.prepare(work,algorithm(16),working_fitch_leaf_access::point,y,e));CHECK(x.active_sites==2&&y.active_sites==2&&!x.support_cache_rows&&!y.support_cache_rows&&!y.support_cache_bytes&&!y.support_cache_build_cells&&a.retained_payload_bytes()==b.retained_payload_bytes()&&plain.current()==requested.current()&&plain.allocation_count()==requested.allocation_count()&&a.baseline_score()==4&&b.baseline_score()==4&&a.baseline_ua_score()==2&&b.baseline_ua_score()==2&&frozen.unchanged(source));a.release();b.release();CHECK(!plain.current()&&!requested.current());}}
void promotion_fence(){memory_budget sm{16*mib},wm{16*mib},score_memory{16*mib};graph source{};working_tree work{};error e{};REQUIRE(star(source,sm,3,e)&&work.initialize(source,options(wm),e,{1}));fitch_test::frozen frozen{source};const auto a=algorithm(16);
  for(unsigned growth=0;growth<2;++growth){wd::scan_index index{score_memory,growth};working_fitch_index_metrics prepared{};REQUIRE(index.prepare(work,a,working_fitch_leaf_access::point,prepared,e));CHECK(prepared.support_cache_rows==1&&prepared.support_cache_bytes==104&&prepared.support_cache_build_cells==3);spr_result move{};spr_trial_token token{};REQUIRE(work.begin_trial(2,3,move,token,e));uint64_t score{},ua{};working_fitch_index_metrics query{};REQUIRE(index.score_trial(work,move,a,query,score,ua,e));CHECK(score==18&&ua==3&&query.support_cache_query_cells==3&&query.support_cache_delta_cells==9);
    working_fitch_index_promotion_metrics promotion{};const auto held=score_memory.current();const auto root=work.node_at(1);if(!growth){promotion.mask_write_bytes=91;promotion.work.query_attempts=77;CHECK(!index.promote_trial(work,move,a,score,ua,promotion,e)&&e.code==errc::unsupported&&index.prepared()&&score_memory.current()==held&&promotion.mask_write_bytes==91&&promotion.work.query_attempts==77&&work.trial_pending()&&!memcmp(&root,&work.node_at(1),sizeof root));REQUIRE(work.rollback_scratch_trial(token,e));uint64_t unchanged=701,unchanged_ua=702;working_fitch_index_metrics invalid{};CHECK(!index.score_trial(work,move,a,invalid,unchanged,unchanged_ua,e)&&e.code==errc::invalid_graph&&unchanged==701&&unchanged_ua==702&&index.prepared());REQUIRE(work.begin_trial(2,4,move,token,e));working_fitch_index_metrics retry{};REQUIRE(index.score_trial(work,move,a,retry,score,ua,e));CHECK(score==18&&!ua&&retry.support_cache_query_cells==3&&retry.support_cache_delta_cells==9);REQUIRE(work.rollback_scratch_trial(token,e));}
    else{REQUIRE(index.promote_trial(work,move,a,score,ua,promotion,e)&&work.commit_trial(token,e));CHECK(index.prepared()&&index.baseline_score()==18&&index.baseline_ua_score()==3&&promotion.appended_rows==1&&promotion.work.support_cache_query_cells==3&&promotion.work.support_cache_delta_cells==9&&promotion.support_cache_old_mask_bytes==6&&promotion.support_cache_write_cells==3&&!promotion.support_cache_evicted_rows);}
    index.release();CHECK(!score_memory.current()&&!score_memory.scratch_current()&&frozen.unchanged(source));
  }}
void explicit_row_plans(){memory_budget sm{16*mib},wm{16*mib},score_memory{16*mib};graph source{};working_tree work{};error e{};
  REQUIRE(star(source,sm,3,e)&&work.initialize(source,options(wm),e,{1}));fitch_test::frozen frozen{source};
  const auto rejected=[&](wd::support_row_plan plan,uint64_t rows){wd::scan_index index{score_memory};working_fitch_index_metrics m{};
    CHECK(!index.prepare(work,algorithm(rows),working_fitch_leaf_access::point,m,e,&plan)&&e.code==errc::invalid_graph&&!index.prepared()&&!score_memory.current());};
  uint64_t missing[]{999},leaf[]{2},ua[]{0},duplicate[]{1,1};
  rejected({missing,1},1);rejected({leaf,1},1);rejected({ua,1},1);rejected({duplicate,2},2);rejected({duplicate,2},1);rejected({nullptr,1},1);
  alignas(uint64_t) unsigned char misaligned[16]{};rejected({reinterpret_cast<const uint64_t*>(misaligned+1),1},1);
  {wd::scan_index index{score_memory};working_fitch_index_metrics m{};wd::support_row_plan empty{};
    REQUIRE(index.prepare(work,algorithm(1),working_fitch_leaf_access::point,m,e,&empty));CHECK(!m.support_cache_rows&&!m.support_cache_bytes&&index.baseline_score()==18);index.release();
    uint64_t ids[]{1};wd::support_row_plan selected{ids,1};REQUIRE(index.prepare(work,algorithm(1),working_fitch_leaf_access::point,m,e,&selected));
    CHECK(m.support_cache_rows==1&&m.support_cache_bytes==104);ids[0]=999;
    spr_result move{};spr_trial_token token{};REQUIRE(work.begin_trial(2,4,move,token,e));uint64_t score{},ua_score{};working_fitch_index_metrics query{};
    REQUIRE(index.score_trial(work,move,algorithm(1),query,score,ua_score,e));CHECK(score==18&&!ua_score&&query.support_cache_query_cells==3);REQUIRE(work.rollback_scratch_trial(token,e));index.release();
  }
  {wd::scan_index growing{score_memory,1};working_fitch_index_metrics m{};uint64_t id=1;wd::support_row_plan plan{&id,1};
    REQUIRE(growing.prepare(work,algorithm(1),working_fitch_leaf_access::point,m,e,&plan));CHECK(growing.prepared()&&m.support_cache_rows==1);growing.release();}
  CHECK(!score_memory.current()&&!score_memory.scratch_current()&&frozen.unchanged(source));
}
void eviction_keeps_the_remaining_physical_plane(){memory_budget sm{16*mib},wm{16*mib},score_memory{16*mib};graph source{};working_tree work{};error e{};
  fc::model m{};m.nodes=18;fc::add(m,0,1,0,0);fc::add(m,1,2,0,0);fc::add(m,1,3,1,0);
  for(unsigned n=4;n<18;++n){m.name[n]=uint8_t('a'+n-4);for(unsigned p=0;p<3;++p)m.state[n][p]=1;fc::add(m,n<10?2:3,n,n<10?n-4:n-10,0);}
  REQUIRE(fc::emit(m,source,options(sm),e)&&work.initialize(source,options(wm),e,{6}));fitch_test::frozen frozen{source};
  {wd::scan_index index{score_memory,6};uint64_t ids[]{2,3};wd::support_row_plan plan{ids,2};const auto a=algorithm(2);working_fitch_index_metrics prepared{};
    REQUIRE(index.prepare(work,a,working_fitch_leaf_access::point,prepared,e,&plan));CHECK(index.baseline_score()==3&&index.baseline_ua_score()==3&&prepared.support_cache_rows==2&&prepared.support_cache_bytes==208);
    const auto held=index.retained_payload_bytes();constexpr uint64_t moves[6][2]{{4,5},{6,7},{8,9},{18,19},{20,10},{11,12}};
    for(unsigned step=0;step<6;++step){spr_result move{};spr_trial_token token{};REQUIRE(work.begin_trial(moves[step][0],moves[step][1],move,token,e));
      CHECK(move.new_parent==18+step&&move.suppressed==(step==4));uint64_t score{},ua{};working_fitch_index_metrics query{};
      REQUIRE(index.score_trial(work,move,a,query,score,ua,e));CHECK(score==3&&ua==3);
      working_fitch_index_promotion_metrics promotion{};REQUIRE(index.promote_trial(work,move,a,score,ua,promotion,e)&&work.commit_trial(token,e));
      CHECK(promotion.support_cache_evicted_rows==uint64_t(step==4)&&!promotion.work.support_cache_build_cells&&index.retained_payload_bytes()==held);
      working_fitch_index_metrics baseline{};REQUIRE(index.baseline(work,a,working_fitch_leaf_access::point,baseline,e));
      CHECK(index.baseline_score()==3&&index.baseline_ua_score()==3&&baseline.support_cache_rows==(step<4?2u:1u)&&baseline.support_cache_bytes==208);
      // The other high-degree clade is already cached: keep these lower-degree
      // rows until suppression when no uncached replacement is eligible.
      if(step==2||step==3)CHECK(work.node_at(2).active&&work.node_at(2).child_count==5-step&&baseline.support_cache_rows==2);
    }
    index.release();CHECK(!score_memory.current()&&!score_memory.scratch_current()&&frozen.unchanged(source));
  }
}
}
int main(){quota_and_bound();binary_fallback();promotion_fence();explicit_row_plans();eviction_keeps_the_remaining_physical_plane();if(!failures)puts("support cache plans, retained promotion and plane-preserving eviction pass");return failures?1:0;}
