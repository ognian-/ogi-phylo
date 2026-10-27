#include "weighted_radii_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace wt=radius_walk_test;namespace rt=radius_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"parallel one-step walk science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory,const graph* source=nullptr){load_options o{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=1024,.max_edges=4096};if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
radius_spr_walk_job job(working_tree& main,memory_budget& score,const graph& source,radius_spr_candidate* pairs,radius_spr_walk_step* steps,bool large,bool split){radius_spr_walk_job j{};
  j.id=large?16:12;j.working=&main;j.memory=&score;j.options=options(&score,&source);j.algorithm={2,8,1000000};j.operation={2,large?68u:8u,split?1u:large?2u:3u,large?1979u:2718u};
  j.candidates=pairs;j.candidate_capacity=128;j.steps=steps;j.step_capacity=3;j.continuation.enabled=split;return j;}
bool live(const working_tree& tree,const wt::model& m){if(!tree.usable()||tree.trial_pending()||tree.root()!=m.root||tree.node_slots()!=m.slots||tree.edge_slots()!=m.edge_slots||tree.live_node_count()!=m.count||tree.live_edge_count()+1!=m.count)return false;
  for(uint64_t n=0;n<m.slots;++n){const auto& a=tree.node_at(n);const auto& b=m.nodes[n];if(a.active!=b.active)return false;if(!a.active)continue;
    if(a.kind!=b.kind||a.child_count!=b.degree||(n!=m.root&&a.parent_edge!=b.incoming))return false;auto edge=a.first_child;
    for(uint64_t c=0;c<b.degree;++c){if(edge==spr_no_id||tree.edge_at(edge).child!=b.children[c])return false;edge=tree.edge_at(edge).next;}if(edge!=spr_no_id)return false;
    for(unsigned site=0;site<3;++site){bool present{};int32_t value{};error e{};if(!tree.source()->genome_storage.lookup(a.genome,int32_t(site+1),present,value,e)||(present?value:0)!=b.bases[site])return false;}}
  for(uint64_t e=0;e<m.edge_slots;++e){const auto& a=tree.edge_at(e);const auto& b=m.edges[e];if(a.active!=b.active||(a.active&&(a.parent!=b.parent||a.child!=b.child||fc::bits(a.weight)!=fc::bits(b.weight))))return false;}return true;}
bool current(const working_tree& main,const graph& source,graph& out,memory_budget& memory,uint64_t score,uint64_t ua){graph projection{};working_fitch_job q{};
  q.input=&main;q.memory=&memory;q.options=options(&memory,&source);q.algorithm={2,8,1000000};q.mode=working_fitch_mode::compact_snapshot;q.projection=&projection;q.output=&out;
  return run_working_fitch(q)&&q.score==score&&q.ua_score==ua;}
void step(const radius_spr_walk_step& a,const wt::step& p,bool parallel){const auto& s=a.scan;const auto& selected=p.pairs[p.chosen];
  CHECK(a.attempted&&a.completed&&a.selected&&a.committed&&!a.cancelled&&a.eligible==p.eligible&&a.chosen_ordinal==p.ordinal&&a.chosen_index==p.chosen&&a.src==selected.src&&a.dst==selected.dst&&a.lca==selected.lca&&
    a.chosen_score==selected.score&&a.chosen_ua_score==selected.ua&&a.initial_rng_state==p.initial_rng&&a.final_rng_state==p.final_rng&&a.rng_draws==p.draws&&a.move.new_parent==p.move.new_parent&&a.move.suppressed==p.move.suppressed&&!a.budget_blocked);
  CHECK(s.complete&&s.baseline_scored&&s.baseline_score==p.baseline&&s.baseline_ua_score==p.ua&&s.pairs==p.count&&s.scored_pairs==p.scored&&s.invalid_pairs==p.invalid&&s.query_count==1+p.scored&&
    s.improving==p.improving&&s.ties==p.ties&&s.worse==p.worse&&s.initial_node_slots==p.initial_nodes&&s.initial_edge_slots==p.initial_edges&&s.node_slots==p.scan_nodes&&s.edge_slots==p.scan_edges);
  if(parallel)CHECK(a.history_complete&&a.history_attempted==p.count&&a.history_completed==p.count);
  else CHECK(!a.history_complete&&!a.history_attempted&&!a.history_completed&&!a.history_ns);}
struct lane_owner{memory_budget work{4*mib},score{8*mib};working_tree tree{};};
void journal(const radius_spr_candidate* actual,const wt::step& p,const wt::model& before){uint64_t nodes=p.initial_nodes,edges=p.initial_edges;
  for(uint64_t n=0;n<p.count;++n){const auto& a=actual[n];const auto& b=p.pairs[n];if(b.valid){++nodes;edges+=before.nodes[before.nodes[b.src].parent].degree==2?4:3;}
    CHECK(a.attempted&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.valid==b.valid&&a.scored==b.valid&&a.problem==(b.valid?errc::none:errc::invalid_graph)&&a.node_slots==nodes&&a.edge_slots==edges);
    if(b.valid)CHECK(a.score==b.score&&a.ua_score==b.ua);else CHECK(a.problem_offset==b.dst);}}
void physical(const radius_spr_parallel_job& scan,const sampling_spr_batch_metrics& batch,const wt::step& p,const wt::model& before){const auto& s=scan.report.scan;
  CHECK(scan.status==sampling_job_status::succeeded&&scan.report.journal_complete&&scan.report.initialized_lanes==4&&scan.report.active_lanes==4&&s.complete&&s.baseline_score==p.baseline&&s.baseline_ua_score==p.ua&&
    s.pairs==p.count&&s.scored_pairs==p.scored&&s.invalid_pairs==p.invalid&&s.query_count==1+p.scored&&s.initial_nodes==before.count&&s.initial_edges+1==before.count&&s.initial_node_slots==before.slots&&s.initial_edge_slots==before.edge_slots&&!s.node_slots&&!s.edge_slots&&
    batch.started&&batch.workers_requested==4&&batch.workers_used==4&&batch.submitted==4&&batch.succeeded==4&&!batch.failed&&!batch.cancelled);
  uint64_t end{};for(unsigned i=0;i<4;++i){const auto& l=scan.lanes[i];uint64_t valid{},growth{};
    for(uint64_t n=l.begin;n<l.end;++n)if(p.pairs[n].valid){++valid;growth+=before.nodes[before.nodes[p.pairs[n].src].parent].degree==2?4:3;}
    CHECK(l.initialized&&l.status==sampling_job_status::succeeded&&l.begin==end&&l.end==p.count*(i+1)/4&&l.report.pairs==l.end-l.begin&&l.report.scored_pairs==valid&&l.report.invalid_pairs==l.end-l.begin-valid&&
      l.report.initial_node_slots==before.count&&l.report.initial_edge_slots+1==before.count&&l.report.node_slots==before.count+valid&&l.report.edge_slots==before.count-1+growth&&
      l.working->source()==scan.source&&!l.working->trial_pending()&&!l.working->metrics.trial_committed&&l.working->metrics.trial_started==valid&&l.working->metrics.trial_rolled_back==valid&&!l.memory->current());end=l.end;}
  CHECK(end==p.count);}
void source_free(const graph& a,const graph& b,const wt::model& m){memory_budget scratch{16*mib};error e{};uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));
  CHECK(fitch_test::payload(a,b)&&a.nodes.size()==m.count&&b.nodes.size()==m.count&&a.mutations.size()==score&&b.mutations.size()==score&&a.alleles.size()==score&&b.alleles.size()==score);
  const graph* outputs[]{&a,&b};for(const auto* g:outputs){uint64_t dense{},logical[wt::capacity]{},changes{};for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){logical[dense]=n;CHECK(g->nodes[dense].source_id==int64_t(n));
      for(unsigned site=0;site<3;++site)CHECK(fitch_test::base(*g,dense,int32_t(site+1))==assigned[n][site]);++dense;}
    for(uint64_t edge=0;edge<g->edges.size();++edge){const auto& arc=g->edges[edge];uint64_t cursor{};for(unsigned site=0;site<3;++site){const auto parent=assigned[logical[arc.parent]][site],child=assigned[logical[arc.child]][site];if(parent==child)continue;
        REQUIRE(cursor<arc.mutation_count);const auto& mutation=g->mutations[arc.mutation_begin+cursor++];CHECK(mutation.position==int32_t(site+1)&&mutation.parent==parent&&mutation.has_reference&&mutation.reference==0&&mutation.allele_count==1&&
          g->alleles[mutation.alleles_begin]==child&&!mutation.chromosome.size);++changes;}CHECK(cursor==arc.mutation_count);}
    const auto o=options(&scratch,g);CHECK(changes==score&&validate_semantics(*g,o,e)&&validate_semantics_dense(*g,o,e));}CHECK(!scratch.current());}
void scientific(bool large){memory_budget full_output_memory{16*mib},split_output_memory{16*mib};graph full_output{},split_output{};error e{};wt::model final{};radius_spr_walk_step copied[3]{};
  {memory_budget input_memory{32*mib},full_memory{16*mib},split_memory{16*mib},full_score{16*mib},split_score{16*mib},controller{16*mib};graph input{};
    REQUIRE(large?fc::emit(star(),input,options(&input_memory),e):rt::fixture(input,options(&input_memory),e,1,true));wt::model initial{};REQUIRE(initial.initialize(input));final=initial;wt::transcript expected{};
    REQUIRE(wt::predict(final,large?1979:2718,large?16:12,2,large?68:8,large?2:3,expected));
    if(!large)CHECK(wt::tiny_literal(expected,true));else CHECK(expected.steps[0].chosen==28&&expected.steps[0].move.new_parent==66&&expected.steps[1].count==68&&expected.steps[1].scored==66&&expected.steps[1].invalid==2&&
      expected.steps[1].ordinal==59&&expected.steps[1].chosen==61&&expected.steps[1].pairs[59].dst==66&&!expected.steps[1].pairs[0].valid&&expected.steps[1].pairs[0].dst==6&&expected.steps[1].pairs[0].lca==66&&
      !expected.steps[1].pairs[31].valid&&expected.steps[1].pairs[31].dst==2&&expected.steps[1].pairs[61].src==9&&expected.steps[1].pairs[61].dst==6&&expected.steps[1].pairs[61].score==6&&expected.steps[1].move.new_parent==133&&
      final.slots==134&&final.edge_slots==393&&expected.final_rng==12565115488136481963ULL);
    working_tree full{},split{};REQUIRE(full.initialize(input,options(&full_memory,&input),e,{256})&&split.initialize(input,options(&split_memory,&input),e,{256}));fitch_test::frozen frozen{input};
    radius_spr_candidate full_records[128]{},records[128]{};radius_spr_walk_step full_steps[3]{},one_step[3]{};auto whole=job(full,full_score,input,full_records,full_steps,large,false);auto part=job(split,split_score,input,records,one_step,large,true);
    REQUIRE(run_radius_spr_walk(whole));CHECK(live(full,final));for(unsigned i=0;i<expected.attempted;++i)step(full_steps[i],expected.steps[i],false);
    sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=512*mib},e));auto prefix=initial;uint64_t state=wt::keyed(large?1979:2718,large?16:12),queries{},draws{};
    for(unsigned i=0;i<expected.attempted;++i){wt::step predicted{};const auto before=prefix;REQUIRE(wt::scan(prefix,2,large?68:8,state,predicted));
      memory_budget current_memory{16*mib};graph source{};REQUIRE(current(split,input,source,current_memory,predicted.baseline,predicted.ua)&&wt::exact_output(input,before,source));if(large&&i)CHECK(source.nodes[10].source_id==66);fitch_test::frozen current_frozen{source};
      {lane_owner owners[4]{};radius_spr_parallel_lane lanes[4]{};for(unsigned l=0;l<4;++l){lanes[l].working=&owners[l].tree;lanes[l].working_memory=&owners[l].work;lanes[l].memory=&owners[l].score;}
        radius_spr_rank rank[1]{};radius_spr_parallel_job scan{};scan.id=part.id;scan.source=&source;scan.logical_work=&split;scan.logical_score=predicted.baseline;scan.logical_ua_score=predicted.ua;scan.options=options(nullptr,&source);scan.algorithm=part.algorithm;
        scan.operation={2,large?68u:8u};scan.lanes=lanes;scan.lane_count=4;scan.candidates=records;scan.candidate_capacity=128;scan.ranks=rank;scan.rank_capacity=1;part.status=sampling_job_status::pending;sampling_spr_batch_metrics batch{};
        REQUIRE(executor.run_radius_spr_walk_step(part,scan,batch,e));step(part.report.last,predicted,true);journal(records,predicted,before);if(i+1==expected.attempted)journal(full_records,predicted,before);physical(scan,batch,predicted,before);CHECK(live(split,prefix)&&current_frozen.unchanged(source)&&frozen.unchanged(input));
        const auto& c=part.continuation;CHECK(c.enabled&&c.initialized&&c.score_known&&c.owner==&split&&c.source==&input&&c.id==part.id&&c.rng_state==state&&c.score==predicted.pairs[predicted.chosen].score&&c.ua_score==predicted.pairs[predicted.chosen].ua&&!c.worsening_spent);
        queries+=part.report.query_count;draws+=part.report.rng_draws;copied[i]=part.report.last;}
    }
    CHECK(queries==whole.report.query_count&&draws==whole.report.rng_draws&&part.report.final_rng_state==whole.report.final_rng_state&&split.node_slots()==full.node_slots()&&split.edge_slots()==full.edge_slots()&&
      full.metrics.trial_started==split.metrics.trial_started&&full.metrics.trial_committed==expected.accepted&&split.metrics.trial_committed==expected.accepted&&split.metrics.trial_rolled_back==expected.scored&&frozen.unchanged(input)&&
      !full_score.current()&&!split_score.current()&&!split_score.allocation_count()&&!split_score.tracked_copy_bytes());
    REQUIRE(current(full,input,full_output,full_output_memory,expected.score,expected.ua)&&current(split,input,split_output,split_output_memory,expected.score,expected.ua));CHECK(wt::exact_output(input,final,full_output)&&wt::exact_output(input,final,split_output));
  }
  CHECK(full_output.memory==&full_output_memory&&split_output.memory==&split_output_memory&&full_output_memory.current()&&split_output_memory.current());source_free(full_output,split_output,final);
  for(unsigned i=0;i<(large?2u:3u);++i)CHECK(copied[i].history_complete&&copied[i].committed&&copied[i].chosen_index==(large?(i?61u:28u):(i==0?3u:i==1?1u:5u)));
}
} // namespace
int main(){scientific(false);scientific(true);if(!failures)puts("one retained trajectory joins parallel CURRENT scoring, preserves genuine serial slot history and resumes the exact independent walk");return failures?1:0;}
