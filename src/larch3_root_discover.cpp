#include "larch3_root.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {

struct edit {
  patch change{};
  uint64_t previous{};
};
struct action {
  uint64_t row{}, gain{};
  row_span edits{};
};
struct branch {
  uint64_t baseline{};
  row_span actions{};
};
struct support {
  uint64_t count{}, marks[4]{none, none, none, none};

  bool insert(uint64_t mark) noexcept {
    size_t i = count;
    while (i && marks[i - 1] > mark) {
      marks[i] = marks[i - 1];
      --i;
    }
    if (i && marks[i - 1] == mark) return false;
    marks[i] = mark;
    ++count;
    return true;
  }
};
struct recipe {
  support used{};
  uint64_t baseline{}, forecast{}, actions[4]{none, none, none, none};
  bool nested{};
};

int compare(const support& a, const support& b) noexcept {
  if (a.count != b.count) return a.count < b.count ? -1 : 1;
  for (size_t j = 0; j < a.count; ++j)
    if (a.marks[j] != b.marks[j]) return a.marks[j] < b.marks[j] ? -1 : 1;
  return 0;
}

unsigned degree(const response& row) noexcept {
  return row.marks[0] == none ? 0 : row.marks[1] == none ? 1 : 2;
}

struct search {
  problem& p;
  struct trace_pair { uint64_t before{}, after{}; };
  buffer<trace_pair> stack{p.memory, true};
  buffer<uint64_t> prices{p.memory, true}, rank{p.memory, true}, reach{p.memory, true};
  buffer<uint64_t> pending{p.memory, true};
  buffer<edit> edits{p.memory, true};
  buffer<action> actions{p.memory, true};
  buffer<branch> branches{p.memory, true};
  buffer<recipe> candidates{p.memory, true};
  size_t parents{}, words{};
  static constexpr size_t bits = 256;

  template<class T, class Compare>
  bool sort(buffer<T>& values, Compare less) noexcept {
    if (values.size() < 2) return true;
    // Meter the two comparisons per level of a heap removal, including heap construction.
    for (size_t n = values.size(); n; n >>= 1)
      if (!p.work.take(4 * values.size())) return false;
    ogi::heap_sort_in_place(values.begin(), values.end(), less);
    return p.work.take(0);
  }

  // A trace may exchange additional unmarked edges. Preserve its entire
  // replacement subtree at every first changed slot, including such edges.
  bool diff(uint64_t before, uint64_t after) noexcept {
    if (!stack.push({before, after}, p.err)) return false;
    while (!stack.empty()) {
      if (!p.work.take()) return false;
      const auto pair = stack[stack.size() - 1];
      stack.pop();
      const auto& a = p.rows[pair.before];
      const auto& b = p.rows[pair.after];
      for (size_t j = 0; j < a.children.count; ++j) {
        if (!p.work.take()) return false;
        const auto old = p.children[a.children.begin + j];
        const auto next = p.children[b.children.begin + j];
        if (old == next) continue;
        if (p.rows[old].node == p.rows[next].node) {
          if (!stack.push({old, next}, p.err)) return false;
        } else {
          if (!edits.push({{a.node, j, next}, old}, p.err)) return false;
        }
      }
    }
    return true;
  }

  // Keep the cheapest trace for each used set at this root, then remove
  // pairs matched by one of their members at the SAME root.
  bool collect(uint64_t root) noexcept {
    if (root >= p.nodes.size()) return p.invalid("unknown root partition");
    const auto rows = p.nodes[root].replies;
    if (rows.begin > p.rows.size() || rows.count > p.rows.size() - rows.begin)
      return p.invalid("invalid root response range");
    prices.clear();
    for (size_t i = rows.begin; i < rows.begin + rows.count; ++i) {
      if (!p.work.take()) return false;
      const auto& r = p.rows[i];
      if (r.node != root || r.total == none || (r.marks[1] != none && r.marks[0] >= r.marks[1]))
        return p.invalid("invalid root response");
      if (!prices.push(i, p.err)) return false;
    }
    if (!sort(prices, [&](uint64_t x, uint64_t y) {
          const auto& a = p.rows[x];
          const auto& b = p.rows[y];
          if (degree(a) != degree(b)) return degree(a) < degree(b);
          for (size_t j = 0; j < 2; ++j)
            if (a.marks[j] != b.marks[j]) return a.marks[j] < b.marks[j];
          return a.total != b.total ? a.total < b.total : x < y;
        })) return false;
    if (prices.empty() || degree(p.rows[prices[0]]) || p.rows[prices[0]].total < p.stats.baseline)
      return p.invalid("missing or inconsistent root baseline");
    const auto baseline = prices[0];
    const auto original = p.rows[baseline].total;
    const auto start = actions.size();
    for (size_t i = 1; i < prices.size(); ++i) {
      if (!p.work.take()) return false;
      const auto& a = p.rows[prices[i]];
      const auto& prev = p.rows[prices[i - 1]];
      if (a.total >= original || (a.marks[0] == prev.marks[0] && a.marks[1] == prev.marks[1]))
        continue;
      bool dominated{};
      if (degree(a) == 2) {
        for (size_t k = start; k < actions.size(); ++k) {
          if (!p.work.take()) return false;
          const auto& b = p.rows[actions[k].row];
          if (degree(b) != 1) break;
          if ((b.marks[0] == a.marks[0] || b.marks[0] == a.marks[1]) && b.total <= a.total) {
            dominated = true;
            break;
          }
        }
      }
      if (dominated) continue;
      const auto first = edits.size();
      if (!diff(baseline, prices[i])) return false;
      if (first == edits.size()) return p.invalid("root saving has no changed slot");
      if (!actions.push({prices[i], original - a.total, {first, edits.size() - first}}, p.err))
        return false;
    }
    return branches.push({baseline, {start, actions.size() - start}}, p.err);
  }

  // Exact for up to 256 distinct patch parents. Beyond that point an
  // unset bit still excludes a partition but a set bit may have aliases.
  bool index() noexcept {
    if (!p.work.take(p.nodes.size()) || !rank.resize(p.nodes.size(), p.err)) return false;
    for (const auto& e : edits) {
      if (!p.work.take()) return false;
      auto& key = rank[e.change.parent];
      if (!key) key = ++parents;
    }
    words = parents > bits ? bits / 64 : (parents + 63) / 64;
    uint64_t cells{};
    if (!checked_mul(words, p.rows.size(), cells) || cells > SIZE_MAX)
      return p.stop("root reachability index too large");
    if (!p.work.take(cells) || !reach.resize(size_t(cells), p.err)) return false;
    for (size_t i = 0; i < p.rows.size(); ++i) {
      if (!p.work.take()) return false;
      const auto& r = p.rows[i];
      auto* out = reach.data() + i * words;
      const auto key = rank[r.node];
      if (key) out[((key - 1) % bits) / 64] |= uint64_t{1} << ((key - 1) % 64);
      for (size_t j = 0; j < r.children.count; ++j) {
        if (!p.work.take(words)) return false;
        const auto offset = p.children[r.children.begin + j] * words;
        for (size_t k = 0; k < words; ++k) out[k] |= reach[offset + k];
      }
    }
    return true;
  }

  bool possible(uint64_t row, size_t key) const noexcept {
    return (reach[row * words + key / 64] >> (key % 64)) & 1;
  }

  bool contains(uint64_t row, uint64_t parent, bool& found) noexcept {
    const auto key = (rank[parent] - 1) % bits;
    found = possible(row, key);
    if (!found || key + bits >= parents) return true;
    // A colliding bit is a search hint only. Walk the actual trace and
    // compare full partition IDs, pruning subtrees with no matching bit.
    pending.clear();
    if (!pending.push(row, p.err)) return false;
    while (!pending.empty()) {
      if (!p.work.take()) return false;
      const auto& r = p.rows[pending[pending.size() - 1]];
      pending.pop();
      if (r.node == parent) return true;
      for (size_t j = 0; j < r.children.count; ++j) {
        if (!p.work.take()) return false;
        const auto child = p.children[r.children.begin + j];
        if (possible(child, key) && !pending.push(child, p.err)) return false;
      }
    }
    found = false;
    return true;
  }

  bool survives(const edit& outer, const edit& inner, bool& nested, bool& ok) noexcept {
    bool inside{};
    if (!contains(outer.previous, inner.change.parent, inside)) return false;
    if (!inside) return true;
    nested = true;
    return contains(outer.change.replacement, inner.change.parent, ok);
  }

  // Test actual partition identity, even when the path to the parent
  // changes. This is eligibility only. Interactions still need a rescore.
  bool compatible(row_span a, row_span b, bool& nested, bool& ok) noexcept {
    // No index is needed unless two actions fit the contact budget on
    // one branch and their marks are disjoint.
    if (!words && !index()) return false;
    for (size_t i = a.begin; i < a.begin + a.count; ++i) {
      for (size_t j = b.begin; j < b.begin + b.count; ++j) {
        if (!p.work.take()) return false;
        const auto& x = edits[i];
        const auto& y = edits[j];
        if (x.change.parent == y.change.parent && x.change.slot == y.change.slot) {
          ok = false;
          return true;
        }
        if (!survives(x, y, nested, ok) || (ok && !survives(y, x, nested, ok))) return false;
        if (!ok) return true;
      }
    }
    return true;
  }

  // Recursion is bounded by the four mark slots. A prefix can be a net
  // loss and still lead to a winner, since it pays the root switch once.
  bool expand(size_t first, size_t end, unsigned depth, const recipe& prefix) noexcept {
    if (depth >= 4) return p.invalid("too many actions in root recipe");
    for (size_t i = first; i < end; ++i) {
      if (!p.work.take()) return false;
      const auto& a = actions[i];
      const auto& r = p.rows[a.row];
      if (prefix.used.count + degree(r) > p.cap.contacts) break;
      auto next = prefix;
      if (!next.used.insert(r.marks[0]) || (degree(r) == 2 && !next.used.insert(r.marks[1])))
        continue;
      bool ok = true;
      for (unsigned j = 0; j < depth && ok; ++j)
        if (!compatible(actions[prefix.actions[j]].edits, a.edits, next.nested, ok)) return false;
      if (!ok) continue;
      if (p.stats.combinations == p.cap.combinations) {
        p.stats.truncated = true;
        return true;
      }
      ++p.stats.combinations;
      next.actions[depth] = i;
      next.forecast = a.gain < prefix.forecast ? prefix.forecast - a.gain : 0;
      if (next.forecast < p.stats.baseline && !candidates.push(next, p.err)) return false;
      if (next.used.count < p.cap.contacts && !expand(i + 1, end, depth + 1, next)) return false;
      if (p.stats.truncated) break;
    }
    return true;
  }

  bool filter() noexcept {
    // At equal forecasts preserve the first root and first grouping visited.
    if (!sort(candidates, [](const recipe& a, const recipe& b) {
          const auto c = compare(a.used, b.used);
          if (c) return c < 0;
          if (a.forecast != b.forecast) return a.forecast < b.forecast;
          for (size_t j = 0; j < 4; ++j)
            if (a.actions[j] != b.actions[j]) return a.actions[j] < b.actions[j];
          return false;
        })) return false;
    size_t kept{};
    for (size_t i = 0; i < candidates.size();) {
      const auto best = candidates[i];
      do {
        if (!p.work.take()) return false;
        ++i;
      } while (i < candidates.size() && !compare(best.used, candidates[i].used));

      // Shorter supports precede this one. A discarded subset was matched
      // by an even smaller retained subset, so the compact prefix suffices.
      bool strict = true;
      for (unsigned mask = 1; strict && mask + 1 < (1u << best.used.count); ++mask) {
        if (!p.work.take()) return false;
        support subset;
        for (size_t k = 0; k < best.used.count; ++k)
          if (mask & (1u << k)) subset.marks[subset.count++] = best.used.marks[k];
        size_t lo{}, hi = kept;
        while (lo < hi) {
          if (!p.work.take()) return false;
          const auto mid = lo + (hi - lo) / 2;
          const auto c = compare(candidates[mid].used, subset);
          if (!c) {
            strict = candidates[mid].forecast > best.forecast;
            break;
          }
          if (c < 0) lo = mid + 1;
          else hi = mid;
        }
      }
      if (strict) candidates[kept++] = best;
    }
    if (!candidates.resize(kept, p.err)) return false;
    p.stats.forecasts = kept;
    return sort(candidates, [](const recipe& a, const recipe& b) {
      if (a.forecast != b.forecast) return a.forecast < b.forecast;
      return compare(a.used, b.used) < 0;
    });
  }

  bool emit() noexcept {
    for (const auto& c : candidates) {
      if (!p.work.take()) return false;
      if (p.offers.size() == p.cap.trials) {
        p.stats.truncated = true;
        break;
      }
      proposal q;
      q.baseline = c.baseline;
      q.forecast = c.forecast;
      q.count = c.used.count;
      q.nested = c.nested;
      for (size_t j = 0; j < q.count; ++j) q.marks[j] = c.used.marks[j];
      q.patches.begin = p.patches.size();
      for (const auto id : c.actions) {
        if (id == none) break;
        const auto span = actions[id].edits;
        for (size_t j = span.begin; j < span.begin + span.count; ++j)
          if (!p.work.take() || !p.patches.push(edits[j].change, p.err)) return false;
      }
      q.patches.count = p.patches.size() - q.patches.begin;
      if (!p.offers.push(q, p.err)) return false;
    }
    return true;
  }

  bool run() noexcept {
    if (p.cap.contacts > 4 || p.roots.empty() || p.stats.baseline == none)
      return p.invalid("invalid root discovery inputs");
    // Validate the chart's postorder once before following any trace IDs.
    for (size_t i = 0; i < p.rows.size(); ++i) {
      if (!p.work.take()) return false;
      const auto& r = p.rows[i];
      if (r.node >= p.nodes.size() || r.children.count != p.nodes[r.node].slots.count ||
          r.children.begin > p.children.size() || r.children.count > p.children.size() - r.children.begin)
        return p.invalid("invalid root trace");
      for (size_t j = 0; j < r.children.count; ++j) {
        if (!p.work.take()) return false;
        if (p.children[r.children.begin + j] >= i) return p.invalid("root trace is not bottom up");
      }
    }
    for (const auto root : p.roots)
      if (!p.work.take() || !collect(root)) return false;
    p.stats.actions = actions.size();
    if (actions.empty()) return true;
    for (const auto& b : branches) {
      recipe seed;
      seed.baseline = b.baseline;
      seed.forecast = p.rows[b.baseline].total;
      if (!p.work.take() || !expand(b.actions.begin, b.actions.begin + b.actions.count, 0, seed))
        return false;
      if (p.stats.truncated) break;
    }
    return filter() && emit();
  }
};
} // namespace

bool discover(problem& p) noexcept {
  p.stats.actions = p.stats.combinations = p.stats.forecasts = 0;
  p.stats.truncated = false;
  p.offers.clear();
  p.patches.clear();
  if (search{p}.run()) return true;
  p.offers.clear();
  p.patches.clear();
  return false;
}
} // namespace matsen::larch3::root_detail
