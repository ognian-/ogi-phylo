#include "../../src/topology_family_winning.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::family_commands;
using namespace matsen::larch3::family_commands::marked_splits;
using namespace matsen::larch3::family_commands::marked_splits::mixed;

void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "winning event control failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

// Independent named-tree oracle. Use Sankoff for the low site, literal
// Fitch masks at the gate. Retain the actual displayed clades.
struct node {
  size_t left{}, right{}, red{}, blue{}, root{};
  uint64_t clades{};
};
node names[3000]{};
size_t first[64]{}, stop[64]{};

void literal(engine& mixed) {
  marked_splits::mixed::joint chart{mixed};
  CHECK(chart.reset());
  constexpr unsigned stem = 64, full = 63;
  for (size_t side = 1; side <= full; ++side) {
    const auto bit = uint64_t(1) << side;
    auto& end = stop[side];
    first[side] = end = stop[side-1];
    if (!(side & (side-1))) {
      names[end++] = {side, 0, 0, 0, 0, bit};
      continue;
    }
    const size_t rest = side & (side-1);
    for (size_t x = rest; x; x = (x-1) & rest) {
      const auto y = side ^ x;
      for (size_t l = first[x]; l < stop[x]; ++l)
        for (size_t r = first[y]; r < stop[y]; ++r) {
          CHECK(end < 3000);
          names[end++] = {l, r, 0, 0, 0, names[l].clades | names[r].clades | bit};
        }
    }
  }
  CHECK(stop[full]-first[full] == 945);
  const uint64_t required[]{full};
  const uint64_t sides[]{0, 3, 5, 24, 31, 47, 62};
  for (size_t panel = 0; panel < 2187; panel += 3) {
    coloring colors{};
    gate g{};
    auto raw = panel;
    for (size_t i = 0; i < 7; ++i) {
      if (!(raw % 3)) colors.red |= uint64_t(1) << i;
      else if (raw % 3 == 1) colors.blue |= uint64_t(1) << i;
      if (i < 6) g.label[i] = uint8_t(1 + ((panel/3 + 17*i + 5*raw) % 7));
      raw /= 3;
    }
    g.accept = unsigned(panel % 254 + 1);
    for (size_t i = 0; i < stop[full]; ++i) {
      auto& v = names[i];
      if (!(v.clades & (v.clades-1))) {
        v.red = bool(v.left & colors.blue);
        v.blue = bool(v.left & colors.red);
        v.root = g.label[__builtin_ctzll(v.left)];
      } else {
        const auto a = names[v.left].red + names[v.right].red;
        const auto b = names[v.left].blue + names[v.right].blue;
        v.red = a < b+1 ? a : b+1;
        v.blue = b < a+1 ? b : a+1;
        v.root = names[v.left].root & names[v.right].root;
        if (!v.root) v.root = names[v.left].root | names[v.right].root;
      }
    }
    for (auto x : sides) for (auto y : sides) {
      shape tree{};
      if (y && x <= y) continue;
      if (!refine(required, 1, x, y, tree)) {
        CHECK(x & y && (x&y) != x && (x&y) != y);
        continue;
      }
      number seen{};
      CHECK(chart.evaluate(tree, colors, stem, g, seen));
      size_t exact{};
      for (size_t i = first[full]; i < stop[full]; ++i) {
        const auto& t = names[i];
        if ((x && !((t.clades >> x)&1)) || (y && !((t.clades >> y)&1))) continue;
        if (!((g.accept >> t.root)&1)) continue;
        const auto red = t.red + bool(stem & colors.blue);
        const auto blue = t.blue + bool(stem & colors.red);
        if (red <= 2 || blue <= 2) ++exact;
      }
      CHECK(seen.n <= 1 && seen.limb[0] == exact);
    }
  }
}
// Exhaust all subsets of four labelled objects for every prefix. These
// are independent integer programs for the cubic and three mixed prices.
void budgets(run& job) {
  family_math math{job.memory, job.work, 256, 0, job.err};
  constexpr unsigned marks[]{0, 2, 4, 5};
  constexpr unsigned coefficient[]{0, 1, 4, 16};
  polynomial hist{};
  hist.degree = 5;
  for (auto k : marks) CHECK(math.one(hist.c[k]));
  for (size_t rule = 3; rule <= 6; ++rule) {
    for (unsigned k = 0; k <= 6; ++k) {
      for (unsigned mask = 0; mask < 256; ++mask) {
        const auto checkpoint = math.checkpoint();
        unsigned costs[4]{}, mass[2]{}, survivors{};
        for (size_t i = 0; i < 4; ++i) {
          const auto w = marks[i];
          costs[i] = unsigned(binomial(w,3) + coefficient[rule-3]*binomial(w,2));
          for (unsigned h = 0; h < 2; ++h)
            if ((mask >> (2*i+h))&1) mass[h] += costs[i];
          survivors += w >= k;
        }
        natural best{};
        CHECK(math.literal(survivors, best));
        marked_splits::exception events[2]{};
        unsigned budget{};
        for (unsigned h = 0; h < 2; ++h) {
          const auto q = mass[h ^ (mass[0] > mass[1])];
          CHECK(math.literal(q, events[h].ways));
          budget += q;
          unsigned possible{};
          for (unsigned subset = 0; subset < 16; ++subset) {
            unsigned bill{};
            for (size_t i = 0; i < 4; ++i) if ((subset >> i)&1) {
              if (marks[i] < k) bill += budget+1;
              if (marks[i] < k+h+1) bill += (k+h+1-marks[i])*costs[i];
            }
            if (bill <= budget && pop(subset) > possible) possible = unsigned(pop(subset));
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
  }
}
}  // namespace

int main() {
  options opts{};
  run job{opts};
  engine mixed{job};
  literal(mixed);
  budgets(job);
  options stop{};
  stop.work = 1;
  run blocked{stop};
  engine backup{blocked};
  marked_splits::mixed::joint guard{backup};
  CHECK(!guard.reset());
}
