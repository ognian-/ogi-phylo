#include <ogi_phylo/graph.hpp>

extern "C" int printf(const char*, ...);

using namespace ogi_phylo;
namespace {
int failures = 0;
void check(bool okay, int line) {
  if (!okay) { printf("native assertion failed at line %d\n", line); ++failures; }
}
#define CHECK(value) check((value), __LINE__)

struct encoded {
  uint8_t data[4096]{};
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
    size_t length = 0;
    while (value[length]) ++length;
    bytes(field, reinterpret_cast<const uint8_t*>(value), length);
  }
  void message(unsigned field, const encoded& value) { bytes(field, value.data, value.size); }
  void fixed(unsigned field, uint32_t value) {
    varint((uint64_t(field) << 3) | 5);
    for (unsigned i = 0; i != 4; ++i) data[size++] = uint8_t(value >> (i * 8));
  }
  byte_view view() const { return {data, size, 0}; }
};

encoded fixture() {
  encoded root, names, more_names, other_names, first_edge, second_edge, mut, packed;
  names.text(2, "a"); names.integer(1, 20); names.text(2, "b");
  more_names.integer(1, 20); more_names.text(2, "c");
  other_names.text(2, "d"); other_names.integer(1, uint64_t(-7));
  root.message(2, names);
  root.text(3, "discarded"); root.text(4, "ACGT");
  root.message(2, other_names);
  mut.integer(1, 1); mut.integer(1, 2);
  mut.integer(2, 0); mut.integer(2, 1);
  mut.integer(3, 3);
  packed.varint(1); packed.varint(2);
  mut.bytes(3, packed.data, packed.size);
  mut.text(5, "old-chromosome"); mut.text(5, "chrX");
  mut.integer(100, 12);
  first_edge.message(5, mut);
  first_edge.integer(1, 7); first_edge.integer(1, 999);
  first_edge.integer(4, 20); first_edge.integer(2, 50);
  first_edge.integer(3, 0);
  first_edge.fixed(6, 0); first_edge.fixed(6, 0x3fc00000);
  second_edge.integer(2, 50); second_edge.integer(4, uint64_t(-7));
  second_edge.integer(1, 1000); second_edge.integer(3, 1);
  root.message(1, first_edge);
  root.message(2, more_names);
  root.message(1, second_edge);
  root.text(3, "reference");
  // Unknown fields include a deprecated group with a nested scalar.
  root.varint((uint64_t(100) << 3) | 3);
  root.integer(1, 99);
  root.varint((uint64_t(100) << 3) | 4);
  return root;
}

bool equals(const graph& g, text_ref ref, const char* value) {
  size_t length = 0;
  while (value[length]) ++length;
  return g.text_equal(ref, {reinterpret_cast<const uint8_t*>(value), length, 0});
}

void successful(storage_backend backend) {
  const auto input = fixture();
  memory_budget memory(64 * 1024 * 1024);
  error err;
  load_options options{.memory = &memory, .storage = backend};
  {
    graph g;
    const bool loaded = load_native(input.view(), options, g, err);
    if (!loaded) printf("native load error: %s at %llu\n", err.message,
                        static_cast<unsigned long long>(err.offset));
    CHECK(loaded);
    if (!loaded) return;
    CHECK(g.format == source_format::native);
    CHECK(g.nodes.size() == 3 && g.edges.size() == 2);
    CHECK(g.nodes[0].source_id == -7 && g.nodes[1].source_id == 20 && g.nodes[2].source_id == 50);
    CHECK(g.edges[0].source_id == 999 && g.edges[1].source_id == 1000);
    CHECK(g.edges[0].parent == 2 && g.edges[0].child == 1 && g.edges[0].clade == 0);
    CHECK(g.edges[1].parent == 2 && g.edges[1].child == 0 && g.edges[1].clade == 1);
    CHECK(g.edges[0].weight == 1.5f && g.edges[1].weight == 0.0f);
    CHECK(g.edges[0].mutation_begin == 0 && g.edges[0].mutation_count == 1);
    CHECK(g.edges[1].mutation_begin == 1 && g.edges[1].mutation_count == 0);
    CHECK(g.mutations.size() == 1 && g.alleles.size() == 3);
    CHECK(g.mutations[0].position == 2 && g.mutations[0].parent == 1);
    CHECK(g.mutations[0].alleles_begin == 0 && g.mutations[0].allele_count == 3);
    CHECK(!g.mutations[0].has_reference);
    CHECK(g.alleles[0] == 3 && g.alleles[1] == 1 && g.alleles[2] == 2);
    CHECK(equals(g, g.mutations[0].chromosome, "chrX"));
    CHECK(equals(g, g.reference_id, "reference") && equals(g, g.reference_sequence, "ACGT"));
    CHECK(g.samples.size() == 4 && g.nodes[0].samples_begin == 0 && g.nodes[0].sample_count == 1);
    CHECK(g.nodes[1].samples_begin == 1 && g.nodes[1].sample_count == 3);
    CHECK(g.nodes[2].samples_begin == 4 && g.nodes[2].sample_count == 0);
    CHECK(equals(g, g.samples[0], "d") && equals(g, g.samples[1], "a"));
    CHECK(equals(g, g.samples[2], "b") && equals(g, g.samples[3], "c"));
    CHECK(g.nodes[1].compat_sample_present && equals(g, g.nodes[1].compat_sample, "c"));
    CHECK(g.strings.size() == 21 && g.metrics.copied_bytes == 21);
    CHECK(g.metrics.source_records == 2 && g.metrics.scan_ns > 0 && g.metrics.materialize_ns > 0);
  }
  CHECK(memory.current() == 0);
}

void rejected(encoded input, load_options options, errc expected) {
  memory_budget memory(64 * 1024 * 1024);
  options.memory = &memory;
  error err;
  {
    graph g;
    CHECK(!load_native(input.view(), options, g, err));
    CHECK(err.code == expected);
  }
  CHECK(memory.current() == 0);
}

void parallel_equivalence(storage_backend backend) {
  memory_budget memory(64 * 1024 * 1024);
  error err;
  buffer<uint8_t> input(memory);
  constexpr unsigned edge_count = 769;
  for (unsigned i = 0; i != edge_count; ++i) {
    encoded record, edge, mutation, names;
    if (i % 3 == 0) {
      mutation.integer(1, i + 1); mutation.integer(2, 0);
      mutation.integer(3, 2); mutation.text(5, i % 2 ? "chr1" : "chr22");
      edge.message(5, mutation);
    }
    edge.integer(1, i + 1000); edge.integer(2, 0);
    edge.integer(3, i); edge.integer(4, i + 1);
    record.message(1, edge);
    if (i % 101 == 0) {
      names.text(2, "sample"); names.integer(1, i + 1);
      record.message(2, names);
      record.text(4, "ACGT");
    }
    for (size_t j = 0; j != record.size; ++j) CHECK(input.push(record.data[j], err));
  }
  graph serial, parallel;
  const byte_view bytes{input.data(), input.size(), 900};
  const bool serial_ok = load_native(bytes, {.memory = &memory, .storage = backend}, serial, err);
  CHECK(serial_ok);
  const bool parallel_ok = load_native(bytes,
      {.memory = &memory, .storage = backend, .workers = 3}, parallel, err);
  if (!parallel_ok) printf("parallel native error: %s at %llu\n", err.message,
                          static_cast<unsigned long long>(err.offset));
  CHECK(parallel_ok);
  if (!serial_ok || !parallel_ok) return;
  CHECK(parallel.metrics.workers_used == 3 && serial.metrics.workers_used == 1);
  CHECK(parallel.metrics.worker_stack_bytes == 2 * 256 * 1024);
  CHECK(serial.nodes.size() == parallel.nodes.size() && serial.edges.size() == parallel.edges.size());
  CHECK(serial.mutations.size() == parallel.mutations.size() && serial.alleles.size() == parallel.alleles.size());
  CHECK(serial.strings.size() == parallel.strings.size() && serial.samples.size() == parallel.samples.size());
  for (uint64_t i = 0; i != serial.nodes.size(); ++i) {
    CHECK(serial.nodes[i].source_id == parallel.nodes[i].source_id);
    CHECK(serial.nodes[i].sample_count == parallel.nodes[i].sample_count);
    CHECK(serial.nodes[i].samples_begin == parallel.nodes[i].samples_begin);
    CHECK(serial.nodes[i].compat_sample_present == parallel.nodes[i].compat_sample_present);
  }
  for (uint64_t i = 0; i != serial.edges.size(); ++i) {
    CHECK(serial.edges[i].source_id == parallel.edges[i].source_id);
    CHECK(serial.edges[i].parent == parallel.edges[i].parent && serial.edges[i].child == parallel.edges[i].child);
    CHECK(serial.edges[i].clade == parallel.edges[i].clade);
    CHECK(serial.edges[i].mutation_begin == parallel.edges[i].mutation_begin);
    CHECK(serial.edges[i].mutation_count == parallel.edges[i].mutation_count);
  }
  for (uint64_t i = 0; i != serial.mutations.size(); ++i) {
    CHECK(serial.mutations[i].position == parallel.mutations[i].position);
    CHECK(serial.mutations[i].alleles_begin == parallel.mutations[i].alleles_begin);
    CHECK(serial.mutations[i].allele_count == parallel.mutations[i].allele_count);
    CHECK(serial.mutations[i].chromosome.offset == parallel.mutations[i].chromosome.offset);
    CHECK(serial.mutations[i].chromosome.size == parallel.mutations[i].chromosome.size);
  }
  for (uint64_t i = 0; i != serial.alleles.size(); ++i) CHECK(serial.alleles[i] == parallel.alleles[i]);
  for (uint64_t i = 0; i != serial.strings.size(); ++i) CHECK(serial.strings[i] == parallel.strings[i]);
  for (uint64_t i = 0; i != serial.samples.size(); ++i)
    CHECK(serial.samples[i].offset == parallel.samples[i].offset && serial.samples[i].size == parallel.samples[i].size);
}

void corrupted_inputs() {
  const auto original = fixture();
  const uint8_t masks[] = {1, 0x80, 0xff};
  // Exercise the checked scanner and every cleanup path on byte corruptions,
  // including mutations that still form valid protobuf and must materialize.
  for (size_t byte = 0; byte != original.size; ++byte) {
    for (auto mask : masks) {
      auto candidate = original;
      candidate.data[byte] ^= mask;
      memory_budget memory(4 * 1024 * 1024);
      error err;
      {
        graph g;
        if (load_native(candidate.view(), {.memory = &memory,
              .max_record_bytes = 1024, .max_nodes = 64, .max_edges = 64}, g, err)) {
          CHECK(g.nodes.size() <= 64 && g.edges.size() <= 64);
          CHECK(g.nodes.size() == g.plan.nodes && g.edges.size() == g.plan.edges);
          CHECK(g.mutations.size() == g.plan.mutations && g.alleles.size() == g.plan.alleles);
          for (uint64_t i = 0; i != g.edges.size(); ++i)
            CHECK(g.edges[i].parent < g.nodes.size() && g.edges[i].child < g.nodes.size());
        } else {
          CHECK(err.code != errc::none);
        }
      }
      CHECK(memory.current() == 0);
    }
  }
}
}

int main() {
  successful(storage_backend::chain);
  successful(storage_backend::cdra);
  parallel_equivalence(storage_backend::chain);
  parallel_equivalence(storage_backend::cdra);
  corrupted_inputs();
  {
    const auto input = fixture();
    rejected(input, {.max_edges = 1}, errc::resource_limit);
    rejected(input, {.max_nodes = 2}, errc::resource_limit);
    rejected(input, {.max_record_bytes = 4}, errc::resource_limit);
    rejected(input, {.workers = 0}, errc::resource_limit);
    rejected(input, {.workers = 65}, errc::resource_limit);
  }
  {
    encoded bad, edge, mutation;
    // A packed allele must not consume the following field to finish a varint.
    const uint8_t unfinished[] = {0x80};
    mutation.bytes(3, unfinished, sizeof(unfinished));
    mutation.integer(1, 1);
    edge.message(5, mutation); bad.message(1, edge);
    rejected(bad, {}, errc::malformed);
  }
  {
    encoded bad, edge;
    edge.integer(6, 1); bad.message(1, edge);
    rejected(bad, {}, errc::malformed);
  }
  {
    encoded bad;
    bad.varint(0x0a); bad.varint(100); bad.integer(1, 1);
    rejected(bad, {}, errc::malformed);
  }
  {
    encoded defaults, edge, name;
    name.text(2, "default-node");
    defaults.message(1, edge); defaults.message(2, name);
    memory_budget memory;
    error err;
    graph g;
    CHECK(load_native(defaults.view(), {.memory = &memory}, g, err));
    CHECK(g.nodes.size() == 1 && g.nodes[0].source_id == 0);
    CHECK(g.edges.size() == 1 && g.edges[0].parent == 0 && g.edges[0].child == 0);
    CHECK(g.nodes[0].sample_count == 1 && equals(g, g.samples[0], "default-node"));
  }
  {
    memory_budget memory(64);
    error err;
    graph g;
    CHECK(!load_native(fixture().view(), {.memory = &memory}, g, err));
    CHECK(err.code == errc::resource_limit);
  }
  {
    error err;
    graph g;
    CHECK(!load_native({}, {}, g, err) && err.code == errc::resource_limit);
  }
  if (!failures) printf("native checks passed\n");
  return failures ? 1 : 0;
}
