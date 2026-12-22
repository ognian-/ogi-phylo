#pragma once
#include "topology_family_exact_marks.hpp"

namespace matsen::larch3::family_commands::marked_splits::mixed {

// Cumulative binary costs on a required hierarchy plus at most two
// selected splits. A score above 'last' never decreases under Fitch.
constexpr size_t last = 4, vertices = 6;
struct coloring { uint64_t red{}, blue{}; size_t site{}; };
struct rates { size_t site{}, threshold{}; natural mass[3]{}; bool restricted{}; };
struct shape {
  uint64_t free[vertices]{};
  uint8_t parent[vertices]{};
  size_t count{};
  uint64_t single{}, pair{};
};

// Sort the required clades (including the root) by containment. The
// selected split sides have already been oriented away from the stem.
inline bool refine(const uint64_t* required, size_t count, uint64_t x, uint64_t y,
                   shape& out) noexcept {
  if (!count || count + bool(x) + bool(y) > vertices || (y && !x)) return false;
  uint64_t sides[vertices]{};
  out.count = count + bool(x) + bool(y);
  for (size_t i = 0; i < out.count; ++i) {
    const auto side = i < count ? required[i] : i == count ? x : y;
    if (pop(side) < 2) return false;
    size_t j = i;
    while (j && before({side}, {sides[j - 1]})) {
      sides[j] = sides[j-1];
      --j;
    }
    sides[j] = side;
  }
  for (size_t i = 0; i < out.count; ++i) {
    out.free[i] = sides[i];
    out.parent[i] = 0;
  }
  for (size_t i = 0; i + 1 < out.count; ++i) {
    const auto side = sides[i];
    size_t j = i + 1;
    while (j < out.count && !(side & sides[j])) ++j;
    if (j == out.count || side == sides[j] || (out.free[j] & side) != side) return false;
    out.parent[i] = uint8_t(j);
    out.free[j] ^= side;
  }
  return true;
}

// For prefix h, each eligible tree with w marks needs max(0,K+h-w)
// memberships. Count each membership C(w,r) times and spend the resulting
// raw moment budget on the least expensive trees first. Prices need not
// increase with w. Trees having fewer than r marks cost zero in this test.
inline bool weighted_capacity(run& job, family_math& math, const polynomial& hist,
                              const exception* events, size_t count, uint64_t estimate,
                              uint64_t ceiling, size_t order, natural& best,
                              size_t& selected, size_t& prefix) noexcept {
  if (order < 1 || order > 11 || hist.degree > max_degree || count > UINT64_MAX - estimate)
    return fail(job.err, errc::invalid_graph, count, "invalid mixed capacity dimensions");
  if (!job.work.take(count)) return false;
  for (size_t j = 1; j < count; ++j) {
    int cmp{};
    if (!math.compare(events[j-1].ways, events[j].ways, cmp)) return false;
    if (cmp > 0) return fail(job.err, errc::invalid_graph, j, "unsorted mixed moments");
  }
  const uint64_t floor = estimate > ceiling ? estimate - ceiling : 0;
  natural budget{};
  for (size_t h = 1; h <= count && best.count; ++h) {
    if (!math.add(budget, events[h-1].ways, budget) || !job.work.take(hist.degree+1)) return false;
    const auto target = estimate+h > ceiling ? estimate+h-ceiling : 0;
    struct price { uint64_t cost; natural mass; };
    price sorted[max_degree+1]{};
    size_t n{};
    for (size_t w = floor; w <= hist.degree; ++w) {
      if (!hist.c[w].count) continue;
      const uint64_t need = target > w ? target - w : 0;
      const uint64_t square = w*(w-1)/2, cube = w*(w-1)*(w-2)/6;
      // Policy 7 is the fourth factorial moment, policies 8..11
      // add it to the third with weights 1,16,256,4096 respectively.
      const uint64_t fourth = w < 4 ? 0 : cube*(w-3)/4;
      const uint64_t times = order == 1 ? w : order == 2 ? square :
                             order == 7 ? fourth : order >= 8 ? cube + (fourth << (4*(order-8))) :
                             cube + (order <= 3 ? 0 : order == 4 ? 1 : order == 5 ? 4 : 16)*square;
      if (times && need > UINT64_MAX / times)
        return fail(job.err, errc::overflow, w, "mixed capacity price");
      const auto cost = need * times;
      size_t j = n;
      while (j && sorted[j-1].cost > cost) {
        sorted[j] = sorted[j-1];
        --j;
      }
      if (!job.work.take(n-j)) return false;
      sorted[j] = {cost, hist.c[w]};
      ++n;
    }
    natural available = budget, value{};
    int cmp{};
    for (size_t i = 0; i < n; ++i) {
      const auto& row = sorted[i];
      if (row.cost) {
        natural scale{}, cost{};
        if (!math.literal(row.cost, scale) || !math.mul(row.mass, scale, cost) ||
            !math.compare(cost, available, cmp)) return false;
        if (cmp > 0) {
          natural partial{};
          if (!math.floor_divide(available, row.cost, partial) ||
              !math.add(value, partial, value)) return false;
          break;
        }
        if (!math.sub(available, cost, available)) return false;
      }
      if (!math.add(value, row.mass, value)) return false;
      if (!math.compare(value, best, cmp)) return false;
      if (cmp >= 0) break;
    }
    if (!math.compare(value, best, cmp)) return false;
    if (cmp < 0) { best = value; selected = order; prefix = h; }
  }
  return true;
}

// The hot loop computes millions of small histograms. Keep checked words
// inline to avoid retaining every intermediate in a growing integer arena.
// F(63) times a pair multiplicity fits in eight 64-bit words. Both the
// local bound and the job's limb limit are enforced. No saturation.
struct number {
  uint64_t limb[8]{};
  size_t n{};
};
struct distribution { number c[3][last+1]{}; bool ready{}; };
struct cumulative { number c[last - 1]{}; };

struct engine {
  run& job;
  struct entry { __uint128_t key{}; cumulative data{}; };
  static constexpr size_t slots = 1 << 18;
  buffer<distribution> bank{job.memory, true};
  buffer<entry> memo{job.memory, true};

  bool overflow() noexcept {
    return fail(job.err, errc::resource_limit, job.opts.max_limbs, "mixed count limb limit");
  }
  bool valid(const number& value) noexcept {
    return !value.n || 2 * value.n - (value.limb[value.n-1] <= UINT32_MAX) <= job.opts.max_limbs ||
           overflow();
  }
  bool init() noexcept {
    return !bank.empty() || (job.work.take(slots + 4096) && bank.resize(4096, job.err) &&
                             memo.resize(slots, job.err));
  }
  static number literal(uint64_t word) noexcept { return number{{word}, size_t(word != 0)}; }
  bool write(const number& x, family_math& math, natural& out) noexcept {
    out = {};
    natural shift{};
    if (!math.literal(uint64_t{1} << 32, shift)) return false;
    for (size_t i = x.n * 2; i; --i) {
      natural piece{};
      const auto w = uint32_t(x.limb[(i-1)/2] >> (32 * ((i-1) % 2)));
      if (!math.literal(w, piece) || !math.mul(out, shift, out) ||
          !math.add(out, piece, out)) return false;
    }
    return true;
  }
  // out += a*b. Neither operand aliases the destination.
  bool add_product(number& out, const number& a, const number& b) noexcept {
    if (!a.n || !b.n) return true;
    if (!job.work.take(a.n * (b.n + 1))) return false;
    if (a.n + b.n > 9) return overflow();
    for (size_t i = 0; i < a.n; ++i) {
      __uint128_t carry{};
      for (size_t j = 0; j < b.n; ++j) {
        carry += __uint128_t(a.limb[i]) * b.limb[j] + out.limb[i+j];
        out.limb[i+j] = uint64_t(carry);
        carry >>= 64;
      }
      size_t k = i + b.n;
      if (out.n < k && out.limb[k-1]) out.n = k;
      while (carry) {
        if (k >= 8) return overflow();
        carry += out.limb[k];
        out.limb[k++] = uint64_t(carry);
        carry >>= 64;
      }
      if (out.n < k && out.limb[k-1]) out.n = k;
    }
    return valid(out);
  }
  bool scale(number& value, uint64_t k) noexcept {
    if (!value.n || k == 1) return true;
    if (!job.work.take(value.n)) return false;
    __uint128_t carry{};
    for (size_t i = 0; i < value.n; ++i) {
      carry += __uint128_t(value.limb[i]) * k;
      value.limb[i] = uint64_t(carry);
      carry >>= 64;
    }
    if (carry) {
      if (value.n == 8) return overflow();
      value.limb[value.n++] = uint64_t(carry);
    }
    return valid(value);
  }

  // Distinguish one red terminal on the left of the unordered split.
  // Cache every named binary mask/score table by its two color counts.
  const distribution* binary(size_t a, size_t b) noexcept {
    if (a + b > 63) return nullptr;
    auto& out = bank[64 * a + b];
    if (out.ready) return &out;
    if (!a || !b) {
      auto& c = out.c[a ? 0 : b ? 1 : 2][0];
      c = literal(1);
      for (size_t j = 2; j <= a+b; ++j)
        if (!scale(c, 2*j-3)) return nullptr;
    } else {
      for (size_t i = 1; i <= a; ++i) for (size_t j = 0; j <= b; ++j) {
        if (i == a && j == b) continue;
        const auto* l = binary(i, j);
        if (!l) return nullptr;
        const auto* r = binary(a-i, b-j);
        if (!r || !job.work.take(9*(last+1)*(last+1) + a+b)) return nullptr;
        // Vandermonde's identity bounds this product by C(a+b-1,i+j-1).
        const auto ways = binomial(a-1, i-1) * binomial(b, j);
        for (size_t u = 1; u <= 3; ++u) for (size_t p = 0; p <= last; ++p) {
          auto left = l->c[u-1][p];
          if (!left.n) continue;
          if (!scale(left, ways)) return nullptr;
          for (size_t v = 1; v <= 3; ++v) {
            const auto joined = u & v ? u & v : u | v;
            for (size_t q = 0; p+q+!(u&v) <= last; ++q)
              if (!add_product(out.c[joined - 1][p+q+!(u&v)], left, r->c[v-1][q])) return nullptr;
          }
        }
      }
    }
    out.ready = true;
    return &out;
  }

  // Each nested child is one labelled terminal with an inherited Fitch
  // message. Drop its mask only when ambiguous, keep its internal score.
  bool attach(distribution& out, const distribution* const* children, size_t left,
              size_t degree, size_t a, size_t b, size_t paid, const number& ways) noexcept {
    if (!job.work.take(3 * (last + 1))) return false;
    if (left) {
      const auto& child = *children[left-1];
      for (size_t i = 0; i < 3; ++i) for (size_t j = 0; paid+j <= last; ++j) {
        const auto& count = child.c[i][j];
        if (!count.n) continue;
        number next{};
        if (!add_product(next, ways, count) ||
            !attach(out, children, left-1, degree, a+(i==0), b+(i==1), paid+j, next)) return false;
      }
      return true;
    }
    auto lifts = ways;
    for (size_t j = (a+b ? a+b : 1) + 1; j <= degree; ++j)
      if (!scale(lifts, 2*j-3)) return false;
    const auto* base = binary(a, b);
    if (!base) return false;
    for (size_t i = 0; i < 3; ++i) for (size_t j = 0; paid+j <= last; ++j)
      if (!add_product(out.c[i][paid+j], lifts, base->c[i][j])) return false;
    return true;
  }

  // The key describes the entire colored rooted hierarchy, including
  // the stem. Hash collisions only evict entries. Six vertices use 126
  // bits, leaving two for the nonzero exterior mask.
  bool evaluate(const shape& tree, coloring colors, uint64_t stem, const cumulative*& result) noexcept {
    if (!job.work.take(4*tree.count + 2)) return false;
    const size_t outside = (colors.red & stem) ? 1 : (colors.blue & stem) ? 2 : 3;
    __uint128_t key = outside;
    size_t a[vertices], b[vertices], n[vertices];
    for (size_t i = 0; i < tree.count; ++i) {
      a[i] = pop(colors.red & tree.free[i]);
      b[i] = pop(colors.blue & tree.free[i]);
      n[i] = pop(tree.free[i]);
      key = (key << 21) | (a[i] << 15) | (b[i] << 9) | (n[i] << 3) | tree.parent[i];
    }
    uint64_t hash = uint64_t(key >> 64)*0x9e3779b97f4a7c15ULL ^ uint64_t(key);
    hash = (hash ^ (hash >> 30))*0xbf58476d1ce4e5b9ULL;
    hash = (hash ^ (hash >> 27))*0x94d049bb133111ebULL;
    auto& slot = memo[(hash ^ (hash >> 31)) & (slots-1)];
    if (slot.key != key) {
      distribution values[vertices]{};
      for (size_t i = 0; i < tree.count; ++i) {
        const distribution* children[vertices]{};
        size_t k{};
        for (size_t j = 0; j < i; ++j)
          if (tree.parent[j] == i) children[k++] = values + j;
        if (!attach(values[i], children, k, n[i]+k, a[i], b[i], 0, literal(1))) return false;
      }
      const auto& final = values[tree.count-1];
      slot.data = {};
      for (size_t i = 0; i < 3; ++i) {
        for (size_t j = 0; j <= last; ++j) {
          const auto paid = j + !((i+1) & outside);
          for (size_t t = 2; t <= last; ++t)
            if (t >= paid && !add_product(slot.data.c[t-2], final.c[i][j], literal(1))) return false;
        }
      }
      slot.key = key;
    }
    result = &slot.data;
    return true;
  }
};

}  // namespace matsen::larch3::family_commands::marked_splits::mixed
