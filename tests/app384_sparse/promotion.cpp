#include "promotion_fixture.hpp"

using namespace promotion_original;
namespace {
int failures=0;
void check(bool ok,int line) { if(!ok) { printf("Original promotion assertion failed at %d\n",line); ++failures; } }
#define CHECK(value) check(bool(value),__LINE__)

void continuation_diagnostic(const char* phase,const radius_spr_walk_continuation& value) {
  printf("Original continuation %s enabled=%u initialized=%u score_known=%u owner=%p source=%p "
         "id=%llu move_seed=%llu worsening_budget=%llu rng=%llu spent=%llu score=%llu ua=%llu "
         "selection=%u main_history=%u source_policy=%u T0=%.17g rate=%.17g T=%.17g cooling_step=%llu\n",
    phase,unsigned(value.enabled),unsigned(value.initialized),unsigned(value.score_known),
    static_cast<const void*>(value.owner),static_cast<const void*>(value.source),
    static_cast<unsigned long long>(value.id),static_cast<unsigned long long>(value.move_seed),
    static_cast<unsigned long long>(value.worsening_budget),static_cast<unsigned long long>(value.rng_state),
    static_cast<unsigned long long>(value.worsening_spent),static_cast<unsigned long long>(value.score),
    static_cast<unsigned long long>(value.ua_score),unsigned(value.selection),unsigned(value.main_history),
    unsigned(value.source_policy),value.initial_temperature,value.cooling_rate,value.temperature,
    static_cast<unsigned long long>(value.cooling_step));
}

void error_diagnostic(const error& outer,const radius_spr_walk_job& walk,
                      const radius_spr_ranked_packet_job& packet,const radius_spr_parallel_lane& lane) {
  printf("Original returned diagnostics outer=%u/%llu '%s' walk_status=%u walk_problem=%u/%llu '%s' "
         "packet_status=%u packet_problem=%u/%llu '%s' lane_status=%u lane_problem=%u/%llu '%s' "
         "lane_initialized=%u private_work_usable=%u\n",
    unsigned(outer.code),static_cast<unsigned long long>(outer.offset),outer.message,unsigned(walk.status),
    unsigned(walk.problem.code),static_cast<unsigned long long>(walk.problem.offset),walk.problem.message,
    unsigned(packet.scan.status),unsigned(packet.scan.problem.code),
    static_cast<unsigned long long>(packet.scan.problem.offset),packet.scan.problem.message,
    unsigned(lane.status),unsigned(lane.problem.code),static_cast<unsigned long long>(lane.problem.offset),
    lane.problem.message,unsigned(lane.initialized),unsigned(lane.working && lane.working->usable()));
  printf("Original caller bindings work=%p source=%p scratch=%p options_memory=%p logical_work=%p "
         "logical_score=%llu logical_ua=%llu\n",
    static_cast<const void*>(walk.working),static_cast<const void*>(packet.scan.source),
    static_cast<const void*>(walk.memory),static_cast<const void*>(walk.options.memory),
    static_cast<const void*>(packet.scan.logical_work),static_cast<unsigned long long>(packet.scan.logical_score),
    static_cast<unsigned long long>(packet.scan.logical_ua_score));
}

struct result {
  literal_tree endpoint{};
  radius_spr_walk_step accepted[steps]{};
  uint64_t count{},score{},ua{},rng{},draws{},cache_builds{},cache_reuses{},cache_promotions{};
  uint64_t sparse_rows_replaced{},sparse_records_written{},sparse_capture_cells{},sparse_records{};
};

bool check_last_packet(const radius_spr_ranked_packet_job& packet,const radius_spr_candidate* journal,
                       const literal_tree& baseline) {
  const auto count=packet.packets.last_end-packet.packets.last_begin;
  if(count>packet_size) return false;
  for(uint64_t i=0;i<count;++i) {
    const auto& candidate=journal[i];
    if(!candidate.attempted) continue; // Only actual joined scoring observations.
    const bool valid=baseline.valid(candidate.src,candidate.dst);
    if(candidate.valid!=valid || candidate.scored!=valid) return false;
    if(valid) {
      auto changed=baseline; uint8_t assigned[bound][sites]{}; uint64_t total=0,ua=0;
      if(!changed.apply(candidate.src,candidate.dst) || !changed.score(total,ua,assigned) ||
         total!=candidate.score || ua!=candidate.ua_score) return false;
    }
  }
  return true;
}

bool run(bool polytomy,bool fixed,bool uniform,storage_backend pool,genome_mode mode,
         fitch_trial_scoring scoring,radius_spr_walk_cache_policy policy,bool segmented,result& out) {
  out={}; memory_budget source_memory{32*mib},work_memory{32*mib},walk_memory{16*mib};
  memory_budget controller{32*mib},lane_work_memory{32*mib},lane_score_memory{32*mib};
  memory_budget snapshot_memory{32*mib},output_memory{32*mib}; graph assigned_output{}; error err{};
  literal_tree initial{}; initial.initialize(polytomy,fixed,uniform); auto expected=initial;
  {
    graph source{}; load_options source_load{.memory=&source_memory,.storage=pool,.genomes=mode};
    CHECK(make_source(source,source_load,initial,err)); if(!source.finalized) return false;
    CHECK(exact_source_genomes(initial,source));
    const auto pin=source_digest(source,err);
    auto work_options=source_options(source,work_memory,pool,mode);
    working_tree main{}; CHECK(main.initialize(source,work_options,err,{.additional_node_slots=steps+1}));
    if(!main.usable()) return false;
    const auto source_live=source_memory.current(),source_allocations=source_memory.allocation_count();
    const auto source_copies=source_memory.tracked_copy_bytes();
    app384_exact::image immutable{source};
    CHECK(immutable.valid() && immutable.same(source) && exact_source_genomes(initial,source));
    working_tree lane_work{};
    radius_spr_parallel_lane lane{.working=&lane_work,.working_memory=&lane_work_memory,.memory=&lane_score_memory};
    radius_spr_candidate candidates[packet_size]{}; radius_spr_rank rank[1]{};
    radius_spr_walk_step reports[steps]{};
    fitch_options algorithm{.tile_sites=3,.support_cache_rows=2,.trial_scoring=scoring};
    radius_spr_walk_job walk{};
    walk.id=53; walk.working=&main; walk.memory=&walk_memory;
    walk.options={.memory=walk.memory,.storage=pool,.genomes=mode}; walk.algorithm=algorithm;
    walk.operation={.radius=3,.pair_cap=256,.max_steps=segmented ? 1u : steps,.move_seed=12039,
                    .accept_threshold=100,.worsening_budget=1000};
    walk.candidates=candidates; walk.candidate_capacity=packet_size;
    walk.steps=reports; walk.step_capacity=steps;
    walk.scoring=working_fitch_scoring::affected_ancestors;
    walk.main_history=radius_spr_walk_main_history::commits_only;
    walk.continuation.enabled=segmented;
    radius_spr_ranked_packet_job packet{};
    packet.scan.id=53; packet.scan.source=&source; packet.scan.logical_work=&main;
    packet.scan.options={.storage=pool,.genomes=mode};
    packet.scan.options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    packet.scan.algorithm=algorithm;
    packet.scan.operation={.radius=3,.pair_cap=256,.scoring=working_fitch_scoring::affected_ancestors};
    packet.scan.lanes=&lane; packet.scan.lane_count=1;
    packet.scan.candidates=candidates; packet.scan.candidate_capacity=packet_size;
    packet.scan.ranks=rank; packet.scan.rank_capacity=1; packet.scan.max_moves=1;
    packet.scan.trial_history=spr_trial_history::reuse_scratch;
    sampling_executor executor{};
    sampling_batch_options options{.memory=&controller,.workers=1,.aggregate_owned_bytes=512*mib};
    CHECK(executor.initialize(1,options,err));
    const unsigned calls=segmented ? steps : 1;
    for(unsigned call=0;call<calls;++call) {
      uint8_t ignored[bound][sites]{}; uint64_t entry_total=0,entry_ua=0;
      CHECK(expected.score(entry_total,entry_ua,ignored));
      packet.scan.logical_score=entry_total; packet.scan.logical_ua_score=entry_ua;
      walk.status=sampling_job_status::pending; packet.scan.status=sampling_job_status::pending; lane.status=sampling_job_status::pending;
      radius_spr_walk_retained_packet_metrics metrics{};
      const auto before_continuation=walk.continuation;
      const auto success=executor.run_radius_spr_walk_retained_uniform_packets(walk,packet,policy,metrics,err);
      if(!success) printf("Original retained walk error %u at %llu: %s\n",unsigned(err.code),
        static_cast<unsigned long long>(err.offset),err.message);
      if(!success) {
        const auto after_continuation=walk.continuation;
        printf("Original failed run polytomy=%u fixed=%u uniform=%u pool=%u genomes=%u trial_scoring=%u "
               "cache_policy=%u segmented=%u call_ordinal=%u accepted_before=%llu\n",
          unsigned(polytomy),unsigned(fixed),unsigned(uniform),unsigned(pool),unsigned(mode),unsigned(scoring),
          unsigned(policy),unsigned(segmented),call,static_cast<unsigned long long>(out.count));
        error_diagnostic(err,walk,packet,lane);
        continuation_diagnostic("before",before_continuation);
        continuation_diagnostic("after",after_continuation);
      }
      CHECK(success); if(!success) return false;
      CHECK(walk.status==sampling_job_status::succeeded && walk.report.score_known);
      CHECK(walk.report.accepted_steps==(segmented ? 1u : steps));
      CHECK(walk.report.completed_steps==walk.report.accepted_steps && !walk.report.cancelled);
      CHECK(walk.report.initial_score==entry_total && walk.report.initial_ua_score==entry_ua);
      literal_tree last_baseline=expected;
      for(uint64_t step=0;step<walk.report.accepted_steps;++step) {
        const auto& report=reports[step];
        CHECK(out.count<steps); if(out.count>=steps) return false;
        CHECK(report.completed && report.selected && report.committed && !report.cancelled && report.scan.complete);
        last_baseline=expected;
        uint64_t before=0,before_ua=0; CHECK(expected.score(before,before_ua,ignored));
        CHECK(report.scan.baseline_score==before && report.scan.baseline_ua_score==before_ua);
        CHECK(expected.apply(report.src,report.dst,report.move.new_parent));
        uint64_t total=0,ua=0; CHECK(expected.score(total,ua,ignored));
        CHECK(report.chosen_score==total && report.chosen_ua_score==ua);
        out.accepted[out.count++]=report;
      }
      CHECK(check_last_packet(packet,candidates,last_baseline));
      uint64_t total=0,ua=0; CHECK(expected.score(total,ua,ignored));
      CHECK(expected.matches(main) && total==walk.report.score && ua==walk.report.ua_score);
      CHECK(!lane_score_memory.current() && !lane_score_memory.scratch_current());
      CHECK(source_digest(source,err)==pin && source_memory.current()==source_live &&
        source_memory.allocation_count()==source_allocations && source_memory.tracked_copy_bytes()==source_copies);
      CHECK(immutable.valid() && immutable.same(source) && exact_source_genomes(initial,source));
      out.cache_builds+=metrics.cache_builds; out.cache_reuses+=metrics.cache_reuses;
      out.cache_promotions+=metrics.cache_promotions;
      out.sparse_rows_replaced+=metrics.cache_maintenance.sparse_rows_replaced;
      out.sparse_records_written+=metrics.cache_maintenance.sparse_records_written;
      out.sparse_capture_cells+=metrics.cache_preparation.sparse_capture_cells;
      if(metrics.cache_preparation.sparse_records>out.sparse_records) out.sparse_records=metrics.cache_preparation.sparse_records;
      out.rng=walk.report.final_rng_state; out.draws+=walk.report.rng_draws;
      out.score=total; out.ua=ua;
    }
    out.endpoint=expected;
    CHECK(out.count==steps);
    if(!segmented && policy==radius_spr_walk_cache_policy::incremental) {
      CHECK(out.cache_builds==1 && out.cache_promotions>=steps-1 && out.cache_reuses>0);
      if(scoring==fitch_trial_scoring::sparse && !uniform) CHECK(out.sparse_rows_replaced>0 && out.sparse_capture_cells>0);
    }
    if(scoring==fitch_trial_scoring::sparse && !uniform) CHECK(out.sparse_records>0);
    // Final publication is always a fresh, fully verified ordinary TREE.
    graph snapshot{}; auto snapshot_options=source_options(source,snapshot_memory,pool,mode);
    CHECK(main.snapshot(snapshot,snapshot_options,err) && main.verify_snapshot(snapshot,err));
    snapshot_options.root_boundary={&snapshot.genome_storage,snapshot.nodes[snapshot.root].genome};
    tree_fitch fitch{}; fitch_metrics metrics{};
    load_options output_options{.memory=&output_memory,.storage=pool,.genomes=mode};
    CHECK(fitch.initialize(snapshot,snapshot_options,err) &&
      fitch.reassign(assigned_output,output_options,algorithm,metrics,err) &&
      fitch.verify(assigned_output,output_options,algorithm,err));
    CHECK(metrics.score==out.score && metrics.ua_score==out.ua && exact_assigned_output(expected,assigned_output,err));
    CHECK(immutable.valid() && immutable.same(source) && exact_source_genomes(initial,source));
    executor.stop();
  }
  CHECK(!source_memory.current() && !work_memory.current() && !walk_memory.current() &&
    !lane_work_memory.current() && !lane_score_memory.current() && !controller.current() && !snapshot_memory.current());
  // The source graph, seed provider, working owners, executor and all scoring
  // providers are now gone. Only independently owned verified output remains.
  CHECK(exact_assigned_output(expected,assigned_output,err));
  auto retired_options=source_options(assigned_output,output_memory,pool,mode);
  CHECK(validate_semantics(assigned_output,retired_options,err));
  return true;
}

bool same(const result& a,const result& b) {
  if(a.count!=b.count || a.score!=b.score || a.ua!=b.ua || a.rng!=b.rng || a.draws!=b.draws ||
     a.endpoint.slots!=b.endpoint.slots || a.endpoint.live!=b.endpoint.live) return false;
  for(uint64_t i=0;i<a.count;++i) {
    const auto& x=a.accepted[i]; const auto& y=b.accepted[i];
    if(x.src!=y.src || x.dst!=y.dst || x.chosen_index!=y.chosen_index || x.chosen_ordinal!=y.chosen_ordinal ||
       x.chosen_score!=y.chosen_score || x.chosen_ua_score!=y.chosen_ua_score || x.eligible!=y.eligible ||
       x.rng_draws!=y.rng_draws || x.final_rng_state!=y.final_rng_state) return false;
  }
  for(unsigned i=0;i<a.endpoint.slots;++i) {
    const auto& x=a.endpoint.nodes[i]; const auto& y=b.endpoint.nodes[i];
    if(x.active!=y.active || x.leaf!=y.leaf || x.degree!=y.degree || (x.active && x.parent!=y.parent)) return false;
  }
  return true;
}

void crossing(bool polytomy,bool fixed,bool uniform,storage_backend pool,genome_mode mode) {
  result incremental{},rebuild{},fresh{},dense{};
  CHECK(run(polytomy,fixed,uniform,pool,mode,fitch_trial_scoring::sparse,
    radius_spr_walk_cache_policy::incremental,false,incremental));
  CHECK(run(polytomy,fixed,uniform,pool,mode,fitch_trial_scoring::sparse,
    radius_spr_walk_cache_policy::rebuild,false,rebuild));
  CHECK(run(polytomy,fixed,uniform,pool,mode,fitch_trial_scoring::sparse,
    radius_spr_walk_cache_policy::rebuild,true,fresh));
  CHECK(run(polytomy,fixed,uniform,pool,mode,fitch_trial_scoring::dense_control,
    radius_spr_walk_cache_policy::incremental,false,dense));
  CHECK(same(incremental,rebuild) && same(incremental,fresh) && same(incremental,dense));
}

// These are public call-entry refusals. There is no public prepared-index
// handle, so this does not claim to inject a private mid-promotion mismatch.
void refusal(unsigned kind) {
  memory_budget source_memory{32*mib},work_memory{32*mib},score_memory{16*mib},controller{32*mib};
  memory_budget lane_work_memory{32*mib},lane_score_memory{kind==3 ? 0u : 32*mib};
  literal_tree literal{}; literal.initialize(false,true,false); error err{};
  {
    graph source{}; load_options source_load{.memory=&source_memory};
    CHECK(make_source(source,source_load,literal,err)); if(!source.finalized) return;
    CHECK(exact_source_genomes(literal,source));
    working_tree main{},lane_work{}; auto work_load=source_options(source,work_memory,storage_backend::chain,genome_mode::shared);
    CHECK(main.initialize(source,work_load,err,{.additional_node_slots=steps+1})); if(!main.usable()) return;
    radius_spr_parallel_lane lane{.working=&lane_work,.working_memory=&lane_work_memory,.memory=&lane_score_memory};
    radius_spr_candidate candidates[packet_size]{}; radius_spr_rank ranks[1]{}; radius_spr_walk_step reports[steps]{};
    fitch_options algorithm{}; if(kind==1) algorithm.trial_scoring=static_cast<fitch_trial_scoring>(255);
    uint8_t assigned[bound][sites]{}; uint64_t total=0,ua=0; CHECK(literal.score(total,ua,assigned));
    radius_spr_walk_job walk{}; walk.id=71; walk.working=&main; walk.memory=&score_memory;
    walk.options.memory=walk.memory;
    walk.algorithm=algorithm; walk.operation={.radius=3,.pair_cap=256,.max_steps=steps,.move_seed=100,
      .accept_threshold=100,.worsening_budget=1000};
    walk.scoring=working_fitch_scoring::affected_ancestors; walk.main_history=radius_spr_walk_main_history::commits_only;
    walk.candidates=candidates; walk.candidate_capacity=packet_size; walk.steps=reports; walk.step_capacity=steps;
    radius_spr_ranked_packet_job packet{};
    packet.scan.id=71; packet.scan.source=&source; packet.scan.logical_work=&main;
    packet.scan.logical_score=total+uint64_t(kind==2); packet.scan.logical_ua_score=ua;
    packet.scan.algorithm=algorithm;
    packet.scan.options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    packet.scan.operation={.radius=3,.pair_cap=256,.scoring=working_fitch_scoring::affected_ancestors};
    packet.scan.lanes=&lane; packet.scan.lane_count=1; packet.scan.candidates=candidates; packet.scan.candidate_capacity=packet_size;
    packet.scan.ranks=ranks; packet.scan.rank_capacity=1; packet.scan.trial_history=spr_trial_history::reuse_scratch;
    if(kind==0) lane.memory=&lane_work_memory;
    ogi::stop_source stop{}; if(kind==4) CHECK(stop.request_stop());
    sampling_executor executor{};
    sampling_batch_options options{.memory=&controller,.workers=1,.aggregate_owned_bytes=512*mib,.cancellation=stop.get_token()};
    CHECK(executor.initialize(1,options,err));
    const auto pin=source_digest(source,err);
    app384_exact::image immutable{source}; CHECK(immutable.valid() && immutable.same(source));
    radius_spr_walk_retained_packet_metrics metrics{};
    const auto before_continuation=walk.continuation;
    CHECK(!executor.run_radius_spr_walk_retained_uniform_packets(walk,packet,
      radius_spr_walk_cache_policy::incremental,metrics,err));
    CHECK(literal.matches(main) && !main.trial_pending() && !walk.report.accepted_steps && source_digest(source,err)==pin);
    CHECK(immutable.valid() && immutable.same(source) && exact_source_genomes(literal,source));
    if(kind==3 && !(err.code==errc::invalid_graph || walk.problem.code==errc::invalid_graph || packet.scan.problem.code==errc::invalid_graph)) {
      const auto after_continuation=walk.continuation;
      printf("Original zero-budget classification kind=%u polytomy=0 fixed=1 uniform=0 pool=%u genomes=%u "
             "trial_scoring=%u cache_policy=%u segmented=0 call_ordinal=0\n",
        kind,unsigned(storage_backend::chain),unsigned(genome_mode::shared),unsigned(algorithm.trial_scoring),
        unsigned(radius_spr_walk_cache_policy::incremental));
      error_diagnostic(err,walk,packet,lane);
      continuation_diagnostic("before",before_continuation);
      continuation_diagnostic("after",after_continuation);
    }
    if(kind==3) CHECK(err.code==errc::invalid_graph || walk.problem.code==errc::invalid_graph || packet.scan.problem.code==errc::invalid_graph);
    CHECK(!lane_score_memory.current() && !lane_score_memory.scratch_current());
    // A rejected call leaves the endpoint usable by a fresh public query.
    working_fitch_metrics fresh{}; CHECK(score_working_tree(main,score_memory,{},fresh,err));
    CHECK(fresh.score==total && fresh.ua_score==ua);
    CHECK(immutable.valid() && immutable.same(source) && exact_source_genomes(literal,source));
    executor.stop();
  }
  CHECK(!source_memory.current() && !work_memory.current() && !score_memory.current() &&
    !controller.current() && !lane_work_memory.current() && !lane_score_memory.current());
}
} // namespace

int main() {
  // 12 bounded comparisons, each with four policy/control executions and
  // four accepted edits. All-reference cases exercise empty sparse supports.
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
  constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for(auto pool:pools)
    for(auto mode:modes) {
      crossing(false,false,false,pool,mode);
      crossing(true,true,false,pool,mode);
      crossing(false,false,true,pool,mode);
    }
  for(unsigned kind=0;kind<5;++kind) refusal(kind);
  if(!failures) printf("Original public retained SPR promotion/rebuild/fresh/dense/lifetime checks passed\n");
  return failures ? 1 : 0;
}
