#include "topology_family_commands.hpp"
#include "topology_family_query.hpp"

namespace matsen::larch3::family_commands {

bool write_uint(byte_sink sink, uint64_t value) noexcept {
  char text[20];
  size_t end = sizeof(text);
  do {
    text[--end] = char('0' + value % 10);
    value /= 10;
  } while (value);
  return sink.write({text + end, sizeof(text) - end});
}

bool write_mask(byte_sink sink, const uint64_t* mask, size_t words) noexcept {
  bool leading = true;
  while (words) {
    auto word = mask[--words];
    if (leading && !word) continue;
    char text[16];
    for (size_t j = 0; j < 16; ++j) text[15 - j] = hex_digits[(word >> (4 * j)) & 15];
    size_t pos = 0;
    if (leading)
      while (pos < 15 && text[pos] == '0') ++pos;
    if (!sink.write({text + pos, 16 - pos})) return false;
    leading = false;
  }
  return !leading;
}

// The checker evaluates the independently reconstructed circuits using
// immutable integers and its own per-gate forward and reverse recurrences.
// No producer values, masks, support rows or scheduling hints are trusted.
bool run::verify_totals(const family_circuit& circuit, size_t clades, family_totals& result) noexcept {
  struct gate {
    natural below{}, above{};
    bool needs_credit{}, live{};
  };
  family_math arithmetic{memory, work, opts.max_limbs, 0, err};
  buffer<gate> cells{memory, true};
  buffer<natural> hits{memory, true};
  const auto root = circuit.root;
  if (root > circuit.gates.size()) return fail(err, errc::invalid_graph, root, "missing proof root");
  if (!work.take(root + 1) || !cells.resize(root + 1, err) || !arithmetic.one(cells[0].below)) return false;
  cells[root].live = true;
  for (size_t i = root; i; --i) {
    if (!work.take()) return false;
    if (!cells[i].live) continue;
    const auto& g = circuit.gates[i - 1];
    if (g.left >= i || g.right >= i) return fail(err, errc::invalid_graph, i, "noncausal proof gate");
    cells[g.left].live = cells[g.right].live = true;
  }
  if (clades) {
    if (!work.take(clades) || !hits.resize(clades, err) || !result.support.resize(clades, err)) return false;
    for (auto m : circuit.marks) {
      if (!work.take()) return false;
      if (m.clade >= clades || m.gate > circuit.gates.size())
        return fail(err, errc::invalid_graph, m.clade, "invalid proof mark");
      if (m.gate <= root) cells[m.gate].needs_credit = true;
      result.support[m.clade].count = 1;
    }
  }
  for (size_t i = 1; i <= root; ++i) {
    if (!work.take()) return false;
    auto& z = cells[i];
    if (!z.live) continue;
    const auto& g = circuit.gates[i - 1];
    const auto& a = cells[g.left];
    const auto& b = cells[g.right];
    z.needs_credit |= a.needs_credit || b.needs_credit;
    if (!(g.product ? arithmetic.mul(a.below, b.below, z.below) : arithmetic.add(a.below, b.below, z.below)))
      return false;
  }
  const auto append = [&](natural value, decimal_range& r) noexcept {
    r.begin = result.digits.size();
    if (!arithmetic.decimal(value, result.digits)) return false;
    r.count = result.digits.size() - r.begin;
    return true;
  };
  if (!append(cells[root].below, result.root)) return false;
  if (!clades) return true;
  cells[root].above = cells[0].below;
  for (size_t i = root; i; --i) {
    if (!work.take()) return false;
    if (!cells[i].above.count) continue;
    const auto& g = circuit.gates[i - 1];
    const auto credit = [&](gate& target, natural sibling) noexcept {
      if (!target.needs_credit) return true;
      auto count = cells[i].above;
      if (g.product && !arithmetic.mul(count, sibling, count)) return false;
      return arithmetic.add(target.above, count, target.above);
    };
    if (!credit(cells[g.left], cells[g.right].below) || !credit(cells[g.right], cells[g.left].below))
      return false;
  }
  for (auto m : circuit.marks) {
    if (!work.take()) return false;
    if (m.gate > root || !cells[m.gate].live) continue;
    natural count{};
    auto& hit = hits[m.clade];
    if (!arithmetic.mul(cells[m.gate].above, cells[m.gate].below, count) || !arithmetic.add(hit, count, hit))
      return false;
  }
  for (size_t i = 0; i < clades; ++i)
    if (result.support[i].count && !append(hits[i], result.support[i])) return false;
  return true;
}

bool run::filters(size_t tips, buffer<uint64_t>& out, bool protect) noexcept {
  const size_t words = (tips + 63) / 64;
  auto add = [&](string_view hex) noexcept {
    const auto first = out.size();
    if (hex.empty() || hex.size() > ((tips + 3) / 4) || hex[0] == '0')
      return fail(err, errc::malformed, first, "expected a canonical proper clade mask");
    if (!work.take(hex.size()) || !work.take(words)) return false;
    for (size_t i = 0; i < words; ++i)
      if (!out.push(0, err)) return false;
    size_t bits = 0;
    for (size_t i = 0; i < hex.size(); ++i) {
      const auto c = hex[hex.size() - 1 - i];
      const unsigned x = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
      if (x == 16) return fail(err, errc::malformed, i, "expected lowercase hexadecimal clade");
      bits += __builtin_popcount(x);
      out[first + i / 16] |= uint64_t{x} << (4 * (i % 16));
    }
    if (bits < 2 || bits >= tips || (tips % 64 && (out[first + words - 1] >> (tips % 64))))
      return fail(err, errc::invalid_graph, first, "filter is not a proper nontrivial clade");
    for (size_t j = 0; j < first; j += words) {
      if (!work.take(words)) return false;
      if (!__builtin_memcmp(out.data() + first, out.data() + j, words * sizeof(uint64_t)))
        return fail(err, errc::invalid_graph, j, "duplicate clade filter");
    }
    return true;
  };
  if (opts.contains && !protect) {
    struct stat st{};
    if (::stat(opts.contains, &st) || !S_ISREG(st.st_mode))
      return fail(err, errc::io, 0, "missing membership clade list");
    if (!st.st_size) return true;  // An unresolved star.
    buffer<uint8_t> data{memory, true};
    if (!topology_receipt_detail::load_bytes(opts.contains, data, work, err)) return false;
    size_t start = 0;
    for (size_t i = 0; i < data.size(); ++i)
      if (data[i] == '\n') {
        if (!add({reinterpret_cast<const char*>(data.data() + start), i - start})) return false;
        start = i + 1;
      }
    if (start < data.size() &&
        !add({reinterpret_cast<const char*>(data.data() + start), data.size() - start}))
      return false;
  } else {
    // Skip switches without a value. Skip other flags with
    // their value so a path named "--require" cannot become a query.
    for (int i = 2; i < opts.nargs;) {
      const string_view flag{opts.args[i++]};
      if (flag == "--tight-covers" || flag == "--multiset" || flag == "--random-release" ||
          (flag == "--grammar" && opts.optimal)) continue;
      if (i == opts.nargs || (flag == (protect ? "--protect" : "--require") && !add(opts.args[i]))) return false;
      ++i;
    }
    if (out.size() / words != (protect ? opts.protected_count : opts.filters))
      return fail(err, errc::invalid_graph, out.size(), "incomplete clade query");
  }
  return true;
}

bool run::query_dag() noexcept {
  family_graph g{memory};
  family_circuit c{memory};
  buffer<uint64_t> required{memory, true};
  if (!intake(source, opts.node_ids, memory, work, g, err) || !filters(g.tips.size(), required) ||
      !compile_counts(g, true, true, memory, work, c, err))
    return false;
  family_math math{memory, work, opts.max_limbs, opts.seed, err};
  buffer<char> digits{memory, true};
  struct output {
    const family_graph& graph;
    topology_bound_meter& work;
    byte_sink sink{};
    uint64_t count{};
    static bool sample(void* ptr, const buffer<size_t>& clades) noexcept {
      auto& self = *static_cast<output*>(ptr);
      if (!write_uint(self.sink, self.count++) || !self.sink.write("\t")) return false;
      bool first = true;
      for (auto v : clades) {
        if (!self.work.take(self.graph.words) || (!first && !self.sink.write(",")) ||
            !write_mask(self.sink, self.graph.masks.data() + v * self.graph.words, self.graph.words))
          return false;
        first = false;
      }
      return self.sink.write("\n");
    }
  } rows{g, work};
  const auto execute = [&](byte_sink sink) noexcept {
    rows.sink = sink;
    return query(g, c, required, opts.contains != nullptr, opts.samples, output::sample, &rows, math, memory,
                 work, digits, err) &&
           (!opts.samples || sink.flush());
  };
  if (!(opts.samples ? artifact("/samples.tsv", execute) : execute({}))) return false;
  if (!artifact("/conditions.tsv", [&](byte_sink sink) noexcept {
        for (size_t i = 0; i < required.size(); i += g.words)
          if (!write_mask(sink, required.data() + i, g.words) || !sink.write("\n")) return false;
        return sink.flush();
      }))
    return false;
  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.topology-query.v1")
        .field("complete", true)
        .field("scope", "input_rooted_unordered_displayed_arities")
        .field("source_sha256", pin)
        .field("leaf_identity", opts.node_ids ? "node-id" : "name")
        .field("leaves", g.tips.size())
        .field("distinct_topologies", string_view{digits.data(), digits.size()})
        .field("exact_membership", opts.contains != nullptr)
        .field("conditions", required.size() / g.words)
        .field("samples_requested", opts.samples)
        .field("samples", rows.count)
        .field("seed", opts.seed)
        .field("states", c.states)
        .field("products", c.products)
        .field("max_prefix", c.max_prefix);
    return ranks(j, g.tips) && j.end().finish_line();
  });
}

}  // namespace matsen::larch3::family_commands
