#include "../../src/larch3_joint_profile.hpp"
#include "../../src/larch3_joint_recover.hpp"
#include "../../src/topology_certify_connector.hpp"
#include "../native_dag_chart/fixture_graph.hpp"

#include <larch3/save_native.hpp>
#include <unistd.h>

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;
using topology_certify_detail::trace_topology_connector;

// Check every nonempty selection from a tiny Hamming graph, with the
// nonzero final vertex as UA and a second named copy of the first tip.
void cube(unsigned alphabet, unsigned dimensions) {
  unsigned n = 1;
  for (unsigned j = 0; j < dimensions; ++j) n *= alphabet;
  NC_CHECK(n <= 9 && dimensions <= 3);
  unsigned states[9][3]{}, adjacent[9]{};
  for (unsigned v = 0; v < n; ++v) {
    auto x = v;
    for (unsigned j = 0; j < dimensions; ++j) {
      states[v][j] = x % alphabet;
      x /= alphabet;
    }
    for (unsigned i = 0; i < v; ++i) {
      unsigned distance{};
      for (unsigned j = 0; j < dimensions; ++j) distance += states[i][j] != states[v][j];
      if (distance == 1) { adjacent[v] |= 1u << i; adjacent[i] |= 1u << v; }
    }
  }
  const unsigned ua = n - 1, all = (1u << n) - 1;
  for (unsigned selection = 1; selection <= all; ++selection) {
    // Enumerate all connected supersets, independently of Steiner DP.
    unsigned optimum = n;
    const unsigned terminals = selection | (1u << ua);
    const auto spare = all ^ terminals;
    for (unsigned extra = spare;; extra = (extra - 1) & spare) {
      unsigned visited = 1u << ua, previous{};
      const auto allowed = terminals | extra;
      while (previous != visited) {
        previous = visited;
        for (unsigned v = 0; v < n; ++v)
          if (visited & (1u << v)) visited |= allowed & adjacent[v];
      }
      const unsigned cost = __builtin_popcount(allowed) - 1;
      if (visited == allowed && cost < optimum) optimum = cost;
      if (!extra) break;
    }
    unsigned leaves[10]{}, count{};
    for (unsigned i = 0; i < n; ++i)
      if (selection & (1u << i)) leaves[count++] = i;
    leaves[count++] = leaves[0];
    topology_bound_column columns[3]{};
    topology_bound_deviation deviations[3][10]{};
    for (unsigned s = 0; s < dimensions; ++s) {
      auto& c = columns[s];
      c.reference_mask = uint8_t(1u << states[ua][s]);
      c.deviations = deviations[s];
      for (unsigned i = 0; i < count; ++i) {
        const auto x = states[leaves[i]][s];
        if (x != states[ua][s]) deviations[s][c.size++] = {i, uint8_t(1u << x)};
      }
    }
    memory_budget memory{4 * mib};
    buffer<joint_recovery_join> joins{memory};
    error err{};
    topology_bound_meter work{10'000'000};
    const topology_bound_input input{columns, dimensions, count};
    bool traced{};
    NC_CHECK(trace_topology_connector(input, optimum, memory, work, joins, traced, err));
    NC_CHECK(traced && joins.size() == count - 1);
    // Each original leaf exactly once, then independent four-state Sankoff.
    bool parent[19]{};
    size_t index = count;
    for (auto [a, b] : joins) {
      NC_CHECK(a < index && b < index && a != b && !parent[a] && !parent[b]);
      parent[a] = parent[b] = true;
      ++index;
    }
    unsigned total{};
    for (unsigned s = 0; s < dimensions; ++s) {
      unsigned costs[19][4]{};
      for (unsigned i = 0; i < count; ++i)
        for (unsigned x = 0; x < 4; ++x) costs[i][x] = states[leaves[i]][s] == x ? 0 : 1000;
      const auto child = [&](size_t i, unsigned p) {
        unsigned best = 1001;
        for (unsigned x = 0; x < 4; ++x) {
          const auto trial = costs[i][x] + (x != p);
          if (trial < best) best = trial;
        }
        return best;
      };
      index = count;
      for (auto [a, b] : joins) {
        for (unsigned x = 0; x < 4; ++x) costs[index][x] = child(a, x) + child(b, x);
        ++index;
      }
      total += child(index - 1, states[ua][s]);
    }
    NC_CHECK(total == optimum);
    topology_bound_meter short_work{work.used - 1};
    NC_CHECK(!trace_topology_connector(input, optimum, memory, short_work, joins, traced, err));
    NC_CHECK(!traced && joins.empty() && short_work.stop == topology_bound_stop::work_limit);
  }
}

void roundtrip(const fixture& f, uint64_t expected, uint64_t expected_ua = UINT64_MAX) {
  stage = f.name;
  char dir[] = "/tmp/larch3-joint-recover.XXXXXX";
  NC_CHECK(mkdtemp(dir));
  char input[160]{}, output[160]{};
  NC_CHECK(snprintf(input, sizeof(input), "%s/source.pb", dir) > 0);
  NC_CHECK(snprintf(output, sizeof(output), "%s/out.pb", dir) > 0);
  memory_budget memory{32 * mib};
  error err{};
  {
    graph g;
    build_fixture(f, memory, g, err);
    NC_CHECK(save_native(g, input, memory, err));
  }
  topology_bound_meter work{50'000'000};
  bool recovered = true;
  NC_CHECK(recover_joint_connector(input, expected + 1, output, memory, work, recovered, err));
  NC_CHECK(!recovered && access(output, F_OK) == -1 && !memory.current());
  work = {50'000'000};
  NC_CHECK(recover_joint_connector(input, expected, output, memory, work, recovered, err));
  NC_CHECK(recovered && !memory.current());
  const auto charged = work.used;
  work = {50'000'000};
  NC_CHECK(!recover_joint_connector(input, expected, output, memory, work, recovered, err));
  NC_CHECK(!recovered && err.code == errc::io && !memory.current());
  {
    topology_bound_meter read{50'000'000};
    joint_profile profile{memory};
    NC_CHECK(profile_joint_input(output, input, false, memory, read, profile, err));
    NC_CHECK(profile.tree && profile.total == expected);
    if (expected_ua != UINT64_MAX) NC_CHECK(profile.ua == expected_ua);
    graph reloaded;
    NC_CHECK(load_joint_graph(output, reloaded, memory, read, err));
    NC_CHECK(reloaded.nodes.size() == 2 * reloaded.samples.size());
    NC_CHECK(reloaded.mutations.size() == expected);
  }
  NC_CHECK(unlink(output) == 0);
  work = {charged - 1};
  NC_CHECK(!recover_joint_connector(input, expected, output, memory, work, recovered, err));
  NC_CHECK(!recovered && work.stop == topology_bound_stop::work_limit && !memory.current());
  NC_CHECK(access(output, F_OK) == -1);
  work = {charged};
  NC_CHECK(recover_joint_connector(input, expected, output, memory, work, recovered, err));
  NC_CHECK(recovered && work.used == charged && !memory.current());
  NC_CHECK(unlink(output) == 0 && unlink(input) == 0 && rmdir(dir) == 0);
}
} // namespace

int main() {
  stage = "tiny connector traces";
  cube(2, 3);
  cube(3, 2);
  roundtrip(quartet("missing reference", "AAAA", "AAGA", "ACGA", "CAGA", "CCGA"), 4, 1);
  roundtrip(quartet("repeated named reference", "GT", "GT", "GT", "AA", "CC"), 4);
  roundtrip(quartet("constant", "ACGT", "ACGT", "ACGT", "ACGT", "ACGT"), 0, 0);
  roundtrip(unary(), 1, 1);
}
