#include "sampling_cli.hpp"

#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/resource.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {

bool reference_bytes(byte_view view, buffer<uint8_t>& out, error& err) {
  bool header{}, skip{}, start = true;
  for (size_t i = 0; i < view.size; ++i) {
    const auto ch = view.data[i];
    if (start && ch == '>') {
      if (header || out.size()) return fail(err, errc::malformed, i, "reference must contain one FASTA sequence");
      header = true; skip = true;
    }
    if (ch == '\n' || ch == '\r') { skip = false; start = true; continue; }
    start = false;
    if (!skip && ch != ' ' && ch != '\t' && !out.push(ch, err)) return false;
  }
  return !out.empty() || fail(err, errc::malformed, 0, "empty reference sequence");
}
void integer(FILE* out, const char* key, uint64_t value) {
  fprintf(out, "%s\t%llu\n", key, (unsigned long long)value);
}
void seconds(FILE* out, const char* key, uint64_t value) {
  fprintf(out, "%s\t%.9f\n", key, double(value) / 1e9);
}
uint64_t sat_add(uint64_t left, uint64_t right) {
  return right > __UINT64_MAX__ - left ? __UINT64_MAX__ : left + right;
}

struct owned_job {
  memory_budget memory;
  graph output{};
  explicit owned_job(uint64_t limit) noexcept : memory{limit} {}
};
struct job_owner {
  memory_budget& memory;
  void* allocation{};
  owned_job* values{};
  size_t count{};
  ~job_owner() {
    while (count) values[--count].~owned_job();
    memory.deallocate(allocation);
  }
};

class map_writer {
  int fd_{-1};
  buffer<uint8_t> bytes_;
  size_t used_{};
  error& err_;
 public:
  map_writer(memory_budget& memory, error& err) : bytes_{memory, true}, err_{err} {}
  ~map_writer() { if (fd_ >= 0) close(fd_); }
  bool open(const char* path) {
    if (!bytes_.resize(65536, err_)) return false;
    fd_ = ::open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    return fd_ >= 0 || fail(err_, errc::io, 0, "cannot exclusively create sampling provenance map");
  }
  bool flush() {
    size_t at{};
    while (at < used_) {
      const auto written = ::write(fd_, bytes_.data() + at, used_ - at);
      if (written < 0 && errno == EINTR) continue;
      if (written <= 0) return fail(err_, errc::io, 0, "sampling provenance map write failed");
      at += size_t(written);
    }
    used_ = 0;
    return true;
  }
  bool byte(uint8_t value) {
    if (used_ == bytes_.size() && !flush()) return false;
    bytes_[used_++] = value;
    return true;
  }
  bool integer(uint64_t value) {
    for (unsigned shift = 0; shift < 64; shift += 8)
      if (!byte(uint8_t(value >> shift))) return false;
    return true;
  }
  bool finish() {
    if (!flush()) return false;
    const auto descriptor = fd_; fd_ = -1;
    return close(descriptor) == 0 || fail(err_, errc::io, 0, "sampling provenance map close failed");
  }
};

bool save_sample(const sampling_job& job, uint64_t seed, const char* prefix, error& err) {
  if (!prefix) return true;
  const auto length = strlen(prefix);
  if (length > __SIZE_MAX__ - 96)
    return fail(err, errc::overflow, 0, "sampling output path overflow");
  // Export scratch belongs to this job's already-admitted private quota.
  buffer<char> path{*job.options.memory, true};
  if (!path.resize(length + 96, err)) return false;
  const auto count = snprintf(path.data(), path.size(), "%s.sample-%llu.pb", prefix,
                              (unsigned long long)job.id);
  if (count < 0 || size_t(count) >= path.size())
    return fail(err, errc::overflow, 0, "sampling output path overflow");
  if (!save_native(*job.output, path.data(), *job.options.memory, err)) return false;
  const auto map_count = snprintf(path.data(), path.size(), "%s.sample-%llu.map", prefix,
                                  (unsigned long long)job.id);
  if (map_count < 0 || size_t(map_count) >= path.size())
    return fail(err, errc::overflow, 0, "sampling provenance path overflow");
  map_writer out{*job.options.memory, err};
  if (!out.open(path.data())) return false;
  const uint8_t magic[] = {'O', 'G', 'I', 'S', 'M', 'A', 'P', '1'};
  for (auto ch : magic) if (!out.byte(ch)) return false;
  const auto& graph = *job.output;
  if (!out.integer(seed) || !out.integer(job.id) || !out.integer(graph.nodes.size()) ||
      !out.integer(graph.edges.size())) return false;
  for (uint64_t i = 0; i < graph.nodes.size(); ++i) {
    if (graph.nodes[i].source_id < 0)
      return fail(err, errc::invalid_graph, i, "negative sampling node provenance");
    if (!out.integer(uint64_t(graph.nodes[i].source_id))) return false;
  }
  for (uint64_t i = 0; i < graph.edges.size(); ++i) {
    if (graph.edges[i].source_id < 0)
      return fail(err, errc::invalid_graph, i, "negative sampling edge provenance");
    if (!out.integer(uint64_t(graph.edges[i].source_id))) return false;
  }
  return out.finish();
}

void report_job(FILE* out, const sampling_job& job) {
  char key[160]{};
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "sample_%llu_%s", (unsigned long long)job.id, field);
    integer(out, key, value);
  };
  auto time = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "sample_%llu_%s_seconds", (unsigned long long)job.id, field);
    seconds(out, key, value);
  };
  const auto& s = job.sampling;
#define SAMPLE_NUMBER(field) number(#field, s.field)
  SAMPLE_NUMBER(selected_nodes); SAMPLE_NUMBER(selected_edges); SAMPLE_NUMBER(selected_mutations);
  SAMPLE_NUMBER(selected_alleles); SAMPLE_NUMBER(clades); SAMPLE_NUMBER(choice_groups);
  SAMPLE_NUMBER(rng_draws); SAMPLE_NUMBER(source_edges_examined); SAMPLE_NUMBER(selection_signature);
  SAMPLE_NUMBER(workspace_bytes); SAMPLE_NUMBER(payload_copied_bytes);
#undef SAMPLE_NUMBER
#define SAMPLE_TIME(field) time(#field, s.field##_ns)
  SAMPLE_TIME(plan); SAMPLE_TIME(emit); SAMPLE_TIME(genome); SAMPLE_TIME(finalize); SAMPLE_TIME(total);
#undef SAMPLE_TIME
  const auto& v = job.validation;
  number("validation_nodes", v.nodes); number("validation_edges", v.edges);
  number("validation_clades", v.clades); number("validation_leaves", v.leaves);
  number("validation_genome_branch_visits", v.genome.branch_visits);
  number("validation_genome_leaf_visits", v.genome.leaf_visits);
  number("validation_genome_shared_subtrees_skipped", v.genome.shared_subtrees_skipped);
  number("validation_genome_shared_entries_skipped", v.genome.shared_entries_skipped);
  time("validation_semantics", v.semantics_ns); time("validation_embedding", v.embedding_ns);
  time("validation_total", v.total_ns);
  const auto& budget = *job.options.memory;
  number("owned_live_bytes", budget.current()); number("owned_peak_bytes", budget.peak());
  number("scratch_owned_peak_bytes", budget.scratch_peak());
  number("allocation_count", budget.allocation_count());
  number("tracked_copy_bytes", budget.tracked_copy_bytes());
  number("planned_bytes", job.output->pool.metrics.planned_bytes);
  number("reserved_bytes", job.output->pool.metrics.reserved_bytes);
  number("metadata_bytes", job.output->pool.metrics.metadata_bytes);
  number("index_bytes", job.output->genome_storage.index_bytes());
  number("virtual_arena_bytes", job.output->pool.metrics.virtual_bytes);
}

}  // namespace

int run_sampling(const char* path, const char* format, const char* reference_path,
                 const load_options& options, const input_limits& limits,
                 memory_budget& memory, const sampling_run_options& run, bool dump) {
  error err{};
  auto failed = [&] {
    fprintf(stderr, "ogi-phylo sampling: %s (code %u, offset %llu)\n", err.message,
            unsigned(err.code), (unsigned long long)err.offset);
    return 1;
  };
  if (!run.count || run.count > __SIZE_MAX__ || !run.job_bytes || !run.workers || run.workers > 64 ||
      run.start > __UINT64_MAX__ - (run.count - 1) || (dump && run.count != 1)) {
    fail(err, errc::unsupported, 0, "sampling needs positive count/budget, 1..64 workers and single-output dump");
    return failed();
  }
  const auto started = clock_ns();
  input_source input{}, reference_input{};
  buffer<uint8_t> reference{memory};
  graph source{};
  if (!input.open(path, limits, memory, err)) return failed();
  if (reference_path && (!reference_input.open(reference_path, limits, memory, err) ||
                         !reference_bytes(reference_input.view(), reference, err))) return failed();
  const auto input_done = clock_ns();
  const bool loaded = !strcmp(format, "native") ? load_native(input.view(), options, source, err) :
    load_usher(input.view(), {reference.data(), reference.size(), 0}, options, source, err);
  if (!loaded || !finalize_graph(source, options, err)) return failed();
  const auto load_done = clock_ns();
  tree_sampler sampler{};
  if (!sampler.initialize(source, options, err)) return failed();
  const auto source_done = clock_ns();

  uint64_t owned_record_bytes{}, work_record_bytes{}, private_limits{}, minimum_admission{};
  if (!checked_mul(run.count, sizeof(owned_job), owned_record_bytes) ||
      !checked_add(owned_record_bytes, alignof(owned_job) - 1, owned_record_bytes) ||
      owned_record_bytes > __SIZE_MAX__ ||
      !checked_mul(run.count, sizeof(sampling_job), work_record_bytes) || work_record_bytes > __SIZE_MAX__ ||
      !checked_mul(run.count, run.job_bytes, private_limits) ||
      !checked_add(private_limits, memory.current(), minimum_admission)) {
    fail(err, errc::overflow, 0, "sampling work-record size overflow"); return failed();
  }
  if (minimum_admission > memory.limit()) {
    fail(err, errc::resource_limit, 0, "sampling private quotas exceed aggregate owned-memory cap"); return failed();
  }
  job_owner owner{memory};
  owner.allocation = memory.allocate(size_t(owned_record_bytes), err);
  if (!owner.allocation) return failed();
  const auto address = reinterpret_cast<uintptr_t>(owner.allocation);
  owner.values = reinterpret_cast<owned_job*>((address + alignof(owned_job) - 1) &
                                             ~(uintptr_t(alignof(owned_job)) - 1));
  for (size_t i = 0; i < size_t(run.count); ++i) {
    ::new (static_cast<void*>(owner.values + i)) owned_job{run.job_bytes};
    ++owner.count;
  }
  buffer<sampling_job> jobs{memory};
  if (!jobs.resize(size_t(run.count), err)) return failed();
  for (size_t i = 0; i < size_t(run.count); ++i) {
    auto job_options = options; job_options.memory = &owner.values[i].memory;
    jobs[i] = {.id = run.start + i, .output = &owner.values[i].output, .options = job_options};
  }
  sampling_batch_options batch_options{};
  batch_options.memory = &memory;
  batch_options.workers = run.workers;
  batch_options.aggregate_owned_bytes = memory.limit();
  sampling_batch_metrics batch{};
  if (!sample_batch(sampler, run.seed, jobs.data(), jobs.size(), batch_options, batch, err)) return failed();
  const auto batch_done = clock_ns();
  for (size_t i = 0; i < jobs.size(); ++i)
    if (!save_sample(jobs[i], run.seed, run.save_prefix, err)) return failed();
  // Generic harness counters describe ALL retained outputs, not one graph.
  // Verified leaf coverage supplies leaf counts without another graph scan.
  uint64_t output_nodes{}, output_edges{}, output_leaves{};
  for (size_t i = 0; i < jobs.size(); ++i) {
    output_nodes = sat_add(output_nodes, jobs[i].output->nodes.size());
    output_edges = sat_add(output_edges, jobs[i].output->edges.size());
    output_leaves = sat_add(output_leaves, jobs[i].validation.leaves);
  }
  const auto done = clock_ns();

  // Exports use private quotas and can update their peaks/allocations. Do not
  // reuse the pre-export batch snapshot or count payload copies twice.
  uint64_t owned_live = memory.current(), owned_peak = memory.peak();
  uint64_t scratch_peak = memory.scratch_peak(), allocations = memory.allocation_count();
  uint64_t copies = memory.tracked_copy_bytes();
  for (size_t i = 0; i < jobs.size(); ++i) {
    const auto& budget = owner.values[i].memory;
    owned_live = sat_add(owned_live, budget.current());
    owned_peak = sat_add(owned_peak, budget.peak());
    scratch_peak = sat_add(scratch_peak, budget.scratch_peak());
    allocations = sat_add(allocations, budget.allocation_count());
    copies = sat_add(copies, budget.tracked_copy_bytes());
  }
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage)) { fail(err, errc::io, 0, "getrusage failed"); return failed(); }
  FILE* out = dump ? stderr : stdout;
  fprintf(out, "metric\tvalue\noperation\tsampling\nformat\t%s\nstorage\t%s\ngenomes\t%s\n",
          format, options.storage == storage_backend::chain ? "chain" : "cdra",
          options.genomes == genome_mode::shared ? "shared" : "copied");
  integer(out, "sampling_seed", run.seed); integer(out, "sampling_start", run.start);
  integer(out, "sampling_count", run.count); integer(out, "sampling_job_budget_bytes", run.job_bytes);
  integer(out, "sampling_aggregate_budget_bytes", memory.limit());
  integer(out, "workers_requested", options.workers); integer(out, "workers_used", source.metrics.workers_used);
  integer(out, "sample_workers_requested", batch.workers_requested);
  integer(out, "sample_workers_used", batch.workers_used);
  integer(out, "sampling_submitted", batch.submitted); integer(out, "sampling_succeeded", batch.succeeded);
  integer(out, "sampling_failed", batch.failed); integer(out, "sampling_cancelled", batch.cancelled);
  integer(out, "baseline_nodes", source.nodes.size()); integer(out, "baseline_edges", source.edges.size());
  integer(out, "baseline_leaves", jobs[0].validation.leaves);
  integer(out, "sampling_output_totals_are_summed", 1);
  integer(out, "nodes", output_nodes); integer(out, "edges", output_edges); integer(out, "leaves", output_leaves);
  integer(out, "source_payload_copied_bytes", source.metrics.copied_bytes);
  integer(out, "aggregate_reserved_bytes", batch.aggregate_reserved_bytes);
  integer(out, "owned_live_bytes", owned_live); integer(out, "owned_peak_upper_bound_bytes", owned_peak);
  integer(out, "scratch_peak_upper_bound_bytes", scratch_peak);
  integer(out, "allocation_count", allocations); integer(out, "tracked_copy_bytes", copies);
  integer(out, "planned_bytes", batch.planned_bytes); integer(out, "reserved_bytes", batch.reserved_bytes);
  integer(out, "metadata_bytes", batch.metadata_bytes); integer(out, "index_bytes", batch.index_bytes);
  integer(out, "virtual_arena_bytes", batch.virtual_bytes);
  integer(out, "sampling_queue_capacity", batch.queue_capacity); integer(out, "sampling_queue_bytes", batch.queue_bytes);
  integer(out, "sampling_stack_bytes", batch.stack_bytes); integer(out, "sampling_frame_bytes", batch.frame_bytes);
  integer(out, "sampling_scope_bytes", batch.scope_bytes); integer(out, "sampling_control_bytes", batch.control_bytes);
  integer(out, "source_bytes", input.metrics().source_bytes); integer(out, "decoded_bytes", input.metrics().decoded_bytes);
  integer(out, "spool_bytes", input.metrics().spool_bytes); integer(out, "mapped_input_bytes", input.metrics().mapped_bytes);
  integer(out, "max_rss_kib", uint64_t(usage.ru_maxrss));
  seconds(out, "input_seconds", input_done - started); seconds(out, "load_seconds", load_done - input_done);
  seconds(out, "sampling_source_prepare_seconds", source_done - load_done);
  seconds(out, "sampling_executor_prepare_seconds", batch.prepare_ns);
  seconds(out, "sampling_batch_seconds", batch.batch_ns);
  seconds(out, "sampling_dispatch_seconds", batch_done - source_done);
  seconds(out, "export_seconds", done - batch_done); seconds(out, "total_seconds", done - started);
  for (size_t i = 0; i < jobs.size(); ++i) report_job(out, jobs[i]);
  if (dump && !dump_graph(owner.values[0].output, STDOUT_FILENO, err)) return failed();
  return ferror(out) ? 1 : 0;
}
