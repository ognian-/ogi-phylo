#include "collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ac=all_collect_test;
namespace ct=collect_test;
namespace {
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"retained ALL science assertion at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
void literal_truth(){
  for(unsigned k=0;k<=6;++k){const auto p=ac::prefix(k);
    CHECK(p.nodes==ac::prefix_nodes[k]&&p.count==ac::prefix_edges[k]&&p.mutations==ac::prefix_mutations[k]);}
  const auto p=ac::prefix(6);uint64_t scores[16]{},count{};
  REQUIRE(ac::world_scores(p,0,scores,count));
  for(uint64_t i=1;i<count;++i){auto v=scores[i];auto at=i;while(at&&scores[at-1]>v){scores[at]=scores[at-1];--at;}scores[at]=v;}
  constexpr uint64_t expected[8]{2,3,3,3,3,4,5,8};CHECK(count==8);
  for(uint64_t i=0;i<count&&i<8;++i)CHECK(scores[i]==expected[i]);
  // Original ordinal4 duplicates ordinal0's topology/genomes, but changes its
  // BCDE→c edge7 to1. It MUST remain a physical input, not a dedup omission.
  const auto a=ac::endpoint(0),b=ac::endpoint(4);
  CHECK(a.nodes==10&&b.nodes==10&&a.count==9&&b.count==9&&a.mutations==3&&b.mutations==3);
  for(uint64_t e=0;e<a.count;++e){bool found=false;for(uint64_t j=0;j<b.count;++j)
      found|=a.edges[e].parent==b.edges[j].parent&&a.edges[e].child==b.edges[j].child;CHECK(found);}
  const auto before=ac::prefix(4),after=ac::prefix(5);unsigned changed{};
  for(uint64_t e=0;e<before.count;++e)for(uint64_t j=0;j<after.count;++j)
    if(before.edges[e].parent==after.edges[j].parent&&before.edges[e].child==after.edges[j].child&&
       ac::fc::bits(before.edges[e].weight)!=ac::fc::bits(after.edges[j].weight)){
      ++changed;CHECK(before.edges[e].parent==14&&before.edges[e].child==7&&
                      before.edges[e].weight==7&&after.edges[j].weight==1);}
  CHECK(changed==1&&ac::source_nodes(1)==81&&ac::source_edges(1)==75&&ac::duplicate_nodes(1)==49&&
        ac::duplicate_edges(1)==29&&ac::duplicate_nodes(3)==175&&ac::duplicate_edges(3)==155);
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report begin{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,begin,e)&&
    begin.base_added&&begin.status.nodes==11&&begin.status.edges==12&&w.drop_graph(source,e);
}
void observations(const larch3::resident_merger_collect_all_report& r,
                  const larch3::workspace_options& o,uint64_t held){
  const auto c=r.count,used=o.workers<c?o.workers:c;const auto& p=r.phase;
  CHECK(r.attempted&&r.completed&&!r.cancelled&&r.problem==errc::none&&r.caller_report_bytes==sizeof(r)&&
    r.sample_seed==1979&&r.start==12&&r.radius==3&&r.pair_cap==28&&r.baseline_added==c&&
    r.alternatives_added==6*c&&r.replay_batches_attempted==6&&r.replay_batches_verified==6&&
    r.replay_batches_completed==6&&r.before.nodes==11&&r.before.edges==12&&r.status.nodes==25&&
    r.status.edges==46&&r.status.phase==larch3::merger_phase::ready&&!r.status.retained.dirty&&
    r.reserved_bytes==held+o.output_bytes+o.controller_bytes+c*(o.working_bytes+o.output_bytes));
  CHECK(r.initial.complete&&r.initial.validated&&r.initial.nodes==11&&r.initial.edges==12&&
    r.initial.mutations==11&&p.sample_seed==1979&&p.start==12&&p.count==c&&p.radius==3&&p.pair_cap==28&&
    !p.max_moves&&!p.published&&p.preparation.prepared&&p.preparation.minimum_mutations==5&&
    p.sampling.succeeded==c&&p.search.succeeded==c&&p.search.workers_used==used&&
    r.baseline_batch.succeeded==c&&p.publication.succeeded==c&&r.last.rank==5&&r.last.eligible==c&&
    r.last.added==c&&r.last.batch.succeeded==c&&r.last.batch.workers_used==used);
  CHECK(p.native_source_current_bytes==p.search_source_current_bytes&&
    p.native_source_current_bytes==r.baseline_source_current_bytes&&
    p.native_source_current_bytes==r.last.source_current_bytes&&
    r.last.source_current_bytes==p.publication_source_current_bytes&&
    p.native_controller_current_bytes&&p.search_controller_current_bytes&&r.last.controller_current_bytes&&
    p.search.aggregate_reserved_bytes==p.search_source_current_bytes+p.search_controller_current_bytes+
      c*(o.working_bytes+o.output_bytes)&&
    r.last.batch.aggregate_reserved_bytes==r.last.source_current_bytes+r.last.controller_current_bytes+
      c*(o.working_bytes+o.output_bytes));
  for(size_t i=0;i<c;++i){const auto& j=p.jobs[i];const auto& s=j.search;
    const auto& b=r.baseline[i];const auto& last=r.last.jobs[i];const auto& a=last.assignment;
    CHECK(j.id==12+i&&!j.source.owner&&j.initialized&&j.search_status==sampling_job_status::succeeded&&
      s.complete&&!s.incomplete&&!s.cancelled&&s.baseline_score==4&&!s.baseline_ua_score&&
      s.pairs==28&&s.invalid_pairs==8&&s.scored_pairs==20&&s.profitable_pairs==6&&s.ties==14&&!s.worse&&
      s.query_count==21&&s.ranked_moves==6&&s.node_slots==30&&s.edge_slots==89&&
      s.live_nodes==10&&s.live_edges==9&&r.alternatives_added_per_row[i]==6&&
      j.working.node_slots==36&&j.working.edge_slots==113&&j.working.trial_started==26&&
      j.working.trial_rolled_back==26&&!j.working.trial_committed&&
      b.attempted&&b.verified&&b.add_attempted&&b.added&&b.nodes==10&&b.edges==9&&b.compact_mutations==5&&
      b.mutations==4&&b.alleles==4&&b.score==4&&!b.ua_score&&
      last.eligible&&last.begun&&last.rolled_back&&last.selected.candidate_index==27&&
      last.selected.src==9&&last.selected.dst==4&&last.selected.lca==3&&last.selected.score==3&&!last.selected.ua_score&&
      a.attempted&&a.verified&&a.add_attempted&&a.added&&a.nodes==10&&a.edges==9&&a.compact_mutations==5&&
      a.mutations==3&&a.alleles==3&&a.score==3&&!a.ua_score&&
      j.compact.mutations==5&&j.reassignment.score==3&&!j.reassignment.ua_score&&
      r.working[i].limit_bytes==o.working_bytes&&!r.working[i].current_bytes&&
      r.assigned[i].limit_bytes==o.output_bytes&&!r.assigned[i].current_bytes);
  }
  // Whole temporary histories occur ONCE; cumulative MERGE includes the seed
  // and each baseline/directed occurrence, including the repeated topology.
  CHECK(!r.source_budget.current_bytes&&!r.controller.current_bytes&&
    r.merge.graphs_added==ac::graphs(c)&&r.merge.source_nodes==ac::source_nodes(c)&&
    r.merge.source_edges==ac::source_edges(c)&&r.merge.duplicate_nodes==ac::duplicate_nodes(c)&&
    r.merge.duplicate_edges==ac::duplicate_edges(c)&&r.merge.add_calls==ac::graphs(c)&&
    r.merge.add_successes==ac::graphs(c)&&!r.merge.add_failures&&
    r.merge.add_projection_work.edges==ac::projection_edges(c)&&
    r.merge.add_projection_work.mutation_records==ac::projection_mutations(c)&&
    r.merge.add_alternative_work.edges==2&&r.merge.add_alternative_work.mutation_records==4);
}
void scientific(const char* path,storage_backend storage,uint32_t workers,size_t count){
  auto options=larch3_test::options(storage,workers);memory_budget main{64*ac::mib},scratch{16*ac::mib};error e{};
  {
    larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{},out{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);
    fitch_test::frozen frozen{*old};const auto held=w.reserved_bytes(),current=main.current();
    larch3::resident_merger_collect_all_report r{};
    REQUIRE(w.collect_merger_all(h,1979,12,count,3,28,r,e));observations(r,options,held);
    CHECK(w.object_count()==1&&w.reserved_bytes()==held&&main.current()==current&&frozen.unchanged(*old)&&
          r.merge.snapshot_calls==2);
    REQUIRE(w.publish_merger_prepared("out",h,out,pub,e));const auto* final=w.graph_view(out,e);REQUIRE(final);
    CHECK(pub.common.published&&pub.common.validated&&pub.common.merge.graphs_added==ac::graphs(count)&&
          pub.common.merge.snapshot_calls==3&&frozen.unchanged(*old));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!retired.released.current_bytes&&frozen.unchanged(*old));
    // Ownership/copy ledgers were observed above, BEFORE the dense oracle.
    CHECK(validate_semantics(*final,{.memory=&scratch},e)&&ac::science(*final,ac::prefix(6))&&
          old->nodes.size()==11&&old->edges.size()==12&&old->mutations.size()==11);
    larch3::object_handle outputs[]{prior,out};larch3::resident_validation_report validation{};
    REQUIRE(w.validate_graphs(outputs,2,validation,e));CHECK(validation.batch.succeeded==2);
    REQUIRE(w.drop_graph(prior,e)&&w.drop_graph(out,e));CHECK(!w.object_count());
  }
  CHECK(!main.current());
}
void old_top4_contrast(const char* path){
  auto options=larch3_test::options(storage_backend::chain,1);memory_budget main{64*ac::mib};error e{};
  {larch3::workspace w{main,options};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::resident_merger_collect_report r{};REQUIRE(w.collect_merger(h,1979,12,1,3,28,4,r,e));
    CHECK(r.max_moves==4&&r.alternatives_added==4&&r.merge.graphs_added==6&&r.status.nodes==23&&r.status.edges==41&&
          r.rank[0].jobs[0].selected.candidate_index==10&&r.rank[1].jobs[0].selected.candidate_index==8);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("ranked",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(ct::science(*g,3,4)&&g->mutations.size()==25&&!ac::science(*g,ac::prefix(6)));w.clear();}
  CHECK(!main.current());
}
} // namespace
int main(){
  literal_truth();char directory[]="/tmp/ogi-collect-all-science-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget source_memory{32*ac::mib},writer{8*ac::mib};graph source{};error e{};
    if(!ct::emit(source,{.memory=&source_memory},e)||!save_native(source,path,writer,e))return 1;}
  scientific(path,storage_backend::chain,1,1);
  scientific(path,storage_backend::chain,1,3);
  scientific(path,storage_backend::cdra,4,3);
  scientific(path,storage_backend::cdra,4,4);
  old_top4_contrast(path);
  CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("retained ALL six traversal imports, literal25/46/28 union, physical histories and source-free P1/P4 science passed");
  return failures?1:0;
}
