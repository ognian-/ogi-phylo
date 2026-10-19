#include "sampling_cli.hpp"

#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/sampling_session.hpp>
#include <ogi_phylo/sampling_view.hpp>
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

struct map_save_metrics {
  uint64_t encoded_bytes{}, bytes_written{}, write_calls{}, buffer_bytes{}, scratch_charge_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{}, total_ns{};
};
struct sample_export_metrics {
  native_save_metrics native{};
  map_save_metrics map{};
  uint64_t total_ns{};
  bool native_complete{}, map_complete{};
};
struct export_observation {
  sample_export_metrics& metrics;
  uint64_t started{clock_ns()};
  ~export_observation() { metrics.total_ns = clock_ns() - started; }
};
struct map_observation {
  memory_budget& memory;
  map_save_metrics& metrics;
  uint64_t started{clock_ns()}, allocations{memory.allocation_count()}, copies{memory.tracked_copy_bytes()};
  ~map_observation() {
    metrics.allocations = memory.allocation_count() - allocations;
    metrics.tracked_copy_bytes = memory.tracked_copy_bytes() - copies;
    metrics.total_ns = clock_ns() - started;
  }
};

class map_writer {
  int fd_{-1};
  buffer<uint8_t> bytes_;
  size_t used_{};
  memory_budget& memory_;
  map_save_metrics& metrics_;
  error& err_;
 public:
  map_writer(memory_budget& memory, map_save_metrics& metrics, error& err)
    : bytes_{memory, true}, memory_{memory}, metrics_{metrics}, err_{err} {}
  ~map_writer() { if (fd_ >= 0) close(fd_); }
  bool open(const char* path) {
    const auto before = memory_.current();
    if (!bytes_.resize(65536, err_)) return false;
    metrics_.buffer_bytes = bytes_.size();
    metrics_.scratch_charge_bytes = memory_.current() - before;
    fd_ = ::open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    return fd_ >= 0 || fail(err_, errc::io, 0, "cannot exclusively create sampling provenance map");
  }
  bool flush() {
    size_t at{};
    while (at < used_) {
      ++metrics_.write_calls;
      const auto written = ::write(fd_, bytes_.data() + at, used_ - at);
      if (written < 0 && errno == EINTR) continue;
      if (written <= 0) return fail(err_, errc::io, 0, "sampling provenance map write failed");
      at += size_t(written);
      metrics_.bytes_written += uint64_t(written);
    }
    used_ = 0;
    return true;
  }
  bool byte(uint8_t value) {
    if (used_ == bytes_.size() && !flush()) return false;
    bytes_[used_++] = value;
    ++metrics_.encoded_bytes;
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

bool save_provenance_map(const sampling_job& job, uint64_t seed, const char* path,
                         bool direct, map_save_metrics& metrics, error& err) {
  metrics = {};
  map_observation observation{*job.options.memory, metrics};
  if ((direct && (!job.view || !job.view->usable())) || (!direct && !job.output))
    return fail(err, errc::invalid_graph, job.id, "sampling map needs a verified output");
  map_writer out{*job.options.memory, metrics, err};
  if (!out.open(path)) return false;
  const uint8_t magic[] = {'O', 'G', 'I', 'S', 'M', 'A', 'P', '1'};
  for (auto ch : magic) if (!out.byte(ch)) return false;
  const auto nodes = direct ? job.view->node_count() : job.output->nodes.size();
  const auto edges = direct ? job.view->edge_count() : job.output->edges.size();
  if (!out.integer(seed) || !out.integer(job.id) || !out.integer(nodes) || !out.integer(edges)) return false;
  for (uint64_t i = 0; i < nodes; ++i) {
    if (!direct && job.output->nodes[i].source_id < 0)
      return fail(err, errc::invalid_graph, i, "negative sampling node provenance");
    if (!out.integer(direct ? job.view->source_node_id(i) : uint64_t(job.output->nodes[i].source_id))) return false;
  }
  for (uint64_t i = 0; i < edges; ++i) {
    if (!direct && job.output->edges[i].source_id < 0)
      return fail(err, errc::invalid_graph, i, "negative sampling edge provenance");
    if (!out.integer(direct ? job.view->source_edge_id(i) : uint64_t(job.output->edges[i].source_id))) return false;
  }
  return out.finish();
}

// Both owning and source-backed exports use the SAME native projection and
// provenance layout. The source-backed branch never constructs a graph.
bool save_sample(const sampling_job& job, uint64_t seed, const char* prefix, error& err,
                 sample_export_metrics& metrics) {
  metrics = {};
  if (!prefix) return true;
  export_observation observation{metrics};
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
  const bool direct = job.mode == sampling_output_mode::source_view;
  if (direct) {
    if (!job.view) return fail(err, errc::invalid_graph, job.id, "native export needs a source view");
    if (!save_native(*job.view, path.data(), *job.options.memory, err, metrics.native)) return false;
  } else {
    if (!job.output) return fail(err, errc::invalid_graph, job.id, "native export needs an owned graph");
    if (!save_native(*job.output, path.data(), *job.options.memory, err, metrics.native)) return false;
  }
  metrics.native_complete = true;
  const auto map_count = snprintf(path.data(), path.size(), "%s.sample-%llu.map", prefix,
                                  (unsigned long long)job.id);
  if (map_count < 0 || size_t(map_count) >= path.size())
    return fail(err, errc::overflow, 0, "sampling provenance path overflow");
  if (!save_provenance_map(job, seed, path.data(), direct, metrics.map, err)) return false;
  metrics.map_complete = true;
  return true;
}

// This proof export reads the STORED selection directly. No graph is emitted,
// no RNG runs again, and no source pointer is written to the file.
bool save_view_map(const sampling_job& job, uint64_t seed, const char* prefix, error& err) {
  if (!prefix) return true;
  if (!job.view || !job.view->usable())
    return fail(err, errc::invalid_graph, job.id, "sampling direct map needs a usable source view");
  const auto length = strlen(prefix);
  if (length > __SIZE_MAX__ - 96)
    return fail(err, errc::overflow, 0, "sampling view map path overflow");
  buffer<char> path{*job.options.memory, true};
  if (!path.resize(length + 96, err)) return false;
  const auto count = snprintf(path.data(), path.size(), "%s.sample-%llu.map", prefix,
                              (unsigned long long)job.id);
  if (count < 0 || size_t(count) >= path.size())
    return fail(err, errc::overflow, 0, "sampling view map path overflow");
  map_save_metrics metrics{};
  return save_provenance_map(job, seed, path.data(), true, metrics, err);
}

const char* output_mode(sampling_output_mode value) {
  switch (value) {
    case sampling_output_mode::owned: return "owned";
    case sampling_output_mode::source_view: return "source_view";
    case sampling_output_mode::view_materialized: return "view_materialized";
  }
  return "invalid";
}

void report_export(FILE* out, uint64_t id, const sample_export_metrics& metrics, bool complete = true) {
  char key[192]{};
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "sample_%llu_%s", (unsigned long long)id, field);
    integer(out, key, value);
  };
  auto time = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "sample_%llu_%s_seconds", (unsigned long long)id, field);
    seconds(out, key, value);
  };
  number("export_complete", complete);
  number("native_export_complete", metrics.native_complete);
  number("map_export_complete", metrics.map_complete);
  const auto& native = metrics.native;
#define NATIVE_EXPORT(field) number("native_export_" #field, native.field)
  NATIVE_EXPORT(nodes); NATIVE_EXPORT(edges); NATIVE_EXPORT(mutations); NATIVE_EXPORT(alleles);
  NATIVE_EXPORT(encoded_bytes); NATIVE_EXPORT(bytes_written); NATIVE_EXPORT(write_calls);
  NATIVE_EXPORT(buffer_bytes); NATIVE_EXPORT(scratch_charge_bytes); NATIVE_EXPORT(allocations);
  NATIVE_EXPORT(tracked_copy_bytes);
#undef NATIVE_EXPORT
  time("native_export", native.total_ns);
  const auto& map = metrics.map;
#define MAP_EXPORT(field) number("map_export_" #field, map.field)
  MAP_EXPORT(encoded_bytes); MAP_EXPORT(bytes_written); MAP_EXPORT(write_calls);
  MAP_EXPORT(buffer_bytes); MAP_EXPORT(scratch_charge_bytes); MAP_EXPORT(allocations);
  MAP_EXPORT(tracked_copy_bytes);
#undef MAP_EXPORT
  time("map_export", map.total_ns);
  time("export", metrics.total_ns);
}

void report_export_failure(FILE* out, uint64_t id, const error& err) {
  integer(out, "sampling_export_failed", 1);
  integer(out, "sampling_export_failed_job", id);
  char key[128]{};
  snprintf(key, sizeof(key), "sample_%llu_export_error_code", (unsigned long long)id);
  integer(out, key, unsigned(err.code));
  snprintf(key, sizeof(key), "sample_%llu_export_error_offset", (unsigned long long)id);
  integer(out, key, err.offset);
}

struct export_totals {
  uint64_t jobs{}, native_bytes{}, map_bytes{}, native_ns{}, map_ns{};
  void add(const sample_export_metrics& metrics) {
    ++jobs;
    native_bytes = sat_add(native_bytes, metrics.native.bytes_written);
    map_bytes = sat_add(map_bytes, metrics.map.bytes_written);
    native_ns = sat_add(native_ns, metrics.native.total_ns);
    map_ns = sat_add(map_ns, metrics.map.total_ns);
  }
  void report(FILE* out) const {
    integer(out, "sampling_native_exported_jobs", jobs);
    integer(out, "sampling_native_export_bytes", native_bytes);
    integer(out, "sampling_map_export_bytes", map_bytes);
    seconds(out, "native_export_seconds", native_ns);
    seconds(out, "map_export_seconds", map_ns);
  }
};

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
  const auto graph_geometry = job.output ? job.output->pool.metrics : graph_metrics{};
  const auto view_geometry = job.view ? job.view->pool_metrics() : graph_metrics{};
  number("planned_bytes", sat_add(graph_geometry.planned_bytes, view_geometry.planned_bytes));
  number("reserved_bytes", sat_add(graph_geometry.reserved_bytes, view_geometry.reserved_bytes));
  number("metadata_bytes", sat_add(graph_geometry.metadata_bytes, view_geometry.metadata_bytes));
  number("index_bytes", job.output ? job.output->genome_storage.index_bytes() : 0);
  number("virtual_arena_bytes", sat_add(graph_geometry.virtual_bytes, view_geometry.virtual_bytes));
  if (job.mode != sampling_output_mode::owned || job.consume) {
    const auto& consumer = job.consumer;
#define CONSUMER(field) number("consumer_" #field, consumer.field)
    CONSUMER(nodes); CONSUMER(edges); CONSUMER(leaves); CONSUMER(samples); CONSUMER(annotations);
    CONSUMER(mutations); CONSUMER(alleles); CONSUMER(text_bytes); CONSUMER(genome_entries); CONSUMER(signature);
#undef CONSUMER
    time("consumer", consumer.total_ns);
    number("view_nodes", job.view ? job.view->node_count() : 0);
    number("view_edges", job.view ? job.view->edge_count() : 0);
    number("view_mutations", job.view ? s.selected_mutations : 0);
    number("view_alleles", job.view ? s.selected_alleles : 0);
    number("view_planned_bytes", view_geometry.planned_bytes);
    number("view_reserved_bytes", view_geometry.reserved_bytes);
    number("view_metadata_bytes", view_geometry.metadata_bytes);
    number("view_index_bytes", 0); // Provenance/adjacency belongs to topology, not a genome index.
    number("view_virtual_bytes", view_geometry.virtual_bytes);
    number("view_owned_live_bytes", job.view_stage.owned_live_bytes);
    number("view_allocation_delta", job.view_stage.allocations);
    number("view_tracked_copy_delta_bytes", job.view_stage.copies);
    number("materialization_owned_live_bytes", job.materialization_stage.owned_live_bytes);
    number("materialization_allocation_delta", job.materialization_stage.allocations);
    number("materialization_tracked_copy_delta_bytes", job.materialization_stage.copies);
    const auto& materialization = job.materialization;
#define MATERIALIZATION(field) number("materialization_" #field, materialization.field)
    MATERIALIZATION(selected_nodes); MATERIALIZATION(selected_edges); MATERIALIZATION(selected_mutations);
    MATERIALIZATION(selected_alleles); MATERIALIZATION(clades); MATERIALIZATION(choice_groups);
    MATERIALIZATION(rng_draws); MATERIALIZATION(source_edges_examined); MATERIALIZATION(selection_signature);
    MATERIALIZATION(workspace_bytes); MATERIALIZATION(payload_copied_bytes);
#undef MATERIALIZATION
#define MATERIALIZATION_TIME(field) time("materialization_" #field, materialization.field##_ns)
    MATERIALIZATION_TIME(plan); MATERIALIZATION_TIME(emit); MATERIALIZATION_TIME(genome);
    MATERIALIZATION_TIME(finalize); MATERIALIZATION_TIME(total);
#undef MATERIALIZATION_TIME
    const auto& projection = job.projection_validation;
    number("projection_validation_nodes", projection.nodes);
    number("projection_validation_edges", projection.edges);
    number("projection_validation_clades", projection.clades);
    number("projection_validation_leaves", projection.leaves);
    number("projection_validation_genome_branch_visits", projection.genome.branch_visits);
    number("projection_validation_genome_leaf_visits", projection.genome.leaf_visits);
    number("projection_validation_genome_shared_subtrees_skipped", projection.genome.shared_subtrees_skipped);
    number("projection_validation_genome_shared_entries_skipped", projection.genome.shared_entries_skipped);
    time("projection_validation_semantics", projection.semantics_ns);
    time("projection_validation_embedding", projection.embedding_ns);
    time("projection_validation_total", projection.total_ns);
    number("materialized_graph_nodes", job.output ? job.output->nodes.size() : 0);
    number("materialized_graph_edges", job.output ? job.output->edges.size() : 0);
    number("materialized_graph_planned_bytes", graph_geometry.planned_bytes);
    number("materialized_graph_reserved_bytes", graph_geometry.reserved_bytes);
    number("materialized_graph_metadata_bytes", graph_geometry.metadata_bytes);
    number("materialized_graph_index_bytes", job.output ? job.output->genome_storage.index_bytes() : 0);
    number("materialized_graph_virtual_bytes", graph_geometry.virtual_bytes);
  }
}

void report_budget(FILE* out, const char* prefix, const sampling_budget_observation& budget) {
  char key[192]{};
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  number("limit_bytes", budget.limit); number("owned_live_bytes", budget.current);
  number("owned_peak_bytes", budget.peak); number("scratch_owned_peak_bytes", budget.scratch_peak);
  number("allocation_count", budget.allocations); number("tracked_copy_bytes", budget.copies);
}
sampling_budget_observation observe(const memory_budget& budget) {
  return {budget.limit(), budget.current(), budget.peak(), budget.scratch_peak(),
          budget.allocation_count(), budget.tracked_copy_bytes()};
}
void report_geometry(FILE* out, const char* prefix, const graph& graph) {
  char key[192]{};
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  number("nodes", graph.nodes.size()); number("edges", graph.edges.size());
  number("mutations", graph.mutations.size()); number("alleles", graph.alleles.size());
  number("planned_bytes", graph.pool.metrics.planned_bytes);
  number("reserved_bytes", graph.pool.metrics.reserved_bytes);
  number("metadata_bytes", graph.pool.metrics.metadata_bytes);
  number("index_bytes", graph.genome_storage.index_bytes());
  number("virtual_bytes", graph.pool.metrics.virtual_bytes);
}
const char* status(sampling_job_status value) {
  switch (value) {
    case sampling_job_status::pending: return "pending";
    case sampling_job_status::running: return "running";
    case sampling_job_status::succeeded: return "succeeded";
    case sampling_job_status::failed: return "failed";
    case sampling_job_status::cancelled: return "cancelled";
  }
  return "invalid";
}
void report_session_wave(FILE* out, const sampling_session_wave_record& record, uint64_t first_id) {
  char key[192]{}, prefix[96]{};
  snprintf(prefix, sizeof(prefix), "session_wave_%llu_", (unsigned long long)record.wave);
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  auto time = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s_seconds", prefix, field); seconds(out, key, value);
  };
  number("first_job", first_id); number("job_count", record.job_count);
  number("completed", record.completed); number("error_code", unsigned(record.problem.code));
  number("error_offset", record.problem.offset);
  number("aggregate_reserved_bytes", record.aggregate_admission_bytes);
  number("owned_live_bytes", record.owned_live_bytes);
  number("retained_virtual_bytes", record.retained_virtual_bytes);
#define BATCH(field) number(#field, record.batch.field)
  BATCH(workers_requested); BATCH(workers_used); BATCH(submitted); BATCH(succeeded);
  BATCH(failed); BATCH(cancelled); BATCH(queue_capacity); BATCH(queue_bytes); BATCH(stack_bytes);
  BATCH(frame_bytes); BATCH(scope_bytes); BATCH(control_bytes); BATCH(planned_bytes);
  BATCH(reserved_bytes); BATCH(metadata_bytes); BATCH(index_bytes); BATCH(virtual_bytes);
#undef BATCH
  time("retirement", record.retirement_ns); time("dispatch", record.dispatch_ns);
  time("total", record.total_ns); time("prepare", record.batch.prepare_ns);
  time("batch", record.batch.batch_ns);
}
void report_session_job(FILE* out, const sampling_session_job_record& record,
                        uint64_t export_allocations, uint64_t export_copies) {
  char key[192]{}, prefix[96]{};
  snprintf(prefix, sizeof(prefix), "sample_%llu_", (unsigned long long)record.id);
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  snprintf(key, sizeof(key), "%sstatus", prefix); fprintf(out, "%s\t%s\n", key, status(record.status));
  number("wave", record.wave); number("slot", record.slot);
  number("error_code", unsigned(record.problem.code)); number("error_offset", record.problem.offset);
  number("allocation_delta", record.allocation_delta);
  number("tracked_copy_delta_bytes", record.copy_delta);
  number("export_allocation_delta", export_allocations);
  number("export_tracked_copy_delta_bytes", export_copies);
  snprintf(prefix, sizeof(prefix), "sample_%llu_kernel_", (unsigned long long)record.id);
  report_budget(out, prefix, record.budget);
}

int run_sampling_session(const char* path, const char* format, const char* reference_path,
                          const load_options& options, const input_limits& limits,
                          memory_budget& memory, const sampling_run_options& run, bool dump) {
  error err{};
  auto failed = [&] {
    fprintf(stderr, "ogi-phylo sampling session: %s (code %u, offset %llu)\n", err.message,
            unsigned(err.code), (unsigned long long)err.offset);
    return 1;
  };
  uint64_t total_jobs{};
  if (!run.count || run.count > 64 || !run.waves || run.waves > 64 || !run.job_bytes ||
      !run.workers || run.workers > 64 || !checked_mul(run.count, run.waves, total_jobs) ||
      total_jobs > 4096 || run.start > __UINT64_MAX__ - (total_jobs - 1) ||
      (run.materialize && !run.view) || (run.view_map_prefix && !run.view) ||
      (run.view_save_prefix && (!run.view || run.materialize || run.save_prefix || dump)) ||
      (run.save_prefix && !*run.save_prefix) ||
      (run.view_save_prefix && !*run.view_save_prefix) ||
      (run.view_map_prefix && !*run.view_map_prefix) ||
      (run.view && !run.materialize && (run.save_prefix || dump)) ||
      (run.view_map_prefix && run.save_prefix && !strcmp(run.view_map_prefix, run.save_prefix)) ||
      (run.view_map_prefix && run.view_save_prefix && !strcmp(run.view_map_prefix, run.view_save_prefix)) ||
      (dump && total_jobs != 1)) {
    fail(err, errc::unsupported, 0, "sampling session needs bounded waves/slots, positive quotas and valid IDs");
    return failed();
  }
  const auto started = clock_ns();
  input_source input{}, reference_input{};
  buffer<uint8_t> reference{memory}; graph source{};
  if (!input.open(path, limits, memory, err)) return failed();
  if (reference_path && (!reference_input.open(reference_path, limits, memory, err) ||
                         !reference_bytes(reference_input.view(), reference, err))) return failed();
  const auto input_done = clock_ns();
  const bool loaded = !strcmp(format, "native") ? load_native(input.view(), options, source, err) :
    load_usher(input.view(), {reference.data(), reference.size(), 0}, options, source, err);
  if (!loaded || !finalize_graph(source, options, err)) return failed();
  const auto load_done = clock_ns();
  sampling_session_options requested{};
  requested.graphs = options; requested.batch.memory = &memory;
  requested.batch.workers = run.workers; requested.batch.aggregate_owned_bytes = memory.limit();
  requested.width = run.count; requested.waves = run.waves;
  requested.start = run.start; requested.seed = run.seed; requested.job_bytes = run.job_bytes;
  requested.mode = !run.view ? sampling_output_mode::owned : run.materialize ?
    sampling_output_mode::view_materialized : sampling_output_mode::source_view;
  requested.consume = run.consume || run.view;
  sampling_session session{};
  if (!session.initialize(source, requested, err)) return failed();
  const auto source_done = clock_ns();
  FILE* out = dump ? stderr : stdout;
  fprintf(out, "metric\tvalue\noperation\tsampling_session\nformat\t%s\nstorage\t%s\ngenomes\t%s\n",
          format, options.storage == storage_backend::chain ? "chain" : "cdra",
          options.genomes == genome_mode::shared ? "shared" : "copied");
  if (run.view || run.consume) {
    fprintf(out, "sampling_output_mode\t%s\n", output_mode(requested.mode));
    integer(out, "sampling_consumer_enabled", requested.consume);
  }
  uint64_t output_nodes{}, output_edges{}, output_leaves{}, baseline_leaves{};
  uint64_t wave_total_ns{}, batch_total_ns{}, export_ns{}, exported_jobs{}, exported_view_maps{};
  const auto* pair_prefix = run.view_save_prefix ? run.view_save_prefix : run.save_prefix;
  export_totals exports{};
  for (uint64_t wave = 0; wave < run.waves; ++wave) {
    const bool ok = session.run_wave(err); const auto wave_error = err;
    size_t wave_count{}, job_count{}, history_count{};
    const auto* waves = session.wave_journal(wave_count);
    const auto* jobs = session.last_wave(job_count);
    const auto* history = session.job_journal(history_count);
    if (!wave_count || waves[wave_count - 1].wave != wave ||
        waves[wave_count - 1].job_begin > history_count ||
        job_count > history_count - waves[wave_count - 1].job_begin) {
      fail(err, errc::invalid_graph, wave, "sampling session wave history is incomplete"); return failed();
    }
    const auto& record = waves[wave_count - 1];
    wave_total_ns = sat_add(wave_total_ns, record.total_ns);
    batch_total_ns = sat_add(batch_total_ns, record.batch.batch_ns);
    report_session_wave(out, record, run.start + wave * run.count);
    uint64_t wave_export_ns{};
    for (size_t slot = 0; slot < job_count; ++slot) {
      const auto& job = jobs[slot];
      const auto& historical = history[record.job_begin + slot];
      uint64_t export_allocations{}, export_copies{};
      sample_export_metrics exported{};
      if (ok && (pair_prefix || run.view_map_prefix)) {
        const auto allocations = job.options.memory->allocation_count();
        const auto copies = job.options.memory->tracked_copy_bytes();
        const auto export_started = clock_ns();
        const bool exported_ok = save_sample(job, run.seed, pair_prefix, err, exported) &&
          save_view_map(job, run.seed, run.view_map_prefix, err);
        wave_export_ns = sat_add(wave_export_ns, clock_ns() - export_started);
        export_allocations = job.options.memory->allocation_count() - allocations;
        export_copies = job.options.memory->tracked_copy_bytes() - copies;
        if (!exported_ok) {
          report_job(out, job);
          if (pair_prefix) report_export(out, job.id, exported, false);
          // Kernel success and export failure are separate outcomes. Keep the
          // successful joined job history and actual caller export deltas.
          report_session_job(out, historical, export_allocations, export_copies);
          report_export_failure(out, job.id, err);
          return failed();
        }
        if (pair_prefix) { ++exported_jobs; exports.add(exported); }
        if (run.view_map_prefix) ++exported_view_maps;
      }
      if (job.options.memory) report_job(out, job);
      if (ok && pair_prefix) report_export(out, job.id, exported);
      report_session_job(out, historical, export_allocations, export_copies);
      if (job.status == sampling_job_status::succeeded) {
        output_nodes = sat_add(output_nodes, job.view ? job.view->node_count() : job.output->nodes.size());
        output_edges = sat_add(output_edges, job.view ? job.view->edge_count() : job.output->edges.size());
        output_leaves = sat_add(output_leaves, job.validation.leaves);
        if (!wave && !slot) baseline_leaves = job.validation.leaves;
      }
    }
    char key[128]{};
    snprintf(key, sizeof(key), "session_wave_%llu_export_seconds", (unsigned long long)wave);
    seconds(out, key, wave_export_ns); export_ns = sat_add(export_ns, wave_export_ns);
    if (!ok) { err = wave_error; return failed(); }
  }
  const auto m = session.metrics();
  size_t retained_count{}; const auto* retained = session.last_wave(retained_count);
  uint64_t retained_nodes{}, retained_edges{}, retained_leaves{};
  for (size_t slot = 0; slot < retained_count; ++slot) {
    const auto& job = retained[slot];
    retained_nodes = sat_add(retained_nodes, job.view ? job.view->node_count() : job.output->nodes.size());
    retained_edges = sat_add(retained_edges, job.view ? job.view->edge_count() : job.output->edges.size());
    retained_leaves = sat_add(retained_leaves, retained[slot].validation.leaves);
  }
  const auto done = clock_ns();
  const auto partition = sat_add(source_done - started, sat_add(wave_total_ns, export_ns));
  if (partition > done - started) {
    fail(err, errc::invalid_graph, 0, "sampling session disjoint phases exceed total wall time"); return failed();
  }
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage)) { fail(err, errc::io, 0, "getrusage failed"); return failed(); }
  integer(out, "sampling_seed", run.seed); integer(out, "sampling_start", run.start);
  integer(out, "sampling_count", total_jobs); integer(out, "sampling_job_budget_bytes", run.job_bytes);
  integer(out, "sampling_aggregate_budget_bytes", memory.limit());
  integer(out, "workers_requested", options.workers); integer(out, "workers_used", source.metrics.workers_used);
  integer(out, "sample_workers_requested", m.executor.workers_requested);
  integer(out, "sample_workers_used", m.executor.workers_used);
  integer(out, "sampling_submitted", m.evaluated_jobs); integer(out, "sampling_succeeded", m.succeeded);
  integer(out, "sampling_failed", m.failed); integer(out, "sampling_cancelled", m.cancelled);
  integer(out, "baseline_nodes", source.nodes.size()); integer(out, "baseline_edges", source.edges.size());
  integer(out, "baseline_leaves", baseline_leaves); integer(out, "sampling_output_totals_are_summed", 1);
  integer(out, "sampling_output_totals_include_retired", 1);
  integer(out, "nodes", output_nodes); integer(out, "edges", output_edges); integer(out, "leaves", output_leaves);
  integer(out, "sampling_retained_nodes", retained_nodes); integer(out, "sampling_retained_edges", retained_edges);
  integer(out, "sampling_retained_leaves", retained_leaves); integer(out, "sampling_exported_jobs", exported_jobs);
  if (pair_prefix) exports.report(out);
  if (run.view || run.consume) integer(out, "sampling_view_maps_exported", exported_view_maps);
  integer(out, "source_payload_copied_bytes", source.metrics.copied_bytes);
  integer(out, "session_waves", run.waves); integer(out, "session_width", run.count);
  integer(out, "session_jobs", total_jobs); integer(out, "session_job_start", run.start);
  integer(out, "session_budget_history_is_cumulative", 1);
  integer(out, "session_job_journal_precedes_exports", 1);
#define SESSION(field) integer(out, "session_" #field, m.field)
  SESSION(attempted_waves); SESSION(completed_waves); SESSION(evaluated_jobs); SESSION(succeeded);
  SESSION(failed); SESSION(cancelled); SESSION(source_preparations); SESSION(executor_preparations);
  SESSION(owned_live_bytes); SESSION(owned_peak_upper_bound_bytes); SESSION(scratch_peak_upper_bound_bytes);
  SESSION(allocation_count); SESSION(tracked_copy_bytes); SESSION(aggregate_admission_bytes);
  SESSION(retained_virtual_bytes); SESSION(retained_index_bytes); SESSION(acquired_planned_bytes);
  SESSION(acquired_reserved_bytes); SESSION(acquired_metadata_bytes); SESSION(acquired_index_bytes);
  SESSION(acquired_virtual_bytes); SESSION(virtual_peak_upper_bound_bytes); SESSION(runtime_virtual_bytes);
#undef SESSION
  integer(out, "aggregate_reserved_bytes", m.aggregate_admission_bytes);
  integer(out, "owned_live_bytes", m.owned_live_bytes);
  integer(out, "owned_peak_upper_bound_bytes", m.owned_peak_upper_bound_bytes);
  integer(out, "scratch_peak_upper_bound_bytes", m.scratch_peak_upper_bound_bytes);
  integer(out, "allocation_count", m.allocation_count); integer(out, "tracked_copy_bytes", m.tracked_copy_bytes);
  integer(out, "planned_bytes", m.acquired_planned_bytes); integer(out, "reserved_bytes", m.acquired_reserved_bytes);
  integer(out, "metadata_bytes", m.acquired_metadata_bytes); integer(out, "index_bytes", m.retained_index_bytes);
  integer(out, "acquired_index_bytes", m.acquired_index_bytes);
  integer(out, "virtual_arena_bytes", m.retained_virtual_bytes);
  integer(out, "acquired_virtual_arena_bytes", m.acquired_virtual_bytes);
  integer(out, "virtual_arena_peak_upper_bound_bytes", m.virtual_peak_upper_bound_bytes);
  integer(out, "sampling_queue_capacity", m.executor.queue_capacity);
  integer(out, "sampling_queue_bytes", m.executor.queue_bytes); integer(out, "sampling_stack_bytes", m.executor.stack_bytes);
  integer(out, "sampling_frame_bytes", m.executor.frame_bytes); integer(out, "sampling_scope_bytes", m.executor.scope_bytes);
  integer(out, "sampling_control_bytes", m.executor.control_bytes);
  integer(out, "source_bytes", input.metrics().source_bytes); integer(out, "decoded_bytes", input.metrics().decoded_bytes);
  integer(out, "spool_bytes", input.metrics().spool_bytes); integer(out, "mapped_input_bytes", input.metrics().mapped_bytes);
  integer(out, "max_rss_kib", uint64_t(usage.ru_maxrss));
  seconds(out, "input_seconds", input_done - started); seconds(out, "load_seconds", load_done - input_done);
  seconds(out, "source_stage_seconds", source_done - started);
  seconds(out, "session_initialize_seconds", m.initialize_ns);
  seconds(out, "sampling_source_prepare_seconds", m.source_prepare_ns);
  seconds(out, "sampling_executor_prepare_seconds", m.executor_prepare_ns);
  seconds(out, "sampling_batch_seconds", batch_total_ns); seconds(out, "sampling_dispatch_seconds", m.dispatch_ns);
  seconds(out, "session_waves_seconds", wave_total_ns); seconds(out, "session_retirement_seconds", m.retirement_ns);
  seconds(out, "export_seconds", export_ns); seconds(out, "controller_seconds", done - started - partition);
  seconds(out, "total_seconds", done - started);
  report_budget(out, "session_controller_", observe(memory));
  report_budget(out, "session_preparation_", m.preparation_budget);
  for (size_t slot = 0; slot < retained_count; ++slot) {
    char prefix[96]{};
    snprintf(prefix, sizeof(prefix), "session_slot_%llu_", (unsigned long long)slot);
    report_budget(out, prefix, session.graph_budget(slot));
  }
  report_geometry(out, "source_graph_", source);
  if (dump && !dump_graph(*retained[0].output, STDOUT_FILENO, err)) return failed();
  return ferror(out) ? 1 : 0;
}

}  // namespace

int run_sampling(const char* path, const char* format, const char* reference_path,
                 const load_options& options, const input_limits& limits,
                 memory_budget& memory, const sampling_run_options& run, bool dump) {
  if (run.session || run.view) return run_sampling_session(path, format, reference_path, options, limits, memory, run, dump);
  error err{};
  auto failed = [&] {
    fprintf(stderr, "ogi-phylo sampling: %s (code %u, offset %llu)\n", err.message,
            unsigned(err.code), (unsigned long long)err.offset);
    return 1;
  };
  if (!run.count || run.count > __SIZE_MAX__ || !run.job_bytes || !run.workers || run.workers > 64 ||
      run.materialize || run.view_save_prefix || run.view_map_prefix ||
      (run.save_prefix && !*run.save_prefix) ||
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

  // Only native-pair callers retain these observations until the existing
  // report pass. They are planned, budgeted controller records, not payload.
  buffer<sample_export_metrics> export_records{memory, true};
  if (run.save_prefix && !export_records.resize(size_t(run.count), err)) return failed();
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
    jobs[i] = {.id = run.start + i, .output = &owner.values[i].output, .options = job_options,
      .consume = run.consume};
  }
  sampling_batch_options batch_options{};
  batch_options.memory = &memory;
  batch_options.workers = run.workers;
  batch_options.aggregate_owned_bytes = memory.limit();
  sampling_batch_metrics batch{};
  if (!sample_batch(sampler, run.seed, jobs.data(), jobs.size(), batch_options, batch, err)) return failed();
  const auto batch_done = clock_ns();
  export_totals exports{};
  if (run.save_prefix) for (size_t i = 0; i < jobs.size(); ++i) {
    const auto allocations = jobs[i].options.memory->allocation_count();
    const auto copies = jobs[i].options.memory->tracked_copy_bytes();
    if (!save_sample(jobs[i], run.seed, run.save_prefix, err, export_records[i])) {
      FILE* out = dump ? stderr : stdout;
      fprintf(out, "metric\tvalue\noperation\tsampling\n");
      report_job(out, jobs[i]);
      report_export(out, jobs[i].id, export_records[i], false);
      report_export_failure(out, jobs[i].id, err);
      char key[128]{};
      snprintf(key, sizeof(key), "sample_%llu_export_allocation_delta", (unsigned long long)jobs[i].id);
      integer(out, key, jobs[i].options.memory->allocation_count() - allocations);
      snprintf(key, sizeof(key), "sample_%llu_export_tracked_copy_delta_bytes", (unsigned long long)jobs[i].id);
      integer(out, key, jobs[i].options.memory->tracked_copy_bytes() - copies);
      return failed();
    }
    exports.add(export_records[i]);
  }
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
  if (run.consume) {
    fprintf(out, "sampling_output_mode\towned\n"); integer(out, "sampling_consumer_enabled", 1);
    integer(out, "sampling_view_maps_exported", 0);
  }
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
  if (run.save_prefix) exports.report(out);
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
  for (size_t i = 0; i < jobs.size(); ++i) {
    report_job(out, jobs[i]);
    if (run.save_prefix) report_export(out, jobs[i].id, export_records[i]);
  }
  if (dump && !dump_graph(owner.values[0].output, STDOUT_FILENO, err)) return failed();
  return ferror(out) ? 1 : 0;
}
