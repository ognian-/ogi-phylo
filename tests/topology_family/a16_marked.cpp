#include "../../src/topology_family_exact_marks.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::family_commands;
using namespace matsen::larch3::family_commands::marked_splits;

void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "exact mark check failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

// Literal named binary resolutions rooted at the highest leaf. Score each
// displayed edge at its actual split instead of selecting marked subsets.
struct brute {
  uint64_t full{}, weight[256]{};
  struct state { uint64_t n[65]{}; size_t max{}; bool seen{}; };
  state rows[128]{};
  const state& visit(uint64_t side) {
    auto& out = rows[side];
    if (out.seen) return out;
    out.seen = true;
    if (!(side & (side - 1))) { out.n[0] = 1; return out; }
    const auto extra = weight[side] + weight[full ^ side];
    for (auto x = (side - 1) & side; x; x = (x - 1) & side) {
      auto y = side ^ x;
      if (x > y) continue;
      const auto& a = visit(x);
      const auto& b = visit(y);
      for (size_t i = 0; i <= a.max; ++i)
        for (size_t j = 0; j <= b.max; ++j) {
          size_t degree = extra + i + j;
          CHECK(degree <= max_degree);
          out.n[degree] += a.n[i] * b.n[j];
          if (degree > out.max) out.max = degree;
        }
    }
    return out;
  }
};

uint64_t cases(size_t n) {
  uint64_t full = (1u << n) - 1, total{};
  options opts{};
  run job{opts};
  family_math math{job.memory, job.work, 256, 0, job.err};
  natural trees[8]{};
  uint64_t shapes = 1;
  for (size_t i = 1; i < n; ++i) {
    if (i > 1) shapes *= 2 * i - 3;
    CHECK(math.literal(shapes, trees[i]));
  }
  for (size_t t = 0; t < 24; ++t) {
    brute truth{};
    truth.full = full;
    split key[max_sides]{};
    size_t count{};
    for (uint64_t x = 1; x < full; ++x) {
      if (pop(x) < 2 || pop(x) > n / 2 || (2 * pop(x) == n && (x > (full ^ x)) != bool(t & 1)))
        continue;
      const auto code = (x * 19 + t * 31 + (x ^ t) * 13 + x * x) % 97;
      if (t < 2 || (t < 4 ? pop(x) != 2 : code >= 15)) continue;
      split s{x, 1 + code % 6};
      truth.weight[x] = s.weight;
      CHECK(count < max_sides);
      auto j = count++;
      while (j && before(s, key[j-1])) { key[j] = key[j-1]; --j; }
      key[j] = s;
    }
    auto& actual = truth.visit(full >> 1);
    polynomial m{}, hist{};
    solver dp{job, math, trees, key, count};
    CHECK(dp.solve(n, m) && !dp.capped);
    CHECK(invert(job, math, m, hist));
    CHECK(hist.degree == actual.max);
    total = 0;
    for (size_t i = 0; i <= hist.degree; ++i) {
      total += actual.n[i];
      natural expected{};
      int cmp{};
      CHECK(math.literal(actual.n[i], expected) && math.compare(hist.c[i], expected, cmp) && !cmp);
    }
    CHECK(total == shapes);
  }
  return total;
}

void limits() {
  options opts{};
  run job{opts};
  family_math math{job.memory, job.work, 256, 0, job.err};
  natural trees[5]{};
  CHECK(math.literal(1, trees[1]) && math.literal(1, trees[2]) && math.literal(3, trees[3]) &&
        math.literal(15, trees[4]));
  {
    split key[]{{3, 64}};
    solver dp{job, math, trees, key, 1};
    polynomial m{}, hist{};
    CHECK(dp.solve(4, m) && !dp.capped && invert(job, math, m, hist));
    int cmp{};
    CHECK(hist.degree == 64 && math.compare(hist.c[64], trees[1], cmp) && !cmp);
    polynomial x{};
    bool capped{};
    CHECK(multiply(job, math, m, m, x, capped) && capped);
  }
  {
    split key[]{{3, 40}, {12, 25}};
    solver dp{job, math, trees, key, 2};
    polynomial m{};
    CHECK(dp.solve(5, m) && dp.capped);
  }
  {
    split key[]{{3, 65}};
    solver dp{job, math, trees, key, 1};
    polynomial m{};
    CHECK(dp.solve(4, m) && dp.capped);
  }
  {
    solver dp{job, math, trees, nullptr, max_sides + 1};
    polynomial m{};
    CHECK(dp.solve(4, m) && dp.capped);
  }
  {
    split key[]{{3, 2}, {12, 1}};
    run bad{opts};
    solver dp{bad, math, trees, key, 2};
    polynomial m{};
    CHECK(!dp.solve(4, m) && !dp.capped);
  }
  {
    split key[]{{3, 2}};
    solver dp{job, math, trees, key, 1};
    polynomial m{};
    job.work.limit = job.work.used + 100;
    CHECK(!dp.solve(4, m) && !dp.capped && job.work.stop == topology_bound_stop::work_limit);
  }
}

}  // namespace

int main() {
  uint64_t shapes{};
  for (size_t n = 3; n <= 8; ++n) shapes += cases(n);
  CHECK(shapes == 11464);
  limits();
}
