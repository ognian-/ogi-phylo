#include "radius_spr_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace rt = radius_test;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { fprintf(stderr, "parallel radius guard at %d\n", line); ++failures; }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false, __LINE__); return; } } while (false)
constexpr uint64_t mib = uint64_t{1} << 20;
load_options options(memory_budget* memory = nullptr) {
  return {.memory=memory, .storage=storage_backend::chain, .genomes=genome_mode::shared,
          .force_hash_collisions=true, .workers=1, .max_nodes=64, .max_edges=256};
}
struct owners {
  memory_budget work[8]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},
                        memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  memory_budget score[8]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},
                         memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}};
  working_tree trees[8]{};
  radius_spr_parallel_lane lanes[8]{};
  radius_spr_candidate candidates[16]{};
  radius_spr_rank ranks[4]{};
  owners() {
    for (unsigned i=0;i<8;++i) lanes[i]={.working=&trees[i],.working_memory=&work[i],.memory=&score[i]};
    candidates[15].src=876; ranks[3].src=987;
  }
  radius_spr_parallel_job job(const graph& source, size_t count=4, uint64_t radius=2, uint64_t cap=8) {
    auto requested=options(); requested.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    return {.id=91,.source=&source,.options=requested,.algorithm={2,8,1000000},
      .operation={radius,cap},.max_moves=2,.lanes=lanes,.lane_count=count,
      .candidates=candidates,.candidate_capacity=16,.ranks=ranks,.rank_capacity=4};
  }
};
// Compare restored active source records, not append-only lane-local history.
bool restored(const working_tree& tree, const graph& source) {
  if (!tree.usable() || tree.trial_pending() || tree.source()!=&source || tree.root()!=source.root ||
      tree.live_node_count()!=source.nodes.size() || tree.live_edge_count()!=source.edges.size() ||
      tree.metrics.trial_committed || tree.metrics.trial_started!=tree.metrics.trial_rolled_back) return false;
  for (uint64_t i=0;i<source.nodes.size();++i) {
    const auto& actual=tree.node_at(i); const auto& expected=source.nodes[i];
    if (!actual.active || actual.source_node!=i || actual.kind!=expected.kind ||
        actual.genome.id!=expected.genome.id || actual.genome.count!=expected.genome.count ||
        actual.child_count!=expected.outgoing_count) return false;
    if (i!=source.root && actual.parent_edge!=source.incoming[expected.incoming_begin]) return false;
    auto edge=actual.first_child;
    for (uint64_t j=0;j<expected.outgoing_count;++j) {
      if (edge!=source.outgoing[expected.outgoing_begin+j]) return false;
      edge=tree.edge_at(edge).next;
    }
    if (edge!=spr_no_id) return false;
  }
  for (uint64_t i=0;i<source.edges.size();++i) {
    const auto& a=tree.edge_at(i); const auto& b=source.edges[i]; uint32_t x{},y{};
    memcpy(&x,&a.weight,4); memcpy(&y,&b.weight,4);
    if (!a.active || a.parent!=b.parent || a.child!=b.child || x!=y) return false;
  }
  for (uint64_t i=source.nodes.size();i<tree.node_slots();++i) if (tree.node_at(i).active) return false;
  for (uint64_t i=source.edges.size();i<tree.edge_slots();++i) if (tree.edge_at(i).active) return false;
  const auto boundary=tree.boundary();
  return boundary.storage==&source.genome_storage && boundary.genome.id==source.nodes[source.root].genome.id &&
         boundary.genome.count==source.nodes[source.root].genome.count;
}
void joined(const owners& o, const graph& source, size_t count) {
  for (size_t i=0;i<count;++i) {
    CHECK(!o.score[i].current() && !o.score[i].scratch_current());
    CHECK(o.lanes[i].status!=sampling_job_status::running);
    if (o.lanes[i].initialized) CHECK(restored(o.trees[i],source));
    CHECK(!o.trees[i].trial_pending() && !o.trees[i].metrics.trial_committed);
  }
}
bool single_leaf(graph& source, memory_budget& memory, error& err) {
  if (!source.initialize({.nodes=2,.edges=1,.strings=2,.samples=1},options(&memory),err)) return false;
  source.strings[0]='A'; source.strings[1]='x'; source.reference_sequence={0,1};
  source.samples[0]={1,1}; source.nodes[1].sample_count=1; source.nodes[1].compat_sample_present=true;
  source.nodes[1].compat_sample={1,1}; source.edges[0]={.parent=0,.child=1};
  return finalize_graph(source,options(&memory),err);
}
void complete_and_reuse(uint32_t workers) {
  memory_budget source_memory{16*mib}, controller{16*mib}; graph source{}; error err{};
  REQUIRE(rt::fixture(source,options(&source_memory),err,0,true));
  fitch_test::frozen frozen{source};
  {
    sampling_executor executor{}; sampling_spr_batch_metrics metrics{};
    REQUIRE(executor.initialize(8,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=512*mib},err));
    constexpr size_t counts[]{1,3,4};
    for (size_t count:counts) {
      owners o{}; auto job=o.job(source,count);
      REQUIRE(executor.run_radius_spr_parallel(job,metrics,err));
      CHECK(job.report.journal_complete && job.report.scan.attempted && job.report.scan.complete && job.report.scan.pairs==8 &&
            job.report.active_lanes==count && job.report.initialized_lanes==count && metrics.submitted==count);
      uint64_t next{},scored{},invalid{},queries{};
      for (size_t i=0;i<count;++i) {
        CHECK(o.lanes[i].begin==next && o.lanes[i].end>next && o.lanes[i].end<=8);
        next=o.lanes[i].end; scored+=o.lanes[i].report.scored_pairs;
        invalid+=o.lanes[i].report.invalid_pairs; queries+=o.lanes[i].report.query_count;
        CHECK(o.lanes[i].status==sampling_job_status::succeeded);
      }
      CHECK(next==8 && scored+invalid==8 && job.report.scan.scored_pairs==scored &&
            job.report.scan.query_count==queries+1 && metrics.succeeded==count && !metrics.failed);
      for (unsigned i=0;i<8;++i) CHECK(o.candidates[i].src==rt::r2_src[i] &&
        o.candidates[i].dst==rt::r2_dst[i] && o.candidates[i].attempted);
      CHECK(o.candidates[15].src==876 && o.ranks[3].src==987 && frozen.unchanged(source)); joined(o,source,count);
      // A completed owner cannot silently become a new scan baseline.
      uint8_t before[sizeof job]{}; memcpy(before,&job,sizeof job);
      err={errc::unsupported,4321,"pre-proof sentinel"};
      uint8_t diagnostic[sizeof err]{}; memcpy(diagnostic,&err,sizeof err);
      CHECK(!executor.run_radius_spr_parallel(job,metrics,err) &&
        !memcmp(diagnostic,&err,sizeof err) && !memcmp(before,&job,sizeof job));
    }
    owners small{}; auto job=small.job(source,8,1,4);
    REQUIRE(executor.run_radius_spr_parallel(job,metrics,err));
    CHECK(job.report.active_lanes==4 && job.report.initialized_lanes==4 && metrics.submitted==4);
    for (unsigned i=4;i<8;++i) CHECK(!small.lanes[i].initialized && !small.work[i].current() &&
      small.lanes[i].status==sampling_job_status::pending && !small.trees[i].memory());
    joined(small,source,8); CHECK(frozen.unchanged(source));
  }
  CHECK(!controller.current() && !controller.scratch_current());
}
void cap_and_failures(uint32_t workers, unsigned variant) {
  memory_budget source_memory{16*mib},controller{16*mib},tiny{1}; graph source{}; error err{};
  REQUIRE(rt::fixture(source,options(&source_memory),err,0,true)); fitch_test::frozen frozen{source};
  ogi::stop_source stop{}; if (variant==4) REQUIRE(stop.request_stop());
  {
    sampling_executor executor{}; sampling_spr_batch_metrics metrics{}; owners o{};
    REQUIRE(executor.initialize(4,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=256*mib,
      .cancellation=stop.get_token()},err));
    auto job=o.job(source); if (!variant) job.operation.pair_cap=7;
    if (variant==1) o.lanes[0].memory=&tiny;
    if (variant==2) o.lanes[1].working_memory=&tiny;
    if (variant==3) o.lanes[1].memory=&tiny;
    CHECK(!executor.run_radius_spr_parallel(job,metrics,err) && job.report.scan.attempted && !job.report.scan.ranked_moves &&
      !job.report.scan.complete && frozen.unchanged(source));
    CHECK(o.ranks[0].candidate_index==spr_no_id && o.ranks[1].candidate_index==spr_no_id && o.ranks[3].src==987);
    if (!variant) {
      CHECK(job.report.scan.incomplete && job.report.scan.pairs==7 && !job.report.journal_complete &&
        job.report.scan.baseline_scored && job.report.scan.query_count==1 && !metrics.submitted &&
        job.report.initialized_lanes==1);
      for (unsigned i=0;i<7;++i) CHECK(!o.candidates[i].attempted && !o.candidates[i].scored);
      for (unsigned i=1;i<4;++i) CHECK(!o.lanes[i].initialized && !o.work[i].current());
    }
    if (variant==1) CHECK(!job.report.scan.baseline_scored && job.report.scan.query_count==1 &&
      !job.report.journal_complete && !metrics.submitted && job.report.initialized_lanes==1);
    if (variant==2) CHECK(job.report.journal_complete && !metrics.submitted &&
      o.lanes[1].problem.code==errc::resource_limit);
    if (variant==3) CHECK(job.report.journal_complete && metrics.submitted==4 && metrics.failed &&
      o.lanes[1].status==sampling_job_status::failed && o.lanes[1].problem.code==errc::resource_limit);
    if (variant==4) CHECK(job.report.scan.cancelled && !job.report.scan.query_count && !metrics.submitted);
    joined(o,source,4);
    if (variant<4) {
      owners fresh{}; auto retry=fresh.job(source);
      REQUIRE(executor.run_radius_spr_parallel(retry,metrics,err));
      CHECK(retry.report.scan.complete && retry.report.journal_complete && metrics.succeeded==4);
      joined(fresh,source,4); CHECK(frozen.unchanged(source));
    }
  }
  CHECK(!controller.current() && !tiny.current());
}
void preflight(unsigned variant) {
  memory_budget source_memory{16*mib},controller{16*mib},huge{__UINT64_MAX__}; graph source{}; error err{};
  genome_store foreign_boundary{};
  REQUIRE(rt::fixture(source,options(&source_memory),err)); fitch_test::frozen frozen{source};
  sampling_executor executor{}; sampling_spr_batch_metrics metrics{}; owners o{};
  REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},err));
  auto job=o.job(source);
  if (variant==0) o.lanes[1].working=o.lanes[0].working;
  if (variant==1) o.lanes[1].working_memory=o.lanes[0].working_memory;
  if (variant==2) o.lanes[1].memory=o.lanes[0].memory;
  if (variant==3) o.lanes[1].memory=o.lanes[0].working_memory;
  if (variant==4) o.lanes[0].memory=&source_memory;
  if (variant==5) o.lanes[0].working_memory=&controller;
  if (variant==6) job.ranks=reinterpret_cast<radius_spr_rank*>(o.candidates);
  if (variant==7) job.candidates=reinterpret_cast<radius_spr_candidate*>(o.lanes);
  if (variant==8) job.lanes=reinterpret_cast<radius_spr_parallel_lane*>(&job);
  if (variant==9) job.candidate_capacity=__SIZE_MAX__;
  if (variant==10) job.rank_capacity=__SIZE_MAX__;
  if (variant==11) job.options.memory=&o.work[0];
  if (variant==12) job.operation.pair_cap=__UINT64_MAX__;
  if (variant==13) job.lane_count=0;
  if (variant==14) job.lane_count=5;
  if (variant==15) job.max_moves=51;
  if (variant==16) o.lanes[0].working_memory=&huge;
  if (variant==17) REQUIRE(o.trees[0].initialize(source,options(&o.work[0]),err));
  if (variant==18) o.lanes[0].working=reinterpret_cast<working_tree*>(&metrics);
  if (variant==20) job.candidate_capacity=__SIZE_MAX__;
  if (variant==21) job.options.root_boundary.storage=&foreign_boundary;
  auto* output=&err;
  if (variant==19) output=&job.problem;
  if (variant==20) output=&o.lanes[0].problem;
  *output={errc::unsupported,4321,"pre-proof sentinel"};
  uint8_t diagnostic[sizeof err]{}; memcpy(diagnostic,output,sizeof err);
  uint8_t lanes[sizeof o.lanes]{},candidates[sizeof o.candidates]{},ranks[sizeof o.ranks]{};
  memcpy(lanes,o.lanes,sizeof lanes); memcpy(candidates,o.candidates,sizeof candidates); memcpy(ranks,o.ranks,sizeof ranks);
  uint8_t before[sizeof job]{}; memcpy(before,&job,sizeof job);
  metrics.workers_requested=77; metrics.submitted=99;
  uint8_t observed[sizeof metrics]{}; memcpy(observed,&metrics,sizeof metrics);
  const auto allocations=controller.allocation_count();
  CHECK(!executor.run_radius_spr_parallel(job,metrics,*output) &&
    !memcmp(before,&job,sizeof job) && !memcmp(lanes,o.lanes,sizeof lanes) &&
    !memcmp(candidates,o.candidates,sizeof candidates) && !memcmp(ranks,o.ranks,sizeof ranks) &&
    !memcmp(observed,&metrics,sizeof metrics) &&
    controller.allocation_count()==allocations && frozen.unchanged(source));
  // Raw spans/roles precede proof that diagnostic storage can be written.
  if (variant<=10 || variant==13 || variant>=18) CHECK(!memcmp(diagnostic,output,sizeof err));
  else CHECK(output->code==(variant==16?errc::overflow:errc::invalid_graph));
}
void empty_and_admission(bool shared_controller, bool short_by_one) {
  memory_budget source_memory{16*mib},controller{16*mib}; graph source{}; error err{};
  REQUIRE(single_leaf(source,source_memory,err)); auto* control=shared_controller?&source_memory:&controller;
  sampling_batch_options batch{.memory=control,.workers=4,.aggregate_owned_bytes=256*mib};
  sampling_executor_plan plan{}; REQUIRE(sampling_executor::requirements(4,batch,plan,err));
  // Include every advertised lane, although zero pairs leave all except lane0 unused.
  const auto source_current=source_memory.current(),control_current=control->current();
  const auto expected=source_current+plan.owned_bytes+4*(8*mib+4*mib);
  batch.aggregate_owned_bytes=expected-uint64_t(short_by_one);
  {
    sampling_executor executor{}; REQUIRE(executor.initialize(4,batch,err));
    CHECK(control->current()==control_current+plan.owned_bytes);
    fitch_test::frozen frozen{source}; owners o{}; auto job=o.job(source); sampling_spr_batch_metrics metrics{};
    uint8_t before[sizeof job]{}; memcpy(before,&job,sizeof job);
    CHECK(executor.run_radius_spr_parallel(job,metrics,err)==!short_by_one && frozen.unchanged(source));
    if (short_by_one) CHECK(err.code==errc::resource_limit && !memcmp(before,&job,sizeof job) && !o.trees[0].memory());
    else CHECK(job.report.journal_complete && job.report.scan.attempted && job.report.scan.complete && !job.report.scan.pairs &&
      job.report.scan.baseline_scored && job.report.scan.query_count==1 && !job.report.scan.ranked_moves &&
      job.report.initialized_lanes==1 && !job.report.active_lanes && !metrics.submitted &&
      job.report.reserved_bytes==expected && metrics.aggregate_reserved_bytes==expected &&
      job.report.source_current_bytes==source_memory.current() &&
      job.report.controller_current_bytes==control->current());
    joined(o,source,4);
  }
  CHECK(!controller.current() && source_memory.current()==source_current);
}
} // namespace
int main() {
  constexpr uint32_t workers[]{1,4};
  for (auto count:workers) { complete_and_reuse(count); for (unsigned i=0;i<5;++i) cap_and_failures(count,i); }
  for (unsigned i=0;i<22;++i) preflight(i);
  empty_and_admission(false,false); empty_and_admission(false,true);
  empty_and_admission(true,false); empty_and_admission(true,true);
  if (!failures) puts("parallel radius global-cap/admission/rollback/join/fresh-owner guards passed");
  return failures?1:0;
}
