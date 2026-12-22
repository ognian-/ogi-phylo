#include "topology_family_contexts.hpp"
#include "topology_family_suffix.hpp"

namespace matsen::family {
namespace {

using word = uint64_t;
constexpr size_t empty = SIZE_MAX;

// The permanent arena holds completed clade rows. The temporary arena is
// cleared at every partition. Buckets link by 1-based indices so neither
// a buffer growth nor a different mask width invalidates existing rows.
struct row {
  size_t next, offset, label, gate, terms;
};
struct arena {
  buffer<word> masks;
  buffer<row> entries;
  explicit arena(memory_budget& m) noexcept : masks{m, true}, entries{m, true} {}
  void clear() noexcept { masks.clear(); entries.clear(); }
};
struct bucket {
  arena* pool{};
  size_t head{}, tail{}, count{};
  row& operator[](size_t i) const noexcept { return pool->entries[i - 1]; }
  const word* bits(size_t i) const noexcept { return pool->masks.data() + (*this)[i].offset; }
};
struct span {
  size_t partitions, size;
  bool demanded;
  bucket possible, tests, states;
  size_t words() const noexcept { return (size + 63) / 64; }
};
struct vertex {
  size_t bit, next, other_partition;
};
struct column {
  bucket choices, before;
  size_t entry_mark{}, word_mark{};
};
struct term {
  size_t child, next;
};
struct event {
  char tag;
  size_t a, b, c;
};
enum class phase { inside, outside, arithmetic };
struct compiler {
  const family_graph& graph;
  memory_budget& memory;
  topology_bound_meter& work;
  family_circuit& out;
  context_stats& stats;
  error& err;
  bool support;
  arena saved{memory}, local{memory};
  arena suffixes{memory}, live_column{memory}, front_a{memory}, front_b{memory};
  bool streaming() const noexcept { return stats.stream || stats.batch; }
  buffer<span> clades{memory, true};
  buffer<vertex> owner{memory, true};
  buffer<column> slots{memory, true};
  buffer<bucket> cached{memory, true};
  buffer<term> terms{memory, true};
  buffer<word> temp{memory, true}, scratch{memory, true}, inverse{memory, true};
  buffer<event> events{memory, true};

  template <class T>
  bool push(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  bool cap() noexcept {
    stats.fallback = true;
    return false;
  }

  // No fallback choice depends on clock, memory pressure or work remaining.
  // Never publish a partial quotient or reuse gates from a discarded attempt.
  bool event_row(char tag, size_t a, size_t b = 0, size_t c = 0) noexcept {
    if (events.size() == (1u << 21)) return cap();
    return push(events, {tag, a, b, c});
  }

  bool write(ogi::io::byte_sink sink) noexcept {
    for (const auto& e : events) {
      char line[68];
      char* p = line;
      *p++ = e.tag;
      auto field = [&](size_t v) noexcept {
        *p++ = '\t';
        char tmp[20];
        size_t n = 0;
        do {
          tmp[n++] = char('0' + v % 10);
          v /= 10;
        } while (v);
        do { *p++ = tmp[--n]; } while (n);
      };
      field(e.a);
      if (e.tag != 'L') field(e.b);
      if (e.tag == 'T') field(e.c);
      *p++ = '\n';
      const size_t n = size_t(p - line);
      if (!work.take(n) || !sink.write({line, n})) return false;
    }
    return true;
  }

  bool accumulate(size_t& gate, size_t operand, bool product = false) noexcept {
    if (gate == empty) {
      gate = operand;
      return true;
    }
    return work.take() && (out.gates.size() < out.gates.capacity() || work.take(out.gates.size())) &&
           out.append(gate, operand, product, gate, err);
  }

  // The key is always in the independent temp buffer. It remains valid
  // even when a new row grows the same arena as one of its inputs.
  bool add(bucket& b, size_t words, size_t gate = empty) noexcept {
    if (!b.pool) b.pool = &local;
    auto& p = *b.pool;
    if (b.count == 1024 || p.entries.size() == (1u << 20) ||
        words > (1u << 23) - p.masks.size()) return cap();
    if (!push(p.entries, {0, p.masks.size(), b.count, gate, 0})) return false;
    if (b.tail) b[b.tail].next = p.entries.size();
    else b.head = p.entries.size();
    b.tail = p.entries.size();
    ++b.count;
    for (size_t w = 0; w < words; ++w)
      if (!push(p.masks, temp[w])) return false;
    return true;
  }

  bool offer(bucket& b, size_t words, size_t& found, size_t gate = empty) noexcept {
    for (size_t i = b.head; i; i = b[i].next) {
      if (!work.take(words)) return false;
      const auto* key = b.bits(i);
      size_t w = 0;
      while (w < words && key[w] == temp[w]) ++w;
      if (w == words) {
        found = i;
        return gate == empty || accumulate(b[i].gate, gate);
      }
    }
    if (!add(b, words, gate)) return false;
    found = b.tail;
    return true;
  }

  // Every deleted Boolean row is a union of strictly smaller original
  // rows. Hit tests on the union are ORs of their answers. A containing
  // superset does not suffice. Arithmetic alternatives never pass here.
  bool reduce(bucket& b, size_t words) noexcept {
    if (!stats.generators || b.count < 2) return true;
    auto* link = &b.head;
    b.tail = 0;
    while (*link) {
      const auto i = *link;
      const auto* key = b.bits(i);
      if (!work.take(words)) return false;
      for (size_t w = 0; w < words; ++w) scratch[w] = key[w];
      for (size_t j = b.head; j; j = b[j].next) {
        if (j == i) continue;
        if (!work.take(words)) return false;
        const auto* sub = b.bits(j);
        size_t w = 0;
        while (w < words && !(sub[w] & ~key[w])) ++w;
        if (w == words) {
          if (!work.take(words)) return false;
          for (w = 0; w < words; ++w) scratch[w] &= ~sub[w];
        }
      }
      size_t w = 0;
      while (w < words && !scratch[w]) ++w;
      if (w < words) {
        b.tail = i;
        link = &b[i].next;
      } else {
        *link = b[i].next;
        --b.count;
        ++stats.removed;
      }
    }
    return true;
  }

  bool meet(const bucket& a, const bucket& b, size_t words, bucket& result) noexcept {
    for (size_t i = a.head; i; i = a[i].next) {
      for (size_t j = b.head; j; j = b[j].next) {
        if (!work.take(words)) return false;
        word any = 0;
        for (size_t w = 0; w < words; ++w) any |= temp[w] = a.bits(i)[w] & b.bits(j)[w];
        size_t found{};
        if (any && !offer(result, words, found)) return false;
      }
    }
    return reduce(result, words);
  }

  static bool contains(const word* set, size_t bit) noexcept {
    return (set[bit / 64] >> (bit % 64)) & 1;
  }
  void include(size_t bit) noexcept { temp[bit / 64] |= word{1} << (bit % 64); }

  // Intake orders clades by exact descendant masks. All child spans
  // precede the parent, with a separate final span for the unary UA.
  bool index() noexcept {
    if (!work.take(graph.clades + 1) || !clades.resize(graph.clades + 1, err) ||
        !work.take(graph.nodes.size()) || !owner.resize(graph.nodes.size(), err)) return false;
    size_t width = 0;
    for (size_t v = 0; v < graph.nodes.size(); ++v) {
      const auto& node = graph.nodes[v];
      auto& m = clades[v + 1 == graph.nodes.size() ? graph.clades : node.clade];
      if (!work.take()) return false;
      m.tests.pool = m.possible.pool = m.states.pool = &saved;
      owner[v].bit = m.size++;
      if (width < m.words()) width = m.words();
      if (width > 64) return cap();
      // Partition and member links use 1-based vertex IDs. Visit split
      // signatures lexicographically for a canonical first representative.
      auto* link = &m.partitions;
      while (*link) {
        const auto p = *link - 1;
        const auto& other = graph.nodes[p];
        const auto n = node.count < other.count ? node.count : other.count;
        if (!work.take(n + 1)) return false;
        size_t i = 0;
        while (i < n && graph.slots[node.begin + i].clade == graph.slots[other.begin + i].clade) ++i;
        if (i == n && node.count == other.count) {
          owner[v].next = *link;
          break;
        }
        if (i == n ? node.count < other.count :
            graph.slots[node.begin + i].clade < graph.slots[other.begin + i].clade) break;
        link = &owner[p].other_partition;
      }
      owner[v].other_partition = owner[v].next ? owner[*link - 1].other_partition : *link;
      *link = v + 1;
    }
    return work.take(2 * width) && temp.resize(width, err) && scratch.resize(width, err) &&
           work.take(graph.slots.size()) && cached.resize(graph.slots.size(), err);
  }

  // All owners in a partition have the same ordered child spans. The
  // bottom-up image of a child row is the set of owners allowing it.
  bool prepare(size_t p, size_t words, bucket& all, phase pass) noexcept {
    local.clear();
    slots.clear();
    terms.clear();
    const auto& node = graph.nodes[p - 1];
    if (!work.take(node.count + words) || !slots.resize(node.count, err)) return false;
    for (size_t w = 0; w < words; ++w) temp[w] = 0;
    size_t count = 0;
    for (size_t u = p; u; u = owner[u - 1].next) {
      if (!work.take()) return false;
      ++count;
      include(owner[u - 1].bit);
    }
    if (count > out.max_partition_nodes) out.max_partition_nodes = count;
    if (!add(all, words, node.count ? empty : 0)) return false;
    for (size_t k = 0; k < node.count; ++k) {
      auto& col = slots[k].choices;
      // The exterior and feasibility passes use the same projected
      // Boolean columns. Arithmetic must instead revisit every class.
      if (pass == phase::outside) {
        col = cached[node.begin + k];
        if (streaming() && count == 1) col = all;
        continue;
      }
      if (pass == phase::arithmetic && streaming()) continue;
      if (!project(p, node, k, words, col, pass)) return false;
      if (pass == phase::inside) cached[node.begin + k] = col;
    }
    return true;
  }

  template <class Node>
  bool project(size_t p, const Node& node, size_t k, size_t words, bucket& col, phase pass) noexcept {
    if (pass == phase::inside) col.pool = &saved;
    const auto& child = clades[graph.slots[node.begin + k].clade];
    const auto& rows = pass == phase::arithmetic ? child.states : child.possible;
    for (size_t i = rows.head; i; i = rows[i].next) {
      if (!work.take(words)) return false;
      for (size_t w = 0; w < words; ++w) temp[w] = 0;
      bool accepted = false;
      for (size_t u = p; u; u = owner[u - 1].next) {
        const auto& slot = graph.slots[graph.nodes[u - 1].begin + k];
        if (!work.take(slot.count)) return false;
        for (size_t j = 0; j < slot.count; ++j) {
          if (contains(rows.bits(i), owner[graph.children[slot.begin + j]].bit)) {
            accepted = true;
            include(owner[u - 1].bit);
            break;
          }
        }
      }
      if (!accepted) continue;
      size_t found{};
      if (!offer(col, words, found, rows[i].gate)) return false;
      if (pass == phase::arithmetic) {
        if (!push(terms, {rows[i].label, col[found].terms})) return false;
        col[found].terms = terms.size();
      }
    }
    return true;
  }

  // A single owner never needs a sibling feasibility table unless the
  // completed parent table is requested. Every slot is productive after
  // graph validation. Mark all consumers before dropping any table.
  bool demand() noexcept {
    for (size_t m = graph.clades + 1; m--;) {
      const auto& span = clades[m];
      if (!work.take()) return false;
      if (!span.demanded) ++stats.omitted;
      for (size_t p = span.partitions; p; p = owner[p - 1].other_partition) {
        const auto& node = graph.nodes[p - 1];
        if (!work.take(node.count + 1)) return false;
        if (span.demanded || owner[p - 1].next) {
          for (size_t k = 0; k < node.count; ++k)
            clades[graph.slots[node.begin + k].clade].demanded = true;
        } else stats.skipped_columns += node.count;
      }
    }
    return true;
  }

  bool inside() noexcept {
    for (size_t m = 0; m <= graph.clades; ++m) {
      auto& span = clades[m];
      const size_t words = span.words();
      for (size_t p = span.partitions; p; p = owner[p - 1].other_partition) {
        if (streaming() && !span.demanded && !owner[p - 1].next) continue;
        bucket rows{};
        if (!prepare(p, words, rows, phase::inside)) return false;
        if (streaming() && !span.demanded) continue;
        for (const auto& col : slots) {
          bucket next{};
          if (!meet(rows, col.choices, words, next)) return false;
          rows = next;
          if (stats.boolean_peak < rows.count) stats.boolean_peak = rows.count;
        }
        // Distinct partitions have disjoint physical owner sets.
        for (size_t i = rows.head; i; i = rows[i].next) {
          if (!work.take(words)) return false;
          for (size_t w = 0; w < words; ++w) temp[w] = rows.bits(i)[w];
          if (!add(span.possible, words)) return false;
        }
      }
      if (m < graph.clades) stats.raw += span.possible.count;
    }
    return true;
  }

  // The row for a hole combines an exterior test with all siblings
  // except that hole. Project its owner set to the permitted physical
  // children. Prefix/suffix products are shared across sibling holes.
  bool outside() noexcept {
    temp[0] = 1;
    if (!add(clades[graph.clades].tests, 1)) return false;
    for (size_t m = graph.clades + 1; m--;) {
      auto& span = clades[m];
      const auto words = span.words();
      if (!reduce(span.tests, words)) return false;
      stats.probes += span.tests.count;
      for (size_t p = span.partitions; p; p = owner[p - 1].other_partition) {
        const auto& node = graph.nodes[p - 1];
        if (!node.count) continue;
        bucket right{};
        if (!prepare(p, words, right, phase::outside)) return false;
        slots[0].before = span.tests;
        for (size_t k = 1; k < node.count; ++k)
          if (!meet(slots[k - 1].before, slots[k - 1].choices, words, slots[k].before)) return false;
        for (size_t k = node.count; k--;) {
          const auto& left = slots[k].before;
          auto& child = clades[graph.slots[node.begin + k].clade];
          // A wide parent with many sibling contexts can answer a hole
          // faster by testing transposed slot incidence in machine words.
          const auto extent = child.size * words;
          const bool transpose = extent < span.size && left.count * right.count >= 8;
          if (transpose) {
            inverse.clear();
            if (!work.take(extent) || !inverse.resize(extent, err)) return false;
            for (size_t u = p; u; u = owner[u - 1].next) {
              const auto bit = owner[u - 1].bit;
              const auto& slot = graph.slots[graph.nodes[u - 1].begin + k];
              if (!work.take(slot.count)) return false;
              for (size_t a = 0; a < slot.count; ++a) {
                const auto c = owner[graph.children[slot.begin + a]].bit;
                inverse[c * words + bit / 64] |= word{1} << (bit % 64);
              }
            }
          }
          for (size_t i = left.head; i; i = left[i].next) {
            for (size_t j = right.head; j; j = right[j].next) {
              if (!work.take(child.words())) return false;
              for (size_t w = 0; w < child.words(); ++w) temp[w] = 0;
              bool any = false;
              if (transpose) {
                if (!work.take(extent)) return false;
                for (size_t c = 0; c < child.size; ++c) {
                  word hit = 0;
                  for (size_t w = 0; w < words; ++w)
                    hit |= inverse[c * words + w] & left.bits(i)[w] & right.bits(j)[w];
                  if (hit) {
                    include(c);
                    any = true;
                  }
                }
              } else for (size_t u = p; u; u = owner[u - 1].next) {
                if (!work.take()) return false;
                const auto bit = owner[u - 1].bit;
                if (!contains(left.bits(i), bit) || !contains(right.bits(j), bit)) continue;
                const auto& slot = graph.slots[graph.nodes[u - 1].begin + k];
                if (!work.take(slot.count)) return false;
                any = true;
                for (size_t a = 0; a < slot.count; ++a) include(owner[graph.children[slot.begin + a]].bit);
              }
              size_t found{};
              if (any && !offer(child.tests, child.words(), found)) return false;
            }
          }
          if (k) {
            bucket next{};
            if (!meet(right, slots[k].choices, words, next)) return false;
            right = next;
          }
        }
      }
    }
    return true;
  }

  // Compare exact acceptance bits, including rejection. During column
  // grouping, repeat this test against every reachable left prefix.
  bool equivalent(const word* a, const word* b, const word* prefix, const bucket& probes,
                  size_t words, bool& same) noexcept {
    same = false;
    for (size_t t = probes.head; t; t = probes[t].next) {
      if (!work.take(words)) return false;
      word x = 0, y = 0;
      for (size_t w = 0; w < words; ++w) {
        const word test = probes.bits(t)[w] & (prefix ? prefix[w] : ~word{0});
        x |= test & a[w];
        y |= test & b[w];
      }
      if ((!x) != (!y)) return true;
    }
    same = true;
    return true;
  }

  bool combine(bucket& b, size_t words, size_t gate, const bucket& probes, size_t& label) noexcept {
    for (size_t j = b.head; j; j = b[j].next) {
      bool same{};
      if (!equivalent(temp.data(), b.bits(j), nullptr, probes, words, same)) return false;
      if (same) {
        label = b[j].label;
        return accumulate(b[j].gate, gate);
      }
    }
    // Every nonempty physical prefix must have a continuation to the UA.
    // Avoid creating a spurious state if the exterior planner loses one.
    bool live = false;
    for (size_t t = probes.head; t && !live; t = probes[t].next) {
      if (!work.take(words)) return false;
      for (size_t w = 0; w < words; ++w) live |= bool(probes.bits(t)[w] & temp[w]);
    }
    if (!live) return fail(err, errc::invalid_graph, 0, "missing whole-tree context");
    label = b.count;
    return add(b, words, gate);
  }

  // Group only equal complete transition columns. Link every original
  // child class into the trace, even when its arithmetic sum is shared.
  bool group(bucket& col, const bucket& rows, const bucket& check, size_t words) noexcept {
    if (!stats.generators || col.count < 2) return true;
    auto* link = &col.head;
    while (*link) {
      const auto i = *link;
      size_t j = col[i].next;
      for (; j; j = col[j].next) {
        bool same = true;
        for (size_t r = rows.head; same && r; r = rows[r].next)
          if (!equivalent(col.bits(i), col.bits(j), rows.bits(r), check, words, same)) return false;
        if (same) break;
      }
      if (!j) {
        link = &col[i].next;
        continue;
      }
      if (!accumulate(col[j].gate, col[i].gate)) return false;
      size_t tail = col[i].terms;
      while (terms[tail - 1].next) {
        if (!work.take()) return false;
        tail = terms[tail - 1].next;
      }
      terms[tail - 1].next = col[j].terms;
      col[j].terms = col[i].terms;
      *link = col[i].next;
      --col.count;
      ++stats.grouped;
    }
    return true;
  }

  static word live(const arena& a) noexcept {
    return sizeof(row) * a.entries.size() + sizeof(word) * a.masks.size();
  }

  // Materialize the suffix predicates only. A single owner has no
  // rejecting continuations from a nonempty prefix. On a wider split
  // reuse the Boolean pass, whose union basis suffices for all hit tests.
  bool suffix_tests(size_t p, size_t begin, size_t count, size_t words, bucket probes) noexcept {
    suffixes.clear();
    front_a.clear();
    front_b.clear();
    if (!work.take(count)) return false;
    for (size_t k = count; k--;) {
      slots[k].before = probes;
      if (k && owner[p - 1].next) {
        auto& pending = slots[k-1];
        pending.entry_mark = suffixes.entries.size();
        pending.word_mark = suffixes.masks.size();
        bucket next{&suffixes};
        if (!meet(probes, cached[begin+k], words, next)) return false;
        probes = next;
      }
    }
    if (stats.suffix_peak < live(suffixes)) stats.suffix_peak = live(suffixes);
    const auto reserved = sizeof(row) * suffixes.entries.capacity() +
                          sizeof(word) * suffixes.masks.capacity();
    if (stats.suffix_allocated_peak < reserved) stats.suffix_allocated_peak = reserved;
    return true;
  }

  bool retire(size_t k, size_t count) noexcept {
    const auto bytes = live(suffixes);
    stats.suffix_before_eviction += bytes;
    const auto frontier = bytes + live(local) + live(front_a) + live(front_b) +
                          live(live_column) + terms.size()*sizeof(term);
    if (stats.frontier_peak < frontier) stats.frontier_peak = frontier;
    if (!bytes || k + 1 == count || (stats.batch && (k+1)%8 && k+2 < count)) return true;
    if (!suffixes.entries.resize(slots[k].entry_mark, err) ||
        !suffixes.masks.resize(slots[k].word_mark, err)) return false;
    stats.suffix_retired += bytes - live(suffixes);
    ++stats.batches;
    return true;
  }

  bool arithmetic() noexcept {
    for (size_t m = 0; m <= graph.clades; ++m) {
      auto& span = clades[m];
      const auto words = span.words();
      for (size_t p = span.partitions; p; p = owner[p - 1].other_partition) {
        const auto& node = graph.nodes[p - 1];
        bucket rows{};
        if (!event_row('P', m, node.count) || !prepare(p, words, rows, phase::arithmetic)) return false;
        // A post-slot test is the exterior demand intersected with a
        // feasible suffix. Each column uses actual class representatives.
        bucket probes = span.tests;
        if (streaming()) {
          if (!suffix_tests(p, node.begin, node.count, words, probes)) return false;
        } else for (size_t k = node.count; k--;) {
          slots[k].before = probes;
          if (k) {
            bucket next{};
            if (!meet(probes, slots[k].choices, words, next)) return false;
            probes = next;
          }
        }
        for (size_t k = 0; k < node.count; ++k) {
          auto& col = slots[k].choices;
          const auto& check = slots[k].before;
          if (streaming()) {
            live_column.clear();
            terms.clear();
            col.pool = &live_column;
            if (!project(p, node, k, words, col, phase::arithmetic)) return false;
          }
          if (!event_row('L', graph.slots[node.begin + k].clade) ||
              !group(col, rows, check, words)) return false;
          bucket next{};
          if (streaming()) {
            next.pool = k % 2 ? &front_b : &front_a;
            next.pool->clear();
          }
          for (size_t i = rows.head; i; i = rows[i].next) {
            for (size_t j = col.head; j; j = col[j].next) {
              if (!work.take(words)) return false;
              ++out.products;
              word any = 0;
              for (size_t w = 0; w < words; ++w) any |= temp[w] = rows.bits(i)[w] & col.bits(j)[w];
              if (!any) continue;
              size_t gate = rows[i].gate, label{};
              if (!accumulate(gate, col[j].gate, true) ||
                  !combine(next, words, gate, check, label)) return false;
              for (size_t t = col[j].terms; t; t = terms[t - 1].next) {
                if (!event_row('T', rows[i].label, terms[t - 1].child, label)) return false;
                ++stats.transitions;
              }
            }
          }
          if (streaming() && !retire(k, node.count)) return false;
          rows = next;
          if (out.max_prefix < rows.count) out.max_prefix = rows.count;
        }
        for (size_t i = rows.head; i; i = rows[i].next) {
          if (!work.take(words)) return false;
          for (size_t w = 0; w < words; ++w) temp[w] = rows.bits(i)[w];
          size_t label{};
          if (!combine(span.states, words, rows[i].gate, span.tests, label) ||
              !event_row('M', rows[i].label, label)) return false;
        }
      }
      if (m == graph.clades) {
        if (span.states.count != 1)
          return fail(err, errc::invalid_graph, m, "expected one final context class");
        out.root = span.states[span.states.head].gate;
      } else {
        out.states += span.states.count;
        // Complete the union across all partitions before marking a
        // clade. Gate zero is the literal leaf, not a clade occurrence.
        if (support && m + 1 < graph.clades && graph.nodes[span.partitions - 1].count)
          for (size_t i = span.states.head; i; i = span.states[i].next)
            if (!push(out.marks, {span.states[i].gate, m})) return false;
      }
    }
    return true;
  }

  bool build() noexcept {
    auto before = work.used;
    bool ok = index() && (!streaming() || demand()) && inside();
    stats.inside_work = work.used - before;
    if (!ok) return false;
    before = work.used;
    ok = outside();
    stats.outside_work = work.used - before;
    if (!ok) return false;
    before = work.used;
    ok = arithmetic();
    stats.arithmetic_work = work.used - before;
    return ok;
  }
};

}  // namespace

bool compile_context_counts(const family_graph& graph, bool support, bool generators,
                            memory_budget& memory, topology_bound_meter& work, family_circuit& out,
                            context_stats& stats, ogi::io::byte_sink trace, error& err,
                            bool stream, bool batch) noexcept {
  stats.generators = generators;
  stats.stream = stream;
  stats.batch = batch;
  {
    compiler plan{graph, memory, work, out, stats, err, support};
    if (plan.build()) return plan.write(trace);
    if (!stats.fallback) return false;
  }
  out = family_circuit{memory};
  suffix_stats alternative{};
  return compile_suffix_counts(graph, support, memory, work, out, alternative, err, true) &&
         work.take(4) && trace.write("B15\n");
}

}  // namespace matsen::family
