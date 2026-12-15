#include "../../src/larch3_joint_profile.hpp"
#include "../../src/larch3_shape.hpp"
#include "../native_dag_chart/fixture_graph.hpp"

#include <larch3/save_native.hpp>
#include <unistd.h>

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;

struct observations {
  topology_bound_column columns[5]{};
  topology_bound_deviation entries[5][10]{};
  topology_bound_input input{};

  observations(const char* ref, const char* const* names, size_t count) {
    input = {columns, strlen(ref), count};
    NC_CHECK(input.sites <= 5 && count <= 10);
    for (size_t s = 0; s < input.sites; ++s) {
      auto& c = columns[s];
      c.reference_mask = uint8_t(1u << base(ref[s]));
      c.deviations = entries[s];
      for (size_t i = 0; i < count; ++i)
        if (names[i][s] != ref[s]) entries[s][c.size++] = {i, uint8_t(1u << base(names[i][s]))};
    }
  }
};

uint64_t accept(topology_bound_input input, const shape_panel& panel) {
  memory_budget memory{mib};
  topology_bound_meter work{10'000'000};
  error err{};
  NC_CHECK(verify_shape_panel(input, panel, memory, work, err));
  NC_CHECK(!memory.current() && work.used && err.code == errc::none);
  return work.used;
}

void reject(topology_bound_input input, const shape_panel& panel) {
  memory_budget memory{mib};
  topology_bound_meter work{10'000'000};
  error err{};
  NC_CHECK(!verify_shape_panel(input, panel, memory, work, err));
  NC_CHECK(!memory.current() && work.stop == topology_bound_stop::none &&
           (err.code == errc::malformed || err.code == errc::invalid_graph));
}

// For all 4^4 assignments to the UA and three named tips, try all 16
// ancestral assignments directly, including cases with duplicate anchors.
void all_triples() {
  for (unsigned code = 0; code < 256; ++code) {
    topology_bound_column column{.reference_mask = uint8_t(1u << (code & 3))};
    topology_bound_deviation entries[3]{};
    column.deviations = entries;
    unsigned seen = column.reference_mask, state[3]{};
    for (unsigned i = 0; i < 3; ++i) {
      state[i] = (code >> (2 * i + 2)) & 3;
      const auto mask = uint8_t(1u << state[i]);
      if (mask != column.reference_mask) entries[column.size++] = {i, mask};
      seen |= mask;
    }
    shape_panel p{{0,1,2},1};
    p.singleton = __builtin_popcount(seen) - 1;
    p.blocks[0] = {{1},1};
    for (unsigned shape = 0; shape < 3; ++shape) {
      const auto outer = 2 - shape;
      unsigned best = 6;
      for (unsigned r = 0; r < 4; ++r)
        for (unsigned x = 0; x < 4; ++x) {
          unsigned price = (r != (code & 3)) + (r != x);
          for (unsigned i = 0; i < 3; ++i) price += state[i] != (i == outer ? r : x);
          if (price < best) best = price;
        }
      p.blocks[0].cells[shape] = p.totals[shape] = best;
      if (best < p.totals[p.preferred]) p.preferred = shape;
    }
    p.independent = p.lower = p.totals[p.preferred];
    accept({&column, 1, 3}, p);
  }
}

constexpr shape_panel conflict{{0,1,2},3,4,4,{6,6,6},6,0,
                               {{{1},1,{1,2,2}}, {{2},1,{2,1,2}}, {{3},1,{2,2,1}}}};
constexpr const char* names[]{"CCAT","CACT","ACCT","AAAT"};

void claims() {
  // The unselected fourth site differs at all names from the reference.
  observations data{"AAAA", names, 4};
  const auto input = data.input;
  accept(input, conflict);
  const auto tamper = [&](auto change) {
    auto p = conflict;
    change(p);
    reject(input, p);
  };
  tamper([](auto& p){ p.count = 0; });
  tamper([](auto& p){ p.count = UINT64_MAX; });
  tamper([](auto& p){ p.anchors[1] = 0; });
  tamper([](auto& p){ p.anchors[2] = 4; });
  tamper([](auto& p){ p.anchors[2] = 3; });
  tamper([](auto& p){ p.blocks[0].count = 0; });
  tamper([](auto& p){ p.blocks[0].count = 4; });
  tamper([](auto& p){ p.blocks[0].sites[0] = 0; });
  tamper([](auto& p){ p.blocks[0].sites[0] = 5; });
  tamper([](auto& p){ p.blocks[1].sites[0] = 1; });
  tamper([](auto& p){ p.blocks[1].sites[2] = 1; });
  tamper([](auto& p){ const auto b = p.blocks[1]; p.blocks[1] = p.blocks[2]; p.blocks[2] = b; });
  tamper([](auto& p){ p.singleton = 3; });
  tamper([](auto& p){ p.independent = 6; });
  tamper([](auto& p){ p.lower = UINT64_MAX; });
  tamper([](auto& p){ p.preferred = 1; });
  for (unsigned j = 0; j < 3; ++j) {
    tamper([&](auto& p){ ++p.totals[j]; });
    for (unsigned i = 0; i < 3; ++i)
      tamper([&](auto& p){ p.blocks[i].cells[j] = 0; });
  }
  // Reusing the last site inside a second block must fail even when
  // the two blocks have increasing first coordinates and plausible sums.
  auto repeat = conflict;
  repeat.blocks[0] = {{1,4},2,{2,3,3}};
  accept(input, repeat);
  repeat.blocks[1] = {{2,4},2,{3,2,3}};
  reject(input, repeat);
  repeat.blocks[1] = {{2,2},2,{4,2,4}};
  reject(input, repeat);
  data.entries[3][2].leaf = 1;
  reject(input, conflict);
  data.entries[3][2] = {4,8};
  reject(input, conflict);
  data.entries[3][2] = {2,3};
  reject(input, conflict);
  data.entries[3][2] = {2,1};
  reject(input, conflict);
  data.entries[3][2] = {2,8};
  data.columns[3].reference_mask = 0;
  reject(input, conflict);
  data.columns[3].reference_mask = 1;
  data.columns[3].deviations = nullptr;
  reject(input, conflict);
}

void induced() {
  // The compatible clades ABD, AD, D force A and D to be siblings at
  // score 3, while the induced triple is AB|C. Requiring a literal AB
  // clade would falsely raise the minimum from 3 to 4.
  const char* rows[]{"CCA","CAA","AAA","CCC"};
  observations data{"AAA", rows, 4};
  shape_panel p{{0,1,2},1,3,3,{3,4,4},3,0,{{{1,2,3},3,{3,4,4}}}};
  accept(data.input, p);
  p.independent = p.lower = p.totals[0] = p.blocks[0].cells[0] = 4;
  reject(data.input, p);
}

void saturated() {
  // Four additional projected genotypes after the three identical
  // anchor genotypes fill all seven slots. H and I contribute two
  // further states only via the all-names singleton floor.
  const char* rows[]{"AAA","AAA","AAA","CAA","GAA","TAA","ACA","AAG","AAT"};
  observations data{"AAA", rows, 9};
  const shape_panel p{{0,1,2},1,6,6,{6,6,6},6,0,{{{1,2,3},3,{6,6,6}}}};
  const auto charge = accept(data.input, p);
  memory_budget memory{mib}, tiny{1};
  error err{};
  topology_bound_meter work{charge - 1};
  NC_CHECK(!verify_shape_panel(data.input, p, memory, work, err));
  NC_CHECK(!memory.current() && work.stop == topology_bound_stop::work_limit);
  work = {charge};
  NC_CHECK(verify_shape_panel(data.input, p, memory, work, err) && work.used == charge);
  work = {charge};
  NC_CHECK(!verify_shape_panel(data.input, p, tiny, work, err));
  NC_CHECK(!tiny.current() && err.code == errc::resource_limit);
  work = {charge};
  work.deadline_ns = 1;
  NC_CHECK(!verify_shape_panel(data.input, p, memory, work, err));
  NC_CHECK(work.stop == topology_bound_stop::deadline);
  ogi::stop_source cancellation{};
  NC_CHECK(cancellation.request_stop());
  work = {.limit = charge, .cancellation = cancellation.get_token()};
  NC_CHECK(!verify_shape_panel(data.input, p, memory, work, err));
  NC_CHECK(work.stop == topology_bound_stop::cancelled && !memory.current());
  // With the reference occupying the fourth slot, CCA is omitted.
  // Including it would force an extra change on this four-gamete pair.
  const char* across[]{"CAA","GAA","TAA","AAA","ACA","AGA","ATA","CCA"};
  observations capped{"AAA", across, 8};
  accept(capped.input, p);

  // Every slot is a distinct original coordinate even when columns
  // coincide and all shape scores are zero.
  topology_bound_column columns[shape_panel::capacity]{};
  shape_panel full{{0,1,2},shape_panel::capacity};
  for (size_t j = 0; j < full.count; ++j) {
    columns[j].reference_mask = 1;
    full.blocks[j] = {{j + 1},1};
  }
  accept({columns, full.count, 3}, full);
}

void founder() {
  char dir[] = "/tmp/larch3-shape.XXXXXX";
  NC_CHECK(mkdtemp(dir));
  char path[128]{};
  NC_CHECK(snprintf(path, sizeof(path), "%s/founder.pb", dir) > 0);
  memory_budget memory{32 * mib};
  error err{};
  {
    graph source;
    const auto f = quartet("shape", "AAAA", names[0], names[1], names[2], names[3]);
    build_fixture(f, memory, source, err);
    NC_CHECK(save_native(source, path, memory, err));
  }
  joint_profile basis{memory};
  topology_bound_meter work{5'000'000};
  NC_CHECK(profile_joint_input(path, nullptr, true, memory, work, basis, err) && !basis.tree);
  const auto replay = [&]() {
    return verify_shape_founder(path, basis.observations, basis.reference, conflict, memory, work, err);
  };
  work = {5'000'000};
  NC_CHECK(replay() && !memory.current());
  const auto charge = work.used;
  work = {charge - 1};
  NC_CHECK(!replay() && work.stop == topology_bound_stop::work_limit && !memory.current());
  work = {charge};
  NC_CHECK(replay() && work.used == charge && !memory.current());
  work = {5'000'000};
  basis.observations.bytes[31] ^= 1;
  NC_CHECK(!replay() && err.code == errc::malformed);
  basis.observations.bytes[31] ^= 1;
  basis.reference.bytes[31] ^= 1;
  NC_CHECK(!replay() && err.code == errc::malformed && !memory.current());
  NC_CHECK(!unlink(path) && !rmdir(dir));
}
} // namespace

int main() {
  stage = "all one-site triples";
  all_triples();
  stage = "panel claims";
  claims();
  stage = "induced shape";
  induced();
  stage = "saturated projection";
  saturated();
  stage = "founder replay";
  founder();
}
