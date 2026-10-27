#include "weighted_radii_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace wt=radius_walk_test;namespace cp=checkpoint_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"mapped fanout scan science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
fc::model literal(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
wt::model initial(){const auto source=literal();wt::model m{};m.slots=m.count=m.source_nodes=source.nodes;m.edge_slots=source.edges;
  for(uint64_t n=0;n<source.nodes;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:source.name[n]?node_kind::leaf:node_kind::inner;for(unsigned p=0;p<3;++p)m.nodes[n].bases[p]=source.state[n][p];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
struct truth{wt::model endpoint{};cp::step walk{};wt::pair pairs[wt::pair_capacity]{};radius_spr_rank ranks[50]{};uint64_t id{},ranked{},valid[4]{},edge_growth[4]{};
  bool initialize(bool mapped){endpoint=initial();id=mapped?24:16;uint64_t rng=wt::keyed(1979,id),spent{};if(!cp::advance(endpoint,rng,spent,{2,128,1,1979,0,0},walk)||!walk.scan.committed||spent)return false;
    size_t count{};if(!endpoint.enumerate(2,pairs,count)||count!=68)return false;
    for(uint64_t i=0;i<count;++i){const auto& p=pairs[i];if(!p.valid)continue;++valid[i/17];edge_growth[i/17]+=endpoint.nodes[endpoint.nodes[p.src].parent].degree==2?4:3;if(p.score>=6)continue;
      if(ranked==50)return false;radius_spr_rank value{.candidate_index=i,.src=p.src,.dst=p.dst,.lca=p.lca,.score=p.score,.ua_score=p.ua};uint64_t at=ranked++;
      while(at){const auto& a=ranks[at-1];if(a.score<value.score||(a.score==value.score&&(a.src<value.src||(a.src==value.src&&(a.dst<value.dst||(a.dst==value.dst&&a.candidate_index<value.candidate_index))))))break;
        ranks[at]=a;--at;}ranks[at]=value;}return true;}};
void literals(){constexpr uint64_t expected[2][12]{{16,24,35,45,50,58},{23,22,21,27,34,42,53,61,60,59,64,67}};
  for(unsigned family=0;family<2;++family){truth t{};REQUIRE(t.initialize(family));CHECK(t.walk.scan.count==56&&t.walk.scan.scored==56&&t.walk.scan.chosen==(family?26u:28u)&&t.walk.scan.draws==1&&t.walk.score==6&&!t.walk.ua&&
      t.endpoint.count==11&&t.endpoint.slots==67&&t.endpoint.edge_slots==180&&t.ranked==(family?12u:6u));
    for(uint64_t k=0;k<t.ranked;++k)CHECK(t.ranks[k].candidate_index==expected[family][k]&&t.ranks[k].score==5&&!t.ranks[k].ua_score);
    for(unsigned lane=0;lane<4;++lane)CHECK(t.valid[lane]==(family?(lane==1||lane==2?16u:17u):(lane<2?16u:17u)));
    if(family)CHECK(!t.pairs[24].valid&&t.pairs[24].src==5&&t.pairs[24].dst==8&&t.pairs[24].lca==66&&!t.pairs[47].valid&&t.pairs[47].src==8&&t.pairs[47].dst==5&&t.pairs[47].lca==66&&
      t.ranks[2].dst==66&&t.ranks[10].src==66&&t.ranks[11].src==66);
    else CHECK(!t.pairs[0].valid&&t.pairs[0].dst==6&&t.pairs[0].lca==66&&!t.pairs[31].valid&&t.pairs[31].dst==2&&t.pairs[31].lca==66);}}
load_options options(memory_budget* memory,const graph* source=nullptr){load_options o{.memory=memory,.storage=storage_backend::cdra,.max_nodes=1024,.max_edges=4096};
  if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
struct lane_owner{memory_budget work{4*mib},score{16*mib};working_tree tree{};};
bool same(const radius_spr_rank& a,const radius_spr_rank& b){return a.candidate_index==b.candidate_index&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.score==b.score&&a.ua_score==b.ua_score;}
void scientific(bool mapped,unsigned workers){truth t{};REQUIRE(t.initialize(mapped));memory_budget input_memory{32*mib},main_memory{8*mib},walk_memory{8*mib},output_memory{16*mib},controller{16*mib};error e{};
  {graph input{},source{};working_tree main{};REQUIRE(fc::emit(literal(),input,options(&input_memory),e)&&main.initialize(input,options(&main_memory,&input),e,{300}));
    radius_spr_candidate walk_records[128]{};radius_spr_walk_step steps[1]{};radius_spr_walk_job walk{};walk.id=t.id;walk.working=&main;walk.memory=&walk_memory;walk.options=options(&walk_memory,&input);walk.algorithm={2,8,1000000};
    walk.operation={2,128,1,1979,0,0};walk.candidates=walk_records;walk.candidate_capacity=128;walk.steps=steps;walk.step_capacity=1;REQUIRE(run_radius_spr_walk(walk));
    CHECK(walk.report.accepted_steps==1&&walk.report.neutral_commits==1&&walk.report.last.chosen_index==t.walk.scan.chosen&&walk.report.initial_rng_state==t.walk.scan.initial_rng&&walk.report.final_rng_state==t.walk.scan.final_rng&&
      walk.report.rng_draws==1&&main.node_slots()==67&&main.edge_slots()==180&&!walk_memory.current());
    {graph projection{};working_fitch_job output{};output.input=&main;output.memory=&output_memory;output.options=options(&output_memory);output.algorithm=walk.algorithm;output.mode=working_fitch_mode::compact_snapshot;output.projection=&projection;output.output=&source;
      REQUIRE(run_working_fitch(output));CHECK(output.score==6&&!output.ua_score&&source.nodes.size()==11&&source.edges.size()==10&&source.nodes[10].source_id==66);}
    bool present{};int32_t cached{};REQUIRE(input.genome_storage.lookup(main.node_at(66).genome,1,present,cached,e));CHECK((present?cached:0)==0&&fitch_test::base(source,10,1)==(mapped?1:0));
    // Fresh Fitch changes the CT interior A->C. The full relation must preserve
    // topology, leaves and fixed UA while accepting that reassignment.
    fitch_test::frozen frozen_source{source},frozen_input{input};const auto main_metrics=main.metrics;const auto current=main_memory.current(),allocations=main_memory.allocation_count(),copies=main_memory.tracked_copy_bytes();
    {lane_owner owners[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate records[128]{};radius_spr_rank ranks[50]{};
      for(unsigned i=0;i<4;++i){lanes[i].working=&owners[i].tree;lanes[i].working_memory=&owners[i].work;lanes[i].memory=&owners[i].score;}
      sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=256*mib},e));radius_spr_parallel_job job{};
      job.id=t.id;job.source=&source;job.logical_work=&main;job.logical_score=6;job.logical_ua_score=0;job.options=options(nullptr,&source);job.algorithm=walk.algorithm;job.operation={2,128};job.max_moves=50;
      job.lanes=lanes;job.lane_count=4;job.candidates=records;job.candidate_capacity=128;job.ranks=ranks;job.rank_capacity=50;
      const auto admission=controller.current()+output_memory.current()+main_memory.current()+input_memory.current()+80*mib;sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_parallel(job,batch,e));const auto& r=job.report.scan;
      CHECK(job.status==sampling_job_status::succeeded&&job.report.journal_complete&&job.report.active_lanes==4&&job.report.initialized_lanes==4&&job.report.reserved_bytes==admission&&batch.aggregate_reserved_bytes==admission&&
        batch.submitted==4&&batch.succeeded==4&&batch.workers_used==workers&&r.complete&&r.baseline_scored&&r.baseline_score==6&&!r.baseline_ua_score&&r.pairs==68&&r.scored_pairs==66&&r.invalid_pairs==2&&r.profitable_pairs==t.ranked&&
        r.ties==66-t.ranked&&!r.worse&&r.query_count==67&&r.ranked_moves==t.ranked&&r.initial_nodes==11&&r.initial_edges==10&&r.initial_node_slots==67&&r.initial_edge_slots==180&&!r.node_slots&&!r.edge_slots);
      for(unsigned lane=0;lane<4;++lane){const auto& l=lanes[lane];const auto& s=l.report;CHECK(l.initialized&&l.begin==17*lane&&l.end==17*(lane+1)&&l.status==sampling_job_status::succeeded&&s.pairs==17&&s.scored_pairs==t.valid[lane]&&
          s.invalid_pairs==17-t.valid[lane]&&s.query_count==t.valid[lane]&&s.initial_node_slots==11&&s.initial_edge_slots==10&&s.node_slots==11+t.valid[lane]&&s.edge_slots==10+t.edge_growth[lane]&&
          l.working->source()==&source&&l.working->live_node_count()==11&&l.working->live_edge_count()==10&&!l.working->trial_pending()&&!l.working->metrics.trial_committed&&l.working->metrics.trial_rolled_back==t.valid[lane]&&!owners[lane].score.current());
        uint64_t nodes=11,edges=10;for(uint64_t i=l.begin;i<l.end;++i){const auto& p=t.pairs[i];const auto& a=records[i];if(p.valid){++nodes;edges+=t.endpoint.nodes[t.endpoint.nodes[p.src].parent].degree==2?4:3;}
          CHECK(a.src==p.src&&a.dst==p.dst&&a.lca==p.lca&&a.attempted&&a.valid==p.valid&&a.scored==p.valid&&a.node_slots==nodes&&a.edge_slots==edges&&a.problem==(p.valid?errc::none:errc::invalid_graph));
          if(p.valid)CHECK(a.score==p.score&&a.ua_score==p.ua);else CHECK(a.problem_offset==p.dst);}}
      for(uint64_t k=0;k<t.ranked;++k)CHECK(same(ranks[k],t.ranks[k]));for(uint64_t k=t.ranked;k<50;++k)CHECK(ranks[k].candidate_index==spr_no_id);
      CHECK(!memcmp(&main.metrics,&main_metrics,sizeof main_metrics)&&main.node_slots()==67&&main.edge_slots()==180&&main_memory.current()==current&&main_memory.allocation_count()==allocations&&main_memory.tracked_copy_bytes()==copies&&
        frozen_source.unchanged(source)&&frozen_input.unchanged(input));
      // A separate serial scan on the original evolved domain is an extra
      // control; the independent pair/Sankoff oracle above is authoritative.
      memory_budget serial_memory{8*mib};radius_spr_candidate serial[128]{};radius_spr_rank chosen[50]{};radius_spr_collect_job old{};old.id=t.id;old.working=&main;old.memory=&serial_memory;old.options=options(&serial_memory,&input);old.algorithm=walk.algorithm;
      old.operation={2,128,50};old.candidates=serial;old.candidate_capacity=128;old.ranks=chosen;old.rank_capacity=50;REQUIRE(run_radius_spr_collect(old));CHECK(old.report.complete&&old.report.ranked_moves==t.ranked&&old.report.query_count==67);
      for(uint64_t i=0;i<68;++i){const auto& a=records[i];const auto& b=serial[i];CHECK(a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.valid==b.valid&&a.scored==b.scored&&a.problem==b.problem&&a.problem_offset==b.problem_offset&&(!a.scored||(a.score==b.score&&a.ua_score==b.ua_score)));}
      for(uint64_t k=0;k<t.ranked;++k)CHECK(same(chosen[k],ranks[k]));CHECK(frozen_source.unchanged(source)&&frozen_input.unchanged(input));
    }CHECK(!controller.current()&&!controller.scratch_current());
  }CHECK(!input_memory.current()&&!main_memory.current()&&!walk_memory.current()&&!output_memory.current());}
} // namespace
int main(){literals();scientific(false,1);scientific(true,4);if(!failures)puts("mapped endpoint scan preserves all68 logical records and invalid offsets while four dense ranges leave MAIN untouched and match independent Fitch/rank/RNG science");return failures?1:0;}
