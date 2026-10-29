#include "hybrid_support_cache_fixture.hpp"
#include "../src/working_fitch_internal.hpp"
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace hc=hybrid_cache_test;namespace wd=working_fitch_detail;
namespace {
constexpr uint64_t mib=hc::mib;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"hybrid support cache guard %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
void cap_and_stop(bool cancelled){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};
  REQUIRE(final_context_test::emit(hc::fixture(),source,hc::options(&source_memory),e));fitch_test::frozen frozen{source};ogi::stop_source stop{};
  if(cancelled)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib,.cancellation=stop.get_token()},e));
    const auto held=controller.current();hc::bank b{};auto packet=b.job(source,4,2);packet.scan.operation.pair_cap=115;
    radius_spr_candidate before[129]{};memcpy(before,b.pairs,sizeof before);sampling_spr_batch_metrics batch{};
    CHECK(!executor.run_radius_spr_ranked_prefix(packet,2,batch,e)&&e.code==(cancelled?errc::unsupported:errc::resource_limit));
    const auto& scan=packet.scan.report.scan;const auto& m=scan.index;
    CHECK(!memcmp(before,b.pairs,sizeof before)&&b.ranks[0].candidate_index==spr_no_id&&b.ranks[1].src==918&&
      !packet.checkpoint.available&&!packet.packets.attempted_packets&&!packet.packets.completed_packets&&!batch.submitted&&
      !scan.scored_pairs&&!scan.ranked_moves&&scan.cancelled==cancelled&&controller.current()==held&&frozen.unchanged(source));
    if(cancelled)CHECK(!scan.baseline_scored&&!m.support_cache_request_planned&&!m.support_cache_rows&&!m.support_cache_plan_bytes);
    else CHECK(scan.baseline_scored&&scan.baseline_score==6&&!scan.baseline_ua_score&&scan.pairs==115&&
      m.support_cache_request_planned&&m.support_cache_plan_pairs==5&&m.support_cache_plan_weight==32&&
      m.support_cache_rows==2&&m.support_cache_bytes==208&&m.support_cache_plan_bytes==144);
    for(unsigned i=0;i<4;++i)CHECK(!b.score[i].current()&&!b.score[i].scratch_current()&&!b.trees[i].trial_pending()&&!b.trees[i].metrics.trial_started);
  }CHECK(!controller.current()&&!controller.scratch_current());
}
void row_bounds_and_duplicates(){memory_budget source_memory{16*mib},work{16*mib},retained{8*mib};graph source{};working_tree tree{};error e{};
  REQUIRE(final_context_test::emit(hc::fixture(),source,hc::options(&source_memory),e)&&tree.initialize(source,hc::options(&work,&source),e,{1}));
  fitch_test::frozen frozen{source};const uint64_t duplicate[]{3,3},too_many[]{3,2};
  const wd::support_row_plan invalid[]{{duplicate,2},{too_many,2},{nullptr,1}};constexpr uint64_t rows[]{2,1,2};
  for(unsigned i=0;i<3;++i){wd::scan_index index{retained};working_fitch_index_metrics m{};
    CHECK(!index.prepare(tree,hc::algorithm(rows[i]),working_fitch_leaf_access::stream,m,e,invalid+i)&&
      e.code==errc::invalid_graph&&!index.prepared()&&!retained.current()&&!retained.scratch_current());}
  {wd::scan_index index{retained};working_fitch_index_metrics m{};CHECK(!index.prepare(tree,hc::algorithm(17),working_fitch_leaf_access::stream,m,e)&&
      e.code==errc::invalid_graph&&!index.prepared()&&!retained.current());
    const wd::support_row_plan valid{too_many,2};REQUIRE(index.prepare(tree,hc::algorithm(16),working_fitch_leaf_access::stream,m,e,&valid));
    CHECK(m.support_cache_rows==2&&m.support_cache_bytes==208&&m.support_cache_build_cells==6);index.release();}
  CHECK(!retained.current()&&!retained.scratch_current()&&frozen.unchanged(source)&&!tree.trial_pending()&&!tree.metrics.trial_started);
}
// Long independent sites make the additional immutable support plane dominate
// SCORE. A measured one-row quota succeeds again, then rejects the actual
// second row; allocator header sizes do not supply the threshold.
bool wide(graph& g,memory_budget& memory,error& e){constexpr uint64_t sites=512;
  if(!g.initialize({.nodes=18,.edges=17,.mutations=2*sites,.alleles=2*sites,.strings=sites+14,.samples=14},hc::options(&memory),e))return false;
  for(uint64_t p=0;p<sites;++p)g.strings[p]='A';g.reference_sequence={0,sites};
  for(unsigned n=0;n<18;++n){g.nodes[n].source_id=n;if(n<4)continue;g.strings[sites+n-4]=uint8_t('a'+n-4);g.samples[n-4]={sites+n-4,1};
    g.nodes[n].samples_begin=n-4;g.nodes[n].sample_count=1;g.nodes[n].compat_sample_present=true;g.nodes[n].compat_sample=g.samples[n-4];}
  g.edges[0]={.source_id=0,.parent=0,.child=1,.clade=0,.weight=-0.0f};
  g.edges[1]={.source_id=1,.parent=1,.child=2,.clade=0,.weight=2};g.edges[2]={.source_id=2,.parent=1,.child=3,.clade=1,.weight=3};
  uint64_t at{};for(unsigned n=4;n<18;++n){auto& arc=g.edges[n-1];arc={.source_id=int64_t(n-1),.parent=n<10?2u:3u,.child=n,.clade=n<10?n-4:n-10,.mutation_begin=at,.weight=float(n)};
    if(n<6)for(int32_t p=1;p<=int32_t(sites);++p){g.mutations[at]={.position=p,.parent=0,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=1;++arc.mutation_count;}}
  return at==2*sites&&finalize_graph(g,hc::options(&memory),e);
}
void second_row_quota(){memory_budget source_memory{32*mib},work{16*mib},probe{8*mib};graph source{};working_tree tree{};error e{};
  REQUIRE(wide(source,source_memory,e)&&tree.initialize(source,hc::options(&work,&source),e,{1}));fitch_test::frozen frozen{source};
  auto algorithm=hc::algorithm(2);algorithm.max_active_sites=512;const uint64_t ids[]{3,2};const wd::support_row_plan one{ids,1},two{ids,2};uint64_t limit{};
  {wd::scan_index index{probe};working_fitch_index_metrics m{};REQUIRE(index.prepare(tree,algorithm,working_fitch_leaf_access::stream,m,e,&one));
    CHECK(index.baseline_score()==1024&&!index.baseline_ua_score()&&m.support_cache_rows==1&&m.support_cache_bytes==16392);limit=probe.peak();index.release();}
  CHECK(limit&&!probe.current());memory_budget limited{limit};
  {wd::scan_index index{limited};working_fitch_index_metrics m{};REQUIRE(index.prepare(tree,algorithm,working_fitch_leaf_access::stream,m,e,&one));index.release();
    CHECK(!limited.current()&&!limited.scratch_current());CHECK(!index.prepare(tree,algorithm,working_fitch_leaf_access::stream,m,e,&two)&&e.code==errc::resource_limit&&!index.prepared());
    index.release();CHECK(!limited.current()&&!limited.scratch_current());
    REQUIRE(index.prepare(tree,algorithm,working_fitch_leaf_access::stream,m,e,&one));CHECK(index.baseline_score()==1024&&m.support_cache_rows==1);index.release();}
  CHECK(!limited.current()&&!limited.scratch_current()&&!tree.trial_pending()&&!tree.metrics.trial_started&&frozen.unchanged(source));
}
}
int main(){cap_and_stop(false);cap_and_stop(true);row_bounds_and_duplicates();second_row_quota();
  if(!failures)puts("hybrid row quotas, duplicate/bound rejection, pre-write CAP fence and cancellation clean up");return failures?1:0;}
