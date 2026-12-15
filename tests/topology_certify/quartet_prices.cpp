#include "../../src/larch3_quartet.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3;

void check(bool pass, const char* text, int line) {
  if (!pass) {
    fprintf(stderr, "quartet prices at line %d: %s\n", line, text);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t allowance = 100'000'000;

uint8_t mask(char x) {
  return x == 'A' ? 1 : x == 'C' ? 2 : x == 'G' ? 4 : 8;
}

struct fixture {
  topology_bound_column columns[8]{};
  topology_bound_deviation entries[8][8]{};
  shape_panel panel{{0, 1, 2}, 4};

  fixture() {
    // The rank-7 substitution in column 5 is outside every projection.
    // Column 8 is not owned by a block. Both must still pay their floors.
    const char* rows[]{"CCCAAAAA", "GCGCGCGC", "GTTGGTTG", "ACTGTAGC",
                       "AAAAAAAT", "ACCACCAC", "GGAAAGAG", "TTTTACTG"};
    for (size_t s = 0; s < 8; ++s) {
      auto& c = columns[s];
      c.deviations = entries[s];
      c.reference_mask = mask("ACGTACGT"[s]);
      for (size_t i = 0; i < 8; ++i) {
        const auto m = mask(rows[s][i]);
        if (m != c.reference_mask) entries[s][c.size++] = {i, m};
      }
    }
    panel.blocks[0] = {{1, 4, 7}, 3};
    panel.blocks[1] = {{2}, 1};
    panel.blocks[2] = {{3, 6}, 2};
    panel.blocks[3] = {{5}, 1};
    panel.singleton = 12;
  }

  topology_bound_input input() const { return {columns, 8, 8}; }
};

void reference() {
  // Independent docs/atg/flow_shape_check.py Sankoff oracle, maximizing
  // each projected block sum with its full singleton floor on every tree.
  // FNV-1a covers the panel mask, the four map_to rows in tip order, then
  // all 15 prices for each (a,b), a<=b, on every lexicographic quartet.
  constexpr uint64_t hashes[]{0x0744666eff823452ULL, 0x4fdd8f45e4330ad0ULL, 0xdef2b670839951fbULL,
                              0x1436a28a8106e995ULL};
  constexpr size_t counts[]{1, 5, 15, 35};
  constexpr size_t strict[]{0, 151, 494, 1412};
  fixture f;
  memory_budget memory{1u << 20};
  error err{};
  for (size_t n = 4; n <= 7; ++n) {
    topology_bound_meter work{allowance};
    quartet_table table{memory};
    CHECK(build_quartets(f.input(), f.panel, n, memory, work, table, err));
    CHECK(table.tips == n && table.blocks == 4 && table.groups() == 10);
    CHECK(table.base == (n == 7 ? 14u : 13u));
    CHECK(table.faces.size() == counts[n - 4]);
    CHECK(table.prices.size() == counts[n - 4] * 10 * 15);
    uint64_t hash = 14695981039346656037ULL;
    const auto feed = [&](uint8_t v) { hash = (hash ^ v) * 1099511628211ULL; };
    size_t index{}, extra{};
    for (size_t q = 0; q < table.faces.size(); ++q) {
      const auto& face = table.faces[q];
      feed(face.mask);
      for (size_t i = 0; i < n; ++i)
        if (face.mask & (1u << i))
          for (auto s : face.restrict_to[i]) {
            CHECK(s < 3);
            feed(s);
          }
      for (size_t a = 0; a < table.blocks; ++a)
        for (size_t b = a; b < table.blocks; ++b)
          for (size_t s = 0; s < 15; ++s) {
            CHECK(table.index(q, a, b, s) == index);
            const auto v = table.prices[index++];
            feed(v);
            if (a == b) continue;
            const auto separate =
                table.prices[table.index(q, a, a, s)] + table.prices[table.index(q, b, b, s)];
            CHECK(v >= separate);
            if (v > separate) ++extra;
          }
    }
    CHECK(extra == strict[n - 4]);
    CHECK(hash == hashes[n - 4]);
    topology_bound_meter exact{work.used}, short_by_one{work.used - 1};
    CHECK(build_quartets(f.input(), f.panel, n, memory, exact, table, err));
    CHECK(!build_quartets(f.input(), f.panel, n, memory, short_by_one, table, err));
    CHECK(short_by_one.stop == topology_bound_stop::work_limit);
    CHECK(!table.base && !table.blocks && !table.tips && table.prices.empty() && table.faces.empty());
    CHECK(!memory.current());
  }
}

void invalid() {
  fixture f;
  memory_budget memory{1u << 20};
  error err{};
  quartet_table table{memory};
  const auto reject = [&](topology_bound_input input, shape_panel p, size_t n) {
    topology_bound_meter work{allowance};
    CHECK(!build_quartets(input, p, n, memory, work, table, err));
    CHECK(err.code == errc::invalid_graph || err.code == errc::malformed);
    CHECK(!table.blocks && table.prices.empty() && table.faces.empty() && !memory.current());
  };
  reject(f.input(), f.panel, 3);
  reject(f.input(), f.panel, 8);
  reject({f.columns, 8, 5}, f.panel, 6);
  reject({}, f.panel, 4);
  auto p = f.panel;
  ++p.singleton;
  reject(f.input(), p, 4);
  p = f.panel;
  p.count = shape_panel::capacity + 1;
  reject(f.input(), p, 4);
  p = f.panel;
  p.blocks[2].sites[1] = 4;
  reject(f.input(), p, 4);
  p = f.panel;
  p.blocks[2].sites[1] = 9;
  reject(f.input(), p, 4);
  p = f.panel;
  p.blocks[1].sites[2] = 3;
  reject(f.input(), p, 4);
  p = f.panel;
  p.blocks[1].count = 0;
  reject(f.input(), p, 4);
  f.entries[0][1].leaf = 0;
  reject(f.input(), f.panel, 4);
  f.entries[0][1].leaf = 1;
  f.columns[7].reference_mask = 3;
  reject(f.input(), f.panel, 4);
}

void limits() {
  // Maximal group count and three owned sites in every block. All shapes
  // remain available with repeated observations and a zero singleton sum.
  topology_bound_column columns[3 * shape_panel::capacity]{};
  shape_panel panel{{0, 1, 2}, shape_panel::capacity};
  for (auto& c : columns) c.reference_mask = 8;
  for (size_t i = 0; i < panel.count; ++i) panel.blocks[i] = {{3 * i + 1, 3 * i + 2, 3 * i + 3}, 3};
  const topology_bound_input input{columns, 3 * shape_panel::capacity, 7};
  memory_budget memory{1u << 20};
  topology_bound_meter work{allowance};
  error err{};
  quartet_table table{memory};
  CHECK(build_quartets(input, panel, 4, memory, work, table, err));
  CHECK(!table.base && table.groups() == 2080 && table.prices.size() == 31200);
  for (auto v : table.prices) CHECK(!v);
  CHECK(!build_quartets(input, panel, 7, memory, work, table, err));
  CHECK(err.code == errc::resource_limit && !memory.current() && !table.blocks);
  memory_budget tiny{1};
  CHECK(!build_quartets(input, panel, 4, tiny, work, table, err));
  CHECK(err.code == errc::resource_limit && !tiny.current() && !table.blocks);
}

} // namespace

int main() {
  reference();
  invalid();
  limits();
}
