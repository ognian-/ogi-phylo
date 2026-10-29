#include "hybrid_support_cache_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/working_fitch_internal.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace hc=hybrid_cache_test;namespace rt=radius_test;namespace wd=working_fitch_detail;
namespace {
constexpr uint64_t mib=hc::mib;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"hybrid support cache assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
void journal(const radius_spr_candidate* actual,const rt::pair* expected,size_t count){
  for(size_t i=0;i<count;++i){const auto& a=actual[i];const auto& b=expected[i];
    CHECK(a.attempted&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.valid==b.valid&&a.scored==b.valid);
    if(b.valid)CHECK(a.score==b.score&&a.ua_score==b.ua);}
}
void drained(const hc::bank& b,unsigned workers){for(unsigned i=0;i<workers;++i)
  CHECK(!b.score[i].current()&&!b.score[i].scratch_current()&&!b.trees[i].trial_pending()&&!b.trees[i].metrics.trial_committed);
  CHECK(b.pairs[128].src==917&&b.ranks[1].src==918);}
struct reference {working_fitch_index_metrics prefix[26]{};uint64_t score{},ua{};};
// Explicit literal row IDs provide a separate cache-construction control.
// Every trial is also checked by full Fitch and the ordered-parent/Sankoff
// model; production request planning never supplies its expected selections.
void explicit_control(const graph& source,const rt::pair* pairs,size_t count,uint64_t second,reference& out){
  memory_budget work{16*mib},retained{8*mib},query{8*mib},full_memory{8*mib};working_tree tree{};error e{};
  REQUIRE(tree.initialize(source,hc::options(&work,&source),e,{1}));wd::scan_index index{retained};wd::scan_index::query_lane lane{};
  const uint64_t ids[]{3,second};wd::support_row_plan plan{ids,2};working_fitch_index_metrics prepared{},queries{};
  REQUIRE(index.prepare(tree,hc::algorithm(2),working_fitch_leaf_access::stream,prepared,e,&plan)&&index.bind_lane(tree,query,lane,e));
  CHECK(prepared.support_cache_rows==2&&prepared.support_cache_bytes==208&&prepared.support_cache_build_cells==6);
  out.score=index.baseline_score();out.ua=index.baseline_ua_score();
  for(size_t i=0;i<count;++i){if(pairs[i].valid){spr_result move{};spr_trial_token token{};
      REQUIRE(tree.begin_trial(pairs[i].src,pairs[i].dst,move,token,e));working_fitch_metrics full{};uint64_t score{},ua{};
      REQUIRE(score_working_tree(tree,full_memory,hc::algorithm(),working_fitch_leaf_access::stream,full,e)&&
        lane.score_trial(tree,move,hc::algorithm(2),queries,score,ua,e));
      CHECK(score==pairs[i].score&&ua==pairs[i].ua&&full.score==score&&full.ua_score==ua&&!full_memory.current());
      REQUIRE(tree.rollback_scratch_trial(token,e));}
    if((i+1)%5==0||i+1==count)out.prefix[i/5]=queries;
  }
  lane={};index.release();CHECK(!retained.current()&&!query.current()&&!tree.trial_pending());
}
void science(unsigned variant,unsigned workers){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};
  REQUIRE(final_context_test::emit(hc::fixture(variant),source,hc::options(&source_memory),e));rt::model model{};rt::pair expected[rt::pair_capacity]{};size_t count{};
  REQUIRE(model.initialize(source)&&model.enumerate(2,expected,count));CHECK(count==(variant==1?128u:116u));fitch_test::frozen frozen{source};
  const uint64_t second=variant==1?4:2;reference oracle{};explicit_control(source,expected,count,second,oracle);
  CHECK(oracle.score==(variant==2?7u:6u)&&oracle.ua==uint64_t(variant==2));
  // The competing zero-frequency row has an observably different prefix
  // cost, so either a wrong degree order or a wrong ID tie must fail below.
  if(variant){reference alternate{};explicit_control(source,expected,count,second==2?4:2,alternate);bool differs{};
    for(size_t p=0;p<(count+4)/5;++p)differs|=oracle.prefix[p].edge_site_cells!=alternate.prefix[p].edge_site_cells;CHECK(differs);}
  sampling_executor executor{};REQUIRE(executor.initialize(workers,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=256*mib},e));
  // Full-Fitch and uncached indexed complete journals agree independently on
  // every candidate, including invalid source/sibling suppression pairs.
  for(unsigned full=0;full<2;++full){hc::bank b{};auto packet=b.job(source,workers,0,count);sampling_spr_batch_metrics batch{};
    if(full)packet.scan.operation.scoring=working_fitch_scoring::full_tree;
    REQUIRE(executor.run_radius_spr_ranked_packets(packet,batch,e));journal(b.pairs,expected,count);
    CHECK(packet.scan.report.scan.complete&&packet.scan.report.scan.baseline_score==oracle.score&&packet.scan.report.scan.baseline_ua_score==oracle.ua&&
      packet.scan.report.scan.pairs==count&&!packet.scan.report.scan.index.support_cache_rows);drained(b,workers);}
  uint64_t uncached_edges{},one_row_edges{};
  for(uint64_t completed=1;completed<=(count+4)/5;++completed){hc::bank b{};auto packet=b.job(source,workers,2);sampling_spr_batch_metrics batch{};
    REQUIRE(executor.run_radius_spr_ranked_prefix(packet,completed,batch,e));const auto& m=packet.scan.report.scan.index;const auto& want=oracle.prefix[completed-1];
    const auto end=completed*5<count?completed*5:count,begin=(completed-1)*5;
    journal(b.pairs,expected+begin,end-begin);CHECK(packet.packets.last_begin==begin&&packet.packets.last_end==end&&
      m.prepared&&m.support_cache_request_planned&&m.support_cache_rows==2&&m.support_cache_bytes==208&&m.support_cache_build_cells==6&&
      m.support_cache_plan_pairs==5&&m.support_cache_plan_entries==source.nodes.size()&&m.support_cache_plan_bytes==8*source.nodes.size()&&
      m.support_cache_plan_ancestor_visits==(variant?14u:12u)&&m.support_cache_plan_weight==(variant?24u:32u)&&
      m.queries==want.queries&&m.node_site_cells==want.node_site_cells&&m.edge_site_cells==want.edge_site_cells&&
      m.support_cache_query_cells==want.support_cache_query_cells&&m.support_cache_delta_cells==want.support_cache_delta_cells);
    CHECK(packet.checkpoint.baseline_score==oracle.score&&packet.checkpoint.baseline_ua_score==oracle.ua&&
      packet.checkpoint.scored_pairs==want.queries&&packet.checkpoint.neighborhood_complete==(end==count)&&
      packet.checkpoint.prefix_limited==(end<count));drained(b,workers);
  }
  if(!variant){constexpr uint64_t row_counts[]{0,1,16};for(uint64_t rows:row_counts){hc::bank b{};auto packet=b.job(source,workers,rows);sampling_spr_batch_metrics batch{};
      REQUIRE(executor.run_radius_spr_ranked_prefix(packet,24,batch,e));const auto& m=packet.scan.report.scan.index;
      CHECK(m.support_cache_rows==(rows==16?2u:rows)&&m.support_cache_bytes==(rows==16?208u:104*rows));
      if(!rows)uncached_edges=m.edge_site_cells;else if(rows==1)one_row_edges=m.edge_site_cells;
      else CHECK(m.edge_site_cells==oracle.prefix[23].edge_site_cells&&m.support_cache_plan_weight==32);
      drained(b,workers);}
    CHECK(oracle.prefix[23].edge_site_cells<one_row_edges&&one_row_edges<uncached_edges);
    // An unused backfill row changes preparation, but no first-packet reads.
    hc::bank b{};auto packet=b.job(source,workers,1);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_ranked_prefix(packet,1,batch,e));
    CHECK(packet.scan.report.scan.index.edge_site_cells==oracle.prefix[0].edge_site_cells&&packet.scan.report.scan.index.support_cache_plan_weight==32);drained(b,workers);
  }
  CHECK(frozen.unchanged(source));
}
bool source_payload(const fitch_test::frozen& before,const graph& source){bool same=before.count==fitch_test::frozen::size(source);
  if(same)before.transfer(source,nullptr,same);return same&&!memcmp(&before.metrics,&source.metrics,sizeof before.metrics)&&
    !memcmp(&before.genomes,&source.genome_storage.metrics(),sizeof before.genomes);}
bool detached(const graph& g,const rt::model& model,bool decoded_pb=false){uint64_t score{},ua{},dense{},map[rt::capacity]{};int32_t assigned[rt::capacity][3]{};
  if(!model.score(score,ua,assigned)||score!=3||ua||g.nodes.size()!=model.count||g.edges.size()+1!=model.count||g.mutations.size()!=score||g.alleles.size()!=score||g.samples.size()!=14||
      g.reference_sequence.size!=3||g.reference_id.size||g.newick.size)return false;
  for(unsigned p=0;p<3;++p)if(g.strings[g.reference_sequence.offset+p]!='A')return false;
  for(uint64_t n=0;n<model.slots;++n)if(model.nodes[n].active){map[n]=dense;const auto& node=g.nodes[dense];
    if(node.kind!=model.nodes[n].kind||(!decoded_pb&&node.source_id!=int64_t(n)))return false;
    for(unsigned p=0;p<3;++p)if(fitch_test::base(g,dense,int32_t(p+1))!=assigned[n][p])return false;
    if(n>=4&&n<18){if(node.sample_count!=1||!node.compat_sample_present)return false;const auto name=g.samples[node.samples_begin];
      if(name.size!=1||g.strings[name.offset]!=uint8_t('a'+n-4)||!fitch_test::same_text(g,name,g,node.compat_sample))return false;
    }else if(node.sample_count||node.compat_sample_present)return false;++dense;}
  uint64_t edge{};for(uint64_t n=0;n<model.slots;++n)if(model.nodes[n].active)for(uint64_t c=0;c<model.nodes[n].degree;++c){const auto child=model.nodes[n].children[c],old=model.nodes[child].incoming;const auto& out=g.edges[edge++];
    if(out.parent!=map[n]||out.child!=map[child]||out.clade!=c||(!decoded_pb&&out.source_id!=int64_t(old))||memcmp(&out.weight,&model.edges[old].weight,4))return false;uint64_t changes{};
    for(unsigned p=0;p<3;++p)if(assigned[n][p]!=assigned[child][p]){if(changes>=out.mutation_count)return false;const auto& mutation=g.mutations[out.mutation_begin+changes++];
      // Native PB omits the explicit reference flag; decoded mutations retain
      // the same exact transition and genomes with has_reference=false.
      if(mutation.position!=int32_t(p+1)||mutation.parent!=assigned[n][p]||mutation.has_reference==decoded_pb||mutation.reference||mutation.allele_count!=1||g.alleles[mutation.alleles_begin]!=assigned[child][p]||mutation.chromosome.size)return false;}
    if(changes!=out.mutation_count)return false;}
  return edge==g.edges.size();
}
void resident(const char* path,const char* directory,unsigned workers){memory_budget main{64*mib},scratch{16*mib},writer{8*mib};error e{};
  auto settings=larch3_test::options(storage_backend::cdra,workers);settings.radius_scoring=working_fitch_scoring::affected_ancestors;settings.max_search_leaves=16;
  {larch3::workspace workspace{main,settings};larch3::object_handle source{},out{};REQUIRE(workspace.load("source",path,source,e));const auto* input=workspace.graph_view(source,e);REQUIRE(input);
    rt::model expected{};REQUIRE(expected.initialize(*input));rt::pair first[rt::pair_capacity]{},last[rt::pair_capacity]{};size_t initial{},remaining{};
    REQUIRE(expected.enumerate(2,first,initial));CHECK(initial==116&&first[16].src==4&&first[16].dst==5&&first[16].score==3&&!first[16].ua);
    for(size_t i=0;i<initial;++i)CHECK(!first[i].valid||first[i].score>=3);expected.apply(4,5);REQUIRE(expected.enumerate(2,last,remaining));
    for(size_t i=0;i<remaining;++i)CHECK(!last[i].valid||last[i].score>=3);fitch_test::frozen frozen{*input};larch3::resident_spr_checkpoint_report report{};
    REQUIRE(workspace.spr_checkpoint("owned",source,{2,128,5,26,2,0,2},out,report,e));const auto& r=report.retained;const auto& c=r.cohort;
    CHECK(report.verified&&report.published&&report.improved&&report.baseline_score==6&&report.score==3&&!report.ua_score&&
      r.committed_moves==1&&r.completed_scans==2&&r.converged&&!r.prefix_no_improvement&&!r.commit_limit_reached&&
      c.cache_builds==1&&c.cache_reuses==1&&c.cache_promotions==1&&c.promotions_completed==1&&c.promoted_lanes==workers&&
      c.cache_preparation.support_cache_rows==2&&c.cache_preparation.support_cache_bytes==208&&c.cache_preparation.support_cache_plan_pairs==5&&
      c.cache_preparation.support_cache_plan_weight==32&&c.cache_maintenance.support_cache_old_mask_bytes&&c.cache_maintenance.support_cache_write_cells&&
      !c.cache_maintenance.support_cache_evicted_rows&&!report.controller.current_bytes&&!report.main_working.current_bytes);
    // Loaded graphs share MAIN with workspace bookkeeping. Publication changes
    // that budget's history while these source bytes and source metrics stay fixed.
    const auto* output=workspace.graph_view(out,e);REQUIRE(output);CHECK(rt::exact_output(*input,expected,*output));CHECK(source_payload(frozen,*input));
    for(unsigned i=0;i<workers;++i)CHECK(!report.lane_working[i].current_bytes&&!report.lane_scoring[i].current_bytes);
    REQUIRE(workspace.drop_graph(source,e));output=workspace.graph_view(out,e);REQUIRE(output);CHECK(detached(*output,expected)&&
      validate_semantics(*output,hc::options(&scratch,output),e)&&validate_semantics_dense(*output,hc::options(&scratch,output),e));
    char saved[512]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,workers);native_save_metrics encoded{};larch3::object_handle reloaded{};
    REQUIRE(workspace.save_graph(out,saved,writer,e,encoded)&&workspace.load("reloaded",saved,reloaded,e)&&workspace.drop_graph(out,e));
    const auto* roundtrip=workspace.graph_view(reloaded,e);REQUIRE(roundtrip);CHECK(detached(*roundtrip,expected,true));CHECK(encoded.bytes_written==encoded.encoded_bytes);
    CHECK(validate_semantics(*roundtrip,hc::options(&scratch,roundtrip),e)&&validate_semantics_dense(*roundtrip,hc::options(&scratch,roundtrip),e));
    REQUIRE(workspace.drop_graph(reloaded,e));CHECK(!unlink(saved));
  }CHECK(!main.current()&&!scratch.current()&&!writer.current());
}
}
int main(){for(unsigned variant=0;variant<3;++variant){science(variant,1);science(variant,4);}
  char directory[]="/tmp/ogi-hybrid-support-cache-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{16*mib},writer{8*mib};graph source{};error e{};if(!final_context_test::emit(hc::fixture(),source,hc::options(&memory),e)||!save_native(source,path,writer,e))return 1;}
  resident(path,directory,1);resident(path,directory,4);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("hybrid rows preserve every candidate, degree/ID fill order, retained promotion and source-free PB payload");return failures?1:0;}
