#include "../../src/topology_family_marked_power.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::family_commands;
using namespace matsen::larch3::family_commands::marked_splits;
using namespace matsen::larch3::family_commands::marked_splits::mixed;
void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "fourth moment check failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

// Reconstruct each coefficient independently by literal labelled tokens,
// including crossing alternatives, repeats and a nested mandatory clade.
void tokens(run& job) {
  const uint64_t sides[]{3, 5, 6, 24, 40, 48, 56, 31, 39};
  const unsigned weights[]{4, 2, 1, 1, 3, 1, 1, 2, 1};
  size_t literal[512][2]{}, actual[512][2]{};
  unsigned owner[20]{}, n{};
  clique_walk chart{job};
  chart.clades[0] = 63;
  chart.clades[1] = 7;
  chart.fixed = 2;
  for (size_t j = 0; j < 9; ++j) {
    CHECK(chart.add(sides[j], weights[j], 511u ^ (1u<<j)));
    for (unsigned k = 0; k < weights[j]; ++k) owner[n++] = unsigned(j);
  }
  for (unsigned set = 1; set < (1u<<n); ++set) {
    const auto k = pop(set);
    if (k != 3 && k != 4) continue;
    unsigned support{};
    bool good = true;
    for (unsigned i = 0; i < n; ++i) if ((set >> i)&1) {
      support |= 1u << owner[i];
      for (unsigned j = 0; j < i; ++j) if ((set >> j)&1) {
        const auto x = sides[owner[i]], y = sides[owner[j]];
        if ((x&y) && (x&y)!=x && (x&y)!=y) good = false;
      }
    }
    if (good) ++literal[support][k-3];
  }
  auto observe = [&](const shape& s, const powers& m, unsigned active) noexcept {
    uint64_t clades[vertices]{};
    unsigned support{};
    for (size_t j = 0; j < s.count; ++j) {
      clades[j] |= s.free[j];
      for (unsigned k = 0; k < 9; ++k)
        if (sides[k] == clades[j]) support |= 1u << k;
      if (j+1 < s.count) clades[s.parent[j]] |= clades[j];
    }
    CHECK(511u == (support ^ active));
    actual[support][0] += m.c[3];
    actual[support][1] += m.c[4];
    return true;
  };
  CHECK(chart.run_all(observe));
  for (size_t i = 0; i < 512; ++i)
    for (size_t j = 0; j < 2; ++j) CHECK(literal[i][j] == actual[i][j]);
}

// At w=3 the fourth price vanishes, and mixtures still cost the cubic.
void pricing(run& job) {
  family_math math{job.memory, job.work, 256, 0, job.err};
  constexpr unsigned marks[]{3,4,5,7};
  polynomial hist{};
  hist.degree = 7;
  for (auto k : marks) CHECK(math.one(hist.c[k]));
  for (size_t rule = 7; rule <= 11; ++rule)
    for (size_t k = 2; k <= 6; ++k)
      for (unsigned mask = 0; mask < 256; ++mask) {
        const auto checkpoint = math.checkpoint();
        uint64_t costs[4]{}, mass[2]{}, survivors{};
        for (size_t i = 0; i < 4; ++i) {
          const auto w = marks[i];
          costs[i] = rule == 7 ? binomial(w,4) : binomial(w,3)+(binomial(w,4) << (4*(rule-8)));
          for (unsigned h = 0; h < 2; ++h)
            if ((mask >> (2*i+h))&1) mass[h] += costs[i];
          survivors += w >= k;
        }
        natural best{};
        CHECK(math.literal(survivors, best));
        marked_splits::exception events[2]{};
        uint64_t budget{};
        for (unsigned h = 0; h < 2; ++h) {
          const auto q = mass[h ^ (mass[0] > mass[1])];
          CHECK(math.literal(q, events[h].ways));
          budget += q;
          size_t possible{};
          for (unsigned subset = 0; subset < 16; ++subset) {
            uint64_t bill{};
            for (size_t i = 0; i < 4; ++i) if ((subset >> i)&1) {
              if (marks[i] < k) bill += budget+1;
              if (marks[i] < k+h+1) bill += (k+h+1-marks[i])*costs[i];
            }
            if (bill <= budget && pop(subset) > possible) possible = pop(subset);
          }
          if (possible < survivors) survivors = possible;
        }
        size_t used{}, prefix{};
        int cmp{};
        natural expected{};
        CHECK(weighted_capacity(job, math, hist, events, 2, k, 0, rule, best, used, prefix));
        CHECK(math.literal(survivors, expected) && math.compare(expected, best, cmp) && !cmp);
        CHECK(math.rewind(checkpoint));
      }
}
}  // namespace

int main() {
  options opts{};
  run job{opts};
  tokens(job);
  pricing(job);
  options tiny{};
  tiny.work = 1;
  run stopped{tiny};
  clique_walk walk{stopped};
  walk.fixed = 1;
  walk.clades[0] = 7;
  CHECK(walk.add(3, 4, 1));
  auto accept = [](const shape&, const powers&, unsigned) noexcept { return true; };
  CHECK(!walk.run_all(accept));
}
