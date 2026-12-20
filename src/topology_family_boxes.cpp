#include "topology_family_boxes.hpp"

#include "topology_family_residual.hpp"

namespace matsen::larch3::family_commands {
namespace {

template <class T>
bool append(buffer<T>& out, const T& value, topology_bound_meter& work, error& err) noexcept {
  return work.take() && (out.size() < out.capacity() || work.take(out.size())) && out.push(value, err);
}

bool copy_mask(buffer<uint64_t>& out, const uint64_t* key, size_t words,
               topology_bound_meter& work, error& err) noexcept {
  for (size_t w = 0; w < words; ++w)
    if (!append(out, key[w], work, err)) return false;
  return true;
}

}  // namespace

bool joint_pairs::add(size_t seed, const uint64_t* x, bool yes_x, const uint64_t* y, bool yes_y,
                      topology_bound_meter& work, error& err) noexcept {
  if (!words || words > SIZE_MAX / sizeof(uint64_t) || !x || !y || masks.size() % words)
    return fail(err, errc::invalid_graph, seed, "invalid rejected pair dimensions");

  // Intern by the entire mask. Coordinates, state names and menu positions
  // can change between rounds. Resolve both offsets before growing the pool.
  if (!work.take(words)) return false;
  const auto bytes = words * sizeof(uint64_t);
  const bool same = !__builtin_memcmp(x, y, bytes);
  if (same && yes_x != yes_y) return true;  // This joint answer is already impossible.
  const auto mark = masks.size();
  size_t a = mark, b = mark;
  for (size_t i = 0; i < mark && (a == mark || b == mark); i += words) {
    if (!work.take(words) || !work.take(words)) return false;
    if (!__builtin_memcmp(masks.data() + i, x, bytes)) a = i;
    if (!__builtin_memcmp(masks.data() + i, y, bytes)) b = i;
  }
  if (a == mark && !copy_mask(masks, x, words, work, err)) {
    masks.resize(mark, err);
    return false;
  }
  if (b == mark && !same) {
    b = masks.size();
    if (!copy_mask(masks, y, words, work, err)) {
      masks.resize(mark, err);
      return false;
    }
  }
  const pair row = a <= b ? pair{seed, a, b, yes_x, yes_y} : pair{seed, b, a, yes_y, yes_x};
  if (mark == masks.size()) {
    for (const auto& old : rows) {
      if (!work.take()) return false;
      if (old.seed == seed && old.x == row.x && old.y == row.y &&
          old.yes_x == row.yes_x && old.yes_y == row.yes_y) return true;
    }
  }
  if (append(rows, row, work, err)) return true;
  masks.resize(mark, err);
  return false;
}

namespace {

// Truth values: 1 present, -1 absent, 0 undecided. An implied absence
// from crossing a requirement is temporary and does not add a ban.
struct variable {
  const uint64_t* mask;
  int inherited{}, assigned{}, known{}, forced{};
  size_t degree{};
};
struct clause {
  size_t a, b;
  int x, y;  // Rejected values, so at least one must be inverted.
};
struct frame {
  size_t mark, pivot;
};

struct partition {
  run& job;
  size_t tips, seed;
  const joint_pairs& pairs;
  family_math& totals;
  adaptive_inputs& boxes;
  const size_t words{pairs.words};
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math scratch{memory, work, job.opts.max_limbs, 0, err};
  buffer<uint64_t> required{memory, true}, forbidden{memory, true};
  buffer<variable> vars{memory, true};
  buffer<clause> constraints{memory, true};
  buffer<size_t> order{memory, true}, trail{memory, true};
  buffer<frame> stack{memory, true};
  bool impossible{};

  bool invalid(const char* reason) noexcept { return fail(err, errc::invalid_graph, seed, reason); }

  bool validate(const uint64_t* mask) noexcept {
    if (!work.take(words)) return false;
    size_t size{};
    for (size_t w = 0; w < words; ++w) size += __builtin_popcountll(mask[w]);
    return (size > 1 && size < tips && (!(tips % 64) || !(mask[words - 1] >> (tips % 64)))) ||
           invalid("expected proper pair clade");
  }

  static bool crosses(const uint64_t* x, const uint64_t* y, size_t n) noexcept {
    uint64_t both{}, only_x{}, only_y{};
    for (size_t w = 0; w < n; ++w) {
      both |= x[w] & y[w];
      only_x |= x[w] & ~y[w];
      only_y |= y[w] & ~x[w];
    }
    return both && only_x && only_y;
  }

  // Check a key against the inherited masks. When copying the parents,
  // keep their original order and skip duplicates on the same side.
  bool inherited(const uint64_t* key, int& value, bool crossing = true) noexcept {
    for (size_t j = 0; j < required.size(); j += words) {
      if (!work.take(words)) return false;
      const auto* other = required.data() + j;
      if (!__builtin_memcmp(key, other, words * sizeof(uint64_t))) {
        value = 1;
        return true;
      }
      if (crossing) {
        if (!work.take(words)) return false;
        if (crosses(key, other, words)) {
          value = -1;
          return true;
        }
      }
    }
    for (size_t j = 0; j < forbidden.size(); j += words) {
      if (!work.take(words)) return false;
      if (!__builtin_memcmp(key, forbidden.data() + j, words * sizeof(uint64_t))) {
        value = -1;
        return true;
      }
    }
    return true;
  }

  bool load(symbolic_masks rows, int side) noexcept {
    if (rows.count && (!rows.data || rows.count > SIZE_MAX / sizeof(uint64_t) / words))
      return invalid("invalid pair family extent");
    for (size_t i = 0; i < rows.count; ++i) {
      const auto* key = rows.data + i * words;
      int value{};
      if (!validate(key) || !inherited(key, value, side > 0)) return false;
      if (value == -side) impossible = true;
      if (!value && !copy_mask(side > 0 ? required : forbidden, key, words, work, err)) return false;
    }
    return true;
  }

  // Store a separate index permutation in increasing unsigned mask order.
  // This breaks equal-degree ties and orders each leaf's added masks.
  bool lookup(size_t offset, size_t& id) noexcept {
    if (offset >= pairs.masks.size() || offset % words) return invalid("invalid pair mask offset");
    const auto* key = pairs.masks.data() + offset;
    size_t pos = 0;
    for (; pos < order.size(); ++pos) {
      if (!work.take(words)) return false;
      const auto* other = vars[order[pos]].mask;
      size_t w = words;
      while (w && key[w - 1] == other[w - 1]) --w;
      if (!w) {
        id = order[pos];
        return true;
      }
      if (key[w - 1] < other[w - 1]) break;
    }
    variable fresh{key};
    id = vars.size();
    if (!validate(key) || !inherited(key, fresh.inherited) || !append(vars, fresh, work, err) ||
        !work.take(order.size() - pos) || !append(order, id, work, err)) return false;
    for (size_t i = order.size() - 1; i > pos; --i) order[i] = order[i - 1];
    order[pos] = id;
    return true;
  }

  bool assign(size_t id, int value) noexcept {
    vars[id].assigned = value;
    return append(trail, id, work, err);
  }

  // Propagate units in simultaneous batches. A freshly required clade
  // may settle other clauses by crossing on the next pass. Retain the
  // explicit assignments from this pass on both sides of the hierarchy.
  bool simplify(bool& conflict, size_t& pivot) noexcept {
    for (;;) {
      if (!work.take(vars.size())) return false;
      for (auto& v : vars) {
        v.degree = 0;
        v.forced = 0;
        v.known = v.assigned ? v.assigned : v.inherited;
        if (v.known < 0) continue;
        for (auto i : trail) {
          if (!work.take()) return false;
          if (vars[i].assigned < 0 || &v == &vars[i]) continue;
          if (!work.take(words)) return false;
          if (crosses(v.mask, vars[i].mask, words)) {
            if (v.known > 0) {
              conflict = true;
              return true;
            }
            v.known = -1;
            break;
          }
        }
      }
      bool units = false;
      for (const auto& c : constraints) {
        if (!work.take()) return false;
        auto& a = vars[c.a];
        auto& b = vars[c.b];
        if (a.known == -c.x || b.known == -c.y) continue;
        if (a.known && b.known) {
          conflict = true;
          return true;
        }
        if (a.known || b.known || c.a == c.b) {
          auto& v = a.known ? b : a;
          const auto value = a.known ? -c.y : -c.x;
          if (v.forced && v.forced != value) {
            conflict = true;
            return true;
          }
          v.forced = value;
          units = true;
        } else {
          ++a.degree;
          ++b.degree;
        }
      }
      pivot = SIZE_MAX;
      if (!work.take(order.size())) return false;
      for (auto id : order) {
        const auto& v = vars[id];
        if (units) {
          if (v.forced && !assign(id, v.forced)) return false;
        } else if (v.degree && (pivot == SIZE_MAX || v.degree > vars[pivot].degree)) pivot = id;
      }
      if (!units) return true;
    }
  }

  bool emit() noexcept {
    const auto kept = required.size(), denied = forbidden.size();
    if (!work.take(order.size())) return false;
    for (auto id : order) {
      const auto& v = vars[id];
      if (v.assigned &&
          !copy_mask(v.assigned > 0 ? required : forbidden, v.mask, words, work, err)) return false;
    }
    const symbolic_masks need{required.data(), required.size() / words};
    const symbolic_masks ban{forbidden.data(), forbidden.size() / words};
    symbolic_result tree{memory};
    natural amount{}, saved{};
    if (!scratch.rewind(0) || !symbolic(tips, &need, 1, {}, scratch, memory, work, tree, err) ||
        !residual_count(tree, ban, scratch, memory, work, amount, err)) return false;
    if (amount.count && (!totals.import_count(scratch, amount, saved) ||
                         !boxes.save(seed, words, need, ban, saved, work, err))) return false;
    return required.resize(kept, err) && forbidden.resize(denied, err);
  }

  bool solve(symbolic_masks need, symbolic_masks ban) noexcept {
    if (tips < 2 || tips > SIZE_MAX / 2 || words != (tips - 1) / 64 + 1 || pairs.masks.size() % words)
      return invalid("invalid pair partition dimensions");
    if (!load(need, 1) || !load(ban, -1)) return false;
    if (impossible) return true;
    for (const auto& row : pairs.rows) {
      if (!work.take()) return false;
      if (row.seed != seed || (row.x == row.y && row.yes_x != row.yes_y)) continue;
      clause c{0, 0, row.yes_x ? 1 : -1, row.yes_y ? 1 : -1};
      if (!lookup(row.x, c.a) || !lookup(row.y, c.b) || !append(constraints, c, work, err)) return false;
    }
    // Explicit depth-first stack. Visit presence first, then undo to the
    // branch point and try absence. Each pivot fixes a new variable.
    for (;;) {
      bool conflict{};
      size_t pivot{};
      if (!work.take() || !simplify(conflict, pivot)) return false;
      if (!conflict && pivot != SIZE_MAX) {
        if (!append(stack, frame{trail.size(), pivot}, work, err) || !assign(pivot, 1)) return false;
        continue;
      }
      if (!conflict && !emit()) return false;
      if (stack.empty()) return work.take(0);
      const auto next = stack[stack.size() - 1];
      stack.pop();
      if (!work.take(trail.size() - next.mark)) return false;
      while (trail.size() > next.mark) {
        vars[trail[trail.size() - 1]].assigned = 0;
        trail.pop();
      }
      if (!assign(next.pivot, -1)) return false;
    }
  }
};

}  // namespace

bool split_boxes(run& job, size_t tips, size_t seed, symbolic_masks required, symbolic_masks forbidden,
                 const joint_pairs& pairs, family_math& totals, adaptive_inputs& boxes) noexcept {
  const auto roots = boxes.roots.size(), masks = boxes.masks.size();
  partition p{job, tips, seed, pairs, totals, boxes};
  if (p.solve(required, forbidden)) return true;
  boxes.roots.resize(roots, job.err);
  boxes.masks.resize(masks, job.err);
  return false;
}

}  // namespace matsen::larch3::family_commands
