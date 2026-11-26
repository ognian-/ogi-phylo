#include <ogi_phylo/grammar_union.hpp>

namespace ogi_phylo {
namespace {

constexpr uint64_t none = __UINT64_MAX__;
using union_stop = dag_fitch_chart_extension_stop;

bool finite(uint64_t value) noexcept {
  return value && value != none;
}

struct union_work {
  grammar_union_report& report;
  uint64_t limit;
  error& problem;
  ogi::stop_token stop;

  bool refuse(union_stop reason, errc code, uint64_t offset, const char* message) noexcept {
    report.stop = reason;
    report.cancelled = reason == union_stop::cancelled;
    return fail(problem, code, offset, message);
  }

  bool take(uint64_t amount = 1) noexcept {
    if (stop.stop_requested())
      return refuse(union_stop::cancelled, errc::resource_limit, report.work,
                    "grammar union provenance cancelled");
    if (amount > limit - report.work)
      return refuse(union_stop::work_limit, errc::resource_limit, report.work,
                    "grammar union provenance WORK exhausted");
    report.work += amount;
    report.provenance_work += amount;
    return true;
  }
};

bool tally(buffer<grammar_union_origin>& origins, uint64_t next_count,
           const uint64_t* old_images, uint64_t old_count,
           const uint64_t* donor_images, uint64_t donor_count,
           grammar_union_entity_counts& summary, memory_budget& owner,
           union_work& work) noexcept {
  if (!work.take(0) || !origins.resize(size_t(next_count), work.problem)) return false;
  for (uint64_t index = 0; index < old_count; ++index) {
    if (!work.take()) return false;
    ++origins[size_t(old_images[index])].old_preimages;
    owner.note_copy(sizeof(uint64_t));
  }
  for (uint64_t index = 0; index < donor_count; ++index) {
    if (!work.take()) return false;
    ++origins[size_t(donor_images[index])].donor_preimages;
    owner.note_copy(sizeof(uint64_t));
  }
  for (const auto row : origins) {
    if (!work.take()) return false;
    summary.shared += row.old_preimages && row.donor_preimages;
    summary.old_only += row.old_preimages && !row.donor_preimages;
    summary.donor_only += !row.old_preimages && row.donor_preimages;
    summary.unexplained += !row.old_preimages && !row.donor_preimages;
    if (row.old_preimages) summary.old_folds += row.old_preimages - 1;
    if (row.donor_preimages) summary.donor_folds += row.donor_preimages - 1;
  }
  return true;
}

} // namespace

struct grammar_union_provenance::state {
  dag_fitch_chart_extension old_map{}, donor_map{};
  buffer<grammar_union_origin> nodes, groups, edges;
  bool ready{};

  explicit state(memory_budget& memory) noexcept : nodes{memory}, groups{memory}, edges{memory} {}
};

grammar_union_provenance::~grammar_union_provenance() {
  if (state_) {
    state_->~state();
    memory_->deallocate(state_);
  }
}

bool grammar_union_provenance::usable() const noexcept {
  return state_ && state_->ready;
}

bool grammar_union_provenance::is_for(const graph& old, const graph& next,
                                      const graph& donor) const noexcept {
  return usable() && state_->old_map.is_for(old, next) && state_->donor_map.is_for(donor, next);
}

grammar_union_view grammar_union_provenance::view() const noexcept {
  if (!usable()) return {};
  return {state_->old_map.view(), state_->donor_map.view(), state_->nodes.data(),
          state_->groups.data(), state_->edges.data()};
}

bool grammar_union_provenance::initialize(const graph& old, const graph& next, const graph& donor,
                                          memory_budget& owner, memory_budget& query,
                                          grammar_union_limits limits, grammar_union_report& report,
                                          error& problem, ogi::stop_token stop) noexcept {
  if (attempted_ || !finite(limits.max_nodes) || !finite(limits.max_edges) || !finite(limits.max_work) ||
      !finite(owner.limit()) || !finite(query.limit()) || &owner == &query ||
      &owner == old.memory || &owner == next.memory || &owner == donor.memory ||
      &query == old.memory || &query == next.memory || &query == donor.memory)
    return fail(problem, errc::invalid_graph, 0,
                "grammar union provenance requires finite caps and distinct private providers");

  attempted_ = true;
  report = {};
  report.attempted = true;
  problem = {};
  const auto started = clock_ns();
  const auto owner_copy = owner.tracked_copy_bytes(), query_copy = query.tracked_copy_bytes();
  union_work work{report, limits.max_work, problem, stop};
  const auto map = [&](dag_fitch_chart_extension& output, const graph& input,
                       dag_fitch_chart_extension_report& result) noexcept {
    if (!work.take(0)) return false;
    if (limits.max_work == report.work)
      return work.refuse(union_stop::work_limit, errc::resource_limit, report.work,
                         "grammar union provenance WORK exhausted before mapping");
    const dag_fitch_chart_extension_limits mapping{limits.max_nodes, limits.max_edges,
                                                   limits.max_work - report.work};
    const bool mapped = output.initialize_impl(input, next, owner, query, mapping, result, problem, stop,
        dag_fitch_chart_extension::reference_id_policy::merge_projection);
    report.work += result.work;
    if (!mapped) {
      report.stop = result.stop;
      report.cancelled = result.cancelled;
    }
    return mapped;
  };
  const bool okay = [&]() noexcept {
    if (!work.take(0)) return false;
    if (old.nodes.size() > limits.max_nodes || next.nodes.size() > limits.max_nodes ||
        donor.nodes.size() > limits.max_nodes || old.edges.size() > limits.max_edges ||
        next.edges.size() > limits.max_edges || donor.edges.size() > limits.max_edges)
      return work.refuse(union_stop::source_limit, errc::resource_limit, 0,
                         "grammar union provenance graph cap exhausted");
    auto* allocation = owner.allocate(sizeof(state), problem);
    if (!allocation) return false;
    memory_ = &owner;
    state_ = ::new (allocation) state{owner};
    auto& s = *state_;
    if (!map(s.old_map, old, report.old_map) || !map(s.donor_map, donor, report.donor_map)) return false;
    const auto a = s.old_map.view(), b = s.donor_map.view();
    if (!tally(s.nodes, a.new_nodes, a.nodes, a.old_nodes, b.nodes, b.old_nodes,
               report.nodes, owner, work) ||
        !tally(s.groups, a.new_groups, a.groups, a.old_groups, b.groups, b.old_groups,
               report.groups, owner, work) ||
        !tally(s.edges, a.new_edges, a.edges, a.old_edges, b.edges, b.old_edges,
               report.edges, owner, work) || !work.take(0))
      return false;
    if (report.nodes.unexplained || report.groups.unexplained || report.edges.unexplained)
      return work.refuse(union_stop::unsupported, errc::unsupported, 0,
                         "grammar union contains canonical productions outside the old Source and donor");
    s.ready = true;
    report.completed = true;
    return true;
  }();
  if (!okay && report.stop == union_stop::none)
    report.stop = problem.code == errc::resource_limit ? union_stop::memory_limit : union_stop::invalid;
  report.owner_current_bytes = owner.current();
  report.owner_peak_bytes = owner.peak();
  report.query_peak_bytes = query.peak();
  const auto owner_after = owner.tracked_copy_bytes(), query_after = query.tracked_copy_bytes();
  if (owner_after == none || query_after == none || owner_after < owner_copy || query_after < query_copy ||
      !checked_add(owner_after - owner_copy, query_after - query_copy, report.copy_bytes))
    report.copy_bytes = none;
  report.total_ns = clock_ns() - started;
  return okay;
}

} // namespace ogi_phylo
