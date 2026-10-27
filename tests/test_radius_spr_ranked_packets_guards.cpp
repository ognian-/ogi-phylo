#include "spr_min_collect_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace rt=radius_test;namespace ct=collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"ranked packet guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=256};}
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[6]{};radius_spr_rank ranks[5]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[5].src=917;ranks[4].src=918;}
  radius_spr_ranked_packet_job job(const graph& source,uint64_t radius=3,uint64_t cap=28,size_t packet=5,uint64_t k=4){radius_spr_ranked_packet_job out{};auto& p=out.scan;p.id=91;p.source=&source;p.options=options();p.options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};p.algorithm={2,8,1000000};
    p.operation={radius,cap};p.max_moves=k;p.lanes=lanes;p.lane_count=4;p.candidates=candidates;p.candidate_capacity=packet;p.ranks=ranks;p.rank_capacity=5;p.trial_history=spr_trial_history::reuse_scratch;return out;}
};
void joined(const bank& b,const graph& source){for(unsigned i=0;i<4;++i){CHECK(b.lanes[i].status!=sampling_job_status::running&&!b.score[i].current()&&!b.score[i].scratch_current()&&!b.trees[i].trial_pending());if(b.lanes[i].initialized){const auto& w=b.trees[i];const auto ua=w.boundary();
      CHECK(w.usable()&&w.source()==&source&&w.memory()==&b.work[i]&&w.node_slots()==source.nodes.size()&&w.edge_slots()==source.edges.size()&&w.live_node_count()==source.nodes.size()&&w.live_edge_count()==source.edges.size()&&
        w.metrics.planned_additional_node_slots==1&&!w.metrics.trial_committed&&w.metrics.trial_started==w.metrics.trial_rolled_back&&ua.storage==&source.genome_storage&&ua.genome.id==source.nodes[source.root].genome.id);}}
  CHECK(b.candidates[5].src==917&&b.ranks[4].src==918);}
void withheld(const bank& b,uint64_t k){for(uint64_t i=0;i<k;++i)CHECK(b.ranks[i].candidate_index==spr_no_id&&b.ranks[i].src==spr_no_id);}
void admission(){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};REQUIRE(ct::selected_tree(source,options(&source_memory),e));fitch_test::frozen frozen{source};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    for(unsigned i=0;i<10;++i){bank b{};auto p=b.job(source);auto& j=p.scan;sampling_spr_batch_metrics batch{};batch.submitted=77;
      if(i==0)j.candidate_capacity=0;if(i==1)j.candidate_capacity=__SIZE_MAX__;if(i==2)j.rank_capacity=3;if(i==3)j.mode=radius_spr_collect_mode::all_profitable;
      if(i==4)j.trial_history=spr_trial_history::retain_history;if(i==5)j.ranks=reinterpret_cast<radius_spr_rank*>(b.candidates);if(i==6)j.candidates=reinterpret_cast<radius_spr_candidate*>(&p.packets);
      if(i==7)b.lanes[1].memory=b.lanes[0].working_memory;if(i==8)j.logical_work=reinterpret_cast<const working_tree*>(&p.packets);if(i==9)j.rank_capacity=__SIZE_MAX__;
      const saved old{p};const saved old_batch{batch};const saved old_lanes{b.lanes};const saved old_candidates{b.candidates};const saved old_ranks{b.ranks};const auto allocations=controller.allocation_count(),current=controller.current();e={errc::io,772,"pre-proof sentinel"};const saved diagnostic{e};
      CHECK(!executor.run_radius_spr_ranked_packets(p,batch,e)&&old.matches(p)&&old_batch.matches(batch)&&old_lanes.matches(b.lanes)&&old_candidates.matches(b.candidates)&&old_ranks.matches(b.ranks)&&
        controller.allocation_count()==allocations&&controller.current()==current&&frozen.unchanged(source));for(unsigned n=0;n<4;++n)CHECK(!b.trees[n].memory()&&!b.work[n].current()&&!b.score[n].current());
      if(i==0||i==2||i==3||i==4)CHECK(e.code==errc::invalid_graph);else CHECK(diagnostic.matches(e));}
  }CHECK(!controller.current());}
void cap_and_stop(bool cancelled){memory_budget source_memory{16*mib},controller{16*mib};graph source{};error e{};REQUIRE(ct::selected_tree(source,options(&source_memory),e));fitch_test::frozen frozen{source};ogi::stop_source stop{};if(cancelled)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib,.cancellation=stop.get_token()},e));bank b{};auto p=b.job(source,3,27);const saved candidates{b.candidates};sampling_spr_batch_metrics batch{};
    CHECK(!executor.run_radius_spr_ranked_packets(p,batch,e)&&e.code==(cancelled?errc::unsupported:errc::resource_limit));const auto& n=p.scan.report;const auto& s=n.scan;const auto& packets=p.packets;
    CHECK(s.attempted&&!s.complete&&!s.ranked_moves&&!n.journal_complete&&s.cancelled==cancelled&&s.incomplete==!cancelled&&s.baseline_scored==!cancelled&&s.query_count==uint64_t(!cancelled)&&s.pairs==(cancelled?0u:27u)&&
      !s.scored_pairs&&!s.invalid_pairs&&!packets.enumeration_complete&&!packets.attempted_packets&&!packets.completed_packets&&!packets.last_begin&&!packets.last_end&&!packets.peak_packet_pairs&&!packets.last_batch.started&&
      !batch.started&&!batch.submitted&&n.reserved_bytes==source_memory.current()+controller.current()+32*mib&&batch.aggregate_reserved_bytes==n.reserved_bytes&&candidates.matches(b.candidates)&&frozen.unchanged(source));if(!cancelled)CHECK(s.baseline_score==4&&!s.baseline_ua_score&&n.initialized_lanes==1&&b.lanes[0].initialized);else CHECK(!n.initialized_lanes);
    for(unsigned i=1;i<4;++i)CHECK(!b.lanes[i].initialized&&!b.trees[i].memory());withheld(b,4);joined(b,source);
  }CHECK(!controller.current());}
void later_failure(){memory_budget source_memory{16*mib},controller{16*mib},tiny{1};graph source{};error e{};REQUIRE(rt::fixture(source,options(&source_memory),e));fitch_test::frozen frozen{source};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{};b.lanes[1].memory=&tiny;auto p=b.job(source,2,8,4,2);sampling_spr_batch_metrics batch{};
    CHECK(!executor.run_radius_spr_ranked_packets(p,batch,e)&&e.code==errc::resource_limit);const auto& n=p.scan.report;const auto& s=n.scan;const auto& packets=p.packets;
    CHECK(p.scan.status==sampling_job_status::failed&&s.attempted&&s.baseline_scored&&s.baseline_score==2&&s.baseline_ua_score==1&&s.pairs==8&&s.scored_pairs==3&&s.invalid_pairs==4&&s.query_count==5&&!s.complete&&!s.ranked_moves&&!n.journal_complete&&
      packets.enumeration_complete&&packets.attempted_packets==2&&packets.completed_packets==1&&packets.last_begin==4&&packets.last_end==8&&packets.peak_packet_pairs==4&&packets.last_batch.submitted==4&&packets.last_batch.failed==1&&packets.last_batch.succeeded==3&&!packets.last_batch.cancelled&&
      batch.started&&batch.submitted==8&&batch.succeeded==7&&batch.failed==1&&!batch.cancelled&&batch.workers_used==4&&n.reserved_bytes==source_memory.current()+controller.current()+28*mib+1&&batch.aggregate_reserved_bytes==n.reserved_bytes&&frozen.unchanged(source));
    CHECK(b.lanes[1].begin==5&&b.lanes[1].end==6&&b.lanes[1].status==sampling_job_status::failed&&b.candidates[1].src==4&&b.candidates[1].dst==3&&b.candidates[1].attempted&&b.candidates[1].valid&&!b.candidates[1].scored&&
      b.candidates[1].problem==errc::resource_limit&&b.candidates[1].node_slots==6&&b.candidates[1].edge_slots==5&&b.candidates[3].scored&&b.candidates[3].score==1&&!tiny.current());withheld(b,2);joined(b,source);
  }CHECK(!controller.current()&&!tiny.current());}
struct mapped{memory_budget original_memory{16*mib},logical_memory{16*mib},projection_memory{16*mib},source_memory{16*mib};graph original{},projection{},source{};working_tree logical{};
  bool initialize(error& e){if(!rt::fixture(original,options(&original_memory),e,0,true))return false;auto o=options(&logical_memory);o.root_boundary={&original.genome_storage,original.nodes[original.root].genome};spr_result move{};
    if(!logical.initialize(original,o,e,{8})||!logical.apply(4,3,move,e)||!logical.snapshot(projection,options(&projection_memory),e))return false;
    tree_fitch f{};auto assigned=options(&projection_memory);assigned.root_boundary={&projection.genome_storage,projection.nodes[projection.root].genome};fitch_metrics report{};auto out=options(&source_memory);out.root_boundary=assigned.root_boundary;
    return f.initialize(projection,assigned,e)&&f.reassign(source,out,{2,8,1000000},report,e)&&report.score==1&&!report.ua_score;}
};
void mapped_binding(){mapped f{};error e{};REQUIRE(f.initialize(e));CHECK(f.logical.node_slots()==7&&!f.logical.node_at(2).active&&f.logical.node_at(6).active&&f.source.nodes.size()==6&&fitch_test::base(f.source,0,1)==1);fitch_test::frozen frozen{f.source};const saved logical_metrics{f.logical.metrics};
  memory_budget controller{16*mib};{sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    for(unsigned kind=0;kind<3;++kind){bank b{};auto p=b.job(f.source,2,8,4,2);p.scan.logical_work=&f.logical;p.scan.logical_score=1;p.scan.logical_ua_score=0;sampling_spr_batch_metrics batch{};batch.submitted=77;
      const auto id=f.source.nodes[2].source_id;if(!kind)f.source.nodes[2].source_id=1;if(kind==1)p.scan.logical_ua_score=1;const saved before{p};const saved old_batch{batch};const saved candidates{b.candidates};
      const auto current=f.logical_memory.current(),allocations=f.logical_memory.allocation_count(),copies=f.logical_memory.tracked_copy_bytes();
      const bool okay=executor.run_radius_spr_ranked_packets(p,batch,e);if(!kind){CHECK(!okay&&e.code==errc::invalid_graph&&before.matches(p)&&old_batch.matches(batch)&&candidates.matches(b.candidates)&&!b.trees[0].memory());f.source.nodes[2].source_id=id;}
      else if(kind==1){CHECK(!okay&&e.code==errc::invalid_graph&&p.scan.report.scan.attempted&&p.scan.report.scan.baseline_scored&&p.scan.report.scan.baseline_score==1&&!p.scan.report.scan.baseline_ua_score&&
          !p.packets.enumeration_complete&&!p.packets.attempted_packets&&!batch.submitted&&candidates.matches(b.candidates));withheld(b,2);joined(b,f.source);}
      else{const auto& s=p.scan.report.scan;CHECK(okay&&p.scan.status==sampling_job_status::succeeded&&s.complete&&s.pairs==8&&s.scored_pairs==4&&s.invalid_pairs==4&&s.query_count==5&&!s.ranked_moves&&!p.scan.report.journal_complete&&
          p.packets.enumeration_complete&&p.packets.completed_packets==2&&p.packets.last_begin==4&&p.packets.last_end==8&&batch.submitted==8&&batch.succeeded==8&&!batch.failed&&
          s.initial_nodes==6&&s.initial_node_slots==7&&!s.node_slots&&!s.edge_slots&&b.candidates[0].src==5&&b.candidates[0].dst==6&&b.candidates[0].problem==errc::invalid_graph&&b.candidates[0].problem_offset==6);joined(b,f.source);}
      CHECK(frozen.unchanged(f.source)&&logical_metrics.matches(f.logical.metrics)&&f.logical_memory.current()==current&&f.logical_memory.allocation_count()==allocations&&f.logical_memory.tracked_copy_bytes()==copies);}
  }CHECK(!controller.current());}
} // namespace
int main(){admission();cap_and_stop(false);cap_and_stop(true);later_failure();mapped_binding();if(!failures)puts("ranked packet admission/cap/failure/mapping guards pass");return failures?1:0;}
