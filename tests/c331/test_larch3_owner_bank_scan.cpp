#include "owner_bank_fixture.hpp"
using namespace owner_bank_test;
namespace {
void lifecycle(const files& f,unsigned workers,unsigned lanes){memory_budget main{64*mib},scratch{16*mib};error e{};
  {auto o=options(workers);larch3::workspace w{main,o};inputs h{};OB_REQUIRE(open(w,f.base,f.tree,h,e));
    const auto* source=w.graph_view(h.tree,e);OB_REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();const larch3::object_handle sources[]{h.tree,h.tree};
    larch3::weighted_radius_options p{};p.scoring=scoring(lanes);p.scoring.max_moves=1;p.max_stages=3;
    p.refresh_whole=true;p.refresh_seed=1979;p.refresh_source_bytes=32*mib;larch3::resident_merger_auto_radii_report r{};
    OB_REQUIRE(w.collect_merger_auto_radii(h.merger,sources,2,12,selection(),p,r,e));
    OB_CHECK(r.completed&&r.completed_stages==3&&r.refresh_attempts==2&&r.refresh_completed==2&&r.radius_bound_reached&&r.baseline_added==6&&r.alternatives_added==4&&r.public_add_attempts==10);
    // The original literal12/10/4 belongs to inclusive delta0. This fixture
    // requests delta-1, so derive its exact admitted cost count from the
    // completed independent model with the actual public policy.
    for(unsigned stage=0;stage<3;++stage){const auto& s=r.stages[stage];rf::named_tree model{};
      weighted_best_test::prediction expected{};wr::membership empty{};
      OB_REQUIRE(rf::generation(stage,model)&&wr::predict(model.tree,uint64_t{2}<<stage,empty,p.scoring,expected));
      OB_CHECK(expected.baseline==(stage==0?4u:stage==1?3u:2u)&&!expected.ua&&expected.evaluated==(stage==2?0u:2u));
      printf("C331 scan stage=%u workers=%u lanes=%u evaluated=%llu expected=%llu scored=%llu selected=%llu\n",stage,workers,lanes,
        (unsigned long long)s.evaluated,(unsigned long long)(2*expected.evaluated),(unsigned long long)s.scored_pairs,(unsigned long long)s.selected);
      OB_CHECK(s.radius==(uint64_t{2}<<stage));OB_CHECK(s.evaluated==2*expected.evaluated);
      OB_CHECK(s.scored_pairs==2*(stage?24u:12u));OB_CHECK(s.selected==(stage==2?0u:2u));
      for(unsigned row=0;row<2;++row)OB_CHECK(s.source_generation[row]==stage&&s.initial_node_slots[row]==10);}
    for(unsigned row=0;row<2;++row)OB_CHECK(r.source_generation[row]==2&&r.working_initializations[row]==3&&r.temporary_initializations[row]==2&&r.working_ready[row]&&r.private_whole_source[row]&&
      r.retired_work[row].generations==2&&r.last.common.baseline[row].score==2&&!r.last.common.baseline[row].ua_score&&r.last_refresh.rows[row].score==2&&!r.last_refresh.rows[row].ua_score);
    const auto& bank=r.last.parallel;if(lanes==1)OB_CHECK(!bank.lanes&&!bank.attempted_scans&&!bank.working.owners&&!bank.scoring.owners);
    else OB_CHECK(bank.lanes==lanes&&bank.attempted_scans==6&&bank.completed_scans==6&&bank.initialized_lanes==6*lanes&&bank.submitted==6*lanes&&bank.succeeded==bank.submitted&&!bank.failed&&!bank.cancelled&&
      bank.pairs==168&&bank.scored_pairs==120&&bank.query_count==126&&bank.last_row==1&&bank.last_stage==2&&bank.last_generation==2&&bank.last.journal_complete&&
      bank.working.owners==lanes&&bank.scoring.owners==lanes&&bank.working.allocations&&bank.scoring.allocations&&bank.working.limit_bytes==lanes*o.working_bytes&&bank.scoring.limit_bytes==lanes*o.score_bytes);
    OB_CHECK(r.last.common.merge.graphs_added==11&&r.last.common.merge.source_nodes==111&&r.last.common.merge.source_edges==102&&r.last.common.status.nodes==19&&r.last.common.status.edges==31&&
      main.current()==current&&w.reserved_bytes()==reserved&&immutable(frozen,*source));drained(r.last);OB_CHECK(!r.refresh_source.current_bytes);
    larch3::object_handle out{};OB_REQUIRE(publish(w,h,out,e));const auto* result=w.graph_view(out,e);OB_REQUIRE(result);
    OB_CHECK(ac::science(*result,rf::complete())&&validate_semantics(*result,{.memory=&scratch},e)&&validate_semantics_dense(*result,{.memory=&scratch},e));w.clear();OB_CHECK(!main.current());
  }OB_CHECK(!main.current()&&!scratch.current());}
}
int main(){files f{};if(!f.good)return 1;lifecycle(f,1,1);lifecycle(f,1,4);lifecycle(f,4,4);
  if(!failures)puts("C331 scan owner bank: two rows, three joined source generations, exact TOTAL/UA and source-free output");return failures?1:0;}
