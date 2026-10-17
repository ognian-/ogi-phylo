#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>
#include <sys/resource.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
bool number(const char* input, uint64_t& result) {
  if (!input || !*input) return false;
  result = 0;
  while (*input) {
    if (*input < '0' || *input > '9' || result > (__UINT64_MAX__ - uint64_t(*input - '0')) / 10) return false;
    result = result * 10 + uint64_t(*input++ - '0');
  }
  return true;
}
void usage(FILE* destination) {
  fprintf(destination,
    "usage: ogi-phylo --format native|usher [options] INPUT\n"
    "  --reference PATH       UShER reference, raw sequence or one-record FASTA\n"
    "  --storage chain|cdra   planned backing storage (default chain)\n"
    "  --workers N            requested coarse decoding workers (1..64)\n"
    "  --memory-bytes N       owned-storage budget, not an RSS cap (default 512 MiB)\n"
    "  --max-input-bytes N    encoded and decoded input cap (default 1 TiB)\n"
    "  --max-spool-bytes N    temporary-file byte cap (default 1 TiB)\n"
    "  --max-record-bytes N   one protobuf record cap (default 64 MiB)\n"
    "  --max-nodes N          graph node cap\n"
    "  --max-edges N          graph edge cap\n"
    "  --validate             exact incoming-genome/clade-leaf-set checks\n"
    "  --dump                 compatibility graph TSV to stdout; metrics to stderr\n"
    "  INPUT may be '-' for stdin; gzip is detected from its header\n");
}
bool read_reference(byte_view input, buffer<uint8_t>& output, error& err) {
  bool header = false, skip_line = false, line_start = true;
  for (size_t i = 0; i < input.size; ++i) {
    auto c = input.data[i];
    if (line_start && c == '>') {
      if (header || output.size()) return fail(err, errc::malformed, i, "reference must contain one FASTA sequence");
      header = true; skip_line = true;
    }
    if (c == '\n' || c == '\r') { skip_line = false; line_start = true; continue; }
    line_start = false;
    if (skip_line || c == ' ' || c == '\t') continue;
    if (!output.push(c, err)) return false;
  }
  if (output.empty()) return fail(err, errc::malformed, 0, "empty reference sequence");
  return true;
}
}

int main(int argc, char** argv) {
  const char* format = nullptr; const char* path = nullptr; const char* reference_path = nullptr;
  bool dump = false, validate = false;
  uint64_t memory_limit = uint64_t{512} << 20;
  load_options options{}; input_limits input_options{};
  for (int i = 1; i < argc; ++i) {
    auto* arg = argv[i];
    if (!strcmp(arg, "--help")) { usage(stdout); return 0; }
    if (!strcmp(arg, "--dump")) { dump = true; continue; }
    if (!strcmp(arg, "--validate")) { validate = true; continue; }
    if (!strcmp(arg, "--format") && i + 1 < argc) { format = argv[++i]; continue; }
    if (!strcmp(arg, "--reference") && i + 1 < argc) { reference_path = argv[++i]; continue; }
    if (!strcmp(arg, "--storage") && i + 1 < argc) {
      auto* value = argv[++i];
      if (!strcmp(value, "chain")) options.storage = storage_backend::chain;
      else if (!strcmp(value, "cdra")) options.storage = storage_backend::cdra;
      else { usage(stderr); return 2; }
      continue;
    }
    uint64_t* destination = nullptr, value{};
    if (!strcmp(arg, "--memory-bytes")) destination = &memory_limit;
    else if (!strcmp(arg, "--max-input-bytes")) destination = &input_options.max_input_bytes;
    else if (!strcmp(arg, "--max-spool-bytes")) destination = &input_options.max_spool_bytes;
    else if (!strcmp(arg, "--max-record-bytes")) destination = &options.max_record_bytes;
    else if (!strcmp(arg, "--max-nodes")) destination = &options.max_nodes;
    else if (!strcmp(arg, "--max-edges")) destination = &options.max_edges;
    if (destination || !strcmp(arg, "--workers")) {
      if (i + 1 >= argc || !number(argv[++i], value) || !value) { usage(stderr); return 2; }
      if (destination) *destination = value;
      else if (value <= 64) options.workers = uint32_t(value);
      else { usage(stderr); return 2; }
      continue;
    }
    if (!path && (arg[0] != '-' || !strcmp(arg, "-"))) path = arg;
    else { usage(stderr); return 2; }
  }
  if (!path || !format || (strcmp(format, "native") && strcmp(format, "usher")) ||
      (!strcmp(format, "usher") && !reference_path)) { usage(stderr); return 2; }

  memory_budget memory{memory_limit}; options.memory = &memory;
  error err{}; input_source input, reference_input; buffer<uint8_t> reference{memory};
  auto start = clock_ns();
  auto failed = [&] {
    fprintf(stderr, "ogi-phylo: %s (code %u, offset %llu)\n", err.message, unsigned(err.code), (unsigned long long)err.offset);
    return 1;
  };
  if (!input.open(path, input_options, memory, err)) return failed();
  if (reference_path) {
    if (!reference_input.open(reference_path, input_options, memory, err) || !read_reference(reference_input.view(), reference, err)) return failed();
  }
  auto input_done = clock_ns();
  graph g;
  bool loaded = !strcmp(format, "native") ? load_native(input.view(), options, g, err) :
    load_usher(input.view(), {reference.data(), reference.size(), 0}, options, g, err);
  if (!loaded || !finalize_graph(g, options, err)) return failed();
  auto load_done = clock_ns();
  if (validate && !validate_semantics(g, options, err)) return failed();
  auto validation_done = clock_ns();
  rusage usage_metrics{};
  if (getrusage(RUSAGE_SELF, &usage_metrics)) { fail(err, errc::io, 0, "getrusage failed"); return failed(); }
  uint64_t leaves = 0;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) if (g.nodes[i].kind == node_kind::leaf) ++leaves;
  FILE* report = dump ? stderr : stdout;
  fprintf(report,
    "metric\tvalue\nformat\t%s\nstorage\t%s\nworkers_requested\t%u\nworkers_used\t%u\nworker_stack_bytes\t%llu\n"
    "load_seconds\t%.9f\ninput_seconds\t%.9f\nscan_seconds\t%.9f\nmaterialize_seconds\t%.9f\n"
    "structural_validation_seconds\t%.9f\ngenome_seconds\t%.9f\nsemantic_validation_seconds\t%.9f\n"
    "nodes\t%llu\nedges\t%llu\nleaves\t%llu\nmutations\t%llu\nalleles\t%llu\nstrings_bytes\t%llu\n"
    "owned_peak_bytes\t%llu\nowned_live_bytes\t%llu\nallocation_count\t%llu\nplanned_bytes\t%llu\n"
    "reserved_bytes\t%llu\nmetadata_bytes\t%llu\nvirtual_arena_bytes\t%llu\nstring_payload_copied_bytes\t%llu\ntracked_copy_bytes\t%llu\n"
    "source_bytes\t%llu\ndecoded_bytes\t%llu\nspool_bytes\t%llu\ncodec_peak_bytes\t%llu\nmapped_input_bytes\t%llu\n"
    "peak_rss_kib\t%ld\nsemantic_validation\t%s\n",
    format, options.storage == storage_backend::chain ? "chain" : "cdra", options.workers, g.metrics.workers_used,
    (unsigned long long)g.metrics.worker_stack_bytes,
    double(load_done - start) / 1e9, double(input_done - start) / 1e9, double(g.metrics.scan_ns) / 1e9,
    double(g.metrics.materialize_ns) / 1e9, double(g.metrics.validation_ns) / 1e9, double(g.metrics.genome_ns) / 1e9,
    double(validation_done - load_done) / 1e9,
    (unsigned long long)g.nodes.size(), (unsigned long long)g.edges.size(), (unsigned long long)leaves,
    (unsigned long long)g.mutations.size(), (unsigned long long)g.alleles.size(), (unsigned long long)g.strings.size(),
    (unsigned long long)memory.peak(), (unsigned long long)memory.current(), (unsigned long long)memory.allocation_count(),
    (unsigned long long)g.metrics.planned_bytes, (unsigned long long)g.metrics.reserved_bytes,
    (unsigned long long)g.metrics.metadata_bytes, (unsigned long long)g.metrics.virtual_bytes,
    (unsigned long long)g.metrics.copied_bytes,
    (unsigned long long)(g.metrics.copied_bytes + memory.tracked_copy_bytes()),
    (unsigned long long)input.metrics().source_bytes,
    (unsigned long long)input.metrics().decoded_bytes, (unsigned long long)input.metrics().spool_bytes,
    (unsigned long long)input.metrics().codec_peak_bytes, (unsigned long long)input.metrics().mapped_bytes,
    usage_metrics.ru_maxrss, validate ? "pass" : "not_requested");
  if (dump && !dump_graph(g, STDOUT_FILENO, err)) return failed();
  return ferror(report) ? 1 : 0;
}
