#include "spr_cli.hpp"
#include "snapshot_metrics.hpp"
#include "ingestion_metrics.hpp"
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/spr.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <stdio.h>
#include <sys/resource.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
struct log_file { FILE* value{}; ~log_file() { if (value) fclose(value); } };
bool reference_bytes(byte_view view, buffer<uint8_t>& out, error& err) {
  bool header{}, skip{}, start = true;
  for (size_t i = 0; i < view.size; ++i) {
    auto ch = view.data[i];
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
void integer(FILE* out, const char* key, uint64_t value) { fprintf(out, "%s\t%llu\n", key, (unsigned long long)value); }
void seconds(FILE* out, const char* key, uint64_t value) { fprintf(out, "%s\t%.9f\n", key, double(value)/1e9); }
// SPR variants and the final merge have separate callers and metric scopes.
// Keep the existing merger's unprefixed snapshot_* report unchanged.
void report_spr_snapshot_metrics(FILE* out, const spr_metrics& m) {
#define SPR_INTEGER(field) integer(out, "spr_" #field, m.field)
#define SPR_SECONDS(field) seconds(out, "spr_" #field "_seconds", m.field##_ns)
  SPR_INTEGER(snapshot_calls); SPR_INTEGER(snapshot_failures);
  SPR_SECONDS(snapshot_attempt); SPR_SECONDS(snapshot_mutation_count);
  SPR_SECONDS(snapshot_emit); SPR_SECONDS(snapshot_mutation_write); SPR_SECONDS(snapshot_finalize);
  SPR_SECONDS(snapshot_genome); SPR_SECONDS(snapshot_structure);
  SPR_INTEGER(snapshot_plan_bytes);
  SPR_INTEGER(snapshot_mutation_count_edges); SPR_INTEGER(snapshot_mutation_write_edges);
  SPR_INTEGER(snapshot_mutation_count); SPR_INTEGER(snapshot_mutation_write);
  SPR_INTEGER(snapshot_transfer_calls); SPR_INTEGER(snapshot_transfer_failures); SPR_INTEGER(snapshot_transfer_roots);
  SPR_INTEGER(snapshot_transfer_source_branches); SPR_INTEGER(snapshot_transfer_map_slots); SPR_INTEGER(snapshot_transfer_map_bytes);
  SPR_INTEGER(snapshot_transfer_zeroed_bytes); SPR_INTEGER(snapshot_transfer_branches); SPR_INTEGER(snapshot_transfer_memo_hits);
  SPR_INTEGER(snapshot_transfer_intern_attempts); SPR_INTEGER(snapshot_transfer_intern_hits); SPR_INTEGER(snapshot_transfer_new_branches);
  SPR_SECONDS(snapshot_transfer); SPR_SECONDS(snapshot_transfer_plan); SPR_SECONDS(snapshot_seed_check);
  SPR_INTEGER(snapshot_output_genome_branches); SPR_INTEGER(snapshot_output_genome_branch_bytes); SPR_INTEGER(snapshot_output_genome_index_bytes);
#undef SPR_SECONDS
#undef SPR_INTEGER
  auto work = [&](const char* prefix, const genome_work& value) {
    fprintf(out, "%s_genome_branch_visits\t%llu\n%s_genome_leaf_visits\t%llu\n"
        "%s_genome_shared_subtrees_skipped\t%llu\n%s_genome_shared_entries_skipped\t%llu\n",
        prefix, (unsigned long long)value.branch_visits, prefix, (unsigned long long)value.leaf_visits,
        prefix, (unsigned long long)value.shared_subtrees_skipped,
        prefix, (unsigned long long)value.shared_entries_skipped);
  };
  work("spr_snapshot_mutation_count", m.snapshot_mutation_count_work);
  work("spr_snapshot_mutation_write", m.snapshot_mutation_write_work);
}
uint64_t leaf_count(const graph& g) {
  uint64_t count{}; for (uint64_t i = 0; i < g.nodes.size(); ++i) count += g.nodes[i].kind == node_kind::leaf;
  return count;
}
bool save_variant(const graph& g, const spr_run_options& run, uint64_t step,
                  bool merged, memory_budget& memory, error& err) {
  if (!run.save_prefix) return true;
  auto length = strlen(run.save_prefix);
  if (length > __SIZE_MAX__ - 80) return fail(err, errc::overflow, 0, "SPR output path overflow");
  buffer<char> path{memory, true};
  if (!path.resize(length + 80, err)) return false;
  if (merged) {
    const ogi::string_view fragments[]{{run.save_prefix, length}, {".merged.pb", 10}};
    if (!ogi::try_build_c_string(path.data(), path.size(), fragments, 2))
      return fail(err, errc::overflow, 0, "SPR output path overflow");
  } else {
    char digits[20]{};
    const auto used = ogi::try_format_decimal_u64(digits, sizeof(digits), step);
    if (!used) return fail(err, errc::overflow, 0, "SPR output path overflow");
    const ogi::string_view fragments[]{{run.save_prefix, length}, {".step-", 6}, {digits, *used}, {".pb", 3}};
    if (!ogi::try_build_c_string(path.data(), path.size(), fragments, 4))
      return fail(err, errc::overflow, 0, "SPR output path overflow");
  }
  return save_native(g, path.data(), memory, err);
}
}

int run_spr(const char* path, const char* format, const char* reference_path,
            const load_options& options, const input_limits& limits,
            memory_budget& memory, const spr_run_options& run, bool dump) {
  error err{};
  auto failed = [&] {
    fprintf(stderr, "ogi-phylo SPR: %s (code %u, offset %llu)\n", err.message,
            unsigned(err.code), (unsigned long long)err.offset);
    return 1;
  };
  const auto start = clock_ns();
  input_source source{}, ref_source{}; buffer<uint8_t> reference{memory}; graph base{};
  if (!source.open(path, limits, memory, err)) return failed();
  if (reference_path && (!ref_source.open(reference_path, limits, memory, err) ||
                         !reference_bytes(ref_source.view(), reference, err))) return failed();
  const auto input_done = clock_ns();
  const bool loaded = !strcmp(format, "native") ? load_native(source.view(), options, base, err) :
    load_usher(source.view(), {reference.data(), reference.size(), 0}, options, base, err);
  if (!loaded || !finalize_graph(base, options, err)) return failed();
  const auto load_done = clock_ns();
  working_tree tree{};
  if (!tree.initialize(base, options, err, {.additional_node_slots=run.moves})) return failed();
  const auto initialized = clock_ns();
  log_file log{};
  if (run.move_log) {
    log.value = fopen(run.move_log, "wx");
    if (!log.value) { fail(err, errc::io, 0, "cannot exclusively create SPR move log"); return failed(); }
    setvbuf(log.value, nullptr, _IONBF, 0);
    if (fprintf(log.value, "step\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n") < 0) {
      fail(err, errc::io, 0, "cannot write SPR move log"); return failed();
    }
  }
  merge_dag merger{};
  const auto base_merge_start = clock_ns();
  if (run.merge && (!merger.initialize(options, err) || !merger.add(base, err))) return failed();
  const auto base_merge_done = clock_ns();
  uint64_t edit_ns{}, periodic_ns{}, variant_ns{}, verification_ns{}, export_ns{}, emitted{};
  uint64_t payload_copies = base.metrics.copied_bytes;
  uint64_t virtual_peak = base.metrics.virtual_bytes + tree.metrics.virtual_bytes + merger.metrics.virtual_bytes;
  auto check_peak = [&](uint64_t extra = 0) {
    auto current = base.metrics.virtual_bytes + tree.metrics.virtual_bytes + merger.metrics.virtual_bytes + extra;
    if (current > virtual_peak) virtual_peak = current;
  };
  auto emit = [&](uint64_t step, graph& result) {
    auto stage = clock_ns();
    if (!tree.snapshot(result, options, err)) return false;
    variant_ns += clock_ns() - stage; payload_copies += result.metrics.copied_bytes;
    check_peak(result.metrics.virtual_bytes);
    stage = clock_ns();
    if (!tree.verify_snapshot(result, err) || !validate_semantics(result, options, err)) return false;
    verification_ns += clock_ns() - stage;
    stage = clock_ns();
    if (!save_variant(result, run, step, false, memory, err)) return false;
    export_ns += clock_ns() - stage;
    if (run.merge && !merger.add(result, err)) return false;
    ++emitted; return true;
  };
  uint64_t state = run.seed;
  for (uint64_t step = 1; step <= run.moves; ++step) {
    spr_result result{}; auto stage = clock_ns();
    if (!tree.random_step(state, run.attempts, result, err)) return failed();
    edit_ns += clock_ns() - stage;
    if (log.value && fprintf(log.value, "%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\n",
        (unsigned long long)step, (unsigned long long)result.src, (unsigned long long)result.dst,
        (unsigned long long)result.old_parent, (unsigned long long)result.old_destination_parent,
        (unsigned long long)result.new_parent, (unsigned long long)result.bridge_child, unsigned(result.suppressed)) < 0) {
      fail(err, errc::io, step, "SPR move log write failed"); return failed();
    }
    if (run.validate_every && step % run.validate_every == 0) {
      stage = clock_ns(); if (!tree.validate(err)) return failed(); periodic_ns += clock_ns() - stage;
    }
    if (run.snapshot_every && step % run.snapshot_every == 0 && step != run.moves) {
      graph variant{}; if (!emit(step, variant)) return failed();
    }
  }
  graph result{};
  if (run.merge) {
    { graph final_variant{}; if (!emit(run.moves, final_variant)) return failed(); }
    if (!merger.snapshot(result, options, err)) return failed();
    payload_copies += result.metrics.copied_bytes; check_peak(result.metrics.virtual_bytes);
  } else if (!emit(run.moves, result)) return failed();
  validation_metrics validation{};
  auto stage = clock_ns();
  if (!validate_semantics(result, options, err, &validation)) return failed();
  const auto final_validation_ns = clock_ns() - stage;
  stage = clock_ns();
  if (run.merge && !save_variant(result, run, run.moves, true, memory, err)) return failed();
  export_ns += clock_ns() - stage;
  const auto done = clock_ns();
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage)) { fail(err, errc::io, 0, "getrusage failed"); return failed(); }
  FILE* out = dump ? stderr : stdout;
  fprintf(out, "metric\tvalue\noperation\tspr\nformat\t%s\nstorage\t%s\ngenomes\t%s\n",
      format, options.storage == storage_backend::chain ? "chain" : "cdra",
      options.genomes == genome_mode::shared ? "shared" : "copied");
  integer(out, "spr_seed", run.seed); integer(out, "spr_final_rng_state", state);
  integer(out, "spr_moves_requested", run.moves); integer(out, "spr_attempts_per_step", run.attempts);
  integer(out, "spr_snapshot_every", run.snapshot_every); integer(out, "spr_validate_every", run.validate_every);
  integer(out, "spr_merge", run.merge); integer(out, "spr_variants_emitted", emitted);
  integer(out, "spr_moves_attempted", tree.metrics.attempted); integer(out, "spr_moves_accepted", tree.metrics.accepted);
  integer(out, "spr_moves_rejected", tree.metrics.rejected); integer(out, "spr_budget_failures", tree.metrics.budget_failures);
  integer(out, "spr_exhausted", tree.metrics.exhausted); integer(out, "spr_local_checks", tree.metrics.local_checks);
  integer(out, "spr_ancestor_steps", tree.metrics.ancestor_steps);
  integer(out, "spr_live_nodes", tree.metrics.live_nodes); integer(out, "spr_live_edges", tree.metrics.live_edges);
  integer(out, "spr_node_slots", tree.node_slots()); integer(out, "spr_edge_slots", tree.edge_slots());
  integer(out, "baseline_nodes", base.nodes.size()); integer(out, "baseline_edges", base.edges.size());
  integer(out, "baseline_leaves", leaf_count(base)); integer(out, "nodes", result.nodes.size());
  integer(out, "edges", result.edges.size()); integer(out, "leaves", leaf_count(result));
  integer(out, "merge_graphs_added", merger.metrics.graphs_added);
  integer(out, "duplicate_nodes", merger.metrics.duplicate_nodes); integer(out, "duplicate_edges", merger.metrics.duplicate_edges);
  integer(out, "workers_requested", options.workers); integer(out, "workers_used", base.metrics.workers_used);
  integer(out, "merge_workers_used", 1);
  seconds(out, "input_seconds", input_done - start); seconds(out, "load_seconds", load_done - start);
  seconds(out, "spr_initialize_seconds", initialized - load_done);
  seconds(out, "initial_merge_seconds", base_merge_done - base_merge_start);
  seconds(out, "spr_edit_seconds", edit_ns); seconds(out, "spr_periodic_validation_seconds", periodic_ns);
  seconds(out, "spr_variant_snapshot_seconds", variant_ns); seconds(out, "spr_snapshot_verification_seconds", verification_ns);
  seconds(out, "merge_seconds", merger.metrics.add_ns); seconds(out, "snapshot_seconds", merger.metrics.snapshot_ns);
  seconds(out, "final_validation_seconds", final_validation_ns); seconds(out, "export_seconds", export_ns);
  seconds(out, "total_seconds", done - start);
  integer(out, "owned_peak_bytes", memory.peak()); integer(out, "owned_live_bytes", memory.current());
  integer(out, "scratch_owned_peak_bytes", memory.scratch_peak()); integer(out, "allocation_count", memory.allocation_count());
  integer(out, "tracked_copy_bytes", memory.tracked_copy_bytes() + payload_copies);
  integer(out, "planned_bytes", base.metrics.planned_bytes + tree.metrics.planned_bytes + merger.metrics.planned_bytes + result.metrics.planned_bytes);
  integer(out, "reserved_bytes", base.metrics.reserved_bytes + tree.metrics.reserved_bytes + merger.metrics.reserved_bytes + result.metrics.reserved_bytes);
  integer(out, "metadata_bytes", base.metrics.metadata_bytes + tree.metrics.metadata_bytes + merger.metrics.metadata_bytes + result.metrics.metadata_bytes);
  integer(out, "virtual_arena_bytes", base.metrics.virtual_bytes + tree.metrics.virtual_bytes + merger.metrics.virtual_bytes + result.metrics.virtual_bytes);
  integer(out, "virtual_arena_peak_bytes", virtual_peak);
  integer(out, "spr_working_index_bytes", tree.metrics.working_index_bytes);
  integer(out, "spr_planned_additional_node_slots", tree.metrics.planned_additional_node_slots);
  integer(out, "spr_inventory_growths", tree.metrics.inventory_growths);
  integer(out, "spr_inventory_copied_bytes", tree.metrics.inventory_copied_bytes);
  integer(out, "index_bytes", tree.metrics.working_index_bytes + merger.metrics.index_bytes + base.genome_storage.index_bytes() + result.genome_storage.index_bytes());
  integer(out, "source_bytes", source.metrics().source_bytes); integer(out, "decoded_bytes", source.metrics().decoded_bytes);
  integer(out, "spool_bytes", source.metrics().spool_bytes); integer(out, "mapped_input_bytes", source.metrics().mapped_bytes);
  integer(out, "stored_leaf_set_nodes", merger.metrics.stored_leaf_set_nodes);
  integer(out, "stored_leaf_set_bytes", merger.metrics.stored_leaf_set_bytes);
  integer(out, "leaf_set_index_bytes", merger.metrics.leaf_set_index_bytes);
  integer(out, "leaf_union_calls", merger.metrics.leaf_union_calls);
  integer(out, "leaf_union_visits", merger.metrics.leaf_union_visits);
  integer(out, "leaf_multiway_calls", merger.metrics.leaf_multiway_calls);
  integer(out, "leaf_multiway_operands", merger.metrics.leaf_multiway_operands);
  integer(out, "leaf_multiway_node_visits", merger.metrics.leaf_multiway_node_visits);
  integer(out, "leaf_multiway_new_branches", merger.metrics.leaf_multiway_new_branches);
  integer(out, "leaf_multiway_workspace_bytes", merger.metrics.leaf_multiway_workspace_bytes);
  integer(out, "leaf_members_enumerated", merger.metrics.leaf_members_enumerated);
  integer(out, "snapshot_clade_assignments", merger.metrics.snapshot_clade_assignments);
  integer(out, "snapshot_plan_bytes", merger.metrics.snapshot_plan_bytes);
  seconds(out, "merge_snapshot_genome_seconds", merger.metrics.snapshot_genome_ns);
  seconds(out, "merge_snapshot_structure_seconds", merger.metrics.snapshot_structure_ns);
  integer(out, "merge_snapshot_genome_branch_visits", merger.metrics.genome_branch_visits);
  integer(out, "merge_snapshot_genome_leaf_visits", merger.metrics.genome_leaf_visits);
  integer(out, "merge_snapshot_genome_shared_entries_skipped", merger.metrics.genome_shared_entries_skipped);
  integer(out, "spr_snapshot_genome_leaf_visits", tree.metrics.genome_leaf_visits);
  integer(out, "spr_snapshot_genome_shared_entries_skipped", tree.metrics.genome_shared_entries_skipped);
  integer(out, "logical_leaf_memberships", merger.metrics.logical_leaf_memberships);
  integer(out, "validation_tree_fast_path", validation.tree_fast_path);
  integer(out, "validation_leaf_set_nodes", validation.leaf_set_nodes);
  integer(out, "validation_leaf_set_index_bytes", validation.leaf_set_index_bytes);
  integer(out, "validation_leaf_multiway_calls", validation.leaf_multiway_calls);
  integer(out, "validation_leaf_multiway_operands", validation.leaf_multiway_operands);
  integer(out, "validation_leaf_multiway_node_visits", validation.leaf_multiway_node_visits);
  integer(out, "validation_leaf_multiway_new_branches", validation.leaf_multiway_new_branches);
  integer(out, "validation_leaf_multiway_workspace_bytes", validation.leaf_multiway_workspace_bytes);
  integer(out, "validation_leaf_union_visits", validation.leaf_union_visits);
  integer(out, "validation_genome_shared_entries_skipped", validation.genome_shared_entries_skipped);
  integer(out, "validation_genome_leaf_visits", validation.genome_leaf_visits);
  integer(out, "peak_rss_kib", uint64_t(usage.ru_maxrss));
  report_snapshot_metrics(out, merger.metrics);
  report_ingestion_metrics(out, merger.metrics);
  report_spr_snapshot_metrics(out, tree.metrics);
  fprintf(out, "semantic_validation\tpass\nexact_snapshot_verification\tpass\n");
  if (dump && !dump_graph(result, STDOUT_FILENO, err)) return failed();
  return ferror(out) ? 1 : 0;
}
