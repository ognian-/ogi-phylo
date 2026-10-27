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
void check(bool value,int line){if(!value){fprintf(stderr,"parallel trajectory science at %d\n",line);++failures;}}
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
void source_free(const graph& a,const graph& b,const graph& c,const wt::model& m){memory_budget scratch{16*mib};error e{};uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));
  CHECK(fitch_test::payload(a,b)&&fitch_test::payload(a,c)&&a.nodes.size()==m.count&&b.nodes.size()==m.count&&c.nodes.size()==m.count&&a.mutations.size()==score&&b.mutations.size()==score&&c.mutations.size()==score&&
    a.alleles.size()==score&&b.alleles.size()==score&&c.alleles.size()==score);
  const graph* outputs[]{&a,&b,&c};for(const auto* g:outputs){uint64_t dense{},logical[wt::capacity]{},changes{};for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){logical[dense]=n;CHECK(g->nodes[dense].source_id==int64_t(n));
      for(unsigned site=0;site<3;++site)CHECK(fitch_test::base(*g,dense,int32_t(site+1))==assigned[n][site]);++dense;}
    for(uint64_t edge=0;edge<g->edges.size();++edge){const auto& arc=g->edges[edge];uint64_t cursor{};for(unsigned site=0;site<3;++site){const auto parent=assigned[logical[arc.parent]][site],child=assigned[logical[arc.child]][site];if(parent==child)continue;
        REQUIRE(cursor<arc.mutation_count);const auto& mutation=g->mutations[arc.mutation_begin+cursor++];CHECK(mutation.position==int32_t(site+1)&&mutation.parent==parent&&mutation.has_reference&&mutation.reference==0&&mutation.allele_count==1&&
          g->alleles[mutation.alleles_begin]==child&&!mutation.chromosome.size);++changes;}CHECK(cursor==arc.mutation_count);}
    const auto o=options(&scratch,g);CHECK(changes==score&&validate_semantics(*g,o,e)&&validate_semantics_dense(*g,o,e));}CHECK(!scratch.current());}
struct bank{lane_owner owners[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_rank rank[1]{};
  bank(){reset();}void reset(){for(unsigned i=0;i<4;++i){owners[i].tree.~working_tree();::new(static_cast<void*>(&owners[i].tree))working_tree{};
      lanes[i]={.working=&owners[i].tree,.working_memory=&owners[i].work,.memory=&owners[i].score};}rank[0]={};}
};
radius_spr_parallel_job scanner(radius_spr_walk_job& walk,graph& source,bank& b,uint64_t score,uint64_t ua){radius_spr_parallel_job p{};p.id=walk.id;p.source=&source;p.logical_work=walk.working;p.logical_score=score;p.logical_ua_score=ua;
  p.options=options(nullptr,&source);p.algorithm=walk.algorithm;p.operation={walk.operation.radius,walk.operation.pair_cap,walk.scoring};p.leaf_access=walk.leaf_access;p.lanes=b.lanes;p.lane_count=4;
  p.candidates=walk.candidates;p.candidate_capacity=walk.candidate_capacity;p.ranks=b.rank;p.rank_capacity=1;return p;}
bool compact(const working_tree& main,graph& source,memory_budget& memory,compact_snapshot_metrics& r,error& e){return snapshot_working_tree_compact(main,source,options(&memory),r,e);}
// CURRENT is a raw compact snapshot, not an ancestral reassignment. Compare
// every cached state, retained original payload and rebuilt mutation directly.
bool raw_current(const graph& original,const wt::model& m,const graph& out){if(!out.finalized||out.root||out.nodes.size()!=m.count||out.edges.size()+1!=m.count||out.newick.size||
    !fitch_test::same_text(original,original.reference_sequence,out,out.reference_sequence)||!fitch_test::same_text(original,original.reference_id,out,out.reference_id))return false;
  uint64_t map[wt::capacity]{},dense{},samples{},annotations{},strings=original.reference_sequence.size+original.reference_id.size;
  for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){map[n]=dense;const auto& a=out.nodes[dense++];if(a.source_id!=int64_t(n)||a.kind!=m.nodes[n].kind)return false;
    for(unsigned site=0;site<3;++site)if(fitch_test::base(out,dense-1,int32_t(site+1))!=m.nodes[n].bases[site])return false;
    if(n<m.source_nodes){const auto& b=original.nodes[n];if(a.sample_count!=b.sample_count||a.annotation_count!=b.annotation_count||a.compat_sample_present!=b.compat_sample_present||
        !fitch_test::same_text(original,b.label,out,a.label)||!fitch_test::same_text(original,b.compat_sample,out,a.compat_sample))return false;
      samples+=b.sample_count;annotations+=b.annotation_count;strings+=b.label.size+b.compat_sample.size;
      for(uint64_t i=0;i<b.sample_count;++i){const auto text=original.samples[b.samples_begin+i];if(!fitch_test::same_text(original,text,out,out.samples[a.samples_begin+i]))return false;strings+=text.size;}
      for(uint64_t i=0;i<b.annotation_count;++i){const auto text=original.annotations[b.annotations_begin+i];if(!fitch_test::same_text(original,text,out,out.annotations[a.annotations_begin+i]))return false;strings+=text.size;}}
    else if(a.label.size||a.compat_sample_present||a.compat_sample.size||a.sample_count||a.annotation_count)return false;}
  if(dense!=out.nodes.size()||samples!=out.samples.size()||annotations!=out.annotations.size()||strings!=out.strings.size())return false;uint64_t edges{},mutations{};
  for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active)for(uint64_t c=0;c<m.nodes[n].degree;++c){const auto child=m.nodes[n].children[c],incoming=m.nodes[child].incoming;const auto& a=out.edges[edges++];
    if(a.source_id!=int64_t(incoming)||a.parent!=map[n]||a.child!=map[child]||a.clade!=c||fc::bits(a.weight)!=fc::bits(m.edges[incoming].weight)||a.mutation_begin!=mutations)return false;uint64_t count{};
    for(unsigned site=0;site<3;++site){const auto parent=m.nodes[n].bases[site],value=m.nodes[child].bases[site];if(parent==value)continue;if(count>=a.mutation_count||mutations>=out.mutations.size())return false;
      const auto& b=out.mutations[mutations];if(b.position!=int32_t(site+1)||b.parent!=parent||!b.has_reference||b.reference||b.allele_count!=1||b.alleles_begin!=mutations||
        b.chromosome.size||out.alleles[mutations]!=value)return false;++count;++mutations;}if(count!=a.mutation_count)return false;}
  return edges==out.edges.size()&&mutations==out.mutations.size()&&mutations==out.alleles.size();}
void summary(const radius_spr_walk_job& actual,const radius_spr_walk_job& serial,const wt::transcript& t){const auto& a=actual.report;const auto& s=serial.report;
  CHECK(actual.status==sampling_job_status::succeeded&&a.attempted_steps==t.attempted&&a.completed_steps==t.completed&&a.accepted_steps==t.accepted&&a.pairs==t.pairs&&a.scored_pairs==t.scored&&a.invalid_pairs==t.invalid&&a.query_count==t.queries&&
    a.profitable_commits==t.profitable&&a.neutral_commits==t.neutral&&a.initial_rng_state==t.initial_rng&&a.final_rng_state==t.final_rng&&a.rng_draws==t.draws&&a.score==t.score&&a.ua_score==t.ua&&
    a.node_slots==s.node_slots&&a.edge_slots==s.edge_slots&&a.step_limit_reached&&!a.no_eligible&&!a.cancelled&&!a.worsening_spent);
  const auto& c=actual.continuation;CHECK(c.enabled&&c.initialized&&c.owner==actual.working&&c.source==actual.working->source()&&c.rng_state==t.final_rng&&c.score==t.score&&c.ua_score==t.ua&&!c.worsening_spent);}
void scientific(bool large){memory_budget output_memory[3]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};graph outputs[3]{};error e{};wt::model final{};radius_spr_walk_trajectory_metrics copied{};
  {memory_budget input_memory{32*mib},work[3]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}},score[3]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}},controller{16*mib};graph input{};
    REQUIRE(large?fc::emit(star(),input,options(&input_memory),e):rt::fixture(input,options(&input_memory),e,1,true));wt::model initial{};REQUIRE(initial.initialize(input));final=initial;wt::transcript truth{};
    REQUIRE(wt::predict(final,large?1979:2718,large?16:12,2,large?68:8,large?2:3,truth));
    if(!large)CHECK(wt::tiny_literal(truth,true));else CHECK(truth.steps[0].chosen==28&&truth.steps[0].move.new_parent==66&&truth.steps[1].chosen==61&&truth.steps[1].ordinal==59&&
      truth.steps[1].pairs[59].dst==66&&truth.steps[1].move.new_parent==133&&final.slots==134&&final.edge_slots==393&&truth.final_rng==12565115488136481963ULL);
    working_tree main[3]{};for(unsigned i=0;i<3;++i)REQUIRE(main[i].initialize(input,options(&work[i],&input),e,{256}));fitch_test::frozen frozen{input};
    radius_spr_candidate records[3][128]{};radius_spr_walk_step steps[3][3]{};auto serial=job(main[0],score[0],input,records[0],steps[0],large,false);
    auto whole=job(main[1],score[1],input,records[1],steps[1],large,false);whole.continuation.enabled=true;auto segment=job(main[2],score[2],input,records[2],steps[2],large,true);
    REQUIRE(run_radius_spr_walk(serial));CHECK(live(main[0],final));sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=512*mib},e));
    {bank b{};memory_budget current_memory{16*mib};graph source{};compact_snapshot_metrics first{};REQUIRE(compact(main[1],source,current_memory,first,e));
      CHECK(first.remap_bytes==(large?80u:48u)&&first.payload_copied_bytes==(large?147u:177u));const auto allocations=current_memory.allocation_count(),copies=current_memory.tracked_copy_bytes();
      const auto* current_owner=&source;auto scan=scanner(whole,source,b,truth.initial_score,truth.initial_ua);auto refresh=options(&current_memory);radius_spr_walk_trajectory_metrics metrics{};
      REQUIRE(executor.run_radius_spr_walk_trajectory(whole,scan,source,refresh,metrics,e));summary(whole,serial,truth);CHECK(live(main[1],final)&&frozen.unchanged(input));
      CHECK(metrics.scan_calls==truth.attempted&&metrics.refresh_attempted==truth.attempted-1&&metrics.refresh_completed==truth.attempted-1&&metrics.workers_requested==4&&metrics.workers_used==4&&metrics.submitted==4*truth.attempted&&
        metrics.succeeded==metrics.submitted&&!metrics.failed&&!metrics.cancelled&&metrics.refresh_allocations==current_memory.allocation_count()-allocations&&metrics.refresh_copy_bytes==current_memory.tracked_copy_bytes()-copies&&
        metrics.refresh_remap_bytes==(large?536u:128u)&&metrics.refresh_copy_bytes>=(large?147u:316u)&&metrics.scan_ns<=metrics.total_ns&&metrics.refresh_ns<=metrics.total_ns&&metrics.aggregate_reserved_bytes);
      CHECK(scan.source==current_owner&&scan.options.root_boundary.storage==&source.genome_storage&&scan.options.root_boundary.genome.id==source.nodes[source.root].genome.id&&fitch_test::base(source,0,1)==(large?0:1));
      auto before_last=initial;uint64_t rng=truth.initial_rng;wt::step predicted{};for(unsigned i=0;i+1<truth.attempted;++i)REQUIRE(wt::scan(before_last,2,large?68:8,rng,predicted));
      CHECK(raw_current(input,before_last,source)&&source.nodes.size()==before_last.count&&source.nodes[source.nodes.size()-1].source_id==int64_t(large?66:15)&&source.metrics.copied_bytes==(large?147u:158u));
      const auto last_input=before_last;REQUIRE(wt::scan(before_last,2,large?68:8,rng,predicted));journal(records[1],predicted,last_input);journal(records[0],predicted,last_input);
      CHECK(scan.report.journal_complete&&scan.report.initialized_lanes==4&&scan.report.active_lanes==4&&scan.report.scan.pairs==predicted.count&&scan.report.scan.scored_pairs==predicted.scored&&
        scan.report.scan.initial_node_slots==last_input.slots&&!scan.report.scan.node_slots&&!scan.report.scan.edge_slots);
      for(unsigned i=0;i<4;++i){const auto& l=b.lanes[i];uint64_t valid{},growth{};for(uint64_t n=l.begin;n<l.end;++n)if(predicted.pairs[n].valid){++valid;growth+=last_input.nodes[last_input.nodes[predicted.pairs[n].src].parent].degree==2?4:3;}
        CHECK(l.initialized&&l.status==sampling_job_status::succeeded&&l.begin==predicted.count*i/4&&l.end==predicted.count*(i+1)/4&&l.report.scored_pairs==valid&&l.report.initial_node_slots==last_input.count&&
          l.report.node_slots==last_input.count+valid&&l.report.edge_slots==last_input.count-1+growth&&!b.owners[i].tree.memory()&&!b.owners[i].work.current()&&!b.owners[i].score.current()&&b.owners[i].work.allocation_count());}
      for(unsigned i=0;i<truth.attempted;++i)step(steps[1][i],truth.steps[i],true);copied=metrics;
    }
    {bank b{};memory_budget current_memory{16*mib};graph source{};auto prefix=initial;uint64_t rng=truth.initial_rng,queries{},draws{};
      for(unsigned i=0;i<truth.attempted;++i){b.reset();source.~graph();::new(static_cast<void*>(&source))graph{};compact_snapshot_metrics r{};REQUIRE(compact(main[2],source,current_memory,r,e));const auto before=prefix;wt::step predicted{};
        REQUIRE(wt::scan(prefix,2,large?68:8,rng,predicted));auto scan=scanner(segment,source,b,predicted.baseline,predicted.ua);segment.status=sampling_job_status::pending;sampling_spr_batch_metrics batch{};
        REQUIRE(executor.run_radius_spr_walk_step(segment,scan,batch,e));step(segment.report.last,predicted,true);journal(records[2],predicted,before);CHECK(live(main[2],prefix)&&frozen.unchanged(input)&&batch.workers_used==4&&batch.submitted==4&&batch.succeeded==4);
        queries+=segment.report.query_count;draws+=segment.report.rng_draws;}
      b.reset();CHECK(queries==truth.queries&&draws==truth.draws&&segment.report.final_rng_state==truth.final_rng&&live(main[2],final));}
    for(unsigned i=0;i<3;++i){CHECK(main[i].metrics.trial_committed==truth.accepted&&main[i].metrics.trial_rolled_back==truth.scored&&!score[i].current());
      REQUIRE(current(main[i],input,outputs[i],output_memory[i],truth.score,truth.ua));CHECK(wt::exact_output(input,final,outputs[i]));}
    CHECK(!score[1].allocation_count()&&!score[2].allocation_count()&&frozen.unchanged(input));if(large){bool present{};int32_t value{};REQUIRE(input.genome_storage.lookup(main[1].node_at(133).genome,1,present,value,e));
      CHECK((present?value:0)==0&&fitch_test::base(outputs[1],outputs[1].nodes.size()-1,1)==2);}
  }
  source_free(outputs[0],outputs[1],outputs[2],final);CHECK(copied.scan_calls==(large?2u:3u)&&copied.refresh_completed==(large?1u:2u)&&copied.refresh_remap_bytes==(large?536u:128u));
}
} // namespace
int main(){scientific(false);scientific(true);if(!failures)puts("native parallel trajectories reuse CURRENT and one lane bank while preserving exact serial/segmented walks and source-free endpoints");return failures?1:0;}
