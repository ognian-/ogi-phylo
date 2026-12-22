#include "../../src/topology_family_events.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::family_commands;

void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "mixed Fitch product check failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

// Insert one new tip on every edge, including the edge above the root.
// Removing that tip recovers the unique previous tree. No memoized split
// recurrence or free-child symmetry enters this oracle.
struct tree {
  struct state { unsigned clade{}, x{}, y{}; };
  unsigned root{}, left[11]{}, right[11]{};
  state tips[6]{};

  static unsigned combine(unsigned x, unsigned y) {
    return (x & y) ? x & y : x | y;
  }

  state evaluate(unsigned i, bool restricted) const {
    if (i < 6) return tips[i];
    const auto a = evaluate(left[i], restricted), b = evaluate(right[i], restricted);
    if (!a.clade || !b.clade) return {};
    const unsigned m = a.clade | b.clade;
    if (restricted && (m == 12 || m == 24 || m == 28 || m == 35)) return {};
    return {m, combine(a.x, b.x), combine(a.y, b.y)};
  }

  void enumerate(unsigned n, bool restricted, uint64_t weight, uint64_t (&out)[8][8]) const {
    if (n >= (restricted ? 5u : 6u)) {
      CHECK(n == (restricted ? 5u : 6u));
      const auto a = evaluate(root, restricted);
      if (a.clade) {
        CHECK(a.clade == 63);
        out[a.x][a.y] += weight;
      }
      return;
    }
    const unsigned mid = n + 5;
    for (unsigned v = 0; v < mid; ++v) {
      if (v >= n && v < 6) continue;
      auto t = *this;
      for (unsigned j = 6; j < mid; ++j) {
        if (t.left[j] == v) t.left[j] = mid;
        if (t.right[j] == v) t.right[j] = mid;
      }
      if (t.root == v) t.root = mid;
      t.left[mid] = v;
      t.right[mid] = n;
      t.enumerate(n+1, restricted, weight, out);
    }
  }
};

template <size_t Slots>
void compare() {
  constexpr unsigned radix = Slots == 50 ? 7 : 3;
  options opts{};
  run job{opts};
  family_math math{job.memory, job.work, 256, 0, job.err};
  uint64_t need[]{63, 3}, bans[]{12, 24, 28, 35};
  topology_bound_deviation obs[6]{};
  topology_bound_column col{obs, 6, 1};
  const topology_bound_input input{&col, 1, 7};
  unsigned rng = 316;
  auto draw = [&](unsigned n) {
    rng = 1664525u * rng + 1013904223u;
    return (rng >> 8) % n;
  };
  for (unsigned trial = 0; trial < 256; ++trial) {
    event_cache<Slots> engine{job, math};
    const bool restricted = trial & 1;
    tree t{};
    for (unsigned i = 0; i < 6; ++i) {
      const unsigned x = 1u << draw(3), y = 1u << draw(radix == 7 ? 3 : 2);
      t.tips[i] = {1u << i, x, y};
      obs[i] = {i, uint8_t(radix * (x-1) + y)};
    }
    event_child<Slots> replacement{need + 1};
    uint64_t expected[8][8]{};
    if (restricted) {
      // The first leaf of the five-tip expansion stands for the cherry.
      for (unsigned i = 1; i < 5; ++i) t.tips[i] = t.tips[i+1];
      for (unsigned j = 1; j <= 3; ++j) {
        const unsigned x = 1 + draw(7), y = 1 + draw(radix);
        replacement.ways[radix * (x-1) + y] += j;
        t.tips[0] = {3, x, y};
        t.enumerate(1, true, j, expected);
      }
    } else {
      t.enumerate(1, false, 1, expected);
    }
    natural d[Slots]{};
    CHECK(engine.distribution(input, {need, restricted ? 2u : 1u}, {bans, restricted ? 4u : 0u},
                              need, 1, &replacement, restricted, d));
    uint64_t total{};
    for (unsigned k = 1; k < Slots; ++k) {
      const auto count = expected[1 + (k-1)/radix][1 + (k-1)%radix];
      total += count;
      natural result{};
      int cmp{};
      CHECK(math.literal(count, result) && math.compare(result, d[k], cmp) && cmp == 0);
    }
    CHECK(restricted ? total > 0 && total < 105 * 6 : total == 945);
  }
}

void capacity() {
  options opts{};
  run job{opts};
  family_math math{job.memory, job.work, 256, 0, job.err};
  ternary_events engine{job, math};
  uint64_t required[]{63, 3};
  event_child<50> replacement{required + 1};
  for (unsigned k = 1; k <= 22; ++k) replacement.ways[k] = 1;
  topology_bound_column col{nullptr, 0, 1};
  natural result[50]{};
  CHECK(!engine.distribution({&col, 1, 7}, {required, 2}, {}, required, 1, &replacement, 1, result));
}
}  // namespace

int main() {
  compare<22>();
  compare<50>();
  capacity();
}
