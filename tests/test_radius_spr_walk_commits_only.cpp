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
void check(bool value,int line){if(!value){fprintf(stderr,"commits-only walk science at %d\n",line);++failures;}}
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
struct lane_owner{memory_budget work{4*mib},score{8*mib};working_tree tree{};};
void journal(const radius_spr_candidate* actual,const wt::step& p,const wt::model& before){uint64_t nodes=p.initial_nodes,edges=p.initial_edges;
  for(uint64_t n=0;n<p.count;++n){const auto& a=actual[n];const auto& b=p.pairs[n];if(b.valid){++nodes;edges+=before.nodes[before.nodes[b.src].parent].degree==2?4:3;}
    CHECK(a.attempted&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.valid==b.valid&&a.scored==b.valid&&a.problem==(b.valid?errc::none:errc::invalid_graph)&&a.node_slots==nodes&&a.edge_slots==edges);
    if(b.valid)CHECK(a.score==b.score&&a.ua_score==b.ua);else CHECK(a.problem_offset==b.dst);}}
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
// Independent committed-only oracle: enumerate/score copies of one topology,
// choose from that journal, then apply exactly the chosen move to the model.
bool predict(wt::model& m,uint64_t seed,uint64_t id,uint64_t cap,unsigned count,wt::transcript& t){t={};uint64_t rng=wt::keyed(seed,id);t.initial_rng=rng;
  for(unsigned k=0;k<count;++k){auto& s=t.steps[k];s.initial_rng=rng;s.initial_nodes=m.slots;s.initial_edges=m.edge_slots;int32_t assigned[wt::capacity][3]{};
    if(!m.score(s.baseline,s.ua,assigned))return false;size_t size{};if(!m.enumerate(2,s.pairs,size)||size>cap)return false;s.count=size;s.complete=true;s.best_score=s.baseline;s.best_ua=s.ua;uint64_t eligible[wt::pair_capacity]{};
    for(uint64_t i=0;i<size;++i){const auto& p=s.pairs[i];if(!p.valid){++s.invalid;continue;}++s.scored;if(p.score<s.baseline)++s.improving;else if(p.score==s.baseline)++s.ties;else ++s.worse;
      if(p.score<=s.baseline)eligible[s.eligible++]=i;if(p.score<s.best_score||(s.best!=wt::none&&p.score==s.best_score&&(p.src<s.pairs[s.best].src||(p.src==s.pairs[s.best].src&&p.dst<s.pairs[s.best].dst)))){s.best=i;s.best_score=p.score;s.best_ua=p.ua;}}
    s.scan_nodes=m.slots;s.scan_edges=m.edge_slots;if(!s.eligible)return false;s.ordinal=wt::choose(rng,s.eligible,s.draws);s.chosen=eligible[s.ordinal];const auto& chosen=s.pairs[s.chosen];s.move=m.apply(chosen.src,chosen.dst);s.committed=true;
    s.final_nodes=m.slots;s.final_edges=m.edge_slots;s.final_rng=rng;if(!k){t.initial_score=s.baseline;t.initial_ua=s.ua;}++t.attempted;++t.completed;++t.accepted;t.pairs+=s.count;t.invalid+=s.invalid;t.scored+=s.scored;t.queries+=1+s.scored;
    t.improving+=s.improving;t.ties+=s.ties;t.worse+=s.worse;t.draws+=s.draws;t.score=chosen.score;t.ua=chosen.ua;if(chosen.score<s.baseline)++t.profitable;else ++t.neutral;
  }t.final_rng=rng;t.complete=true;return true;}
void observed(const radius_spr_walk_job& job,const wt::transcript& t,bool parallel,bool commits){const auto& a=job.report;CHECK(job.status==sampling_job_status::succeeded&&a.score_known&&a.attempted_steps==t.attempted&&a.completed_steps==t.completed&&a.accepted_steps==t.accepted&&
    a.pairs==t.pairs&&a.scored_pairs==t.scored&&a.invalid_pairs==t.invalid&&a.query_count==t.queries&&a.initial_rng_state==t.initial_rng&&a.final_rng_state==t.final_rng&&a.rng_draws==t.draws&&a.score==t.score&&a.ua_score==t.ua);
  const auto policy=commits?radius_spr_walk_main_history::commits_only:radius_spr_walk_main_history::all_trials;
  for(unsigned k=0;k<t.attempted;++k){const auto& x=job.steps[k];const auto& p=t.steps[k];const auto& c=p.pairs[p.chosen];CHECK(x.main_history==policy&&x.attempted&&x.completed&&x.selected&&x.committed&&x.chosen_index==p.chosen&&x.chosen_ordinal==p.ordinal&&x.eligible==p.eligible&&
      x.src==c.src&&x.dst==c.dst&&x.lca==c.lca&&x.move.new_parent==p.move.new_parent&&x.initial_rng_state==p.initial_rng&&x.final_rng_state==p.final_rng&&x.rng_draws==p.draws&&x.chosen_score==c.score&&x.chosen_ua_score==c.ua&&
      x.scan.pairs==p.count&&x.scan.scored_pairs==p.scored&&x.scan.invalid_pairs==p.invalid&&x.scan.query_count==1+p.scored&&x.scan.initial_node_slots==p.initial_nodes&&x.scan.initial_edge_slots==p.initial_edges&&x.scan.node_slots==p.scan_nodes&&x.scan.edge_slots==p.scan_edges);
    CHECK(x.history_attempted==(parallel&&!commits?p.count:0)&&x.history_completed==(parallel&&!commits?p.count:0)&&x.history_complete==(parallel&&!commits));}
  if(parallel){const auto& c=job.continuation;CHECK(c.enabled&&c.initialized&&c.owner==job.working&&c.source==job.working->source()&&c.main_history==policy&&c.rng_state==t.final_rng&&c.score==t.score&&c.ua_score==t.ua);}}
// Native source IDs deliberately differ across policies. Check every ID against
// its independent model, and compare the complete dense ordered payload directly.
bool canonical(const graph& a,const graph& b){if(a.nodes.size()!=b.nodes.size()||a.edges.size()!=b.edges.size()||a.mutations.size()!=b.mutations.size()||a.alleles.size()!=b.alleles.size()||
    !fitch_test::same_text(a,a.reference_sequence,b,b.reference_sequence)||!fitch_test::same_text(a,a.reference_id,b,b.reference_id)||a.samples.size()!=b.samples.size()||a.annotations.size()!=b.annotations.size())return false;
  for(uint64_t n=0;n<a.nodes.size();++n){const auto& x=a.nodes[n];const auto& y=b.nodes[n];if(x.kind!=y.kind||x.sample_count!=y.sample_count||x.annotation_count!=y.annotation_count||x.compat_sample_present!=y.compat_sample_present||
      !fitch_test::same_text(a,x.label,b,y.label)||!fitch_test::same_text(a,x.compat_sample,b,y.compat_sample))return false;
    for(uint64_t i=0;i<x.sample_count;++i)if(!fitch_test::same_text(a,a.samples[x.samples_begin+i],b,b.samples[y.samples_begin+i]))return false;
    for(uint64_t i=0;i<x.annotation_count;++i)if(!fitch_test::same_text(a,a.annotations[x.annotations_begin+i],b,b.annotations[y.annotations_begin+i]))return false;
    for(uint64_t p=1;p<=a.reference_sequence.size;++p)if(fitch_test::base(a,n,int32_t(p))!=fitch_test::base(b,n,int32_t(p)))return false;}
  for(uint64_t e=0;e<a.edges.size();++e){const auto& x=a.edges[e];const auto& y=b.edges[e];if(x.parent!=y.parent||x.child!=y.child||x.clade!=y.clade||fc::bits(x.weight)!=fc::bits(y.weight)||x.mutation_count!=y.mutation_count)return false;
    for(uint64_t i=0;i<x.mutation_count;++i){const auto& p=a.mutations[x.mutation_begin+i];const auto& q=b.mutations[y.mutation_begin+i];if(p.position!=q.position||p.parent!=q.parent||p.has_reference!=q.has_reference||p.reference!=q.reference||p.allele_count!=q.allele_count||
        !fitch_test::same_text(a,p.chromosome,b,q.chromosome))return false;for(uint64_t j=0;j<p.allele_count;++j)if(a.alleles[p.alleles_begin+j]!=b.alleles[q.alleles_begin+j])return false;}}
  return true;}
void source_free(const graph (&out)[3],const wt::model (&models)[3]){memory_budget scratch{16*mib};error e{};CHECK(fitch_test::payload(out[0],out[1])&&canonical(out[0],out[2]));
  for(unsigned i=0;i<3;++i){const auto& g=out[i];const auto& m=models[i];uint64_t score{},ua{},dense{},logical[wt::capacity]{},changes{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));
    CHECK(g.nodes.size()==m.count&&g.edges.size()+1==m.count&&g.mutations.size()==score&&g.alleles.size()==score);for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){logical[dense]=n;CHECK(g.nodes[dense].source_id==int64_t(n));for(unsigned site=0;site<3;++site)CHECK(fitch_test::base(g,dense,int32_t(site+1))==assigned[n][site]);++dense;}
    for(uint64_t edge=0;edge<g.edges.size();++edge){const auto& arc=g.edges[edge];uint64_t cursor{};for(unsigned site=0;site<3;++site){const auto p=assigned[logical[arc.parent]][site],c=assigned[logical[arc.child]][site];if(p==c)continue;REQUIRE(cursor<arc.mutation_count);
        const auto& mutation=g.mutations[arc.mutation_begin+cursor++];CHECK(mutation.position==int32_t(site+1)&&mutation.parent==p&&mutation.has_reference&&!mutation.reference&&mutation.allele_count==1&&g.alleles[mutation.alleles_begin]==c&&!mutation.chromosome.size);++changes;}CHECK(cursor==arc.mutation_count);}
    CHECK(changes==score&&validate_semantics(g,options(&scratch,&g),e)&&validate_semantics_dense(g,options(&scratch,&g),e));}CHECK(!scratch.current());}
void scientific(bool large){memory_budget output_memory[3]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};graph outputs[3]{};wt::model finals[3]{};error e{};
  {memory_budget input_memory{32*mib},work[3]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}},score[3]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}},controller{16*mib};graph input{};
    REQUIRE(large?fc::emit(star(),input,options(&input_memory),e):rt::fixture(input,options(&input_memory),e,1,true));wt::model initial{};REQUIRE(initial.initialize(input));wt::transcript gold[3]{};const unsigned count=large?2:3;const uint64_t cap=large?68:8;
    for(auto& m:finals)m=initial;REQUIRE(wt::predict(finals[0],large?1979:2718,large?16:12,2,cap,count,gold[0]));finals[1]=finals[0];gold[1]=gold[0];REQUIRE(predict(finals[2],large?1979:2718,large?16:12,cap,count,gold[2]));
    CHECK(finals[2].slots==(large?12u:9u)&&finals[2].edge_slots==(large?15u:17u)&&finals[0].slots==(large?134u:21u)&&finals[0].edge_slots==(large?393u:65u));
    for(unsigned k=0;k<count;++k)CHECK(gold[2].steps[k].chosen==gold[0].steps[k].chosen&&gold[2].steps[k].final_rng==gold[0].steps[k].final_rng&&gold[2].steps[k].move.new_parent==initial.slots+k);
    if(!large)CHECK(wt::tiny_literal(gold[0],true));else CHECK(gold[2].steps[0].chosen==28&&gold[2].steps[1].chosen==61&&gold[2].final_rng==12565115488136481963ULL);
    fitch_test::frozen frozen{input};working_tree main[3]{};const spr_node* addresses[3][10]{};radius_spr_candidate records[3][128]{};radius_spr_walk_step steps[3][3]{};radius_spr_walk_job jobs[3]{};
    sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=512*mib},e));
    for(unsigned i=0;i<3;++i){const bool commits=i==2;const uint64_t planned=commits?count:count*(cap+1);REQUIRE(main[i].initialize(input,options(&work[i],&input),e,{planned}));for(uint64_t n=0;n<input.nodes.size();++n)addresses[i][n]=&main[i].node_at(n);
      auto& j=jobs[i];j=job(main[i],score[i],input,records[i],steps[i],large,false);j.continuation.enabled=i!=0;if(commits)j.main_history=radius_spr_walk_main_history::commits_only;
      if(!i)REQUIRE(run_radius_spr_walk(j));else{bank b{};memory_budget current_memory{16*mib};graph source{};compact_snapshot_metrics first{};REQUIRE(compact(main[i],source,current_memory,first,e));CHECK(first.remap_bytes==8*input.nodes.size());
        auto scanner_job=scanner(j,source,b,gold[i].initial_score,gold[i].initial_ua);radius_spr_walk_trajectory_metrics metrics{};REQUIRE(executor.run_radius_spr_walk_trajectory(j,scanner_job,source,options(&current_memory),metrics,e));
        CHECK(metrics.scan_calls==count&&metrics.refresh_attempted==count-1&&metrics.refresh_completed==count-1&&metrics.submitted==4*count&&metrics.succeeded==4*count&&metrics.workers_used==4&&
          metrics.refresh_remap_bytes==(large?(commits?88u:536u):(commits?64u:128u))&&!metrics.failed&&!metrics.cancelled);
        auto before=initial;wt::transcript prefix{};if(commits)REQUIRE(predict(before,large?1979:2718,large?16:12,cap,count-1,prefix));else REQUIRE(wt::predict(before,large?1979:2718,large?16:12,2,cap,count-1,prefix));CHECK(raw_current(input,before,source));
        const auto& p=gold[i].steps[count-1];if(!commits)journal(records[i],p,before);
        for(unsigned lane=0;lane<4;++lane){const auto& l=b.lanes[lane];uint64_t nodes=before.count,edges=before.count-1,valid{};for(uint64_t n=l.begin;n<l.end;++n){const auto& a=records[i][n];const auto& q=p.pairs[n];if(q.valid){++nodes;edges+=before.nodes[before.nodes[q.src].parent].degree==2?4:3;++valid;}
            CHECK(a.attempted&&a.src==q.src&&a.dst==q.dst&&a.lca==q.lca&&a.valid==q.valid&&a.scored==q.valid);if(q.valid)CHECK(a.score==q.score&&a.ua_score==q.ua);else CHECK(a.problem==errc::invalid_graph&&a.problem_offset==q.dst);if(commits)CHECK(a.node_slots==nodes&&a.edge_slots==edges);}
          CHECK(l.initialized&&l.status==sampling_job_status::succeeded&&l.report.scored_pairs==valid&&l.report.node_slots==nodes&&l.report.edge_slots==edges&&!b.owners[lane].tree.memory()&&!b.owners[lane].work.current()&&!b.owners[lane].score.current());}
        CHECK(scanner_job.report.scan.initial_node_slots==before.slots&&!scanner_job.report.scan.node_slots&&!scanner_job.report.scan.edge_slots&&!score[i].allocation_count());}
      observed(j,gold[i],i!=0,commits);CHECK(live(main[i],finals[i])&&main[i].metrics.trial_committed==count&&main[i].metrics.trial_rolled_back==(commits?0:gold[i].scored)&&main[i].metrics.trial_started==(commits?count:count+gold[i].scored)&&
        main[i].metrics.planned_additional_node_slots==planned&&!main[i].metrics.inventory_growths&&frozen.unchanged(input));for(uint64_t n=0;n<input.nodes.size();++n)CHECK(addresses[i][n]==&main[i].node_at(n)&&main[i].node_at(n).source_node==n);
      REQUIRE(current(main[i],input,outputs[i],output_memory[i],gold[i].score,gold[i].ua));CHECK(wt::exact_output(input,finals[i],outputs[i]));}
    CHECK(main[2].metrics.working_index_bytes<main[1].metrics.working_index_bytes&&frozen.unchanged(input));}
  source_free(outputs,finals);
}
// Optional bounded host measurement, never part of the default test run.
// 32 leaves, eight of each state, 64 identical sites: 992 valid directed
// pairs, 168 strict gains and 824 ties. The keyed first choice is 13 -> 9.
bool large_source(graph& g,memory_budget& memory,error& e){const auto o=options(&memory);if(!g.initialize({.nodes=34,.edges=33,.mutations=1536,.alleles=1536,.strings=160,.samples=32},o,e))return false;
  for(unsigned site=0;site<64;++site)g.strings[site]='A';g.reference_sequence={0,64};uint64_t mutations{};
  for(unsigned n=0;n<34;++n)g.nodes[n].source_id=n;g.edges[0]={.source_id=0,.parent=0,.child=1,.clade=0,.weight=-0.0f};
  for(unsigned i=0;i<32;++i){const auto offset=64+3*i;g.strings[offset]='l';g.strings[offset+1]=uint8_t('0'+i/10);g.strings[offset+2]=uint8_t('0'+i%10);g.samples[i]={offset,3};auto& n=g.nodes[i+2];
    n.compat_sample_present=true;n.compat_sample=g.samples[i];n.samples_begin=i;n.sample_count=1;auto& edge=g.edges[i+1];edge={.source_id=int64_t(i+1),.parent=1,.child=i+2,.clade=i,.mutation_begin=mutations,.weight=float(i+2)};
    if(i/8)for(int32_t site=1;site<=64;++site){g.mutations[mutations]={.position=site,.parent=0,.reference=0,.has_reference=true,.alleles_begin=mutations,.allele_count=1};g.alleles[mutations++]=i/8;++edge.mutation_count;}}
  return mutations==1536&&finalize_graph(g,o,e);}
bool large_output(const graph& g,bool commits){if(!g.finalized||g.root||g.nodes.size()!=35||g.edges.size()!=34||g.mutations.size()!=1536||g.alleles.size()!=1536||g.samples.size()!=32||g.annotations.size()||g.reference_sequence.size!=64||g.reference_id.size||g.newick.size)return false;
  for(unsigned site=0;site<64;++site)if(g.strings[g.reference_sequence.offset+site]!='A')return false;
  for(unsigned n=0;n<35;++n){const auto& node=g.nodes[n];const auto value=n>=2&&n<34?(n-2)/8:0;const auto id=n<34?n:commits?34:1026;
    if(node.source_id!=int64_t(id)||node.kind!=(n==0?node_kind::ua:n<2||n==34?node_kind::inner:node_kind::leaf)||node.annotation_count||node.label.size||node.sample_count!=uint64_t(n>=2&&n<34)||node.compat_sample_present!=(n>=2&&n<34)||node.genome.count!=(value?64u:0u))return false;
    for(int32_t site=1;site<=64;++site)if(fitch_test::base(g,n,site)!=int32_t(value))return false;
    if(n>=2&&n<34){const auto text=node.compat_sample;if(text.size!=3||g.strings[text.offset]!='l'||g.strings[text.offset+1]!=uint8_t('0'+(n-2)/10)||g.strings[text.offset+2]!=uint8_t('0'+(n-2)%10)||!fitch_test::same_text(g,text,g,g.samples[node.samples_begin]))return false;}}
  uint64_t edge{};for(unsigned n=0;n<35;++n){unsigned children[32]{},count{};if(!n)children[count++]=1;else if(n==1){for(unsigned c=2;c<34;++c)if(c!=9&&c!=13)children[count++]=c;children[count++]=34;}else if(n==34){children[count++]=9;children[count++]=13;}
    for(unsigned c=0;c<count;++c){if(edge>=g.edges.size())return false;const auto child=children[c];const auto& arc=g.edges[edge++];const auto expected=n==0?0:n==1&&child<34?child-1:(commits?33u:3009u)+(n==34?1+c:0);
      if(arc.parent!=n||arc.child!=child||arc.clade!=c||arc.source_id!=int64_t(expected)||fc::bits(arc.weight)!=fc::bits(n==0?-0.0f:n==1&&child<34?float(child):1.0f))return false;uint64_t changes{};
      const auto pv=n>=2&&n<34?(n-2)/8:0,cv=child>=2&&child<34?(child-2)/8:0;for(int32_t site=1;site<=64;++site)if(pv!=cv){if(changes>=arc.mutation_count)return false;const auto& mutation=g.mutations[arc.mutation_begin+changes++];
        if(mutation.position!=site||mutation.parent!=int32_t(pv)||mutation.alleles_begin!=arc.mutation_begin+changes-1||!mutation.has_reference||mutation.reference||mutation.allele_count!=1||g.alleles[mutation.alleles_begin]!=int32_t(cv)||mutation.chromosome.size)return false;}if(changes!=arc.mutation_count)return false;}}
  return edge==34;}
void measure(bool commits){memory_budget output_memory{32*mib};graph output{};error e{};uint64_t api_ns{},index_bytes{},work_allocations{},work_copies{};
  {memory_budget source_memory{32*mib},work{32*mib},score{16*mib},controller{16*mib},current_memory{16*mib};graph input{},source{};REQUIRE(large_source(input,source_memory,e));fitch_test::frozen frozen{input};working_tree main{};
    REQUIRE(main.initialize(input,options(&work,&input),e,{commits?1u:993u}));const spr_node* addresses[34]{};for(unsigned n=0;n<34;++n)addresses[n]=&main.node_at(n);radius_spr_candidate records[992]{};radius_spr_walk_step steps[1]{};radius_spr_walk_job walk{};
    walk.id=16;walk.working=&main;walk.memory=&score;walk.options=options(&score,&input);walk.algorithm={8,256,1000000000};walk.operation={2,992,1,1979};walk.candidates=records;walk.candidate_capacity=992;walk.steps=steps;walk.step_capacity=1;walk.continuation.enabled=true;
    if(commits)walk.main_history=radius_spr_walk_main_history::commits_only;sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=512*mib},e));bank b{};compact_snapshot_metrics first{};REQUIRE(compact(main,source,current_memory,first,e));
    auto scan=scanner(walk,source,b,1536,0);radius_spr_walk_trajectory_metrics metrics{};REQUIRE(executor.run_radius_spr_walk_trajectory(walk,scan,source,options(&current_memory),metrics,e));const auto& r=walk.report;
    CHECK(r.pairs==992&&r.scored_pairs==992&&!r.invalid_pairs&&r.query_count==993&&r.improving==168&&r.ties==824&&r.last.chosen_index==348&&r.last.src==13&&r.last.dst==9&&r.last.move.new_parent==(commits?34u:1026u)&&r.final_rng_state==1164400668813283478ULL&&r.score==1536&&!r.ua_score&&
      r.last.main_history==walk.main_history&&r.last.history_attempted==(commits?0u:992u)&&r.last.history_completed==(commits?0u:992u)&&r.last.history_complete==!commits&&
      r.last.scan.node_slots==(commits?34u:1026u)&&r.last.scan.edge_slots==(commits?33u:3009u)&&records[348].node_slots==(commits?135u:383u)&&records[348].edge_slots==(commits?336u:1080u)&&main.node_slots()==(commits?35u:1027u)&&main.edge_slots()==(commits?36u:3012u)&&main.metrics.trial_rolled_back==(commits?0u:992u)&&metrics.submitted==4&&metrics.succeeded==4&&metrics.workers_used==4&&!metrics.refresh_attempted&&!metrics.failed&&!metrics.cancelled);
    for(unsigned n=0;n<34;++n)CHECK(addresses[n]==&main.node_at(n)&&main.node_at(n).source_node==n);CHECK(frozen.unchanged(input)&&!score.allocation_count());
    graph projection{};working_fitch_job q{};q.input=&main;q.memory=&output_memory;q.options=options(&output_memory,&input);q.algorithm={8,256,1000000000};q.mode=working_fitch_mode::compact_snapshot;q.projection=&projection;q.output=&output;
    REQUIRE(run_working_fitch(q));CHECK(q.score==1536&&!q.ua_score&&q.compact.remap_bytes==(commits?280u:8216u)&&large_output(output,commits));api_ns=metrics.total_ns;index_bytes=main.metrics.working_index_bytes;work_allocations=work.allocation_count();work_copies=work.tracked_copy_bytes();}
  memory_budget scratch{16*mib};CHECK(large_output(output,commits)&&validate_semantics(output,options(&scratch,&output),e)&&validate_semantics_dense(output,options(&scratch,&output),e));
  printf("mode=%s pairs=992 scored=992 queries=993 workers=4 submitted=4 main_nodes=%u main_edges=%u rollbacks=%u remap_bytes=%u index_bytes=%llu work_allocations=%llu work_copy_bytes=%llu api_ns=%llu\n",commits?"commits_only":"all_trials",commits?35:1027,commits?36:3012,commits?0:992,commits?280:8216,
    (unsigned long long)index_bytes,(unsigned long long)work_allocations,(unsigned long long)work_copies,(unsigned long long)api_ns);
}
} // namespace
int main(int argc,char** argv){if(argc==3&&!strcmp(argv[1],"--large")&&(!strcmp(argv[2],"all_trials")||!strcmp(argv[2],"commits_only"))){measure(!strcmp(argv[2],"commits_only"));return failures?1:0;}
  if(argc!=1){fprintf(stderr,"usage: %s [--large all_trials|commits_only]\n",argv[0]);return 2;}scientific(false);scientific(true);if(!failures)puts("commits-only MAIN history preserves exact choices, RNG, original addresses and canonical fresh payload while removing real rolled-back MAIN work");return failures?1:0;}
