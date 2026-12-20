#include "topology_family_clauses.hpp"
#include "topology_family_residual.hpp"

namespace matsen::family {
namespace {

// Literal 2*i means clade i occurs (perfect), 2*i+1 means absent
// (positive excess). Complementing a literal toggles its low bit.
constexpr size_t unset = SIZE_MAX;
struct variable {
  uint64_t site;
  size_t head[2]{unset, unset}, fact{unset}, degree{};
};
struct implication {
  size_t literal, next;
};
struct exclusion {
  size_t x, y;
};
struct frame {
  size_t mark, alternate;
};
struct relation {
  uint64_t both{}, left{}, right{};
  bool equal() const noexcept { return !left && !right; }
  bool crosses() const noexcept { return both && left && right; }
};

struct counter {
  topology_bound_input input;
  symbolic_masks required, forbidden;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  const clause_visitor* visitor;
  clause_report result{};
  size_t words{(input.leaves - 1) / 64 + 1};
  size_t checkpoint{math.checkpoint()};
  buffer<uint64_t> masks{memory, true}, scratch{memory, true};
  buffer<uint64_t> query{memory, true}, bans{memory, true};
  buffer<variable> vars{memory, true};
  buffer<implication> edges{memory, true};
  buffer<exclusion> clauses{memory, true};
  buffer<size_t> trail{memory, true};
  buffer<frame> stack{memory, true};

  template <class T>
  bool push(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  bool assign(size_t literal, bool& ok) noexcept {
    auto& fact = vars[literal / 2].fact;
    if (fact != unset) {
      if (fact != literal) ok = false;
      return true;
    }
    fact = literal;
    return push(trail, literal);
  }

  // Every new fact is queued once, even in a cycle of implications.
  bool propagate(size_t start, bool& ok) noexcept {
    for (size_t j = start; ok && j < trail.size(); ++j) {
      if (!work.take()) return false;
      const auto x = trail[j];
      for (size_t k = vars[x / 2].head[x % 2]; ok && k != unset; k = edges[k].next)
        if (!work.take() || !assign(edges[k].literal, ok)) return false;
    }
    return true;
  }

  bool undo(size_t mark) noexcept {
    if (!work.take(trail.size() - mark)) return false;
    while (trail.size() > mark) {
      vars[trail[trail.size() - 1] / 2].fact = unset;
      trail.pop();
    }
    return true;
  }

  bool imply(size_t x, size_t y) noexcept {
    auto& head = vars[x / 2].head[x % 2];
    if (!push(edges, {y, head})) return false;
    head = edges.size() - 1;
    return true;
  }

  bool exclude(size_t x, size_t y) noexcept {
    return imply(x, y ^ 1) && imply(y, x ^ 1);
  }

  const uint64_t* mask(size_t i) const noexcept { return masks.data() + i * words; }

  bool compare(const uint64_t* a, const uint64_t* b, relation& r) noexcept {
    if (!work.take(words)) return false;
    for (size_t w = 0; w < words; ++w) {
      r.both |= a[w] & b[w];
      r.left |= a[w] & ~b[w];
      r.right |= b[w] & ~a[w];
    }
    return true;
  }

  // Intern by clade, so repeated coordinates and input aliases share one
  // truth value. Crossings add implications, but require no splits of
  // their own: the hierarchy already rules out joint occurrence.
  bool lookup(uint64_t id, size_t& literal, bool& ok) noexcept {
    if (!id || id > input.sites)
      return fail(err, errc::invalid_graph, id, "unknown clause coordinate");
    for (size_t i = 0; i < vars.size(); ++i) {
      if (!work.take()) return false;
      if (vars[i].site == id) {
        literal = 2 * i;
        return true;
      }
    }
    const auto& c = input.columns[id - 1];
    if (!c.deviations || c.size < 2 || c.size >= input.leaves)
      return fail(err, errc::invalid_graph, id, "expected proper binary support");
    if (!work.take(words) || !work.take(c.size)) return false;
    for (auto& v : scratch) v = 0;
    for (size_t k = 0; k < c.size; ++k) {
      const auto d = c.deviations[k];
      if (d.mask != c.deviations[0].mask || d.leaf >= input.leaves ||
          (k && d.leaf <= c.deviations[k - 1].leaf))
        return fail(err, errc::invalid_graph, id, "invalid binary clause partition");
      scratch[d.leaf / 64] |= uint64_t{1} << (d.leaf % 64);
    }
    for (size_t i = 0; i < vars.size(); ++i) {
      relation r{};
      if (!compare(scratch.data(), mask(i), r)) return false;
      if (r.equal()) {
        literal = 2 * i;
        return true;
      }
    }
    const auto index = vars.size();
    literal = 2 * index;
    if (!push(vars, {id})) return false;
    for (auto w : scratch)
      if (!push(masks, w)) return false;
    for (size_t i = 0; i < index; ++i) {
      relation r{};
      if (!compare(scratch.data(), mask(i), r) || (r.crosses() && !exclude(literal, 2 * i)))
        return false;
    }
    for (size_t i = 0; i < required.count; ++i) {
      relation r{};
      if (!compare(scratch.data(), required.data + i * words, r)) return false;
      if ((r.crosses() || r.equal()) && !assign(literal + size_t(r.crosses()), ok)) return false;
    }
    for (size_t i = 0; i < forbidden.count; ++i) {
      relation r{};
      if (!compare(scratch.data(), forbidden.data + i * words, r) ||
          (r.equal() && !assign(literal + 1, ok))) return false;
    }
    return true;
  }

  bool assumptions(const buffer<uint64_t>* sites, size_t absent, bool& ok) noexcept {
    if (!sites) return true;
    for (auto id : *sites) {
      size_t literal{};
      if (!work.take() || !lookup(id, literal, ok) || !assign(literal + absent, ok)) return false;
    }
    return true;
  }

  bool build(const buffer<joint_pair>& selected, const buffer<uint8_t>& rejected, bool& ok) noexcept {
    if (!work.take(words) || !scratch.resize(words, err)) return false;
    for (size_t i = 0; i < selected.size(); ++i) {
      if (!work.take()) return false;
      const auto [a, b] = selected[i];
      if (rejected[i] > 15 || a == b)
        return fail(err, errc::invalid_graph, i, "invalid clause pair");
      size_t x{}, y{};
      if (!lookup(a, x, ok) || !lookup(b, y, ok)) return false;
      relation r{};
      if (!compare(mask(x / 2), mask(y / 2), r)) return false;
      for (unsigned j = 0; j < 4; ++j) {
        if (!(rejected[i] & (1u << j))) continue;
        ++result.clauses;
        const auto p = x + j / 2, q = y + j % 2;
        if ((j == 0 && r.crosses()) || p == (q ^ 1)) continue;
        if (!exclude(p, q) || !push(clauses, {p, q})) return false;
      }
    }
    return true;
  }

  // Failed literal test. If one side implies a contradiction, the other
  // side is compulsory in every surviving tree. This also discovers
  // implications involving clades absent from the original pair list.
  bool close(bool& ok) noexcept {
    const auto initial = trail.size();
    if (!propagate(0, ok)) return false;
    for (size_t i = 0; ok && i < vars.size(); ++i) {
      if (!work.take()) return false;
      if (vars[i].fact != unset) continue;
      for (size_t side = 0; side < 2; ++side) {
        const auto mark = trail.size(), literal = 2 * i + side;
        bool possible = true;
        if (!assign(literal, possible) || !propagate(mark, possible) || !undo(mark)) return false;
        if (possible) continue;
        if (!assign(literal ^ 1, ok) || !propagate(mark, ok)) return false;
        break;
      }
    }
    result.forced = trail.size() - initial;
    return true;
  }

  // A propagated clause is either already satisfied, or has both
  // variables unset. Split a most frequent unresolved variable.
  bool choose(size_t& pivot) noexcept {
    if (!work.take(vars.size()) || !work.take(clauses.size())) return false;
    for (auto& v : vars) v.degree = 0;
    size_t best{};
    for (const auto [x, y] : clauses) {
      auto& a = vars[x / 2];
      auto& b = vars[y / 2];
      if (a.fact != unset || b.fact != unset) continue;
      if (++a.degree > best) {
        best = a.degree;
        pivot = x / 2;
      }
      if (++b.degree > best) {
        best = b.degree;
        pivot = y / 2;
      }
    }
    return true;
  }

  bool count_leaf() noexcept {
    ++result.leaves;
    query.clear();
    if (!bans.resize(forbidden.count * words, err)) return false;
    for (const auto lit : trail) {
      auto& dest = lit % 2 ? bans : query;
      for (size_t w = 0; w < words; ++w)
        if (!push(dest, mask(lit / 2)[w])) return false;
    }
    const symbolic_masks banned{bans.data(), bans.size() / words};
    symbolic_result tree{memory};
    natural mass{};
    if (!symbolic(input.leaves, &required, 1, {query.data(), query.size() / words}, math,
                  memory, work, tree, err)) return false;
    if (tree.total.count && !residual_count(tree, banned, math, memory, work, mass, err)) return false;
    if (mass.count && visitor && !visitor->visit(visitor->ctx, tree, banned, mass)) return false;
    return math.add(result.count, mass, result.count) && math.retain(checkpoint, result.count);
  }

  // Iterative depth-first traversal. Siblings differ on one explicit
  // clade decision. Once no unresolved clause remains, all unassigned
  // coordinates are counted together by the ordinary residual counter.
  bool enumerate() noexcept {
    for (size_t i = 0; i < forbidden.count * words; ++i)
      if (!push(bans, forbidden.data[i])) return false;
    for (;;) {
      if (!work.take()) return false;
      size_t pivot = unset;
      if (!choose(pivot)) return false;
      if (pivot == unset) {
        if (!count_leaf()) return false;
      } else {
        ++result.splits;
        if (!push(stack, {trail.size(), 2 * pivot + 1})) return false;
        bool ok = true;
        const auto start = trail.size();
        if (!assign(2 * pivot, ok) || !propagate(start, ok)) return false;
        if (ok) continue;
      }
      for (;;) {
        if (stack.empty()) return work.take(0);
        const auto [mark, other] = stack[stack.size() - 1];
        stack.pop();
        bool ok = true;
        if (!undo(mark) || !assign(other, ok) || !propagate(mark, ok)) return false;
        if (ok) break;
      }
    }
  }
};
}  // namespace

bool clause_count(topology_bound_input input, symbolic_masks required, symbolic_masks forbidden,
                  const buffer<joint_pair>& selected, const buffer<uint8_t>& rejected, family_math& math,
                  memory_budget& memory, topology_bound_meter& work, clause_report& out, error& err,
                  const buffer<uint64_t>* need, const buffer<uint64_t>* avoid, const clause_visitor* visitor) noexcept {
  if (input.leaves < 2 || input.leaves > SIZE_MAX / 2 || (input.sites && !input.columns) ||
      selected.size() != rejected.size() || (visitor && !visitor->visit))
    return fail(err, errc::invalid_graph, selected.size(), "invalid clause inputs");
  counter c{input, required, forbidden, math, memory, work, err, visitor};
  const auto valid = [&](symbolic_masks rows) noexcept {
    return !rows.count || (rows.data && rows.count <= SIZE_MAX / sizeof(uint64_t) / c.words);
  };
  if (!valid(required) || !valid(forbidden))
    return fail(err, errc::invalid_graph, 0, "invalid clause mask extent");
  bool ok = true;
  if (!c.build(selected, rejected, ok) || !c.assumptions(need, 0, ok) || !c.assumptions(avoid, 1, ok) ||
      !c.close(ok) || (ok && !c.enumerate()) || !work.take(0)) return false;
  out = c.result;
  return true;
}

}  // namespace matsen::family
