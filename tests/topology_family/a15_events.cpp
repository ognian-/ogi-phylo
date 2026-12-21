#include "../../src/topology_family_events.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::family_commands;

void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "joint event check failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

unsigned join(unsigned a, unsigned b) {
  return a & b ? a & b : a | b;
}

// Enumerate all named binary splits directly. Compare every paired
// histogram entry, allowing both observed masks and preweighted ties.
struct oracle {
  struct counts { uint64_t ways[4][4]{}; };
  counts rows[64]{};
  bool valid[64]{};

  void resolve(unsigned m, bool restrict) {
    if (valid[m]) return;
    valid[m] = true;
    if (restrict && (m == 12 || m == 24 || m == 28 || m == 35)) return;
    for (unsigned l = (m-1) & m; l; l = (l-1) & m) {
      auto r = m ^ l;
      if (l > r) continue;
      if (restrict && (l & 3) && (r & 3)) continue;
      resolve(l, restrict);
      resolve(r, restrict);
      for (unsigned x = 1; x <= 3; ++x)
        for (unsigned y = 1; y <= 3; ++y) {
          auto a = rows[l].ways[x][y];
          if (!a) continue;
          for (unsigned u = 1; u <= 3; ++u)
            for (unsigned v = 1; v <= 3; ++v)
              rows[m].ways[join(x,u)][join(y,v)] += a * rows[r].ways[u][v];
        }
    }
  }
};

// The marked bound divides a large moment by a possibly two-limb binomial.
// Exercise the full carry and leading-zero cases independently of d6.
void floor_division() {
  options opts{};
  run job{opts};
  family_math math{job.memory, job.work, 256, 0, job.err};
  natural n{}, one{}, big{}, q{};
  CHECK(math.literal(UINT64_MAX, n) && math.one(one));
  CHECK(math.mul(n, n, big) && math.mul(big, big, big));
  uint64_t divisors[]{1, 2, 3, 4294967295ULL, 4294967296ULL, 4294967297ULL, UINT64_MAX};
  for (auto k : divisors) {
    natural d{}, product{}, remainder{};
    int cmp{};
    CHECK(math.literal(k, d) && math.mul(d, big, product) && math.sub(d, one, remainder));
    CHECK(math.add(product, remainder, product) && math.floor_divide(product, k, q));
    CHECK(math.compare(q, big, cmp) && cmp == 0);
    CHECK(math.floor_divide(remainder, k, q) && !q.count);
  }
  CHECK(!math.floor_divide(one, 0, q));
}

void histogram() {
  options opts{};
  run job{opts};
  family_math math{job.memory, job.work, 256, 0, job.err};
  weighted_events engine{job, math, true};
  uint64_t required[]{63, 3}, banned[]{12, 24, 28, 35};
  weighted_child replace{required + 1};
  replace.ways[3] = 4;
  replace.ways[4] = 7;
  replace.ways[8] = 3;
  topology_bound_deviation obs[6]{};
  topology_bound_column col{obs, 6, 1};
  const topology_bound_input input{&col, 1, 7};
  for (unsigned i = 0; i < 64; ++i) {
    for (unsigned j = 0; j < 64; ++j) {
      const bool restricted = i & 1;
      oracle test{};
      for (unsigned t = 0; t < 6; ++t) {
        const unsigned x = 1 + (i >> t & 1), y = 1 + (j >> t & 1);
        obs[t] = {t, uint8_t(3 * (x-1) + y)};
        test.valid[1u << t] = true;
        test.rows[1u << t].ways[x][y] = 1;
      }
      if (restricted) {
        test.valid[3] = true;
        test.rows[3].ways[1][3] = 4;
        test.rows[3].ways[2][1] = 7;
        test.rows[3].ways[3][2] = 3;
      }
      test.resolve(63, restricted);
      natural d[16]{};
      CHECK(engine.distribution(input, {required, restricted ? 2u : 1u}, {banned, restricted ? 4u : 0u},
                                required, 1, &replace, restricted, d));
      for (unsigned k = 1; k <= 9; ++k) {
        natural expected{};
        int cmp{};
        CHECK(math.literal(test.rows[63].ways[1 + (k-1)/3][1 + (k-1)%3], expected));
        CHECK(math.compare(expected, d[k], cmp) && cmp == 0);
      }
    }
  }
  natural d[16]{};
  replace.ways[10] = 1;
  CHECK(!engine.distribution(input, {required, 2}, {}, required, 1, &replace, 1, d));
  replace.ways[10] = 0;
  obs[0].mask = 10;
  CHECK(!engine.distribution(input, {required, 2}, {}, required, 1, &replace, 1, d));
  obs[0].mask = 1;
  job.work.limit = job.work.used;
  CHECK(!engine.distribution(input, {required, 2}, {}, required, 1, &replace, 1, d));
  CHECK(job.work.stop == topology_bound_stop::work_limit);
}

void placement() {
  // A, G and AG at 735. C, T or A and arbitrary unions at 1170.
  auto admissible = [](unsigned a, unsigned b) {
    return a == 1 ? b == 8 : a == 5 ? (b & 8) != 0 : a == 4;
  };
  for (unsigned a = 1; a < 6; ++a)
    for (unsigned b = 1; b < 12; ++b) {
      if (!admissible(a,b)) continue;
      if (join(a, 5) == 1) CHECK(join(b, 1) == 9);
      for (unsigned c = 1; c < 6; ++c)
        for (unsigned d = 1; d < 12; ++d)
          if (admissible(c,d)) CHECK(admissible(join(a,c), join(b,d)));
    }
}

}  // namespace

int main() {
  floor_division();
  histogram();
  placement();
}
