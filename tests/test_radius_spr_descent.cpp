#include "radius_spr_descent_fixture.hpp"
#include <ogi_phylo/radius_spr_descent.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace rt=radius_test;
namespace rd=radius_descent_test;
namespace {
int failures{};
void check(bool okay,int line) { if (!okay) { fprintf(stderr,"radius descent assertion at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options options(memory_budget& memory,storage_backend pool,genome_mode mode,const graph* source=nullptr) {
  load_options out{.memory=&memory,.storage=pool,.genomes=mode,.workers=1,.max_nodes=128,.max_edges=512};
  if (source) out.root_boundary={&source->genome_storage,source->nodes[source->root].genome}; return out;
}
radius_spr_descent_job job(working_tree& working,memory_budget& memory,radius_spr_candidate* candidates,radius_spr_report* epochs,storage_backend pool,genome_mode mode,uint64_t count=3,uint64_t cap=20,uint64_t id=12) {
  return {.id=id,.working=&working,.memory=&memory,.options=options(memory,pool,mode),.algorithm={2,8,1000000},.operation={2,cap,count},.candidates=candidates,.candidate_capacity=20,.epochs=epochs,.epoch_capacity=3};
}
bool live(const working_tree& actual,const rt::model& model) {
  if (!actual.usable() || actual.trial_pending() || actual.node_slots()!=model.slots || actual.edge_slots()!=model.edge_slots || actual.live_node_count()!=model.count || actual.live_edge_count()+1!=model.count) return false;
  const auto* source=actual.source(); if (!source) return false;
  for (uint64_t n=0;n<model.slots;++n) { const auto& a=actual.node_at(n); const auto& e=model.nodes[n]; if (a.active!=e.active) return false; if (!a.active) continue;
    if (a.kind!=e.kind || a.child_count!=e.degree || (n!=model.root && a.parent_edge!=e.incoming)) return false;
    auto edge=a.first_child; for (uint64_t c=0;c<e.degree;++c) { if (edge==spr_no_id || actual.edge_at(edge).child!=e.children[c]) return false; edge=actual.edge_at(edge).next; } if (edge!=spr_no_id) return false;
    for (int32_t p=1;p<=3;++p) { int32_t base{}; auto cursor=source->genome_storage.begin(a.genome); genome_entry entry{}; while (source->genome_storage.next(cursor,entry)) if (entry.position==p) base=entry.base; if (base!=e.bases[p-1]) return false; }
  }
  for (uint64_t e=0;e<model.edge_slots;++e) { const auto& a=actual.edge_at(e); if (a.active!=model.edges[e].active) return false; if (!a.active) continue; uint32_t x{},y{}; memcpy(&x,&a.weight,4); memcpy(&y,&model.edges[e].weight,4); if (a.parent!=model.edges[e].parent || a.child!=model.edges[e].child || x!=y) return false; } return true;
}
void epoch(const radius_spr_report& a,const rt::expected& e,const rt::model& before,const rt::model& after) {
  CHECK(a.attempted && a.baseline_scored && a.complete==e.complete && a.incomplete==!e.complete && a.selected==e.committed && a.committed==e.committed && !a.cancelled);
  CHECK(a.baseline_score==e.baseline && a.baseline_ua_score==e.baseline_ua && a.score==(e.committed ? e.best : e.baseline) && a.ua_score==(e.committed ? e.best_ua : e.baseline_ua));
  CHECK(a.best_score==e.best && a.best_ua_score==e.best_ua && a.best_index==e.best_index && a.src==e.src && a.dst==e.dst && a.lca==e.lca);
  CHECK(a.pairs==e.pairs && a.invalid_pairs==e.invalid && a.scored_pairs==e.scored && a.improving==e.improving && a.ties==e.ties && a.worse==e.worse && a.query_count==e.queries);
  CHECK(a.initial_nodes==before.count && a.initial_edges+1==before.count && a.initial_node_slots==before.slots && a.initial_edge_slots==before.edge_slots && a.live_nodes==after.count && a.live_edges+1==after.count && a.node_slots==after.slots && a.edge_slots==after.edge_slots);
}
void trajectory(radius_spr_descent_job& actual,rt::model& model,uint64_t count,uint64_t cap,bool literal=true) {
  const auto initial=model; uint64_t attempted{},completed{},committed{},pairs{},invalid{},scored{},improving{},ties{},worse{},queries{}; bool converged{};
  for (uint64_t i=0;i<count;++i) { if (literal) CHECK(rd::literal_epoch(model,unsigned(i))); const auto before=model; rt::expected e{}; REQUIRE(rt::scan(model,2,cap,e)); epoch(actual.epochs[i],e,before,model); ++attempted;
    pairs+=e.pairs;invalid+=e.invalid;scored+=e.scored;improving+=e.improving;ties+=e.ties;worse+=e.worse;queries+=e.queries;completed+=e.complete;committed+=e.committed;
    if (!e.complete) break; if (!e.committed) { converged=true;break; }
  }
  const auto& r=actual.report; const auto& last=actual.epochs[attempted-1];
  CHECK(r.attempted && r.score_known && !r.cancelled && r.converged==converged && r.epoch_limit_reached==(!converged && completed==count));
  CHECK(r.attempted_epochs==attempted && r.completed_epochs==completed && r.committed_epochs==committed && r.initial_score==actual.epochs[0].baseline_score && r.initial_ua_score==actual.epochs[0].baseline_ua_score && r.score==last.score && r.ua_score==last.ua_score);
  CHECK(r.pairs==pairs && r.invalid_pairs==invalid && r.scored_pairs==scored && r.improving==improving && r.ties==ties && r.worse==worse && r.query_count==queries);
  CHECK(r.initial_nodes==initial.count && r.initial_edges+1==initial.count && r.initial_node_slots==initial.slots && r.initial_edge_slots==initial.edge_slots && r.live_nodes==model.count && r.live_edges+1==model.count && r.node_slots==model.slots && r.edge_slots==model.edge_slots && live(*actual.working,model));
  CHECK(r.last.attempted==last.attempted && r.last.baseline_scored==last.baseline_scored && r.last.complete==last.complete && r.last.incomplete==last.incomplete && r.last.committed==last.committed && r.last.score==last.score && r.last.ua_score==last.ua_score && r.last.src==last.src && r.last.dst==last.dst && r.last.pairs==last.pairs && r.last.query_count==last.query_count && r.last.node_slots==last.node_slots && r.last.edge_slots==last.edge_slots && r.last.total_ns==last.total_ns && actual.status==(completed==attempted ? sampling_job_status::succeeded : sampling_job_status::failed));
  if (literal) { rt::pair expected[rt::pair_capacity]{};size_t available{}; rt::model baseline_model=initial;
    for (uint64_t i=1;i<attempted;++i) { rt::expected ignored{}; REQUIRE(rt::scan(baseline_model,2,cap,ignored)); }
    REQUIRE(baseline_model.enumerate(2,expected,available)); auto nodes=baseline_model.slots,edges=baseline_model.edge_slots;
    for (uint64_t i=0;i<last.pairs;++i) { const auto& a=actual.candidates[i];const auto& e=expected[i]; if (e.valid) { ++nodes;edges+=4; }
      CHECK(a.attempted && a.src==e.src && a.dst==e.dst && a.lca==e.lca && a.valid==e.valid && a.scored==e.valid && a.node_slots==nodes && a.edge_slots==edges);
      if (e.valid) CHECK(a.score==e.score && a.ua_score==e.ua && a.problem==errc::none); else CHECK(a.problem==errc::invalid_graph);
    }
  }
}
void science(storage_backend pool,genome_mode mode,uint64_t epochs,uint64_t cap,bool fresh=false) {
  memory_budget output_memory{32*rt::mib},scratch{32*rt::mib};graph output{};error err{};
  { memory_budget source_memory{32*rt::mib},working_memory{32*rt::mib},score_memory{16*rt::mib};graph source{};REQUIRE(rd::fixture(source,options(source_memory,pool,mode),err));rt::model model{};REQUIRE(model.initialize(source));
    working_tree working{};REQUIRE(working.initialize(source,options(working_memory,pool,mode,&source),err,{64}));const spr_node* nodes[10]{};const spr_edge* edges[9]{};for (unsigned n=0;n<10;++n) nodes[n]=&working.node_at(n);for (unsigned e=0;e<9;++e) edges[e]=&working.edge_at(e);
    fitch_test::frozen frozen{source};radius_spr_candidate candidates[20]{};radius_spr_report reports[3]{};auto search=job(working,score_memory,candidates,reports,pool,mode,epochs,cap);
    CHECK(run_radius_spr_descent(search)==(cap==20));trajectory(search,model,epochs,cap);CHECK(frozen.unchanged(source) && !score_memory.current());
    for (unsigned n=0;n<10;++n) CHECK(nodes[n]==&working.node_at(n));for (unsigned e=0;e<9;++e) CHECK(edges[e]==&working.edge_at(e));
    if (epochs==3 && cap==20) CHECK(search.report.converged && search.report.score==2 && !search.report.ua_score && search.report.query_count==39 && search.report.committed_epochs==2 && working.node_slots()==48 && working.edge_slots()==161 && working.metrics.trial_started==38 && working.metrics.trial_rolled_back==36 && working.metrics.trial_committed==2);
    if (fresh) { working.metrics={};auto next=job(working,score_memory,candidates,reports,pool,mode,1);REQUIRE(run_radius_spr_descent(next));trajectory(next,model,1,20,false);CHECK(next.report.converged && next.report.initial_score==2 && next.report.query_count==13 && working.node_slots()==60 && working.edge_slots()==209 && !working.metrics.trial_committed && working.metrics.trial_rolled_back==12); }
    graph compact{};working_fitch_job publish{.id=12,.input=&working,.memory=&output_memory,.options=options(output_memory,pool,mode),.algorithm={2,8,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&compact,.output=&output};
    REQUIRE(run_working_fitch(publish));CHECK(publish.compact.mutations==5 && rt::exact_output(source,model,output) && frozen.unchanged(source));if (epochs==3 && cap==20) CHECK(output.mutations.size()==2 && publish.score==2 && !publish.ua_score);
  }
  CHECK(output.finalized && validate_semantics(output,options(scratch,pool,mode,&output),err));
}
void minimum_lifetime(storage_backend pool,genome_mode mode) {
  memory_budget output_memory{32*rt::mib},scratch{32*rt::mib};graph output{};error err{};
  { memory_budget source_memory{32*rt::mib},working_memory{32*rt::mib},sample_memory{32*rt::mib},score_memory{16*rt::mib};graph source{},sample{};REQUIRE(rd::fixture(source,options(source_memory,pool,mode),err,true));fitch_test::frozen frozen{source};working_tree working{};
    { memory_budget plan_memory{8*rt::mib},view_memory{16*rt::mib};minimum_mutation_plan plan{};minimum_mutation_report prepared{};tree_sampler sampler{};sampled_tree_view view{};sampling_metrics m{};
      REQUIRE(plan.initialize(source,options(plan_memory,pool,mode,&source),prepared,err) && sampler.initialize(plan,err));CHECK(prepared.minimum_mutations==5 && source.nodes.size()==11 && source.edges.size()==12 && source.mutations.size()==11);
      REQUIRE(sampler.sample_view(1979,12,view,options(view_memory,pool,mode),m,err));CHECK(view.node_count()==10 && view.edge_count()==9 && m.selected_mutations==5 && !m.rng_draws);
      for (uint64_t n=0;n<10;++n) CHECK(view.source_node_id(n)==n);for (uint64_t e=0;e<9;++e) CHECK(view.source_edge_id(e)==e);
      REQUIRE(working.initialize(view,options(working_memory,pool,mode),err,{64}) && sampler.materialize_view(view,sample,options(sample_memory,pool,mode),m,err));
    }
    // The trajectory retains neither preparation nor view. Its own source DAG
    // stays alive until the last compact/final-Fitch borrower is finished.
    rt::model model{};REQUIRE(model.initialize(sample));radius_spr_candidate candidates[20]{};radius_spr_report reports[3]{};auto search=job(working,score_memory,candidates,reports,pool,mode);REQUIRE(run_radius_spr_descent(search));trajectory(search,model,3,20);graph compact{};
    working_fitch_job publish{.id=12,.input=&working,.memory=&output_memory,.options=options(output_memory,pool,mode),.algorithm={2,8,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&compact,.output=&output};
    REQUIRE(run_working_fitch(publish));CHECK(publish.compact.mutations==5 && publish.score==2 && !publish.ua_score && rt::exact_output(sample,model,output) && frozen.unchanged(source));
  } CHECK(validate_semantics(output,options(scratch,pool,mode,&output),err) && output.mutations.size()==2);
}
void failures_and_zero(storage_backend pool,genome_mode mode,unsigned variant) {
  memory_budget source_memory{32*rt::mib},working_memory{32*rt::mib},score_memory{variant==0 ? 1 : 16*rt::mib};graph source{};error err{};
  if (variant==2 || variant==4) REQUIRE(rt::fixture(source,options(source_memory,pool,mode),err,variant==2 ? 3 : 1));else REQUIRE(rd::fixture(source,options(source_memory,pool,mode),err));
  working_tree working{};REQUIRE(working.initialize(source,options(working_memory,pool,mode),err,{64}));rt::model model{};REQUIRE(model.initialize(source));fitch_test::frozen frozen{source};radius_spr_candidate candidates[20]{};radius_spr_report reports[3]{};candidates[0].src=99;auto search=job(working,score_memory,candidates,reports,pool,mode);
  if (variant==1) search.algorithm.max_node_site_work=19;if (variant==2) { search.operation={1,12,3};search.options.max_nodes=7; } if (variant==4) search.operation={2,8,3};
  ogi::stop_source stop{};if (variant==3) REQUIRE(stop.request_stop());const bool okay=run_radius_spr_descent(search,stop.get_token());const auto& r=search.report;
  CHECK(frozen.unchanged(source) && !score_memory.current() && !working.trial_pending() && working.usable());
  if (variant==4) { CHECK(okay && r.score_known && !r.initial_score && !r.score && r.converged && r.attempted_epochs==1 && r.completed_epochs==1 && !r.committed_epochs && reports[0].baseline_scored);trajectory(search,model,1,8,false); }
  else { CHECK(!okay && r.attempted);
    if (variant==3) CHECK(r.cancelled && search.status==sampling_job_status::cancelled && !r.score_known && !r.query_count && r.attempted_epochs==1 && !r.completed_epochs && !reports[0].baseline_scored && !candidates[0].attempted && candidates[0].src==0);
    else CHECK(search.status==sampling_job_status::failed && search.problem.code==errc::resource_limit);
    if (variant<2) CHECK(!r.score_known && r.query_count==1 && !r.initial_score && !r.score && r.attempted_epochs==1 && !r.completed_epochs && !r.committed_epochs && !reports[0].baseline_scored);
    if (variant==2) { const auto before=model;rt::expected first{};REQUIRE(rt::scan(model,1,12,first));epoch(reports[0],first,before,model);CHECK(first.committed && first.best==1 && model.count==7);model.slots+=1;model.edge_slots+=3;
      CHECK(r.score_known && r.initial_score==2 && r.score==1 && !r.ua_score && r.attempted_epochs==2 && r.completed_epochs==1 && r.committed_epochs==1 && !r.converged && !r.epoch_limit_reached && r.query_count==14 && reports[1].baseline_scored && reports[1].baseline_score==1 && !reports[1].committed && reports[1].pairs==1 && reports[1].query_count==1 && candidates[0].valid && !candidates[0].scored && candidates[0].problem==errc::resource_limit && working.metrics.trial_committed==1 && working.metrics.trial_rolled_back==13);
    }
    CHECK(live(working,model));
  }
}
void rejected(storage_backend pool,genome_mode mode,unsigned variant) {
  memory_budget source_memory{32*rt::mib},working_memory{32*rt::mib},score_memory{16*rt::mib},controller{16*rt::mib};graph source{};error err{};REQUIRE(rd::fixture(source,options(source_memory,pool,mode),err));working_tree working{};REQUIRE(working.initialize(source,options(working_memory,pool,mode),err,{64}));rt::model model{};REQUIRE(model.initialize(source));
  radius_spr_candidate candidates[20]{};radius_spr_report epochs[3]{};candidates[0].src=97;epochs[0].src=93;auto search=job(working,score_memory,candidates,epochs,pool,mode);
  if (variant==0) search.operation.max_epochs=0;if (variant==1) search.operation.pair_cap=0;if (variant==2) search.operation.radius=0;if (variant==3) search.epoch_capacity=2;if (variant==4) search.candidate_capacity=19;
  if (variant==5) search.epochs=reinterpret_cast<radius_spr_report*>(&search);if (variant==6) search.epochs=reinterpret_cast<radius_spr_report*>(candidates);if (variant==7) search.epoch_capacity=__SIZE_MAX__;if (variant==8) search.operation.max_epochs=rt::none;if (variant==9) search.operation.pair_cap=rt::none;
  if (variant==10) search.options.memory=&working_memory;if (variant==11) search.memory=search.options.memory=&source_memory;
  uint8_t before[sizeof(search)]{},cb[sizeof(candidates)]{},eb[sizeof(epochs)]{};memcpy(before,&search,sizeof(search));memcpy(cb,candidates,sizeof(candidates));memcpy(eb,epochs,sizeof(epochs));uint64_t admission{};
  CHECK(!radius_spr_descent_detail::check_jobs(&search,1,&controller,uint64_t{1}<<30,admission,err) && !memcmp(before,&search,sizeof(search)) && !memcmp(cb,candidates,sizeof(candidates)) && !memcmp(eb,epochs,sizeof(epochs)) && live(working,model));
}
void sibling_aliases(unsigned variant) {
  constexpr auto pool=storage_backend::chain;constexpr auto mode=genome_mode::shared;
  memory_budget source_memory{32*rt::mib},controller{16*rt::mib},work[2]{memory_budget{32*rt::mib},memory_budget{32*rt::mib}},score[2]{memory_budget{16*rt::mib},memory_budget{16*rt::mib}};
  graph source{};error err{};REQUIRE(rd::fixture(source,options(source_memory,pool,mode),err));working_tree trees[2]{};radius_spr_candidate candidates[2][20]{};radius_spr_report epochs[2][3]{};radius_spr_descent_job jobs[2]{};rt::model model{};REQUIRE(model.initialize(source));
  for (unsigned i=0;i<2;++i) { REQUIRE(trees[i].initialize(source,options(work[i],pool,mode),err,{64}));jobs[i]=job(trees[i],score[i],candidates[i],epochs[i],pool,mode,3,20,12+i);candidates[i][0].src=91+i;epochs[i][0].src=81+i; }
  if (variant==0) jobs[1].working=reinterpret_cast<working_tree*>(&jobs[0]);if (variant==1) jobs[1].epochs=reinterpret_cast<radius_spr_report*>(candidates[0]);if (variant==2) jobs[1].candidates=reinterpret_cast<radius_spr_candidate*>(epochs[0]);if (variant==3) jobs[1].memory=jobs[1].options.memory=&controller;if (variant==4) jobs[1].id=jobs[0].id;if (variant==5) jobs[1].epochs=epochs[0];
  uint8_t before[sizeof(jobs)]{},cb[sizeof(candidates)]{},eb[sizeof(epochs)]{};memcpy(before,jobs,sizeof(jobs));memcpy(cb,candidates,sizeof(candidates));memcpy(eb,epochs,sizeof(epochs));uint64_t admission{};fitch_test::frozen frozen{source};
  CHECK(!radius_spr_descent_detail::check_jobs(jobs,2,&controller,uint64_t{1}<<30,admission,err) && !memcmp(before,jobs,sizeof(jobs)) && !memcmp(cb,candidates,sizeof(candidates)) && !memcmp(eb,epochs,sizeof(epochs)) && frozen.unchanged(source) && live(trees[0],model) && live(trees[1],model));
}
void batch(storage_backend pool,genome_mode mode,uint32_t workers,bool mixed) {
  memory_budget source_memory{32*rt::mib},controller{16*rt::mib};graph source{};error err{};REQUIRE(rd::fixture(source,options(source_memory,pool,mode),err));
  memory_budget work[4]{memory_budget{32*rt::mib},memory_budget{32*rt::mib},memory_budget{32*rt::mib},memory_budget{32*rt::mib}},score[4]{memory_budget{16*rt::mib},memory_budget{16*rt::mib},memory_budget{16*rt::mib},memory_budget{16*rt::mib}};
  working_tree trees[4]{};radius_spr_candidate records[4][20]{};radius_spr_report epochs[4][3]{};radius_spr_descent_job jobs[4]{};constexpr uint64_t ids[]{15,12,14,13};
  for (unsigned i=0;i<4;++i) { REQUIRE(trees[i].initialize(source,options(work[i],pool,mode),err,{64}));jobs[i]=job(trees[i],score[i],records[i],epochs[i],pool,mode,3,mixed && i==1 ? 19 : 20,ids[i]); }
  fitch_test::frozen frozen{source};sampling_batch_options b{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30};sampling_spr_batch_metrics observed{};
  { sampling_executor executor{};REQUIRE(executor.initialize(4,b,err));const auto expected=controller.current()+source_memory.current()+192*rt::mib;uint64_t admitted{};REQUIRE(radius_spr_descent_detail::check_jobs(jobs,4,&controller,b.aggregate_owned_bytes,admitted,err));CHECK(admitted==expected);
    CHECK(executor.run_radius_spr_descent(jobs,4,observed,err)==!mixed && observed.succeeded==(mixed ? 3u : 4u) && observed.failed==(mixed ? 1u : 0u) && observed.workers_used==workers && observed.aggregate_reserved_bytes==expected && frozen.unchanged(source));
    for (unsigned i=0;i<4;++i) { rt::model model{};REQUIRE(model.initialize(source));trajectory(jobs[i],model,3,mixed && i==1 ? 19 : 20);CHECK(!score[i].current()); }
  } CHECK(!controller.current());
}
} // namespace
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};constexpr uint32_t workers[]{1,4};
  for (auto pool:pools) for (auto mode:modes) { science(pool,mode,1,20);science(pool,mode,2,20);science(pool,mode,3,20,true);science(pool,mode,3,19);minimum_lifetime(pool,mode);for (unsigned v=0;v<5;++v) failures_and_zero(pool,mode,v);for (auto count:workers) { batch(pool,mode,count,false);batch(pool,mode,count,true); } }
  for (unsigned v=0;v<12;++v) rejected(storage_backend::chain,genome_mode::shared,v);
  for (unsigned v=0;v<6;++v) sibling_aliases(v);
  if (!failures) puts("radius descent independent epochs/known-score/current-ID/lifetime/budget tests passed");return failures ? 1 : 0;
}
