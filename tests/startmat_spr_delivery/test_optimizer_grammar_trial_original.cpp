#include "source_best_fixture.hpp"
#include <ogi_phylo/grammar_production_edit.hpp>
#include <ogi_phylo/radius_spr_optimizer.hpp>

namespace t = app388;
namespace f = source_best_fixture;
namespace d = delivery_fixture;
using namespace ogi_phylo;

namespace {
t::model project(const working_tree& work, const graph& source, const t::model& data) {
  A388(work.source() == &source && work.node_slots() < t::max_nodes);
  t::model model = data;
  model.count = unsigned(work.node_slots());
  model.ua = unsigned(work.root());
  for (auto& node : model.node) node = {};
  for (unsigned id = 0; id < model.count; ++id) {
    const auto& actual = work.node_at(id);
    if (!actual.active) continue;
    auto& node = model.node[id];
    node.active = true;
    if (actual.kind == node_kind::leaf) {
      A388(actual.source_node < source.plan.nodes);
      node.leaf = int(d::logical_rank(source, source.nodes[actual.source_node], data));
    }
    A388(actual.child_count <= t::max_degree);
    node.degree = unsigned(actual.child_count);
    auto edge = actual.first_child;
    for (unsigned n = 0; n < node.degree; ++n) {
      A388(edge < work.edge_slots());
      const auto& link = work.edge_at(edge);
      A388(link.active && link.parent == id && link.child < model.count);
      A388(model.node[link.child].parent < 0);
      node.child[n] = int(link.child);
      model.node[link.child].parent = int(id);
      edge = link.next;
    }
    A388(edge == spr_no_id);
  }
  return model;
}

void same_rows(const t::model& before, const t::model& after) {
  A388(before.count == after.count && before.ua == after.ua);
  for (unsigned id = 0; id < before.count; ++id) {
    const auto& a = before.node[id];
    const auto& b = after.node[id];
    A388(a.active == b.active && a.leaf == b.leaf && a.parent == b.parent && a.degree == b.degree);
    for (unsigned n = 0; n < a.degree; ++n) A388(a.child[n] == b.child[n]);
  }
}

void same_move(const spr_result& a, const spr_result& b) {
  A388(a.src == b.src && a.dst == b.dst && a.old_parent == b.old_parent);
  A388(a.old_destination_parent == b.old_destination_parent && a.new_parent == b.new_parent);
  A388(a.bridge_child == b.bridge_child && a.suppressed == b.suppressed);
  A388(a.new_count == b.new_count && a.new_count <= 4);
  A388(a.removed_count == b.removed_count && a.removed_count <= 4);
  for (unsigned n = 0; n < a.new_count; ++n) A388(a.new_edges[n] == b.new_edges[n]);
  for (unsigned n = 0; n < a.removed_count; ++n) A388(a.removed_edges[n] == b.removed_edges[n]);
}

void dense_check(const working_tree& tree, memory_budget& scratch, t::objective expected) {
  working_fitch_metrics measured{};
  error problem{};
  A388(score_working_tree(tree, scratch, t::algorithm(3), measured, problem));
  A388(measured.score == expected.total && measured.ua_score == expected.ua && !scratch.current());
}

void same_edges(const working_tree& tree, const spr_edge* before, uint64_t count) {
  A388(tree.edge_slots() == count);
  for (uint64_t id = 0; id < count; ++id) {
    const auto& edge = tree.edge_at(id);
    const auto& original = before[id];
    A388(edge.active == original.active && edge.parent == original.parent && edge.child == original.child);
    A388(edge.previous == original.previous && edge.next == original.next && edge.weight == original.weight);
  }
}

void trial_cases(const t::model& data) {
  memory_budget source_memory{64*t::mib}, boundary_memory{64*t::mib};
  memory_budget regular_memory{64*t::mib}, grammar_memory{64*t::mib}, scratch{64*t::mib};
  graph source{};
  f::build_source(source, source_memory, boundary_memory, data);
  working_tree regular{}, grammar{};
  error problem{};
  A388(regular.initialize(source, t::work_options(regular_memory,source),problem,{1}));
  A388(grammar.initialize(source, t::work_options(grammar_memory,source),problem,{1}));
  const auto before = project(regular,source,data);
  same_rows(before,project(grammar,source,data));
  const auto baseline = t::score(before);
  const auto slots = grammar.edge_slots();
  spr_edge old_edges[t::max_nodes]{};
  A388(slots < t::max_nodes);
  for (uint64_t id = 0; id < slots; ++id) old_edges[id] = grammar.edge_at(id);
  const auto root = unsigned(grammar.tree_root());
  uint64_t legal{}, rejected{}, suppressions{}, real_root_sources{}, at_real_root{}, ancestors{}, polytomy_siblings{};
  spr_trial_token expired{};
  for (unsigned src = 0; src <= before.count; ++src) {
    for (unsigned dst = 0; dst <= before.count; ++dst) {
      t::model expected{};
      const bool permitted = src != root && t::regraft(before,src,dst,expected);
      grammar_production_edit planned{.working=&regular,.donor=123};
      A388(plan_grammar_production_edit(grammar,src,dst,planned,problem) == permitted);
      if (permitted) {
        A388(planned.working == &grammar && planned.donor == src && planned.receiver == dst);
        A388(planned.source_parent == uint64_t(before.node[src].parent));
        A388(planned.receiver_parent == uint64_t(before.node[dst].parent));
        A388(planned.before_count <= 4 && planned.after_count <= 4);
        for (unsigned n = 0; n < planned.before_count; ++n) {
          const auto& removal = planned.before[n];
          const auto& edge = grammar.edge_at(removal.edge);
          A388(edge.active && edge.parent == removal.arc.parent && edge.child == removal.arc.child);
        }
      } else {
        A388(problem.code == errc::invalid_graph && planned.working == &regular && planned.donor == 123);
      }
      spr_trial_token regular_token{}, grammar_token{};
      spr_result regular_move{}, grammar_move{};
      const bool applied = regular.begin_trial(src,dst,regular_move,regular_token,problem);
      A388(applied == permitted);
      problem = {};
      const bool compiled = grammar.begin_grammar_trial(src,dst,grammar_move,grammar_token,problem);
      A388(compiled == permitted);
      if (!permitted) {
        A388(problem.code == errc::invalid_graph && !grammar.trial_pending() && !regular.trial_pending());
        A388(grammar.node_slots() == before.count && grammar.edge_slots() == slots);
        ++rejected;
        continue;
      }
      ++legal;
      same_move(regular_move,grammar_move);
      A388(grammar_move.removed_count == planned.before_count && grammar_move.new_count == planned.after_count);
      A388(grammar_move.bridge_child == planned.bridge);
      A388(planned.retired == (grammar_move.suppressed ? grammar_move.old_parent : spr_no_id));
      const auto resolve = [&](uint64_t value) noexcept {
        return value == grammar_fresh_production ? grammar_move.new_parent : value;
      };
      for (unsigned n = 0; n < planned.after_count; ++n) {
        const auto& arc = planned.after[n];
        const auto& edge = grammar.edge_at(grammar_move.new_edges[n]);
        A388(edge.active && edge.parent == resolve(arc.parent) && edge.child == resolve(arc.child));
        A388(edge.weight == 1.0f);
      }
      same_rows(project(regular,source,data),project(grammar,source,data));
      t::same_topology(expected,project(grammar,source,data));
      const auto objective = t::score(expected);
      dense_check(grammar,scratch,objective);
      dense_check(regular,scratch,objective);
      suppressions += grammar_move.suppressed;
      real_root_sources += grammar_move.suppressed && grammar_move.old_parent == root;
      at_real_root += dst == root;
      ancestors += dst != root && t::descendant(before,int(dst),int(src));
      polytomy_siblings += !grammar_move.suppressed && before.node[src].parent == before.node[dst].parent;

      A388(!grammar.commit_trial(regular_token,problem) && grammar.trial_pending());
      A388(!grammar.rollback_scratch_trial(expired,problem) && grammar.trial_pending());
      spr_trial_token nested{};
      A388(!grammar.begin_grammar_trial(src,dst,grammar_move,nested,problem) && grammar.trial_pending());
      A388(grammar.rollback_scratch_trial(grammar_token,problem));
      expired = grammar_token;
      A388(regular.rollback_scratch_trial(regular_token,problem));
      A388(!grammar.trial_pending() && !regular.trial_pending());
      A388(grammar.node_slots() == before.count && grammar.edge_slots() == slots);
      same_edges(grammar,old_edges,slots);
      same_edges(regular,old_edges,slots);
      same_rows(before,project(grammar,source,data));
      same_rows(before,project(regular,source,data));
    }
  }
  dense_check(grammar,scratch,baseline);
  A388(legal && rejected && suppressions && at_real_root);
  if (data.leaves == 4) A388(real_root_sources && ancestors);
  if (data.leaves == 5) A388(polytomy_siblings);
  ::printf("Grammar trial %u leaves: %llu legal, %llu rejected, %llu suppressions, %llu ancestor targets\n",
    data.leaves,static_cast<unsigned long long>(legal),static_cast<unsigned long long>(rejected),
    static_cast<unsigned long long>(suppressions),static_cast<unsigned long long>(ancestors));
}

void budget_refusal() {
  const auto data = f::polytomy();
  memory_budget source_memory{64*t::mib}, boundary_memory{64*t::mib}, working_memory{64*t::mib};
  graph source{};
  f::build_source(source,source_memory,boundary_memory,data);
  working_tree tree{};
  auto options = t::work_options(working_memory,source);
  options.max_nodes = source.plan.nodes;
  error problem{};
  A388(tree.initialize(source,options,problem));
  const auto before = project(tree,source,data);
  unsigned first = 0, second = 0;
  for (unsigned id = 0; id < before.count; ++id) {
    if (before.node[id].leaf == 0) first = id;
    if (before.node[id].leaf == 1) second = id;
  }
  A388(first && second && before.node[first].parent == before.node[second].parent);
  grammar_production_edit plan{};
  A388(plan_grammar_production_edit(tree,first,second,plan,problem));
  spr_result outcome{.src=123};
  spr_trial_token token{};
  A388(!tree.begin_grammar_trial(first,second,outcome,token,problem));
  A388(problem.code == errc::resource_limit && outcome.src == 123 && !tree.trial_pending());
  same_rows(before,project(tree,source,data));
  A388(!tree.commit_trial(token,problem));
}

t::model escape_case() {
  t::model data{7,7};
  const auto left = data.pair(1,2);
  const auto middle = data.pair(3,4);
  const auto lower = data.pair(left,5);
  const auto upper = data.pair(middle,6);
  const int children[]{lower,upper,7};
  data.finish(data.join(children,3));
  const uint8_t columns[][8]{
    {0,0,0,0,1,1,1,1}, {0,0,0,0,0,0,0,0}, {1,1,0,1,0,1,0,1},
    {1,1,1,1,1,1,0,1}, {0,1,1,0,0,1,1,1}, {0,0,1,1,1,1,0,1}, {0,1,1,0,1,0,1,1},
  };
  for (unsigned p = 0; p < data.sites; ++p) {
    data.reference[p] = p == 3 ? 2 : 0;
    data.boundary[p] = columns[p][0];
    for (unsigned leaf = 0; leaf < data.leaves; ++leaf) data.state[leaf][p] = columns[p][leaf+1];
  }
  const auto baseline = t::score(data);
  A388(baseline.total == 15 && baseline.ua == 4);
  for (unsigned src = 0; src < data.count; ++src) A388(!f::oracle(data,src,false).found);
  return data;
}

struct trajectory {
  t::model current{};
  radius_spr_optimizer_accepted_event events[16]{};
  radius_spr_optimizer_report report{};
  unsigned count{};

  static void observe(void* context,const radius_spr_optimizer_accepted_event& event) noexcept {
    auto& trace = *static_cast<trajectory*>(context);
    auto& current = trace.current;
    A388(trace.count < 16 && event.ordinal == trace.count+1 && event.move.new_parent == current.count);
    A388(f::allowed(current,unsigned(event.move.src),unsigned(event.move.dst),false));
    const auto before = t::score(current);
    A388(before.total == event.before_score && before.ua == event.before_ua_score);
    t::model expected{};
    A388(t::regraft(current,event.move.src,event.move.dst,expected));
    const auto after = t::score(expected);
    A388(after.total == event.score && after.ua == event.ua_score && after.total <= before.total);
    A388(event.neutral == (after.total == before.total));
    if (event.neutral) A388(event.pulse == 1 && !trace.count);
    current = expected;
    trace.events[trace.count++] = event;
  }
};

void run(const t::model& data,unsigned lanes,uint64_t seed,radius_spr_edit_mode mode,
    trajectory& out) {
  memory_budget output_memory{64*t::mib};
  graph output{};
  {
    memory_budget source_memory{64*t::mib}, boundary_memory{64*t::mib}, working_memory{64*t::mib};
    memory_budget controller{32*t::mib}, independently_priced{64*t::mib};
    memory_budget score0{64*t::mib}, score1{64*t::mib}, score2{64*t::mib}, score3{64*t::mib};
    graph source{};
    f::build_source(source,source_memory,boundary_memory,data);
    working_tree tree{};
    error problem{};
    A388(tree.initialize(source,t::work_options(working_memory,source),problem,{16}));
    out.current = project(tree,source,data);
    sampling_executor executor{};
    sampling_batch_options options{.memory=&controller,.workers=lanes,.aggregate_owned_bytes=uint64_t{1}<<30};
    A388(executor.initialize(64,options,problem));
    radius_spr_optimizer_lane scratch[]{{&score0},{&score1},{&score2},{&score3}};
    radius_spr_optimizer_job job{};
    job.working = &tree;
    job.algorithm = t::algorithm(0,2);
    job.algorithm.numeric_source_removal = true;
    job.operation.edit_mode = mode;
    job.operation.radius = 2;
    job.operation.max_commits = 16;
    job.operation.max_passes = 32;
    job.operation.source_batch = 64;
    job.operation.neutral_pulses = 1;
    job.operation.neutral_steps = 1;
    job.operation.neutral_seed = seed;
    job.lanes = scratch;
    job.lane_count = lanes;
    job.output = &output;
    job.output_options = {.memory=&output_memory,.root_boundary=tree.boundary()};
    job.accepted = trajectory::observe;
    job.accepted_context = &out;
    A388(executor.run_radius_spr_optimizer(job,problem));
    A388(job.status == sampling_job_status::succeeded && job.report.published && !tree.trial_pending());
    out.report = job.report;
    A388(out.count == out.report.accepted_moves && out.report.strict_plateaus > 0);
    A388(out.report.neutral_commits == 1 && out.report.neutral_rng_draws > 0);
    if (mode == radius_spr_edit_mode::grammar) {
      A388(out.report.grammar_trials >= out.count && out.report.grammar_commits == out.count);
      A388(out.report.grammar_neutral_commits == out.report.neutral_commits);
    } else {
      A388(!out.report.grammar_trials && !out.report.grammar_commits && !out.report.grammar_neutral_commits);
    }
    t::same_topology(out.current,project(tree,source,data));
    dense_check(tree,independently_priced,t::score(out.current));
    executor.stop();
  }
  A388(output.finalized && output.memory == &output_memory);
  d::assigned(output,data);
  const auto result = d::logical_model(output,data);
  t::same_topology(out.current,result);
  const auto final = t::score(result);
  A388(final.total == out.report.score && final.ua == out.report.ua_score);
}

void same_trajectory(const trajectory& a,const trajectory& b) {
  A388(a.report.stop == b.report.stop && a.report.converged == b.report.converged);
  A388(a.report.neutral_rng_state == b.report.neutral_rng_state && a.report.neutral_rng_draws == b.report.neutral_rng_draws);
  A388(a.report.neutral_escapes == b.report.neutral_escapes && a.count == b.count);
  for (unsigned n = 0; n < a.count; ++n) {
    const auto& p = a.events[n];
    const auto& q = b.events[n];
    same_move(p.move,q.move);
    A388(p.before_score == q.before_score && p.before_ua_score == q.before_ua_score);
    A388(p.score == q.score && p.ua_score == q.ua_score && p.neutral == q.neutral && p.pulse == q.pulse);
  }
  t::same_topology(a.current,b.current);
}

void drift(unsigned lanes) {
  const auto data = escape_case();
  const uint64_t seeds[]{2718,0,1,2,3,4,5,6};
  for (auto seed : seeds) {
    trajectory regular{}, grammar{};
    run(data,lanes,seed,radius_spr_edit_mode::splice,regular);
    run(data,lanes,seed,radius_spr_edit_mode::grammar,grammar);
    same_trajectory(regular,grammar);
    if (!grammar.report.neutral_escapes) continue;
    A388(grammar.count >= 2 && grammar.events[0].neutral && grammar.events[0].score == 15);
    A388(!grammar.events[1].neutral && grammar.events[1].score < 15);
    trajectory replay{};
    run(data,lanes,seed,radius_spr_edit_mode::grammar,replay);
    same_trajectory(grammar,replay);
    ::printf("Grammar drift lanes=%u seed=%llu escaped TOTAL 15 to %llu (UA %llu)\n",lanes,
      static_cast<unsigned long long>(seed),static_cast<unsigned long long>(grammar.report.score),
      static_cast<unsigned long long>(grammar.report.ua_score));
    return;
  }
  A388(false);
}
} // namespace

int main() {
  t::phase = "Grammar SPR all pairs: binary suppression, ancestor, root, polytomy and rollback";
  trial_cases(f::comb());
  trial_cases(f::polytomy());
  budget_refusal();
  t::phase = "Grammar SPR real neutral escape and fixed-configuration replay";
  drift(1);
  drift(4);
}
