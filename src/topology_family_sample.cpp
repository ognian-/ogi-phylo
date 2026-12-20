#include "topology_family_sample.hpp"

#include <ogi/io/protobuf_writer.hpp>

namespace matsen::family {
namespace {

bool choose(const symbolic_result& groups, family_math& math, size_t& source, error& err) noexcept {
  const size_t mark = math.checkpoint();
  natural ticket{};
  if (!math.random_below(groups.sum, ticket)) return false;
  for (size_t i = 0; i < groups.families; ++i) {
    const auto weight = groups.members[i].count;
    if (!weight.count) continue;
    int order{};
    if (!math.compare(ticket, weight, order)) return false;
    if (order < 0) {
      source = i;
      return math.rewind(mark);
    }
    if (!math.sub(ticket, weight, ticket)) return false;
  }
  return fail(err, errc::invalid_graph, 0, "symbolic family weights do not cover the draw");
}

struct sampler {
  const symbolic_result& groups;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  const size_t n{groups.tips}, words{groups.words}, nodes{2 * n - 1};
  buffer<dag_pair> raw{memory, true};
  buffer<size_t> roots{memory, true}, edges{memory, true}, ids{memory, true}, parent{memory, true};

  bool prepare(sampled_tree& t) noexcept {
    if (nodes > SIZE_MAX / words) return fail(err, errc::overflow, n, "sampled tree mask extent overflows");
    for (size_t i = 0; i < groups.families; ++i) {
      const auto& m = groups.members[i];
      const bool nonempty = m.count.count != 0;
      if (m.begin > groups.regions.size() || m.regions > groups.regions.size() - m.begin || m.regions >= n ||
          nonempty != (m.regions != 0))
        return fail(err, errc::invalid_graph, i, "invalid symbolic member range");
    }
    t.words = words;
    const auto resize = [&](auto& data, size_t count) noexcept {
      return work.take(count) && data.resize(count, err);
    };
    if (!resize(t.masks, nodes * words) || !resize(t.children, nodes) || !resize(raw, nodes) ||
        !resize(roots, n) || !resize(edges, nodes) || !resize(ids, nodes) || !resize(parent, nodes))
      return false;
    for (size_t i = 0; i < n; ++i) t.masks[i * words + i / 64] = uint64_t{1} << (i % 64);
    return true;
  }

  // With j existing units there are 2j-1 choices, including the stem.
  // Removing the last unit and suppressing its parent uniquely reverses
  // insertion. Thus every unordered binary refinement has equal probability.
  bool refine(const symbolic_member& m) noexcept {
    size_t next = n;
    for (size_t i = 0; i < m.regions; ++i) {
      if (!work.take()) return false;
      const auto [begin, count] = groups.regions[m.begin + i];
      if (count < 2 || count - 1 > nodes - next || begin > groups.children.size() ||
          count > groups.children.size() - begin)
        return fail(err, errc::invalid_graph, i, "invalid symbolic region");
      for (size_t j = 0; j < count; ++j) {
        if (!work.take()) return false;
        size_t child = groups.children[begin + j];
        if (child >= n) {
          const size_t region = child - n;
          if (region < m.begin || region >= m.begin + i)
            return fail(err, errc::invalid_graph, child, "invalid symbolic subregion");
          child = roots[region - m.begin];
        }
        if (!j) {
          edges[0] = child;
          continue;
        }
        size_t at{};
        const size_t width = 2 * j - 1;
        if (!math.pick_index(width, at)) return false;
        edges[width] = edges[at];
        edges[width + 1] = child;
        edges[at] = next + j - 1;
      }
      roots[i] = edges[0];
      if (!work.take(count)) return false;
      for (size_t j = 1; j < count; ++j) raw[next++] = {edges[2 * j - 1], edges[2 * j]};
    }
    return next == nodes || fail(err, errc::invalid_graph, next, "incomplete symbolic refinement");
  }

  bool postorder(sampled_tree& t) noexcept {
    const auto& m = groups.members[t.source];
    if (!work.take(nodes)) return false;
    for (auto& id : ids) id = SIZE_MAX;
    // Visit parent, right, left and number internal vertices backwards.
    size_t top = 0, next = nodes, visited = 0;
    edges[top++] = roots[m.regions - 1];
    while (top) {
      if (!work.take()) return false;
      const size_t v = edges[--top];
      if (v >= nodes || ids[v] != SIZE_MAX)
        return fail(err, errc::invalid_graph, v, "repeated symbolic refinement vertex");
      ++visited;
      if (v < n) {
        ids[v] = v;
      } else {
        if (top > nodes - 2 || next == n) return fail(err, errc::invalid_graph, v, "invalid binary sample");
        ids[v] = --next;
        t.children[next] = raw[v];
        edges[top++] = raw[v].left;
        edges[top++] = raw[v].right;
      }
    }
    if (visited != nodes) return fail(err, errc::invalid_graph, visited, "disconnected binary sample");
    for (size_t v = n; v < nodes; ++v) {
      if (!work.take(words)) return false;
      auto& p = t.children[v];
      p = {ids[p.left], ids[p.right]};
      parent[p.left] = parent[p.right] = v;
      for (size_t w = 0; w < words; ++w)
        t.masks[v * words + w] = t.masks[p.left * words + w] | t.masks[p.right * words + w];
    }
    parent[nodes - 1] = nodes;
    for (size_t i = 0; i < m.regions; ++i) {
      if (!work.take(words)) return false;
      const size_t v = ids[roots[i]];
      for (size_t w = 0; w < words; ++w)
        if (t.masks[v * words + w] != groups.masks[(m.begin + i) * words + w])
          return fail(err, errc::invalid_graph, i, "sample does not refine its selected hierarchy");
    }
    return true;
  }

  // Any matching clade is an ancestor of its first tip. Once an ancestor
  // contains an extra tip, every ancestor above it does too.
  bool matches(const sampled_tree& t, const symbolic_member& m, bool& result) noexcept {
    result = false;
    if (!m.regions) return true;
    for (size_t i = 0; i + 1 < m.regions; ++i) {
      if (!work.take(words)) return false;
      const auto* row = groups.masks.data() + (m.begin + i) * words;
      size_t first = 0;
      while (first < words && !row[first]) ++first;
      if (first == words) return fail(err, errc::invalid_graph, i, "empty symbolic region");
      const size_t tip = first * 64 + unsigned(__builtin_ctzll(row[first]));
      if (tip >= n) return fail(err, errc::invalid_graph, i, "symbolic mask exceeds the tip set");
      size_t v = parent[tip];
      for (; v < nodes; v = parent[v]) {
        if (!work.take(words)) return false;
        bool equal = true;
        for (size_t w = 0; w < words; ++w) {
          const auto x = t.masks[v * words + w];
          if (x & ~row[w]) return true;
          if (x != row[w]) equal = false;
        }
        if (equal) break;
      }
      if (v == nodes) return true;
    }
    result = true;
    return true;
  }

  bool draw(sampled_tree& t) noexcept {
    if (!prepare(t)) return false;
    // A particular tree proposed through a particular containing member
    // has probability 1/sum. Accept only its first such member, so every
    // distinct tree has the same accepted mass, even for nested families.
    for (;;) {
      if (!work.take() || !choose(groups, math, t.source, err) || !refine(groups.members[t.source]) ||
          !postorder(t))
        return false;
      ++t.draws;
      bool duplicate = false;
      for (size_t i = 0; i < t.source && !duplicate; ++i)
        if (!matches(t, groups.members[i], duplicate)) return false;
      if (!duplicate) return true;
    }
  }
};

struct change {
  size_t next, position;
  unsigned from, to;
};
struct traceback {
  buffer<size_t> head, parent;
  buffer<change> mutations;
  explicit traceback(memory_budget& m) noexcept : head{m, true}, parent{m, true}, mutations{m, true} {}
};

bool concrete(unsigned mask) noexcept { return mask && mask <= 8 && !(mask & (mask - 1)); }

// Bottom-up Fitch over all variable columns. In export mode, also choose
// one optimal assignment top down, retaining the parent state when possible.
// Descending sites and prepended changes give increasing positions per edge.
bool fitch(topology_bound_input input, const sampled_tree& t, memory_budget& memory,
           topology_bound_meter& work, uint64_t& score, traceback* trace, error& err) noexcept {
  const size_t n = input.leaves, nodes = t.children.size();
  if (n < 2 || n > SIZE_MAX / 2 || nodes != 2 * n - 1 || (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, n, "invalid sampled tree observation basis");
  buffer<uint8_t> states{memory, true};
  if (!work.take(nodes + 1) || !states.resize(nodes + 1, err)) return false;
  if (trace) {
    if (!work.take(nodes) || !trace->head.resize(nodes, err) || !work.take(nodes) ||
        !trace->parent.resize(nodes, err))
      return false;
    for (size_t i = n; i < nodes; ++i) {
      if (!work.take()) return false;
      const auto [a, b] = t.children[i];
      if (a >= i || b >= i || a == b || trace->parent[a] || trace->parent[b])
        return fail(err, errc::invalid_graph, i, "invalid sampled tree split");
      trace->parent[a] = trace->parent[b] = i;
    }
    trace->parent[nodes - 1] = nodes;
  }
  score = 0;
  for (size_t pos = input.sites; pos; --pos) {
    if (!work.take()) return false;
    const auto& c = input.columns[pos - 1];
    if (!concrete(c.reference_mask) || c.size > n || (c.size && !c.deviations))
      return fail(err, errc::invalid_graph, pos, "invalid sampled tree column");
    if (!c.size) continue;
    if (!work.take(nodes) || !work.take(c.size)) return false;
    for (size_t i = 0; i < n; ++i) states[i] = c.reference_mask;
    for (size_t j = 0; j < c.size; ++j) {
      const auto [v, mask] = c.deviations[j];
      if (v >= n || (j && v <= c.deviations[j - 1].leaf) || !concrete(mask) || mask == c.reference_mask)
        return fail(err, errc::invalid_graph, pos, "invalid sampled tip state");
      states[v] = mask;
    }
    uint64_t site = 0;
    for (size_t v = n; v < nodes; ++v) {
      const auto [a, b] = t.children[v];
      const uint8_t both = states[a] & states[b];
      states[v] = both ? both : states[a] | states[b];
      site += !both;
    }
    site += !(states[nodes - 1] & c.reference_mask);
    if (!checked_add(score, site, score))
      return fail(err, errc::overflow, pos, "sampled tree score overflows");
    if (!trace) continue;
    if (!work.take(nodes)) return false;
    states[nodes] = c.reference_mask;
    for (size_t k = nodes; k; --k) {
      const size_t v = k - 1;
      const unsigned above = states[trace->parent[v]];
      if (above & states[v]) {
        states[v] = uint8_t(above);
        continue;
      }
      const unsigned to = unsigned(__builtin_ctz(unsigned(states[v])));
      states[v] = uint8_t(1u << to);
      if (trace->mutations.size() == trace->mutations.capacity() && !work.take(trace->mutations.size()))
        return false;
      if (!trace->mutations.push({trace->head[v], pos, unsigned(__builtin_ctz(above)), to}, err))
        return false;
      trace->head[v] = trace->mutations.size();
    }
  }
  return true;
}

// Stream one native ProtoDAG tree without building a second graph. Scalar
// tags fit in one byte. Each mutation carries one packed nucleotide.
struct writer {
  ogi::io::byte_sink sink;
  const graph& source;
  topology_bound_meter& work;
  error& err;
  char bytes[4096];
  size_t used{};

  bool drain() noexcept {
    if (!sink.write({bytes, used})) return fail(err, errc::io, 0, "cannot write sampled native tree");
    used = 0;
    return true;
  }
  bool byte(uint8_t b) noexcept {
    if (used == sizeof(bytes) && !drain()) return false;
    bytes[used++] = char(b);
    return true;
  }
  bool field(uint8_t tag, uint64_t value) noexcept {
    return byte(tag) && ogi::io::protobuf::write_varint(value, [&](uint8_t b) noexcept { return byte(b); });
  }
  bool text(uint8_t tag, text_ref value) noexcept {
    if (value.offset > source.strings.size() || value.size > source.strings.size() - value.offset)
      return fail(err, errc::invalid_graph, value.offset, "invalid sample text extent");
    if (!field(tag, value.size)) return false;
    for (size_t i = 0; i < value.size; ++i)
      if (!work.take() || !byte(source.strings[value.offset + i])) return false;
    return true;
  }
  bool edge(size_t id, size_t parent, unsigned side, size_t child, const traceback& trace) noexcept {
    using ogi::io::protobuf::varint_size;
    uint64_t size = 5 + varint_size(id) + varint_size(parent) + varint_size(child);
    for (size_t k = trace.head[child]; k; k = trace.mutations[k - 1].next) {
      if (!work.take()) return false;
      // Position fits int32, so the nested message length takes one byte.
      if (!checked_add(size, 8 + varint_size(trace.mutations[k - 1].position), size))
        return fail(err, errc::overflow, id, "sampled edge encoding overflows");
    }
    if (!work.take(size) || !field(10, size) || !field(8, id) || !field(16, parent) || !field(24, side) ||
        !field(32, child))
      return false;
    for (size_t k = trace.head[child]; k; k = trace.mutations[k - 1].next) {
      if (!work.take()) return false;
      const auto& m = trace.mutations[k - 1];
      if (!field(42, 6 + varint_size(m.position)) || !field(8, m.position) || !field(16, m.from) ||
          !field(26, 1) || !byte(uint8_t(m.to)))
        return false;
    }
    return true;
  }
  bool emit(const sampled_tree& t, const buffer<uint64_t>& tips, const traceback& trace) noexcept {
    using ogi::io::protobuf::varint_size;
    const size_t ua = t.children.size();
    size_t id = 0;
    if (!edge(id++, ua, 0, ua - 1, trace)) return false;
    for (size_t k = ua; k > tips.size(); --k) {
      const auto [a, b] = t.children[k - 1];
      if (!edge(id++, k - 1, 0, a, trace) || !edge(id++, k - 1, 1, b, trace)) return false;
    }
    for (size_t v = 0; v <= ua; ++v) {
      if (!work.take()) return false;
      uint64_t size = 1 + varint_size(v);
      text_ref name{};
      if (v < tips.size()) {
        if (tips[v] >= source.nodes.size())
          return fail(err, errc::invalid_graph, v, "invalid sampled leaf index");
        const auto& tip = source.nodes[tips[v]];
        if (tip.kind != node_kind::leaf || tip.sample_count > 1 ||
            (!tip.sample_count && !tip.compat_sample_present) ||
            (tip.sample_count && tip.samples_begin >= source.samples.size()))
          return fail(err, errc::invalid_graph, v, "invalid sampled leaf");
        name = tip.sample_count ? source.samples[tip.samples_begin] : tip.compat_sample;
        if (!name.size || !checked_add(size + 1 + varint_size(name.size), name.size, size))
          return fail(err, errc::invalid_graph, v, "invalid sampled leaf name");
      }
      if (!field(18, size) || !field(8, v) || (name.size && !text(18, name))) return false;
    }
    return text(26, source.reference_id) && text(34, source.reference_sequence) && drain() &&
           (sink.flush() || fail(err, errc::io, 0, "cannot flush sampled native tree"));
  }
};

}  // namespace

bool sample_union(topology_bound_input input, const symbolic_result& groups, const uint64_t* upper_by_source,
                  family_math& math, memory_budget& memory, topology_bound_meter& work, sampled_tree& out,
                  error& err) noexcept {
  if (groups.tips != input.leaves || groups.tips < 2 || groups.tips > SIZE_MAX / 2 ||
      groups.words != (groups.tips + 63) / 64 || groups.regions.size() > SIZE_MAX / groups.words ||
      groups.masks.size() != groups.regions.size() * groups.words || !groups.families ||
      groups.families > 8 || !upper_by_source || !groups.sum.count)
    return fail(err, errc::invalid_graph, 0, "sampling requires a nonempty symbolic family");
  sampled_tree t{memory};
  {
    sampler s{groups, math, memory, work, err};
    if (!s.draw(t)) return false;
  }
  if (!fitch(input, t, memory, work, t.score, nullptr, err) || !work.take(0)) return false;
  if (t.score > upper_by_source[t.source])
    return fail(err, errc::invalid_graph, t.source, "sampled tree exceeds its source witness score");
  out = static_cast<sampled_tree&&>(t);
  return true;
}

bool write_sample(ogi::io::byte_sink sink, const graph& source, const buffer<uint64_t>& tips,
                  topology_bound_input input, const sampled_tree& t, memory_budget& memory,
                  topology_bound_meter& work, error& err) noexcept {
  if (!sink || !source.finalized || input.leaves != tips.size() || !input.sites ||
      input.sites != source.reference_sequence.size || input.sites > INT32_MAX ||
      t.children.size() > INT64_MAX)
    return fail(err, errc::invalid_graph, 0, "invalid native sample output basis");
  traceback trace{memory};
  uint64_t score{};
  if (!fitch(input, t, memory, work, score, &trace, err)) return false;
  if (score != t.score || score != trace.mutations.size())
    return fail(err, errc::invalid_graph, score, "sampled mutation traceback disagrees with score");
  writer stream{sink, source, work, err, {}};
  return stream.emit(t, tips, trace) && work.take(0);
}

}  // namespace matsen::family
