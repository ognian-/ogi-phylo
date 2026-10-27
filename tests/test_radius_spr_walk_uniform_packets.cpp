#include "weighted_radii_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace wt=radius_walk_test;namespace rt=radius_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"uniform packet walk science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory,const graph* source=nullptr){load_options o{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=1024,.max_edges=4096};if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
bool live(const working_tree& tree,const wt::model& m){if(!tree.usable()||tree.trial_pending()||tree.root()!=m.root||tree.node_slots()!=m.slots||tree.edge_slots()!=m.edge_slots||tree.live_node_count()!=m.count||tree.live_edge_count()+1!=m.count)return false;
  for(uint64_t n=0;n<m.slots;++n){const auto& a=tree.node_at(n);const auto& b=m.nodes[n];if(a.active!=b.active)return false;if(!a.active)continue;
    if(a.kind!=b.kind||a.child_count!=b.degree||(n!=m.root&&a.parent_edge!=b.incoming))return false;auto edge=a.first_child;
    for(uint64_t c=0;c<b.degree;++c){if(edge==spr_no_id||tree.edge_at(edge).child!=b.children[c])return false;edge=tree.edge_at(edge).next;}if(edge!=spr_no_id)return false;
    for(unsigned site=0;site<3;++site){bool present{};int32_t value{};error e{};if(!tree.source()->genome_storage.lookup(a.genome,int32_t(site+1),present,value,e)||(present?value:0)!=b.bases[site])return false;}}
  for(uint64_t e=0;e<m.edge_slots;++e){const auto& a=tree.edge_at(e);const auto& b=m.edges[e];if(a.active!=b.active||(a.active&&(a.parent!=b.parent||a.child!=b.child||fc::bits(a.weight)!=fc::bits(b.weight))))return false;}return true;}
bool current(const working_tree& main,const graph& source,graph& out,memory_budget& memory,uint64_t score,uint64_t ua){graph projection{};working_fitch_job q{};
  q.input=&main;q.memory=&memory;q.options=options(&memory,&source);q.algorithm={2,8,1000000};q.mode=working_fitch_mode::compact_snapshot;q.projection=&projection;q.output=&out;
  return run_working_fitch(q)&&q.score==score&&q.ua_score==ua;}
void source_free(const graph (&out)[2],const wt::model (&models)[2]){memory_budget scratch{16*mib};error e{};CHECK(fitch_test::payload(out[0],out[1]));
  for(unsigned i=0;i<2;++i){const auto& g=out[i];const auto& m=models[i];uint64_t score{},ua{},dense{},logical[wt::capacity]{},changes{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));
    CHECK(g.nodes.size()==m.count&&g.edges.size()+1==m.count&&g.mutations.size()==score&&g.alleles.size()==score);for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){logical[dense]=n;CHECK(g.nodes[dense].source_id==int64_t(n));for(unsigned site=0;site<3;++site)CHECK(fitch_test::base(g,dense,int32_t(site+1))==assigned[n][site]);++dense;}
    for(uint64_t edge=0;edge<g.edges.size();++edge){const auto& arc=g.edges[edge];uint64_t cursor{};for(unsigned site=0;site<3;++site){const auto p=assigned[logical[arc.parent]][site],c=assigned[logical[arc.child]][site];if(p==c)continue;REQUIRE(cursor<arc.mutation_count);
        const auto& mutation=g.mutations[arc.mutation_begin+cursor++];CHECK(mutation.position==int32_t(site+1)&&mutation.parent==p&&mutation.has_reference&&!mutation.reference&&mutation.allele_count==1&&g.alleles[mutation.alleles_begin]==c&&!mutation.chromosome.size);++changes;}CHECK(cursor==arc.mutation_count);}
    CHECK(changes==score&&validate_semantics(g,options(&scratch,&g),e)&&validate_semantics_dense(g,options(&scratch,&g),e));}CHECK(!scratch.current());}
struct owner{memory_budget work{4*mib},score{8*mib};working_tree tree{};};
struct bank{owner owners[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_rank rank[1]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=&owners[i].tree,.working_memory=&owners[i].work,.memory=&owners[i].score};}};
struct lookup_gold{uint64_t scan_packets{},lookup_packets{},lookup_raw{},lookup_valid{},tasks{},last_begin{},last_end{};};
uint64_t packets(uint64_t pairs){return (pairs+4)/5;}
uint64_t tasks(uint64_t pairs){const auto tail=pairs%5;return 4*(pairs/5)+(tail<4?tail:4);}
lookup_gold lookup(const wt::transcript& t){lookup_gold p{};for(uint64_t k=0;k<t.completed;++k){const auto& s=t.steps[k];const auto end=(s.chosen/5+1)*5<s.count?(s.chosen/5+1)*5:s.count;
    p.scan_packets+=packets(s.count);p.lookup_packets+=packets(end);p.lookup_raw+=end;p.tasks+=tasks(s.count)+tasks(end);for(uint64_t i=0;i<end;++i)p.lookup_valid+=s.pairs[i].valid;
    p.last_begin=(s.chosen/5)*5;p.last_end=end;}return p;}
void observe(const radius_spr_walk_job& j,const wt::transcript& p){const auto& r=j.report;CHECK(j.status==sampling_job_status::succeeded&&r.score_known&&r.initial_score==p.initial_score&&r.initial_ua_score==p.initial_ua&&r.completed_steps==p.completed&&r.accepted_steps==p.accepted&&
    r.pairs==p.pairs&&r.scored_pairs==p.scored&&r.invalid_pairs==p.invalid&&r.query_count==p.queries&&r.initial_rng_state==p.initial_rng&&r.final_rng_state==p.final_rng&&r.rng_draws==p.draws&&r.score==p.score&&r.ua_score==p.ua);
  for(unsigned k=0;k<p.completed;++k){const auto& a=j.steps[k];const auto& b=p.steps[k];const auto& q=b.pairs[b.chosen];CHECK(a.committed&&a.chosen_index==b.chosen&&a.chosen_ordinal==b.ordinal&&a.eligible==b.eligible&&a.src==q.src&&a.dst==q.dst&&a.lca==q.lca&&a.chosen_score==q.score&&a.chosen_ua_score==q.ua&&a.move.new_parent==b.move.new_parent&&
      a.initial_rng_state==b.initial_rng&&a.final_rng_state==b.final_rng&&a.rng_draws==b.draws&&a.main_history==radius_spr_walk_main_history::commits_only&&!a.history_complete&&!a.history_attempted&&!a.history_completed&&a.scan.node_slots==b.scan_nodes&&a.scan.edge_slots==b.scan_edges);}}
void last(const radius_spr_ranked_packet_job& packet,const bank& storage,const wt::step& step,const wt::model& before,const lookup_gold& p){const auto& j=packet.scan;const auto& scan=j.report.scan;uint64_t valid_prefix{};for(uint64_t i=0;i<p.last_end;++i)valid_prefix+=step.pairs[i].valid;
  CHECK(!j.report.journal_complete&&j.report.trial_history==spr_trial_history::reuse_scratch&&packet.packets.enumeration_complete&&packet.packets.attempted_packets==packets(p.last_end)&&packet.packets.completed_packets==packets(p.last_end)&&packet.packets.last_begin==p.last_begin&&packet.packets.last_end==p.last_end&&
    scan.baseline_scored&&scan.baseline_score==step.baseline&&scan.baseline_ua_score==step.ua&&scan.pairs==step.count&&scan.scored_pairs==valid_prefix&&scan.invalid_pairs==p.last_end-valid_prefix&&scan.query_count==valid_prefix&&scan.complete==(p.last_end==step.count)&&!scan.incomplete&&!scan.cancelled&&!scan.ranked_moves&&!scan.index.prepared);
  if(j.operation.scoring==working_fitch_scoring::affected_ancestors)CHECK(scan.index.queries==valid_prefix);
  const auto width=p.last_end-p.last_begin,active=width<4?width:4;CHECK(packet.packets.last_batch.started&&packet.packets.last_batch.submitted==active&&packet.packets.last_batch.succeeded==active&&packet.packets.last_batch.workers_used==active&&!packet.packets.last_batch.failed&&!packet.packets.last_batch.cancelled);
  uint64_t begin=p.last_begin;for(unsigned lane=0;lane<4;++lane){const auto& l=j.lanes[lane];CHECK(l.initialized&&!storage.owners[lane].tree.memory()&&!storage.owners[lane].work.current()&&!storage.owners[lane].score.current());
    if(lane>=active){CHECK(!l.begin&&!l.end&&!l.report.attempted);continue;}const auto end=begin+width/active+(lane<width%active);CHECK(l.begin==begin&&l.end==end&&l.status==sampling_job_status::succeeded);uint64_t valid{};
    for(uint64_t i=begin;i<end;++i){const auto& a=j.candidates[i-p.last_begin];const auto& b=step.pairs[i];CHECK(a.attempted&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.valid==b.valid&&a.scored==b.valid&&a.problem==(b.valid?errc::none:errc::invalid_graph)&&a.node_slots==before.count&&a.edge_slots+1==before.count);
      if(b.valid){++valid;CHECK(a.score==b.score&&a.ua_score==b.ua);}else CHECK(a.problem_offset==b.dst);}
    CHECK(l.report.pairs==end-begin&&l.report.scored_pairs==valid&&l.report.query_count==valid&&l.report.node_slots==before.count&&l.report.edge_slots+1==before.count);begin=end;}
  CHECK(begin==p.last_end);}
void scientific(bool large,working_fitch_scoring scoring){memory_budget output_memory[2]{memory_budget{16*mib},memory_budget{16*mib}};graph output[2]{};wt::model finals[2]{};error e{};
  {memory_budget source_memory{32*mib},controller{16*mib};graph input{};REQUIRE(large?fc::emit(star(),input,options(&source_memory),e):rt::fixture(input,options(&source_memory),e,1,true));wt::model initial{};REQUIRE(initial.initialize(input));
    const unsigned count=large?2:3;const uint64_t cap=large?68:8,id=large?16:12,seed=large?1979:2718;wt::transcript gold{},legacy{};auto retained=initial;REQUIRE(wt::predict(retained,seed,id,2,cap,count,legacy));finals[0]=initial;REQUIRE(wt::predict(finals[0],seed,id,2,cap,count,gold,false));finals[1]=finals[0];const auto physical=lookup(gold);
    CHECK(gold.initial_score==(large?6u:1u)&&gold.initial_ua==(large?0u:1u)&&gold.final_rng==legacy.final_rng&&gold.pairs==(large?124u:24u)&&gold.scored==(large?122u:12u)&&gold.queries==(large?124u:15u)&&physical.lookup_valid==(large?93u:9u)&&physical.lookup_raw==(large?95u:18u)&&
      physical.scan_packets==(large?26u:6u)&&physical.lookup_packets==(large?19u:4u)&&physical.tasks==(large?176u:36u)&&finals[0].slots==(large?12u:9u)&&finals[0].edge_slots==(large?15u:17u));
    if(!large)CHECK(wt::tiny_literal(legacy,true));else CHECK(gold.steps[0].chosen==28&&gold.steps[1].chosen==61&&gold.final_rng==12565115488136481963ULL);for(unsigned k=0;k<count;++k)CHECK(gold.steps[k].chosen==legacy.steps[k].chosen&&gold.steps[k].final_rng==legacy.steps[k].final_rng&&gold.steps[k].move.new_parent==initial.slots+k);
    sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=512*mib},e));fitch_test::frozen frozen{input};
    for(unsigned mode=0;mode<2;++mode){const bool bounded=mode;memory_budget work{16*mib},score{16*mib},current_memory{16*mib};working_tree main{};REQUIRE(main.initialize(input,options(&work,&input),e,{count}));const spr_node* original[10]{};for(uint64_t n=0;n<input.nodes.size();++n)original[n]=&main.node_at(n);
      radius_spr_candidate full[128]{},small[5]{};radius_spr_walk_step records[3]{};radius_spr_walk_job walk{};walk.id=id;walk.working=&main;walk.memory=&score;walk.options=options(&score,&input);walk.algorithm={2,8,1000000};walk.operation={2,cap,count,seed};walk.scoring=scoring;
      walk.main_history=radius_spr_walk_main_history::commits_only;walk.candidates=bounded?small:full;walk.candidate_capacity=bounded?5:128;walk.steps=records;walk.step_capacity=3;walk.continuation.enabled=true;
      graph source{};compact_snapshot_metrics first{};REQUIRE(snapshot_working_tree_compact(main,source,options(&current_memory),first,e));bank storage{};radius_spr_ranked_packet_job packet{};auto& scan=packet.scan;scan.id=id;scan.source=&source;scan.logical_work=&main;scan.logical_score=gold.initial_score;scan.logical_ua_score=gold.initial_ua;
      scan.options=options(nullptr,&source);scan.algorithm=walk.algorithm;scan.operation={2,cap,scoring};scan.lanes=storage.lanes;scan.lane_count=4;scan.candidates=walk.candidates;scan.candidate_capacity=walk.candidate_capacity;scan.ranks=storage.rank;scan.rank_capacity=1;scan.trial_history=spr_trial_history::reuse_scratch;
      if(bounded){radius_spr_walk_uniform_packet_metrics metrics{};REQUIRE(executor.run_radius_spr_walk_uniform_packets(walk,packet,source,options(&current_memory),metrics,e));const auto& t=metrics.trajectory;
        CHECK(t.scan_calls==count&&t.refresh_completed==count-1&&t.submitted==physical.tasks&&t.succeeded==physical.tasks&&t.workers_requested==4&&t.workers_used==4&&!t.failed&&!t.cancelled&&t.refresh_remap_bytes==(large?88u:64u)&&
          metrics.scan_packets==physical.scan_packets&&metrics.lookup_attempted==count&&metrics.lookup_completed==count&&metrics.lookup_packets==physical.lookup_packets&&metrics.lookup_pairs==physical.lookup_raw&&metrics.lookup_scored_pairs==physical.lookup_valid&&metrics.lookup_queries==physical.lookup_valid&&
          metrics.physical_queries==gold.queries+physical.lookup_valid&&metrics.physical_queries==(large?217u:24u)&&metrics.last_lookup&&metrics.lookup_ns<=t.total_ns);
        auto before=initial;wt::transcript prefix{};REQUIRE(wt::predict(before,seed,id,2,cap,count-1,prefix,false));last(packet,storage,gold.steps[count-1],before,physical);
      }else{radius_spr_walk_trajectory_metrics metrics{};REQUIRE(executor.run_radius_spr_walk_trajectory(walk,scan,source,options(&current_memory),metrics,e));CHECK(metrics.scan_calls==count&&metrics.submitted==4*count&&metrics.succeeded==4*count&&metrics.workers_used==4&&!metrics.failed&&!metrics.cancelled);
        const auto& expected=gold.steps[count-1];for(uint64_t i=0;i<expected.count;++i){const auto& a=full[i];const auto& b=expected.pairs[i];CHECK(a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.valid==b.valid&&a.scored==b.valid);if(b.valid)CHECK(a.score==b.score&&a.ua_score==b.ua);}}
      observe(walk,gold);if(scoring==working_fitch_scoring::affected_ancestors)for(unsigned k=0;k<count;++k)CHECK(walk.steps[k].scan.index.prepared&&walk.steps[k].scan.index.queries==gold.steps[k].scored);
      CHECK(live(main,finals[mode])&&main.metrics.trial_committed==count&&main.metrics.trial_started==count&&!main.metrics.trial_rolled_back&&!score.allocation_count()&&frozen.unchanged(input));for(uint64_t n=0;n<input.nodes.size();++n)CHECK(original[n]==&main.node_at(n)&&main.node_at(n).source_node==n);
      REQUIRE(current(main,input,output[mode],output_memory[mode],gold.score,gold.ua));CHECK(wt::exact_output(input,finals[mode],output[mode]));}
    CHECK(frozen.unchanged(input));}
  source_free(output,finals);
}
} // namespace
int main(){scientific(false,working_fitch_scoring::full_tree);scientific(true,working_fitch_scoring::affected_ancestors);if(!failures)puts("bounded uniform walks preserve choices, RNG and source-free fresh payload while separating logical scans from actual lookup work");return failures?1:0;}
