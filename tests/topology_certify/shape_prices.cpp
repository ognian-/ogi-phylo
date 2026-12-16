#include "../../src/topology_certify_shape_prices.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;

void check(bool pass, const char* text, int line) {
  if (!pass) {
    fprintf(stderr, "shape prices at line %d: %s\n", line, text);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t allowance = 100'000'000;
constexpr uint64_t ranks[]{0, 2, 4, 5, 6, 8, 11};

struct fixture {
  topology_bound_column columns[72]{};
  topology_bound_deviation entries[72][12]{};
  uint8_t states[72][12]{};
  uint64_t sites[64]{};

  fixture() {
    unsigned seed = 722;
    for (unsigned s = 0; s < 72; ++s) {
      auto& c = columns[s];
      c.deviations = entries[s];
      c.reference_mask = uint8_t(1u << (s % 4));
      for (unsigned t = 0; t < 12; ++t) {
        seed = 1664525u * seed + 1013904223u;
        auto& m = states[s][t];
        m = uint8_t(1u << ((seed >> 17) % (1 + s % 4)));
        if (m != c.reference_mask) entries[s][c.size++] = {t, m};
      }
    }
    for (unsigned i = 0; i < 64; ++i) sites[i] = 1 + i + i / 8;
  }
  topology_bound_input input() const { return {columns, 72, 12}; }
};

// Independently generate each tree by inserting the newest tip on one
// edge, including the edge to UA. Convert each generated tree to its
// subset ordinal, checking a bijection. Compare every price to Sankoff.
struct oracle {
  const fixture& f;
  const buffer<uint8_t>* data;
  unsigned nodes[13]{};
  bool seen[4][10395]{};
  unsigned visited[4]{};
  size_t increases{};

  struct code {
    unsigned clade{}, index{};
  };

  static unsigned count(unsigned bits) {
    unsigned n = unsigned(__builtin_popcount(bits)), value = 1;
    while (n > 1) {
      value *= 2 * n - 3;
      --n;
    }
    return value;
  }

  code ordinal(unsigned node) const {
    if (node < 7) return {1u << node, 0};
    const auto i = 1 + 2 * (node - 7);
    const auto a = ordinal(nodes[i]), b = ordinal(nodes[i + 1]);
    const unsigned clade = a.clade | b.clade, first = clade & -clade;
    const auto left = a.clade & first ? a : b;
    const auto right = a.clade & first ? b : a;
    unsigned index = left.index * count(right.clade) + right.index;
    for (unsigned r = 1; r < right.clade; ++r)
      if (!(r & first) && !(r & ~clade)) index += count(r) * count(clade ^ r);
    return {clade, index};
  }

  struct costs {
    unsigned values[4]{};

    unsigned edge(unsigned parent) const {
      unsigned best = 100;
      for (unsigned i = 0; i < 4; ++i) {
        const auto value = values[i] + (i != parent);
        if (value < best) best = value;
      }
      return best;
    }
  };

  costs score(unsigned node, size_t site, unsigned& used) const {
    costs v{};
    if (node < 7) {
      const auto mask = f.states[site][ranks[node]];
      used |= mask;
      for (unsigned i = 0; i < 4; ++i) v.values[i] = (1u << i) == mask ? 0 : 100;
    } else {
      const auto i = 1 + 2 * (node - 7);
      const auto a = score(nodes[i], site, used), b = score(nodes[i + 1], site, used);
      for (unsigned j = 0; j < 4; ++j) v.values[j] = a.edge(j) + b.edge(j);
    }
    return v;
  }

  void visit(unsigned n, unsigned previous = 0) {
    unsigned index{};
    if (n >= 4) {
      index = ordinal(nodes[0]).index;
      CHECK(index < shape_count(n) && !seen[n - 4][index]);
      seen[n - 4][index] = true;
      ++visited[n - 4];
      for (size_t s = 0; s < 64; ++s) {
        const auto site = f.sites[s] - 1;
        const unsigned ref = f.columns[site].reference_mask;
        unsigned used = ref;
        const auto best = score(nodes[0], site, used).edge(unsigned(__builtin_ctz(ref)));
        const auto actual = data[n - 4][s * shape_count(n) + index];
        CHECK(best == unsigned(actual) + __builtin_popcount(used) - 1);
        if (n > 4) {
          const auto prior = data[n - 5][s * shape_count(n - 1) + previous];
          CHECK(actual >= prior);
          increases += actual > prior;
        }
      }
    }
    if (n == 7) return;
    for (unsigned i = 0; i < 2 * n - 1; ++i) {
      nodes[2 * n - 1] = nodes[i];
      nodes[2 * n] = n;
      nodes[i] = 7 + n - 1;
      visit(n + 1, index);
      nodes[i] = nodes[2 * n - 1];
    }
  }
};

void reference() {
  fixture f;
  memory_budget memory{2u << 20};
  error err{};
  buffer<uint8_t> data[4]{};
  const size_t totals[]{15, 105, 945, 10395};
  CHECK(!shape_count(0) && !shape_count(3) && !shape_count(8) && !shape_count(SIZE_MAX));
  for (size_t n = 4; n <= 7; ++n) {
    topology_bound_meter work{allowance};
    CHECK(shape_count(n) == totals[n - 4]);
    CHECK(shape_site_prices(f.input(), ranks, n, f.sites, 64, memory, work, data[n - 4], err));
    CHECK(data[n - 4].size() == 64 * shape_count(n));
    buffer<uint8_t> subset{};
    CHECK(shape_site_prices(f.input(), ranks, n, f.sites + 5, 17, memory, work, subset, err));
    for (size_t i = 0; i < subset.size(); ++i)
      CHECK(subset[i] == data[n - 4][5 * shape_count(n) + i]);
  }
  oracle test{f, data};
  test.visit(1);
  for (size_t i = 0; i < 4; ++i) CHECK(test.visited[i] == totals[i]);
  CHECK(test.increases > 0);
}

void conflict() {
  // The unselected G states force an extra transition at both sites.
  // Both full singleton floors equal two. On the common subset, the two
  // C clades overlap and cannot both pay their projected floor of one.
  topology_bound_deviation a[]{{0, 2}, {2, 2}, {3, 4}};
  topology_bound_deviation b[]{{0, 2}, {3, 4}, {4, 2}};
  topology_bound_column columns[]{{a, 3, 1}, {b, 3, 1}};
  uint64_t sites[]{1, 2};
  memory_budget memory{4096};
  topology_bound_meter work{allowance};
  error err{};
  buffer<uint8_t> table{};
  CHECK(shape_site_prices({columns, 2, 6}, ranks, 4, sites, 2, memory, work, table, err));
  unsigned first{}, second{};
  for (size_t t = 0; t < 15; ++t) {
    CHECK(table[t] + table[t + 15] >= 1);
    first += !table[t];
    second += !table[t + 15];
  }
  CHECK(first == 3 && second == 3);
}

void reject_invalid() {
  fixture f;
  memory_budget memory{1u << 20};
  error err{};
  buffer<uint8_t> result{};
  const auto reject = [&](topology_bound_input input, const uint64_t* tips, size_t n,
                          const uint64_t* sites, size_t count) {
    topology_bound_meter work{allowance};
    CHECK(!shape_site_prices(input, tips, n, sites, count, memory, work, result, err));
    CHECK(err.code == errc::malformed || err.code == errc::invalid_graph);
    CHECK(result.empty() && !memory.current());
  };
  reject({}, ranks, 4, f.sites, 2);
  reject(f.input(), nullptr, 4, f.sites, 2);
  reject(f.input(), ranks, 4, nullptr, 2);
  reject(f.input(), ranks, 3, f.sites, 2);
  reject(f.input(), ranks, 8, f.sites, 2);
  reject(f.input(), ranks, 4, f.sites, 0);
  reject(f.input(), ranks, 4, f.sites, 65);
  const uint64_t a[]{0, 2, 3, 3}, b[]{0, 2, 1, 4}, c[]{0, 1, 2, 12}, d[]{1, 73};
  reject(f.input(), a, 4, f.sites, 2);
  reject(f.input(), b, 4, f.sites, 2);
  reject(f.input(), c, 4, f.sites, 2);
  reject(f.input(), ranks, 4, a, 2);
  reject(f.input(), ranks, 4, a + 2, 2);
  reject(f.input(), ranks, 4, b + 1, 2);
  reject(f.input(), ranks, 4, d, 2);
  f.columns[0].reference_mask = 3;
  reject(f.input(), ranks, 4, f.sites, 2);
  f.columns[0] = {nullptr, 1, 1};
  reject(f.input(), ranks, 4, f.sites, 2);
  f.columns[0] = {f.entries[0], 1, 1};
  f.entries[0][0] = {0, 7};
  reject(f.input(), ranks, 4, f.sites, 2);
  f.entries[0][0] = {0, 1};
  reject(f.input(), ranks, 4, f.sites, 2);
}

void limits() {
  fixture f;
  memory_budget memory{1u << 20};
  topology_bound_meter work{allowance};
  error err{};
  buffer<uint8_t> result{};
  CHECK(shape_site_prices(f.input(), ranks, 7, f.sites, 64, memory, work, result, err));
  topology_bound_meter exact{work.used}, short_meter{work.used - 1};
  CHECK(shape_site_prices(f.input(), ranks, 7, f.sites, 64, memory, exact, result, err));
  CHECK(!shape_site_prices(f.input(), ranks, 7, f.sites, 64, memory, short_meter, result, err));
  CHECK(short_meter.stop == topology_bound_stop::work_limit && result.empty() && !memory.current());
  memory_budget low{memory.peak() - 1};
  CHECK(!shape_site_prices(f.input(), ranks, 7, f.sites, 64, low, work, result, err));
  CHECK(err.code == errc::resource_limit && result.empty() && !low.current());
}

} // namespace

int main() {
  reference();
  conflict();
  reject_invalid();
  limits();
}
