#include "topology_family_proof.hpp"
#include "topology_family_suffix_internal.hpp"

namespace matsen::family {
namespace {

// An empty accumulator is different from gate zero (the literal one). In
// particular the first slot does not create an extra multiplication gate.
constexpr size_t empty_gate = SIZE_MAX;

struct builder {
  const family_graph& graph;
  memory_budget& memory;
  topology_bound_meter& work;
  family_circuit& out;
  error& err;
  bool support;
  const proof_detail::writer* trace{};

  template <class T>
  bool push(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  bool accumulate(size_t& gate, size_t operand, bool product) noexcept {
    if (gate == empty_gate) {
      gate = operand;
      return true;
    }
    return work.take() && (out.gates.size() < out.gates.capacity() || work.take(out.gates.size())) &&
           out.append(gate, operand, product, gate, err);
  }

  bool mark(const family_node& node, size_t gate) noexcept {
    return !support || !node.count || node.clade == graph.nodes[graph.nodes.size() - 1].clade ||
           push(out.marks, {gate, node.clade});
  }

  bool routes() noexcept {
    buffer<size_t> inside{memory, true};
    if (!work.take(graph.nodes.size()) || !inside.resize(graph.nodes.size(), err)) return false;
    for (size_t v = 0; v < graph.nodes.size(); ++v) {
      const auto& node = graph.nodes[v];
      size_t parent = node.count ? empty_gate : 0;
      for (size_t i = 0; i < node.count; ++i) {
        const auto& slot = graph.slots[node.begin + i];
        if (!work.take() || !work.take(slot.count)) return false;
        size_t sum = empty_gate;
        for (size_t j = 0; j < slot.count; ++j)
          if (!accumulate(sum, inside[graph.children[slot.begin + j]], false)) return false;
        if (!accumulate(parent, sum, true)) return false;
      }
      if (!mark(node, parent)) return false;
      inside[v] = parent;
    }
    out.root = inside[inside.size() - 1];
    return true;
  }
};

uint64_t mix(uint64_t hash, uint64_t word) noexcept {
  hash ^= word + 0x9e3779b97f4a7c15ULL;
  hash = (hash ^ (hash >> 30)) * 0xbf58476d1ce4e5b9ULL;
  hash = (hash ^ (hash >> 27)) * 0x94d049bb133111ebULL;
  return hash ^ (hash >> 31);
}

// Each mask names a set of possible physical parents of this partition.
// The hash accelerates lookup only. All words participate in equality.
struct buckets {
  buffer<uint64_t> masks;
  buffer<size_t> gates, table;

  explicit buckets(memory_budget& m) noexcept : masks{m, true}, gates{m, true}, table{m, true} {}
  void clear() noexcept {
    masks.clear();
    gates.clear();
    table.clear();
  }

  size_t hash(const uint64_t* key, size_t width) const noexcept {
    uint64_t h{};
    for (size_t w = 0; w < width; ++w) h = mix(h, key[w]);
    return size_t(h) & (table.size() - 1);
  }

  bool grow(builder& b, size_t width) noexcept {
    const size_t count = table.empty() ? 8 : 2 * table.size();
    table.clear();
    if (!b.work.take(count) || !table.resize(count, b.err)) return false;
    for (size_t i = 0; i < gates.size(); ++i) {
      if (!b.work.take(width)) return false;
      size_t at = hash(masks.data() + i * width, width);
      while (table[at]) {
        if (!b.work.take()) return false;
        at = (at + 1) & (count - 1);
      }
      table[at] = i + 1;
    }
    return true;
  }

  bool merge(builder& b, const uint64_t* key, size_t width, size_t gate) noexcept {
    if (gates.size() >= table.size() / 2 && !grow(b, width)) return false;
    if (!b.work.take(width)) return false;
    size_t at = hash(key, width);
    while (table[at]) {
      if (!b.work.take(width)) return false;
      const size_t row = table[at] - 1;
      size_t w = 0;
      while (w < width && masks[row * width + w] == key[w]) ++w;
      if (w == width) return b.accumulate(gates[row], gate, false);
      at = (at + 1) & (table.size() - 1);
    }
    for (size_t w = 0; w < width; ++w)
      if (!b.push(masks, key[w])) return false;
    if (!b.push(gates, gate)) return false;
    table[at] = gates.size();
    return true;
  }
};

struct partition {
  size_t head, next;
};
struct state {
  size_t gate, projection;
};
struct membership {
  size_t state_id, next;
};

struct determinize : builder {
  suffix_detail::reducer* suffix{};
  // first[v] is the one-based head of the completed states realized at v.
  // In suffix mode these are representatives for the union accepted by
  // each incoming slot, so an individual owner can have no entry.
  buffer<size_t> first{memory, true};
  buffer<membership> links{memory, true};
  buffer<state> states{memory, true};

  buffer<size_t> members{memory, true}, active{memory, true};
  buffer<uint64_t> owners{memory, true}, key{memory, true};
  buckets choices{memory}, left{memory}, right{memory};

  bool emit(char tag, const buckets& rows) const noexcept {
    const size_t width = key.size();
    for (size_t i = 0; i < rows.gates.size(); ++i)
      if (!trace->event(tag, i, rows.gates[i]) || !trace->list(rows.masks.data() + i * width, width))
        return false;
    return true;
  }

  // A state may be reached via several targets in one slot. Union all
  // its parent incidences before counting this child topology class once.
  bool project(size_t part, bool planning = false) noexcept {
    const size_t width = key.size();
    active.clear();
    owners.clear();
    choices.clear();
    for (size_t i = 0; i < members.size(); ++i) {
      const auto& slot = graph.slots[graph.nodes[members[i]].begin + part];
      if (!work.take() || !work.take(slot.count)) return false;
      if (trace && (!trace->event('I', members[i], slot.count) ||
                    !trace->list(graph.children.data() + slot.begin, slot.count)))
        return false;
      for (size_t j = 0; j < slot.count; ++j) {
        const size_t child = graph.children[slot.begin + j];
        if (!suffix && !first[child])
          return fail(err, errc::invalid_graph, child, "missing child topology state");
        for (size_t link = first[child]; link; link = links[link - 1].next) {
          if (!work.take()) return false;
          const size_t id = links[link - 1].state_id;
          auto& row = states[id].projection;
          if (!row) {
            if (!push(active, id)) return false;
            row = active.size();
            for (size_t w = 0; w < width; ++w)
              if (!push(owners, uint64_t{})) return false;
          }
          auto& word = owners[(row - 1) * width + i / 64];
          const uint64_t bit = uint64_t{1} << (i % 64);
          if (suffix && !planning && !(word & bit)) ++suffix->stats.column_entries;
          word |= bit;
        }
      }
    }
    for (const size_t id : active) {
      auto& child = states[id];
      const auto* mask = owners.data() + (child.projection - 1) * width;
      if (trace && (!trace->event('O', id, child.gate) || !trace->list(mask, width))) return false;
      if (planning) {
        if (!suffix->refine(mask)) return false;
      } else if (!choices.merge(*this, mask, width, child.gate)) return false;
      child.projection = 0;
    }
    return !trace || emit('C', choices);
  }

  // Only a common parent can realize the whole prefix. Equal intersections
  // have exactly the same continuations, so sum them before the next slot.
  bool extend(const buckets& prefix, buckets& next, size_t part) noexcept {
    next.clear();
    const size_t width = key.size();
    for (size_t i = 0; i < prefix.gates.size(); ++i) {
      for (size_t j = 0; j < choices.gates.size(); ++j) {
        if (!work.take(width)) return false;
        ++out.products;
        uint64_t any{};
        for (size_t w = 0; w < width; ++w) {
          key[w] = prefix.masks[i * width + w] & choices.masks[j * width + w];
          any |= key[w];
        }
        if (trace && (!trace->event('T', i, j) || !trace->list(key.data(), width))) return false;
        if (!any) continue;
        if (suffix && !suffix->reduce(part, key.data())) return false;
        size_t gate = prefix.gates[i];
        if (!accumulate(gate, choices.gates[j], true) || !next.merge(*this, key.data(), width, gate))
          return false;
      }
    }
    if (out.max_prefix < next.gates.size()) out.max_prefix = next.gates.size();
    if (trace && !emit('B', next)) return false;
    return !next.gates.empty() || fail(err, errc::invalid_graph, 0, "empty topology prefix");
  }

  bool complete(bool ua) noexcept {
    const auto& node = graph.nodes[members[0]];
    if (trace && (!trace->event('P', node.clade, node.count, members.size()) ||
                  !trace->list(members.data(), members.size())))
      return false;
    if (out.max_partition_nodes < members.size()) out.max_partition_nodes = members.size();
    const size_t width = (members.size() - 1) / 64 + 1;
    if (!work.take(width) || !key.resize(width, err)) return false;
    if (suffix) {
      const auto start = work.used;
      if (!suffix->prepare(members, node.count)) return false;
      if (suffix->count) {
        auto& cover = suffix->cover;
        if (suffix->stats.cover.enabled &&
            !cover.start(members, suffix->begin, suffix->addresses, node.count)) return false;
        for (size_t k = node.count; k--;) {
          if (!suffix->save(k) || (k && !project(k, true))) return false;
          if (k && cover.active && !cover.prepend(k, owners)) return false;
        }
      }
      suffix->stats.planning_work += work.used - start;
    }
    for (auto& word : key) word = UINT64_MAX;
    if (members.size() % 64) key[width - 1] = (uint64_t{1} << (members.size() % 64)) - 1;
    left.clear();
    if (!left.merge(*this, key.data(), width, node.count ? empty_gate : 0)) return false;
    buckets* current = &left;
    for (size_t part = 0; part < node.count; ++part) {
      auto* next = current == &left ? &right : &left;
      if (trace && !trace->event('S', part, graph.slots[node.begin + part].clade)) return false;
      if (!project(part) || !extend(*current, *next, part)) return false;
      current = next;
    }
    if (ua) {
      if (current->gates.size() != 1) return fail(err, errc::invalid_graph, 0, "ambiguous UA state");
      out.root = current->gates[0];
      return true;
    }
    for (size_t i = 0; i < current->gates.size(); ++i) {
      const size_t gate = current->gates[i];
      if (trace &&
          (!trace->event('D', states.size(), gate) || !trace->list(current->masks.data() + i * width, width)))
        return false;
      if (!mark(node, gate) || !push(states, {gate, 0}) || !work.take(width)) return false;
      for (size_t w = 0; w < width; ++w) {
        uint64_t bits = current->masks[i * width + w];
        while (bits) {
          auto& head = first[members[w * 64 + size_t(__builtin_ctzll(bits))]];
          if (!push(links, {states.size() - 1, head})) return false;
          head = links.size();
          bits &= bits - 1;
        }
      }
    }
    out.states = states.size();
    return true;
  }

  // Physical order alone is insufficient: a child's other representatives
  // can follow its parent. Bucket partitions by clade size, strictly smaller
  // for every child except the unary UA, which is processed separately.
  bool run() noexcept {
    const size_t n = graph.nodes.size();
    buffer<size_t> sizes{memory, true}, levels{memory, true}, same{memory, true};
    buffer<partition> groups{memory, true};
    if (!work.take(graph.clades) || !sizes.resize(graph.clades, err) || !work.take(n) ||
        !levels.resize(n, err) || !work.take(n) || !same.resize(n, err) || !work.take(2 * n) ||
        !groups.resize(2 * n, err) || !work.take(n) || !first.resize(n, err))
      return false;
    for (size_t v = 0; v + 1 < n; ++v) {
      const auto& node = graph.nodes[v];
      if (!work.take() || !work.take(node.count)) return false;
      size_t size = node.count ? 0 : 1;
      uint64_t hash = mix(node.clade, node.count);
      for (size_t j = 0; j < node.count; ++j) {
        const size_t clade = graph.slots[node.begin + j].clade;
        hash = mix(hash, clade);
        if (!sizes[clade] || sizes[clade] >= n - size)
          return fail(err, errc::invalid_graph, v, "invalid topology clade size");
        size += sizes[clade];
      }
      sizes[node.clade] = size;
      size_t at = size_t(hash % groups.size());
      while (groups[at].head) {
        if (!work.take()) return false;
        const auto& other = graph.nodes[groups[at].head - 1];
        if (other.clade == node.clade && other.count == node.count) {
          if (!work.take(node.count)) return false;
          size_t i = 0;
          while (i < node.count && graph.slots[node.begin + i].clade == graph.slots[other.begin + i].clade)
            ++i;
          if (i == node.count) break;
        }
        if (++at == groups.size()) at = 0;
      }
      if (!groups[at].head) {
        groups[at].next = levels[size];
        levels[size] = at + 1;
      }
      same[v] = groups[at].head;
      groups[at].head = v + 1;
    }
    for (auto group : levels) {
      while (group) {
        members.clear();
        const auto& entry = groups[group - 1];
        for (size_t v = entry.head; v; v = same[v - 1])
          if (!push(members, v - 1)) return false;
        if (!complete(false)) return false;
        group = entry.next;
      }
    }
    members.clear();
    return push(members, n - 1) && complete(true);
  }
};

}  // namespace

bool compile_counts(const family_graph& graph, bool distinct, bool support, memory_budget& memory,
                    topology_bound_meter& work, family_circuit& out, error& err) noexcept {
  if (graph.nodes.size() < 2 || graph.nodes[graph.nodes.size() - 1].count != 1)
    return fail(err, errc::invalid_graph, 0, "expected unary topology UA");
  family_circuit result{memory};
  builder b{graph, memory, work, result, err, support};
  if (!(distinct ? determinize{b}.run() : b.routes()) || !work.take(0)) return false;
  out = static_cast<family_circuit&&>(result);
  return true;
}

bool compile_suffix_counts(const family_graph& graph, bool support, memory_budget& memory,
                           topology_bound_meter& work, family_circuit& out, suffix_stats& stats,
                           error& err, bool cover) noexcept {
  if (graph.nodes.size() < 2 || graph.nodes[graph.nodes.size() - 1].count != 1)
    return fail(err, errc::invalid_graph, 0, "expected unary topology UA");
  family_circuit result{memory};
  builder b{graph, memory, work, result, err, support};
  suffix_detail::reducer reducer{memory, work, err};
  reducer.stats.cover.enabled = cover;
  if (!reducer.index(graph) || !determinize{b, &reducer}.run() || !work.take(0)) return false;
  stats = reducer.stats;
  out = static_cast<family_circuit&&>(result);
  return true;
}

bool prove_counts(const family_graph& graph, bool support, memory_budget& memory, topology_bound_meter& work,
                  ogi::io::byte_sink sink, family_circuit& shapes, error& err) noexcept {
  if (graph.nodes.size() < 2 || graph.nodes[graph.nodes.size() - 1].count != 1)
    return fail(err, errc::invalid_graph, 0, "expected unary topology UA");
  family_circuit result{memory};
  const proof_detail::writer trace{work, sink};
  builder b{graph, memory, work, result, err, support, &trace};
  if (!trace.start() ||
      !trace.event('H', support, graph.nodes.size(), graph.slots.size(), graph.children.size(),
                   graph.clades) ||
      !determinize{b}.run() ||
      !trace.event('Z', result.root, result.states, result.products, result.gates.size(), result.max_prefix,
                   result.max_partition_nodes) ||
      !work.take(0))
    return false;
  shapes = static_cast<family_circuit&&>(result);
  return true;
}

}  // namespace matsen::family
