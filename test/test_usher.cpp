#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/newick.hpp>

extern "C" int printf(const char*, ...);

using namespace ogi_phylo;
namespace {
int failures = 0;
void check(bool okay, int line) {
  if (!okay) { printf("UShER assertion failed at line %d\n", line); ++failures; }
}
#define CHECK(value) check((value), __LINE__)

struct encoded {
  uint8_t data[32768]{};
  size_t size{};
  void varint(uint64_t value) {
    do {
      const auto byte = uint8_t(value & 0x7f);
      value >>= 7;
      data[size++] = byte | (value ? 0x80 : 0);
    } while (value);
  }
  void integer(unsigned field, uint64_t value) {
    varint(uint64_t(field) << 3); varint(value);
  }
  void bytes(unsigned field, const uint8_t* value, size_t length) {
    varint((uint64_t(field) << 3) | 2); varint(length);
    for (size_t i = 0; i != length; ++i) data[size++] = value[i];
  }
  void text(unsigned field, const char* value) {
    bytes(field, reinterpret_cast<const uint8_t*>(value), strlen(value));
  }
  void message(unsigned field, const encoded& value) { bytes(field, value.data, value.size); }
  byte_view view() const { return {data, size, 0}; }
};

byte_view reference() { return {reinterpret_cast<const uint8_t*>("ACGT"), 4, 0}; }
bool equals(const graph& g, text_ref ref, const char* value) {
  return g.text_equal(ref, {reinterpret_cast<const uint8_t*>(value), strlen(value), 0});
}
encoded fixture() {
  encoded data, root_list, a_list, condensed_list, mut, packed, group, meta;
  data.text(1, "discarded");
  data.text(1, "(A:1e-2,node_1:0.5)root;\n");
  mut.integer(1, 2); mut.integer(2, 1); mut.integer(3, 1); mut.integer(4, 2);
  root_list.message(1, mut); data.message(2, root_list);
  mut = {};
  mut.integer(1, 99); mut.integer(1, 1);
  mut.integer(2, 0); mut.integer(3, 0);
  mut.integer(4, 1); packed.varint(3); packed.varint(2);
  mut.bytes(4, packed.data, packed.size);
  mut.text(5, "discarded"); mut.text(5, "chr1"); mut.integer(100, 44);
  a_list.message(1, mut); data.message(2, a_list);
  mut = {};
  mut.integer(1, 4); mut.integer(2, 3); mut.integer(3, 3); mut.integer(4, 2);
  condensed_list.message(1, mut); data.message(2, condensed_list);
  // Condensed names can precede their lookup key in a protobuf message.
  group.text(2, "s1"); group.text(2, "s2"); group.text(1, "node_1"); group.text(2, "s3");
  data.message(3, group);
  meta.text(1, "root-clade"); data.message(4, meta);
  meta = {}; data.message(4, meta);
  meta.text(1, "leaf-clade"); meta.text(1, "second annotation"); data.message(4, meta);
  data.integer(100, 99);
  return data;
}

void successful(storage_backend backend) {
  const auto input = fixture();
  memory_budget memory(64 * 1024 * 1024);
  load_options options{.memory = &memory, .storage = backend};
  error err;
  {
    graph g;
    const bool loaded = load_usher(input.view(), reference(), options, g, err);
    if (!loaded) printf("UShER load error: %s at %llu\n", err.message,
                        static_cast<unsigned long long>(err.offset));
    CHECK(loaded);
    if (!loaded) return;
    CHECK(g.format == source_format::usher);
    CHECK(g.nodes.size() == 6 && g.edges.size() == 5 && g.root == 3);
    CHECK(g.nodes[3].kind == node_kind::ua && g.nodes[3].source_id == -1);
    CHECK(g.nodes[0].kind == node_kind::inner);
    CHECK(equals(g, g.nodes[0].label, "root") && equals(g, g.nodes[2].label, "node_1"));
    CHECK(equals(g, g.newick, "(A:1e-2,node_1:0.5)root;\n"));
    CHECK(equals(g, g.reference_sequence, "ACGT"));
    CHECK(g.edges[0].parent == 3 && g.edges[0].child == 0);
    CHECK(g.edges[1].parent == 0 && g.edges[1].child == 1 && g.edges[1].clade == 0);
    CHECK(g.edges[2].parent == 0 && g.edges[2].child == 2 && g.edges[2].clade == 1);
    CHECK(g.edges[3].parent == 0 && g.edges[3].child == 4 && g.edges[3].clade == 2);
    CHECK(g.edges[4].parent == 0 && g.edges[4].child == 5 && g.edges[4].clade == 3);
    CHECK(g.mutations.size() == 3 && g.alleles.size() == 5);
    CHECK(g.edges[0].mutation_begin == 0 && g.edges[0].mutation_count == 1);
    CHECK(g.edges[1].mutation_begin == 1 && g.edges[1].mutation_count == 1);
    CHECK(g.edges[2].mutation_begin == 2 && g.edges[2].mutation_count == 1);
    CHECK(g.edges[3].mutation_begin == 2 && g.edges[4].mutation_begin == 2);
    CHECK(g.mutations[1].position == 1 && g.mutations[1].reference == 0 && g.mutations[1].parent == 0);
    CHECK(g.mutations[1].has_reference && g.mutations[1].allele_count == 3);
    CHECK(g.alleles[1] == 1 && g.alleles[2] == 3 && g.alleles[3] == 2);
    CHECK(equals(g, g.mutations[1].chromosome, "chr1"));
    CHECK(g.samples.size() == 4);
    CHECK(equals(g, g.samples[g.nodes[1].samples_begin], "A"));
    CHECK(equals(g, g.samples[g.nodes[2].samples_begin], "s1"));
    CHECK(equals(g, g.samples[g.nodes[4].samples_begin], "s2"));
    CHECK(equals(g, g.samples[g.nodes[5].samples_begin], "s3"));
    // Expanded records have unique runtime indices and shared source provenance.
    CHECK(g.nodes[2].source_id == 2 && g.nodes[4].source_id == 2 && g.nodes[5].source_id == 2);
    CHECK(g.edges[3].source_id == 2 && g.edges[4].source_id == 2);
    CHECK(g.nodes[0].annotation_count == 1 && g.nodes[2].annotation_count == 2);
    CHECK(g.nodes[4].annotations_begin == g.nodes[2].annotations_begin);
    CHECK(equals(g, g.annotations[g.nodes[4].annotations_begin], "leaf-clade"));
    CHECK(g.metrics.scan_ns > 0 && g.metrics.materialize_ns > 0);
    CHECK(finalize_graph(g, options, err));
    CHECK(validate_semantics(g, options, err));
    CHECK(g.nodes[0].outgoing_count == 4);
    // No two expanded samples are alternatives: all four child clades contain
    // exactly one edge, so the expanded graph represents one tree.
    for (uint64_t i = 0; i < g.nodes[0].outgoing_count; ++i)
      CHECK(g.edges[g.outgoing[g.nodes[0].outgoing_begin + i]].clade == i);
    CHECK(g.nodes[0].genome.count == 1);
    const uint64_t condensed_nodes[] = {2, 4, 5};
    for (uint64_t i : condensed_nodes) {
      CHECK(g.nodes[i].genome.count == 2);
      auto cursor = g.genome_storage.begin(g.nodes[i].genome);
      genome_entry value{};
      CHECK(g.genome_storage.next(cursor, value) && value.position == 2);
      CHECK(g.genome_storage.next(cursor, value) && value.position == 4);
    }
  }
  CHECK(memory.current() == 0);
}

void preorder_and_quoted() {
  encoded input, list, mut;
  input.text(1, "[comment]('a''b':-2.5E+4,(B,C)'inner label')root;");
  for (uint64_t i = 0; i < 5; ++i) {
    list = {}; mut = {};
    mut.integer(1, i + 1); mut.integer(4, i % 4);
    list.message(1, mut); input.message(2, list);
  }
  memory_budget memory;
  load_options options{.memory = &memory};
  error err;
  graph g;
  CHECK(load_usher(input.view(), {}, options, g, err));
  if (err.code != errc::none) return;
  CHECK(equals(g, g.nodes[1].label, "a'b"));
  CHECK(equals(g, g.nodes[2].label, "inner label"));
  CHECK(g.edges[2].parent == 0 && g.edges[3].parent == 2 && g.edges[4].parent == 2);
  for (uint64_t i = 0; i < 5; ++i) {
    CHECK(g.edges[i].child == i);
    CHECK(g.mutations[g.edges[i].mutation_begin].position == int32_t(i + 1));
  }
}

void rejected(const encoded& input, load_options options, errc code) {
  memory_budget memory(64 * 1024 * 1024);
  options.memory = &memory;
  error err;
  {
    graph g;
    CHECK(!load_usher(input.view(), reference(), options, g, err));
    CHECK(err.code == code);
  }
  CHECK(memory.current() == 0);
}

void invalid_inputs() {
  const char* invalid[] = {"", "(A,B)", "(A,);", "((A);", "A;B;", "'unterminated;",
                          "A:1e+;", "A:NaN;", "A[unterminated;", "A);", "(A B,C);"};
  for (const auto* value : invalid) {
    encoded input; input.text(1, value);
    rejected(input, {}, errc::malformed);
  }
  auto input = fixture();
  rejected(input, {.max_nodes = 5}, errc::resource_limit);
  rejected(input, {.max_edges = 4}, errc::resource_limit);
  rejected(input, {.max_record_bytes = 8}, errc::resource_limit);
  encoded group, bad;
  bad.text(1, "(A,B);"); group.text(1, "missing"); group.text(2, "sample"); bad.message(3, group);
  rejected(bad, {}, errc::invalid_graph);
  bad = {}; bad.text(1, "(A,A);"); group = {}; group.text(1, "A"); group.text(2, "sample"); bad.message(3, group);
  rejected(bad, {}, errc::invalid_graph);
  bad = {}; bad.text(1, "A;"); group = {}; group.text(1, "A"); group.text(2, "sample");
  bad.message(3, group); bad.message(3, group);
  rejected(bad, {}, errc::invalid_graph);
  bad = {}; bad.text(1, "A;"); group = {}; bad.message(2, group); bad.message(2, group);
  rejected(bad, {}, errc::invalid_graph);
  // Known field with a wrong wire type, and truncated nested record.
  bad = {}; bad.integer(1, 0); rejected(bad, {}, errc::malformed);
  bad = {}; bad.text(1, "A;"); bad.varint(18); bad.varint(100); bad.varint(1);
  rejected(bad, {}, errc::malformed);
  {
    memory_budget memory(64);
    load_options options{.memory = &memory};
    error err;
    { graph g; CHECK(!load_usher(input.view(), reference(), options, g, err)); CHECK(err.code == errc::resource_limit); }
    CHECK(memory.current() == 0);
  }
  {
    memory_budget memory;
    load_options options{.memory = &memory};
    error err;
    { graph g; CHECK(!load_usher({nullptr, 1, 17}, reference(), options, g, err));
      CHECK(err.code == errc::malformed && err.offset == 17); }
    { graph g; CHECK(!load_usher(input.view(), {nullptr, 1, 0}, options, g, err));
      CHECK(err.code == errc::malformed); }
    CHECK(memory.current() == 0);
  }
  {
    newick_result result;
    newick_entry entries[3];
    newick_frame frame;
    const wire::slice source{reinterpret_cast<const uint8_t*>("(A,B);"), 6, 0};
    CHECK(!scan_newick({nullptr, 1, 19}, nullptr, 0, nullptr, 0, result));
    CHECK(result.offset == 19);
    CHECK(!scan_newick(source, entries, 3, nullptr, 0, result));
    CHECK(!scan_newick(source, entries, 3, &frame, 0, result));
    CHECK(!scan_newick(source, entries, 1, &frame, 1, result));
  }
}

void deep_tree() {
  constexpr size_t depth = 8192;
  uint8_t newick[2 * depth + 2];
  for (size_t i = 0; i < depth; ++i) newick[i] = '(';
  newick[depth] = 'A';
  for (size_t i = 0; i < depth; ++i) newick[depth + 1 + i] = ')';
  newick[2 * depth + 1] = ';';
  encoded input; input.bytes(1, newick, sizeof(newick));
  memory_budget memory(64 * 1024 * 1024);
  load_options options{.memory = &memory};
  error err;
  {
    graph g;
    CHECK(load_usher(input.view(), {}, options, g, err));
    if (err.code != errc::none) return;
    CHECK(g.nodes.size() == depth + 2 && g.edges.size() == depth + 1);
    CHECK(g.edges[depth].parent == depth - 1 && g.edges[depth].child == depth);
    CHECK(equals(g, g.nodes[depth].label, "A"));
  }
  CHECK(memory.current() == 0);
}
}  // namespace

int main() {
  successful(storage_backend::chain);
  successful(storage_backend::cdra);
  preorder_and_quoted();
  invalid_inputs();
  deep_tree();
  if (!failures) printf("UShER importer tests passed\n");
  return failures ? 1 : 0;
}
