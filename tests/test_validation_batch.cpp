#include "sampling_fixture.hpp"
#include <ogi_phylo/validation_batch.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay, int line) { if (!okay) { fprintf(stderr, "validation batch assertion failed at %d\n", line); ++failures; } }
#define CHECK(x) check(bool(x), __LINE__)
#define REQUIRE(x) do { if (!(x)) { check(false, __LINE__); return; } } while (false)
constexpr uint64_t mib = uint64_t{1} << 20;
constexpr uint32_t worker_counts[]{1, 4};
struct history { uint64_t current, peak, allocations, copies, scratch, scratch_peak; };
history observe(const memory_budget& m) { return {m.current(), m.peak(), m.allocation_count(), m.tracked_copy_bytes(), m.scratch_current(), m.scratch_peak()}; }
bool same(history a, history b) { return a.current == b.current && a.peak == b.peak && a.allocations == b.allocations && a.copies == b.copies && a.scratch == b.scratch && a.scratch_peak == b.scratch_peak; }
bool same(const validation_metrics& a, const validation_metrics& b) {
#define FIELD(f) if (a.f != b.f) return false
  FIELD(tree_fast_path); FIELD(nodes_checked); FIELD(edges_checked); FIELD(leaf_set_nodes); FIELD(leaf_set_index_bytes);
  FIELD(leaf_union_visits); FIELD(leaf_multiway_calls); FIELD(leaf_multiway_operands); FIELD(leaf_multiway_node_visits);
  FIELD(leaf_multiway_new_branches); FIELD(leaf_multiway_workspace_bytes); FIELD(genome_branch_visits);
  FIELD(genome_leaf_visits); FIELD(genome_shared_subtrees_skipped); FIELD(genome_shared_entries_skipped);
#undef FIELD
  return true;
}
struct private_record { memory_budget memory{4 * mib}; };
void setup(validation_job (&jobs)[4], private_record (&scratch)[4], const graph& a, const graph& b) {
  for (unsigned i = 0; i < 4; ++i)
    jobs[i] = {.source=i % 2 ? &b : &a, .options={.memory=&scratch[i].memory, .force_hash_collisions=true, .workers=1}};
}
void joined(const validation_job* jobs, size_t count, const memory_budget& control, const validation_batch_metrics& m) {
  CHECK(control.current() == 0 && control.scratch_current() == 0);
  CHECK(m.succeeded + m.failed + m.cancelled == count);
  CHECK(m.peak_active_job_lifetimes <= m.workers_used);
  for (size_t i = 0; i < count; ++i) {
    CHECK(jobs[i].status != validation_job_status::pending && jobs[i].status != validation_job_status::running);
    const auto& budget = *jobs[i].options.memory;
    CHECK(!budget.current() && !budget.scratch_current() && !jobs[i].scratch.current_bytes);
    CHECK(jobs[i].scratch.limit_bytes == budget.limit() && jobs[i].scratch.peak_bytes == budget.peak());
    CHECK(jobs[i].scratch.scratch_peak_bytes == budget.scratch_peak());
    CHECK(jobs[i].scratch.allocations == budget.allocation_count() && jobs[i].scratch.tracked_copy_bytes == budget.tracked_copy_bytes());
  }
}
void identity(storage_backend backing, uint32_t workers) {
  memory_budget source_memory{64 * mib}, control{16 * mib}, serial{4 * mib};
  graph sources[2]{}; error err{};
  const load_options source_options{.memory=&source_memory, .storage=backing, .force_hash_collisions=true};
  REQUIRE(sampling_test::fixture(sources[0], source_options, err));
  REQUIRE(sampling_test::fixture(sources[1], source_options, err, true));
  validation_metrics expected[2]{};
  const load_options serial_options{.memory=&serial, .force_hash_collisions=true};
  for (unsigned i = 0; i < 2; ++i) {
    REQUIRE(validate_semantics(sources[i], serial_options, err, &expected[i]));
    REQUIRE(validate_semantics_dense(sources[i], serial_options, err, mib));
  }
  const sampling_test::frozen_tables a{sources[0]}, b{sources[1]};
  const auto original = observe(source_memory);
  private_record scratch[4]{}; validation_job jobs[4]{}; setup(jobs, scratch, sources[0], sources[1]);
  validation_batch_options options{.memory=&control, .workers=workers, .aggregate_owned_bytes=64 * mib};
  for (unsigned repeat = 0; repeat < 2; ++repeat) {
    if (repeat) {
      // Empty reused budgets preserve lifetime history, not request-only deltas.
      void* old = scratch[0].memory.allocate(3000, err, true); REQUIRE(old);
      scratch[0].memory.note_copy(37); scratch[0].memory.deallocate(old);
      setup(jobs, scratch, sources[0], sources[1]);
    }
    validation_batch_metrics m{}; REQUIRE(validation_batch(jobs, 4, options, m, err));
    CHECK(m.submitted == 4 && m.succeeded == 4 && !m.failed && !m.cancelled && m.workers_used == workers);
    CHECK(m.peak_active_job_lifetimes >= 1 && m.queue_bytes && m.queue_capacity == m.queue_bytes && m.frame_bytes && m.scope_bytes);
    CHECK(m.aggregate_reserved_bytes == source_memory.current() + 16 * mib + m.control_bytes);
    CHECK(m.owned_live_bytes == source_memory.current());
    uint64_t peaks = source_memory.peak() + control.peak(), allocations = source_memory.allocation_count() + control.allocation_count();
    uint64_t copies = source_memory.tracked_copy_bytes() + control.tracked_copy_bytes(), scratch_peaks = source_memory.scratch_peak() + control.scratch_peak();
    for (unsigned i = 0; i < 4; ++i) {
      CHECK(jobs[i].status == validation_job_status::succeeded && jobs[i].problem.code == errc::none && same(jobs[i].validation, expected[i % 2]));
      CHECK(!jobs[i].validation.tree_fast_path && jobs[i].validation.nodes_checked == 9 && jobs[i].validation.edges_checked == 13);
      peaks += scratch[i].memory.peak(); allocations += scratch[i].memory.allocation_count(); copies += scratch[i].memory.tracked_copy_bytes(); scratch_peaks += scratch[i].memory.scratch_peak();
    }
    CHECK(m.owned_peak_upper_bound_bytes == peaks && m.allocation_count == allocations && m.tracked_copy_bytes == copies && m.scratch_peak_upper_bound_bytes == scratch_peaks);
    joined(jobs, 4, control, m);
    CHECK(a.unchanged(sources[0]) && b.unchanged(sources[1]) && same(original, observe(source_memory)));
  }
}
void rejects_without_acquiring() {
  memory_budget source_memory{32 * mib}; graph source{}, unfinalized{}; error err{};
  REQUIRE(sampling_test::fixture(source, {.memory=&source_memory}, err));
  const sampling_test::frozen_tables frozen{source}; const auto original = observe(source_memory);
  for (unsigned variant = 0; variant < 20; ++variant) {
    memory_budget control{variant == 17 ? 1 : 16 * mib}, huge{__UINT64_MAX__};
    private_record scratch[4]{}; validation_job jobs[4]{}; setup(jobs, scratch, source, source);
    validation_batch_options options{.memory=&control, .workers=4, .aggregate_owned_bytes=64 * mib};
    size_t count = 4; validation_job* records = jobs; void* held{};
    if (variant == 0) count = 0; if (variant == 1) count = 5;
    if (variant == 2) options.workers = 0; if (variant == 3) options.workers = 5;
    if (variant == 4) records = nullptr; if (variant == 5) options.memory = nullptr;
    if (variant == 6) jobs[0].source = nullptr; if (variant == 7) jobs[0].source = &unfinalized;
    if (variant == 8) jobs[0].options.memory = nullptr;
    if (variant == 9) { held = scratch[0].memory.allocate(1, err); REQUIRE(held); }
    if (variant == 10) options.memory = &source_memory;
    if (variant == 11) jobs[0].options.memory = &source_memory;
    if (variant == 12) jobs[0].options.memory = &control;
    if (variant == 13) jobs[1].options.memory = &scratch[0].memory;
    if (variant == 14) jobs[0].status = validation_job_status::running;
    if (variant == 15) options.aggregate_owned_bytes = 1;
    if (variant == 16) jobs[0].options.memory = &huge;
    if (variant == 18) options.worker_stack_bytes = 0; if (variant == 19) options.maximum_frame_bytes = 0;
    validation_job before[4]; memcpy(before, jobs, sizeof(jobs));
    history scratch_before[4]; for (unsigned i = 0; i < 4; ++i) scratch_before[i] = observe(scratch[i].memory);
    const auto controller_before = observe(control);
    validation_batch_metrics m{}; m.submitted = 99;
    CHECK(!validation_batch(records, count, options, m, err));
    CHECK(!m.submitted && !m.succeeded && !m.peak_active_job_lifetimes && !memcmp(before, jobs, sizeof(jobs)));
    CHECK(same(controller_before, observe(control)) && same(original, observe(source_memory)) && frozen.unchanged(source));
    for (unsigned i = 0; i < 4; ++i) CHECK(same(scratch_before[i], observe(scratch[i].memory)));
    if (variant == 16) CHECK(err.code == errc::overflow);
    if (held) scratch[0].memory.deallocate(held);
  }
}
void failures_and_prestop(uint32_t workers) {
  memory_budget source_memory{32 * mib}, control{16 * mib}, tiny{1}; graph source{}; error err{};
  REQUIRE(sampling_test::fixture(source, {.memory=&source_memory}, err));
  const sampling_test::frozen_tables frozen{source}; const auto original = observe(source_memory);
  private_record scratch[4]{}; validation_job jobs[4]{}; setup(jobs, scratch, source, source);
  jobs[1].options.memory = &tiny;
  // A different later failure must not replace the earliest request-slot error.
  jobs[2].options.root_boundary.genome = {1, 0};
  validation_batch_options options{.memory=&control, .workers=workers, .aggregate_owned_bytes=64 * mib};
  validation_batch_metrics m{};
  CHECK(!validation_batch(jobs, 4, options, m, err));
  CHECK(m.submitted == 4 && m.succeeded == 2 && m.failed == 2 && !m.cancelled);
  CHECK(jobs[0].status == validation_job_status::succeeded && jobs[3].status == validation_job_status::succeeded);
  CHECK(jobs[1].problem.code == errc::resource_limit && jobs[2].problem.code == errc::invalid_graph);
  CHECK(err.code == jobs[1].problem.code && err.offset == jobs[1].problem.offset && err.message == jobs[1].problem.message);
  CHECK(jobs[2].validation.nodes_checked == 9 && jobs[2].validation.edges_checked == 13 && !jobs[1].validation.nodes_checked);
  joined(jobs, 4, control, m);
  ogi::stop_source stop{}; REQUIRE(stop.request_stop()); options.cancellation = stop.get_token();
  setup(jobs, scratch, source, source);
  const auto control_before = observe(control); history scratch_before[4];
  for (unsigned i = 0; i < 4; ++i) scratch_before[i] = observe(scratch[i].memory);
  CHECK(!validation_batch(jobs, 4, options, m, err));
  CHECK(!m.submitted && !m.succeeded && !m.failed && m.cancelled == 4 && !m.peak_active_job_lifetimes && !m.workers_used);
  CHECK(err.code == errc::unsupported && err.offset == 0 && same(control_before, observe(control)));
  for (unsigned i = 0; i < 4; ++i) CHECK(jobs[i].status == validation_job_status::cancelled && !jobs[i].validation.nodes_checked && same(scratch_before[i], observe(scratch[i].memory)));
  joined(jobs, 4, control, m);
  options.cancellation = {}; setup(jobs, scratch, source, source);
  REQUIRE(validation_batch(jobs, 4, options, m, err)); joined(jobs, 4, control, m);
  CHECK(frozen.unchanged(source) && same(original, observe(source_memory)));
}
void exact_admission() {
  memory_budget source_memory{32 * mib}, control{16 * mib}; graph source{}; error err{};
  REQUIRE(sampling_test::fixture(source, {.memory=&source_memory}, err));
  const sampling_test::frozen_tables frozen{source}; const auto original = observe(source_memory);
  private_record scratch[4]{}; validation_job jobs[4]{}; setup(jobs, scratch, source, source);
  validation_batch_options options{.memory=&control, .workers=4, .aggregate_owned_bytes=64 * mib}; validation_batch_metrics m{};
  REQUIRE(validation_batch(jobs, 4, options, m, err)); const auto reservation = m.aggregate_reserved_bytes, roots = m.control_bytes;
  for (unsigned short_one = 0; short_one < 2; ++short_one) {
    setup(jobs, scratch, source, source); options.aggregate_owned_bytes = reservation - short_one; const auto before = observe(control);
    CHECK(validation_batch(jobs, 4, options, m, err) == !short_one);
    if (short_one) CHECK(!m.submitted && same(before, observe(control)) && err.code == errc::resource_limit);
    else CHECK(m.succeeded == 4 && m.aggregate_reserved_bytes == reservation);
  }
  for (unsigned short_one = 0; short_one < 2; ++short_one) {
    memory_budget exact_controller{roots - short_one}; options.memory = &exact_controller; options.aggregate_owned_bytes = reservation;
    setup(jobs, scratch, source, source); CHECK(validation_batch(jobs, 4, options, m, err) == !short_one);
    if (short_one) CHECK(!exact_controller.allocation_count() && !m.submitted);
    CHECK(!exact_controller.current());
  }
  options.memory = &control; options.aggregate_owned_bytes = __UINT64_MAX__;
  setup(jobs, scratch, source, source); REQUIRE(validation_batch(jobs, 1, options, m, err));
  CHECK(m.workers_used == 1 && m.succeeded == 1); const auto one_roots = m.control_bytes;
  for (unsigned overflow = 0; overflow < 2; ++overflow) {
    memory_budget enormous{__UINT64_MAX__ - source_memory.current() - one_roots + overflow};
    setup(jobs, scratch, source, source); jobs[0].options.memory = &enormous; const auto before = observe(control);
    CHECK(validation_batch(jobs, 1, options, m, err) == !overflow);
    if (overflow) CHECK(err.code == errc::overflow && !m.submitted && same(before, observe(control)));
    else CHECK(m.aggregate_reserved_bytes == __UINT64_MAX__ && m.succeeded == 1 && enormous.allocation_count());
    CHECK(!enormous.current());
  }
  CHECK(frozen.unchanged(source) && same(original, observe(source_memory)));
}
} // namespace
int main() {
  for (auto backing : sampling_test::pools) for (auto workers : worker_counts) identity(backing, workers);
  rejects_without_acquiring(); for (auto workers : worker_counts) failures_and_prestop(workers); exact_admission();
  if (!failures) puts("validation batches: exact metrics, independent admission, joined failures and read-only budgets passed");
  return failures ? 1 : 0;
}
