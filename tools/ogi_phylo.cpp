#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include "spr_cli.hpp"
#include "sampling_cli.hpp"
#include "fitch_cli.hpp"
#include "scored_spr_cli.hpp"
#include "anchored_cli.hpp"
#include "snapshot_metrics.hpp"
#include "ingestion_metrics.hpp"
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
    "usage: ogi-phylo --format native|usher [options] INPUT [INPUT ... with --merge/--fitch]\n"
    "  --reference PATH       UShER reference, raw sequence or one-record FASTA\n"
    "  --merge-save PATH      exclusive final native output with --merge (after compute timers)\n"
    "  --storage chain|cdra   planned backing storage (default chain)\n"
    "  --genomes copied|shared  genome representation (default shared)\n"
    "  --merge                incrementally merge all positional inputs\n"
    "  --snapshot-each        also materialize after each addition\n"
    "  --spr-moves N          seeded legal tree SPR (0 allowed); one input\n"
    "  --spr-seed N           reproducible RNG seed (default 1979)\n"
    "  --spr-attempts N       maximum proposals per accepted move (default 1000)\n"
    "  --spr-snapshot-every N  emit every N steps plus final (0: final only)\n"
    "  --spr-validate-every N  full working-tree checks every N steps (0: emissions)\n"
    "  --spr-merge            merge original and emitted SPR variants\n"
    "  --spr-move-log PATH    exclusive accepted-move TSV (outside timing controls)\n"
    "  --spr-save-prefix PATH exclusive PATH.step-N.pb and PATH.merged.pb outputs\n"
    "  --sample-spr          private working SPR consumer per sampled tree\n"
    "  --sample-spr-moves N  accepted moves per sample (0..64; default 4)\n"
    "  --sample-spr-seed N   keyed SPR campaign seed (default 2718)\n"
    "  --sample-spr-attempts N  proposals per move (default 1000)\n"
    "  --sample-spr-save-prefix PATH exclusive PATH.sample-ID.spr.pb snapshots\n"
    "  --sample-trees N       extract N locally per-clade sampled trees; one input\n"
    "  --sample-waves N       reuse N waves of --sample-trees slots (1..64 each)\n"
    "  --sample-view          source-backed views in a persistent sampling session\n"
    "  --sample-materialize   explicitly own each --sample-view selection\n"
    "  --sample-consume       complete read-only consumer (automatic for views)\n"
    "  --sample-seed N        reproducible sampling seed (default 1979)\n"
    "  --sample-start N       first logical sample ID (default 0)\n"
    "  --sample-workers N     independent extraction/validation workers (1..64)\n"
    "  --sample-export-workers N  native-pair writers (default 1; >1 equals sample workers)\n"
    "  --sample-job-bytes N   private output/scratch cap per sample (default 128 MiB)\n"
    "  --sample-save-prefix PATH exclusive PATH.sample-ID.pb/.map proof outputs\n"
    "  --sample-view-save-prefix PATH exclusive direct-view native/map outputs\n"
    "  --sample-view-map-prefix PATH exclusive direct-view PATH.sample-ID.map only\n"
    "  --fitch                fixed-topology Fitch reassignment of each tree input\n"
    "  --fitch-workers N      independent reassignment/validation workers (1..64)\n"
    "  --fitch-job-bytes N    private output/scratch cap (default 128 MiB)\n"
    "  --fitch-tile-sites N   DP sites per bounded tile (default 16)\n"
    "  --fitch-max-active-sites N  site admission cap (default 1000000)\n"
    "  --fitch-max-node-site-work N  one-pass N*sites cap (default 1000000000)\n"
    "  --fitch-save-prefix PATH exclusive PATH.fitch-ID.pb/.map proof outputs\n"
    "  --scored-spr           one bounded scored-SPR round; one tree input\n"
    "  --scored-spr-session   bounded evolving-incumbent session (default 3 rounds)\n"
    "  --scored-spr-rounds N  session search-round bound (1..64)\n"
    "  --scored-spr-merge-bytes N  fixed session merge quota (default 512 MiB)\n"
    "  --scored-spr-workers N  independent candidate workers (1..64)\n"
    "  --scored-spr-candidates N  candidate count (default 4)\n"
    "  --scored-spr-job-bytes N  cap per work/snapshot or Fitch budget (128 MiB)\n"
    "  --scored-spr-seed N    keyed proposal campaign seed (default 1979)\n"
    "  --scored-spr-max-attempts N  proposals per candidate (default 64)\n"
    "  --scored-spr-tile-sites N  bounded Fitch tile width (default 16)\n"
    "  --scored-spr-max-active-sites N  Fitch site cap (default 1000000)\n"
    "  --scored-spr-max-node-site-work N  one-pass N*sites cap (1000000000)\n"
    "  --scored-spr-save-prefix PATH  exclusive complete round proof outputs\n"
    "  --anchored-spr         private bounded clade jobs with anchored merge-back\n"
    "  --anchored-spr-session retain frozen source across bounded clade waves\n"
    "  --anchor-collect-scored publish scored variants regardless of score (session)\n"
    "  --anchor-waves N       session waves (1..64, default4; explicit roots)\n"
    "  --anchor-job-start N   first global proposal ID (default0; both modes)\n"
    "  --anchor-node N        source runtime clade root (repeat; otherwise automatic)\n"
    "  --anchor-schedule-node N  session root in wave-major order (repeat width*waves)\n"
    "  --anchor-jobs N        independent variants (1..64, default4)\n"
    "  --anchor-workers N     planned private workers (1..64, default1)\n"
    "  --anchor-job-bytes N   EACH of four private graph budgets/job (128 MiB)\n"
    "  --anchor-merge-bytes N  fixed merge quota (default2 GiB)\n"
    "  --anchor-generation N  frozen source generation (default1)\n"
    "  --anchor-seed N        keyed job proposal seed (default1979)\n"
    "  --anchor-attempts N    bounded proposals/job (default64)\n"
    "  --anchor-min-leaves N  automatic clade minimum (default256)\n"
    "  --anchor-max-leaves N  automatic clade maximum (default1024)\n"
    "  --anchor-tile-sites N  fixed-boundary Fitch tile width (default16)\n"
    "  --anchor-max-active-sites N  local site cap (default1000000)\n"
    "  --anchor-max-node-site-work N  local one-pass cap (default1000000000)\n"
    "  --anchor-save-prefix PATH exclusive local proofs/ledger/final DAG\n"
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

int run_merge(char* const* paths, int count, const char* format, const char* reference_path,
              const load_options& options, const input_limits& limits,
              memory_budget& memory, bool dump, bool validate, bool snapshot_each,
              const char* save_path) {
  error err{};
  auto failed = [&] {
    fprintf(stderr, "ogi-phylo: %s (code %u, offset %llu)\n", err.message, unsigned(err.code), (unsigned long long)err.offset);
    return 1;
  };
  const auto start = clock_ns();
  buffer<uint8_t> reference{memory};
  uint64_t load_ns = 0, snapshot_ns = 0, input_ns = 0;
  if (reference_path) {
    input_source source;
    if (!source.open(reference_path, limits, memory, err) || !read_reference(source.view(), reference, err)) return failed();
  }
  load_ns += clock_ns() - start;
  input_ns = load_ns;
  merge_dag merged;
  if (!merged.initialize(options, err)) return failed();
  uint64_t virtual_peak = merged.metrics.virtual_bytes;
  uint64_t source_bytes = 0, decoded_bytes = 0, spool_bytes = 0, codec_peak = 0, mapped_peak = 0;
  uint64_t scan_ns = 0, materialize_ns = 0, structural_ns = 0, genome_ns = 0;
  uint64_t payload_copies = 0, logical_entries = 0, input_nodes = 0, input_edges = 0;
  uint32_t workers_used = 1;
  for (int index = 0; index < count; ++index) {
    // Every source can be destroyed after add. The merge owns all canonical
    // payloads and never keeps views into this map or graph.
    input_source source;
    graph input;
    auto stage = clock_ns();
    if (!source.open(paths[index], limits, memory, err)) return failed();
    input_ns += clock_ns() - stage;
    const bool loaded = !strcmp(format, "native") ? load_native(source.view(), options, input, err) :
      load_usher(source.view(), {reference.data(), reference.size(), 0}, options, input, err);
    if (!loaded || !finalize_graph(input, options, err)) return failed();
    const auto source_virtual = input.metrics.virtual_bytes + merged.metrics.virtual_bytes;
    if (source_virtual > virtual_peak) virtual_peak = source_virtual;
    load_ns += clock_ns() - stage;
    scan_ns += input.metrics.scan_ns; materialize_ns += input.metrics.materialize_ns;
    structural_ns += input.metrics.validation_ns; genome_ns += input.metrics.genome_ns;
    payload_copies += input.metrics.copied_bytes;
    input_nodes += input.nodes.size(); input_edges += input.edges.size();
    if (input.metrics.workers_used > workers_used) workers_used = input.metrics.workers_used;
    for (uint64_t i = 0; i < input.nodes.size(); ++i) logical_entries += input.nodes[i].genome.count;
    source_bytes += source.metrics().source_bytes; decoded_bytes += source.metrics().decoded_bytes;
    spool_bytes += source.metrics().spool_bytes;
    if (source.metrics().codec_peak_bytes > codec_peak) codec_peak = source.metrics().codec_peak_bytes;
    if (source.metrics().mapped_bytes > mapped_peak) mapped_peak = source.metrics().mapped_bytes;
    if (!merged.add(input, err)) return failed();
    if (snapshot_each) {
      graph interim;
      stage = clock_ns();
      if (!merged.snapshot(interim, options, err)) return failed();
      const auto concurrent_virtual = input.metrics.virtual_bytes + merged.metrics.virtual_bytes + interim.metrics.virtual_bytes;
      if (concurrent_virtual > virtual_peak) virtual_peak = concurrent_virtual;
      snapshot_ns += clock_ns() - stage;
    }
  }
  graph result;
  const auto stage = clock_ns();
  if (!merged.snapshot(result, options, err)) return failed();
  const auto final_virtual = merged.metrics.virtual_bytes + result.metrics.virtual_bytes;
  if (final_virtual > virtual_peak) virtual_peak = final_virtual;
  snapshot_ns += clock_ns() - stage;
  const auto done = clock_ns();
  validation_metrics validation{};
  if (validate && !validate_semantics(result, options, err, &validation)) return failed();
  const auto validated = clock_ns();
  uint64_t result_logical_entries = 0;
  for (uint64_t i = 0; i < result.nodes.size(); ++i) result_logical_entries += result.nodes[i].genome.count;
  rusage usage_metrics{};
  if (getrusage(RUSAGE_SELF, &usage_metrics)) { fail(err, errc::io, 0, "getrusage failed"); return failed(); }
  FILE* report = dump ? stderr : stdout;
  fprintf(report, "metric\tvalue\noperation\tmerge\nformat\t%s\nstorage\t%s\ngenomes\t%s\n"
      "workers_requested\t%u\nworkers_used\t%u\ninputs\t%d\nload_seconds\t%.9f\nmerge_seconds\t%.9f\n"
      "snapshot_seconds\t%.9f\ntotal_seconds\t%.9f\nsemantic_validation_seconds\t%.9f\n"
      "input_seconds\t%.9f\nscan_seconds\t%.9f\nmaterialize_seconds\t%.9f\nstructural_validation_seconds\t%.9f\ngenome_seconds\t%.9f\n"
      "nodes\t%llu\nedges\t%llu\nsource_nodes\t%llu\nsource_edges\t%llu\n"
      "owned_peak_bytes\t%llu\nowned_live_bytes\t%llu\nallocation_count\t%llu\n"
      "planned_bytes\t%llu\nreserved_bytes\t%llu\nmetadata_bytes\t%llu\nvirtual_arena_bytes\t%llu\nindex_bytes\t%llu\n"
      "duplicate_nodes\t%llu\nduplicate_edges\t%llu\nunique_strings\t%llu\nunique_genomes\t%llu\n"
      "unique_leaf_sets\t%llu\nunique_partitions\t%llu\ngenome_logical_entries\t%llu\ngenome_trie_nodes\t%llu\n"
      "genome_stored_entries\t%llu\ngenome_sharing_hits\t%llu\n"
      "string_payload_copied_bytes\t%llu\ntracked_copy_bytes\t%llu\nsource_bytes\t%llu\ndecoded_bytes\t%llu\nspool_bytes\t%llu\n"
      "codec_peak_bytes\t%llu\nmapped_input_bytes\t%llu\npeak_rss_kib\t%ld\nsemantic_validation\t%s\n",
      format, options.storage == storage_backend::chain ? "chain" : "cdra",
      options.genomes == genome_mode::shared ? "shared" : "copied", options.workers, workers_used, count,
      double(load_ns)/1e9, double(merged.metrics.add_ns)/1e9, double(snapshot_ns)/1e9, double(done-start)/1e9,
      double(validated-done)/1e9, double(input_ns)/1e9, double(scan_ns)/1e9, double(materialize_ns)/1e9,
      double(structural_ns)/1e9, double(genome_ns)/1e9,
      (unsigned long long)result.nodes.size(), (unsigned long long)result.edges.size(),
      (unsigned long long)input_nodes, (unsigned long long)input_edges,
      (unsigned long long)memory.peak(), (unsigned long long)memory.current(), (unsigned long long)memory.allocation_count(),
      (unsigned long long)(merged.metrics.planned_bytes + result.metrics.planned_bytes),
      (unsigned long long)(merged.metrics.reserved_bytes + result.metrics.reserved_bytes),
      (unsigned long long)(merged.metrics.metadata_bytes + result.metrics.metadata_bytes), (unsigned long long)final_virtual,
      (unsigned long long)(merged.metrics.index_bytes + result.genome_storage.index_bytes()),
      (unsigned long long)merged.metrics.duplicate_nodes, (unsigned long long)merged.metrics.duplicate_edges,
      (unsigned long long)merged.metrics.unique_strings, (unsigned long long)merged.metrics.unique_genomes,
      (unsigned long long)merged.metrics.unique_leaf_sets, (unsigned long long)merged.metrics.unique_partitions,
      (unsigned long long)result_logical_entries,
      (unsigned long long)(merged.metrics.stored_genome_nodes + result.genome_storage.stored_nodes()),
      (unsigned long long)(merged.metrics.stored_genome_entries + result.genome_storage.stored_entries()),
      (unsigned long long)(merged.metrics.sharing_hits + result.genome_storage.sharing_hits()),
      (unsigned long long)payload_copies, (unsigned long long)(payload_copies + memory.tracked_copy_bytes()),
      (unsigned long long)source_bytes, (unsigned long long)decoded_bytes, (unsigned long long)spool_bytes,
      (unsigned long long)codec_peak, (unsigned long long)mapped_peak, usage_metrics.ru_maxrss,
      validate ? "pass" : "not_requested");
  fprintf(report, "merge_owner_planned_bytes\t%llu\nmerge_owner_reserved_bytes\t%llu\n"
      "merge_owner_metadata_bytes\t%llu\nmerge_owner_virtual_arena_bytes\t%llu\nmerge_owner_index_bytes\t%llu\n"
      "virtual_arena_peak_bytes\t%llu\nmerge_workers_used\t1\nsource_genome_logical_entries\t%llu\n"
      "merge_owner_nodes\t%llu\nmerge_owner_edges\t%llu\nmerge_owner_genome_trie_nodes\t%llu\nmerge_owner_genome_stored_entries\t%llu\n",
      (unsigned long long)merged.metrics.planned_bytes, (unsigned long long)merged.metrics.reserved_bytes,
      (unsigned long long)merged.metrics.metadata_bytes, (unsigned long long)merged.metrics.virtual_bytes,
      (unsigned long long)merged.metrics.index_bytes, (unsigned long long)virtual_peak,
      (unsigned long long)logical_entries, (unsigned long long)merged.node_count(), (unsigned long long)merged.edge_count(),
      (unsigned long long)merged.metrics.stored_genome_nodes, (unsigned long long)merged.metrics.stored_genome_entries);
  fprintf(report, "stored_leaf_set_nodes\t%llu\nstored_leaf_set_bytes\t%llu\nleaf_set_index_bytes\t%llu\n"
      "logical_leaf_memberships\t%llu\nleaf_union_calls\t%llu\nleaf_union_visits\t%llu\nleaf_sharing_hits\t%llu\n"
      "snapshot_clade_assignments\t%llu\nsnapshot_plan_bytes\t%llu\nscratch_owned_peak_bytes\t%llu\n"
      "genome_branch_visits\t%llu\ngenome_leaf_visits\t%llu\ngenome_shared_subtrees_skipped\t%llu\ngenome_shared_entries_skipped\t%llu\n",
      (unsigned long long)merged.metrics.stored_leaf_set_nodes, (unsigned long long)merged.metrics.stored_leaf_set_bytes,
      (unsigned long long)merged.metrics.leaf_set_index_bytes, (unsigned long long)merged.metrics.logical_leaf_memberships,
      (unsigned long long)merged.metrics.leaf_union_calls, (unsigned long long)merged.metrics.leaf_union_visits,
      (unsigned long long)merged.metrics.leaf_sharing_hits, (unsigned long long)merged.metrics.snapshot_clade_assignments,
      (unsigned long long)merged.metrics.snapshot_plan_bytes, (unsigned long long)memory.scratch_peak(),
      (unsigned long long)merged.metrics.genome_branch_visits, (unsigned long long)merged.metrics.genome_leaf_visits,
      (unsigned long long)merged.metrics.genome_shared_subtrees_skipped, (unsigned long long)merged.metrics.genome_shared_entries_skipped);
  fprintf(report, "leaf_comparison_visits\t%llu\nleaf_comparison_shared_skips\t%llu\nleaf_members_enumerated\t%llu\n"
      "snapshot_genome_seconds\t%.9f\nsnapshot_structure_seconds\t%.9f\n",
      (unsigned long long)merged.metrics.leaf_comparison_visits,
      (unsigned long long)merged.metrics.leaf_comparison_shared_skips,
      (unsigned long long)merged.metrics.leaf_members_enumerated,
      double(merged.metrics.snapshot_genome_ns) / 1e9, double(merged.metrics.snapshot_structure_ns) / 1e9);
  fprintf(report, "leaf_multiway_calls\t%llu\nleaf_multiway_operands\t%llu\nleaf_multiway_node_visits\t%llu\n"
      "leaf_multiway_new_branches\t%llu\nleaf_multiway_workspace_bytes\t%llu\n"
      "validation_leaf_set_nodes\t%llu\nvalidation_leaf_multiway_node_visits\t%llu\nvalidation_leaf_multiway_workspace_bytes\t%llu\n",
      (unsigned long long)merged.metrics.leaf_multiway_calls, (unsigned long long)merged.metrics.leaf_multiway_operands,
      (unsigned long long)merged.metrics.leaf_multiway_node_visits, (unsigned long long)merged.metrics.leaf_multiway_new_branches,
      (unsigned long long)merged.metrics.leaf_multiway_workspace_bytes,
      (unsigned long long)validation.leaf_set_nodes, (unsigned long long)validation.leaf_multiway_node_visits,
      (unsigned long long)validation.leaf_multiway_workspace_bytes);
  report_snapshot_metrics(report, merged.metrics);
  report_ingestion_metrics(report, merged.metrics);
  if (save_path) {
    native_save_metrics saved{};
    if (!save_native(result, save_path, memory, err, saved)) return failed();
    fprintf(report, "merge_export_seconds\t%.9f\nmerge_export_bytes\t%llu\n",
            double(saved.total_ns) / 1e9, (unsigned long long)saved.bytes_written);
  }
  if (dump && !dump_graph(result, STDOUT_FILENO, err)) return failed();
  return ferror(report) ? 1 : 0;
}
}

int main(int argc, char** argv) {
  const char* format = nullptr; const char* reference_path = nullptr;
  const char* merge_save = nullptr;
  bool dump = false, validate = false, merge = false, snapshot_each = false;
  bool spr_enabled = false, sampling_enabled = false, fitch_enabled = false, scored_spr_enabled = false;
  bool anchored_enabled = false;
  spr_run_options spr{};
  sampling_run_options sampling{};
  fitch_run_options fitch{};
  scored_spr_run_options scored_spr{};
  anchored_run_options anchored{};
  int path_count = 0;
  uint64_t memory_limit = uint64_t{512} << 20;
  load_options options{}; input_limits input_options{};
  for (int i = 1; i < argc; ++i) {
    auto* arg = argv[i];
    if (!strcmp(arg, "--help")) { usage(stdout); return 0; }
    if (!strcmp(arg, "--dump")) { dump = true; continue; }
    if (!strcmp(arg, "--validate")) { validate = true; continue; }
    if (!strcmp(arg, "--merge")) { merge = true; continue; }
    if (!strcmp(arg, "--merge-save") && i + 1 < argc) { merge_save = argv[++i]; continue; }
    if (!strcmp(arg, "--fitch")) { fitch_enabled = true; continue; }
    if (!strcmp(arg, "--scored-spr")) { scored_spr_enabled = true; continue; }
    if (!strcmp(arg, "--scored-spr-session")) { scored_spr.session = true; scored_spr_enabled = true; continue; }
    if (!strcmp(arg, "--anchored-spr")) { anchored_enabled = true; continue; }
    if (!strcmp(arg, "--anchored-spr-session")) { anchored.session = true; anchored_enabled = true; continue; }
    if (!strcmp(arg, "--anchor-collect-scored")) { anchored.collect_scored = true; anchored.session = true; anchored_enabled = true; continue; }
    if (!strcmp(arg, "--anchor-save-prefix") && i + 1 < argc) { anchored.save_prefix = argv[++i]; anchored_enabled = true; continue; }
    if (!strcmp(arg, "--snapshot-each")) { snapshot_each = true; continue; }
    if (!strcmp(arg, "--spr-merge")) { spr.merge = true; spr_enabled = true; continue; }
    if (!strcmp(arg, "--spr-move-log") && i + 1 < argc) { spr.move_log = argv[++i]; spr_enabled = true; continue; }
    if (!strcmp(arg, "--spr-save-prefix") && i + 1 < argc) { spr.save_prefix = argv[++i]; spr_enabled = true; continue; }
    if (!strcmp(arg, "--sample-save-prefix") && i + 1 < argc) { sampling.save_prefix = argv[++i]; sampling_enabled = true; continue; }
    if (!strcmp(arg, "--sample-view-save-prefix") && i + 1 < argc) { sampling.view_save_prefix = argv[++i]; sampling_enabled = true; continue; }
    if (!strcmp(arg, "--sample-view-map-prefix") && i + 1 < argc) { sampling.view_map_prefix = argv[++i]; sampling_enabled = true; continue; }
    if (!strcmp(arg, "--sample-view")) { sampling.view = true; sampling.session = true; sampling_enabled = true; continue; }
    if (!strcmp(arg, "--sample-materialize")) { sampling.materialize = true; sampling_enabled = true; continue; }
    if (!strcmp(arg, "--sample-consume")) { sampling.consume = true; sampling_enabled = true; continue; }
    if (!strcmp(arg, "--sample-spr")) { sampling.spr_enabled = true; sampling.session = true; sampling_enabled = true; continue; }
    if (!strcmp(arg, "--sample-spr-save-prefix") && i + 1 < argc) {
      sampling.spr_save_prefix = argv[++i]; sampling.spr_enabled = true;
      sampling.session = true; sampling_enabled = true; continue;
    }
    if (!strcmp(arg, "--fitch-save-prefix") && i + 1 < argc) { fitch.save_prefix = argv[++i]; fitch_enabled = true; continue; }
    if (!strcmp(arg, "--scored-spr-save-prefix") && i + 1 < argc) { scored_spr.save_prefix = argv[++i]; scored_spr_enabled = true; continue; }
    if (!strcmp(arg, "--format") && i + 1 < argc) { format = argv[++i]; continue; }
    if (!strcmp(arg, "--reference") && i + 1 < argc) { reference_path = argv[++i]; continue; }
    if (!strcmp(arg, "--storage") && i + 1 < argc) {
      auto* value = argv[++i];
      if (!strcmp(value, "chain")) options.storage = storage_backend::chain;
      else if (!strcmp(value, "cdra")) options.storage = storage_backend::cdra;
      else { usage(stderr); return 2; }
      continue;
    }
    if (!strcmp(arg, "--genomes") && i + 1 < argc) {
      auto* value = argv[++i];
      if (!strcmp(value, "copied")) options.genomes = genome_mode::copied;
      else if (!strcmp(value, "shared")) options.genomes = genome_mode::shared;
      else { usage(stderr); return 2; }
      continue;
    }
    uint64_t* destination = nullptr, value{};
    bool allow_zero = false;
    if (!strcmp(arg, "--memory-bytes")) destination = &memory_limit;
    else if (!strcmp(arg, "--anchor-node")) {
      if (anchored.node_count == 64) { usage(stderr); return 2; }
      destination = &anchored.nodes[anchored.node_count++]; anchored_enabled = true; allow_zero = true;
    }
    else if (!strcmp(arg, "--anchor-schedule-node")) {
      if (anchored.schedule_node_count == 4096) { usage(stderr); return 2; }
      destination = &anchored.schedule_nodes[anchored.schedule_node_count++];
      anchored.session = true; anchored_enabled = true; allow_zero = true;
    }
    else if (!strcmp(arg, "--anchor-jobs")) { destination = &anchored.jobs; anchored_enabled = true; }
    else if (!strcmp(arg, "--anchor-waves")) { destination = &anchored.waves; anchored.session = true; anchored_enabled = true; }
    else if (!strcmp(arg, "--anchor-job-start")) { destination = &anchored.job_start; anchored_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--anchor-workers")) { destination = &anchored.workers; anchored_enabled = true; }
    else if (!strcmp(arg, "--anchor-job-bytes")) { destination = &anchored.job_bytes; anchored_enabled = true; }
    else if (!strcmp(arg, "--anchor-merge-bytes")) { destination = &anchored.merge_bytes; anchored_enabled = true; }
    else if (!strcmp(arg, "--anchor-generation")) { destination = &anchored.generation; anchored_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--anchor-seed")) { destination = &anchored.seed; anchored_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--anchor-attempts")) { destination = &anchored.attempts; anchored_enabled = true; }
    else if (!strcmp(arg, "--anchor-min-leaves")) { destination = &anchored.min_leaves; anchored_enabled = true; }
    else if (!strcmp(arg, "--anchor-max-leaves")) { destination = &anchored.max_leaves; anchored_enabled = true; }
    else if (!strcmp(arg, "--anchor-tile-sites")) { destination = &anchored.algorithm.tile_sites; anchored_enabled = true; }
    else if (!strcmp(arg, "--anchor-max-active-sites")) { destination = &anchored.algorithm.max_active_sites; anchored_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--anchor-max-node-site-work")) { destination = &anchored.algorithm.max_node_site_work; anchored_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--max-input-bytes")) destination = &input_options.max_input_bytes;
    else if (!strcmp(arg, "--max-spool-bytes")) destination = &input_options.max_spool_bytes;
    else if (!strcmp(arg, "--max-record-bytes")) destination = &options.max_record_bytes;
    else if (!strcmp(arg, "--max-nodes")) destination = &options.max_nodes;
    else if (!strcmp(arg, "--max-edges")) destination = &options.max_edges;
    else if (!strcmp(arg, "--spr-moves")) { destination = &spr.moves; spr_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--spr-seed")) { destination = &spr.seed; spr_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--spr-attempts")) { destination = &spr.attempts; spr_enabled = true; }
    else if (!strcmp(arg, "--spr-snapshot-every")) { destination = &spr.snapshot_every; spr_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--spr-validate-every")) { destination = &spr.validate_every; spr_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--sample-trees")) { destination = &sampling.count; sampling_enabled = true; }
    else if (!strcmp(arg, "--sample-waves")) { destination = &sampling.waves; sampling.session = true; sampling_enabled = true; }
    else if (!strcmp(arg, "--sample-seed")) { destination = &sampling.seed; sampling_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--sample-start")) { destination = &sampling.start; sampling_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--sample-job-bytes")) { destination = &sampling.job_bytes; sampling_enabled = true; }
    else if (!strcmp(arg, "--sample-spr-moves")) {
      destination = &sampling.spr.moves; sampling.spr_enabled = true;
      sampling.session = true; sampling_enabled = true; allow_zero = true;
    }
    else if (!strcmp(arg, "--sample-spr-seed")) {
      destination = &sampling.spr.seed; sampling.spr_enabled = true;
      sampling.session = true; sampling_enabled = true; allow_zero = true;
    }
    else if (!strcmp(arg, "--sample-spr-attempts")) {
      destination = &sampling.spr.attempts; sampling.spr_enabled = true;
      sampling.session = true; sampling_enabled = true;
    }
    else if (!strcmp(arg, "--fitch-job-bytes")) { destination = &fitch.job_bytes; fitch_enabled = true; }
    else if (!strcmp(arg, "--fitch-tile-sites")) { destination = &fitch.algorithm.tile_sites; fitch_enabled = true; }
    else if (!strcmp(arg, "--fitch-max-active-sites")) { destination = &fitch.algorithm.max_active_sites; fitch_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--fitch-max-node-site-work")) { destination = &fitch.algorithm.max_node_site_work; fitch_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--scored-spr-candidates")) { destination = &scored_spr.candidates; scored_spr_enabled = true; }
    else if (!strcmp(arg, "--scored-spr-rounds")) { destination = &scored_spr.rounds; scored_spr.session = true; scored_spr_enabled = true; }
    else if (!strcmp(arg, "--scored-spr-merge-bytes")) { destination = &scored_spr.merge_bytes; scored_spr.session = true; scored_spr_enabled = true; }
    else if (!strcmp(arg, "--scored-spr-job-bytes")) { destination = &scored_spr.job_bytes; scored_spr_enabled = true; }
    else if (!strcmp(arg, "--scored-spr-seed")) { destination = &scored_spr.seed; scored_spr_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--scored-spr-max-attempts")) { destination = &scored_spr.max_attempts; scored_spr_enabled = true; }
    else if (!strcmp(arg, "--scored-spr-tile-sites")) { destination = &scored_spr.algorithm.tile_sites; scored_spr_enabled = true; }
    else if (!strcmp(arg, "--scored-spr-max-active-sites")) { destination = &scored_spr.algorithm.max_active_sites; scored_spr_enabled = true; allow_zero = true; }
    else if (!strcmp(arg, "--scored-spr-max-node-site-work")) { destination = &scored_spr.algorithm.max_node_site_work; scored_spr_enabled = true; allow_zero = true; }
    if (destination || !strcmp(arg, "--workers") || !strcmp(arg, "--sample-workers") ||
        !strcmp(arg, "--sample-export-workers") || !strcmp(arg, "--fitch-workers") || !strcmp(arg, "--scored-spr-workers")) {
      if (i + 1 >= argc || !number(argv[++i], value) || (!value && !allow_zero)) { usage(stderr); return 2; }
      if (destination) *destination = value;
      else if (value <= 64) {
        if (!strcmp(arg, "--sample-workers")) { sampling.workers = uint32_t(value); sampling_enabled = true; }
        else if (!strcmp(arg, "--sample-export-workers")) { sampling.export_workers = uint32_t(value); sampling_enabled = true; }
        else if (!strcmp(arg, "--fitch-workers")) { fitch.workers = uint32_t(value); fitch_enabled = true; }
        else if (!strcmp(arg, "--scored-spr-workers")) { scored_spr.workers = uint32_t(value); scored_spr_enabled = true; }
        else options.workers = uint32_t(value);
      }
      else { usage(stderr); return 2; }
      continue;
    }
    // Collect paths in already-consumed argv slots; strings are untouched and
    // argument parsing needs no unbudgeted allocation.
    if (arg[0] != '-' || !strcmp(arg, "-")) argv[path_count++] = argv[i];
    else { usage(stderr); return 2; }
  }
  uint64_t anchored_total_jobs{}, sampling_total_jobs{};
  if (!path_count || (!merge && !fitch_enabled && path_count != 1) || (snapshot_each && !merge) || !format ||
      (merge_save && (!merge || !*merge_save || dump)) ||
      (strcmp(format, "native") && strcmp(format, "usher")) ||
      (!strcmp(format, "usher") && !reference_path) ||
      (anchored_enabled && (merge || snapshot_each || spr_enabled || sampling_enabled || fitch_enabled ||
        scored_spr_enabled || path_count != 1 || anchored.jobs > 64 || anchored.workers > 64 ||
        anchored.node_count > anchored.jobs || (anchored.node_count && anchored.schedule_node_count) ||
        anchored.min_leaves > anchored.max_leaves ||
        (anchored.session && (!anchored.jobs || !anchored.waves || anchored.waves > 64 ||
          !checked_mul(anchored.jobs, anchored.waves, anchored_total_jobs) || anchored_total_jobs > 4096 ||
          anchored.job_start > __UINT64_MAX__ - (anchored_total_jobs - 1) ||
          (anchored.schedule_node_count ? anchored.schedule_node_count != anchored_total_jobs :
            anchored.node_count != anchored.jobs))))) ||
      (spr_enabled && (merge || snapshot_each || path_count != 1 || spr.moves == __UINT64_MAX__)) ||
      (sampling_enabled && (merge || snapshot_each || spr_enabled || path_count != 1 ||
        !sampling.count || !sampling.job_bytes || !sampling.workers || sampling.workers > 64 ||
        !sampling.export_workers || sampling.export_workers > 64 ||
        (sampling.spr_enabled && (!sampling.session || sampling.spr.moves > 64 || !sampling.spr.attempts ||
          sampling.export_workers != 1 || sampling.save_prefix || sampling.view_save_prefix ||
          sampling.view_map_prefix || dump)) ||
        (sampling.spr_save_prefix && (!sampling.spr_enabled || !*sampling.spr_save_prefix)) ||
        (sampling.export_workers > 1 && (!sampling.session ||
          sampling.export_workers != sampling.workers ||
          (!sampling.save_prefix && !sampling.view_save_prefix) || sampling.view_map_prefix)) ||
        (sampling.materialize && !sampling.view) || (sampling.view_map_prefix && !sampling.view) ||
        (sampling.view_save_prefix && (!sampling.view || sampling.materialize || sampling.save_prefix || dump)) ||
        (sampling.save_prefix && !*sampling.save_prefix) ||
        (sampling.view_save_prefix && !*sampling.view_save_prefix) ||
        (sampling.view_map_prefix && !*sampling.view_map_prefix) ||
        (sampling.view && !sampling.materialize && (sampling.save_prefix || dump)) ||
        (sampling.view_map_prefix && sampling.save_prefix &&
          !strcmp(sampling.view_map_prefix, sampling.save_prefix)) ||
        (sampling.view_map_prefix && sampling.view_save_prefix &&
          !strcmp(sampling.view_map_prefix, sampling.view_save_prefix)) ||
        (sampling.session ? (sampling.count > 64 || !sampling.waves || sampling.waves > 64 ||
          !checked_mul(sampling.count, sampling.waves, sampling_total_jobs) || sampling_total_jobs > 4096 ||
          sampling.start > __UINT64_MAX__ - (sampling_total_jobs - 1) || (dump && sampling_total_jobs != 1)) :
          (sampling.start > __UINT64_MAX__ - (sampling.count - 1) || (dump && sampling.count != 1))))) ||
      (fitch_enabled && (merge || snapshot_each || spr_enabled || sampling_enabled ||
        (dump && path_count != 1))) ||
      (scored_spr_enabled && (merge || snapshot_each || spr_enabled || sampling_enabled ||
        fitch_enabled || path_count != 1 ||
        (scored_spr.session && scored_spr.rounds > 64)))) { usage(stderr); return 2; }

  memory_budget memory{memory_limit}; options.memory = &memory;
  if (anchored_enabled) return run_anchored(argv[0], format, reference_path, options, input_options, memory, anchored, dump);
  if (scored_spr_enabled) return run_scored_spr(argv[0], format, reference_path, options, input_options, memory, scored_spr, dump);
  if (fitch_enabled) return run_fitch(argv, path_count, format, reference_path, options, input_options, memory, fitch, dump);
  if (sampling_enabled) return run_sampling(argv[0], format, reference_path, options, input_options, memory, sampling, dump);
  if (spr_enabled) return run_spr(argv[0], format, reference_path, options, input_options, memory, spr, dump);
  if (merge) return run_merge(argv, path_count, format, reference_path, options, input_options, memory, dump, validate, snapshot_each, merge_save);
  const char* path = argv[0];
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
  validation_metrics validation{};
  if (validate && !validate_semantics(g, options, err, &validation)) return failed();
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
  uint64_t logical_entries = 0, parent_reuses = 0;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i]; logical_entries += n.genome.count;
    if (n.incoming_count && n.genome.count && n.genome.id ==
        g.nodes[g.edges[g.incoming[n.incoming_begin]].parent].genome.id) ++parent_reuses;
  }
  fprintf(report, "genomes\t%s\ngenome_logical_entries\t%llu\ngenome_stored_entries\t%llu\n"
      "genome_trie_nodes\t%llu\ngenome_index_bytes\t%llu\ngenome_sharing_hits\t%llu\ngenome_parent_reuses\t%llu\n",
      options.genomes == genome_mode::shared ? "shared" : "copied",
      (unsigned long long)logical_entries, (unsigned long long)g.genome_storage.stored_entries(),
      (unsigned long long)g.genome_storage.stored_nodes(), (unsigned long long)g.genome_storage.index_bytes(),
      (unsigned long long)g.genome_storage.sharing_hits(), (unsigned long long)parent_reuses);
  fprintf(report, "scratch_owned_peak_bytes\t%llu\n", (unsigned long long)memory.scratch_peak());
  fprintf(report, "validation_inclusive_seconds\t%.9f\nvalidation_tree_fast_path\t%u\n"
      "validation_leaf_set_nodes\t%llu\nvalidation_leaf_union_visits\t%llu\n"
      "validation_genome_branch_visits\t%llu\nvalidation_genome_leaf_visits\t%llu\n"
      "validation_genome_shared_entries_skipped\t%llu\n",
      double(validation_done-start)/1e9, unsigned(validation.tree_fast_path),
      (unsigned long long)validation.leaf_set_nodes, (unsigned long long)validation.leaf_union_visits,
      (unsigned long long)validation.genome_branch_visits, (unsigned long long)validation.genome_leaf_visits,
      (unsigned long long)validation.genome_shared_entries_skipped);
  if (dump && !dump_graph(g, STDOUT_FILENO, err)) return failed();
  return ferror(report) ? 1 : 0;
}
