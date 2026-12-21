#include "../../src/topology_family_regions.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::family_commands;
void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "regional proof test %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

// Every binary tree on five names. Derive joint response profiles by
// Sankoff minimization rather than the production Fitch join.
constexpr uint8_t bases[4][8]{
    {1, 1, 1, 2, 2, 2, 2, 1}, {2, 8, 1, 2, 8, 8, 2, 8},
    {4, 4, 4, 4, 4, 2, 1, 2}, {4, 2, 1, 1, 4, 8, 4, 4}};
struct tree {
  uint64_t clades{};
  uint8_t costs[4][4]{};
  uint8_t masks[4]{};
  uint64_t score{};

  unsigned child(unsigned site, unsigned state) const {
    unsigned best = 31;
    for (unsigned i = 0; i < 4; ++i) {
      const auto v = unsigned(costs[site][i]) + (state != i);
      if (v < best) best = v;
    }
    return best;
  }
  void finish() {
    for (size_t s = 0; s < 4; ++s) {
      unsigned best = 31;
      for (auto v : costs[s]) if (v < best) best = v;
      score += best;
      for (unsigned j = 0; j < 4; ++j)
        if (costs[s][j] == best) masks[s] |= 1u << j;
    }
  }
};
struct oracle {
  tree trees[225]{};
  size_t first[32]{}, count[32]{}, size{};
  oracle() {
    for (unsigned scope = 1; scope < 32; ++scope) {
      first[scope] = size;
      if (!(scope & (scope - 1))) {
        auto& t = trees[size++];
        const auto tip = __builtin_ctz(scope);
        for (size_t s = 0; s < 4; ++s)
          for (unsigned i = 0; i < 4; ++i)
            t.costs[s][i] = bases[s][tip] & (1u << i) ? 0 : 20;
      }
      for (unsigned x = (scope - 1) & scope; x; x = (x - 1) & scope) {
        const auto y = scope ^ x;
        if (x >= y) continue;
        for (size_t i = 0; i < count[x]; ++i) {
          const auto& a = trees[first[x] + i];
          for (size_t j = 0; j < count[y]; ++j) {
            const auto& b = trees[first[y] + j];
            CHECK(size < 225);
            auto& t = trees[size++];
            t.clades = a.clades | b.clades | (uint64_t{1} << scope);
            for (unsigned s = 0; s < 4; ++s)
              for (unsigned k = 0; k < 4; ++k)
                t.costs[s][k] = a.child(s, k) + b.child(s, k);
            t.finish();
          }
        }
      }
      count[scope] = size - first[scope];
    }
    CHECK(count[31] == 105);
  }
};

uint8_t merge(unsigned x, unsigned y) { return x & y ? x & y : x | y; }

uint64_t bits(const buffer<uint64_t>& masks) {
  uint64_t result{};
  for (auto m : masks) {
    CHECK(m < 32 && !(result & (uint64_t{1} << m)));
    result |= uint64_t{1} << m;
  }
  return result;
}

void exhaustive() {
  oracle literal;
  options opts{};
  run job{opts};
  topology_bound_deviation dev[4][7]{};
  topology_bound_column cols[4]{};
  for (size_t s = 0; s < 4; ++s) {
    size_t n{};
    for (size_t j = 0; j < 7; ++j)
      if (bases[s][j] != bases[s][7]) dev[s][n++] = {j, bases[s][j]};
    cols[s] = {dev[s], n, bases[s][7]};
  }
  regional_cache cache{job, {cols, 4, 7}};
  const uint64_t cut = 31, required[]{cut, 96}, bans[]{12, 24, 35};
  for (size_t b = 0; b < 4; ++b) {
    size_t prior{};
    const regional_mode modes[]{regional_mode::palette, regional_mode::hierarchy,
                                regional_mode::hierarchy, regional_mode::parent};
    for (size_t p = 0; p < 4; ++p) {
      size_t id{};
      CHECK(cache.solve({required, 1u + (p == 2)}, {bans, b}, &cut, modes[p], id));
      if (p == 2) CHECK(id != prior);  // exterior now requires the two outside tips together
      const auto& e = cache.entries[id];
      CHECK(e.variable == 3 && e.count <= 105);
      if (p) CHECK(cache.entries[prior].chart == e.chart);
      prior = id;
      const auto& ch = cache.charts[e.chart];
      for (size_t pos = 0; pos < ch.variable; ++pos) {
        const auto s = cache.columns[ch.columns + pos];
        const auto x = bases[s][5], y = bases[s][6], z = bases[s][7];
        unsigned d{};
        if (!p) d = (1u << x) | (1u << y) | (1u << z);
        else if (p == 3) d = (1u << 1) | (1u << 2) | (1u << 4) | (1u << 8);
        else {
          d = 1u << merge(merge(x, y), z);
          if (p == 1) d |= (1u << merge(merge(x, z), y)) | (1u << merge(merge(y, z), x));
        }
        CHECK(d == cache.domains[e.domains + pos]);
      }

      bool can_tie[105]{}, dominates[105][105]{};
      uint64_t advantage[105][105]{};
      for (size_t i = 0; i < e.count; ++i)
        for (size_t j = 0; j < e.count; ++j)
          dominates[i][j] = true, advantage[i][j] = UINT64_MAX;
      uint64_t price[105]{};
      // Exhaustive product of admissible exterior messages for the small panel.
      auto visit = [&](this auto&& self, size_t k, uint8_t* choices) -> void {
        if (k < ch.variable) {
          for (unsigned m = 1; m < 16; ++m)
            if ((cache.domains[e.domains + k] >> m) & 1) {
              choices[k] = m;
              self(k + 1, choices);
            }
          return;
        }
        uint64_t best = UINT64_MAX;
        for (size_t i = 0; i < e.count; ++i) {
          price[i] = cache.rows[e.begin + i].score;
          for (size_t t = 0; t < ch.variable; ++t)
            price[i] += !(cache.root_mask(e.begin + i, cache.columns[ch.columns + t]) & choices[t]);
          if (price[i] < best) best = price[i];
        }
        for (size_t i = 0; i < e.count; ++i) {
          can_tie[i] |= price[i] == best;
          for (size_t j = 0; j < e.count; ++j) {
            dominates[i][j] &= price[j] < price[i];
            if (price[i] - price[j] < advantage[i][j]) advantage[i][j] = price[i] - price[j];
          }
        }
      };
      uint8_t choices[4]{};
      visit(0, choices);

      uint64_t mandatory = UINT64_MAX, total{}, kept{}, hist[4][16]{};
      for (size_t i = 0; i < e.count; ++i) {
        const auto& r = cache.rows[e.begin + i];
        bool single{};
        for (size_t j = 0; j < e.count; ++j) single |= dominates[i][j];
        CHECK(r.keep == (p == 3 ? can_tie[i] : !single));
        if (single) {
          CHECK(r.rival >= e.begin && r.rival < e.begin + e.count);
          CHECK(dominates[i][r.rival - e.begin]);
          CHECK(r.gap && r.gap == advantage[i][r.rival - e.begin]);
        }
        buffer<uint64_t> sample{job.memory};
        CHECK(cache.representative(e.begin + i, sample));
        const auto witness = bits(sample);
        bool seen{};
        uint64_t ways{};
        for (size_t j = literal.first[31]; j < literal.size; ++j) {
          const auto& t = literal.trees[j];
          bool valid = t.score == r.score;
          for (size_t m = 0; m < b; ++m)
            if (t.clades & (uint64_t{1} << bans[m])) valid = false;
          for (unsigned s = 0; s < 4; ++s) valid &= cache.root_mask(e.begin + i, s) == t.masks[s];
          if (!valid) continue;
          ++ways;
          seen |= witness == t.clades;
          if (r.keep) {
            mandatory &= t.clades;
            for (size_t s = 0; s < 4; ++s) ++hist[s][t.masks[s]];
          }
        }
        CHECK(seen && ways == r.trees);
        total += ways;
        if (r.keep) kept += ways;
      }
      CHECK(total == e.total && kept == e.kept);
      CHECK(total == (b ? b == 1 ? 90 : 75 : 105));
      buffer<uint64_t> common{job.memory};
      CHECK(cache.forced(id, common));
      CHECK(bits(common) == mandatory);
      for (size_t s = 0; s < 4; ++s) {
        uint64_t mass[16]{};
        CHECK(cache.histogram(id, s, mass));
        for (size_t m = 0; m < 16; ++m) CHECK(mass[m] == hist[s][m]);
      }
    }
  }
  CHECK(cache.charts.size() == 3 && cache.hits == 4);  // crossing ban ignores the cut
  size_t common{}, restricted{};
  CHECK(cache.solve({required, 1}, {}, &cut, regional_mode::hierarchy, common));
  CHECK(cache.solve({required, 2}, {bans, 2}, &cut, regional_mode::match, restricted, common));
  CHECK(cache.entries[restricted].total == 75);
  size_t narrower{};
  CHECK(cache.solve({required, 2}, {}, &cut, regional_mode::hierarchy, narrower));
  CHECK(!cache.solve({required, 1}, {}, &cut, regional_mode::match, restricted, narrower));
  CHECK(job.err.code == errc::invalid_graph);
}

void wide() {
  options opts{};
  run job{opts};
  const topology_bound_column col{nullptr, 0, 4};
  regional_cache cache{job, {&col, 1, 68}};
  const uint64_t cut[]{5, 3}, need[]{5, 3, 1, 1}, bad[]{1, 1};
  size_t id{};
  CHECK(cache.solve({need, 2}, {}, cut, regional_mode::hierarchy, id));
  const auto& e = cache.entries[id];
  CHECK(!e.variable && e.count == 1 && e.total == 3 && e.kept == 3);
  buffer<uint64_t> common{job.memory};
  CHECK(cache.forced(id, common) && common.size() == 4);
  CHECK((common[0] == 1 && common[1] == 1) || (common[2] == 1 && common[3] == 1));
  CHECK(!cache.solve({need, 2}, {bad, 1}, cut, regional_mode::hierarchy, id));
  CHECK(job.err.code == errc::invalid_graph);
}

void limits() {
  options opts{};
  run job{opts};
  const uint64_t cut = 31;
  regional_cache cache{job, {nullptr, 0, 6}};
  size_t id{};
  job.work.limit = 8;
  CHECK(!cache.solve({&cut, 1}, {}, &cut, regional_mode::palette, id));
  CHECK(job.work.stop == topology_bound_stop::work_limit && cache.entries.empty());
}

}  // namespace

int main() {
  exhaustive();
  wide();
  limits();
  return 0;
}
