#include "scored_spr_cli.hpp"
#include "ingestion_metrics.hpp"
#include "snapshot_metrics.hpp"

#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/scored_spr_session.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/owned_object_array.hpp>
#include <ogi/io/owned_buffered_fd_sink.hpp>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/resource.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
uint64_t add(uint64_t a, uint64_t b) { return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b; }
void integer(FILE* out, const char* key, uint64_t value) {
  fprintf(out, "%s\t%llu\n", key, (unsigned long long)value);
}
void seconds(FILE* out, const char* key, uint64_t value) {
  fprintf(out, "%s\t%.9f\n", key, double(value) / 1e9);
}
const char* status_name(scored_spr_status status) {
  switch (status) {
    case scored_spr_status::pending: return "pending";
    case scored_spr_status::running: return "running";
    case scored_spr_status::scored: return "scored";
    case scored_spr_status::exhausted: return "exhausted";
    case scored_spr_status::failed: return "failed";
    case scored_spr_status::cancelled: return "cancelled";
  }
  return "invalid";
}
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
uint64_t leaves(const graph& graph) {
  uint64_t result{};
  for (uint64_t i = 0; i < graph.nodes.size(); ++i) result += graph.nodes[i].kind == node_kind::leaf;
  return result;
}
struct owned_job {
  memory_budget work_memory, output_memory;
  graph snapshot{}, output{};
  explicit owned_job(uint64_t limit) noexcept : work_memory{limit}, output_memory{limit} {}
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
using owner_array=ogi::owned_object_array<owned_job>;
void budget_metrics(FILE* out, const char* prefix, const memory_budget& memory) {
  char key[192]{};
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  number("owned_live_bytes", memory.current()); number("owned_peak_bytes", memory.peak());
  number("scratch_owned_peak_bytes", memory.scratch_peak());
  number("allocation_count", memory.allocation_count()); number("tracked_copy_bytes", memory.tracked_copy_bytes());
}
void fitch_metrics_report(FILE* out, const char* prefix, const fitch_metrics& m,
                          const fitch_validation_metrics& v) {
  char key[192]{};
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  auto time = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s_seconds", prefix, field); seconds(out, key, value);
  };
#define NUMBER(field) number(#field, m.field)
  NUMBER(nodes); NUMBER(edges); NUMBER(leaves); NUMBER(active_sites); NUMBER(tiles); NUMBER(dp_passes);
  NUMBER(node_site_cells); NUMBER(edge_site_cells); NUMBER(leaf_lookups); NUMBER(source_score);
  NUMBER(source_ua_score); NUMBER(score); NUMBER(ua_score); NUMBER(mutations); NUMBER(alleles);
  NUMBER(workspace_bytes); NUMBER(payload_copied_bytes);
#undef NUMBER
#define WORK(field) number("genome_" #field, m.genome.field)
  WORK(branch_visits); WORK(leaf_visits); WORK(shared_subtrees_skipped); WORK(shared_entries_skipped);
#undef WORK
#define TIME(field) time(#field, m.field##_ns)
  TIME(discovery); TIME(count); TIME(emit); TIME(finalize); TIME(total);
#undef TIME
#define VALID(field) number("validation_" #field, v.field)
  VALID(nodes); VALID(edges); VALID(leaves); VALID(active_sites); VALID(score); VALID(ua_score);
  VALID(tiles); VALID(node_site_cells); VALID(edge_site_cells); VALID(workspace_bytes);
#undef VALID
#define VWORK(field) number("validation_genome_" #field, v.genome.field)
  VWORK(branch_visits); VWORK(leaf_visits); VWORK(shared_subtrees_skipped); VWORK(shared_entries_skipped);
#undef VWORK
  time("validation_semantics", v.semantics_ns); time("validation_policy", v.policy_ns);
  time("validation_total", v.total_ns);
}
void report_job(FILE* out, const scored_spr_job& job, const char* outer = "") {
  char prefix[96]{}, key[192]{};
  snprintf(prefix, sizeof(prefix), "%sscored_spr_%llu_", outer, (unsigned long long)job.id);
  snprintf(key, sizeof(key), "%sstatus", prefix);
  fprintf(out, "%s\t%s\n", key, status_name(job.status));
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  auto time = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s_seconds", prefix, field); seconds(out, key, value);
  };
  const auto& m = job.metrics;
  number("source_mutations", job.snapshot->mutations.size());
  number("source_alleles", job.snapshot->alleles.size());
#define NUMBER(field) number(#field, m.field)
  NUMBER(initial_state); NUMBER(final_state); NUMBER(attempted); NUMBER(rejected); NUMBER(accepted);
#undef NUMBER
#define MOVE(field) number(#field, m.move.field)
  MOVE(src); MOVE(dst); MOVE(old_parent); MOVE(old_destination_parent); MOVE(new_parent);
  MOVE(bridge_child); MOVE(suppressed); MOVE(removed_count); MOVE(new_count);
#undef MOVE
  for (uint32_t i = 0; i < m.move.removed_count; ++i) {
    char field[64]{}; snprintf(field, sizeof(field), "removed_edge_%u", i); number(field, m.move.removed_edges[i]);
  }
  for (uint32_t i = 0; i < m.move.new_count; ++i) {
    char field[64]{}; snprintf(field, sizeof(field), "new_edge_%u", i); number(field, m.move.new_edges[i]);
  }
  for (uint64_t i = 0; i < m.attempted; ++i) {
    const auto& proposal = job.proposals[size_t(i)];
    auto item = [&](const char* field, uint64_t value) {
      snprintf(key, sizeof(key), "%sproposal_%llu_%s", prefix, (unsigned long long)proposal.attempt, field);
      integer(out, key, value);
    };
    item("state_before", proposal.state_before); item("state_after", proposal.state_after);
    item("src", proposal.src); item("dst", proposal.dst); item("code", unsigned(proposal.code));
    item("offset", proposal.offset); item("accepted", proposal.accepted);
  }
#define TIME(field) time(#field, m.field##_ns)
  TIME(initialize); TIME(proposal); TIME(snapshot); TIME(snapshot_verify); TIME(snapshot_semantics); TIME(fitch_prepare);
#undef TIME
  time("candidate_total", m.total_ns);
  fitch_metrics_report(out, prefix, m.reassignment, m.validation);
  number("error_code", unsigned(job.problem.code)); number("error_offset", job.problem.offset);
  const auto& w = m.working;
#define WORKING(field) number("working_" #field, w.field)
  WORKING(attempted); WORKING(accepted); WORKING(rejected); WORKING(exhausted); WORKING(local_checks);
  WORKING(ancestor_steps); WORKING(initial_nodes); WORKING(initial_edges); WORKING(live_nodes); WORKING(live_edges);
  WORKING(node_slots); WORKING(edge_slots); WORKING(planned_bytes); WORKING(reserved_bytes);
  WORKING(metadata_bytes); WORKING(virtual_bytes); WORKING(planned_additional_node_slots);
  WORKING(inventory_growths); WORKING(inventory_copied_bytes); WORKING(snapshot_calls); WORKING(snapshot_failures);
  WORKING(snapshot_plan_bytes); WORKING(snapshot_mutation_count_edges); WORKING(snapshot_mutation_write_edges);
  WORKING(snapshot_mutation_count); WORKING(snapshot_mutation_write); WORKING(snapshot_transfer_roots);
  WORKING(snapshot_transfer_source_branches); WORKING(snapshot_transfer_map_slots); WORKING(snapshot_transfer_map_bytes);
#undef WORKING
  number("working_index_bytes", w.working_index_bytes);
  time("working_validation", w.validation_ns);
  auto geometry = [&](const char* kind, const graph& graph) {
    auto field = [&](const char* name, uint64_t value) {
      char label[96]{}; snprintf(label, sizeof(label), "%s_%s", kind, name); number(label, value);
    };
    field("nodes", graph.nodes.size()); field("edges", graph.edges.size());
    if (*outer) {
      field("mutations", graph.mutations.size()); field("alleles", graph.alleles.size());
    }
    field("planned_bytes", graph.pool.metrics.planned_bytes); field("reserved_bytes", graph.pool.metrics.reserved_bytes);
    field("metadata_bytes", graph.pool.metrics.metadata_bytes); field("virtual_bytes", graph.pool.metrics.virtual_bytes);
    field("index_bytes", graph.genome_storage.index_bytes());
  };
  geometry("snapshot", *job.snapshot); geometry("output", *job.output);
  char budget_prefix[112]{};
  snprintf(budget_prefix, sizeof(budget_prefix), "%swork_", prefix);
  budget_metrics(out, budget_prefix, *job.options.snapshot.memory);
  snprintf(budget_prefix, sizeof(budget_prefix), "%soutput_", prefix);
  budget_metrics(out, budget_prefix, *job.options.output.memory);
}

class map_writer {
  buffer<uint8_t> bytes_;
  ogi::io::owned_buffered_fd_sink sink_{};
  error& err_;
 public:
  map_writer(memory_budget& memory, error& err) : bytes_{memory, true}, err_{err} {}
  bool open(const char* path) {
    if (!bytes_.resize(65536, err_)) return false;
    if (sink_.open_exclusive(path)) return fail(err_, errc::io, 0, "cannot exclusively create scored-SPR Fitch map");
    return !sink_.bind_buffer({bytes_.data(), bytes_.size()}) ||
      fail(err_, errc::io, 0, "scored-SPR map write failed");
  }
  bool flush() {
    return !sink_.flush() || fail(err_, errc::io, 0, "scored-SPR map write failed");
  }
  bool byte(uint8_t value) {
    return !sink_.byte(value) || fail(err_, errc::io, 0, "scored-SPR map write failed");
  }
  bool integer(uint64_t value) {
    for (unsigned shift = 0; shift < 64; shift += 8) if (!byte(uint8_t(value >> shift))) return false;
    return true;
  }
  bool finish() {
    return !sink_.finish()||fail(err_,errc::io,0,
      sink_.error_operation()==ogi::io::owned_buffered_fd_operation::close?
        "scored-SPR map close failed":"scored-SPR map write failed");
  }
};
bool path_for(buffer<char>& path, const char* prefix, const char* suffix, error& err) {
  const auto prefix_size = strlen(prefix), suffix_size = strlen(suffix);
  if (prefix_size > __SIZE_MAX__ - suffix_size - 1)
    return fail(err, errc::overflow, 0, "scored-SPR export path overflow");
  if (!path.resize(prefix_size + suffix_size + 1, err)) return false;
  const ogi::string_view fragments[]{{prefix, prefix_size}, {suffix, suffix_size}};
  if (!ogi::try_build_c_string(path.data(), path.size(), fragments, 2))
    return fail(err, errc::overflow, 0, "scored-SPR export path overflow");
  return true;
}
bool save_map(const graph& source, const graph& output, uint64_t id, const char* path,
              memory_budget& memory, error& err) {
  map_writer out{memory, err};
  if (!out.open(path)) return false;
  const uint8_t magic[] = {'O', 'G', 'I', 'F', 'M', 'A', 'P', '1'};
  for (auto byte : magic) if (!out.byte(byte)) return false;
  if (!out.integer(id) || !out.integer(source.nodes.size()) || !out.integer(source.edges.size()) ||
      !out.integer(output.nodes.size()) || !out.integer(output.edges.size())) return false;
  for (uint64_t i = 0; i < output.nodes.size(); ++i) if (!out.integer(i)) return false;
  for (uint64_t i = 0; i < output.edges.size(); ++i) if (!out.integer(i)) return false;
  return out.finish();
}
struct text_file {
  FILE* value{};
  ~text_file() { if (value) fclose(value); }
  bool open(const char* path, error& err) {
    value = fopen(path, "wx");
    if (!value) return fail(err, errc::io, 0, "cannot exclusively create scored-SPR proof ledger");
    setvbuf(value, nullptr, _IONBF, 0); return true;
  }
  bool finish(error& err) {
    const bool bad = ferror(value); auto* file = value; value = nullptr;
    const auto closed = fclose(file);
    return (!bad && closed == 0) || fail(err, errc::io, 0, "scored-SPR proof ledger write failed");
  }
};
bool save_ledgers(const scored_spr_job* jobs, size_t count, const scored_spr_selection& selected,
                  uint64_t incumbent_score, uint64_t seed, const char* prefix,
                  memory_budget& memory, error& err) {
  if (!prefix) return true;
  buffer<char> path{memory, true}; text_file proposals{}, selection{};
  if (!path_for(path, prefix, ".proposals.tsv", err) || !proposals.open(path.data(), err) ||
      !path_for(path, prefix, ".selection.tsv", err) || !selection.open(path.data(), err)) return false;
  fprintf(proposals.value, "id\tattempt\tstate_before\tstate_after\tsrc\tdst\tcode\toffset\taccepted\n");
  fprintf(selection.value, "id\tstatus\tcampaign_seed\tinitial_state\tfinal_state\tattempted\trejected\taccepted\tsrc\tdst\tsource_score\tscore\tua_score\tselected\tincumbent_score\timproved\tselected_id\tselected_slot\tselected_score\terror_code\terror_offset\n");
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto& m = job.metrics;
    for (uint64_t at = 0; at < m.attempted; ++at) {
      const auto& p = job.proposals[size_t(at)];
      fprintf(proposals.value, "%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\t%llu\t%u\n",
              (unsigned long long)job.id, (unsigned long long)p.attempt,
              (unsigned long long)p.state_before, (unsigned long long)p.state_after,
              (unsigned long long)p.src, (unsigned long long)p.dst, unsigned(p.code),
              (unsigned long long)p.offset, unsigned(p.accepted));
    }
    fprintf(selection.value, "%llu\t%s\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\t%llu\t%u\t%llu\t%llu\t%llu\t%u\t%llu\n",
            (unsigned long long)job.id, status_name(job.status), (unsigned long long)seed,
            (unsigned long long)m.initial_state, (unsigned long long)m.final_state,
            (unsigned long long)m.attempted, (unsigned long long)m.rejected, (unsigned long long)m.accepted,
            (unsigned long long)m.move.src, (unsigned long long)m.move.dst,
            (unsigned long long)m.reassignment.source_score, (unsigned long long)m.reassignment.score,
            (unsigned long long)m.reassignment.ua_score, unsigned(selected.improved && selected.slot == i),
            (unsigned long long)incumbent_score, unsigned(selected.improved),
            (unsigned long long)selected.id, (unsigned long long)selected.slot,
            (unsigned long long)selected.score, unsigned(job.problem.code), (unsigned long long)job.problem.offset);
  }
  return proposals.finish(err) && selection.finish(err);
}
bool save_candidates(const scored_spr_job* jobs, size_t count, const char* prefix, buffer<char>& path,
                     memory_budget& memory, error& err) {
  char suffix[128]{};
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    if (job.status != scored_spr_status::scored) continue;
    snprintf(suffix, sizeof(suffix), ".candidate-%llu.snapshot.pb", (unsigned long long)job.id);
    if (!path_for(path, prefix, suffix, err) || !save_native(*job.snapshot, path.data(), memory, err)) return false;
    snprintf(suffix, sizeof(suffix), ".candidate-%llu.spr.tsv", (unsigned long long)job.id);
    text_file moves{};
    if (!path_for(path, prefix, suffix, err) || !moves.open(path.data(), err)) return false;
    const auto& m = job.metrics.move;
    fprintf(moves.value, "step\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n1\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\n",
            (unsigned long long)m.src, (unsigned long long)m.dst, (unsigned long long)m.old_parent,
            (unsigned long long)m.old_destination_parent, (unsigned long long)m.new_parent,
            (unsigned long long)m.bridge_child, unsigned(m.suppressed));
    if (!moves.finish(err)) return false;
    snprintf(suffix, sizeof(suffix), ".candidate-%llu.fitch.pb", (unsigned long long)job.id);
    if (!path_for(path, prefix, suffix, err) || !save_native(*job.output, path.data(), memory, err)) return false;
    snprintf(suffix, sizeof(suffix), ".candidate-%llu.fitch.map", (unsigned long long)job.id);
    if (!path_for(path, prefix, suffix, err) ||
        !save_map(*job.snapshot, *job.output, job.id, path.data(), memory, err)) return false;
  }
  return true;
}
bool save_proofs(const graph& source, const graph& incumbent, const graph& merged,
                  const scored_spr_job* jobs, size_t count, const scored_spr_selection& selected,
                  uint64_t incumbent_score, const scored_spr_run_options& run,
                  memory_budget& memory, error& err) {
  if (!run.save_prefix) return true;
  buffer<char> path{memory, true};
  if (!path_for(path, run.save_prefix, ".incumbent.pb", err) ||
      !save_native(incumbent, path.data(), memory, err) ||
      !path_for(path, run.save_prefix, ".incumbent.map", err) ||
      !save_map(source, incumbent, 0, path.data(), memory, err) ||
      !save_candidates(jobs, count, run.save_prefix, path, memory, err)) return false;
  return save_ledgers(jobs, count, selected, incumbent_score, run.seed, run.save_prefix, memory, err) &&
    path_for(path, run.save_prefix, ".merged.pb", err) && save_native(merged, path.data(), memory, err);
}

text_ref sample(const graph& graph, uint64_t id) {
  const auto& node = graph.nodes[id];
  return node.compat_sample_present ? node.compat_sample :
    node.sample_count ? graph.samples[node.samples_begin] : text_ref{};
}
bool text_equal(const graph& left, text_ref a, const graph& right, text_ref b) {
  if (a.size != b.size) return false;
  for (uint64_t i = 0; i < a.size; ++i)
    if (left.strings[a.offset + i] != right.strings[b.offset + i]) return false;
  return true;
}
bool verify_merge_leaves(const graph& incumbent, const graph& merged, memory_budget& memory,
                          error& err) {
  if (!text_equal(incumbent, incumbent.reference_sequence, merged, merged.reference_sequence) ||
      leaves(incumbent) != leaves(merged))
    return fail(err, errc::invalid_graph, 0, "scored-SPR merge changed reference or leaf count");
  const auto count = leaves(incumbent);
  if (count > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "scored-SPR leaf index overflow");
  size_t capacity = 1;
  while (capacity < count * 2) {
    if (capacity > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "scored-SPR leaf index overflow");
    capacity *= 2;
  }
  buffer<uint64_t> index{memory, true}; buffer<uint8_t> seen{memory, true};
  if (!index.resize(capacity, err) || !seen.resize(size_t(incumbent.nodes.size()), err)) return false;
  auto hash = [](const graph& graph, text_ref name) {
    uint64_t value = 0xcbf29ce484222325ULL;
    for (uint64_t i = 0; i < name.size; ++i) value = (value ^ graph.strings[name.offset + i]) * 0x100000001b3ULL;
    return value;
  };
  for (uint64_t i = 0; i < incumbent.nodes.size(); ++i) if (incumbent.nodes[i].kind == node_kind::leaf) {
    auto slot = size_t(hash(incumbent, sample(incumbent, i))) & (capacity - 1);
    while (index[slot]) slot = (slot + 1) & (capacity - 1);
    index[slot] = i + 1;
  }
  for (uint64_t i = 0; i < merged.nodes.size(); ++i) if (merged.nodes[i].kind == node_kind::leaf) {
    const auto name = sample(merged, i); auto slot = size_t(hash(merged, name)) & (capacity - 1);
    while (index[slot] && !text_equal(incumbent, sample(incumbent, index[slot] - 1), merged, name))
      slot = (slot + 1) & (capacity - 1);
    if (!index[slot] || seen[size_t(index[slot] - 1)])
      return fail(err, errc::invalid_graph, i, "scored-SPR merge changed or duplicated a sample identity");
    const auto source = index[slot] - 1; seen[size_t(source)] = 1;
    int comparison{};
    if (!incumbent.genome_storage.compare(incumbent.nodes[source].genome, merged.genome_storage,
          merged.nodes[i].genome, comparison, err)) return false;
    if (comparison) return fail(err, errc::invalid_graph, i, "scored-SPR merge changed a sample genome");
  }
  return true;
}

void report_budget(FILE* out, const char* prefix, const scored_spr_budget_observation& memory) {
  char key[192]{};
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  number("limit_bytes", memory.limit); number("owned_live_bytes", memory.current);
  number("owned_peak_bytes", memory.peak); number("scratch_owned_peak_bytes", memory.scratch_peak);
  number("allocation_count", memory.allocations); number("tracked_copy_bytes", memory.copies);
}
void report_geometry(FILE* out, const char* prefix, const graph& graph) {
  char key[192]{};
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  number("nodes", graph.nodes.size()); number("edges", graph.edges.size());
  number("mutations", graph.mutations.size()); number("alleles", graph.alleles.size());
  number("planned_bytes", graph.pool.metrics.planned_bytes); number("reserved_bytes", graph.pool.metrics.reserved_bytes);
  number("metadata_bytes", graph.pool.metrics.metadata_bytes); number("virtual_bytes", graph.pool.metrics.virtual_bytes);
  number("index_bytes", graph.genome_storage.index_bytes());
}
void report_round(FILE* out, const scored_spr_round_record& round,
                  const scored_spr_job* jobs, size_t count) {
  char prefix[96]{}, key[192]{};
  snprintf(prefix, sizeof(prefix), "session_round_%llu_", (unsigned long long)round.round);
  auto number = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s", prefix, field); integer(out, key, value);
  };
  auto time = [&](const char* field, uint64_t value) {
    snprintf(key, sizeof(key), "%s%s_seconds", prefix, field); seconds(out, key, value);
  };
  number("previous_generation", round.generation_before); number("generation", round.generation_after);
  number("incumbent_score", round.score_before); number("score", round.score_after);
  number("improved", round.selection.improved); number("selected_id", round.selection.id);
  number("selected_slot", round.selection.slot); number("selected_score", round.selection.score);
  number("committed", round.completed); number("promoted", round.promoted);
  number("merge_graphs_before", round.merge_graphs_before); number("merge_graphs_after", round.merge_graphs_after);
  number("aggregate_reserved_bytes", round.aggregate_admission_bytes);
  number("batch_aggregate_reserved_bytes", round.batch.aggregate_reserved_bytes);
  number("owned_live_bytes", round.owned_live_bytes); number("retained_virtual_bytes", round.retained_virtual_bytes);
  number("error_code", unsigned(round.problem.code)); number("error_offset", round.problem.offset);
#define BATCH(field) number(#field, round.batch.field)
  BATCH(workers_requested); BATCH(workers_used); BATCH(submitted); BATCH(succeeded); BATCH(scored);
  BATCH(exhausted); BATCH(failed); BATCH(cancelled); BATCH(queue_capacity); BATCH(queue_bytes);
  BATCH(stack_bytes); BATCH(frame_bytes); BATCH(scope_bytes); BATCH(control_bytes);
  BATCH(planned_bytes); BATCH(reserved_bytes); BATCH(metadata_bytes); BATCH(index_bytes); BATCH(virtual_bytes);
#undef BATCH
  time("retirement", round.retirement_ns); time("selection", round.selection_ns);
  time("merge", round.merge_ns); time("total", round.total_ns);
  time("executor_prepare", round.batch.prepare_ns); time("batch", round.batch.batch_ns);
  if (count) {
    char source_prefix[112]{}; snprintf(source_prefix, sizeof(source_prefix), "%ssource_", prefix);
    report_geometry(out, source_prefix, *jobs[0].incumbent);
  }
  for (size_t i = 0; i < count; ++i) report_job(out, jobs[i], prefix);
}
bool save_session_round(const graph& source, const scored_spr_job* jobs, size_t count,
                        const scored_spr_round_record& round, const scored_spr_run_options& run,
                        memory_budget& memory, error& err) {
  if (!run.save_prefix) return true;
  buffer<char> prefix{memory, true}, path{memory, true}; char suffix[96]{};
  snprintf(suffix, sizeof(suffix), ".round-%llu", (unsigned long long)round.round);
  if (!path_for(prefix, run.save_prefix, suffix, err) ||
      !path_for(path, prefix.data(), ".incumbent.pb", err) ||
      !save_native(source, path.data(), memory, err) ||
      !path_for(path, prefix.data(), ".incumbent.map", err) ||
      !save_map(source, source, 0, path.data(), memory, err) ||
      !save_candidates(jobs, count, prefix.data(), path, memory, err)) return false;
  return save_ledgers(jobs, count, round.selection, round.score_before,
                      scored_spr_seed(run.seed, round.round), prefix.data(), memory, err);
}

int run_session(const char* input_path, const char* format, const char* reference_path,
                 const load_options& options, const input_limits& limits,
                 memory_budget& memory, const scored_spr_run_options& run, bool dump) {
  error err{};
  auto failed = [&]() {
    fprintf(stderr, "ogi-phylo scored SPR session: %s (code %u, offset %llu)\n", err.message,
            unsigned(err.code), (unsigned long long)err.offset); return 1;
  };
  if (!input_path || !format || !run.rounds || !run.candidates || run.candidates > 64 ||
      !run.workers || run.workers > 64 || !run.job_bytes || !run.merge_bytes ||
      !run.max_attempts || !run.algorithm.tile_sites) {
    fail(err, errc::unsupported, 0, "scored SPR session needs bounded rounds, 1..64 candidates/workers and positive quotas");
    return failed();
  }
  const auto started = clock_ns();
  graph source{}; buffer<uint8_t> reference{memory};
  uint64_t source_bytes{}, decoded_bytes{}, spool_bytes{}, mapped_bytes{}, codec_peak{};
  uint64_t input_ns{}, load_ns{}, export_ns{}, initial_export_quota{}, final_export_quota{};
  const auto input_started = clock_ns();
  if (reference_path) {
    input_source ref{};
    if (!ref.open(reference_path, limits, memory, err) || !reference_bytes(ref.view(), reference, err)) return failed();
  }
  {
    input_source input{};
    if (!input.open(input_path, limits, memory, err)) return failed();
    const auto input_done = clock_ns(); input_ns = input_done - input_started;
    const bool loaded = !strcmp(format, "native") ? load_native(input.view(), options, source, err) :
      load_usher(input.view(), {reference.data(), reference.size(), 0}, options, source, err);
    if (!loaded || !finalize_graph(source, options, err)) return failed();
    load_ns = clock_ns() - input_done;
    source_bytes = input.metrics().source_bytes; decoded_bytes = input.metrics().decoded_bytes;
    spool_bytes = input.metrics().spool_bytes; mapped_bytes = input.metrics().mapped_bytes;
    codec_peak = input.metrics().codec_peak_bytes;
  }
  scored_spr_session_options session_options{};
  session_options.graphs = options; session_options.algorithm = run.algorithm;
  session_options.batch.memory = &memory; session_options.batch.workers = run.workers;
  session_options.batch.aggregate_owned_bytes = memory.limit();
  session_options.rounds = run.rounds; session_options.candidates = run.candidates;
  session_options.seed = run.seed; session_options.max_attempts = run.max_attempts;
  session_options.job_bytes = run.job_bytes; session_options.merge_bytes = run.merge_bytes;
  scored_spr_session session{};
  if (!session.initialize(source, session_options, err)) return failed();
  const auto source_done = clock_ns();
  const auto normalization_budget = session.output_budget(0);
  scored_spr_budget_observation export_history{};
  auto account_export = [&](const memory_budget& budget) {
    if (budget.limit() > export_history.limit) export_history.limit = budget.limit();
    export_history.current = add(export_history.current, budget.current());
    // Fresh phase budgets never overlap. MAX is their simultaneous peak bound.
    if (budget.peak() > export_history.peak) export_history.peak = budget.peak();
    if (budget.scratch_peak() > export_history.scratch_peak) export_history.scratch_peak = budget.scratch_peak();
    export_history.allocations = add(export_history.allocations, budget.allocation_count());
    export_history.copies = add(export_history.copies, budget.tracked_copy_bytes());
  };
  text_file journal{};
  if (run.save_prefix) {
    const auto live = session.metrics().owned_live_bytes;
    if (live >= memory.limit()) { fail(err, errc::resource_limit, 0, "session initial proof has no export quota"); return failed(); }
    memory_budget export_memory{memory.limit() - live};
    initial_export_quota = export_memory.limit();
    const auto export_started = clock_ns();
    {
      buffer<char> path{export_memory, true};
      if (!path_for(path, run.save_prefix, ".normalized.pb", err) ||
          !save_native(*session.incumbent(), path.data(), export_memory, err) ||
          !path_for(path, run.save_prefix, ".normalized.map", err) ||
          !save_map(source, *session.incumbent(), 0, path.data(), export_memory, err) ||
          !path_for(path, run.save_prefix, ".session.tsv", err) || !journal.open(path.data(), err)) return failed();
      fprintf(journal.value, "round\tprevious_generation\tgeneration\tincumbent_score\timproved\tselected_id\tselected_slot\tselected_score\tcommitted\terror_code\terror_offset\n");
    }
    export_ns += clock_ns() - export_started; account_export(export_memory);
  }
  FILE* out = dump ? stderr : stdout;
  fprintf(out, "metric\tvalue\noperation\tscored_spr_session\nformat\t%s\nstorage\t%s\ngenomes\t%s\n", format,
          options.storage == storage_backend::chain ? "chain" : "cdra",
          options.genomes == genome_mode::shared ? "shared" : "copied");
  report_geometry(out, "session_source_graph_", source);
  report_geometry(out, "session_normalized_graph_", *session.incumbent());
  for (uint64_t round = 0; round < run.rounds; ++round) {
    const bool ok = session.run_round(err); const auto original = err;
    size_t round_count{}, count{};
    const auto* records = session.round_journal(round_count);
    const auto* jobs = session.last_round(count);
    if (round_count) {
      const auto& record = records[round_count - 1];
      report_round(out, record, jobs, count);
      if (journal.value) fprintf(journal.value, "%llu\t%llu\t%llu\t%llu\t%u\t%llu\t%llu\t%llu\t%u\t%u\t%llu\n",
        (unsigned long long)record.round, (unsigned long long)record.generation_before,
        (unsigned long long)record.generation_after, (unsigned long long)record.score_before,
        unsigned(record.selection.improved), (unsigned long long)record.selection.id,
        (unsigned long long)record.selection.slot, (unsigned long long)record.selection.score,
        unsigned(record.completed), unsigned(record.problem.code), (unsigned long long)record.problem.offset);
      if (run.save_prefix && session.last_round_source()) {
        const auto live = session.metrics().owned_live_bytes;
        memory_budget export_memory{live < memory.limit() ? memory.limit() - live : 0};
        char quota_key[128]{};
        snprintf(quota_key, sizeof(quota_key), "session_round_%llu_export_budget_bytes", (unsigned long long)round);
        integer(out, quota_key, export_memory.limit());
        error proof_error{}; const auto export_started = clock_ns();
        const bool exported = save_session_round(*session.last_round_source(), jobs, count, record,
                                                 run, export_memory, proof_error);
        export_ns += clock_ns() - export_started; account_export(export_memory);
        if (!exported) {
          if (ok) { err = proof_error; return failed(); }
          fprintf(stderr, "ogi-phylo scored SPR session proof: %s\n", proof_error.message);
        }
      }
    }
    if (!ok) { err = original; return failed(); }
  }
  const auto live_before_final = session.metrics().owned_live_bytes;
  if (live_before_final >= memory.limit()) { fail(err, errc::resource_limit, 0, "session final snapshot has no quota"); return failed(); }
  memory_budget final_memory{memory.limit() - live_before_final}; graph merged{};
  auto final_options = options; final_options.memory = &final_memory;
  if (!session.snapshot_merged(merged, final_options, err)) return failed();
  const auto leaf_started = clock_ns();
  if (!verify_merge_leaves(*session.incumbent(), merged, final_memory, err)) return failed();
  const auto leaf_ns = clock_ns() - leaf_started;
  if (run.save_prefix) {
    const auto live = add(session.metrics().owned_live_bytes, final_memory.current());
    if (live >= memory.limit()) { fail(err, errc::resource_limit, 0, "session final proof has no export quota"); return failed(); }
    memory_budget export_memory{memory.limit() - live};
    final_export_quota = export_memory.limit();
    const auto export_started = clock_ns();
    {
      buffer<char> path{export_memory, true};
      if (!path_for(path, run.save_prefix, ".merged.pb", err) ||
          !save_native(merged, path.data(), export_memory, err) || !journal.finish(err)) return failed();
    }
    export_ns += clock_ns() - export_started; account_export(export_memory);
  }
  const auto done = clock_ns(); const auto m = session.metrics();
  const auto& merge = session.merge_observations();
  // Partition only disjoint synchronous phases. Candidate/normalization/merge
  // sub-observations already live inside source-stage and round totals.
  uint64_t partition = add(source_done - started, add(m.final_snapshot_ns,
    add(m.final_validation_ns, add(leaf_ns, export_ns))));
  size_t phase_round_count{};
  const auto* phase_rounds = session.round_journal(phase_round_count);
  for (size_t i = 0; i < phase_round_count; ++i) partition = add(partition, phase_rounds[i].total_ns);
  const auto whole_ns = done - started;
  if (partition > whole_ns) {
    fail(err, errc::invalid_graph, 0, "session disjoint phases exceed whole wall time"); return failed();
  }
#define RUN(field) integer(out, "session_" #field, run.field)
  RUN(rounds); RUN(candidates); RUN(seed); RUN(max_attempts);
#undef RUN
  integer(out, "session_job_budget_bytes", run.job_bytes); integer(out, "session_merge_budget_bytes", run.merge_bytes);
  integer(out, "session_aggregate_budget_bytes", memory.limit()); integer(out, "session_normalization_count", 1);
  integer(out, "session_final_budget_bytes", final_memory.limit());
  integer(out, "session_initial_export_budget_bytes", initial_export_quota);
  integer(out, "session_final_export_budget_bytes", final_export_quota);
  integer(out, "session_tile_sites", run.algorithm.tile_sites);
  integer(out, "session_max_active_sites", run.algorithm.max_active_sites);
  integer(out, "session_max_node_site_work", run.algorithm.max_node_site_work);
#define METRIC(field) integer(out, "session_" #field, m.field)
  METRIC(attempted_rounds); METRIC(completed_rounds); METRIC(promotions); METRIC(generation);
  METRIC(initial_score); METRIC(score); METRIC(runtime_virtual_bytes); METRIC(aggregate_admission_bytes);
#undef METRIC
  integer(out, "session_output_owner_slots", run.candidates + 1); integer(out, "session_work_owner_slots", run.candidates);
  integer(out, "session_workers_requested", run.workers); integer(out, "session_workers_used", run.workers);
  integer(out, "baseline_nodes", source.nodes.size()); integer(out, "baseline_edges", source.edges.size());
  integer(out, "baseline_leaves", leaves(source)); integer(out, "nodes", merged.nodes.size());
  integer(out, "edges", merged.edges.size()); integer(out, "leaves", leaves(merged));
  integer(out, "merge_graphs_added", merge.graphs_added); integer(out, "duplicate_nodes", merge.duplicate_nodes);
  integer(out, "duplicate_edges", merge.duplicate_edges); integer(out, "merge_workers_used", 1);
  integer(out, "workers_requested", options.workers); integer(out, "workers_used", source.metrics.workers_used);
  integer(out, "aggregate_reserved_bytes", m.aggregate_admission_bytes);
  integer(out, "owned_live_bytes", add(m.owned_live_bytes, final_memory.current()));
  integer(out, "owned_peak_upper_bound_bytes", add(m.owned_peak_upper_bound_bytes, add(final_memory.peak(), export_history.peak)));
  integer(out, "scratch_peak_upper_bound_bytes", add(m.scratch_peak_upper_bound_bytes, add(final_memory.scratch_peak(), export_history.scratch_peak)));
  integer(out, "allocation_count", add(m.allocation_count, add(final_memory.allocation_count(), export_history.allocations)));
  integer(out, "tracked_copy_bytes", add(m.tracked_copy_bytes, add(final_memory.tracked_copy_bytes(), export_history.copies)));
  integer(out, "planned_bytes", add(m.acquired_planned_bytes, merged.pool.metrics.planned_bytes));
  integer(out, "reserved_bytes", add(m.acquired_reserved_bytes, merged.pool.metrics.reserved_bytes));
  integer(out, "metadata_bytes", add(m.acquired_metadata_bytes, merged.pool.metrics.metadata_bytes));
  integer(out, "index_bytes", add(m.retained_index_bytes, merged.genome_storage.index_bytes()));
  const auto retained_virtual = add(m.retained_virtual_bytes, merged.pool.metrics.virtual_bytes);
  integer(out, "virtual_arena_bytes", retained_virtual);
  integer(out, "acquired_virtual_arena_bytes", add(m.acquired_virtual_bytes, merged.pool.metrics.virtual_bytes));
  integer(out, "virtual_arena_peak_upper_bound_bytes", m.virtual_peak_upper_bound_bytes > retained_virtual ? m.virtual_peak_upper_bound_bytes : retained_virtual);
  integer(out, "source_bytes", source_bytes); integer(out, "decoded_bytes", decoded_bytes);
  integer(out, "spool_bytes", spool_bytes); integer(out, "mapped_input_bytes", mapped_bytes); integer(out, "codec_peak_bytes", codec_peak);
  integer(out, "source_payload_copied_bytes", source.metrics.copied_bytes);
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage)) { fail(err, errc::io, 0, "getrusage failed"); return failed(); }
  integer(out, "max_rss_kib", uint64_t(usage.ru_maxrss));
  seconds(out, "input_seconds", input_ns); seconds(out, "load_seconds", load_ns);
  seconds(out, "source_stage_seconds", source_done - started); seconds(out, "session_normalization_seconds", m.normalization_ns);
  seconds(out, "session_candidate_seconds", m.candidate_ns); seconds(out, "session_merge_seconds", m.merge_ns);
  seconds(out, "session_retirement_seconds", m.retirement_ns);
  seconds(out, "session_merge_snapshot_seconds", m.final_snapshot_ns);
  seconds(out, "session_final_validation_seconds", add(m.final_validation_ns, leaf_ns));
  seconds(out, "session_controller_overhead_seconds", whole_ns - partition);
  seconds(out, "export_seconds", export_ns); seconds(out, "total_seconds", done - started);
  integer(out, "session_controller_limit_bytes", memory.limit());
  budget_metrics(out, "session_controller_", memory);
  // Source shares the CLI controller budget; its budget alias is explicit.
  integer(out, "session_source_budget_is_controller", source.memory == &memory);
  report_budget(out, "session_normalization_", normalization_budget);
  report_budget(out, "session_merge_", m.merge_budget);
  integer(out, "session_final_limit_bytes", final_memory.limit());
  budget_metrics(out, "session_final_", final_memory); report_budget(out, "session_export_", export_history);
  report_geometry(out, "session_final_graph_", merged);
  report_geometry(out, "session_incumbent_graph_", *session.incumbent());
  integer(out, "session_merge_planned_bytes", merge.planned_bytes);
  integer(out, "session_merge_reserved_bytes", merge.reserved_bytes);
  integer(out, "session_merge_metadata_bytes", merge.metadata_bytes);
  integer(out, "session_merge_virtual_bytes", merge.virtual_bytes);
  integer(out, "session_merge_index_bytes", merge.index_bytes);
  for (size_t i = 0; i < size_t(run.candidates + 1); ++i) {
    char prefix[96]{}; snprintf(prefix, sizeof(prefix), "session_output_slot_%zu_", i);
    report_budget(out, prefix, session.output_budget(i));
  }
  for (size_t i = 0; i < size_t(run.candidates); ++i) {
    char prefix[96]{}; snprintf(prefix, sizeof(prefix), "session_work_slot_%zu_", i);
    report_budget(out, prefix, session.work_budget(i));
  }
  fitch_metrics_report(out, "session_normalization_", m.normalization, m.normalization_validation);
  report_ingestion_metrics(out, merge); report_snapshot_metrics(out, merge);
  if (dump && !dump_graph(merged, STDOUT_FILENO, err)) return failed();
  return ferror(out) ? 1 : 0;
}
}  // namespace

void report_scored_candidate(FILE* out, const scored_spr_job& job, const char* outer) {
  report_job(out, job, outer);
}
void report_fitch_result(FILE* out, const char* prefix, const fitch_metrics& metrics,
                         const fitch_validation_metrics& validation) {
  fitch_metrics_report(out, prefix, metrics, validation);
}

int run_scored_spr(const char* path, const char* format, const char* reference_path,
                   const load_options& options, const input_limits& limits,
                   memory_budget& memory, const scored_spr_run_options& run, bool dump) {
  if (run.session) return run_session(path, format, reference_path, options, limits, memory, run, dump);
  error err{};
  auto failed = [&] {
    fprintf(stderr, "ogi-phylo scored SPR: %s (code %u, offset %llu)\n", err.message,
            unsigned(err.code), (unsigned long long)err.offset); return 1;
  };
  if (!path || !format || !run.candidates || run.candidates > 64 || !run.workers || run.workers > 64 ||
      !run.job_bytes || !run.max_attempts || !run.algorithm.tile_sites) {
    fail(err, errc::unsupported, 0, "scored SPR needs one tree, 1..64 candidates/workers and positive budgets/attempts/tile");
    return failed();
  }
  const auto started = clock_ns();
  uint64_t record_bytes{}, proposal_count{}, proposal_bytes{}, private_limits{};
  if (!checked_mul(run.candidates, sizeof(owned_job), record_bytes) ||
      !checked_add(record_bytes, alignof(owned_job) - 1, record_bytes) || record_bytes > __SIZE_MAX__ ||
      !checked_mul(run.candidates, run.max_attempts, proposal_count) ||
      !checked_mul(proposal_count, sizeof(scored_spr_proposal), proposal_bytes) || proposal_bytes > __SIZE_MAX__ ||
      !checked_mul(run.candidates, run.job_bytes, private_limits) ||
      !checked_mul(private_limits, 2, private_limits)) {
    fail(err, errc::overflow, 0, "scored-SPR record or quota arithmetic overflow"); return failed();
  }
  if (private_limits > memory.limit()) {
    fail(err, errc::resource_limit, 0, "scored-SPR private quotas exceed aggregate cap"); return failed();
  }
  owner_allocation allocation{memory,err};owner_array owners;
  if (!owners.try_allocate(size_t(run.candidates),allocation.provider())) {
    if (err.code==errc::none) fail(err,errc::overflow,0,"scored-SPR record or quota arithmetic overflow");
    return failed();
  }
  for (size_t i = 0; i < size_t(run.candidates); ++i)
    if (!owners.try_emplace_back(run.job_bytes)) {
      fail(err,errc::overflow,0,"scored-SPR record or quota arithmetic overflow");return failed();
    }
  buffer<scored_spr_job> jobs{memory}; buffer<scored_spr_proposal> proposals{memory};
  if (!jobs.resize(size_t(run.candidates), err) || !proposals.resize(size_t(proposal_count), err)) return failed();
  graph source{}; buffer<uint8_t> reference{memory};
  uint64_t source_bytes{}, decoded_bytes{}, spool_bytes{}, mapped_bytes{}, codec_peak{};
  const auto input_started = clock_ns(); uint64_t input_ns{}, load_ns{};
  if (reference_path) {
    input_source ref{};
    if (!ref.open(reference_path, limits, memory, err) || !reference_bytes(ref.view(), reference, err)) return failed();
  }
  {
    input_source input{};
    if (!input.open(path, limits, memory, err)) return failed();
    const auto input_done = clock_ns(); input_ns = input_done - input_started;
    const auto loaded = !strcmp(format, "native") ? load_native(input.view(), options, source, err) :
      load_usher(input.view(), {reference.data(), reference.size(), 0}, options, source, err);
    if (!loaded || !finalize_graph(source, options, err)) return failed();
    load_ns = clock_ns() - input_done;
    source_bytes = input.metrics().source_bytes; decoded_bytes = input.metrics().decoded_bytes;
    spool_bytes = input.metrics().spool_bytes; mapped_bytes = input.metrics().mapped_bytes;
    codec_peak = input.metrics().codec_peak_bytes;
  }
  uint64_t normalization_admission{};
  if (!checked_add(memory.current(), run.job_bytes, normalization_admission) || normalization_admission > memory.limit()) {
    fail(err, errc::resource_limit, 0, "scored-SPR normalization quota exceeds aggregate cap"); return failed();
  }
  memory_budget normalization_memory{run.job_bytes}; graph incumbent{};
  auto normalized_options = options; normalized_options.memory = &normalization_memory;
  tree_fitch normalizer{}; fitch_metrics normalized{}; fitch_validation_metrics normalized_validation{};
  const auto normalization_started = clock_ns();
  if (!normalizer.initialize(source, options, err) ||
      !normalizer.reassign(incumbent, normalized_options, run.algorithm, normalized, err) ||
      !normalizer.verify(incumbent, normalized_options, run.algorithm, err, &normalized_validation)) return failed();
  const auto normalization_done = clock_ns();
  for (size_t i = 0; i < jobs.size(); ++i) {
    auto& owner = owners.data()[i];
    auto work = options, output = options; work.memory = &owner.work_memory; output.memory = &owner.output_memory;
    jobs[i] = {.id = i, .incumbent = &incumbent, .snapshot = &owner.snapshot, .output = &owner.output,
      .options = {.snapshot = work, .output = output, .algorithm = run.algorithm,
                  .seed = scored_spr_seed(run.seed, i), .max_attempts = run.max_attempts},
      .proposals = proposals.data() + i * size_t(run.max_attempts), .proposal_capacity = size_t(run.max_attempts)};
  }
  const auto source_done = clock_ns();
  const auto batch_controller_live = memory.current();
  scored_spr_batch_options batch_options{}; batch_options.memory = &memory;
  batch_options.workers = run.workers; batch_options.aggregate_owned_bytes = memory.limit();
  scored_spr_batch_metrics batch{};
  if (!scored_spr_batch(jobs.data(), jobs.size(), batch_options, batch, err)) {
    // Failed contenders are not silently discarded. Retain their complete logs
    // when requested, without overwriting the original diagnostic on failure.
    const auto original = err; error export_error{};
    uint64_t retained = add(memory.current(), normalization_memory.current());
    for (size_t i = 0; i < owners.size(); ++i)
      retained = add(retained, add(owners.data()[i].work_memory.current(), owners.data()[i].output_memory.current()));
    memory_budget export_memory{retained < memory.limit() ? memory.limit() - retained : 0};
    scored_spr_selection unchanged{}; unchanged.score = normalized.score;
    if (!save_ledgers(jobs.data(), jobs.size(), unchanged, normalized.score, run.seed,
                      run.save_prefix, export_memory, export_error))
      fprintf(stderr, "ogi-phylo scored SPR proof ledger: %s\n", export_error.message);
    err = original; return failed();
  }
  const auto batch_done = clock_ns();
  scored_spr_selection selected{};
  if (!select_scored_spr(jobs.data(), jobs.size(), normalized.score, selected, err)) return failed();
  const auto reduced = clock_ns();
  uint64_t retained = add(memory.current(), normalization_memory.current());
  for (size_t i = 0; i < owners.size(); ++i)
    retained = add(retained, add(owners.data()[i].work_memory.current(), owners.data()[i].output_memory.current()));
  if (retained >= memory.limit()) {
    fail(err, errc::resource_limit, 0, "scored-SPR retained candidates leave no serial merge quota"); return failed();
  }
  memory_budget merge_memory{memory.limit() - retained};
  auto merge_options = options; merge_options.memory = &merge_memory;
  merge_dag merger{}; graph merged{};
  if (!merger.initialize(merge_options, err) || !merger.add(incumbent, err) ||
      (selected.improved && !merger.add(*jobs[size_t(selected.slot)].output, err))) return failed();
  const auto merge_done = clock_ns();
  if (!merger.snapshot(merged, merge_options, err)) return failed();
  const auto snapshot_done = clock_ns();
  if (!validate_semantics(merged, merge_options, err) ||
      !verify_merge_leaves(incumbent, merged, merge_memory, err)) return failed();
  const auto validated = clock_ns();
  retained = add(retained, merge_memory.current());
  if (retained > memory.limit()) {
    fail(err, errc::resource_limit, 0, "scored-SPR aggregate retained storage exceeded cap"); return failed();
  }
  memory_budget export_memory{memory.limit() - retained};
  if (!save_proofs(source, incumbent, merged, jobs.data(), jobs.size(), selected, normalized.score,
                    run, export_memory, err)) return failed();
  const auto done = clock_ns();
  uint64_t owned_live{}, peak{}, scratch{}, allocations{}, copies{};
  auto account = [&](const memory_budget& budget) {
    owned_live = add(owned_live, budget.current()); peak = add(peak, budget.peak());
    scratch = add(scratch, budget.scratch_peak()); allocations = add(allocations, budget.allocation_count());
    copies = add(copies, budget.tracked_copy_bytes());
  };
  account(memory); account(normalization_memory); account(merge_memory); account(export_memory);
  uint64_t retained_virtual = add(source.pool.metrics.virtual_bytes, incumbent.pool.metrics.virtual_bytes);
  uint64_t candidate_virtual = retained_virtual;
  uint64_t graph_history_virtual = incumbent.pool.metrics.virtual_bytes;
  for (size_t i = 0; i < jobs.size(); ++i) {
    const auto& job = jobs[i]; account(*job.options.snapshot.memory); account(*job.options.output.memory);
    const auto snapshot_virtual = job.snapshot->pool.metrics.virtual_bytes;
    const auto output_virtual = job.output->pool.metrics.virtual_bytes;
    retained_virtual = add(retained_virtual, add(snapshot_virtual, output_virtual));
    const auto working_stage = add(job.metrics.working.virtual_bytes, snapshot_virtual);
    const auto fitch_stage = add(snapshot_virtual, output_virtual);
    candidate_virtual = add(candidate_virtual, working_stage > fitch_stage ? working_stage : fitch_stage);
    graph_history_virtual = add(graph_history_virtual,
      add(job.metrics.working.virtual_bytes, add(snapshot_virtual, output_virtual)));
  }
  const auto runtime_virtual = batch.virtual_bytes >= graph_history_virtual ? batch.virtual_bytes - graph_history_virtual : 0;
  candidate_virtual = add(candidate_virtual, runtime_virtual);
  retained_virtual = add(retained_virtual, add(merger.metrics.virtual_bytes, merged.pool.metrics.virtual_bytes));
  const auto acquired_virtual = add(batch.virtual_bytes,
    add(source.pool.metrics.virtual_bytes, add(merger.metrics.virtual_bytes, merged.pool.metrics.virtual_bytes)));
  const auto virtual_upper = candidate_virtual > retained_virtual ? candidate_virtual : retained_virtual;
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage)) { fail(err, errc::io, 0, "getrusage failed"); return failed(); }
  FILE* out = dump ? stderr : stdout;
  fprintf(out, "metric\tvalue\noperation\tscored_spr\nformat\t%s\nstorage\t%s\ngenomes\t%s\n", format,
          options.storage == storage_backend::chain ? "chain" : "cdra", options.genomes == genome_mode::shared ? "shared" : "copied");
#define RUN(field) integer(out, "scored_spr_" #field, run.field)
  RUN(candidates); RUN(seed); RUN(max_attempts);
#undef RUN
  integer(out, "scored_spr_job_budget_bytes", run.job_bytes);
  integer(out, "scored_spr_aggregate_budget_bytes", memory.limit());
  integer(out, "scored_spr_normalization_admission_bytes", normalization_admission);
  integer(out, "scored_spr_merge_budget_bytes", merge_memory.limit());
  integer(out, "scored_spr_export_budget_bytes", export_memory.limit());
  integer(out, "scored_spr_tile_sites", run.algorithm.tile_sites);
  integer(out, "scored_spr_max_active_sites", run.algorithm.max_active_sites);
  integer(out, "scored_spr_max_node_site_work", run.algorithm.max_node_site_work);
  integer(out, "scored_spr_batch_controller_live_bytes", batch_controller_live);
#define BATCH(field) integer(out, "scored_spr_" #field, batch.field)
  BATCH(workers_requested); BATCH(workers_used); BATCH(submitted); BATCH(succeeded); BATCH(scored);
  BATCH(exhausted); BATCH(failed); BATCH(cancelled); BATCH(queue_capacity); BATCH(queue_bytes);
  BATCH(stack_bytes); BATCH(frame_bytes); BATCH(scope_bytes); BATCH(control_bytes);
#undef BATCH
  integer(out, "scored_spr_runtime_virtual_bytes", runtime_virtual);
  integer(out, "scored_spr_improved", selected.improved); integer(out, "scored_spr_selected_id", selected.id);
  integer(out, "scored_spr_selected_slot", selected.slot); integer(out, "scored_spr_incumbent_score", normalized.score);
  integer(out, "scored_spr_selected_score", selected.score);
  integer(out, "baseline_nodes", source.nodes.size()); integer(out, "baseline_edges", source.edges.size());
  integer(out, "baseline_leaves", leaves(source)); integer(out, "nodes", merged.nodes.size());
  integer(out, "edges", merged.edges.size()); integer(out, "leaves", leaves(merged));
  integer(out, "merge_graphs_added", merger.metrics.graphs_added);
  integer(out, "duplicate_nodes", merger.metrics.duplicate_nodes); integer(out, "duplicate_edges", merger.metrics.duplicate_edges);
  integer(out, "workers_requested", options.workers); integer(out, "workers_used", source.metrics.workers_used);
  integer(out, "merge_workers_used", 1);
  integer(out, "aggregate_reserved_bytes", batch.aggregate_reserved_bytes);
  integer(out, "owned_live_bytes", owned_live); integer(out, "owned_peak_upper_bound_bytes", peak);
  integer(out, "scratch_peak_upper_bound_bytes", scratch); integer(out, "allocation_count", allocations);
  integer(out, "tracked_copy_bytes", copies);
  integer(out, "planned_bytes", add(batch.planned_bytes, add(source.pool.metrics.planned_bytes,
    add(merger.metrics.planned_bytes, merged.pool.metrics.planned_bytes))));
  integer(out, "reserved_bytes", add(batch.reserved_bytes, add(source.pool.metrics.reserved_bytes,
    add(merger.metrics.reserved_bytes, merged.pool.metrics.reserved_bytes))));
  integer(out, "metadata_bytes", add(batch.metadata_bytes, add(source.pool.metrics.metadata_bytes,
    add(merger.metrics.metadata_bytes, merged.pool.metrics.metadata_bytes))));
  integer(out, "index_bytes", add(batch.index_bytes, add(source.genome_storage.index_bytes(),
    add(merger.metrics.index_bytes, merged.genome_storage.index_bytes()))));
  integer(out, "virtual_arena_bytes", retained_virtual);
  integer(out, "acquired_virtual_arena_bytes", acquired_virtual);
  integer(out, "scored_spr_candidate_virtual_upper_bound_bytes", candidate_virtual);
  integer(out, "virtual_arena_peak_upper_bound_bytes", virtual_upper);
  integer(out, "source_bytes", source_bytes); integer(out, "decoded_bytes", decoded_bytes);
  integer(out, "spool_bytes", spool_bytes); integer(out, "mapped_input_bytes", mapped_bytes);
  integer(out, "codec_peak_bytes", codec_peak); integer(out, "max_rss_kib", uint64_t(usage.ru_maxrss));
  integer(out, "source_payload_copied_bytes", source.metrics.copied_bytes);
  seconds(out, "input_seconds", input_ns); seconds(out, "load_seconds", load_ns);
  seconds(out, "scored_spr_normalization_seconds", normalization_done - normalization_started);
  seconds(out, "source_stage_seconds", source_done - started);
  seconds(out, "scored_spr_executor_prepare_seconds", batch.prepare_ns); seconds(out, "scored_spr_batch_seconds", batch.batch_ns);
  seconds(out, "scored_spr_dispatch_seconds", batch_done - source_done);
  seconds(out, "scored_spr_reduction_seconds", reduced - batch_done);
  seconds(out, "scored_spr_merge_seconds", merge_done - reduced);
  seconds(out, "scored_spr_merge_snapshot_seconds", snapshot_done - merge_done);
  seconds(out, "scored_spr_final_validation_seconds", validated - snapshot_done);
  seconds(out, "export_seconds", done - validated); seconds(out, "total_seconds", done - started);
  budget_metrics(out, "scored_spr_controller_", memory);
  budget_metrics(out, "scored_spr_normalization_", normalization_memory);
  budget_metrics(out, "scored_spr_merge_", merge_memory);
  budget_metrics(out, "scored_spr_export_", export_memory);
  fitch_metrics_report(out, "scored_spr_normalization_", normalized, normalized_validation);
  report_ingestion_metrics(out, merger.metrics); report_snapshot_metrics(out, merger.metrics);
  for (size_t i = 0; i < jobs.size(); ++i) report_job(out, jobs[i]);
  if (dump && !dump_graph(merged, STDOUT_FILENO, err)) return failed();
  return ferror(out) ? 1 : 0;
}
