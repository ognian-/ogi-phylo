#include "topology_family_symbolic.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::family {
namespace {

constexpr unsigned condition = 1u << 8;

struct clade {
  const uint64_t* mask;
  size_t size;
  unsigned sources;
};
struct block {
  size_t owner, size;
  bool joined;
};
struct local_region {
  const uint64_t* mask;
  size_t begin, count;
};

struct builder {
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  symbolic_result& out;
  error& err;
  buffer<uint64_t> full{memory, true}, order{memory, true};
  buffer<clade> rows{memory, true};
  buffer<block> blocks{memory, true};
  buffer<local_region> regions{memory, true};
  buffer<size_t> children{memory, true};
  buffer<natural> factors{memory, true};

  template <class T>
  bool push(buffer<T>& values, const T& value) noexcept {
    if (values.size() == values.capacity() && !work.take(values.size())) return false;
    return work.take() && values.push(value, err);
  }

  bool collect(symbolic_masks input, unsigned source) noexcept {
    if (input.count && !input.data) return fail(err, errc::invalid_graph, source, "missing refinement masks");
    if (input.count > SIZE_MAX / sizeof(uint64_t) / out.words)
      return fail(err, errc::overflow, source, "refinement input extent overflow");
    for (size_t i = 0; i < input.count; ++i) {
      if (!work.take(out.words)) return false;
      const auto* mask = input.data + i * out.words;
      if (mask[out.words - 1] & ~full[out.words - 1])
        return fail(err, errc::invalid_graph, i, "clade contains an unknown tip");
      size_t size{};
      for (size_t w = 0; w < out.words; ++w) size += size_t(__builtin_popcountll(mask[w]));
      if (source == condition && (size == 1 || size == out.tips)) continue;
      if (size < 2 || size == out.tips)
        return fail(err, errc::invalid_graph, i, "expected a proper nontrivial refinement clade");
      if (!push(rows, {mask, size, source})) return false;
    }
    return true;
  }

  // Integer mask order visits every strict subset first. Equal masks are
  // shared across inputs, so intersections select a union of constraints.
  bool prepare(const symbolic_masks* required, symbolic_masks query) noexcept {
    if (!work.take(out.words) || !full.resize(out.words, err)) return false;
    for (auto& word : full) word = UINT64_MAX;
    if (out.tips % 64) full[out.words - 1] = (uint64_t{1} << (out.tips % 64)) - 1;
    for (size_t i = 0; i < out.families; ++i)
      if (!collect(required[i], 1u << i)) return false;
    if (!collect(query, condition) || !push(rows, {full.data(), out.tips, condition - 1}) ||
        !work.take(rows.size()) || !order.resize(rows.size(), err))
      return false;
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    const auto compare = [](void* data, uint64_t a, uint64_t b, int& cmp) noexcept {
      auto& self = *static_cast<builder*>(data);
      for (size_t w = self.out.words; w-- > 0;) {
        if (!self.work.take()) return false;
        const auto x = self.rows[a].mask[w], y = self.rows[b].mask[w];
        cmp = x < y ? -1 : int(x != y);
        if (cmp) break;
      }
      return true;
    };
    const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<builder*>(data)->work.take();
    };
    if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, this, {this, swap}))
      return false;
    size_t kept{};
    for (const auto i : order) {
      int cmp{1};
      if (kept && !compare(this, order[kept - 1], i, cmp)) return false;
      if (cmp)
        order[kept++] = i;
      else
        rows[order[kept - 1]].sources |= rows[i].sources;
    }
    return order.resize(kept, err) && work.take(2 * out.tips - 1) && blocks.resize(2 * out.tips - 1, err) &&
           regions.reserve(out.tips - 1, err) && children.reserve(2 * out.tips - 2, err) &&
           factors.reserve(out.tips - 2, err);
  }

  // The current maximal blocks partition the tips. A new clade is compatible
  // exactly when the blocks it touches contain no extra tips. This also gives
  // its immediate children, in order of least tip rank, without a pair scan.
  bool hierarchy(unsigned active, bool& compatible) noexcept {
    compatible = false;
    regions.clear();
    children.clear();
    if (!work.take(out.tips)) return false;
    for (size_t i = 0; i < out.tips; ++i) blocks[i] = {i, 1, false};
    for (const auto i : order) {
      if (!work.take()) return false;
      const auto& row = rows[i];
      if (!(row.sources & active)) continue;
      const size_t id = out.tips + regions.size(), begin = children.size();
      if (id == blocks.size()) return true;
      size_t covered{};
      for (size_t w = 0; w < out.words; ++w) {
        if (!work.take()) return false;
        for (auto bits = row.mask[w]; bits; bits &= bits - 1) {
          if (!work.take()) return false;
          auto& owner = blocks[64 * w + size_t(__builtin_ctzll(bits))].owner;
          auto& child = blocks[owner];
          if (!child.joined) {
            covered += child.size;
            if (covered > row.size) return true;
            child.joined = true;
            if (!children.push(owner, err)) return false;
          }
          owner = id;
        }
      }
      if (covered != row.size || children.size() - begin < 2) return true;
      blocks[id] = {id, row.size, false};
      if (!regions.push({row.mask, begin, children.size() - begin}, err)) return false;
    }
    compatible = true;
    return true;
  }

  // A b-way node contributes (2b-3)!! labeled, non-plane rooted binary
  // resolutions. A balanced product limits storage of intermediate naturals.
  bool count(natural& result) noexcept {
    factors.clear();
    for (const auto& region : regions) {
      if (!work.take()) return false;
      for (size_t b = 3; b <= region.count; ++b) {
        natural odd{};
        if (!work.take() || !math.literal(2 * b - 3, odd) || !factors.push(odd, err)) return false;
      }
    }
    if (factors.empty()) return math.one(result);
    for (size_t n = factors.size(); n > 1; n = (n + 1) / 2) {
      size_t j{};
      for (size_t i = 0; i < n; i += 2) {
        if (!work.take()) return false;
        natural product = factors[i];
        if (i + 1 < n && !math.mul(factors[i], factors[i + 1], product)) return false;
        factors[j++] = product;
      }
    }
    result = factors[0];
    return true;
  }

  bool save(symbolic_member& member) noexcept {
    member.begin = out.regions.size();
    member.regions = regions.size();
    for (const auto& region : regions) {
      if (!push(out.regions, {out.children.size(), region.count})) return false;
      for (size_t i = 0; i < region.count; ++i) {
        const auto child = children[region.begin + i];
        if (!push(out.children, child < out.tips ? child : child + member.begin)) return false;
      }
      for (size_t w = 0; w < out.words; ++w)
        if (!push(out.masks, region.mask[w])) return false;
    }
    return true;
  }

  bool evaluate(bool conditioned) noexcept {
    const unsigned limit = 1u << out.families;
    for (size_t i = 0; i < out.families; ++i) {
      auto& member = out.members[i];
      const auto bit = 1u << i;
      bool valid{};
      if (!hierarchy(bit, valid)) return false;
      if (!valid) return fail(err, errc::invalid_graph, i, "crossing clades in refinement witness");
      if (conditioned && !hierarchy(bit | condition, valid)) return false;
      if (!valid) continue;
      if (!count(member.count) || !save(member) || !math.add(out.sum, member.count, out.sum)) return false;
      out.intersections[bit] = member.count;
    }

    // Drop redundant constraints from intersections, including equal witnesses.
    // If any immediate subintersection is empty, the whole intersection is empty.
    for (unsigned subset = 1; subset < limit; ++subset) {
      if (!(subset & (subset - 1))) continue;
      bool empty{};
      for (unsigned bits = subset; bits; bits &= bits - 1) {
        if (!work.take()) return false;
        if (!out.intersections[subset ^ (bits & -bits)].count) empty = true;
      }
      if (empty) continue;
      unsigned redundant = subset;
      for (const auto j : order) {
        if (!work.take()) return false;
        const unsigned flags = rows[j].sources;
        const unsigned selected = flags & subset;
        if (!(flags & condition) && !(selected & (selected - 1))) redundant &= ~selected;
        if (!redundant) break;
      }
      if (redundant) {
        out.intersections[subset] = out.intersections[subset ^ (redundant & -redundant)];
        continue;
      }
      bool valid{};
      if (!hierarchy(subset | condition, valid) || (valid && !count(out.intersections[subset]))) return false;
    }

    // Inclusion-exclusion by subset inversion. Each subtraction removes
    // displays that also belong to one additional member. All partial sums
    // stay nonnegative and fit within the pre-deduplication total.
    natural exact[256]{};
    for (unsigned s = 1; s < limit; ++s) exact[s] = out.intersections[s];
    for (unsigned bit = 1; bit < limit; bit <<= 1)
      for (unsigned s = 1; s < limit; ++s) {
        if (!work.take()) return false;
        if (!(s & bit) && exact[s | bit].count && !math.sub(exact[s], exact[s | bit], exact[s])) return false;
      }
    for (unsigned s = 1; s < limit; ++s)
      if (exact[s].count && !math.add(out.total, exact[s], out.total)) return false;
    return true;
  }
};

}  // namespace

bool symbolic(size_t tips, const symbolic_masks* required, size_t families, symbolic_masks query,
              family_math& math, memory_budget& memory, topology_bound_meter& work, symbolic_result& out,
              error& err) noexcept {
  if (tips < 2 || !required || !families || families > 8)
    return fail(err, errc::invalid_graph, families,
                "expected 1 to 8 refinement families and at least two tips");
  if (tips > SIZE_MAX / 2) return fail(err, errc::overflow, tips, "refinement hierarchy dimensions overflow");
  symbolic_result result{memory};
  result.tips = tips;
  result.families = families;
  result.words = 1 + (tips - 1) / 64;
  builder run{math, memory, work, result, err};
  if (!run.prepare(required, query) || !run.evaluate(query.count != 0)) return false;
  out = static_cast<symbolic_result&&>(result);
  return true;
}

}  // namespace matsen::family
