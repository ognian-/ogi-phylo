// Strict-core exact comparison against the independently produced scientific
// inventory. No hosted C++ headers, large text dumps or fingerprint proofs.
#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>
#include <sys/resource.h>

using namespace ogi_phylo;
namespace {
bool number(const char* text, uint64_t& result) {
  if (!text || !*text) return false;
  result = 0;
  for (; *text; ++text) {
    if (*text < '0' || *text > '9' || result > (__UINT64_MAX__ - uint64_t(*text - '0')) / 10) return false;
    result = result * 10 + uint64_t(*text - '0');
  }
  return true;
}
class inventory_reader {
  FILE* file_{};
  uint8_t buffer_[65536]{};
  size_t begin_{}, end_{};
  uint64_t position_{}, limit_{};
 public:
  inventory_reader(FILE* file, uint64_t limit) : file_{file}, limit_{limit} {}
  uint64_t position() const { return position_; }
  bool read(void* destination, uint64_t count, error& err) {
    if (count > limit_ - position_) return fail(err, errc::resource_limit, position_, "inventory byte cap exceeded");
    auto* out = static_cast<uint8_t*>(destination);
    while (count) {
      if (begin_ == end_) {
        end_ = fread(buffer_, 1, sizeof(buffer_), file_); begin_ = 0;
        if (!end_) return fail(err, ferror(file_) ? errc::io : errc::malformed, position_, "failed/truncated scientific inventory");
      }
      auto n = uint64_t(end_ - begin_);
      if (n > count) n = count;
      memcpy(out, buffer_ + begin_, size_t(n)); begin_ += size_t(n); position_ += n; out += n; count -= n;
    }
    return true;
  }
  bool u32(uint32_t& value, error& err) {
    uint8_t data[4]; if (!read(data, sizeof(data), err)) return false;
    value = 0; for (unsigned i = 0; i < 4; ++i) value |= uint32_t(data[i]) << (8 * i);
    return true;
  }
  bool u64(uint64_t& value, error& err) {
    uint8_t data[8]; if (!read(data, sizeof(data), err)) return false;
    value = 0; for (unsigned i = 0; i < 8; ++i) value |= uint64_t(data[i]) << (8 * i);
    return true;
  }
  bool text(const graph& g, text_ref value, uint64_t count, error& err) {
    if (value.size != count) return fail(err, errc::invalid_graph, position_, "scientific text length differs");
    uint8_t data[4096]; uint64_t offset{};
    while (offset < count) {
      auto n = count - offset; if (n > sizeof(data)) n = sizeof(data);
      if (!read(data, n, err)) return false;
      for (uint64_t i = 0; i < n; ++i)
        if (data[i] != g.strings[value.offset + offset + i]) return fail(err, errc::invalid_graph, position_, "scientific text bytes differ");
      offset += n;
    }
    return true;
  }
  bool finish(error& err) {
    if (begin_ != end_ || fgetc(file_) != EOF || ferror(file_)) return fail(err, errc::malformed, position_, "trailing/failed scientific inventory");
    return true;
  }
};
bool verify(const graph& g, inventory_reader& reader, uint64_t& genome_entries,
            uint64_t& mutation_entries, error& err) {
  uint8_t magic[8]; uint64_t nodes{}, edges{}, reference_bytes{};
  if (!reader.read(magic, sizeof(magic), err)) return false;
  if (memcmp(magic, "OGISCI01", 8)) return fail(err, errc::unsupported, 0, "unknown scientific inventory version");
  // OGISCI01 comes from larch2 save_proto_dag, which leaves reference_id
  // empty. Version 1 therefore has a known-empty ID contract, not an
  // unspecified ID that could silently differ from the independent source.
  if (g.reference_id.size) return fail(err, errc::invalid_graph, 0, "scientific inventory requires empty reference ID");
  if (!reader.u64(nodes, err) || !reader.u64(edges, err) || !reader.u64(reference_bytes, err)) return false;
  if (nodes != g.nodes.size() || edges != g.edges.size()) return fail(err, errc::invalid_graph, reader.position(), "scientific node/edge counts differ");
  if (!reader.text(g, g.reference_sequence, reference_bytes, err)) return false;
  for (uint64_t i = 0; i < nodes; ++i) {
    uint64_t id{}, original_mat_id{}, sample_bytes{}, count{}; uint32_t kind{};
    if (!reader.u64(id, err) || !reader.u64(original_mat_id, err) || !reader.u32(kind, err) || !reader.u64(sample_bytes, err)) return false;
    (void)original_mat_id; // Provenance retained in the source inventory, not an identity key.
    const auto& n = g.nodes[i];
    if (id != i || n.source_id < 0 || uint64_t(n.source_id) != id || kind != unsigned(n.kind))
      return fail(err, errc::invalid_graph, reader.position(), "scientific node mapping/kind differs");
    if ((i == 0) != (n.kind == node_kind::ua) || (i == 0 && g.root != i))
      return fail(err, errc::invalid_graph, reader.position(), "scientific UA mapping differs");
    if (n.kind == node_kind::leaf) {
      if (!n.compat_sample_present) return fail(err, errc::invalid_graph, reader.position(), "missing scientific sample identity");
      if (!reader.text(g, n.compat_sample, sample_bytes, err)) return false;
    } else if (sample_bytes) return fail(err, errc::invalid_graph, reader.position(), "non-leaf sample in scientific inventory");
    if (!reader.u64(count, err)) return false;
    if (count != n.genome.count || count > reference_bytes) return fail(err, errc::invalid_graph, reader.position(), "scientific genome entry count differs");
    auto cursor = g.genome_storage.begin(n.genome); genome_entry entry{};
    uint32_t previous{};
    for (uint64_t j = 0; j < count; ++j) {
      uint32_t position{}, base{};
      if (!reader.u32(position, err) || !reader.u32(base, err)) return false;
      if (!position || position <= previous || position > reference_bytes || base > 3 ||
          !g.genome_storage.next(cursor, entry) || entry.position != int32_t(position) || entry.base != int32_t(base))
        return fail(err, errc::invalid_graph, reader.position(), "scientific reconstructed genome differs");
      previous = position; ++genome_entries;
    }
    if (g.genome_storage.next(cursor, entry)) return fail(err, errc::invalid_graph, reader.position(), "extra reconstructed genome entry");
  }
  for (uint64_t i = 0; i < edges; ++i) {
    uint64_t id{}, original_mat_id{}, parent{}, child{}, clade{}, count{}; uint32_t weight{};
    if (!reader.u64(id, err) || !reader.u64(original_mat_id, err) || !reader.u64(parent, err) ||
        !reader.u64(child, err) || !reader.u64(clade, err) || !reader.u32(weight, err) || !reader.u64(count, err)) return false;
    (void)original_mat_id;
    const auto& e = g.edges[i]; uint32_t actual_weight{}; memcpy(&actual_weight, &e.weight, sizeof(actual_weight));
    if (id != i || e.source_id < 0 || uint64_t(e.source_id) != id || e.parent >= nodes || e.child >= nodes ||
        uint64_t(g.nodes[e.parent].source_id) != parent || uint64_t(g.nodes[e.child].source_id) != child ||
        e.clade != clade || actual_weight != weight || e.mutation_count != count || count > reference_bytes)
      return fail(err, errc::invalid_graph, reader.position(), "scientific edge endpoint/clade/weight/mutation count differs");
    uint32_t previous{};
    for (uint64_t j = 0; j < count; ++j) {
      uint32_t position{}, before{}, after{};
      if (!reader.u32(position, err) || !reader.u32(before, err) || !reader.u32(after, err)) return false;
      const auto& m = g.mutations[e.mutation_begin + j];
      if (!position || position <= previous || position > reference_bytes || before > 3 || after > 3 ||
          m.position != int32_t(position) || m.parent != int32_t(before) || m.allele_count != 1 ||
          g.alleles[m.alleles_begin] != int32_t(after))
        return fail(err, errc::invalid_graph, reader.position(), "scientific edge mutations differ");
      previous = position; ++mutation_entries;
    }
  }
  uint64_t expected_genomes{}, expected_mutations{};
  if (!reader.read(magic, sizeof(magic), err) || !reader.u64(expected_genomes, err) || !reader.u64(expected_mutations, err)) return false;
  if (memcmp(magic, "OGIEND01", 8) || expected_genomes != genome_entries || expected_mutations != mutation_entries)
    return fail(err, errc::malformed, reader.position(), "scientific inventory footer/count mismatch");
  return reader.finish(err);
}

struct replay_node {
  uint64_t parent{__UINT64_MAX__}, children{}, genome_source{};
  uint32_t parent_weight{};
  node_kind kind{node_kind::inner};
  bool active{};
};
bool same_text(const graph& a, text_ref x, const graph& b, text_ref y) {
  if (x.size != y.size) return false;
  for (uint64_t i = 0; i < x.size; ++i) if (a.strings[x.offset + i] != b.strings[y.offset + i]) return false;
  return true;
}
bool log_row(char* line, uint64_t (&values)[8]) {
  for (unsigned field = 0; field < 8; ++field) {
    char* end = line;
    while (*end >= '0' && *end <= '9') ++end;
    const auto separator = *end;
    if ((field < 7 && separator != '\t') || (field == 7 && separator != '\n')) return false;
    *end = 0;
    if (!number(line, values[field])) return false;
    line = end + 1;
  }
  return !*line;
}
bool replay(const graph& base, const graph& candidate, const char* log_path,
            uint64_t step_limit, memory_budget& memory, uint64_t& genome_entries,
            uint64_t& mutation_entries, error& err) {
  // This model does not call working_tree or its mutation/snapshot helpers.
  // Parent arrays plus explicit degree/provenance changes are sufficient to
  // independently replay the accepted scientific operations.
  constexpr auto none = __UINT64_MAX__;
  constexpr uint32_t unit_weight = 0x3f800000U;
  buffer<replay_node> nodes{memory, true};
  if (!nodes.resize(size_t(base.nodes.size()), err)) return false;
  if (base.root >= base.nodes.size() || base.nodes[base.root].outgoing_count != 1)
    return fail(err, errc::invalid_graph, 0, "SPR replay source is not a single-root tree");
  for (uint64_t i = 0; i < base.nodes.size(); ++i) {
    const auto& source = base.nodes[i];
    nodes[size_t(i)] = {.children = source.outgoing_count, .genome_source = i, .kind = source.kind, .active = true};
    if (i == base.root) continue;
    if (source.incoming_count != 1 || (source.kind == node_kind::inner && source.outgoing_count < 2))
      return fail(err, errc::invalid_graph, i, "SPR replay source has multiple parents or unary internals");
    const auto& edge = base.edges[base.incoming[source.incoming_begin]];
    nodes[size_t(i)].parent = edge.parent;
    memcpy(&nodes[size_t(i)].parent_weight, &edge.weight, sizeof(edge.weight));
  }
  FILE* log = fopen(log_path, "rb");
  if (!log) return fail(err, errc::io, 0, "cannot open independent SPR replay log");
  struct close_log { FILE* value; ~close_log() { fclose(value); } } close{log};
  char line[1024];
  if (!fgets(line, sizeof(line), log) || strcmp(line,
      "step\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n"))
    return fail(err, errc::malformed, 0, "unknown SPR replay log header");
  for (uint64_t step = 1; step <= step_limit; ++step) {
    uint64_t row[8]{};
    if (!fgets(line, sizeof(line), log) || !log_row(line, row) || row[0] != step)
      return fail(err, errc::malformed, step, "truncated/nonsequential SPR replay log");
    const auto src = row[1], dst = row[2], old_parent = row[3], destination_parent = row[4], graft = row[5];
    if (src >= nodes.size() || dst >= nodes.size() || old_parent >= nodes.size() || destination_parent >= nodes.size() ||
        !nodes[size_t(src)].active || !nodes[size_t(dst)].active || src == base.root || dst == base.root || src == dst ||
        nodes[size_t(src)].parent == base.root || nodes[size_t(src)].parent != old_parent ||
        nodes[size_t(dst)].parent != destination_parent || graft != nodes.size())
      return fail(err, errc::invalid_graph, step, "SPR replay source/destination/parent/new-ID differs");
    uint64_t walked{}, ancestor = dst;
    while (ancestor != base.root) {
      if (ancestor == src || ancestor >= nodes.size() || !nodes[size_t(ancestor)].active || ++walked > nodes.size())
        return fail(err, errc::invalid_graph, step, "SPR replay would create a cycle");
      ancestor = nodes[size_t(ancestor)].parent;
    }
    const bool suppress = nodes[size_t(old_parent)].children == 2;
    if (row[7] > 1 || suppress != bool(row[7]) || nodes[size_t(old_parent)].children < 2 ||
        (suppress && (dst == old_parent || destination_parent == old_parent)))
      return fail(err, errc::invalid_graph, step, "SPR replay suppression/no-op policy differs");
    uint64_t bridge = none;
    if (suppress) {
      for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].active && nodes[i].parent == old_parent && i != src) {
          if (bridge != none) return fail(err, errc::invalid_graph, step, "SPR replay parent is not binary");
          bridge = i;
        }
      if (bridge == none || bridge != row[6]) return fail(err, errc::invalid_graph, step, "SPR replay bridge differs");
    } else if (row[6] != none) return fail(err, errc::invalid_graph, step, "unexpected SPR replay bridge");
    const replay_node addition{.parent = destination_parent, .children = 2,
      .genome_source = nodes[size_t(destination_parent)].genome_source,
      .parent_weight = unit_weight, .kind = node_kind::inner, .active = true};
    if (!nodes.push(addition, err)) return false;
    if (suppress) {
      nodes[size_t(bridge)].parent = nodes[size_t(old_parent)].parent;
      nodes[size_t(bridge)].parent_weight = unit_weight;
      nodes[size_t(old_parent)].active = false; nodes[size_t(old_parent)].children = 0;
    } else --nodes[size_t(old_parent)].children;
    nodes[size_t(src)].parent = graft; nodes[size_t(src)].parent_weight = unit_weight;
    nodes[size_t(dst)].parent = graft; nodes[size_t(dst)].parent_weight = unit_weight;
  }
  if (ferror(log)) return fail(err, errc::io, step_limit, "SPR replay log read failed");
  buffer<uint64_t> remap{memory, true}, actual_children{memory, true};
  if (!remap.resize(nodes.size(), err) || !actual_children.resize(nodes.size(), err)) return false;
  uint64_t live{};
  for (size_t i = 0; i < nodes.size(); ++i) {
    remap[i] = nodes[i].active ? live++ : none;
    if (nodes[i].active && i != base.root) {
      if (nodes[i].parent >= nodes.size() || !nodes[size_t(nodes[i].parent)].active)
        return fail(err, errc::invalid_graph, i, "SPR replay has an inactive parent");
      ++actual_children[size_t(nodes[i].parent)];
    }
  }
  if (live != candidate.nodes.size() || !live || live - 1 != candidate.edges.size() || candidate.root != remap[size_t(base.root)] ||
      !same_text(base, base.reference_sequence, candidate, candidate.reference_sequence) ||
      !same_text(base, base.reference_id, candidate, candidate.reference_id))
    return fail(err, errc::invalid_graph, step_limit, "SPR replay final reference/topology counts differ");
  auto reference_base = [&](int32_t position) {
    auto byte = base.strings[base.reference_sequence.offset + uint64_t(position - 1)];
    return byte == 'C' || byte == 'c' ? 1 : byte == 'G' || byte == 'g' ? 2 : byte == 'T' || byte == 't' ? 3 : 0;
  };
  for (size_t working = 0; working < nodes.size(); ++working) if (nodes[working].active) {
    const auto& state = nodes[working]; const auto index = remap[working]; const auto& node = candidate.nodes[index];
    if (actual_children[working] != state.children || node.outgoing_count != state.children || node.kind != state.kind ||
        node.source_id < 0 || uint64_t(node.source_id) != index || state.genome_source >= base.nodes.size())
      return fail(err, errc::invalid_graph, working, "SPR replay node kind/degree/export mapping differs");
    if (state.kind == node_kind::leaf) {
      if (working >= base.nodes.size() || !node.compat_sample_present || !base.nodes[working].compat_sample_present ||
          !same_text(base, base.nodes[working].compat_sample, candidate, node.compat_sample))
        return fail(err, errc::invalid_graph, working, "SPR replay sample identity differs");
    }
    const auto expected = base.nodes[state.genome_source].genome;
    if (expected.count != node.genome.count) return fail(err, errc::invalid_graph, working, "SPR replay genome entry count differs");
    auto a = base.genome_storage.begin(expected), b = candidate.genome_storage.begin(node.genome);
    genome_entry left{}, right{};
    for (;;) {
      const bool has_left = base.genome_storage.next(a, left), has_right = candidate.genome_storage.next(b, right);
      if (has_left != has_right || (has_left && (left.position != right.position || left.base != right.base)))
        return fail(err, errc::invalid_graph, working, "SPR replay exact node genome differs");
      if (!has_left) break;
      ++genome_entries;
    }
    for (uint64_t j = 0; j < node.outgoing_count; ++j)
      if (candidate.edges[candidate.outgoing[node.outgoing_begin + j]].clade != j)
        return fail(err, errc::invalid_graph, working, "SPR replay snapshot clades are not singleton contiguous groups");
    if (working == base.root) {
      if (node.incoming_count) return fail(err, errc::invalid_graph, working, "SPR replay UA has a parent");
      continue;
    }
    if (node.incoming_count != 1) return fail(err, errc::invalid_graph, working, "SPR replay node has multiple parents");
    const auto& edge = candidate.edges[candidate.incoming[node.incoming_begin]]; uint32_t weight{};
    memcpy(&weight, &edge.weight, sizeof(weight));
    if (edge.parent != remap[size_t(state.parent)] || edge.child != index || weight != state.parent_weight)
      return fail(err, errc::invalid_graph, working, "SPR replay parent or exact weight differs");
    // Independently derive every mutation from the expected endpoint states.
    // This does not call the SPR/genome difference implementation under test.
    auto parent_cursor = base.genome_storage.begin(base.nodes[nodes[size_t(state.parent)].genome_source].genome);
    auto child_cursor = base.genome_storage.begin(expected);
    bool have_parent = base.genome_storage.next(parent_cursor, left), have_child = base.genome_storage.next(child_cursor, right);
    uint64_t mutations{};
    while (have_parent || have_child) {
      const auto position = !have_child || (have_parent && left.position < right.position) ? left.position : right.position;
      const auto ref = reference_base(position);
      const auto before = have_parent && left.position == position ? left.base : ref;
      const auto after = have_child && right.position == position ? right.base : ref;
      if (before != after) {
        if (mutations >= edge.mutation_count) return fail(err, errc::invalid_graph, working, "SPR replay is missing a mutation");
        const auto& change = candidate.mutations[edge.mutation_begin + mutations];
        if (change.position != position || change.parent != before || change.allele_count != 1 || candidate.alleles[change.alleles_begin] != after)
          return fail(err, errc::invalid_graph, working, "SPR replay mutation transition differs");
        ++mutations; ++mutation_entries;
      }
      if (have_parent && left.position == position) have_parent = base.genome_storage.next(parent_cursor, left);
      if (have_child && right.position == position) have_child = base.genome_storage.next(child_cursor, right);
    }
    if (mutations != edge.mutation_count) return fail(err, errc::invalid_graph, working, "SPR replay contains extra mutations");
  }
  return true;
}
}  // namespace

int main(int argc, char** argv) {
  const char *native = nullptr, *inventory = nullptr, *replay_log = nullptr;
  uint64_t owned_cap = uint64_t{2} << 30, inventory_cap = uint64_t{4} << 30;
  uint64_t replay_step = __UINT64_MAX__;
  load_options options{};
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--memory-bytes") && i + 1 < argc) { if (!number(argv[++i], owned_cap)) return 2; }
    else if (!strcmp(argv[i], "--replay-log") && i + 1 < argc) replay_log = argv[++i];
    else if (!strcmp(argv[i], "--replay-step") && i + 1 < argc) { if (!number(argv[++i], replay_step)) return 2; }
    else if (!strcmp(argv[i], "--max-inventory-bytes") && i + 1 < argc) { if (!number(argv[++i], inventory_cap)) return 2; }
    else if (!strcmp(argv[i], "--workers") && i + 1 < argc) {
      uint64_t count{}; if (!number(argv[++i], count) || count < 1 || count > 64) return 2; options.workers = uint32_t(count);
    } else if (!strcmp(argv[i], "--storage") && i + 1 < argc) {
      const auto* value = argv[++i];
      if (!strcmp(value, "chain")) options.storage = storage_backend::chain;
      else if (!strcmp(value, "cdra")) options.storage = storage_backend::cdra;
      else return 2;
    } else if (!strcmp(argv[i], "--genomes") && i + 1 < argc) {
      const auto* value = argv[++i];
      if (!strcmp(value, "shared")) options.genomes = genome_mode::shared;
      else if (!strcmp(value, "copied")) options.genomes = genome_mode::copied;
      else return 2;
    } else if (argv[i][0] != '-' && !native) native = argv[i];
    else if (argv[i][0] != '-' && !inventory) inventory = argv[i];
    else { fprintf(stderr, "usage: ogi_phylo_verify_native [--memory-bytes N] [--max-inventory-bytes N] [--storage chain|cdra] [--genomes shared|copied] [--workers N] native.pb source.scientific.bin\n"); return 2; }
  }
  if (!native || !inventory || !owned_cap || !inventory_cap || (bool(replay_log) != (replay_step != __UINT64_MAX__))) return 2;
  memory_budget memory{owned_cap}; options.memory = &memory;
  error err{}; auto failure = [&] {
    fprintf(stderr, "native verification: %s (code %u, inventory offset %llu)\n", err.message, unsigned(err.code), static_cast<unsigned long long>(err.offset)); return 1;
  };
  const auto start = clock_ns();
  input_source source; graph g;
  input_limits limits{}; limits.max_input_bytes = uint64_t{4} << 30; limits.max_spool_bytes = uint64_t{4} << 30;
  if (!source.open(native, limits, memory, err) || !load_native(source.view(), options, g, err) || !finalize_graph(g, options, err)) return failure();
  const auto loaded = clock_ns();
  if (replay_log) {
    input_source variant_source; graph variant;
    if (!variant_source.open(inventory, limits, memory, err) || !load_native(variant_source.view(), options, variant, err) ||
        !finalize_graph(variant, options, err)) return failure();
    const auto both_loaded = clock_ns(); uint64_t genomes{}, mutations{};
    if (!replay(g, variant, replay_log, replay_step, memory, genomes, mutations, err)) return failure();
    const auto done = clock_ns(); rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage)) { fail(err, errc::io, 0, "getrusage failed"); return failure(); }
    printf("verified\texact_spr_replay\nreplayed_moves\t%llu\nnodes\t%llu\nedges\t%llu\ngenome_entries\t%llu\nmutations\t%llu\n"
        "load_seconds\t%.9f\nverification_seconds\t%.9f\ntotal_seconds\t%.9f\nowned_peak_bytes\t%llu\npeak_rss_kib\t%ld\n",
        static_cast<unsigned long long>(replay_step), static_cast<unsigned long long>(variant.nodes.size()),
        static_cast<unsigned long long>(variant.edges.size()), static_cast<unsigned long long>(genomes), static_cast<unsigned long long>(mutations),
        double(both_loaded-start)/1e9, double(done-both_loaded)/1e9, double(done-start)/1e9,
        static_cast<unsigned long long>(memory.peak()), usage.ru_maxrss);
    return ferror(stdout) ? 1 : 0;
  }
  FILE* file = fopen(inventory, "rb");
  if (!file) { fail(err, errc::io, 0, "cannot open scientific inventory"); return failure(); }
  uint64_t genome_entries{}, mutation_entries{};
  inventory_reader reader{file, inventory_cap};
  const auto okay = verify(g, reader, genome_entries, mutation_entries, err);
  const auto close_status = fclose(file);
  if (!okay) return failure();
  if (close_status) { fail(err, errc::io, reader.position(), "scientific inventory close failed"); return failure(); }
  const auto done = clock_ns(); rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage)) { fail(err, errc::io, 0, "getrusage failed"); return failure(); }
  printf("verified\texact\nnodes\t%llu\nedges\t%llu\ngenome_entries\t%llu\nmutations\t%llu\ninventory_bytes\t%llu\n"
      "load_seconds\t%.9f\nverification_seconds\t%.9f\ntotal_seconds\t%.9f\nowned_peak_bytes\t%llu\npeak_rss_kib\t%ld\n",
      static_cast<unsigned long long>(g.nodes.size()), static_cast<unsigned long long>(g.edges.size()),
      static_cast<unsigned long long>(genome_entries), static_cast<unsigned long long>(mutation_entries), static_cast<unsigned long long>(reader.position()),
      double(loaded-start)/1e9, double(done-loaded)/1e9, double(done-start)/1e9, static_cast<unsigned long long>(memory.peak()), usage.ru_maxrss);
  return ferror(stdout) ? 1 : 0;
}
