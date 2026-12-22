#include "../../src/topology_family_exact_marks.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::family_commands;
using namespace matsen::larch3::family_commands::marked_splits;

void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "capacity check failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

// Four distinct objects, three events. Enumerate the complete incidence
// relation and keep the best number of survivors under each volume ceiling.
void literal() {
  options opts{};
  run job{opts};
  family_math math{job.memory, job.work, 256, 0, job.err};
  natural numbers[5]{};
  for (size_t j = 0; j <= 4; ++j) CHECK(math.literal(j, numbers[j]));
  size_t tested{}, strict{};
  for (unsigned a = 0; a <= 3; ++a)
    for (unsigned b = a; b <= 3; ++b)
      for (unsigned c = b; c <= 3; ++c)
        for (unsigned d = c; d <= 3; ++d) {
          const unsigned scores[]{a, b, c, d};
          size_t freq[4]{};
          for (auto v : scores) ++freq[v];
          polynomial hist{};
          hist.degree = d;
          for (size_t i = 0; i <= d; ++i) hist.c[i] = numbers[freq[i]];
          for (unsigned need = 0; need <= 7; ++need) {
            unsigned best[5][5][5]{};
            for (unsigned x = 0; x < 16; ++x)
              for (unsigned y = 0; y < 16; ++y)
                for (unsigned z = 0; z < 16; ++z) {
                  unsigned value{};
                  for (unsigned i = 0; i < 4; ++i)
                    value += scores[i] + ((x >> i) & 1) + ((y >> i) & 1) + ((z >> i) & 1) >= need;
                  auto& count = best[pop(x)][pop(y)][pop(z)];
                  if (value > count) count = value;
                }
            for (unsigned x = 0; x <= 4; ++x)
              for (unsigned y = x; y <= 4; ++y)
                for (unsigned z = y; z <= 4; ++z) {
                  const auto mark = math.checkpoint();
                  exception events[]{{numbers[x], 1}, {numbers[y], 2}, {numbers[z], 3}};
                  natural upper{};
                  size_t prefix{};
                  // need = K+3. Use a ceiling of 3 to include negative K.
                  CHECK(capacity(job, math, hist, events, 3, need, 3, upper, prefix));
                  int cmp{};
                  CHECK(prefix <= 3 && math.compare(upper, numbers[best[x][y][z]], cmp) && !cmp);
                  unsigned union_bound = 4;
                  const unsigned limits[]{0, x, x + y, x + y + z};
                  for (unsigned h = 0; h <= 3; ++h) {
                    unsigned count = limits[h];
                    for (auto score : scores) count += score + 3 >= need + h;
                    if (count < union_bound) union_bound = count;
                  }
                  CHECK(best[x][y][z] <= union_bound);
                  strict += best[x][y][z] < union_bound;
                  ++tested;
                  CHECK(math.rewind(mark));
                }
          }
        }
  CHECK(tested == 9800 && strict > 0);
}

void large() {
  options opts{};
  run job{opts};
  family_math math{job.memory, job.work, 256, 0, job.err};
  natural n{}, one{}, expected{}, value{};
  CHECK(math.literal(UINT64_MAX, n) && math.mul(n, n, n) && math.one(one));
  polynomial hist{};
  hist.c[0] = n;
  // A tree meeting the threshold by three exceptions must belong to
  // every one of them. A zero-capacity site excludes the whole set.
  exception events[]{{{}, 1}, {n, 2}, {n, 3}};
  size_t prefix{};
  CHECK(capacity(job, math, hist, events, 3, 0, 0, value, prefix) && prefix == 1 && !value.count);
  // Two of the three memberships suffice. The optimum is floor(3n/4).
  CHECK(math.floor_divide(n, 2, expected));
  for (auto& event : events) event.ways = expected;
  natural three{};
  int cmp{};
  CHECK(math.literal(3, three) && math.mul(expected, three, expected) &&
        math.floor_divide(expected, 2, expected));
  CHECK(capacity(job, math, hist, events, 3, 0, 1, value, prefix) &&
        math.compare(value, expected, cmp) && !cmp && prefix == 3);
  events[1].ways = one;
  CHECK(!capacity(job, math, hist, events, 3, 0, 0, value, prefix));
  job.work.limit = job.work.used;
  CHECK(!capacity(job, math, hist, events, 3, 0, 0, value, prefix));
  CHECK(job.work.stop == topology_bound_stop::work_limit);
}

}  // namespace

int main() {
  literal();
  large();
}
