#include "radius_spr_fixture.hpp"
#include <ogi_phylo/radius_spr.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace rt=radius_test;
namespace {
int failures{};
void check(bool okay,int line) { if (!okay) { fprintf(stderr,"radius SPR assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options options(memory_budget& memory,storage_backend pool,genome_mode mode,const graph* source=nullptr) {
  load_options out{.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=64,.max_edges=256};
  if (source) out.root_boundary={&source->genome_storage,source->nodes[source->root].genome}; return out;
}
radius_spr_job job(working_tree& working,memory_budget& score,radius_spr_candidate* records,storage_backend pool,genome_mode mode,uint64_t radius,uint64_t cap,uint64_t id=12) {
  return {.id=id,.working=&working,.memory=&score,.options=options(score,pool,mode),.algorithm={2,8,1000000},.operation={radius,cap},.candidates=records,.candidate_capacity=size_t(rt::pair_capacity)};
}
bool live(const working_tree& actual,const rt::model& m) {
  if (!actual.usable() || actual.trial_pending() || actual.node_slots()!=m.slots || actual.edge_slots()!=m.edge_slots || actual.live_node_count()!=m.count || actual.live_edge_count()+1!=m.count || actual.root()!=m.root) return false;
  const auto* source=actual.source(); if (!source) return false;
  for (uint64_t n=0;n<m.slots;++n) { const auto& a=actual.node_at(n); const auto& expected=m.nodes[n]; if (a.active!=expected.active) return false; if (!a.active) continue;
    if (a.kind!=expected.kind || a.child_count!=expected.degree || (n!=m.root && a.parent_edge!=expected.incoming)) return false;
    uint64_t edge=a.first_child; for (uint64_t c=0;c<expected.degree;++c) { if (edge==spr_no_id || actual.edge_at(edge).child!=expected.children[c]) return false; edge=actual.edge_at(edge).next; } if (edge!=spr_no_id) return false;
    for (int32_t p=1;p<=3;++p) { int32_t value{}; auto cursor=source->genome_storage.begin(a.genome); genome_entry entry{}; while (source->genome_storage.next(cursor,entry)) if (entry.position==p) value=entry.base; if (value!=expected.bases[p-1]) return false; }
  }
  for (uint64_t e=0;e<m.edge_slots;++e) { const auto& a=actual.edge_at(e); if (a.active!=m.edges[e].active) return false;
    if (a.active) { uint32_t x{},y{}; memcpy(&x,&a.weight,4); memcpy(&y,&m.edges[e].weight,4); if (a.parent!=m.edges[e].parent || a.child!=m.edges[e].child || x!=y) return false; }
  } return true;
}
void report(const radius_spr_job& actual,const rt::expected& e,const rt::model& initial,const rt::model& final) {
  const auto& r=actual.report;
  CHECK(r.attempted && r.complete==e.complete && r.incomplete==!e.complete && r.selected==e.committed && r.committed==e.committed && !r.cancelled);
  CHECK(r.baseline_score==e.baseline && r.baseline_ua_score==e.baseline_ua && r.score==(e.committed ? e.best : e.baseline) && r.ua_score==(e.committed ? e.best_ua : e.baseline_ua));
  CHECK(r.best_score==e.best && r.best_ua_score==e.best_ua && r.best_index==e.best_index && r.src==e.src && r.dst==e.dst && r.lca==e.lca);
  CHECK(r.pairs==e.pairs && r.invalid_pairs==e.invalid && r.scored_pairs==e.scored && r.improving==e.improving && r.ties==e.ties && r.worse==e.worse && r.query_count==e.queries);
  CHECK(r.initial_nodes==initial.count && r.initial_edges+1==initial.count && r.initial_node_slots==initial.slots && r.initial_edge_slots==initial.edge_slots && r.live_nodes==final.count && r.live_edges+1==final.count && r.node_slots==final.slots && r.edge_slots==final.edge_slots);
  CHECK(actual.status==(e.complete ? sampling_job_status::succeeded : sampling_job_status::failed) && live(*actual.working,final));
  rt::pair pairs[rt::pair_capacity]{}; size_t count{}; REQUIRE(initial.enumerate(actual.operation.radius,pairs,count)); auto nodes=initial.slots,edges=initial.edge_slots;
  for (uint64_t i=0;i<e.pairs;++i) { const auto& observed=actual.candidates[i]; const auto& expected=pairs[i];
    CHECK(observed.attempted && observed.src==expected.src && observed.dst==expected.dst && observed.lca==expected.lca && observed.valid==expected.valid && observed.scored==expected.valid);
    if (expected.valid) { ++nodes; edges+=initial.nodes[initial.nodes[expected.src].parent].degree==2 ? 4 : 3; CHECK(observed.score==expected.score && observed.ua_score==expected.ua && observed.problem==errc::none); }
    else CHECK(observed.problem==errc::invalid_graph); CHECK(observed.node_slots==nodes && observed.edge_slots==edges);
  }
}
void scenario(storage_backend pool,genome_mode mode,unsigned kind,uint64_t radius,uint64_t cap,bool fixed=false,bool second=false) {
  memory_budget output_memory{32*rt::mib},scratch{32*rt::mib}; graph output{}; error err{};
  { memory_budget source_memory{32*rt::mib},working_memory{32*rt::mib},score_memory{16*rt::mib}; graph source{}; REQUIRE(rt::fixture(source,options(source_memory,pool,mode),err,kind,fixed));
    working_tree working{}; REQUIRE(working.initialize(source,options(working_memory,pool,mode,&source),err,{cap+1})); rt::model initial{}; REQUIRE(initial.initialize(source)); auto final=initial; rt::expected expected{}; REQUIRE(rt::scan(final,radius,cap,expected));
    const spr_node* nodes[rt::capacity]{}; const spr_edge* edges[4*rt::capacity]{}; for (uint64_t n=0;n<initial.slots;++n) nodes[n]=&working.node_at(n); for (uint64_t e=0;e<initial.edge_slots;++e) edges[e]=&working.edge_at(e);
    fitch_test::frozen frozen{source}; radius_spr_candidate records[rt::pair_capacity]{}; auto search=job(working,score_memory,records,pool,mode,radius,cap);
    CHECK(run_radius_spr(search)==expected.complete); report(search,expected,initial,final); CHECK(frozen.unchanged(source) && !score_memory.current() && !working.trial_pending());
    for (uint64_t n=0;n<initial.slots;++n) CHECK(nodes[n]==&working.node_at(n)); for (uint64_t e=0;e<initial.edge_slots;++e) CHECK(edges[e]==&working.edge_at(e));
    if (!kind && !fixed && radius==2 && cap==4) CHECK(search.report.best_score==1 && !search.report.selected && search.report.score==2 && search.report.query_count==3 && working.node_slots()==8 && working.edge_slots()==13);
    if (!kind && !fixed && radius==2 && cap==8) CHECK(search.report.committed && search.report.src==3 && search.report.dst==5 && search.report.query_count==5 && working.node_slots()==11 && working.edge_slots()==25 && working.metrics.trial_started==5 && working.metrics.trial_rolled_back==4 && working.metrics.trial_committed==1);
    if (second) { const auto before=final; rt::expected again{}; REQUIRE(rt::scan(final,radius,cap,again)); working.metrics={}; auto next=job(working,score_memory,records,pool,mode,radius,cap); REQUIRE(run_radius_spr(next)); report(next,again,before,final); CHECK(again.baseline==1 && !again.committed && working.node_slots()==15 && working.edge_slots()==41 && working.metrics.trial_started==4 && working.metrics.trial_rolled_back==4 && !working.metrics.trial_committed); }
    graph compact{}; working_fitch_job publish{.id=12,.input=&working,.memory=&output_memory,.options=options(output_memory,pool,mode),.algorithm={2,8,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&compact,.output=&output};
    REQUIRE(run_working_fitch(publish)); CHECK(publish.compact.mutations==final.endpoint() && rt::exact_output(source,final,output) && frozen.unchanged(source));
    if (!kind && !fixed && expected.committed) CHECK(publish.compact.mutations==2 && output.mutations.size()==1 && publish.score==1 && !publish.ua_score);
  }
  CHECK(validate_semantics(output,options(scratch,pool,mode,&output),err));
}
void literal_models(storage_backend pool,genome_mode mode) {
  memory_budget memory{32*rt::mib}; error err{}; graph source{}; REQUIRE(rt::fixture(source,options(memory,pool,mode),err)); rt::model model{}; REQUIRE(model.initialize(source)); rt::pair pairs[rt::pair_capacity]{}; size_t count{};
  REQUIRE(model.enumerate(1,pairs,count)); CHECK(count==4); for (unsigned i=0;i<4;++i) CHECK(pairs[i].src==rt::r1_src[i] && pairs[i].dst==rt::r1_dst[i] && !pairs[i].valid);
  REQUIRE(model.enumerate(2,pairs,count)); CHECK(count==8); for (unsigned i=0;i<8;++i) CHECK(pairs[i].src==rt::r2_src[i] && pairs[i].dst==rt::r2_dst[i] && pairs[i].valid==(rt::r2_scores[i]!=rt::none) && (!pairs[i].valid || pairs[i].score==rt::r2_scores[i]));
}
void failures_and_stop(storage_backend pool,genome_mode mode,unsigned variant) {
  memory_budget source_memory{32*rt::mib},working_memory{32*rt::mib},score_memory{variant==0 ? 1 : 16*rt::mib}; graph source{}; error err{}; const bool poly=variant==1 || variant==2 || variant==3 || variant==5 || variant==6;
  REQUIRE(rt::fixture(source,options(source_memory,pool,mode),err,poly ? 3 : 0)); auto work_options=options(working_memory,pool,mode); if (variant==2) work_options.max_nodes=6; if (variant==3) work_options.max_edges=5;
  working_tree working{}; REQUIRE(working.initialize(source,work_options,err,{17})); rt::model original{}; REQUIRE(original.initialize(source)); fitch_test::frozen frozen{source}; radius_spr_candidate candidates[rt::pair_capacity]{}; candidates[0].src=99;
  auto search=job(working,score_memory,candidates,pool,mode,poly ? 1 : 2,poly ? 12 : 8); if (variant==1) search.algorithm.max_node_site_work=6;
  if (variant==5) search.options.max_nodes=6; if (variant==6) search.options.max_edges=5;
  ogi::stop_source stop{}; if (variant==4) REQUIRE(stop.request_stop());
  CHECK(!run_radius_spr(search,stop.get_token()) && !search.report.committed && !working.trial_pending() && working.usable() && frozen.unchanged(source) && !score_memory.current());
  if (variant==4) CHECK(search.report.cancelled && search.status==sampling_job_status::cancelled && !search.report.query_count && !search.report.pairs && !candidates[0].attempted && candidates[0].src==0);
  else { CHECK(search.status==sampling_job_status::failed && search.problem.code==errc::resource_limit);
    if (variant==1) { original.slots+=1; original.edge_slots+=3; CHECK(search.report.pairs==1 && search.report.query_count==2 && candidates[0].valid && !candidates[0].scored && working.metrics.trial_rolled_back==1); }
    if (variant==2 || variant==3) CHECK(search.report.pairs==1 && search.report.query_count==1 && !candidates[0].valid && !search.report.invalid_pairs);
    if (variant==5 || variant==6) { original.slots+=1; original.edge_slots+=3; CHECK(search.report.pairs==1 && search.report.query_count==1 && candidates[0].valid && !candidates[0].scored && !search.report.invalid_pairs && working.metrics.trial_rolled_back==1); }
    if (!variant) CHECK(!search.report.pairs && search.report.query_count==1);
  }
  CHECK(live(working,original));
}
void preflight(storage_backend pool,genome_mode mode,unsigned variant) {
  memory_budget source_memory{32*rt::mib},working_memory{32*rt::mib},score_memory{16*rt::mib},controller{16*rt::mib}; graph source{}; error err{};
  REQUIRE(rt::fixture(source,options(source_memory,pool,mode),err)); working_tree working{}; REQUIRE(working.initialize(source,options(working_memory,pool,mode),err,{9})); rt::model expected{}; REQUIRE(expected.initialize(source)); radius_spr_candidate candidates[rt::pair_capacity]{}; candidates[0].src=99;
  auto search=job(working,score_memory,candidates,pool,mode,2,8); if (variant==0) search.operation.radius=0; if (variant==1) search.operation.pair_cap=0; if (variant==2) search.candidate_capacity=7;
  if (variant==3) search.options.memory=&working_memory; if (variant==4) search.memory=search.options.memory=&source_memory; if (variant==5) search.candidates=reinterpret_cast<radius_spr_candidate*>(&search);
  if (variant==6) search.candidate_capacity=__SIZE_MAX__; if (variant==7) search.operation.pair_cap=rt::none;
  uint8_t bytes[sizeof(search)]{},records[sizeof(candidates)]{}; memcpy(bytes,&search,sizeof(search)); memcpy(records,candidates,sizeof(candidates)); uint64_t admission{};
  CHECK(!radius_spr_detail::check_jobs(&search,1,&controller,uint64_t{1}<<30,admission,err) && !memcmp(bytes,&search,sizeof(search)) && !memcmp(records,candidates,sizeof(candidates)) && live(working,expected));
}
void batch(storage_backend pool,genome_mode mode,uint32_t workers,bool mixed) {
  memory_budget source_memory{32*rt::mib},controller{16*rt::mib}; graph source{}; error err{}; REQUIRE(rt::fixture(source,options(source_memory,pool,mode),err));
  memory_budget work[4]{memory_budget{32*rt::mib},memory_budget{32*rt::mib},memory_budget{32*rt::mib},memory_budget{32*rt::mib}};
  memory_budget score[4]{memory_budget{16*rt::mib},memory_budget{16*rt::mib},memory_budget{16*rt::mib},memory_budget{16*rt::mib}};
  working_tree trees[4]{}; radius_spr_candidate records[4][8]{}; radius_spr_job jobs[4]{}; constexpr uint64_t ids[]{15,12,14,13};
  for (unsigned i=0;i<4;++i) { REQUIRE(trees[i].initialize(source,options(work[i],pool,mode),err,{9})); jobs[i]=job(trees[i],score[i],records[i],pool,mode,2,mixed && i==1 ? 4 : 8,ids[i]); jobs[i].candidate_capacity=8; }
  fitch_test::frozen frozen{source}; sampling_batch_options b{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30}; sampling_spr_batch_metrics observed{};
  { sampling_executor executor{}; REQUIRE(executor.initialize(4,b,err)); const uint64_t expected=controller.current()+source_memory.current()+192*rt::mib; uint64_t preflight_charge{}; REQUIRE(radius_spr_detail::check_jobs(jobs,4,&controller,b.aggregate_owned_bytes,preflight_charge,err)); CHECK(preflight_charge==expected);
    CHECK(executor.run_radius_spr(jobs,4,observed,err)==!mixed && observed.succeeded==(mixed ? 3u : 4u) && observed.failed==(mixed ? 1u : 0u) && observed.workers_used==workers && observed.aggregate_reserved_bytes==expected && frozen.unchanged(source));
    for (unsigned i=0;i<4;++i) { rt::model initial{}; REQUIRE(initial.initialize(source)); auto final=initial; rt::expected expected_result{}; REQUIRE(rt::scan(final,2,mixed && i==1 ? 4 : 8,expected_result)); report(jobs[i],expected_result,initial,final); CHECK(!score[i].current()); }
  } CHECK(!controller.current());
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra}; constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared}; constexpr uint32_t workers[]{1,4};
  for (auto pool:pools) for (auto mode:modes) { literal_models(pool,mode); scenario(pool,mode,0,1,4); scenario(pool,mode,0,2,4); scenario(pool,mode,0,2,8,false,true); scenario(pool,mode,1,2,8); scenario(pool,mode,2,2,14); scenario(pool,mode,3,1,12); scenario(pool,mode,0,2,8,true);
    for (unsigned variant=0;variant<7;++variant) failures_and_stop(pool,mode,variant); for (unsigned variant=0;variant<8;++variant) preflight(pool,mode,variant); for (auto count:workers) { batch(pool,mode,count,false); batch(pool,mode,count,true); }
  }
  if (!failures) puts("radius SPR literal traversal/best/cap/rollback/tombstone/budget tests passed"); return failures ? 1 : 0;
}
