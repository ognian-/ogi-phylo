#include "topology_family_grammar_check.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::family {
namespace {

struct summary {
  size_t begin{}, end{};  // Node IDs representing mandatory non-singleton clades, including this root.
  size_t memo{};          // One-based head of the cached intersection tests for this left operand.
  bool incoming{};
};
struct result {
  size_t right, next;
  bool overlap;
};
struct frame {
  size_t a, b;
  size_t i{}, j{};
  bool waiting{};
};

struct checker {
  const family_grammar& g;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<summary> rows{memory, true};
  buffer<uint64_t> required{memory, true};
  buffer<result> memo{memory, true};
  buffer<frame> stack{memory, true};

  template <class T>
  bool push(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  bool invalid(size_t i, const char* message) noexcept { return fail(err, errc::invalid_graph, i, message); }

  // Exact leaf labels and disjoint partitions also exclude empty masks,
  // unknown tips and set bits in the padding of any reachable node.
  bool shape() noexcept {
    if (g.tips < 2 || g.nodes.size() <= g.tips || g.words != g.tips / 64 + (g.tips % 64 != 0) ||
        g.nodes.size() > SIZE_MAX / g.words || g.masks.size() != g.nodes.size() * g.words)
      return invalid(0, "invalid grammar dimensions");
    buffer<uint64_t> covered{memory, true};
    if (!work.take(g.words) || !covered.resize(g.words, err) || !work.take(g.nodes.size()) ||
        !rows.resize(g.nodes.size(), err))
      return false;
    size_t cursor = 0;
    for (size_t i = 0; i < g.nodes.size(); ++i) {
      if (!work.take(g.words)) return false;
      const auto [op, begin, count] = g.nodes[i];
      if (begin != cursor || count > g.children.size() - cursor)
        return invalid(i, "noncontiguous grammar child range");
      cursor += count;
      const auto* mask = g.mask(i);
      if (i < g.tips) {
        if (op != grammar_op::leaf || count) return invalid(i, "invalid grammar leaf");
        for (size_t w = 0; w < g.words; ++w)
          if (mask[w] != (w == i / 64 ? uint64_t{1} << (i % 64) : 0))
            return invalid(i, "wrong named grammar leaf mask");
        continue;
      }
      const bool choice = op == grammar_op::choice;
      if (!(choice && count >= 2) && !(op == grammar_op::join && count == 2) &&
          !(op == grammar_op::refine && count >= 3))
        return invalid(i, "invalid grammar operation or arity");
      for (auto& word : covered) word = 0;
      for (size_t k = begin; k < cursor; ++k) {
        if (!work.take(g.words)) return false;
        const auto child = g.children[k];
        if (child >= i) return invalid(k, "grammar child must precede parent");
        rows[child].incoming = true;
        const auto* part = g.mask(child);
        for (size_t w = 0; w < g.words; ++w) {
          if (choice) {
            if (mask[w] != part[w]) return invalid(k, "different clades at grammar choice");
          } else {
            if (covered[w] & part[w]) return invalid(k, "overlapping grammar blocks");
            covered[w] |= part[w];
          }
        }
      }
      if (!choice) {
        if (!work.take(g.words)) return false;
        for (size_t w = 0; w < g.words; ++w)
          if (mask[w] != covered[w]) return invalid(i, "wrong grammar block union");
      }
    }
    if (cursor != g.children.size()) return invalid(cursor, "unused grammar edges");
    // All edges point backward. A unique source proves reachability.
    for (size_t i = 0; i + 1 < g.nodes.size(); ++i) {
      if (!work.take()) return false;
      if (!rows[i].incoming) return invalid(i, "unreachable grammar node");
    }
    const auto* root = g.mask(g.nodes.size() - 1);
    if (!work.take(g.words)) return false;
    for (size_t w = 0; w < g.words; ++w) {
      const auto full = w + 1 < g.words || !(g.tips % 64) ? UINT64_MAX : (uint64_t{1} << (g.tips % 64)) - 1;
      if (root[w] != full) return invalid(w, "incomplete grammar root");
    }
    return true;
  }

  // A product inherits every child requirement. In a free refinement of
  // three or more blocks no proper union of two or more blocks is forced.
  // Choice intersects requirements by mask, even for different node IDs.
  bool summarize(size_t id) noexcept {
    auto& row = rows[id];
    row.begin = required.size();
    const auto [op, begin, count] = g.nodes[id];
    const bool choice = op == grammar_op::choice;
    if (!choice && !push(required, uint64_t(id))) return false;
    for (size_t k = begin; k < begin + count; ++k) {
      if (!work.take()) return false;
      const auto& child = rows[g.children[k]];
      if (!choice || k == begin) {
        for (size_t j = child.begin; j < child.end; ++j)
          if (!push(required, required[j])) return false;
        continue;
      }
      size_t kept = row.begin;
      for (size_t i = row.begin; i < required.size(); ++i) {
        if (!work.take()) return false;
        for (size_t j = child.begin; j < child.end; ++j) {
          if (!work.take(g.words)) return false;
          const auto* a = g.mask(required[i]);
          const auto* b = g.mask(required[j]);
          size_t w = 0;
          while (w < g.words && a[w] == b[w]) ++w;
          if (w == g.words) {
            required[kept++] = required[i];
            break;
          }
        }
      }
      if (!required.resize(kept, err)) return false;
    }
    row.end = required.size();
    return true;
  }

  struct relation {
    bool intersect{}, left_only{}, right_only{};
  };

  relation compare(size_t a, size_t b) const noexcept {
    const auto* x = g.mask(a);
    const auto* y = g.mask(b);
    relation r{};
    for (size_t w = 0; w < g.words; ++w) {
      r.intersect |= (x[w] & y[w]) != 0;
      r.left_only |= (x[w] & ~y[w]) != 0;
      r.right_only |= (y[w] & ~x[w]) != 0;
    }
    return r;
  }

  bool save(size_t a, size_t b, bool answer) noexcept {
    if (!push(memo, {b, rows[a].memo, answer})) return false;
    rows[a].memo = memo.size();
    return true;
  }

  bool start(size_t a, size_t b, bool& answer) noexcept {
    if (a == b) {
      answer = true;
      return true;
    }
    if (g.nodes[b].op == grammar_op::choice && g.nodes[a].op != grammar_op::choice) {
      const auto tmp = a;
      a = b;
      b = tmp;
    }
    for (size_t k = rows[a].memo; k; k = memo[k - 1].next) {
      if (!work.take()) return false;
      if (memo[k - 1].right == b) {
        answer = memo[k - 1].overlap;
        return true;
      }
    }
    // A crossing of any two mandatory clades excludes a common tree.
    for (size_t i = rows[a].begin; i < rows[a].end; ++i) {
      if (!work.take()) return false;
      for (size_t j = rows[b].begin; j < rows[b].end; ++j) {
        if (!work.take(g.words)) return false;
        const auto r = compare(required[i], required[j]);
        if (r.intersect && r.left_only && r.right_only) {
          answer = false;
          return save(a, b, answer);
        }
      }
    }
    return push(stack, {a, b});
  }

  // A choice intersects another language iff some alternative does.
  // Otherwise the two immediate partitions are laminar by start(). Equal
  // blocks need a common child tree. If x is strictly inside y, all blocks
  // on x's side inside y can be freely grouped at y. Compare y against that
  // restricted refinement, retaining the ID of the wider partition. Its
  // blocks outside y are disjoint and skipped. Compatible solutions on the
  // maximal blocks combine under any binary resolution of those blocks.
  // Each call descends at least one edge. The memo also shares repeated
  // calls for the same larger block.
  bool next(frame& f, bool choice, bool& pending, bool& answer) noexcept {
    const auto& left = g.nodes[f.a];
    const auto& right = g.nodes[f.b];
    pending = false;
    if (choice) {
      if (f.i == left.count) return true;
      pending = true;
      return start(g.children[left.begin + f.i++], f.b, answer);
    }
    while (f.i < left.count && right.count) {
      if (!work.take(g.words)) return false;
      const size_t x = g.children[left.begin + f.i], y = g.children[right.begin + f.j];
      if (++f.j == right.count) {
        f.j = 0;
        ++f.i;
      }
      const auto r = compare(x, y);
      if (!r.intersect) continue;
      pending = true;
      if (r.left_only && r.right_only) {
        answer = false;
        return true;
      }
      return start(r.right_only ? f.a : x, r.left_only ? f.b : y, answer);
    }
    return true;
  }

  bool disjoint(size_t a, size_t b, size_t parent) noexcept {
    bool overlap{};
    if (!start(a, b, overlap)) return false;
    while (!stack.empty()) {
      if (!work.take()) return false;
      auto& f = stack[stack.size() - 1];
      const bool choice = g.nodes[f.a].op == grammar_op::choice;
      // First successful alternative or first impossible block decides.
      // Otherwise advance, with empty OR = false and empty AND = true.
      if (!f.waiting || overlap != choice) {
        f.waiting = true;
        bool pending{};
        if (!next(f, choice, pending, overlap)) return false;
        if (pending) continue;  // next() may have moved the stack.
        overlap = !choice;
      }
      if (!save(f.a, f.b, overlap)) return false;
      stack.pop();
    }
    return !overlap || invalid(parent, "overlapping alternatives in grammar choice");
  }

  bool check() noexcept {
    if (!work.take(0) || !shape()) return false;
    for (size_t i = g.tips; i < g.nodes.size(); ++i) {
      if (!work.take()) return false;
      const auto [op, begin, count] = g.nodes[i];
      if (op == grammar_op::choice) {
        for (size_t j = begin; j < begin + count; ++j)
          for (size_t k = begin; k < j; ++k)
            if (!work.take() || !disjoint(g.children[k], g.children[j], i)) return false;
      }
      if (!summarize(i)) return false;
    }
    return work.take(0);
  }

  bool output(buffer<uint64_t>& common) noexcept {
    const auto& root = rows[rows.size() - 1];
    // The full mask is first in every non-leaf list, including intersections.
    const size_t n = root.end - root.begin - 1;
    auto* ids = required.data() + root.begin + 1;
    const auto less = [](void* data, uint64_t a, uint64_t b, int& cmp) noexcept {
      auto& self = *static_cast<checker*>(data);
      if (!self.work.take(self.g.words)) return false;
      for (size_t w = self.g.words; w-- > 0;) {
        const auto x = self.g.mask(a)[w], y = self.g.mask(b)[w];
        if (x != y) {
          cmp = x < y ? -1 : 1;
          return true;
        }
      }
      cmp = 0;
      return true;
    };
    const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<checker*>(data)->work.take();
    };
    buffer<uint64_t> out{memory};
    if (!ogi::controlled_fallible_sort_u64(ids, n, less, this, {this, swap}) ||
        !work.take(n * g.words) || !out.resize(n * g.words, err))
      return false;
    for (size_t i = 0; i < n; ++i)
      for (size_t w = 0; w < g.words; ++w) out[i * g.words + w] = g.mask(ids[i])[w];
    if (!work.take(0)) return false;
    common = static_cast<buffer<uint64_t>&&>(out);
    return true;
  }
};

}  // namespace

bool check_grammar(const family_grammar& g, memory_budget& memory, topology_bound_meter& work,
                   error& err) noexcept {
  checker run{g, memory, work, err};
  return run.check();
}

bool check_grammar(const family_grammar& g, memory_budget& memory, topology_bound_meter& work,
                   buffer<uint64_t>& common, error& err) noexcept {
  checker run{g, memory, work, err};
  return run.check() && run.output(common);
}

}  // namespace matsen::family
