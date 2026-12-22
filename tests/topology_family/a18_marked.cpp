#include "../../src/topology_family_mixed.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::family_commands;
using namespace matsen::larch3::family_commands::marked_splits;
using namespace matsen::larch3::family_commands::marked_splits::mixed;

void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "mixed moment control failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

// Literal unordered named trees and a two-state Sankoff recurrence.
struct node {
  size_t left{}, right{}, red{}, blue{};
  __uint128_t clades{};
};
node names[20000]{};
size_t first[128]{}, stop[128]{};

void literal(engine& mixed, size_t n) {
  const size_t stem = size_t(1) << (n-1), full = stem-1;
  for (size_t side = 1; side <= full; ++side) {
    const auto bit = __uint128_t(1) << side;
    auto& end = stop[side];
    first[side] = end = stop[side-1];
    if (!(side & (side-1))) {
      names[end++] = {side, 0, 0, 0, bit};
      continue;
    }
    const size_t rest = side & (side-1);
    for (size_t x = rest; x; x = (x-1) & rest) {
      const auto y = side ^ x;
      for (size_t l = first[x]; l < stop[x]; ++l)
        for (size_t r = first[y]; r < stop[y]; ++r) {
          CHECK(end < 20000);
          names[end++] = {l, r, 0, 0, names[l].clades | names[r].clades | bit};
        }
    }
  }
  CHECK(stop[full]-first[full] == (n == 7 ? 945 : 10395));
  const uint64_t required[]{full, 7};
  const uint64_t sides[]{3, 5, 24, 31};
  const uint64_t weights[]{3, 1, 2, 1};
  size_t assignments = 1;
  for (size_t i = 0; i < n; ++i) assignments *= 3;
  for (size_t panel = 0; panel < assignments; panel += n == 7 ? 1 : 13) {
    coloring colors{};
    auto raw = panel;
    for (size_t i = 0; i < n; ++i) {
      if (!(raw % 3)) colors.red |= uint64_t(1) << i;
      else if (raw % 3 == 1) colors.blue |= uint64_t(1) << i;
      raw /= 3;
    }
    // Include the price of changing color on the edge to the parent.
    for (size_t i = 0; i < stop[full]; ++i) {
      auto& v = names[i];
      if (!(v.clades & (v.clades-1))) {
        v.red = bool(v.left & colors.blue);
        v.blue = bool(v.left & colors.red);
      } else {
        const auto a = names[v.left].red + names[v.right].red;
        const auto b = names[v.left].blue + names[v.right].blue;
        v.red = a < b+1 ? a : b+1;
        v.blue = b < a+1 ? b : a+1;
      }
    }
    uint64_t exact[3][last+1]{}, observed[3][last+1]{};
    for (size_t i = first[full]; i < stop[full]; ++i) {
      const auto& tree = names[i];
      if (!((tree.clades >> 7) & 1)) continue;
      const auto red = tree.red + bool(stem & colors.blue);
      const auto blue = tree.blue + bool(stem & colors.red);
      const auto score = red < blue ? red : blue;
      uint64_t w{};
      for (size_t j = 0; j < 4; ++j) w += ((tree.clades >> sides[j]) & 1) ? weights[j] : 0;
      for (size_t t = 2; t <= last; ++t) if (score <= t) {
        ++exact[0][t];
        exact[1][t] += w;
        exact[2][t] += w * (w-1) / 2;
      }
    }
    auto ask = [&](size_t i, uint64_t x, uint64_t y, uint64_t mass) {
      shape tree{};
      if (!refine(required, 2, x, y, tree)) {
        CHECK(x == 3 && y == 5);
        return;
      }
      const cumulative* curve{};
      CHECK(mixed.evaluate(tree, colors, stem, curve));
      for (size_t t = 2; t <= last; ++t) {
        const auto& value = curve->c[t-2];
        CHECK(value.n <= 1);
        observed[i][t] += mass * value.limb[0];
      }
    };
    ask(0, 0, 0, 1);
    for (size_t i = 0; i < 4; ++i) {
      ask(1, sides[i], 0, weights[i]);
      if (weights[i] > 1) ask(2, sides[i], 0, weights[i]*(weights[i]-1)/2);
      for (size_t j = i+1; j < 4; ++j)
        ask(2, sides[i], sides[j], weights[i]*weights[j]);
    }
    for (size_t i = 0; i < 3; ++i)
      for (size_t t = 2; t <= last; ++t) CHECK(observed[i][t] == exact[i][t]);
  }
}

// For each prefix enumerate all subsets of four objects. Eligibility
// and actual event incidences are checked separately from the optimum
// under the weaker aggregate budget.
void allocations(engine& mixed) {
  auto& job = mixed.job;
  family_math math{job.memory, job.work, 256, 0, job.err};
  const unsigned mark[]{0, 1, 2, 4};
  polynomial hist{};
  hist.degree = 4;
  for (auto k : mark) CHECK(math.one(hist.c[k]));
  size_t changed{};
  for (unsigned order = 1; order <= 2; ++order)
    for (unsigned need = 0; need <= 7; ++need)
      for (unsigned mask = 0; mask < 4096; mask += 7) {
        const auto checkpoint = math.checkpoint();
        unsigned capacity[3]{}, price[4]{}, live{}, incumbent{};
        for (size_t j = 0; j < 4; ++j) {
          const auto hits = (mask >> (3*j)) & 7;
          live += mark[j] + pop(hits) >= need;
          incumbent += mark[j] + 3 >= need;
          price[j] = order == 1 ? mark[j] : mark[j] * (mark[j]-1) / 2;
          for (size_t i = 0; i < 3; ++i)
            if (hits >> i & 1) capacity[i] += price[j];
        }
        for (size_t i = 0; i < 3; ++i) for (size_t j = i+1; j < 3; ++j)
          if (capacity[j] < capacity[i]) {
            const auto temp = capacity[i];
            capacity[i] = capacity[j];
            capacity[j] = temp;
          }
        marked_splits::exception events[3]{};
        natural bound{};
        CHECK(math.literal(incumbent, bound));
        unsigned best = incumbent, chosen{}, budget{};
        for (unsigned h = 1; h <= 3; ++h) {
          CHECK(math.literal(capacity[h-1], events[h-1].ways));
          budget += capacity[h-1];
          unsigned possible{};
          for (unsigned subset = 0; subset < 16; ++subset) {
            unsigned bill{};
            bool eligible = true;
            for (size_t j = 0; j < 4; ++j) if (subset >> j & 1) {
              if (mark[j] + 3 < need) eligible = false;
              if (mark[j] + 3 < need+h) bill += (need+h-mark[j]-3) * price[j];
            }
            if (eligible && bill <= budget && pop(subset) > possible) possible = pop(subset);
          }
          if (possible < best) { best = possible; chosen = h; }
        }
        size_t used{}, prefix{};
        CHECK(weighted_capacity(job, math, hist, events, 3, need, 3, order, bound, used, prefix));
        int cmp{};
        natural expected{};
        CHECK(math.literal(best, expected) && math.compare(expected, bound, cmp) && !cmp);
        CHECK(live <= best && chosen == prefix && used == (chosen ? order : 0));
        changed += best < incumbent;
        CHECK(math.rewind(checkpoint));
      }
  CHECK(changed > 0);
}

void wide(engine& mixed) {
  auto& job = mixed.job;
  family_math math{job.memory, job.work, 256, 0, job.err};
  const auto* root = mixed.binary(63, 0);
  CHECK(root);
  natural expected{}, observed{};
  CHECK(math.one(expected));
  for (size_t i = 2; i <= 63; ++i) {
    natural term{};
    CHECK(math.literal(2*i-3, term) && math.mul(expected, term, expected));
  }
  int cmp{};
  CHECK(mixed.write(root->c[0][0], math, observed));
  CHECK(math.compare(expected, observed, cmp) && !cmp);
  const number n = engine::literal(UINT64_MAX);
  number product{};
  CHECK(mixed.add_product(product, root->c[0][0], n) &&
        mixed.add_product(product, root->c[0][0], n));
  natural scale{};
  CHECK(math.literal(UINT64_MAX, scale) && math.mul(expected, scale, expected) &&
        math.add(expected, expected, expected) && mixed.write(product, math, observed));
  CHECK(math.compare(expected, observed, cmp) && !cmp);
}
}  // namespace

int main() {
  options opts{};
  run job{opts};
  engine mixed{job};
  CHECK(mixed.init());
  literal(mixed, 7);
  literal(mixed, 8);
  wide(mixed);
  allocations(mixed);
  options small{};
  small.max_limbs = 1;
  run tiny{small};
  engine limited{tiny};
  number big{};
  CHECK(!limited.add_product(big, engine::literal(1ull << 31), engine::literal(2)));
  CHECK(tiny.err.code == errc::resource_limit);
  options stop{};
  stop.work = 1;
  run blocked{stop};
  engine guard{blocked};
  CHECK(!guard.init());
}
