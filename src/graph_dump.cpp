#include <ogi_phylo/graph.hpp>
#include <ogi/io/write_fd.hpp>
#include <stdio.h>

namespace ogi_phylo {
namespace {
bool write_all(int fd, const char* data, size_t size, error& err) {
  const auto result=ogi::io::write_fd_all(fd,{reinterpret_cast<const uint8_t*>(data),size});
  if(result.error_number)
    return fail(err, errc::io, 0, result.no_progress?"dump write made no progress":"dump write failed");
  return true;
}
bool emit_text(const graph& g, text_ref text, int fd, error& err) {
  static constexpr char hex[] = "0123456789abcdef";
  char out[4096]; size_t used = 0;
  for (uint64_t i = 0; i < text.size; ++i) {
    auto ch = g.strings[text.offset + i]; out[used++] = hex[ch >> 4]; out[used++] = hex[ch & 15];
    if (used == sizeof(out)) { if (!write_all(fd, out, used, err)) return false; used = 0; }
  }
  return write_all(fd, out, used, err);
}
}
bool dump_graph(const graph& g, int fd, error& err) noexcept {
  if (!g.finalized || !g.memory) return fail(err, errc::invalid_graph, 0, "dump requires a finalized graph");
  struct name_slot { uint64_t representative{}, count{}; bool occupied{}; };
  buffer<name_slot> generated_names{*g.memory, true};
  uint64_t unnamed = 0;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    auto text = n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
    if (n.kind == node_kind::leaf && !text.size) ++unnamed;
  }
  if (unnamed && g.format == source_format::native) {
    size_t capacity = 1;
    if (unnamed > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "generated sample index overflow");
    while (capacity < unnamed * 2) {
      if (capacity > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "generated sample index overflow");
      capacity *= 2;
    }
    if (!generated_names.resize(capacity, err)) return false;
  }
  char line[256];
  if (!write_all(fd, "R\t", 2, err) || !emit_text(g, g.reference_sequence, fd, err) || !write_all(fd, "\n", 1, err)) return false;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    auto kind = n.kind == node_kind::ua ? "ua" : n.kind == node_kind::inner ? "inner" : "leaf";
    auto length = snprintf(line, sizeof(line), "N\t%llu\t%s\t", (unsigned long long)i, kind);
    if (!write_all(fd, line, size_t(length), err)) return false;
    auto sample = n.compat_sample_present ? n.compat_sample :
      n.sample_count ? g.samples[n.samples_begin] : text_ref{};
    if (sample.size && !emit_text(g, sample, fd, err)) return false;
    if (!sample.size && n.kind == node_kind::leaf) {
      // Missing labels follow larch's explicit compact-genome string fallback.
      // A suffix distinguishes identical unlabeled sequences in native input.
      if (!write_all(fd, "3c", 2, err)) return false;
      auto genome_cursor = g.genome_storage.begin(n.genome);
      genome_entry v{};
      while (g.genome_storage.next(genome_cursor, v)) {
        char raw[64];
        int count = snprintf(raw, sizeof(raw), "%d%c,", v.position, "ACGT"[v.base]);
        for (int k = 0; k < count; ++k) {
          static constexpr char hex[] = "0123456789abcdef";
          char pair[] = {hex[uint8_t(raw[k]) >> 4], hex[uint8_t(raw[k]) & 15]};
          if (!write_all(fd, pair, 2, err)) return false;
        }
      }
      if (!write_all(fd, "3e", 2, err)) return false;
      if (generated_names.size()) {
        uint64_t hash = g.genome_storage.fingerprint(n.genome);
        auto index = size_t(hash) & (generated_names.size() - 1);
        for (;;) {
          auto& slot = generated_names[index];
          if (!slot.occupied) { slot = {i, 1, true}; break; }
          const auto& previous = g.nodes[slot.representative];
          bool equal = g.genome_storage.exact_equal(previous.genome, n.genome);
          if (equal) {
            char suffix[64]; int count = snprintf(suffix, sizeof(suffix), "#%llu", (unsigned long long)slot.count++);
            static constexpr char hex[] = "0123456789abcdef";
            for (int k = 0; k < count; ++k) {
              char pair[] = {hex[uint8_t(suffix[k]) >> 4], hex[uint8_t(suffix[k]) & 15]};
              if (!write_all(fd, pair, 2, err)) return false;
            }
            break;
          }
          index = (index + 1) & (generated_names.size() - 1);
        }
      }
    }
    if (!write_all(fd, "\t", 1, err)) return false;
    auto genome_cursor = g.genome_storage.begin(n.genome);
    genome_entry v{};
    bool first_genome_entry = true;
    while (g.genome_storage.next(genome_cursor, v)) {
      length = snprintf(line, sizeof(line), "%s%d:%d", first_genome_entry ? "" : ",", v.position, v.base);
      if (!write_all(fd, line, size_t(length), err)) return false;
      first_genome_entry = false;
    }
    if (!write_all(fd, "\n", 1, err)) return false;
  }
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    const auto& e = g.edges[i]; uint32_t bits{}; memcpy(&bits, &e.weight, sizeof(bits));
    auto length = snprintf(line, sizeof(line), "E\t%llu\t%llu\t%llu\t%08x\t", (unsigned long long)e.parent,
      (unsigned long long)e.clade, (unsigned long long)e.child, bits);
    if (!write_all(fd, line, size_t(length), err)) return false;
    // Compatibility projection: repeated positions are emitted in source order;
    // the differential adapter normalizes last-write-wins mutation maps.
    int64_t last_position = -1;
    bool first = true;
    for (;;) {
      uint64_t chosen = __UINT64_MAX__;
      int64_t position = __INT64_MAX__;
      for (uint64_t j = 0; j < e.mutation_count; ++j) {
        const auto& value = g.mutations[e.mutation_begin + j];
        if (value.position > last_position && value.position <= position) {
          chosen = j; position = value.position;
        }
      }
      if (chosen == __UINT64_MAX__) break;
      const auto& m = g.mutations[e.mutation_begin + chosen];
      int32_t allele = m.allele_count ? g.alleles[m.alleles_begin] : 0;
      length = snprintf(line, sizeof(line), "%s%d:%d:%d", first ? "" : ",", m.position, m.parent, allele);
      if (!write_all(fd, line, size_t(length), err)) return false;
      first = false; last_position = position;
    }
    if (!write_all(fd, "\n", 1, err)) return false;
  }
  return true;
}

}  // namespace ogi_phylo
