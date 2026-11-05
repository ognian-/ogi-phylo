#include "fitch_cli.hpp"

#include <ogi_phylo/save_native.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/owned_object_array.hpp>
#include <ogi/format.hpp>
#include <ogi/io/owned_buffered_fd_sink.hpp>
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
  graph source{};
  tree_fitch owner{};
  memory_budget memory;
  graph output{};
  explicit owned_job(uint64_t limit) noexcept : memory{limit} {}
};
struct owner_allocation {
  memory_budget& memory;error& problem;
  ogi::byte_callback_allocator provider() noexcept {
    return {this,[](void* context,size_t bytes) noexcept -> void* {
      auto& source=*static_cast<owner_allocation*>(context);
      return source.memory.allocate(bytes,source.problem);
    },[](void* context,void* memory) noexcept {
      static_cast<owner_allocation*>(context)->memory.deallocate(memory);
    }};
  }
};
using job_owner=ogi::owned_object_array<owned_job>;

class map_writer {
  buffer<uint8_t> bytes_;
  ogi::io::owned_buffered_fd_sink sink_{};
  error& err_;
 public:
  map_writer(memory_budget& memory, error& err) : bytes_{memory, true}, err_{err} {}
  bool open(const char* path) {
    if (!bytes_.resize(65536, err_)) return false;
    if (sink_.open_exclusive(path)) return fail(err_, errc::io, 0, "cannot exclusively create Fitch provenance map");
    return !sink_.bind_buffer({bytes_.data(), bytes_.size()}) ||
      fail(err_, errc::io, 0, "Fitch provenance map write failed");
  }
  bool flush() {
    return !sink_.flush() || fail(err_, errc::io, 0, "Fitch provenance map write failed");
  }
  bool byte(uint8_t value) {
    return !sink_.byte(value) || fail(err_, errc::io, 0, "Fitch provenance map write failed");
  }
  bool integer(uint64_t value) {
    for (unsigned shift = 0; shift < 64; shift += 8)
      if (!byte(uint8_t(value >> shift))) return false;
    return true;
  }
  bool finish() {
    return !sink_.finish()||fail(err_,errc::io,0,
      sink_.error_operation()==ogi::io::owned_buffered_fd_operation::close?
        "Fitch provenance map close failed":"Fitch provenance map write failed");
  }
};

bool save_output(const fitch_job& job, const char* prefix, error& err) {
  if (!prefix) return true;
  const auto length = strlen(prefix);
  if (length > __SIZE_MAX__ - 96)
    return fail(err, errc::overflow, 0, "Fitch output path overflow");
  buffer<char> path{*job.options.memory, true};
  if (!path.resize(length + 96, err)) return false;
  char digits[20]{};
  const auto used = ogi::try_format_decimal_u64(digits, sizeof(digits), job.id);
  if (!used) return fail(err, errc::overflow, 0, "Fitch output path overflow");
  const ogi::string_view fragments[]{{prefix, length}, {".fitch-", 7}, {digits, *used}, {".pb", 3}};
  if (!ogi::try_build_c_string(path.data(), path.size(), fragments, 4))
    return fail(err, errc::overflow, 0, "Fitch output path overflow");
  if (!save_native(*job.output, path.data(), *job.options.memory, err)) return false;
  const ogi::string_view map_fragments[]{{prefix, length}, {".fitch-", 7}, {digits, *used}, {".map", 4}};
  if (!ogi::try_build_c_string(path.data(), path.size(), map_fragments, 4))
    return fail(err, errc::overflow, 0, "Fitch provenance path overflow");
  const auto& source = *job.owner->source();
  const auto& output = *job.output;
  map_writer out{*job.options.memory, err};
  if (!out.open(path.data())) return false;
  const uint8_t magic[] = {'O', 'G', 'I', 'F', 'M', 'A', 'P', '1'};
  for (const auto ch : magic) if (!out.byte(ch)) return false;
  if (!out.integer(job.id) || !out.integer(source.nodes.size()) || !out.integer(source.edges.size()) ||
      !out.integer(output.nodes.size()) || !out.integer(output.edges.size())) return false;
  // The verified Fitch contract preserves RUNTIME order. Archival source_id
  // may be negative or aliased and is deliberately not this mapping.
  for (uint64_t i = 0; i < output.nodes.size(); ++i) if (!out.integer(i)) return false;
  for (uint64_t i = 0; i < output.edges.size(); ++i) if (!out.integer(i)) return false;
  return out.finish();
}

void report_job(FILE* out, const fitch_job& job) {
  char key[160]{};
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "fitch_%llu_%s", (unsigned long long)job.id, field);
    integer(out, key, value);
  };
  auto time = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "fitch_%llu_%s_seconds", (unsigned long long)job.id, field);
    seconds(out, key, value);
  };
  number("source_mutations", job.owner->source()->mutations.size());
  number("source_alleles", job.owner->source()->alleles.size());
  const auto& m = job.reassignment;
#define FITCH_NUMBER(field) number(#field, m.field)
  FITCH_NUMBER(nodes); FITCH_NUMBER(edges); FITCH_NUMBER(leaves); FITCH_NUMBER(active_sites);
  FITCH_NUMBER(tiles); FITCH_NUMBER(dp_passes); FITCH_NUMBER(node_site_cells);
  FITCH_NUMBER(edge_site_cells); FITCH_NUMBER(leaf_lookups); FITCH_NUMBER(source_score);
  FITCH_NUMBER(source_ua_score); FITCH_NUMBER(score); FITCH_NUMBER(ua_score);
  FITCH_NUMBER(mutations); FITCH_NUMBER(alleles); FITCH_NUMBER(workspace_bytes);
  FITCH_NUMBER(payload_copied_bytes);
#undef FITCH_NUMBER
  number("genome_branch_visits", m.genome.branch_visits);
  number("genome_leaf_visits", m.genome.leaf_visits);
  number("genome_shared_subtrees_skipped", m.genome.shared_subtrees_skipped);
  number("genome_shared_entries_skipped", m.genome.shared_entries_skipped);
#define FITCH_TIME(field) time(#field, m.field##_ns)
  FITCH_TIME(discovery); FITCH_TIME(count); FITCH_TIME(emit); FITCH_TIME(finalize); FITCH_TIME(total);
#undef FITCH_TIME
  const auto& v = job.validation;
#define VALIDATION_NUMBER(field) number("validation_" #field, v.field)
  VALIDATION_NUMBER(nodes); VALIDATION_NUMBER(edges); VALIDATION_NUMBER(leaves);
  VALIDATION_NUMBER(active_sites); VALIDATION_NUMBER(score); VALIDATION_NUMBER(ua_score);
  VALIDATION_NUMBER(tiles); VALIDATION_NUMBER(node_site_cells); VALIDATION_NUMBER(edge_site_cells);
  VALIDATION_NUMBER(workspace_bytes);
#undef VALIDATION_NUMBER
  number("validation_genome_branch_visits", v.genome.branch_visits);
  number("validation_genome_leaf_visits", v.genome.leaf_visits);
  number("validation_genome_shared_subtrees_skipped", v.genome.shared_subtrees_skipped);
  number("validation_genome_shared_entries_skipped", v.genome.shared_entries_skipped);
  time("validation_semantics", v.semantics_ns); time("validation_policy", v.policy_ns);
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

int run_fitch(char* const* paths, int count, const char* format, const char* reference_path,
              const load_options& options, const input_limits& limits,
              memory_budget& memory, const fitch_run_options& run, bool dump) {
  error err{};
  auto failed = [&] {
    fprintf(stderr, "ogi-phylo Fitch: %s (code %u, offset %llu)\n", err.message,
            unsigned(err.code), (unsigned long long)err.offset);
    return 1;
  };
  if (!paths || count <= 0 || !run.job_bytes || !run.workers || run.workers > 64 ||
      !run.algorithm.tile_sites || (dump && count != 1)) {
    fail(err, errc::unsupported, 0, "Fitch needs tree inputs, positive tile/budget, 1..64 workers and single-output dump");
    return failed();
  }
  const auto started = clock_ns();
  uint64_t owned_record_bytes{}, work_record_bytes{}, private_limits{}, minimum_admission{};
  if (!checked_mul(uint64_t(count), sizeof(owned_job), owned_record_bytes) ||
      !checked_add(owned_record_bytes, alignof(owned_job) - 1, owned_record_bytes) ||
      owned_record_bytes > __SIZE_MAX__ ||
      !checked_mul(uint64_t(count), sizeof(fitch_job), work_record_bytes) || work_record_bytes > __SIZE_MAX__ ||
      !checked_mul(uint64_t(count), run.job_bytes, private_limits) ||
      !checked_add(private_limits, memory.current(), minimum_admission)) {
    fail(err, errc::overflow, 0, "Fitch work-record size overflow"); return failed();
  }
  if (minimum_admission > memory.limit()) {
    fail(err, errc::resource_limit, 0, "Fitch private quotas exceed aggregate owned-memory cap"); return failed();
  }
  owner_allocation allocation{memory,err};job_owner owner;
  if (!owner.try_allocate(size_t(count),allocation.provider())) {
    if (err.code==errc::none) fail(err,errc::overflow,0,"Fitch work-record size overflow");
    return failed();
  }
  for (size_t i = 0; i < size_t(count); ++i)
    if (!owner.try_emplace_back(run.job_bytes)) {
      fail(err,errc::overflow,0,"Fitch work-record size overflow");return failed();
    }
  buffer<fitch_job> jobs{memory};
  if (!jobs.resize(size_t(count), err)) return failed();
  uint64_t input_ns{}, load_ns{}, prepare_ns{};
  uint64_t source_bytes{}, decoded_bytes{}, spool_bytes{}, mapped_peak{}, codec_peak{};
  uint64_t source_nodes{}, source_edges{}, source_leaves{}, source_payload{};
  uint64_t source_mutations{}, source_alleles{};
  uint32_t decoder_workers_used{1};
  buffer<uint8_t> reference{memory};
  if (reference_path) {
    const auto stage = clock_ns();
    input_source input{};
    if (!input.open(reference_path, limits, memory, err) ||
        !reference_bytes(input.view(), reference, err)) return failed();
    input_ns = sat_add(input_ns, clock_ns() - stage);
  }
  for (size_t i = 0; i < size_t(count); ++i) {
    input_source input{};
    const auto input_started = clock_ns();
    if (!input.open(paths[i], limits, memory, err)) return failed();
    const auto input_done = clock_ns();
    input_ns = sat_add(input_ns, input_done - input_started);
    auto& record = owner.data()[i];
    const auto loaded = !strcmp(format, "native") ? load_native(input.view(), options, record.source, err) :
      load_usher(input.view(), {reference.data(), reference.size(), 0}, options, record.source, err);
    if (!loaded || !finalize_graph(record.source, options, err)) return failed();
    const auto load_done = clock_ns();
    load_ns = sat_add(load_ns, load_done - input_done);
    if (!record.owner.initialize(record.source, options, err)) return failed();
    prepare_ns = sat_add(prepare_ns, clock_ns() - load_done);
    source_bytes = sat_add(source_bytes, input.metrics().source_bytes);
    decoded_bytes = sat_add(decoded_bytes, input.metrics().decoded_bytes);
    spool_bytes = sat_add(spool_bytes, input.metrics().spool_bytes);
    if (input.metrics().mapped_bytes > mapped_peak) mapped_peak = input.metrics().mapped_bytes;
    if (input.metrics().codec_peak_bytes > codec_peak) codec_peak = input.metrics().codec_peak_bytes;
    source_nodes = sat_add(source_nodes, record.source.nodes.size());
    source_edges = sat_add(source_edges, record.source.edges.size());
    source_payload = sat_add(source_payload, record.source.metrics.copied_bytes);
    source_mutations = sat_add(source_mutations, record.source.mutations.size());
    source_alleles = sat_add(source_alleles, record.source.alleles.size());
    for (uint64_t n = 0; n < record.source.nodes.size(); ++n)
      if (record.source.nodes[n].kind == node_kind::leaf) source_leaves = sat_add(source_leaves, 1);
    if (record.source.metrics.workers_used > decoder_workers_used)
      decoder_workers_used = record.source.metrics.workers_used;
    auto job_options = options; job_options.memory = &record.memory;
    jobs[i] = {.id = i, .owner = &record.owner, .output = &record.output,
                .options = job_options, .algorithm = run.algorithm};
  }
  const auto source_done = clock_ns();
  fitch_batch_options batch_options{};
  batch_options.memory = &memory;
  batch_options.workers = run.workers;
  batch_options.aggregate_owned_bytes = memory.limit();
  fitch_batch_metrics batch{};
  if (!fitch_batch(jobs.data(), jobs.size(), batch_options, batch, err)) return failed();
  const auto batch_done = clock_ns();
  for (size_t i = 0; i < jobs.size(); ++i)
    if (!save_output(jobs[i], run.save_prefix, err)) return failed();
  uint64_t output_nodes{}, output_edges{}, output_leaves{}, source_score{}, score{}, ua_score{};
  for (size_t i = 0; i < jobs.size(); ++i) {
    output_nodes = sat_add(output_nodes, jobs[i].validation.nodes);
    output_edges = sat_add(output_edges, jobs[i].validation.edges);
    output_leaves = sat_add(output_leaves, jobs[i].validation.leaves);
    source_score = sat_add(source_score, jobs[i].reassignment.source_score);
    score = sat_add(score, jobs[i].reassignment.score);
    ua_score = sat_add(ua_score, jobs[i].reassignment.ua_score);
  }
  const auto done = clock_ns();
  // Exports can update private allocation/copy/peak ledgers after batch return.
  // Do not add payload observations again to the budget's tracked-copy sum.
  uint64_t owned_live = memory.current(), owned_peak = memory.peak();
  uint64_t scratch_peak = memory.scratch_peak(), allocations = memory.allocation_count();
  uint64_t copies = memory.tracked_copy_bytes();
  for (size_t i = 0; i < jobs.size(); ++i) {
    const auto& budget = owner.data()[i].memory;
    owned_live = sat_add(owned_live, budget.current());
    owned_peak = sat_add(owned_peak, budget.peak());
    scratch_peak = sat_add(scratch_peak, budget.scratch_peak());
    allocations = sat_add(allocations, budget.allocation_count());
    copies = sat_add(copies, budget.tracked_copy_bytes());
  }
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage)) { fail(err, errc::io, 0, "getrusage failed"); return failed(); }
  FILE* out = dump ? stderr : stdout;
  fprintf(out, "metric\tvalue\noperation\tfitch\nformat\t%s\nstorage\t%s\ngenomes\t%s\n",
          format, options.storage == storage_backend::chain ? "chain" : "cdra",
          options.genomes == genome_mode::shared ? "shared" : "copied");
  integer(out, "fitch_inputs", uint64_t(count)); integer(out, "fitch_job_budget_bytes", run.job_bytes);
  integer(out, "fitch_aggregate_budget_bytes", memory.limit());
  integer(out, "fitch_tile_sites", run.algorithm.tile_sites);
  integer(out, "fitch_max_active_sites", run.algorithm.max_active_sites);
  integer(out, "fitch_max_node_site_work", run.algorithm.max_node_site_work);
  integer(out, "workers_requested", options.workers); integer(out, "workers_used", decoder_workers_used);
  integer(out, "fitch_workers_requested", batch.workers_requested);
  integer(out, "fitch_workers_used", batch.workers_used);
  integer(out, "fitch_submitted", batch.submitted); integer(out, "fitch_succeeded", batch.succeeded);
  integer(out, "fitch_failed", batch.failed); integer(out, "fitch_cancelled", batch.cancelled);
  integer(out, "baseline_nodes", source_nodes); integer(out, "baseline_edges", source_edges);
  integer(out, "baseline_leaves", source_leaves); integer(out, "fitch_output_totals_are_summed", 1);
  integer(out, "source_mutations", source_mutations); integer(out, "source_alleles", source_alleles);
  integer(out, "nodes", output_nodes); integer(out, "edges", output_edges); integer(out, "leaves", output_leaves);
  integer(out, "fitch_source_score", source_score); integer(out, "fitch_score", score);
  integer(out, "fitch_ua_score", ua_score);
  integer(out, "source_payload_copied_bytes", source_payload);
  integer(out, "aggregate_reserved_bytes", batch.aggregate_reserved_bytes);
  integer(out, "owned_live_bytes", owned_live); integer(out, "owned_peak_upper_bound_bytes", owned_peak);
  integer(out, "scratch_peak_upper_bound_bytes", scratch_peak);
  integer(out, "allocation_count", allocations); integer(out, "tracked_copy_bytes", copies);
  integer(out, "planned_bytes", batch.planned_bytes); integer(out, "reserved_bytes", batch.reserved_bytes);
  integer(out, "metadata_bytes", batch.metadata_bytes); integer(out, "index_bytes", batch.index_bytes);
  integer(out, "virtual_arena_bytes", batch.virtual_bytes);
  integer(out, "fitch_queue_capacity", batch.queue_capacity); integer(out, "fitch_queue_bytes", batch.queue_bytes);
  integer(out, "fitch_stack_bytes", batch.stack_bytes); integer(out, "fitch_frame_bytes", batch.frame_bytes);
  integer(out, "fitch_scope_bytes", batch.scope_bytes); integer(out, "fitch_control_bytes", batch.control_bytes);
  integer(out, "source_bytes", source_bytes); integer(out, "decoded_bytes", decoded_bytes);
  integer(out, "spool_bytes", spool_bytes); integer(out, "mapped_input_bytes", mapped_peak);
  integer(out, "codec_peak_bytes", codec_peak); integer(out, "max_rss_kib", uint64_t(usage.ru_maxrss));
  seconds(out, "input_seconds", input_ns); seconds(out, "load_seconds", load_ns);
  seconds(out, "fitch_source_prepare_seconds", prepare_ns);
  seconds(out, "fitch_source_stage_seconds", source_done - started);
  seconds(out, "fitch_executor_prepare_seconds", batch.prepare_ns);
  seconds(out, "fitch_batch_seconds", batch.batch_ns);
  seconds(out, "fitch_dispatch_seconds", batch_done - source_done);
  seconds(out, "export_seconds", done - batch_done); seconds(out, "total_seconds", done - started);
  for (size_t i = 0; i < jobs.size(); ++i) report_job(out, jobs[i]);
  if (dump && !dump_graph(owner.data()[0].output, STDOUT_FILENO, err)) return failed();
  return ferror(out) ? 1 : 0;
}
