#include "collect_all_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace ac = all_collect_test;
namespace ct = collect_test;
namespace rt = radius_test;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { fprintf(stderr, "ALL radius science assertion at %d\n", line); ++failures; }
}
#define CHECK(x) check(bool(x), __LINE__)
#define REQUIRE(x) do { if (!(x)) { check(false, __LINE__); return; } } while (false)
constexpr radius_spr_collect_options old_options{3, 28, 4};
static_assert(old_options.mode == radius_spr_collect_mode::ranked &&
              old_options.acceptance == radius_spr_collect_acceptance::strict_profitable);
load_options options(memory_budget& m, storage_backend pool, genome_mode mode) {
  return {.memory=&m,.storage=pool,.genomes=mode,.workers=1,.max_nodes=128,.max_edges=512};
}
bool restored(const working_tree& tree, const rt::model& m) {
  if (!tree.usable() || tree.trial_pending() || tree.node_slots()!=m.slots ||
      tree.edge_slots()!=m.edge_slots || tree.live_node_count()!=m.count ||
      tree.live_edge_count()+1!=m.count || tree.root()!=m.root) return false;
  for (uint64_t n=0;n<m.slots;++n) {
    const auto& a=tree.node_at(n); const auto& b=m.nodes[n];
    if (a.active!=b.active) return false;
    if (!a.active) continue;
    if (a.kind!=b.kind || a.child_count!=b.degree) return false;
    auto edge=a.first_child;
    for (uint64_t c=0;c<b.degree;++c) {
      if (edge==spr_no_id || tree.edge_at(edge).child!=b.children[c]) return false;
      edge=tree.edge_at(edge).next;
    }
    if (edge!=spr_no_id) return false;
  }
  return true;
}
void science(storage_backend pool, genome_mode mode, bool incomplete=false) {
  memory_budget output_memory{32*ac::mib}, validation{16*ac::mib};
  graph outputs[6]{};
  error err{};
  {
    memory_budget source_memory{32*ac::mib}, work_memory{32*ac::mib}, score{16*ac::mib};
    graph source{};
    REQUIRE(ct::selected_tree(source, options(source_memory,pool,mode),err));
    rt::model model{};
    REQUIRE(model.initialize(source) && ct::literal_scan(model));
    rt::pair pairs[rt::pair_capacity]{}; size_t count{};
    REQUIRE(model.enumerate(3,pairs,count) && count==28);
    working_tree tree{};
    REQUIRE(tree.initialize(source,options(work_memory,pool,mode),err,{56}));
    const spr_node* nodes[10]{}; const spr_edge* edges[9]{};
    for (unsigned n=0;n<10;++n) nodes[n]=&tree.node_at(n);
    for (unsigned e=0;e<9;++e) edges[e]=&tree.edge_at(e);
    fitch_test::frozen frozen{source};
    radius_spr_candidate candidates[28]{};
    radius_spr_rank ranks[28]{};
    const uint64_t cap=incomplete?27:28;
    radius_spr_collect_job job{.id=12,.working=&tree,.memory=&score,
      .options=options(score,pool,mode),.algorithm={2,8,1000000},
      .operation={3,cap,0,radius_spr_collect_acceptance::strict_profitable,
                          radius_spr_collect_mode::all_profitable},
      .candidates=candidates,.candidate_capacity=28,.ranks=ranks,.rank_capacity=28};
    CHECK(run_radius_spr_collect(job)==!incomplete);
    const auto& r=job.report;
    CHECK(r.attempted && r.baseline_scored && r.complete==!incomplete && r.incomplete==incomplete &&
          !r.cancelled && r.baseline_score==4 && !r.baseline_ua_score && r.pairs==cap &&
          r.invalid_pairs==8 && r.scored_pairs==(incomplete?19u:20u) &&
          r.profitable_pairs==(incomplete?5u:6u) && r.ties==14 && !r.worse &&
          r.query_count==(incomplete?20u:21u) && r.ranked_moves==(incomplete?0u:6u));
    uint64_t profitable{};
    for (uint64_t i=0;i<cap;++i) {
      const auto& p=pairs[i]; const auto& a=candidates[i];
      if (p.valid) {
        const auto before=model; model.apply(p.src,p.dst);
        const auto slots=model.slots, edge_slots=model.edge_slots;
        model=before; model.slots=slots; model.edge_slots=edge_slots;
      }
      CHECK(a.attempted && a.src==p.src && a.dst==p.dst && a.lca==p.lca &&
            a.valid==p.valid && a.scored==p.valid && a.node_slots==model.slots &&
            a.edge_slots==model.edge_slots && a.problem==(p.valid?errc::none:errc::invalid_graph));
      if (p.valid) CHECK(a.score==p.score && a.ua_score==p.ua);
      if (p.valid && p.score<4) {
        const auto& literal=ac::order[profitable++];
        CHECK(literal.index==i && literal.src==p.src && literal.dst==p.dst &&
              literal.lca==p.lca && literal.score==p.score && literal.ua==p.ua);
      }
    }
    CHECK(restored(tree,model) && frozen.unchanged(source) && !score.current() &&
          !tree.metrics.trial_committed && tree.metrics.trial_rolled_back==r.scored_pairs &&
          tree.metrics.trial_started==r.scored_pairs);
    for (unsigned n=0;n<10;++n) CHECK(nodes[n]==&tree.node_at(n));
    for (unsigned e=0;e<9;++e) CHECK(edges[e]==&tree.edge_at(e));
    if (incomplete) {
      CHECK(job.status==sampling_job_status::failed && job.problem.code==errc::resource_limit &&
            tree.node_slots()==29 && tree.edge_slots()==85 && !r.ranked_moves);
      return; // No consumable prefix, despite five already encountered improvements.
    }
    CHECK(job.status==sampling_job_status::succeeded && tree.node_slots()==30 && tree.edge_slots()==89);
    for (unsigned k=0;k<6;++k) {
      const auto& rank=ranks[k]; const auto& w=ac::order[k];
      CHECK(rank.candidate_index==w.index && rank.src==w.src && rank.dst==w.dst &&
            rank.lca==w.lca && rank.score==w.score && rank.ua_score==w.ua);
    }
    for (unsigned k=6;k<28;++k) CHECK(ranks[k].candidate_index==spr_no_id);
    // Six caller replays are isolated trials on ONE restored baseline. Fresh
    // Fitch scores differ from the frozen cached compact mutation count5.
    for (unsigned k=0;k<6;++k) {
      const auto before=model; auto tentative=model;
      const auto expected=tentative.apply(ranks[k].src,ranks[k].dst);
      spr_result move{}; spr_trial_token token{};
      REQUIRE(tree.begin_trial(ranks[k].src,ranks[k].dst,move,token,err));
      CHECK(move.new_parent==expected.new_parent && tree.trial_pending());
      {
        graph projection{};
        working_fitch_job assign{.id=12,.input=&tree,.memory=&output_memory,
          .options=options(output_memory,pool,mode),.algorithm={2,8,1000000},
          .mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&outputs[k]};
        REQUIRE(run_working_fitch(assign));
        CHECK(assign.compact.mutations==5 && assign.score==ac::order[k].score && !assign.ua_score &&
              frozen.unchanged(source));
        CHECK(rt::exact_output(source,tentative,outputs[k]) &&
              ac::science(outputs[k],ac::endpoint(k),false));
      }
      REQUIRE(tree.rollback_trial(token,err));
      model=before; model.slots=tentative.slots; model.edge_slots=tentative.edge_slots;
      CHECK(restored(tree,model));
    }
    CHECK(tree.node_slots()==36 && tree.edge_slots()==113 && tree.metrics.trial_started==26 &&
          tree.metrics.trial_rolled_back==26 && !tree.metrics.trial_committed && frozen.unchanged(source));
    for (unsigned n=0;n<10;++n) CHECK(nodes[n]==&tree.node_at(n));
    for (unsigned e=0;e<9;++e) CHECK(edges[e]==&tree.edge_at(e));
  }
  // Every independently assigned endpoint owns its genomes after both frozen
  // source and mutable topology destruction; no preparation token escapes.
  for (unsigned k=0;k<6;++k)
    CHECK(validate_semantics(outputs[k],options(validation,pool,mode),err) &&
          ac::science(outputs[k],ac::endpoint(k),false));
}
void old_ranked() {
  memory_budget source_memory{32*ac::mib}, work_memory{32*ac::mib}, score{16*ac::mib};
  error err{}; graph source{}; working_tree tree{};
  REQUIRE(ct::selected_tree(source,{.memory=&source_memory},err));
  REQUIRE(tree.initialize(source,{.memory=&work_memory},err,{32}));
  radius_spr_candidate candidates[28]{}; radius_spr_rank ranks[4]{};
  radius_spr_collect_job job{.id=12,.working=&tree,.memory=&score,.options={.memory=&score},
    .algorithm={2,8,1000000},.operation={3,28,4},.candidates=candidates,.candidate_capacity=28,
    .ranks=ranks,.rank_capacity=4};
  REQUIRE(run_radius_spr_collect(job));
  constexpr uint64_t sorted[4]{10,8,9,18};
  CHECK(job.operation.mode==radius_spr_collect_mode::ranked && job.report.ranked_moves==4);
  for (unsigned k=0;k<4;++k) CHECK(ranks[k].candidate_index==sorted[k]);
  CHECK(ranks[0].candidate_index!=ac::order[0].index && !tree.metrics.trial_committed);
}
} // namespace
int main() {
  science(storage_backend::chain,genome_mode::shared);
  science(storage_backend::cdra,genome_mode::copied);
  science(storage_backend::chain,genome_mode::shared,true);
  old_ranked();
  if (!failures) puts("ALL profitable directed traversal, six independent fresh endpoints and unchanged ranked default passed");
  return failures?1:0;
}
