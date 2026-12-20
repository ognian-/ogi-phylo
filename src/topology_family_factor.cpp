#include "topology_family_factor.hpp"
#include "topology_family_grammar_query.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::family {
namespace {

using mask = __uint128_t;
constexpr size_t max_tips = 127;
// These limit speculative rewrites, never the number of named trees.
constexpr size_t max_depth = 3, max_slices = 32;

bool crossing(mask a, mask b) noexcept { return (a & b) && (a & ~b) && (b & ~a); }

struct event {
  mask key{};
  natural support{};
  size_t width{};  // Number of immediate blocks included.
};
struct atom {
  mask key{};
  size_t id{};
};
struct region {
  mask key{};
  size_t begin{}, arity{}, first{}, count{}, id{};
};
struct plan {
  buffer<region> regions;
  buffer<atom> units;
  buffer<event> options;
  explicit plan(memory_budget& m) noexcept : regions{m, true}, units{m, true}, options{m, true} {}
};

struct engine {
  const family_grammar& source;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  family_grammar result{memory};
  factor_report stats{};
  buffer<uint64_t> order{memory, true};
  bool implicit{};
  size_t attempts{};
  uint64_t required[2 * (max_depth + 1)]{};

  template <class T>
  bool push(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  mask key(size_t i) const noexcept {
    const auto* row = source.mask(i);
    return row[0] | (source.words == 2 ? mask(row[1]) << 64 : 0);
  }

  void require(size_t depth, mask m) noexcept {
    required[depth * source.words] = uint64_t(m);
    if (source.words == 2) required[depth * source.words + 1] = uint64_t(m >> 64);
  }

  bool prepare() noexcept {
    for (size_t i = source.tips; i < source.nodes.size(); ++i) {
      if (!work.take()) return false;
      const auto op = source.nodes[i].op;
      implicit |= op == grammar_op::refine;
      // A chain of CHOICE nodes visits one product for its named clade.
      if (op != grammar_op::choice && !push(order, uint64_t(i))) return false;
    }
    const auto compare = [](void* data, uint64_t a, uint64_t b, int& cmp) noexcept {
      auto& self = *static_cast<engine*>(data);
      const auto x = self.key(a), y = self.key(b);
      cmp = x < y ? -1 : int(x != y);
      return self.work.take();
    };
    const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<engine*>(data)->work.take();
    };
    return ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, this, {this, swap});
  }

  // With only binary products, compute every clade support in a single
  // reverse pass. Only feasible products propagate their outside context.
  bool transpose(const buffer<natural>& inside, buffer<natural>& outside) noexcept {
    const size_t n = source.nodes.size();
    if (!work.take(n) || !outside.resize(n, err) || !math.one(outside[n - 1])) return false;
    for (size_t i = n; i-- > source.tips;) {
      if (!work.take()) return false;
      if (!inside[i].count || !outside[i].count) continue;
      const auto [op, begin, count] = source.nodes[i];
      for (size_t j = 0; j < count; ++j) {
        const auto child = source.children[begin + j];
        natural value = outside[i];
        if (op == grammar_op::join &&
            !math.mul(value, inside[source.children[begin + 1 - j]], value))
          return false;
        if (!math.add(outside[child], value, outside[child])) return false;
      }
    }
    return true;
  }

  bool supports(size_t depth, natural& total, plan& p, buffer<event>& optional) noexcept {
    buffer<natural> inside{memory, true}, outside{memory, true};
    if (!grammar_count(source, {required, depth}, math, memory, work, inside, err)) return false;
    total = inside[inside.size() - 1];
    if (!total.count) return fail(err, errc::invalid_graph, depth, "empty grammar conditioning event");
    if (!implicit && !transpose(inside, outside)) return false;
    for (size_t i = 0; i < order.size();) {
      const auto m = key(order[i]);
      natural support{};
      do {
        if (!work.take()) return false;
        const auto id = order[i++];
        natural product{};
        if (!implicit && (!math.mul(inside[id], outside[id], product) ||
                          !math.add(support, product, support)))
          return false;
      } while (i < order.size() && key(order[i]) == m);
      if (implicit) {
        // A REFINE may also display this mask without an explicit node.
        // Count the event in the whole conditioned language instead of
        // just summing the products with that mask.
        require(depth, m);
        buffer<natural> counts{memory, true};
        if (!grammar_count(source, {required, depth + 1}, math, memory, work, counts, err)) return false;
        support = counts[counts.size() - 1];
      }
      if (!support.count) continue;
      int cmp{};
      if (!math.compare(support, total, cmp)) return false;
      if (cmp > 0) return fail(err, errc::invalid_graph, i, "clade support exceeds grammar size");
      if (!cmp) {
        if (!push(p.regions, {m})) return false;
      } else if (!push(optional, {m, support}))
        return false;
    }
    return true;
  }

  // The explicit product masks include every compulsory internal clade:
  // no proper union of two or more children is compulsory in a free
  // refinement. New conditioning masks also come from this same list.
  bool hierarchy(plan& p) noexcept {
    atom frontier[max_tips]{};
    size_t available = source.tips;
    if (!work.take(available)) return false;
    for (size_t i = 0; i < available; ++i) frontier[i] = {mask{1} << i, i};
    for (size_t i = 0; i < p.regions.size(); ++i) {
      auto& r = p.regions[i];
      r.begin = p.units.size();
      if (!work.take(available)) return false;
      size_t next{};
      for (size_t j = 0; j < available; ++j) {
        const auto child = frontier[j];
        if (!(r.key & child.key)) {
          frontier[next++] = child;
          continue;
        }
        if (child.key & ~r.key) return fail(err, errc::invalid_graph, i, "crossing grammar consensus");
        if (!push(p.units, child)) return false;
      }
      r.arity = p.units.size() - r.begin;
      if (r.arity < 2) return fail(err, errc::invalid_graph, i, "invalid grammar consensus");
      if (r.arity > stats.max_arity) stats.max_arity = r.arity;
      frontier[next++] = {r.key, source.tips + i};
      available = next;
    }
    return (available == 1 && !p.regions.empty()) ||
           fail(err, errc::invalid_graph, available, "incomplete grammar consensus");
  }

  // Only test products up to the exact input count. In particular a
  // loose consensus must not consume extra count limbs or wrap around.
  bool add(natural a, natural b, natural total, natural& value, bool& over) noexcept {
    natural room{};
    int cmp{};
    if (!math.sub(total, a, room) || !math.compare(b, room, cmp)) return false;
    over = cmp > 0;
    return over || math.add(a, b, value);
  }

  bool refine(size_t n, natural total, natural& value, bool& over) noexcept {
    for (size_t i = 3; i <= n && !over; ++i) {
      // Multiply by 2i-3 by bounded doubling. This also handles a total
      // already at the caller's limb cap.
      natural term = value;
      value = {};
      for (size_t k = 2 * i - 3; k && !over; k >>= 1) {
        if ((k & 1) && !add(value, term, total, value, over)) return false;
        if (k > 1 && !over && !add(term, term, total, term, over)) return false;
      }
    }
    return true;
  }

  // This product is a superset: any choice of one local refinement in
  // every region is allowed. Equality of finite counts proves that the
  // input actually contains all combinations, including all dependencies.
  bool complete(const plan& p, natural total, bool& exact) noexcept {
    natural value{};
    if (!math.one(value)) return false;
    bool over{};
    for (const auto& r : p.regions) {
      if (!work.take()) return false;
      if (!r.count || (r.arity == 3 && r.count == 3)) {
        if (!refine(r.arity, total, value, over)) return false;
      } else {
        natural sum{};
        for (size_t j = 0; j < r.count && !over; ++j) {
          const auto k = p.options[r.first + j].width;
          natural branch = value;
          if (!refine(k, total, branch, over) ||
              (!over && !refine(r.arity - k + 1, total, branch, over)) ||
              (!over && !add(sum, branch, total, sum, over)))
            return false;
        }
        value = sum;
      }
      if (over) return true;
    }
    int cmp{};
    if (!math.compare(value, total, cmp)) return false;
    exact = !cmp;
    return cmp >= 0 || fail(err, errc::invalid_graph, 0, "grammar relaxation misses trees");
  }

  // Search for an exhaustive family of mutually crossing clades. Start
  // with the most frequent alternatives. A missed cover only loses a
  // possible compression: acceptance always requires the exact sum.
  bool cover(plan& p, region& r, const buffer<event>& optional, natural total) noexcept {
    buffer<event> candidates{memory, true};
    for (auto e : optional) {
      if (!work.take()) return false;
      if (e.key & ~r.key) continue;
      if (!work.take(r.arity)) return false;
      mask covered{};
      for (size_t j = 0; j < r.arity; ++j) {
        const auto child = p.units[r.begin + j].key;
        if (!(child & ~e.key)) {
          covered |= child;
          ++e.width;
        }
      }
      if (covered == e.key && e.width >= 2 && !push(candidates, e)) return false;
    }
    if (candidates.size() < 2) return true;
    r.first = p.options.size();
    natural sum{};
    for (;;) {
      size_t best = candidates.size();
      for (size_t j = 0; j < candidates.size(); ++j) {
        if (!work.take()) return false;
        auto& e = candidates[j];
        if (!e.width) continue;
        if (r.count && !crossing(p.options[p.options.size() - 1].key, e.key)) {
          e.width = 0;
          continue;
        }
        int cmp{};
        if (best != candidates.size() && !math.compare(e.support, candidates[best].support, cmp)) return false;
        if (best == candidates.size() || cmp > 0) best = j;
      }
      if (best == candidates.size()) {
        r.count = 0;
        return p.options.resize(r.first, err);
      }
      const auto& chosen = candidates[best];
      if (!push(p.options, chosen) || !math.add(sum, chosen.support, sum)) return false;
      ++r.count;
      int cmp{};
      if (!math.compare(sum, total, cmp)) return false;
      if (!cmp) return true;
      if (cmp > 0) return fail(err, errc::invalid_graph, r.first, "crossing supports exceed grammar count");
    }
  }

  // Intern identical subproducts so that conditioning a local choice
  // shares unaffected regions across alternatives.
  bool emit(grammar_op op, mask m, const size_t* children, size_t count, size_t& id) noexcept {
    for (size_t i = result.tips; i < result.nodes.size(); ++i) {
      if (!work.take()) return false;
      const auto& node = result.nodes[i];
      if (node.op != op || node.count != count) continue;
      if (!work.take(count)) return false;
      if (!__builtin_memcmp(result.children.data() + node.begin, children, count * sizeof(size_t))) {
        id = i;
        return true;
      }
    }
    id = result.nodes.size();
    if (!push(result.nodes, {op, result.children.size(), count}) || !push(result.masks, uint64_t(m)) ||
        (result.words == 2 && !push(result.masks, uint64_t(m >> 64))))
      return false;
    for (size_t i = 0; i < count; ++i)
      if (!push(result.children, children[i])) return false;
    return true;
  }

  bool product(mask m, const size_t* children, size_t n, size_t& id) noexcept {
    return emit(n == 2 ? grammar_op::join : grammar_op::refine, m, children, n, id);
  }

  bool build(plan& p, size_t& root) noexcept {
    buffer<size_t> branches{memory, true};
    size_t inner[max_tips]{}, outer[max_tips]{};
    for (auto& r : p.regions) {
      if (!work.take(r.arity)) return false;
      for (size_t j = 0; j < r.arity; ++j) {
        auto& child = p.units[r.begin + j];
        if (child.id >= source.tips) child.id = p.regions[child.id - source.tips].id;
        outer[j] = child.id;
      }
      if (!r.count || (r.arity == 3 && r.count == 3)) {
        if (!product(r.key, outer, r.arity, r.id)) return false;
        continue;
      }
      ++stats.covers;
      branches.clear();
      for (size_t i = 0; i < r.count; ++i) {
        const auto m = p.options[r.first + i].key;
        if (!work.take(r.arity)) return false;
        size_t in{}, out{}, branch{};
        for (size_t j = 0; j < r.arity; ++j) {
          const auto& child = p.units[r.begin + j];
          if (child.key & m)
            inner[in++] = child.id;
          else
            outer[out++] = child.id;
        }
        if (!product(m, inner, in, outer[out]) || !product(r.key, outer, out + 1, branch) ||
            !push(branches, branch))
          return false;
      }
      if (!emit(grammar_op::choice, r.key, branches.data(), branches.size(), r.id)) return false;
    }
    root = p.regions[p.regions.size() - 1].id;
    return true;
  }

  // Count one conditional slice. If the consensus is loose, constrain
  // its regions by exhaustive crossing covers. A full three-way choice
  // does not shrink a single region, but can reveal correlations.
  bool analyze(size_t depth, plan& p, bool& exact, size_t& split) noexcept {
    natural total{};
    buffer<event> optional{memory, true};
    if (!supports(depth, total, p, optional) || !hierarchy(p) || !complete(p, total, exact)) return false;
    if (exact) return true;
    size_t balanced = SIZE_MAX;
    for (size_t i = 0; i < p.regions.size(); ++i) {
      if (!work.take()) return false;
      auto& r = p.regions[i];
      if (r.arity < 3) continue;
      if (!cover(p, r, optional, total)) return false;
      if (!r.count) continue;
      bool unequal{};
      for (size_t j = 1; j < r.count; ++j) {
        int cmp{};
        if (!math.compare(p.options[r.first].support, p.options[r.first + j].support, cmp)) return false;
        unequal |= cmp != 0;
      }
      if (unequal && (split == SIZE_MAX || r.count < p.regions[split].count)) split = i;
      if (balanced == SIZE_MAX || r.count < p.regions[balanced].count) balanced = i;
    }
    if (split == SIZE_MAX) split = balanced;
    return complete(p, total, exact);
  }

  // Bounded speculative conditioning. Exhaustive disjoint events permit
  // a separate consensus per branch. No binary resolutions are generated.
  // If a slice resists factoring, discard the attempt and retain the
  // entire original grammar, with every dependency intact.
  bool slice(size_t depth, size_t& root, bool& success) noexcept {
    const auto mark = math.checkpoint();
    ++attempts;
    plan p{memory};
    bool exact{};
    size_t split = SIZE_MAX;
    if (!analyze(depth, p, exact, split) || !math.rewind(mark)) return false;
    if (exact) {
      success = true;
      return build(p, root);
    }
    if (split == SIZE_MAX || depth == max_depth || p.regions[split].count > max_slices - attempts)
      return true;
    const auto& r = p.regions[split];
    buffer<size_t> branches{memory, true};
    for (size_t i = 0; i < r.count; ++i) {
      if (attempts == max_slices) return true;
      require(depth, p.options[r.first + i].key);
      bool done{};
      size_t branch{};
      if (!slice(depth + 1, branch, done)) return false;
      if (!done) return true;
      if (!push(branches, branch)) return false;
    }
    ++stats.covers;
    ++stats.splits;
    success = true;
    return emit(grammar_op::choice, key(source.nodes.size() - 1), branches.data(), branches.size(), root);
  }

  template <class T>
  bool copy(const buffer<T>& src, buffer<T>& dst) noexcept {
    dst.clear();
    if (!work.take(src.size()) || !dst.resize(src.size(), err)) return false;
    for (size_t i = 0; i < src.size(); ++i) dst[i] = src[i];
    return true;
  }

  bool run() noexcept {
    if (source.tips < 2 || source.tips > max_tips)
      return fail(err, errc::unsupported, source.tips, "grammar factoring supports 2 to 127 tips");
    if (source.words != (source.tips + 63) / 64 || source.nodes.size() <= source.tips ||
        source.nodes.size() > SIZE_MAX / source.words ||
        source.masks.size() != source.nodes.size() * source.words)
      return fail(err, errc::invalid_graph, source.tips, "invalid grammar factoring dimensions");
    result.tips = source.tips;
    result.words = source.words;
    if (!prepare()) return false;
    for (size_t i = 0; i < source.tips; ++i) {
      size_t id{};
      if (!emit(grammar_op::leaf, mask{1} << i, nullptr, 0, id)) return false;
    }
    bool success{};
    size_t root{};
    if (!slice(0, root, success)) return false;
    if (success && root + 1 != result.nodes.size())
      return fail(err, errc::invalid_graph, root, "misplaced factored grammar root");
    // Conditioning can duplicate more context than refinement saves.
    // Keep the original program if the combined footprint would grow.
    uint64_t before{}, after{};
    if (!checked_add(source.nodes.size(), source.children.size(), before) ||
        !checked_add(result.nodes.size(), result.children.size(), after))
      return fail(err, errc::overflow, root, "grammar size overflows");
    if (!success || after > before) {
      stats = {stats.max_arity, 0, 0, 1};
      if (!copy(source.nodes, result.nodes) || !copy(source.children, result.children) ||
          !copy(source.masks, result.masks))
        return false;
    }
    return work.take(0);
  }
};

}  // namespace

bool factor_grammar(const family_grammar& source, family_math& math, memory_budget& memory,
                    topology_bound_meter& work, family_grammar& out, factor_report& report,
                    error& err) noexcept {
  engine run{source, math, memory, work, err};
  if (!run.run()) return false;
  out = static_cast<family_grammar&&>(run.result);
  report = run.stats;
  return true;
}

}  // namespace matsen::family
