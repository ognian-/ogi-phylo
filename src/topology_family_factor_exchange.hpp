#pragma once
#include "topology_family_commands.hpp"

namespace matsen::larch3::family_commands {

struct compact_metrics {
  size_t messages{}, spans{}, vectors{}, entries{}, cells{}, mismatches{};
  size_t directed_pairs{}, equivalent{}, contained{}, incomparable{}, equal_prices{};
};

// Operates on the live deterministic grammar, retaining the inside chart
// for named mismatch witnesses. No exterior Fitch profiles are constructed.
template <class Chart>
struct compact_exchange {
  static constexpr size_t none = SIZE_MAX;
  Chart& g;
  run& job{g.job};
  family_math& math{g.math};
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  compact_metrics& stats{g.compact};

  struct boundary {
    size_t begin{}, end{};
    natural full{}, component{}, above{};
  };
  struct term {
    size_t start, size;
    natural weight;
  };
  buffer<boundary> nodes{memory, true};
  buffer<term> terms{memory, true};
  buffer<size_t> ports{memory, true}, scratch{memory, true};

  bool common(size_t m) const noexcept {
    return g.spans[m].tips > 1 && g.spans[m].founders == g.all;
  }

  // Partial terms remember only the state at each maximal proper common
  // descendant. Distinct states may expose the same clade. Summing them
  // before the parent tests compatibility would lose the correlation.
  bool offer(size_t begin, natural weight) noexcept {
    for (size_t j = begin; j < terms.size(); ++j) {
      auto& t = terms[j];
      if (!work.take(1 + t.size)) return false;
      if (t.size != scratch.size()) continue;
      size_t k{};
      while (k < t.size && ports[t.start + k] == scratch[k]) ++k;
      if (k == t.size) return math.add(t.weight, weight, t.weight);
    }
    if (!g.push(terms, term{ports.size(), scratch.size(), weight})) return false;
    for (auto k : scratch) if (!g.push(ports, k)) return false;
    return true;
  }

  bool combine(size_t begin, term left, term right) noexcept {
    scratch.clear();
    size_t l{}, r{};
    while (l < left.size || r < right.size) {
      const auto a = l < left.size ? ports[left.start + l] : none;
      const auto b = r < right.size ? ports[right.start + r] : none;
      if (a == b) return g.invalid("common boundary occurs in both children");
      if (!g.push(scratch, a < b ? a : b)) return false;
      if (a < b) ++l;
      else ++r;
    }
    natural weight{};
    return math.mul(left.weight, right.weight, weight) && offer(begin, weight);
  }

  bool messages(byte_sink out) noexcept {
    if (!out.write("clade\tstate\tchild_states\tlocal_choices\tweighted_trees\tcomponent_choices\n") ||
        !work.take(g.states.size()) || !nodes.resize(g.states.size(), err)) return false;
    size_t cursor{};
    for (size_t i = 0; i < g.states.size(); ++i) {
      if (!work.take()) return false;
      const auto m = g.states[i].span_id;
      const auto& c = g.spans[m];
      auto& node = nodes[i];
      node.begin = terms.size();
      if (c.rank != none && !g.push(terms, term{ports.size(), 0, g.one})) return false;
      while (cursor < g.rules.size() && g.rules[cursor].parent == i) {
        const auto& r = g.rules[cursor++];
        for (auto l = nodes[r.left].begin; l < nodes[r.left].end; ++l)
          for (auto q = nodes[r.right].begin; q < nodes[r.right].end; ++q)
            if (!combine(node.begin, terms[l], terms[q])) return false;
      }
      node.end = terms.size();
      if (!common(m)) continue;
      for (size_t j = node.begin; j < node.end; ++j) {
        const auto& t = terms[j];
        natural all = t.weight, part = t.weight;
        if (!g.hex(out, m) || !out.write("\t") || !write_uint(out, i) || !out.write("\t")) return false;
        for (size_t k = 0; k < t.size; ++k) {
          const auto child = ports[t.start + k];
          if (child >= i || !common(g.states[child].span_id)) return g.invalid("invalid nested state");
          if ((k && !out.write(",")) || !write_uint(out, child) ||
              !math.mul(all, nodes[child].full, all) || !math.mul(part, nodes[child].component, part))
            return false;
        }
        if (!math.add(node.full, all, node.full) || !math.add(node.component, part, node.component) ||
            !out.write("\t") || !g.decimal(out, t.weight) || !out.write("\t") || !g.decimal(out, all) ||
            !out.write("\t") || !g.decimal(out, part) || !out.write("\n")) return false;
        ++stats.messages;
      }
      if (!g.equal(node.full, g.states[i].count, "wrong nested count")) return false;
      if (c.states == 1) {
        if (!g.equal(node.component, c.factor, "wrong nested component")) return false;
        node.component = g.one;  // already paid in its independent factor
      }
      // The next component sees this state as a single hole.
      node.begin = terms.size();
      if (!g.push(terms, term{ports.size(), 1, g.one}) || !g.push(ports, i)) return false;
      node.end = terms.size();
    }
    auto& top = nodes[nodes.size() - 1];
    if (!g.equal(top.full, g.best, "wrong nested root count")) return false;
    top.above = g.one;
    // Number of accepting exterior contexts, independent of which
    // concrete tree yielding this state is substituted.
    for (size_t j = g.rules.size(); j--;) {
      const auto& r = g.rules[j];
      natural a{}, b{};
      if (!math.mul(nodes[r.parent].above, g.states[r.right].count, a) ||
          !math.mul(nodes[r.parent].above, g.states[r.left].count, b) ||
          !math.add(nodes[r.left].above, a, nodes[r.left].above) ||
          !math.add(nodes[r.right].above, b, nodes[r.right].above)) return false;
    }
    return out.flush();
  }

  // To price swaps propagate small response vectors only above failed
  // universal boundaries. A vector gives excess for each raw inside key.
  // Dead keys are needed because a losing swap can pass through one at
  // a higher clade. Only contexts accepting some key are live.
  struct span_index {
    size_t width{}, head{none};
    bool needed{};
    natural total{};
  };
  struct response {
    size_t start, next, parent, production, sibling;
    natural count;
    bool left;
  };
  struct ranked {
    size_t column{};
    natural rank{};
    bool assigned{};
  };
  struct address {
    size_t first{none};
    natural offset{};
  };
  buffer<span_index> index{memory, true};
  buffer<ranked> raw{memory, true};
  buffer<address> splits{memory, true};
  buffer<response> contexts{memory, true};
  buffer<uint64_t> prices{memory, true}, proposal{memory, true};

  // In the unfiltered named grammar order each split by its first child,
  // then rank the ordered pair of child trees in mixed radix.
  bool compose(size_t k, natural left, natural right, natural& result) noexcept {
    natural temp{};
    return math.mul(left, index[g.splits[k].right].total, temp) &&
           math.add(temp, right, temp) && math.add(splits[k].offset, temp, result);
  }

  bool prepare() noexcept {
    if (!work.take(g.spans.size()) || !index.resize(g.spans.size(), err) ||
        !work.take(g.inside_rows + 1) || !raw.resize(g.inside_rows + 1, err) ||
        !work.take(g.splits.size()) || !splits.resize(g.splits.size(), err)) return false;
    for (auto m : g.order) {
      const auto& c = g.spans[m];
      auto& row = index[m];
      row.needed = common(m) && c.states > 1;
      if (!work.take()) return false;
      if (c.rank != none) {
        row.total = g.one;
        raw[c.rank].assigned = true;
      }
      for (auto k = c.split; k != none; k = g.splits[k].next) {
        const auto& r = g.splits[k];
        row.needed |= index[r.left].needed || index[r.right].needed;
        splits[k].offset = row.total;
        natural count{};
        if (!math.mul(index[r.left].total, index[r.right].total, count) ||
            !math.add(row.total, count, row.total)) return false;
      }
      // A structural path to a failed boundary can itself occur only
      // in losing trees. No accepting context reaches such a span. Keep
      // the full raw chart for rank decoding and losing swaps elsewhere.
      row.needed &= c.states != 0;
      for (auto x = c.inside; x != none; x = g.rows[x].next) {
        if (!work.take()) return false;
        raw[x].column = row.width++;
      }
      stats.spans += row.needed;
    }
    if (!g.equal(index[g.root].total, g.total, "wrong structural ranking count")) return false;
    for (size_t i = 0; i < g.transitions.size(); ++i) {
      const auto& t = g.transitions[i];
      auto& p = raw[t.parent];
      auto& d = splits[t.split_id];
      if (d.first == none) d.first = i;
      const auto width = index[g.splits[t.split_id].right].width;
      if (!raw[t.left].assigned || !raw[t.right].assigned ||
          d.first + raw[t.left].column * width + raw[t.right].column != i)
        return g.invalid("inconsistent inside transition addresses");
      natural candidate{};
      int diff{};
      if (!compose(t.split_id, raw[t.left].rank, raw[t.right].rank, candidate) ||
          (p.assigned && !math.compare(candidate, p.rank, diff))) return false;
      if (!p.assigned || diff < 0) p.rank = candidate;
      p.assigned = true;
    }
    if (!work.take(index[g.root].width) || !proposal.resize(index[g.root].width, err)) return false;
    for (auto x = g.spans[g.root].inside; x != none; x = g.rows[x].next) {
      uint64_t score{};
      if (!g.join(x, g.ua, score)) return false;
      proposal[raw[x].column] = score - g.optimum;
    }
    return insert(g.root, none, none, none, false, g.one);
  }

  bool insert(size_t m, size_t parent, size_t k, size_t sibling, bool left, natural count) noexcept {
    auto& row = index[m];
    for (size_t i = row.head; i != none; i = contexts[i].next) {
      if (!work.take(row.width)) return false;
      size_t j{};
      while (j < row.width && prices[contexts[i].start + j] == proposal[j]) ++j;
      if (j == row.width) return math.add(contexts[i].count, count, contexts[i].count);
    }
    const auto id = contexts.size();
    if (!g.push(contexts, response{prices.size(), row.head, parent, k, sibling, count, left})) return false;
    for (auto v : proposal) if (!g.push(prices, v)) return false;
    row.head = id;
    return true;
  }


  // The inside pass emits one transition per profile pair, grouped
  // by split in row-major order. Resolve a sibling step in O(1).
  size_t parent(size_t k, size_t x, size_t y) const noexcept {
    const auto width = index[g.splits[k].right].width;
    const auto j = splits[k].first + raw[x].column * width + raw[y].column;
    return g.transitions[j].parent;
  }

  bool descend(size_t k, bool left) noexcept {
    const auto& rule = g.splits[k];
    const auto m = left ? rule.left : rule.right;
    const auto sibling = left ? rule.right : rule.left;
    if (!index[m].needed) return true;
    if (!work.take(index[m].width) || !proposal.resize(index[m].width, err)) return false;
    for (auto y = g.spans[sibling].inside; y != none; y = g.rows[y].next) {
      if (!work.take()) return false;
      if (!g.rows[y].live) continue;
      for (auto i = index[rule.parent].head; i != none; i = contexts[i].next) {
        bool live{};
        if (!work.take(index[m].width)) return false;
        for (auto x = g.spans[m].inside; x != none; x = g.rows[x].next) {
          const auto p = left ? parent(k, x, y) : parent(k, y, x);
          const auto excess = prices[contexts[i].start + raw[p].column];
          proposal[raw[x].column] = excess;
          live |= !excess;
        }
        natural count{};
        if (live && (!math.mul(contexts[i].count, g.rows[y].count, count) ||
                     !insert(m, i, k, y, left, count))) return false;
      }
    }
    return true;
  }

  bool propagate() noexcept {
    if (g.universal == g.cuts) return true;
    if (!prepare()) return false;
    for (size_t j = g.order.size(); j--;) {
      const auto m = g.order[j];
      if (!work.take()) return false;
      if (!index[m].needed) continue;
      if (index[m].head == none) return g.invalid("missing live response");
      for (auto k = g.spans[m].split; k != none; k = g.splits[k].next)
        if (!work.take() || !descend(k, true) || !descend(k, false)) return false;
    }
    stats.entries = prices.size();
    stats.vectors = contexts.size();
    return true;
  }

  struct certificate {
    size_t m, row, column;
    uint64_t excess;
    natural rank;
  };
  buffer<certificate> examples{memory, true};

  bool witness(size_t m, size_t x, size_t i, size_t a, size_t b, uint64_t excess) noexcept {
    natural rank = raw[x].rank;
    for (; contexts[i].parent != none; i = contexts[i].parent) {
      const auto& c = contexts[i];
      const size_t y = c.sibling;
      if (c.left) {
        if (!compose(c.production, rank, raw[y].rank, rank)) return false;
        x = parent(c.production, x, y);
      } else {
        if (!compose(c.production, raw[y].rank, rank, rank)) return false;
        x = parent(c.production, y, x);
      }
    }
    uint64_t score{};
    int diff{};
    if (!g.join(x, g.ua, score) || !math.compare(rank, g.total, diff)) return false;
    if (score - g.optimum != excess || diff >= 0) return g.invalid("incorrect exchange witness");
    return g.push(examples, certificate{m, a, b, excess, rank});
  }

  bool witnesses(byte_sink out) noexcept {
    if (!out.write("clade\tinside\tcontext\texcess\ttree_rank\n")) return false;
    for (const auto& w : examples)
      if (!g.hex(out, w.m) || !out.write("\t") || !write_uint(out, w.row) ||
          !out.write("\t") || !write_uint(out, w.column) || !out.write("\t") ||
          !write_uint(out, w.excess) || !out.write("\t") || !g.decimal(out, w.rank) ||
          !out.write("\n")) return false;
    return out.flush();
  }

  bool cell(byte_sink out, size_t m, size_t state, size_t row, size_t column, natural inside,
            natural outside, uint64_t excess, natural& accepted) noexcept {
    natural count{};
    if (!math.mul(inside, outside, count) || (!excess && !math.add(count, accepted, accepted))) return false;
    ++stats.cells;
    stats.mismatches += excess != 0;
    return g.hex(out, m) && out.write("\t") && write_uint(out, state) &&
           out.write("\t") && write_uint(out, row) && out.write("\t") && write_uint(out, column) &&
           out.write("\t") && g.decimal(out, inside) && out.write("\t") && g.decimal(out, outside) &&
           out.write("\t") && write_uint(out, excess) && out.write("\t") && g.decimal(out, count) &&
           out.write("\n");
  }

  bool swaps(byte_sink out) noexcept {
    if (!out.write("clade\tstate\tinside\tcontext\tinside_count\toutside_count\texcess\ttrees\n"))
      return false;
    for (auto m : g.order) {
      if (!work.take()) return false;
      if (!common(m)) continue;
      const auto& cut = g.spans[m];
      natural accepted{};
      size_t a{};
      for (auto x = cut.inside; x != none; x = g.rows[x].next) {
        if (!work.take()) return false;
        if (!g.rows[x].live) continue;
        const auto id = g.rows[x].state;
        if (cut.states == 1) {
          if (!cell(out, m, id, 0, 0, nodes[id].full, nodes[id].above, 0, accepted)) return false;
          break;
        }
        size_t b{};
        natural compatible{};
        for (auto i = index[m].head; i != none; i = contexts[i].next) {
          const auto& c = contexts[i];
          const auto cost = prices[c.start + raw[x].column];
          const auto representative = prices[c.start + raw[g.rows[x].representative].column];
          if (bool(cost) != bool(representative)) return g.invalid("nonuniform acceptance class");
          if ((!cost && !math.add(c.count, compatible, compatible)) ||
              !cell(out, m, id, a, b, g.rows[x].count, c.count, cost, accepted) ||
              !witness(m, x, i, a, b, cost)) return false;
          ++b;
        }
        if (!g.equal(compatible, nodes[id].above, "exterior count disagrees with grammar")) return false;
        ++a;
      }
      if (!g.equal(accepted, g.best, "swap count does not recover the optimum language")) return false;
    }
    return out.flush();
  }

  // Compare two live raw profiles on the same accepting exterior menu.
  // The split grammar permits every swap here. Rejected combinations
  // still have a finite price, and each concrete exterior is counted once.
  struct loss {
    natural count{}, weight{};
    size_t witness{none};
    bool add(compact_exchange& self, natural n, uint64_t excess, size_t i) noexcept {
      if (witness == none) witness = i;
      natural delta{};
      return self.math.add(count, n, count) && self.math.literal(excess, delta) &&
             self.math.mul(n, delta, delta) && self.math.add(weight, delta, weight);
    }
  };

  bool compare_rows(byte_sink out, size_t m, size_t x, size_t y, size_t a, size_t b) noexcept {
    const auto mark = math.checkpoint();
    loss xy{}, yx{};
    natural common_count{}, square{};
    size_t col{}, price_witness = none;
    for (auto i = index[m].head; i != none; i = contexts[i].next, ++col) {
      if (!work.take()) return false;
      const auto& c = contexts[i];
      const auto u = prices[c.start + raw[x].column], v = prices[c.start + raw[y].column];
      if (!u && !v && !math.add(c.count, common_count, common_count)) return false;
      if (!u && v && !xy.add(*this, c.count, v, col)) return false;
      if (!v && u && !yx.add(*this, c.count, u, col)) return false;
      if (u == v) continue;
      if (price_witness == none) price_witness = col;
      natural gap{};
      if (!math.literal(u < v ? v - u : u - v, gap) || !math.mul(gap, gap, gap) ||
          !math.mul(gap, c.count, gap) || !math.add(square, gap, square)) return false;
    }
    natural total{};
    const auto left = g.rows[x].state, right = g.rows[y].state;
    if (!math.add(common_count, xy.count, total) ||
        !g.equal(total, nodes[left].above, "missing left accepting exterior") ||
        !math.add(common_count, yx.count, total) ||
        !g.equal(total, nodes[right].above, "missing right accepting exterior")) return false;
    const bool same = !xy.weight.count && !yx.weight.count;
    if (same != (left == right) || (!square.count && !same))
      return g.invalid("directed acceptance and exchange states differ");
    ++stats.directed_pairs;
    if (same) ++stats.equivalent;
    else if (!xy.weight.count || !yx.weight.count) ++stats.contained;
    else ++stats.incomparable;
    stats.equal_prices += !square.count;
    auto address = [&](size_t i) noexcept {
      return i == none ? out.write("-") : write_uint(out, i);
    };
    return g.hex(out, m) && out.write("\t") && write_uint(out, a) && out.write("\t") &&
           write_uint(out, b) && out.write("\t") && write_uint(out, left) && out.write("\t") &&
           write_uint(out, right) && out.write("\t") && g.decimal(out, common_count) &&
           out.write("\t") && g.decimal(out, xy.count) && out.write("\t") && g.decimal(out, yx.count) &&
           out.write("\t") && g.decimal(out, xy.weight) && out.write("\t") && g.decimal(out, yx.weight) &&
           out.write("\t") && g.decimal(out, square) && out.write("\t") && address(xy.witness) &&
           out.write("\t") && address(yx.witness) && out.write("\t") && address(price_witness) &&
           out.write("\n") && math.rewind(mark);
  }

  bool directed(byte_sink out) noexcept {
    if (!out.write("clade\tx\ty\tstate_x\tstate_y\tshared\tx_only\ty_only\tloss_xy\tloss_yx"
                   "\tsquared_gap\twitness_xy\twitness_yx\twitness_price\n")) return false;
    for (auto m : g.order) {
      if (!work.take()) return false;
      const auto& cut = g.spans[m];
      if (!common(m) || cut.states < 2) continue;
      size_t a{};
      for (auto x = cut.inside; x != none; x = g.rows[x].next) {
        if (!work.take()) return false;
        if (!g.rows[x].live) continue;
        size_t b = a + 1;
        for (auto y = g.rows[x].next; y != none; y = g.rows[y].next) {
          if (!work.take()) return false;
          if (g.rows[y].live && !compare_rows(out, m, x, y, a, b++)) return false;
        }
        ++a;
      }
    }
    return out.flush();
  }

  bool execute() noexcept {
    return job.artifact("/messages.tsv", [&](byte_sink out) noexcept { return messages(out); }) &&
           propagate() &&
           job.artifact("/swaps.tsv", [&](byte_sink out) noexcept { return swaps(out); }) &&
           job.artifact("/witnesses.tsv", [&](byte_sink out) noexcept { return witnesses(out); }) &&
           (!job.opts.directed ||
            job.artifact("/directed.tsv", [&](byte_sink out) noexcept { return directed(out); }));
  }
};

}  // namespace matsen::larch3::family_commands
