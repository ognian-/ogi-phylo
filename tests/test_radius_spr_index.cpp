#include "radius_spr_fixture.hpp"
#include "spr_min_feedback_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
using namespace ogi_phylo;
namespace rt=radius_test;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"Fitch index assertion %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
constexpr uint64_t mib=uint64_t{1}<<20;
load_options options(memory_budget& memory,storage_backend pool=storage_backend::chain,genome_mode mode=genome_mode::shared,const graph* source=nullptr) {
  load_options out{.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=4096,.max_edges=16384};
  if (source) out.root_boundary={&source->genome_storage,source->nodes[source->root].genome}; return out;
}
bool live(const working_tree& a,const rt::model& b) {
  if (!a.usable() || a.trial_pending() || a.node_slots()!=b.slots || a.edge_slots()!=b.edge_slots || a.live_node_count()!=b.count) return false;
  for (uint64_t n=0;n<b.slots;++n) { const auto& x=a.node_at(n); const auto& y=b.nodes[n]; if (x.active!=y.active) return false; if (!x.active) continue;
    if (x.kind!=y.kind || x.child_count!=y.degree || (n!=b.root && x.parent_edge!=y.incoming)) return false;
    auto e=x.first_child; for (uint64_t c=0;c<y.degree;++c) { if (e==spr_no_id || a.edge_at(e).child!=y.children[c]) return false; e=a.edge_at(e).next; } if (e!=spr_no_id) return false;
  }
  for (uint64_t e=0;e<b.edge_slots;++e) { const auto& x=a.edge_at(e); const auto& y=b.edges[e]; if (x.active!=y.active) return false;
    if (x.active) { uint32_t p{},q{}; memcpy(&p,&x.weight,4); memcpy(&q,&y.weight,4); if (x.parent!=y.parent || x.child!=y.child || p!=q) return false; }
  } return true;
}
bool zero_index(const working_fitch_index_metrics& x) {
  return !x.prepared && !x.query_attempts && !x.queries && !x.active_nodes && !x.active_sites && !x.mask_cells && !x.mask_bytes &&
    !x.baseline_node_site_cells && !x.baseline_edge_site_cells && !x.affected_nodes && !x.node_site_cells && !x.edge_site_cells && !x.workspace_bytes && !x.prepare_ns && !x.query_ns;
}
void index_report(const working_fitch_index_metrics& x,uint64_t nodes,uint64_t sites,uint64_t valid) {
  CHECK(x.prepared && x.active_nodes==nodes && x.active_sites==sites && x.mask_cells==nodes*sites && x.mask_bytes>=x.mask_cells &&
    x.baseline_node_site_cells==nodes*sites && x.baseline_edge_site_cells==(nodes-1)*sites && x.query_attempts==valid && x.queries==valid);
  CHECK(x.node_site_cells==x.affected_nodes*sites && x.workspace_bytes>=x.mask_bytes);
}
// Literal endpoint records and heap topology, independent of Fitch/enumeration.
// Also supplies four-state and runtime-ID-permuted small TREEs.
bool balanced(graph& out,const load_options& requested,error& err,uint64_t tips,uint64_t sites,bool fixed=false,bool permuted=false) {
  const uint64_t nodes=2*tips; if (nodes>128 || sites>37) return false;
  uint8_t state[128][37]{};
  for (uint64_t n=tips;n<nodes;++n) for (uint64_t p=0;p<sites;++p) state[n][p]=uint8_t(((n-tips)>>(2*(p%3)))&3);
  if (tips==4 && sites==3) { const uint8_t dna[4][3]{{0,1,2},{1,2,0},{2,3,1},{3,0,2}}; for (unsigned n=0;n<4;++n) for (unsigned p=0;p<3;++p) state[tips+n][p]=dna[n][p]; }
  if (fixed) for (uint64_t p=0;p<sites;++p) state[0][p]=uint8_t(1+p%3);
  const auto id=[&](uint64_t n) { return permuted && n ? nodes-n : n; };
  uint64_t changes{}; for (uint64_t n=1;n<nodes;++n) for (uint64_t p=0;p<sites;++p) changes+=state[n/2][p]!=state[n][p];
  memory_budget seed_memory{8*mib}; storage_pool seed_pool{}; genome_store seed_store{}; genome_handle boundary{}; genome_entry seed[37]{}; uint64_t entries{};
  if (!seed_pool.initialize(seed_memory,storage_backend::chain,err) || !seed_store.initialize(seed_memory,seed_pool,genome_mode::shared,err)) return false;
  for (uint64_t p=0;p<sites;++p) if (state[0][p]) seed[entries++]={int32_t(p+1),state[0][p]};
  if (!seed_store.from_entries(seed,entries,boundary,err)) return false;
  auto init=requested; if (fixed) init.root_boundary={&seed_store,boundary};
  if (!out.initialize({.nodes=nodes,.edges=nodes-1,.mutations=changes,.alleles=changes,.strings=sites+nodes*4+8,.samples=tips,.annotations=1},init,err)) return false;
  for (uint64_t p=0;p<sites;++p) out.strings[p]='A'; out.reference_sequence={0,sites};
  const auto tail=sites+nodes*4; memcpy(&out.strings[tail],"ref\0tag",7); out.reference_id={tail,3}; out.annotations[0]={tail+4,3};
  for (uint64_t n=0;n<nodes;++n) { char name[5]{}; snprintf(name,sizeof(name),"%04u",unsigned(n)); memcpy(&out.strings[sites+n*4],name,4); auto& node=out.nodes[id(n)];
    node.source_id=int64_t(900+31*n); node.label={sites+n*4,4}; node.annotation_count=1;
    if (n>=tips) { node.samples_begin=n-tips; node.sample_count=1; node.compat_sample_present=true; node.compat_sample=node.label; out.samples[n-tips]=node.label; }
  }
  uint64_t at{}; for (uint64_t k=0;k<nodes-1;++k) { const auto n=permuted ? nodes-1-k : k+1,p=n/2,e=k; auto& edge=out.edges[e];
    edge={.source_id=int64_t(700+17*n),.parent=id(p),.child=id(n),.clade=n==1?0:n%2,.mutation_begin=at,.weight=n==1?-0.0f:float(int(n%7)-3)};
    for (uint64_t s=0;s<sites;++s) if (state[p][s]!=state[n][s]) { out.mutations[at]={.position=int32_t(s+1),.parent=state[p][s],.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1,.chromosome={tail+4,3}}; out.alleles[at++]=state[n][s]; ++edge.mutation_count; }
  }
  return at==changes && finalize_graph(out,init,err);
}
void catalogue(const graph& source,storage_backend pool,genome_mode mode,working_fitch_leaf_access access,bool all=false,bool nonworsening=false) {
  error err{}; rt::model initial{}; REQUIRE(initial.initialize(source));
  rt::pair expected[rt::pair_capacity]{}; size_t count{}; REQUIRE(initial.enumerate(2,expected,count));
  uint64_t baseline{},ua{},valid{},profitable{},ties{},worse{},eligible[rt::pair_capacity]{},nrank{},dense_cells{}; int32_t assigned[rt::capacity][3]{};
  REQUIRE(initial.score(baseline,ua,assigned)); auto final=initial;
  for (uint64_t i=0;i<count;++i) if (expected[i].valid) { ++valid; const auto before=final; final.apply(expected[i].src,expected[i].dst); dense_cells+=final.count;
    const auto nodes=final.slots,edges=final.edge_slots; final=before; final.slots=nodes; final.edge_slots=edges;
    if (expected[i].score<baseline) ++profitable; else if (expected[i].score==baseline) ++ties; else ++worse;
    if (expected[i].score<baseline || (nonworsening && expected[i].score==baseline)) eligible[nrank++]=i;
  }
  if (!all) for (uint64_t i=1;i<nrank;++i) { const auto value=eligible[i]; auto at=i; while (at) { const auto& a=expected[value]; const auto& b=expected[eligible[at-1]];
    if (a.score>b.score || (a.score==b.score && (a.src>b.src || (a.src==b.src && a.dst>=b.dst)))) break; eligible[at]=eligible[at-1]; --at; } eligible[at]=value; }
  if (!all && nrank>4) nrank=4;
  working_fitch_metrics full_baseline{}; memory_budget discovery{8*mib},work[2]{memory_budget{16*mib},memory_budget{16*mib}},score[2]{memory_budget{16*mib},memory_budget{16*mib}};
  working_tree trees[2]{}; for (unsigned s=0;s<2;++s) REQUIRE(trees[s].initialize(source,options(work[s],pool,mode,&source),err,{2*count+4}));
  REQUIRE(score_working_tree(trees[0],discovery,{2,64,1000000},access,full_baseline,err));
  fitch_test::frozen frozen{source}; radius_spr_candidate records[2][rt::pair_capacity]{}; radius_spr_rank ranks[2][rt::pair_capacity]{};
  for (unsigned s=0;s<2;++s) { radius_spr_collect_job job{.working=&trees[s],.memory=&score[s],.options=options(score[s],pool,mode),.algorithm={2,64,1000000},
      .operation={2,count,all?0u:4u,nonworsening?radius_spr_collect_acceptance::nonworsening:radius_spr_collect_acceptance::strict_profitable,all?radius_spr_collect_mode::all_profitable:radius_spr_collect_mode::ranked,s?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree},
      .leaf_access=access,.candidates=records[s],.candidate_capacity=rt::pair_capacity,.ranks=ranks[s],.rank_capacity=rt::pair_capacity};
    job.algorithm.trial_scoring=fitch_trial_scoring::dense_control;
    REQUIRE(run_radius_spr_collect(job)); const auto& r=job.report;
    CHECK(r.complete && r.baseline_score==baseline && r.baseline_ua_score==ua && r.pairs==count && r.scored_pairs==valid && r.invalid_pairs==count-valid &&
      r.profitable_pairs==profitable && r.ties==ties && r.worse==worse && r.query_count==1+valid && r.ranked_moves==nrank && live(trees[s],final));
    for (uint64_t i=0;i<count;++i) { const auto& a=records[s][i]; const auto& b=expected[i]; CHECK(a.attempted && a.src==b.src && a.dst==b.dst && a.lca==b.lca && a.valid==b.valid && a.scored==b.valid);
      if (b.valid) CHECK(a.score==b.score && a.ua_score==b.ua); }
    for (uint64_t i=0;i<nrank;++i) { const auto k=eligible[i]; const auto& a=ranks[s][i]; const auto& b=expected[k]; CHECK(a.candidate_index==k && a.src==b.src && a.dst==b.dst && a.lca==b.lca && a.score==b.score && a.ua_score==b.ua); }
    if (s) { index_report(r.index,initial.count,full_baseline.active_sites,valid); CHECK(r.index.node_site_cells<=dense_cells*full_baseline.active_sites); }
    else CHECK(zero_index(r.index));
    CHECK(!score[s].current() && !trees[s].trial_pending() && !trees[s].metrics.trial_committed && trees[s].metrics.trial_rolled_back==valid && frozen.unchanged(source));
  }
}
void accepted(storage_backend pool,genome_mode mode) {
  memory_budget output_memory{32*mib},scratch{32*mib}; graph output{}; error err{};
  { memory_budget input_memory{32*mib},work_memory{32*mib},score{16*mib}; graph input{}; REQUIRE(rt::fixture(input,options(input_memory,pool,mode),err));
    rt::model model{}; REQUIRE(model.initialize(input)); working_tree tree{}; REQUIRE(tree.initialize(input,options(work_memory,pool,mode,&input),err,{32})); fitch_test::frozen frozen{input};
    for (unsigned scan=0;scan<2;++scan) { const auto before=model; rt::expected expected{}; REQUIRE(rt::scan(model,2,8,expected)); radius_spr_candidate candidates[8]{};
      radius_spr_job job{.working=&tree,.memory=&score,.options=options(score,pool,mode),.algorithm={2,8,1000000},.operation={2,8,working_fitch_scoring::affected_ancestors},.candidates=candidates,.candidate_capacity=8};
      job.algorithm.trial_scoring=fitch_trial_scoring::dense_control;
      REQUIRE(run_radius_spr(job)); const auto& r=job.report; CHECK(r.complete && r.committed==expected.committed && r.baseline_score==expected.baseline && r.baseline_ua_score==expected.baseline_ua && r.best_score==expected.best && r.best_ua_score==expected.best_ua && live(tree,model));
      rt::pair pairs[rt::pair_capacity]{}; size_t count{}; REQUIRE(before.enumerate(2,pairs,count)); CHECK(count==8);
      for (uint64_t i=0;i<count;++i) { const auto& a=candidates[i]; const auto& b=pairs[i]; CHECK(a.src==b.src && a.dst==b.dst && a.lca==b.lca && a.valid==b.valid && a.scored==b.valid); if (b.valid) CHECK(a.score==b.score && a.ua_score==b.ua); }
      index_report(r.index,before.count,1,expected.scored); CHECK(!score.current() && frozen.unchanged(input));
      if (!scan) CHECK(r.committed && r.src==3 && r.dst==5 && r.score==1 && !r.ua_score && tree.node_slots()>tree.live_node_count()); else CHECK(!r.committed && r.baseline_score==1 && !r.baseline_ua_score);
    }
    graph projection{}; working_fitch_job publish{.input=&tree,.memory=&output_memory,.options=options(output_memory,pool,mode),.algorithm={2,8,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&output};
    REQUIRE(run_working_fitch(publish)); CHECK(rt::exact_output(input,model,output) && frozen.unchanged(input));
  }
  auto validate=options(scratch,pool,mode,&output); CHECK(validate_semantics(output,validate,err) && validate_semantics_dense(output,validate,err));
}
void proper(storage_backend pool,genome_mode mode) {
  memory_budget fragment_memory{32*mib}; graph fragment{}; error err{};
  { memory_budget source_memory{32*mib},atlas_memory{16*mib}; graph source{}; REQUIRE(feedback_test::selected_tree(source,options(source_memory,pool,mode),err,true));
    anchored_source atlas{}; anchor_handle anchor{}; anchored_extraction_metrics extracted{};
    REQUIRE(atlas.initialize(source,7,options(atlas_memory,pool,mode),err) && atlas.prepare_anchor(6,anchor,err));
    REQUIRE(atlas.extract(anchor,fragment,options(fragment_memory,pool,mode),extracted,err));
    CHECK(fragment.nodes.size()==4 && fitch_test::base(fragment,fragment.root,2)==1);
  }
  // The imported ACA boundary survives its original SOURCE and atlas owners.
  catalogue(fragment,pool,mode,working_fitch_leaf_access::stream,false,true);
}
void science() {
  const storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; const genome_mode modes[]{genome_mode::shared,genome_mode::copied};
  const working_fitch_leaf_access accesses[]{working_fitch_leaf_access::point,working_fitch_leaf_access::stream};
  for (auto pool:pools) for (auto mode:modes) { for (auto access:accesses) {
    for (unsigned kind=0;kind<4;++kind) { memory_budget memory{32*mib}; graph source{}; error err{}; REQUIRE(rt::fixture(source,options(memory,pool,mode),err,kind,kind==1)); catalogue(source,pool,mode,access,kind==2,kind==1); }
    for (unsigned permutation=0;permutation<2;++permutation) { memory_budget memory{32*mib}; graph source{}; error err{}; REQUIRE(balanced(source,options(memory,pool,mode),err,4,3,true,permutation)); catalogue(source,pool,mode,access,false,true); }
    { memory_budget memory{32*mib}; graph source{}; error err{}; REQUIRE(rt::fixture(source,options(memory,pool,mode),err,1)); catalogue(source,pool,mode,access); }
  } accepted(pool,mode); proper(pool,mode); }
}
uint64_t now() { timespec t{}; clock_gettime(CLOCK_MONOTONIC,&t); return uint64_t(t.tv_sec)*1000000000+uint64_t(t.tv_nsec); }
int measure(bool indexed) {
  memory_budget source_memory{32*mib},working_memory{32*mib},score{16*mib}; graph source{}; error err{};
  if (!balanced(source,options(source_memory),err,64,37)) return 2; fitch_test::frozen frozen{source};
  radius_spr_candidate first[512]{}; radius_spr_rank first_ranks[4]{};
  uint64_t prepare{},query{},index_query{},wall{},baseline_cells{},dirty_cells{},dirty_edges{},affected{},masks{},workspace{},queries{},init_ns{},cleanup_ns{};
  const auto began=now();
  for (unsigned repeat=0;repeat<50;++repeat) { const auto init=now(); uint64_t cleanup_start{}; {
    working_tree tree{}; if (!tree.initialize(source,options(working_memory,storage_backend::chain,genome_mode::shared,&source),err,{516})) return 3; init_ns+=now()-init;
    radius_spr_candidate candidates[512]{}; radius_spr_rank ranks[4]{};
    radius_spr_collect_job job{.working=&tree,.memory=&score,.options=options(score),.algorithm={4,37,1000000},
      .operation={2,512,4,radius_spr_collect_acceptance::strict_profitable,radius_spr_collect_mode::ranked,indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree},
      .candidates=candidates,.candidate_capacity=512,.ranks=ranks,.rank_capacity=4};
    job.algorithm.trial_scoring=fitch_trial_scoring::dense_control;
    if (!run_radius_spr_collect(job)) { fprintf(stderr,"measure error %u at %llu\n",unsigned(job.problem.code),(unsigned long long)job.problem.offset); return 4; }
    const auto& r=job.report; if (r.pairs!=374 || r.scored_pairs!=248 || r.query_count!=249 || tree.metrics.trial_committed || tree.trial_pending() || score.current()) return 5;
    if (!repeat) { memcpy(first,candidates,sizeof(first)); memcpy(first_ranks,ranks,sizeof(ranks));
      printf("scan baseline=%llu ua=%llu pairs=%llu invalid=%llu scored=%llu profitable=%llu ties=%llu worse=%llu queries=%llu ranks=%llu\n",(unsigned long long)r.baseline_score,(unsigned long long)r.baseline_ua_score,(unsigned long long)r.pairs,(unsigned long long)r.invalid_pairs,(unsigned long long)r.scored_pairs,(unsigned long long)r.profitable_pairs,(unsigned long long)r.ties,(unsigned long long)r.worse,(unsigned long long)r.query_count,(unsigned long long)r.ranked_moves); }
    for (uint64_t i=0;i<r.pairs;++i) { const auto& a=candidates[i]; const auto& b=first[i]; if (a.src!=b.src || a.dst!=b.dst || a.lca!=b.lca || a.valid!=b.valid || a.score!=b.score || a.ua_score!=b.ua_score) return 6; }
    for (unsigned i=0;i<4;++i) if (memcmp(&ranks[i],&first_ranks[i],sizeof(ranks[i]))) return 7;
    prepare+=r.index.prepare_ns; index_query+=r.index.query_ns; query+=r.query_ns; wall+=r.total_ns; queries+=r.query_count;
    baseline_cells+=r.index.baseline_node_site_cells; dirty_cells+=r.index.node_site_cells; dirty_edges+=r.index.edge_site_cells; affected+=r.index.affected_nodes;
    if (r.index.mask_bytes>masks) masks=r.index.mask_bytes; if (r.index.workspace_bytes>workspace) workspace=r.index.workspace_bytes;
    if (!frozen.unchanged(source)) return 8; cleanup_start=now();
  } cleanup_ns+=now()-cleanup_start; }
  const auto elapsed=now()-began;
  for (uint64_t i=0;i<374;++i) { const auto& a=first[i]; printf("candidate index=%llu src=%llu dst=%llu lca=%llu valid=%u score=%llu ua=%llu\n",(unsigned long long)i,(unsigned long long)a.src,(unsigned long long)a.dst,(unsigned long long)a.lca,unsigned(a.valid),(unsigned long long)a.score,(unsigned long long)a.ua_score); }
  for (unsigned i=0;i<4;++i) { const auto& a=first_ranks[i]; printf("rank index=%u candidate=%llu src=%llu dst=%llu score=%llu ua=%llu\n",i,(unsigned long long)a.candidate_index,(unsigned long long)a.src,(unsigned long long)a.dst,(unsigned long long)a.score,(unsigned long long)a.ua_score); }
  printf("measure indexed=%u repeats=50 nodes=128 tips=64 sites=37 tile=4 radius=2 cap=512 queries=%llu full_logical_node_cells=58963200 baseline_node_cells=%llu affected_nodes=%llu dirty_node_cells=%llu dirty_edge_cells=%llu mask_bytes=%llu workspace_bytes=%llu prepare_ns=%llu index_query_ns=%llu query_ns=%llu scan_ns=%llu initialize_ns=%llu cleanup_ns=%llu loop_ns=%llu source_current=%llu work_current=%llu work_peak=%llu score_current=%llu score_peak=%llu score_scratch_peak=%llu score_allocations=%llu score_copy_bytes=%llu\n",unsigned(indexed),(unsigned long long)queries,(unsigned long long)baseline_cells,(unsigned long long)affected,(unsigned long long)dirty_cells,(unsigned long long)dirty_edges,(unsigned long long)masks,(unsigned long long)workspace,(unsigned long long)prepare,(unsigned long long)index_query,(unsigned long long)query,(unsigned long long)wall,(unsigned long long)init_ns,(unsigned long long)cleanup_ns,(unsigned long long)elapsed,(unsigned long long)source_memory.current(),(unsigned long long)working_memory.current(),(unsigned long long)working_memory.peak(),(unsigned long long)score.current(),(unsigned long long)score.peak(),(unsigned long long)score.scratch_peak(),(unsigned long long)score.allocation_count(),(unsigned long long)score.tracked_copy_bytes());
  return working_memory.current() || score.current() || !frozen.unchanged(source) ? 9 : 0;
}
// Optional App136 ROOT-only fresh-TREE parallel comparison. The literal SOURCE
// and 374-record oracle remain exactly those of the qualified serial measure.
int parallel_measure(bool indexed,unsigned workers) {
  memory_budget source_memory{32*mib},control{16*mib}; graph source{}; error err{};
  if (!balanced(source,options(source_memory),err,64,37)) return 2; fitch_test::frozen frozen{source};
  memory_budget work[4]{memory_budget{32*mib},memory_budget{32*mib},memory_budget{32*mib},memory_budget{32*mib}};
  memory_budget score[4]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};
  sampling_executor executor{}; if (!executor.initialize(workers,{.memory=&control,.workers=workers,.aggregate_owned_bytes=512*mib},err)) return 3;
  radius_spr_candidate first[512]{}; radius_spr_rank first_ranks[4]{};
  uint64_t api{},joined{},query{},prepare{},leaf_query{},baseline_cells{},dirty_cells{},dirty_edges{},affected{},copies{},masks{},workspace{},query_workspace{},initialize{},enumerate{},queries{},tasks{};
  const auto began=now();
  for (unsigned repeat=0;repeat<50;++repeat) {
    working_tree trees[4]{}; radius_spr_parallel_lane lanes[4]{};
    for (unsigned i=0;i<workers;++i) { lanes[i].working=&trees[i]; lanes[i].working_memory=&work[i]; lanes[i].memory=&score[i]; }
    radius_spr_candidate candidates[512]{}; radius_spr_rank ranks[4]{}; auto init=options(source_memory,storage_backend::chain,genome_mode::shared,&source); init.memory=nullptr;
    radius_spr_parallel_job job{.source=&source,.options=init,.algorithm={4,37,1000000},.operation={2,512,indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree},
      .max_moves=4,.lanes=lanes,.lane_count=workers,.candidates=candidates,.candidate_capacity=512,.ranks=ranks,.rank_capacity=4};
    job.algorithm.trial_scoring=fitch_trial_scoring::dense_control;
    sampling_spr_batch_metrics batch{}; const auto at=now();
    if (!executor.run_radius_spr_parallel(job,batch,err)) { fprintf(stderr,"parallel measure error %u %s\n",unsigned(err.code),err.message); return 4; }
    api+=now()-at; const auto& r=job.report.scan; const auto& x=r.index;
    if (!r.complete || !job.report.journal_complete || r.pairs!=374 || r.scored_pairs!=248 || r.query_count!=249 || !frozen.unchanged(source)) return 5;
    if (!repeat) { memcpy(first,candidates,sizeof(first)); memcpy(first_ranks,ranks,sizeof(ranks));
      printf("scan baseline=%llu ua=%llu pairs=%llu invalid=%llu scored=%llu profitable=%llu ties=%llu worse=%llu queries=%llu ranks=%llu\n",(unsigned long long)r.baseline_score,(unsigned long long)r.baseline_ua_score,(unsigned long long)r.pairs,(unsigned long long)r.invalid_pairs,(unsigned long long)r.scored_pairs,(unsigned long long)r.profitable_pairs,(unsigned long long)r.ties,(unsigned long long)r.worse,(unsigned long long)r.query_count,(unsigned long long)r.ranked_moves);
      printf("admission source_current=%llu controller_current=%llu reserved_bytes=%llu\n",(unsigned long long)job.report.source_current_bytes,(unsigned long long)job.report.controller_current_bytes,(unsigned long long)job.report.reserved_bytes);
    }
    for (uint64_t i=0;i<374;++i) { const auto& a=candidates[i]; const auto& b=first[i]; if (a.src!=b.src || a.dst!=b.dst || a.lca!=b.lca || a.valid!=b.valid || a.score!=b.score || a.ua_score!=b.ua_score) return 6; }
    for (unsigned i=0;i<4;++i) if (memcmp(ranks+i,first_ranks+i,sizeof(ranks[i]))) return 7;
    for (unsigned i=0;i<workers;++i) { if (score[i].current() || trees[i].trial_pending() || trees[i].metrics.trial_committed) return 8;
      if (!repeat) printf("lane index=%u begin=%llu end=%llu queries=%llu build_cells=%llu mask_bytes=%llu dirty_cells=%llu query_workspace_bytes=%llu\n",i,(unsigned long long)lanes[i].begin,(unsigned long long)lanes[i].end,(unsigned long long)lanes[i].report.query_count,(unsigned long long)lanes[i].report.index.baseline_node_site_cells,(unsigned long long)lanes[i].report.index.mask_bytes,(unsigned long long)lanes[i].report.index.node_site_cells,(unsigned long long)lanes[i].report.index.query_workspace_bytes);
    }
    joined+=r.scan_ns; query+=r.query_ns; prepare+=x.prepare_ns; leaf_query+=x.query_ns; baseline_cells+=x.baseline_node_site_cells; dirty_cells+=x.node_site_cells; dirty_edges+=x.edge_site_cells; affected+=x.affected_nodes;
    initialize+=job.report.initialize_ns; enumerate+=job.report.enumeration_ns; queries+=r.query_count; tasks+=batch.submitted;
    if (x.mask_bytes>masks) masks=x.mask_bytes; if (x.workspace_bytes>workspace) workspace=x.workspace_bytes; if (x.query_workspace_bytes>query_workspace) query_workspace=x.query_workspace_bytes;
  }
  const auto loop=now()-began;
  for (uint64_t i=0;i<374;++i) { const auto& a=first[i]; printf("candidate index=%llu src=%llu dst=%llu lca=%llu valid=%u score=%llu ua=%llu\n",(unsigned long long)i,(unsigned long long)a.src,(unsigned long long)a.dst,(unsigned long long)a.lca,unsigned(a.valid),(unsigned long long)a.score,(unsigned long long)a.ua_score); }
  for (unsigned i=0;i<4;++i) { const auto& a=first_ranks[i]; printf("rank index=%u candidate=%llu src=%llu dst=%llu score=%llu ua=%llu\n",i,(unsigned long long)a.candidate_index,(unsigned long long)a.src,(unsigned long long)a.dst,(unsigned long long)a.score,(unsigned long long)a.ua_score); }
  for (unsigned i=0;i<workers;++i) { if (work[i].current() || score[i].current()) return 9; copies+=score[i].tracked_copy_bytes();
    printf("budget lane=%u work_limit=%llu work_current=%llu work_peak=%llu score_limit=%llu score_current=%llu score_peak=%llu score_scratch_peak=%llu score_allocations=%llu score_copies=%llu\n",i,(unsigned long long)work[i].limit(),(unsigned long long)work[i].current(),(unsigned long long)work[i].peak(),(unsigned long long)score[i].limit(),(unsigned long long)score[i].current(),(unsigned long long)score[i].peak(),(unsigned long long)score[i].scratch_peak(),(unsigned long long)score[i].allocation_count(),(unsigned long long)score[i].tracked_copy_bytes()); }
  printf("parallel_measure indexed=%u workers=%u repeats=50 nodes=128 tips=64 sites=37 tile=4 radius=2 cap=512 queries=%llu tasks=%llu full_logical_node_cells=58963200 baseline_node_cells=%llu affected_nodes=%llu dirty_node_cells=%llu dirty_edge_cells=%llu mask_bytes=%llu workspace_bytes=%llu query_workspace_bytes=%llu score_copy_bytes=%llu prepare_ns=%llu index_query_SUM_ns=%llu query_SUM_ns=%llu joined_scan_ns=%llu initialize_ns=%llu enumerate_ns=%llu api_wall_ns=%llu loop_ns=%llu source_current=%llu controller_current=%llu\n",unsigned(indexed),workers,(unsigned long long)queries,(unsigned long long)tasks,(unsigned long long)baseline_cells,(unsigned long long)affected,(unsigned long long)dirty_cells,(unsigned long long)dirty_edges,(unsigned long long)masks,(unsigned long long)workspace,(unsigned long long)query_workspace,(unsigned long long)copies,(unsigned long long)prepare,(unsigned long long)leaf_query,(unsigned long long)query,(unsigned long long)joined,(unsigned long long)initialize,(unsigned long long)enumerate,(unsigned long long)api,(unsigned long long)loop,(unsigned long long)source_memory.current(),(unsigned long long)control.current());
  return frozen.unchanged(source)?0:10;
}
}
int main(int argc,char** argv) {
  if (argc==4 && !strcmp(argv[1],"--measure") && (!strcmp(argv[2],"full") || !strcmp(argv[2],"index")) && (!strcmp(argv[3],"1") || !strcmp(argv[3],"4"))) return parallel_measure(!strcmp(argv[2],"index"),!strcmp(argv[3],"4")?4:1);
  if (argc==3 && !strcmp(argv[1],"--measure") && (!strcmp(argv[2],"full") || !strcmp(argv[2],"index"))) return measure(!strcmp(argv[2],"index"));
  if (argc!=1) return 2; science(); return failures?1:0;
}
