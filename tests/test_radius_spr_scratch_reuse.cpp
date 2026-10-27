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
void check(bool value,int line){if(!value){fprintf(stderr,"scratch-reuse score science at %d\n",line);++failures;}}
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
void primitive(){memory_budget source_memory{16*mib},work{8*mib},scratch{8*mib};graph input{};error e{};
  REQUIRE(rt::fixture(input,options(&source_memory),e,1,true));wt::model pure{};REQUIRE(pure.initialize(input));wt::pair pairs[128]{};size_t count{};REQUIRE(pure.enumerate(2,pairs,count));
  working_tree tree{};REQUIRE(tree.initialize(input,options(&work,&input),e,{1}));spr_node nodes[6]{};spr_edge edges[5]{};const spr_node* addresses[6]{};const spr_edge* edge_addresses[5]{};
  for(unsigned n=0;n<6;++n){memcpy(&nodes[n],&tree.node_at(n),sizeof(spr_node));addresses[n]=&tree.node_at(n);}for(unsigned n=0;n<5;++n){memcpy(&edges[n],&tree.edge_at(n),sizeof(spr_edge));edge_addresses[n]=&tree.edge_at(n);}fitch_test::frozen frozen{input};uint64_t trials{};
  for(unsigned repetition=0;repetition<2;++repetition)for(size_t i=0;i<count;++i)if(pairs[i].valid){const auto& p=pairs[i];spr_result move{};spr_trial_token token{};
    REQUIRE(tree.begin_trial(p.src,p.dst,move,token,e));CHECK(move.new_parent==6&&move.new_edges[0]==5&&move.new_count==4&&tree.node_slots()==7&&tree.edge_slots()==9&&tree.trial_pending());
    working_fitch_metrics score{};REQUIRE(score_working_tree(tree,scratch,{2,8,1000000},score,e));CHECK(score.score==p.score&&score.ua_score==p.ua&&!scratch.current());
    REQUIRE(tree.rollback_scratch_trial(token,e));++trials;CHECK(tree.node_slots()==6&&tree.edge_slots()==5&&!tree.trial_pending()&&live(tree,pure));
    for(unsigned n=0;n<6;++n)CHECK(addresses[n]==&tree.node_at(n)&&!memcmp(&nodes[n],&tree.node_at(n),sizeof(spr_node)));for(unsigned n=0;n<5;++n)CHECK(edge_addresses[n]==&tree.edge_at(n)&&!memcmp(&edges[n],&tree.edge_at(n),sizeof(spr_edge)));}
  CHECK(count==8&&trials==8&&tree.metrics.trial_started==8&&tree.metrics.trial_rolled_back==8&&!tree.metrics.trial_committed&&!tree.metrics.inventory_growths&&frozen.unchanged(input));}
void observe(const radius_spr_walk_job& j,const wt::transcript& p){const auto& r=j.report;CHECK(j.status==sampling_job_status::succeeded&&r.score_known&&r.completed_steps==p.completed&&r.accepted_steps==p.accepted&&
    r.pairs==p.pairs&&r.scored_pairs==p.scored&&r.invalid_pairs==p.invalid&&r.query_count==p.queries&&r.initial_rng_state==p.initial_rng&&r.final_rng_state==p.final_rng&&r.rng_draws==p.draws&&r.score==p.score&&r.ua_score==p.ua);
  for(unsigned k=0;k<p.completed;++k){const auto& a=j.steps[k];const auto& b=p.steps[k];const auto& q=b.pairs[b.chosen];CHECK(a.committed&&a.chosen_index==b.chosen&&a.chosen_ordinal==b.ordinal&&a.eligible==b.eligible&&a.src==q.src&&a.dst==q.dst&&a.lca==q.lca&&a.chosen_score==q.score&&a.chosen_ua_score==q.ua&&a.move.new_parent==b.move.new_parent&&
      a.initial_rng_state==b.initial_rng&&a.final_rng_state==b.final_rng&&a.rng_draws==b.draws&&a.main_history==radius_spr_walk_main_history::commits_only&&!a.history_complete&&!a.history_attempted&&!a.history_completed&&a.scan.node_slots==b.scan_nodes&&a.scan.edge_slots==b.scan_edges);}}
void lanes(const radius_spr_parallel_job& scan,const bank& storage,const wt::step& p,const wt::model& before,bool reuse,working_fitch_scoring scoring){
  CHECK(scan.report.trial_history==(reuse?spr_trial_history::reuse_scratch:spr_trial_history::retain_history)&&scan.report.journal_complete&&scan.report.active_lanes==4&&scan.report.initialized_lanes==4&&
    scan.report.scan.pairs==p.count&&scan.report.scan.scored_pairs==p.scored&&scan.report.scan.invalid_pairs==p.invalid&&scan.report.scan.query_count==1+p.scored&&scan.report.scan.initial_node_slots==before.slots&&!scan.report.scan.node_slots&&!scan.report.scan.edge_slots);
  const bool indexed=scoring==working_fitch_scoring::affected_ancestors;CHECK(scan.report.scan.index.prepared==indexed);if(indexed)CHECK(scan.report.scan.index.queries==p.scored&&scan.report.scan.index.active_nodes==before.count);
  uint64_t valid{},begin{};for(unsigned k=0;k<4;++k){const auto& l=storage.lanes[k];const auto end=begin+p.count/4+(k<p.count%4);CHECK(l.begin==begin&&l.end==end&&l.initialized&&l.status==sampling_job_status::succeeded);
    uint64_t n=before.count,e=n-1,scored{};for(uint64_t i=begin;i<end;++i){const auto& a=scan.candidates[i];const auto& b=p.pairs[i];if(b.valid){++scored;if(!reuse){++n;e+=before.nodes[before.nodes[b.src].parent].degree==2?4:3;}}
      CHECK(a.attempted&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.valid==b.valid&&a.scored==b.valid&&a.node_slots==n&&a.edge_slots==e&&a.problem==(b.valid?errc::none:errc::invalid_graph));if(b.valid)CHECK(a.score==b.score&&a.ua_score==b.ua);else CHECK(a.problem_offset==b.dst);}
    CHECK(l.report.pairs==end-begin&&l.report.scored_pairs==scored&&l.report.query_count==scored&&l.report.node_slots==n&&l.report.edge_slots==e&&!storage.owners[k].tree.memory()&&!storage.owners[k].work.current()&&!storage.owners[k].score.current());valid+=scored;begin=end;}
  CHECK(valid==p.scored&&begin==p.count&&scan.report.scan.ranked_moves==(p.best==wt::none?0u:1u));const auto& best=storage.rank[0];if(p.best==wt::none)CHECK(best.candidate_index==spr_no_id);else{const auto& q=p.pairs[p.best];CHECK(best.candidate_index==p.best&&best.src==q.src&&best.dst==q.dst&&best.lca==q.lca&&best.score==q.score&&best.ua_score==q.ua);}}
void scientific(bool large,working_fitch_scoring scoring){memory_budget output_memory[2]{memory_budget{16*mib},memory_budget{16*mib}};graph output[2]{};wt::model finals[2]{};error e{};
  {memory_budget source_memory{32*mib},controller{16*mib};graph input{};REQUIRE(large?fc::emit(star(),input,options(&source_memory),e):rt::fixture(input,options(&source_memory),e,1,true));wt::model initial{};REQUIRE(initial.initialize(input));
    const unsigned steps=large?2:3;const uint64_t cap=large?68:8,id=large?16:12,seed=large?1979:2718;wt::transcript gold{},legacy{};auto control=initial;REQUIRE(wt::predict(control,seed,id,2,cap,steps,legacy));finals[0]=initial;REQUIRE(wt::predict(finals[0],seed,id,2,cap,steps,gold,false));finals[1]=finals[0];
    CHECK(gold.final_rng==legacy.final_rng&&gold.draws==steps&&gold.pairs==(large?124u:24u)&&gold.scored==(large?122u:12u)&&gold.queries==(large?124u:15u)&&finals[0].slots==(large?12u:9u)&&finals[0].edge_slots==(large?15u:17u));
    for(unsigned k=0;k<steps;++k)CHECK(gold.steps[k].chosen==legacy.steps[k].chosen&&gold.steps[k].final_rng==legacy.steps[k].final_rng&&gold.steps[k].move.new_parent==initial.slots+k);if(!large)CHECK(wt::tiny_literal(legacy,true));else CHECK(gold.steps[0].chosen==28&&gold.steps[1].chosen==61&&gold.final_rng==12565115488136481963ULL);
    sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=512*mib},e));fitch_test::frozen frozen{input};
    for(unsigned mode=0;mode<2;++mode){const bool reuse=mode;memory_budget work{16*mib},score{16*mib},current_memory{16*mib};working_tree main{};REQUIRE(main.initialize(input,options(&work,&input),e,{steps}));const spr_node* original[10]{};for(uint64_t n=0;n<input.nodes.size();++n)original[n]=&main.node_at(n);
      radius_spr_candidate journal[128]{};radius_spr_walk_step records[3]{};radius_spr_walk_job walk{};walk.id=id;walk.working=&main;walk.memory=&score;walk.options=options(&score,&input);walk.algorithm={2,8,1000000};walk.operation={2,cap,steps,seed};walk.scoring=scoring;
      walk.main_history=radius_spr_walk_main_history::commits_only;walk.candidates=journal;walk.candidate_capacity=128;walk.steps=records;walk.step_capacity=3;walk.continuation.enabled=true;
      graph source{};compact_snapshot_metrics first{};REQUIRE(snapshot_working_tree_compact(main,source,options(&current_memory),first,e));bank storage{};radius_spr_parallel_job scan{};scan.id=id;scan.source=&source;scan.logical_work=&main;scan.logical_score=gold.initial_score;scan.logical_ua_score=gold.initial_ua;
      scan.options=options(nullptr,&source);scan.algorithm=walk.algorithm;scan.operation={2,cap,scoring};scan.lanes=storage.lanes;scan.lane_count=4;scan.candidates=journal;scan.candidate_capacity=128;scan.ranks=storage.rank;scan.rank_capacity=1;if(reuse)scan.trial_history=spr_trial_history::reuse_scratch;
      radius_spr_walk_trajectory_metrics metrics{};REQUIRE(executor.run_radius_spr_walk_trajectory(walk,scan,source,options(&current_memory),metrics,e));observe(walk,gold);CHECK(metrics.scan_calls==steps&&metrics.submitted==4*steps&&metrics.succeeded==4*steps&&metrics.workers_used==4&&metrics.refresh_completed==steps-1&&metrics.refresh_remap_bytes==(large?88u:64u)&&!metrics.failed&&!metrics.cancelled);
      auto before=initial;wt::transcript prefix{};REQUIRE(wt::predict(before,seed,id,2,cap,steps-1,prefix,false));lanes(scan,storage,gold.steps[steps-1],before,reuse,scoring);
      CHECK(live(main,finals[mode])&&main.metrics.trial_committed==steps&&main.metrics.trial_started==steps&&!main.metrics.trial_rolled_back&&!score.allocation_count()&&frozen.unchanged(input));for(uint64_t n=0;n<input.nodes.size();++n)CHECK(original[n]==&main.node_at(n)&&main.node_at(n).source_node==n);
      REQUIRE(current(main,input,output[mode],output_memory[mode],gold.score,gold.ua));CHECK(wt::exact_output(input,finals[mode],output[mode]));}
    CHECK(frozen.unchanged(input));}
  source_free(output,finals);
}
bool large_source(graph& g,memory_budget& memory,error& e){const auto o=options(&memory);if(!g.initialize({.nodes=34,.edges=33,.mutations=1536,.alleles=1536,.strings=160,.samples=32},o,e))return false;
  for(unsigned site=0;site<64;++site)g.strings[site]='A';g.reference_sequence={0,64};uint64_t mutations{};
  for(unsigned n=0;n<34;++n)g.nodes[n].source_id=n;g.edges[0]={.source_id=0,.parent=0,.child=1,.clade=0,.weight=-0.0f};
  for(unsigned i=0;i<32;++i){const auto offset=64+3*i;g.strings[offset]='l';g.strings[offset+1]=uint8_t('0'+i/10);g.strings[offset+2]=uint8_t('0'+i%10);g.samples[i]={offset,3};auto& n=g.nodes[i+2];
    n.compat_sample_present=true;n.compat_sample=g.samples[i];n.samples_begin=i;n.sample_count=1;auto& edge=g.edges[i+1];edge={.source_id=int64_t(i+1),.parent=1,.child=i+2,.clade=i,.mutation_begin=mutations,.weight=float(i+2)};
    if(i/8)for(int32_t site=1;site<=64;++site){g.mutations[mutations]={.position=site,.parent=0,.reference=0,.has_reference=true,.alleles_begin=mutations,.allele_count=1};g.alleles[mutations++]=i/8;++edge.mutation_count;}}
  return mutations==1536&&finalize_graph(g,o,e);}
// Optional paired host measurement. The default test remains the tiny/STAR
// science above; 992 queries, 168 strict gains and 824 ties are analytic gold.
void measure(bool reuse){memory_budget source_memory{32*mib},controller{16*mib};error e{};uint64_t api{},index{},planned{},reserved{},peak{},allocations{},copies{};
  {graph input{};REQUIRE(large_source(input,source_memory,e));fitch_test::frozen frozen{input};owner owners[4]{};radius_spr_parallel_lane physical[4]{};for(unsigned i=0;i<4;++i)physical[i]={.working=&owners[i].tree,.working_memory=&owners[i].work,.memory=&owners[i].score};
    sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=512*mib},e));radius_spr_candidate pairs[992]{};radius_spr_rank rank[6]{};radius_spr_parallel_job scan{};
    scan.source=&input;scan.options=options(nullptr,&input);scan.algorithm={8,256,1000000000};scan.operation={2,992,working_fitch_scoring::full_tree};scan.max_moves=6;scan.lanes=physical;scan.lane_count=4;scan.candidates=pairs;scan.candidate_capacity=992;scan.ranks=rank;scan.rank_capacity=6;if(reuse)scan.trial_history=spr_trial_history::reuse_scratch;
    sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_parallel(scan,batch,e));api=batch.total_ns;const auto& r=scan.report.scan;CHECK(scan.status==sampling_job_status::succeeded&&scan.report.journal_complete&&r.complete&&r.baseline_score==1536&&!r.baseline_ua_score&&r.pairs==992&&r.scored_pairs==992&&!r.invalid_pairs&&r.profitable_pairs==168&&r.ties==824&&!r.worse&&r.query_count==993&&r.ranked_moves==6&&batch.submitted==4&&batch.succeeded==4&&batch.workers_used==4);
    // An A/A graft leaves root supports A7/C8/G8/T8: fixed-UA cost64,
    // unchanged total1536, using the subtree-optimum-mask tie policy.
    for(uint64_t i=0;i<992;++i){const uint64_t src=2+i/31,offset=i%31,dst=2+offset+(offset>=src-2);const bool improving=(src-2)/8&&(src-2)/8==(dst-2)/8;const auto& a=pairs[i];const auto ordinal=i%248+1;
      CHECK(a.attempted&&a.valid&&a.scored&&a.src==src&&a.dst==dst&&a.lca==1&&a.score==(improving?1472u:1536u)&&a.ua_score==(src<10&&dst<10?64u:0u)&&a.problem==errc::none&&a.node_slots==(reuse?34u:34+ordinal)&&a.edge_slots==(reuse?33u:33+3*ordinal));}
    for(unsigned i=0;i<6;++i)CHECK(rank[i].candidate_index==256+i&&rank[i].src==10&&rank[i].dst==11+i&&rank[i].lca==1&&rank[i].score==1472&&!rank[i].ua_score);
    for(unsigned i=0;i<4;++i){const auto& l=physical[i];const auto& tree=owners[i].tree;const auto& m=tree.metrics;CHECK(l.initialized&&l.begin==248*i&&l.end==248*(i+1)&&l.report.scored_pairs==248&&l.report.query_count==248&&tree.node_slots()==(reuse?34u:282u)&&tree.edge_slots()==(reuse?33u:777u)&&
        m.planned_additional_node_slots==(reuse?1u:248u)&&m.working_index_bytes==(reuse?560u:4512u)&&m.trial_started==248&&m.trial_rolled_back==248&&!m.trial_committed&&!m.inventory_growths&&!owners[i].score.current());
      for(uint64_t n=0;n<34;++n){const auto& a=tree.node_at(n);const auto& b=input.nodes[n];CHECK(a.active&&a.source_node==n&&a.kind==b.kind&&a.genome.id==b.genome.id&&a.genome.count==b.genome.count&&a.child_count==b.outgoing_count);}
      for(uint64_t n=0;n<33;++n){const auto& a=tree.edge_at(n);const auto& b=input.edges[n];CHECK(a.active&&a.parent==b.parent&&a.child==b.child&&fc::bits(a.weight)==fc::bits(b.weight));}
      index+=m.working_index_bytes;planned+=m.planned_bytes;reserved+=m.reserved_bytes;peak+=owners[i].score.peak();allocations+=owners[i].work.allocation_count()+owners[i].score.allocation_count();copies+=owners[i].work.tracked_copy_bytes()+owners[i].score.tracked_copy_bytes();}
    CHECK(frozen.unchanged(input));}
  CHECK(!source_memory.current()&&!controller.current());
  // These inventory totals follow topology()'s two slot loops; they are NOT
  // instrumented execution counters, nor biological DP cells or RSS.
  printf("history=%s pairs=992 scored=992 queries=993 workers=4 submitted=4 lane_post_nodes=%u lane_post_edges=%u index_bytes=%llu pool_planned_bytes=%llu pool_reserved_bytes=%llu score_peak_sum_bytes=%llu allocations=%llu copies=%llu derived_inventory_checks=%u api_ns=%llu\n",reuse?"reuse_scratch":"retain_history",reuse?34:282,reuse?33:777,
    (unsigned long long)index,(unsigned long long)planned,(unsigned long long)reserved,(unsigned long long)peak,(unsigned long long)allocations,(unsigned long long)copies,reuse?70432:560480,(unsigned long long)api);
}
} // namespace
int main(int argc,char** argv){if(argc==3&&!strcmp(argv[1],"--large")&&(!strcmp(argv[2],"retain_history")||!strcmp(argv[2],"reuse_scratch"))){measure(!strcmp(argv[2],"reuse_scratch"));return failures?1:0;}
  if(argc!=1){fprintf(stderr,"usage: %s [--large retain_history|reuse_scratch]\n",argv[0]);return 2;}primitive();scientific(false,working_fitch_scoring::full_tree);scientific(false,working_fitch_scoring::affected_ancestors);scientific(true,working_fitch_scoring::full_tree);scientific(true,working_fitch_scoring::affected_ancestors);
  if(!failures)puts("parallel scratch reuse preserves complete journals, scores, ranks, RNG, fixed-UA fresh payload and baseline addresses while reclaiming real trial tails");return failures?1:0;}
