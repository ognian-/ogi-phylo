// Recombine complete founders by named clade. This is the optimum
// language of the resulting finite split grammar, without any assertion
// that it contains an unrestricted optimum or is displayed by a given DAG.
#include "topology_family_commands.hpp"
#include "topology_certify_intake.hpp"
#include "topology_family_factor_exchange.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/fnv1a.hpp>

namespace matsen::larch3::family_commands {
namespace {

constexpr size_t none = SIZE_MAX;
struct span {
  size_t tips{}, rank{none}, split{none}, inside{none}, outside{none};
  size_t states{}, accepted_rows{}, accepted_columns{}, accepted_pairs{};
  size_t structural{none}, owner{none};
  unsigned founders{};
  natural factor{};
};
struct split {
  size_t parent, left, right, next;
  unsigned founders;
};
struct profile {
  natural count;
  uint64_t cost;
  size_t next, contexts{none}, representative{none}, state{none};
  unsigned founders{};
  bool live{};
};
struct context {
  size_t parent, next;
};
struct transition {
  size_t split_id, parent, left, right;
};
struct state {
  size_t span_id, profiles{};
  natural count{};
};
struct rule {
  size_t parent, left, right;
};

struct exchange_chart {
  run& job;
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math math{memory, work, job.opts.max_limbs, 0, err};
  const unsigned founders{unsigned(job.opts.unions + 1)}, all{(1u << founders) - 1};
  hash_text pins[8]{}, obs{}, reference{};
  uint64_t scores[8]{};
  buffer<uint64_t> tips{memory, true}, masks{memory, true}, order{memory, true};
  buffer<span> spans{memory, true};
  buffer<split> splits{memory, true};
  buffer<profile> rows{memory, true};
  buffer<uint8_t> vectors{memory, true}, tmp{memory, true};
  buffer<context> contexts{memory, true};
  buffer<transition> transitions{memory, true};
  buffer<state> states{memory, true};
  buffer<rule> rules{memory, true};
  buffer<char> digits{memory, true};
  size_t words{}, width{}, root{}, ua{}, inside_rows{}, live_rows{}, external_pairs{};
  size_t universal{}, cuts{}, factors{};
  uint64_t optimum{UINT64_MAX};
  natural one{}, total{}, best{}, largest{};
  compact_metrics compact{};

  bool invalid(const char* message) noexcept { return fail(err, errc::invalid_graph, 0, message); }
  bool equal(natural x, natural y, const char* message) noexcept {
    int diff{};
    return math.compare(x, y, diff) && (!diff || invalid(message));
  }

  template <class T>
  bool push(buffer<T>& dst, T value) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(value, err);
  }

  const uint64_t* mask(size_t i) const noexcept { return masks.data() + i * words; }

  // Every founder supplies exactly one binary split per nontrivial clade.
  // Keep the child containing the lowest named rank first, including across words.
  bool absorb(const graph& g, const buffer<uint64_t>& leaves, unsigned bit,
              buffer<size_t>& index) noexcept {
    buffer<size_t> by_node{memory, true};
    buffer<uint64_t> candidate{memory, true};
    if (!work.take(g.nodes.size()) || !by_node.resize(g.nodes.size(), err) ||
        !work.take(words) || !candidate.resize(words, err)) return false;
    for (size_t i = 0; i < leaves.size(); ++i) by_node[leaves[i]] = i;
    for (size_t i = g.topological.size(); i-- > 1;) {
      const auto v = g.topological[i];
      const auto& node = g.nodes[v];
      if (!work.take(words)) return false;
      const bool leaf = !node.outgoing_count;
      size_t a{}, b{}, rank = none;
      if (leaf) {
        rank = by_node[v];
        for (size_t w = 0; w < words; ++w)
          candidate[w] = w == rank / 64 ? uint64_t{1} << (rank % 64) : 0;
      } else {
        if (node.outgoing_count != 2)
          return fail(err, errc::unsupported, v, "exchange requires binary founder trees");
        a = by_node[g.edges[g.outgoing[node.outgoing_begin]].child];
        b = by_node[g.edges[g.outgoing[node.outgoing_begin + 1]].child];
        bool first = true;
        for (size_t w = 0; w < words; ++w) {
          const uint64_t x = mask(a)[w], y = mask(b)[w], z = x | y;
          if (x & y) return invalid("overlapping founder children");
          if (first && z) {
            if ((z & -z) & y) { const auto tmp_id = a; a = b; b = tmp_id; }
            first = false;
          }
          candidate[w] = z;
        }
      }
      size_t id{};
      const auto same = [&](size_t row) noexcept {
        size_t w{};
        while (w < words && candidate[w] == mask(row)[w]) ++w;
        return w == words;
      };
      if (index.empty()) {
        for (; id < spans.size(); ++id) {
          if (!work.take(words)) return false;
          if (same(id)) break;
        }
      } else {
        // The hash is an address hint. Validate every collision by full
        // equality of the multiword named mask.
        if (!work.take(words)) return false;
        auto h = ogi::fnv1a_init();
        for (auto word : candidate) h = ogi::fnv1a_word_fold(h, word);
        h ^= h >> 32;
        h ^= h >> 16;
        size_t at = h & (index.size() - 1);
        while (index[at]) {
          if (!work.take(words)) return false;
          if (same(index[at] - 1)) break;
          at = (at + 1) & (index.size() - 1);
        }
        if (!index[at]) index[at] = spans.size() + 1;
        id = index[at] - 1;
      }
      if (id == spans.size()) {
        if (!push(spans, span{leaf ? 1 : spans[a].tips + spans[b].tips, rank}) ||
            !push(order, uint64_t(id))) return false;
        for (auto x : candidate) if (!push(masks, x)) return false;
      }
      by_node[v] = id;
      auto& c = spans[id];
      if (c.founders & bit) return invalid("duplicate founder clade");
      c.founders |= bit;
      if (leaf) continue;
      auto k = c.split;
      for (; k != none; k = splits[k].next) {
        if (!work.take()) return false;
        if (splits[k].left == a && splits[k].right == b) break;
      }
      if (k == none) {
        k = splits.size();
        if (!push(splits, split{id, a, b, c.split, 0})) return false;
        c.split = k;
      }
      splits[k].founders |= bit;
    }
    return true;
  }

  bool prepare() noexcept {
    if (!topology_intake::collect_leaves(job.source, true, tips, work, err) || !math.one(one)) return false;
    if (tips.size() < 2) return invalid("exchange requires at least two named tips");
    words = (tips.size() - 1) / 64 + 1;
    buffer<size_t> index{memory, true};
    if (job.opts.compact) {
      // Tips and root coincide. Each founder can contribute at most
      // n-2 other internal clades. Leave at least one free slot.
      uint64_t bound{};
      if (!checked_mul(tips.size() - 2, founders, bound) ||
          !checked_add(bound, tips.size() + 1, bound) || bound > SIZE_MAX / 4)
        return fail(err, errc::overflow, 0, "exchange clade index overflows");
      size_t capacity = 1;
      while (capacity < 2 * bound) capacity *= 2;
      if (!work.take(capacity) || !index.resize(capacity, err)) return false;
    }
    for (unsigned i = 0; i < founders; ++i) {
      graph extra{};
      buffer<uint64_t> names{memory, true};
      if (i && (!job.load(job.opts.others[i - 1], extra, pins[i]) ||
                !topology_intake::collect_leaves(extra, true, names, work, err) ||
                !topology_intake::same_observations(job.source, tips, extra, names, work, err)))
        return false;
      const auto& g = i ? extra : job.source;
      if (!topology_intake::check_routes(g, memory, work, nullptr, nullptr, err) ||
          !absorb(g, i ? names : tips, 1u << i, index)) return false;
    }
    const auto compare = [](void* data, uint64_t a, uint64_t b, int& diff) noexcept {
      auto& self = *static_cast<exchange_chart*>(data);
      if (!self.work.take(self.words)) return false;
      diff = 0;
      for (size_t w = self.words; w--;) {
        const auto x = self.mask(a)[w], y = self.mask(b)[w];
        if (x != y) { diff = x < y ? -1 : 1; break; }
      }
      return true;
    };
    const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(data)->take();
    };
    if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, this, {&work, swap}))
      return false;
    // In the compact mode the production order defines the rank of a
    // witness. Sort by the mask of the child containing the lowest tip.
    if (job.opts.compact) {
      for (auto& m : spans) {
        if (!work.take()) return false;
        auto item = m.split;
        m.split = none;
        while (item != none) {
          const auto next = splits[item].next;
          auto* at = &m.split;
          while (*at != none) {
            int diff{};
            if (!compare(this, splits[item].left, splits[*at].left, diff)) return false;
            if (diff < 0) break;
            at = &splits[*at].next;
          }
          splits[item].next = *at;
          *at = item;
          item = next;
        }
      }
    }
    root = order[order.size() - 1];
    if (spans[root].tips != tips.size() || spans[root].founders != all)
      return invalid("different founder roots");
    return observations();
  }

  bool observations() noexcept {
    buffer<topology_bound_column> columns{memory, true};
    buffer<topology_bound_deviation> entries{memory, true};
    uint64_t deviations{};
    topology_bound_report basis{};
    if (!topology_intake::census(job.source, tips, columns, deviations, memory, work, basis, err) ||
        !topology_intake::gather_columns(job.source, tips, columns, deviations, memory, entries, work, err))
      return false;
    format_hash(basis.observations_sha256, obs);
    format_hash(basis.reference_sha256, reference);
    if (!work.take(columns.size())) return false;
    for (const auto& col : columns) width += col.size != 0;
    // Keep every column that can ever incur a charge, in coordinate order.
    // One dummy invariant column in the constant case keeps all pointers valid.
    if (!width) width = 1;
    uint64_t extent{};
    if (!checked_mul(tips.size() + 1, width, extent)) return invalid("founder columns overflow");
    if (!work.take(extent) || !vectors.resize(extent, err) || !work.take(width) ||
        !tmp.resize(width, err) || !work.take(tips.size() + 1) ||
        !rows.resize(tips.size() + 1, err)) return false;
    ua = tips.size();
    size_t s{};
    for (const auto& col : columns) {
      if (!work.take()) return false;
      if (!col.size) continue;
      if (!work.take(tips.size() + 1) || !work.take(col.size)) return false;
      for (size_t j = 0; j <= ua; ++j) vectors[j * width + s] = col.reference_mask;
      for (size_t j = 0; j < col.size; ++j)
        vectors[col.deviations[j].leaf * width + s] = col.deviations[j].mask;
      ++s;
    }
    for (size_t i = 0; i <= ua; ++i) {
      if (!s) vectors[i] = 1;
      rows[i] = {one, 0, none};
      rows[i].founders = all;
    }
    for (auto& m : spans) {
      if (!work.take()) return false;
      if (m.rank != none) m.inside = m.rank;
    }
    spans[root].outside = ua;
    return true;
  }


  bool join(size_t x, size_t y, uint64_t& cost) noexcept {
    if (!work.take(width)) return false;
    size_t extra{};
    for (size_t s = 0; s < width; ++s) {
      const auto a = vectors[x * width + s], b = vectors[y * width + s];
      const uint8_t both = a & b;
      tmp[s] = both ? both : a | b;
      extra += !both;
    }
    return (checked_add(rows[x].cost, rows[y].cost, cost) && checked_add(cost, extra, cost)) ||
           fail(err, errc::overflow, 0, "exchange cost overflow");
  }

  // The key consists of all raw root sets followed by the internal
  // cost. Its ordered list gives stable state IDs independent of input order.
  bool offer(size_t& head, size_t x, size_t y, size_t& out) noexcept {
    uint64_t cost{};
    natural count{};
    if (!join(x, y, cost) || !math.mul(rows[x].count, rows[y].count, count)) return false;
    size_t prev = none;
    out = head;
    while (out != none) {
      if (!work.take(width)) return false;
      const auto* old = vectors.data() + out * width;
      size_t s{};
      while (s < width && tmp[s] == old[s]) ++s;
      if (s == width && cost == rows[out].cost) return math.add(rows[out].count, count, rows[out].count);
      if (s == width ? cost < rows[out].cost : tmp[s] < old[s]) break;
      prev = out;
      out = rows[out].next;
    }
    const size_t id = rows.size();
    if (!push(rows, profile{count, cost, out})) return false;
    for (auto v : tmp) if (!push(vectors, v)) return false;
    if (prev == none) head = id;
    else rows[prev].next = id;
    out = id;
    return true;
  }

  bool attach(size_t child, size_t parent) noexcept {
    const auto at = contexts.size();
    if (!push(contexts, context{parent, rows[child].contexts})) return false;
    rows[child].contexts = at;
    return true;
  }

  bool forward() noexcept {
    for (auto m : order) {
      if (!work.take()) return false;
      for (auto k = spans[m].split; k != none; k = splits[k].next) {
        const auto& r = splits[k];
        for (auto x = spans[r.left].inside; x != none; x = rows[x].next) {
          for (auto y = spans[r.right].inside; y != none; y = rows[y].next) {
            size_t p{};
            if (!offer(spans[m].inside, x, y, p) || !push(transitions, transition{k, p, x, y}) ||
                !attach(x, p) || !attach(y, p)) return false;
            rows[p].founders |= rows[x].founders & rows[y].founders & r.founders;
          }
        }
      }
    }
    unsigned seen{};
    for (auto x = spans[root].inside; x != none; x = rows[x].next) {
      uint64_t score{};
      if (!join(x, ua, score) || !math.add(total, rows[x].count, total)) return false;
      if (score < optimum) { optimum = score; best = {}; }
      if (score == optimum && !math.add(best, rows[x].count, best)) return false;
      if (seen & rows[x].founders) return invalid("ambiguous founder score");
      seen |= rows[x].founders;
      for (unsigned i = 0; i < founders; ++i)
        if (rows[x].founders & (1u << i)) scores[i] = score;
    }
    inside_rows = rows.size() - 1; // omit UA
    return (seen == all && best.count) || invalid("missing optimal parse or founder");
  }

  // At a child every raw profile has one context record for each
  // (incoming split, raw sibling profile), in the same order. Equal parent
  // labels at those records are necessary and sufficient by induction.
  bool local_partition() noexcept {
    for (size_t i = order.size(); i--;) {
      const auto m = order[i];
      auto& c = spans[m];
      for (auto x = c.inside; x != none; x = rows[x].next) {
        auto& current = rows[x];
        if (m == root) {
          uint64_t score{};
          if (!join(x, ua, score)) return false;
          current.live = score == optimum;
        } else {
          for (auto p = current.contexts; p != none; p = contexts[p].next) {
            if (!work.take()) return false;
            current.live |= rows[contexts[p].parent].live;
          }
        }
        if (!current.live) continue;
        ++live_rows;
        current.representative = x;
        for (auto y = c.inside; y != x; y = rows[y].next) {
          if (!work.take()) return false;
          if (rows[y].representative != y) continue;
          auto p = current.contexts, q = rows[y].contexts;
          while (p != none && q != none) {
            if (!work.take()) return false;
            if (rows[contexts[p].parent].representative != rows[contexts[q].parent].representative) break;
            p = contexts[p].next;
            q = contexts[q].next;
          }
          if ((p == none) != (q == none)) return invalid("misaligned sibling contexts");
          if (p == none) { current.representative = y; break; }
        }
      }
    }
    for (auto m : order) {
      for (auto x = spans[m].inside; x != none; x = rows[x].next) {
        if (!work.take()) return false;
        auto& row = rows[x];
        if (!row.live) continue;
        if (row.representative == x) {
          row.state = states.size();
          if (!push(states, state{m})) return false;
          ++spans[m].states;
        } else {
          row.state = rows[row.representative].state;
        }
        auto& value = states[row.state];
        ++value.profiles;
        if (!math.add(value.count, row.count, value.count)) return false;
      }
    }
    return spans[root].states == 1 || invalid("wrong exchange acceptance");
  }

  bool reverse() noexcept {
    for (size_t i = order.size(); i--;) {
      const auto& c = spans[order[i]];
      for (auto k = c.split; k != none; k = splits[k].next) {
        auto& a = spans[splits[k].left];
        auto& b = spans[splits[k].right];
        for (auto y = c.outside; y != none; y = rows[y].next) {
          size_t p{};
          for (auto x = a.inside; x != none; x = rows[x].next)
            if (!offer(b.outside, x, y, p)) return false;
          for (auto x = b.inside; x != none; x = rows[x].next)
            if (!offer(a.outside, x, y, p)) return false;
        }
      }
    }
    return true;
  }

  // Independently identify equal rows in the complete acceptance table.
  // A rectangle on the live rows and columns means arbitrary exchanges
  // preserve the optimum. Only universal clades can be product boundaries.
  bool check_partition(size_t m) noexcept {
    auto& c = spans[m];
    const bool universal_cut = c.founders == all && c.tips > 1;
    buffer<uint8_t> table{memory, true};
    size_t stride{};
    natural valid{}, inner{}, outer{};
    for (auto y = c.outside; y != none; y = rows[y].next) {
      if (!work.take() || !math.add(outer, rows[y].count, outer)) return false;
      ++stride;
    }
    if (!stride) return invalid("unreachable founder clade");
    for (auto x = c.inside; x != none; x = rows[x].next) {
      bool live{};
      if (!math.add(inner, rows[x].count, inner)) return false;
      for (auto y = c.outside; y != none; y = rows[y].next) {
        uint64_t score{};
        if (!join(x, y, score) || !push(table, uint8_t(score == optimum))) return false;
        ++external_pairs;
        if (score < optimum) return invalid("found a cheaper exterior combination");
        if (score != optimum) continue;
        live = rows[y].live = true;
        ++c.accepted_pairs;
        natural count{};
        if (universal_cut && (!math.mul(rows[x].count, rows[y].count, count) ||
                              !math.add(valid, count, valid))) return false;
      }
      size_t rep = live ? x : none;
      if (live) {
        ++c.accepted_rows;
        const size_t at = table.size() - stride;
        size_t begin{};
        for (auto z = c.inside; z != x; z = rows[z].next, begin += stride) {
          if (!work.take(stride)) return false;
          size_t j{};
          while (j < stride && table[at + j] == table[begin + j]) ++j;
          if (j == stride) { rep = z; break; }
        }
      }
      if (rep != rows[x].representative) return invalid("local and exterior classes differ");
    }
    for (auto y = c.outside; y != none; y = rows[y].next) {
      if (!work.take()) return false;
      c.accepted_columns += rows[y].live;
    }
    if (universal_cut) {
      ++universal;
      natural full{};
      if (!math.mul(inner, outer, full) || !equal(full, total, "clade is not universal") ||
          !equal(valid, best, "optimal exchange count differs")) return false;
      if ((c.accepted_rows * c.accepted_columns == c.accepted_pairs) != (c.states == 1))
        return invalid("invalid rectangular exchange relation");
      cuts += c.states == 1;
    }
    return true;
  }


  bool compile() noexcept {
    // All raw choices with the same child states have the same acceptance
    // state, by substituting first one child and then the other. Emit only
    // the unique representative pair per unordered split and state pair.
    for (const auto& t : transitions) {
      if (!work.take()) return false;
      const auto& x = rows[t.left];
      const auto& y = rows[t.right];
      if (!rows[t.parent].live) continue;
      if (!x.live || !y.live) return invalid("accepted transition has a dead child");
      if (x.representative != t.left || y.representative != t.right) continue;
      rule edge{rows[t.parent].state, x.state, y.state};
      if (!push(rules, edge)) return false;
      for (size_t i = rules.size() - 1; i; --i) {
        if (!work.take()) return false;
        const auto prev = rules[i - 1];
        if (prev.parent < edge.parent ||
            (prev.parent == edge.parent &&
             (prev.left < edge.left || (prev.left == edge.left && prev.right < edge.right)))) break;
        rules[i] = prev;
        rules[i - 1] = edge;
      }
    }
    return true;
  }

  bool decimal(byte_sink out, natural x) noexcept {
    digits.clear();
    return math.decimal(x, digits) && out.write({digits.data(), digits.size()});
  }

  bool hex(byte_sink out, size_t m) noexcept {
    return work.take(words) && out.write("0x") && write_mask(out, mask(m), words);
  }

  bool write_states(byte_sink out) noexcept {
    if (!out.write("state\tclade\tprofiles\ttrees\n")) return false;
    for (size_t i = 0; i < states.size(); ++i) {
      const auto& s = states[i];
      if (!write_uint(out, i) || !out.write("\t") || !hex(out, s.span_id) || !out.write("\t") ||
          !write_uint(out, s.profiles) || !out.write("\t") || !decimal(out, s.count) ||
          !out.write("\n")) return false;
    }
    return out.flush();
  }

  bool write_rules(byte_sink out) noexcept {
    if (!out.write("state\tleft\tright\n")) return false;
    for (const auto& r : rules)
      if (!work.take() || !write_uint(out, r.parent) || !out.write("\t") || !write_uint(out, r.left) ||
          !out.write("\t") || !write_uint(out, r.right) || !out.write("\n")) return false;
    return out.flush();
  }

  template <class Writer>
  bool readback(const char* name, Writer write) noexcept {
    if (!job.artifact(name, write)) return false;
    if (job.opts.verify) return true; // artifact already checked the complete byte stream
    path file{};
    buffer<uint8_t> raw{memory, true};
    if (!family_commands::join(file, job.dir, name, err) ||
        !topology_receipt_detail::load_bytes(file, raw, work, err)) return false;
    comparison saved{{reinterpret_cast<const char*>(raw.data()), raw.size()}};
    return (write(byte_sink{&saved, comparison::consume, nullptr}) && saved.expected.empty()) ||
           invalid("exchange grammar read-back mismatch");
  }

  // Re-expand the byte-checked grammar without using its multiplicities
  // as inputs. A join of arbitrary live child representatives must return
  // a raw profile in the indicated parent class.
  bool replay() noexcept {
    buffer<natural> counts{memory, true};
    if (!work.take(inside_rows + 1) || !counts.resize(inside_rows + 1, err)) return false;
    size_t cursor{};
    for (size_t i = 0; i < states.size(); ++i) {
      const auto& s = states[i];
      const auto& c = spans[s.span_id];
      if (!work.take()) return false;
      if (c.rank != none) counts[c.rank] = one;
      while (cursor < rules.size() && rules[cursor].parent == i) {
        const auto& r = rules[cursor++];
        if (!work.take()) return false;
        if (r.left >= i || r.right >= i) return invalid("noncausal exchange rule");
        const auto a = states[r.left].span_id, b = states[r.right].span_id;
        auto k = c.split;
        while (k != none && (splits[k].left != a || splits[k].right != b)) {
          if (!work.take()) return false;
          k = splits[k].next;
        }
        if (k == none) return invalid("invented exchange split");
        for (auto x = spans[a].inside; x != none; x = rows[x].next) {
          if (!work.take()) return false;
          if (rows[x].state != r.left) continue;
          for (auto y = spans[b].inside; y != none; y = rows[y].next) {
            if (!work.take()) return false;
            if (rows[y].state != r.right) continue;
            uint64_t cost{};
            if (!join(x, y, cost)) return false;
            auto p = c.inside;
            for (; p != none; p = rows[p].next) {
              if (!work.take(width)) return false;
              if (rows[p].cost != cost) continue;
              size_t j{};
              while (j < width && vectors[p * width + j] == tmp[j]) ++j;
              if (j == width) break;
            }
            if (p == none || rows[p].state != i) return invalid("exchange depends on representative");
            natural ways{};
            if (!math.mul(counts[x], counts[y], ways) || !math.add(counts[p], ways, counts[p])) return false;
          }
        }
      }
      natural sum{};
      for (auto p = c.inside; p != none; p = rows[p].next) {
        if (!work.take()) return false;
        if (rows[p].state != i) continue;
        if (!equal(counts[p], rows[p].count, "exchange profile count differs") ||
            !math.add(sum, counts[p], sum)) return false;
        if (s.span_id == root) {
          uint64_t cost{};
          if (!join(p, ua, cost)) return false;
          if (cost != optimum) return invalid("exchange retained a suboptimal root");
        }
      }
      if (!equal(sum, s.count, "exchange state count differs")) return false;
    }
    if (cursor != rules.size()) return invalid("unknown grammar state");
    return equal(states[states.size() - 1].count, best, "incomplete optimal founder grammar");
  }

  // Every production occurs in a founder that displays *all* common
  // clades. Propagate the nearest boundary down each incoming edge.
  // Two occurrences of a named child must agree on both ancestors.
  bool propagate_owners() noexcept {
    for (size_t j = order.size(); j--;) {
      if (!work.take()) return false;
      const auto m = order[j];
      auto& c = spans[m];
      if (c.tips > 1 && c.founders == all) {
        c.structural = m;
        if (c.states == 1) c.owner = m;
      }
      if (c.owner == none || c.structural == none) return invalid("unreached exchange boundary");
      for (auto k = c.split; k != none; k = splits[k].next) {
        if (!work.take()) return false;
        const size_t children[]{splits[k].left, splits[k].right};
        for (auto x : children) {
          auto& child = spans[x];
          if (child.owner != none && (child.owner != c.owner || child.structural != c.structural))
            return invalid("different common ancestors at named child");
          child.owner = c.owner;
          child.structural = c.structural;
        }
      }
    }
    return true;
  }

  bool scan_owners() noexcept {
    // A clade belongs to the innermost universal boundary containing it.
    // Numeric masks respect strict inclusion. Every common clade is a
    // structural boundary, but only a full live rectangle is an optimal one.
    for (auto m : order) {
      auto& c = spans[m];
      for (auto b : order) {
        if (!work.take()) return false;
        if (spans[b].tips == 1 || spans[b].founders != all) continue;
        if (!work.take(words)) return false;
        size_t w{};
        while (w < words && !(mask(m)[w] & ~mask(b)[w])) ++w;
        if (w != words) continue;
        if (c.structural == none) c.structural = b;
        if (spans[b].states == 1) { c.owner = b; break; }
      }
      if (c.owner == none) return invalid("no exchange component");
    }
    return true;
  }

  bool components() noexcept {
    if (!(job.opts.compact ? propagate_owners() : scan_owners())) return false;
    buffer<natural> local{memory, true};
    if (!work.take(states.size()) || !local.resize(states.size(), err)) return false;
    natural product = one;
    size_t cursor{};
    for (size_t i = 0; i < states.size(); ++i) {
      if (!work.take()) return false;
      const auto m = states[i].span_id;
      auto& c = spans[m];
      if (c.rank != none) local[i] = one;
      while (cursor < rules.size() && rules[cursor].parent == i) {
        const auto& r = rules[cursor++];
        natural count{};
        if (!math.mul(local[r.left], local[r.right], count) ||
            !math.add(local[i], count, local[i])) return false;
      }
      if (m != c.owner) continue;
      c.factor = local[i];
      int diff{};
      if (!math.mul(product, local[i], product) || !math.compare(local[i], one, diff)) return false;
      factors += diff > 0;
      if (!math.compare(local[i], largest, diff)) return false;
      if (diff > 0) largest = local[i];
      local[i] = one;  // already accounted for as an independent factor
    }
    if (!equal(product, best, "exchange product differs from whole optimum count")) return false;
    if (job.opts.compact) return true; // verified again by nested state messages
    // Freeze the rest of the grammar to first and last optimal founders
    // when available. An arbitrary optimum can instead be reconstructed
    // by selecting the first or last productive split at each live state.
    unsigned first{}, last{};
    for (unsigned j = 0; j < founders; ++j) {
      if (scores[j] != optimum) continue;
      last = 1u << j;
      if (!first) first = last;
    }
    for (auto m : order) {
      if (!work.take()) return false;
      if (spans[m].owner != m) continue;
      for (unsigned side = 0; side < 2; ++side) {
        const unsigned bit = side ? last : first;
        const size_t mark = math.checkpoint();
        cursor = 0;
        for (size_t i = 0; i < states.size(); ++i) {
          if (!work.take()) return false;
          const auto& c = spans[states[i].span_id];
          local[i] = c.rank == none ? natural{} : one;
          const auto begin = cursor;
          while (cursor < rules.size() && rules[cursor].parent == i) {
            if (!work.take()) return false;
            const auto& r = rules[cursor++];
            if (c.owner != m) {
              if (bit) {
                auto k = c.split;
                while (k != none && !(splits[k].founders & bit)) {
                  if (!work.take()) return false;
                  k = splits[k].next;
                }
                if (k == none || splits[k].left != states[r.left].span_id ||
                    splits[k].right != states[r.right].span_id) continue;
              } else if (side ? (cursor < rules.size() && rules[cursor].parent == i) :
                                 cursor != begin + 1) continue;
            }
            natural ways{};
            if (!math.mul(local[r.left], local[r.right], ways) ||
                !math.add(local[i], ways, local[i])) return false;
          }
        }
        if (!equal(local[states.size() - 1], spans[m].factor, "exchange factor depends on exterior") ||
            !math.rewind(mark)) return false;
      }
    }
    return true;
  }


  bool write_cuts(byte_sink out, bool interfaces) noexcept {
    if (interfaces) {
      if (!out.write("clade\ttips\tinside\toutside\tinside_count\toutside_count\texcess\n")) return false;
    } else if (!out.write("clade\ttips\tinsides\toutsides\tpairs\texchangeable\tlocal_optima\n")) {
      return false;
    }
    for (auto m : order) {
      if (!work.take()) return false;
      const auto& c = spans[m];
      if (c.founders != all || c.tips == 1) continue;
      if (!interfaces) {
        if (!hex(out, m) || !out.write("\t") || !write_uint(out, c.tips) ||
            !out.write("\t") || !write_uint(out, c.accepted_rows) ||
            !out.write("\t") || !write_uint(out, c.accepted_columns) ||
            !out.write("\t") || !write_uint(out, c.accepted_pairs) ||
            !out.write("\t") || !write_uint(out, c.states == 1) || !out.write("\t") ||
            !(c.states == 1 ? decimal(out, c.factor) : out.write("-")) || !out.write("\n")) return false;
        continue;
      }
      if (c.states == 1) continue;
      size_t xi{};
      for (auto x = c.inside; x != none; x = rows[x].next) {
        if (!work.take()) return false;
        if (!rows[x].live) continue;
        size_t yi{};
        for (auto y = c.outside; y != none; y = rows[y].next) {
          if (!work.take()) return false;
          if (!rows[y].live) continue;
          uint64_t cost{};
          if (!join(x, y, cost) || !hex(out, m) || !out.write("\t") || !write_uint(out, c.tips) ||
              !out.write("\t") || !write_uint(out, xi) || !out.write("\t") || !write_uint(out, yi++) ||
              !out.write("\t") || !decimal(out, rows[x].count) || !out.write("\t") ||
              !decimal(out, rows[y].count) || !out.write("\t") || !write_uint(out, cost - optimum) ||
              !out.write("\n")) return false;
        }
        ++xi;
      }
    }
    return out.flush();
  }

  // Optional diagnostic for triples with a founder witnessing each pair,
  // but no common founder. Bits are requests, never interchangeable sites.
  // A requested clade must be reached before a split crosses it.
  bool locality(byte_sink out) noexcept {
    struct request {
      size_t parts, cuts;
      bool optimal_pairs;
    } batch[64]{};
    size_t used{};
    uint64_t bins[4][4][4]{};
    buffer<size_t> vertices{memory, true}, starts{memory, true}, crossing{memory, true};
    buffer<uint64_t> denied{memory, true}, hits{memory, true};
    unsigned optimal_founders{};
    for (unsigned j = 0; j < founders; ++j) if (scores[j] == optimum) optimal_founders |= 1u << j;
    if (founders >= 3) for (auto m : order) {
      const auto bits = spans[m].founders;
      if (!work.take()) return false;
      if (bits != all && (bits & (bits - 1)) && !push(vertices, m)) return false;
    }
    if (!work.take(splits.size()) || !denied.resize(splits.size(), err) ||
        !work.take(inside_rows + 1) || !hits.resize(inside_rows + 1, err)) return false;
    for (auto v : vertices) {
      if (!push(starts, crossing.size())) return false;
      for (size_t j = 0; j < splits.size(); ++j) {
        if (!work.take(words)) return false;
        const auto& r = splits[j];
        if (v == r.parent) continue;
        bool left{}, right{}, sub = true;
        for (size_t w = 0; w < words; ++w) {
          left |= (mask(v)[w] & mask(r.left)[w]) != 0;
          right |= (mask(v)[w] & mask(r.right)[w]) != 0;
          sub &= !(mask(v)[w] & ~mask(r.parent)[w]);
        }
        if (sub && left && right && !push(crossing, j)) return false;
      }
    }
    if (!push(starts, crossing.size())) return false;
    const auto count = [](size_t x, size_t y, size_t z) noexcept -> size_t {
      return 1 + (x != y) + (z != x && z != y);
    };
    const auto flush = [&]() noexcept {
      if (!used) return true;
      if (!work.take(hits.size()) || !work.take(transitions.size()) || !work.take(denied.size()))
        return false;
      for (size_t j = 0; j < hits.size(); ++j) hits[j] = j < ua ? UINT64_MAX : 0;
      for (const auto& t : transitions)
        hits[t.parent] |= hits[t.left] & hits[t.right] & ~denied[t.split_id];
      uint64_t at_best{}, plus_one{}, feasible{};
      for (auto x = spans[root].inside; x != none; x = rows[x].next) {
        uint64_t value{};
        if (!join(x, ua, value)) return false;
        if (value == optimum) at_best |= hits[x];
        if (value - optimum == 1) plus_one |= hits[x];
        feasible |= hits[x];
      }
      for (size_t j = 0; j < used; ++j) {
        const auto b = uint64_t{1} << j;
        const auto r = batch[j];
        if ((r.parts > 1 && !(b & feasible)) || (r.cuts > 1 && r.optimal_pairs && !(b & at_best)))
          return invalid("exchange locality contradicts the complete triple query");
        ++bins[r.parts][r.cuts][(at_best & b) ? 0 : (plus_one & b) ? 1 : (feasible & b) ? 2 : 3];
      }
      for (auto& mask : denied) mask = 0;
      used = 0;
      return true;
    };
    for (size_t i = 0; i < vertices.size(); ++i) {
      const auto& a = spans[vertices[i]];
      for (size_t j = i + 1; j < vertices.size(); ++j) {
        if (!work.take()) return false;
        const auto& b = spans[vertices[j]];
        const unsigned ab = a.founders & b.founders;
        if (!ab) continue;
        for (size_t k = j + 1; k < vertices.size(); ++k) {
          if (!work.take()) return false;
          const auto& c = spans[vertices[k]];
          const unsigned ac = a.founders & c.founders, bc = b.founders & c.founders;
          if (!ac || !bc || (ab & c.founders)) continue;
          const size_t indices[]{i, j, k};
          for (auto v : indices) {
            if (!work.take(starts[v + 1] - starts[v])) return false;
            for (size_t w = starts[v]; w < starts[v + 1]; ++w)
              denied[crossing[w]] |= uint64_t{1} << used;
          }
          batch[used++] = {count(a.structural, b.structural, c.structural),
                           count(a.owner, b.owner, c.owner),
                           (ab & optimal_founders) && (ac & optimal_founders) && (bc & optimal_founders)};
          if (used == 64 && !flush()) return false;
        }
      }
    }
    if (!flush() || !out.write("structural_parts\toptimal_parts\tat_best\tplus_one\thigher\tabsent\n"))
      return false;
    for (size_t i = 1; i <= 3; ++i) for (size_t j = 1; j <= 3; ++j) {
      const auto& b = bins[i][j];
      if (!b[0] && !b[1] && !b[2] && !b[3]) continue;
      if (!write_uint(out, i) || !out.write("\t") || !write_uint(out, j)) return false;
      for (auto n : b) if (!out.write("\t") || !write_uint(out, n)) return false;
      if (!out.write("\n")) return false;
    }
    return out.flush();
  }

  bool summary(byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", job.opts.compact ? "larch3.compact-founder-exchange.v1" :
                                          "larch3.founder-exchange.v1")
        .field("scope", "binary_recombination_at_equal_named_clades")
        .field("global_coverage", false)
        .field("locality", job.opts.locality)
        .field("complete", true)
        .field("reference_sha256", reference)
        .field("observations_sha256", obs)
        .field("leaves", tips.size())
        .field("score", optimum)
        .field("clades", spans.size())
        .field("splits", splits.size())
        .field("inside_profiles", inside_rows)
        .field("inside_joins", transitions.size())
        .field("sibling_checks", contexts.size())
        .field("exterior_pairs", external_pairs)
        .field("live_profiles", live_rows)
        .field("states", states.size())
        .field("rules", rules.size())
        .field("common_internal", universal)
        .field("exchangeable_internal", cuts)
        .field("nontrivial_factors", factors);
    if (job.opts.compact)
      j.field("messages", compact.messages)
          .field("response_spans", compact.spans)
          .field("response_vectors", compact.vectors)
          .field("response_entries", compact.entries)
          .field("swap_cells", compact.cells)
          .field("mismatch_cells", compact.mismatches);
    if (job.opts.directed)
      j.field("directed_pairs", compact.directed_pairs)
          .field("equal_acceptance", compact.equivalent)
          .field("strict_inclusion", compact.contained)
          .field("incomparable", compact.incomparable)
          .field("equal_live_prices", compact.equal_prices);
    const auto value = [&](const char* key, natural n) noexcept {
      digits.clear();
      if (!math.decimal(n, digits)) return false;
      j.key(key).string({digits.data(), digits.size()});
      return true;
    };
    if (!value("trees", total) || !value("optimal_trees", best) || !value("largest_factor", largest))
      return false;
    j.key("founders").array();
    for (unsigned i = 0; i < founders; ++i)
      j.object().field("sha256", i ? pins[i] : job.pin).field("score", scores[i]).end();
    j.end();
    return job.ranks(j, tips) && j.end().finish_line();
  }

  bool execute() noexcept {
    if (!prepare() || !forward() || !local_partition()) return false;
    if (job.opts.compact) {
      for (const auto& c : spans) {
        if (!work.take()) return false;
        if (c.tips > 1 && c.founders == all) {
          ++universal;
          cuts += c.states == 1;
        }
      }
    } else {
      if (!reverse()) return false;
      for (auto m : order) if (!check_partition(m)) return false;
    }
    if (!compile() || !components()) return false;
    return readback("/states.tsv", [&](byte_sink out) noexcept { return write_states(out); }) &&
           readback("/rules.tsv", [&](byte_sink out) noexcept { return write_rules(out); }) &&
           replay() &&
           (job.opts.compact ? compact_exchange<exchange_chart>{*this}.execute() :
             (job.artifact("/exchange.tsv", [&](byte_sink out) noexcept { return write_cuts(out, false); }) &&
              job.artifact("/interfaces.tsv", [&](byte_sink out) noexcept { return write_cuts(out, true); }))) &&
           (!job.opts.locality ||
            job.artifact("/locality.tsv", [&](byte_sink out) noexcept { return locality(out); })) &&
           job.artifact("/RESULT.json", [&](byte_sink out) noexcept { return summary(out); });
  }
};

}  // namespace

bool run::exchange() noexcept {
  exchange_chart chart{*this};
  return chart.execute();
}

}  // namespace matsen::larch3::family_commands
