#include "../../src/topology_family_events.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3::family_commands;
void check(bool ok, int line) {
  if (!ok) {
    fprintf(stderr, "weighted root test failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

struct fixture {
  options opts{};
  run job{opts};
  family_math math{job.memory, job.work, 256, 0, job.err};
  weighted_events events{job, math};

  void equal(natural got, uint64_t expected) {
    natural want{};
    int order{};
    CHECK(math.literal(expected, want) && math.compare(want, got, order) && !order);
  }
};

struct small {
  uint64_t count[16]{};
};

// Direct subset recursion. Every legal named tree uses exactly one split.
// Unlike the production algorithm this uses neither inclusion-exclusion
// nor multiset coefficients.
small literal(uint64_t scope, const unsigned* leaves, symbolic_masks required,
              symbolic_masks bans, const weighted_child* replace = nullptr) {
  small result{};
  if (!(scope & (scope - 1))) {
    result.count[leaves[__builtin_ctzll(scope)]] = 1;
    return result;
  }
  for (size_t i = 0; i < bans.count; ++i)
    if (bans.data[i] == scope) return result;
  if (replace && scope == replace->mask[0]) {
    for (size_t i = 1; i < 16; ++i) result.count[i] = replace->ways[i];
    return result;
  }
  for (auto x = (scope - 1) & scope; x; x = (x - 1) & scope) {
    const auto y = scope ^ x;
    if (x >= y) continue;
    bool ok = true;
    for (size_t i = 0; i < required.count; ++i) {
      auto r = required.data[i];
      if (r != scope && !(r & ~scope) && (r & x) && (r & y)) ok = false;
    }
    if (!ok) continue;
    const auto a = literal(x, leaves, required, bans, replace);
    const auto b = literal(y, leaves, required, bans, replace);
    for (unsigned l = 1; l < 16; ++l)
      for (unsigned r = 1; r < 16; ++r)
        result.count[(l & r) ? (l & r) : (l | r)] += a.count[l] * b.count[r];
  }
  return result;
}

void exhaustive() {
  fixture f;
  const uint64_t need[]{63, 3, 28}, bans[]{12, 24, 31, 35}, nested[]{3, 5, 7, 24, 31};
  unsigned labels[6]{};
  topology_bound_deviation deviations[6]{};
  topology_bound_column column{deviations, 6, 1};
  const topology_bound_input input{&column, 1, 7};
  weighted_child replace{need + 2};
  replace.ways[3] = 2;
  replace.ways[4] = 1;
  for (size_t p = 0; p < 67; ++p) {
    constexpr unsigned variable[3][6]{{1, 1, 2, 2, 2, 1}, {2, 8, 2, 4, 1, 4}, {9, 3, 7, 4, 15, 5}};
    for (size_t i = 0; i < 6; ++i) {
      labels[i] = p < 64 ? 1 + ((p >> i) & 1) : variable[p - 64][i];
      deviations[i] = {i, uint8_t(labels[i])};
    }
    for (size_t k = 0; k < 4; ++k) {
      const symbolic_masks required{need, k < 2 ? 1u : 3u};
      const symbolic_masks banned = k == 0 ? symbolic_masks{} :
          k == 1 ? symbolic_masks{nested, 5} : symbolic_masks{bans, 4};
      const auto* child = k == 3 ? &replace : nullptr;
      const auto oracle = literal(63, labels, required, banned, child);
      natural d[16]{};
      CHECK(f.events.distribution(input, required, banned, need, 1, child, child ? 1 : 0, d));
      for (unsigned m = 0; m < 16; ++m) f.equal(d[m], oracle.count[m]);
    }
  }
}

void wide() {
  fixture f;
  // 63 child units spanning both machine words. One nested clade is
  // resolved first, giving a deterministic nontrivial multiplicity.
  const uint64_t masks[]{UINT64_MAX - 2, 5, 1, 5};
  natural d[16]{}, want{}, factor{};
  CHECK(f.events.distribution({nullptr, 0, 68}, {masks, 2}, {}, masks, 0, nullptr, 0, d));
  CHECK(f.math.literal(3, want));
  for (size_t i = 3; i <= 63; ++i)
    CHECK(f.math.literal(2 * i - 3, factor) && f.math.mul(want, factor, want));
  int order{};
  CHECK(f.math.compare(d[1], want, order) && !order);
  for (size_t i = 2; i < 16; ++i) f.equal(d[i], 0);

  // The same total split across two base states exercises >64-bit
  // binomial-weighted convolutions rather than the homogeneous shortcut.
  topology_bound_deviation deviations[31]{};
  for (size_t i = 0; i < 31; ++i) deviations[i] = {i + 2, 4};
  const topology_bound_column column{deviations, 31, 1};
  CHECK(f.events.distribution({&column, 1, 68}, {masks, 2}, {}, masks, 1, nullptr, 0, d));
  natural sum{};
  for (size_t i = 0; i < 16; ++i) {
    CHECK((d[i].count > 0) == (i == 1 || i == 4 || i == 5));
    CHECK(f.math.add(sum, d[i], sum));
  }
  CHECK(f.math.compare(sum, want, order) && !order);
}

void placement() {
  fixture f;
  // Only K=ABC has state A.  Among trees containing K, root AG occurs
  // exactly when the other three tips form its immediate sister clade.
  const uint64_t need[]{63, 7, 56};
  topology_bound_deviation dev[]{{0, 1}, {1, 1}, {2, 1}};
  topology_bound_column col{dev, 3, 4};
  topology_bound_input input{&col, 1, 7};
  natural d[16]{};
  CHECK(f.events.distribution(input, {need, 2}, {}, need, 1, nullptr, 0, d));
  f.equal(d[5], 9);
  f.equal(d[4], 36);
  CHECK(f.events.distribution(input, {need, 3}, {}, need, 1, nullptr, 0, d));
  f.equal(d[5], 9);
  f.equal(d[4], 0);
  CHECK(f.events.distribution(input, {need, 2}, {need + 2, 1}, need, 1, nullptr, 0, d));
  f.equal(d[5], 0);
  f.equal(d[4], 36);
  // Change the placement or observations after filling the free memo.
  const uint64_t crossed[]{63, 7, 60};
  CHECK(!f.events.distribution(input, {crossed, 3}, {}, crossed, 1, nullptr, 0, d));
  col.size = 0;
  CHECK(f.events.distribution(input, {need, 3}, {}, need, 1, nullptr, 0, d));
  f.equal(d[5], 0);
  f.equal(d[4], 9);
}

void reject() {
  fixture f;
  const uint64_t need[]{63, 7, 3}, over[]{UINT64_MAX, 0}, outside[]{64};
  natural d[16]{};
  const topology_bound_input input{nullptr, 0, 7};
  weighted_child replacements[2]{{need + 1}, {need + 2}};
  replacements[0].ways[1] = replacements[1].ways[1] = 1;
  CHECK(!f.events.distribution(input, {need, 3}, {}, need, 0, replacements, 2, d));
  CHECK(!f.events.distribution(input, {need, 1}, {}, need, 0, replacements, 1, d));
  CHECK(!f.events.distribution(input, {need, 1}, {outside, 1}, need, 0, nullptr, 0, d));
  CHECK(!f.events.distribution(input, {need, 1}, {need, 1}, need, 0, nullptr, 0, d));
  CHECK(!f.events.distribution(input, {need, 3}, {}, need + 1, 0, nullptr, 0, d));
  replacements[0].ways[2] = 4;
  CHECK(!f.events.distribution(input, {need, 3}, {}, need, 0, replacements, 1, d));
  CHECK(!f.events.distribution({nullptr, 0, 65}, {over, 1}, {}, over, 0, nullptr, 0, d));
  CHECK(f.job.err.code == errc::resource_limit);
  f.job.work.limit = f.job.work.used;
  CHECK(!f.events.distribution(input, {need, 1}, {}, need, 0, nullptr, 0, d));
  CHECK(f.job.work.stop == topology_bound_stop::work_limit);
}

}  // namespace

int main() {
  exhaustive();
  wide();
  placement();
  reject();
}
