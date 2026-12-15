#include "../../src/larch3_shape.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3;

void check(bool pass, const char* text, int line) {
  if (!pass) {
    fprintf(stderr, "rooted shape pricing at line %d: %s\n", line, text);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t allowance = 100'000'000;

void example() {
  // ab, ab, ac, ad. The last three-tip projection can include d
  // under the paired anchors even if a and b are not siblings.
  const topology_bound_deviation ab[]{{0,2},{1,2}}, ac[]{{0,2},{2,2}}, ad[]{{0,2},{3,2}};
  const topology_bound_column columns[]{{ab,2,1},{ab,2,1},{ac,2,1},{ad,2,1}};
  const topology_bound_input input{columns,4,5};
  memory_budget memory{1u << 20};
  topology_bound_meter work{allowance};
  error err{};
  shape_panel panel{{0,1,2},4};
  for (size_t i = 0; i < 4; ++i) panel.blocks[i] = {{i + 1},1};
  CHECK(price_shape_panel(input, memory, work, panel, err));
  CHECK(panel.singleton == 4 && panel.independent == 4 && panel.lower == 5);
  CHECK(panel.preferred == 0 && panel.totals[0] == 5 && panel.totals[1] == 6 && panel.totals[2] == 7);
  CHECK(verify_shape_panel(input, panel, memory, work, err));
  const auto& d = panel.blocks[3];
  CHECK(d.cells[0] == 1 && d.cells[1] == 1 && d.cells[2] == 1);
  CHECK(propose_shape_panel(input, memory, work, panel, err));
  CHECK(panel.count && panel.lower == 6 && panel.independent < panel.lower);
  CHECK(panel.anchors[0] == 0 && panel.anchors[1] == 1 && panel.anchors[2] == 2);
  CHECK(panel.preferred == 0);
  CHECK(verify_shape_panel(input, panel, memory, work, err));
  CHECK(!memory.current());
  auto chosen = panel;
  topology_bound_meter exact{allowance};
  CHECK(price_shape_panel(input, memory, exact, chosen, err));
  topology_bound_meter prefix{exact.used - 1};
  CHECK(!price_shape_panel(input, memory, prefix, chosen, err));
  CHECK(!chosen.count && prefix.stop == topology_bound_stop::work_limit && !memory.current());
  memory_budget tiny{1};
  CHECK(!propose_shape_panel(input, tiny, work, panel, err));
  CHECK(!panel.count && err.code == errc::resource_limit && !tiny.current());
}

unsigned random_below(unsigned bound) {
  static uint32_t seed = 0xc89271d3;
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return seed % bound;
}

void differential() {
  // Vary the alphabet, UA, anchor ranks, repeated projected genotypes,
  // truncated representative sets, and unused columns. The checker uses
  // exhaustive insertion of the remaining tips and packed Fitch masks.
  constexpr size_t width = 8, max_names = 40;
  for (unsigned trial = 0; trial < 80; ++trial) {
    const size_t names = 3 + random_below(max_names - 2);
    topology_bound_column columns[width]{};
    topology_bound_deviation data[width][max_names]{};
    for (size_t j = 0; j < width; ++j) {
      auto& c = columns[j];
      c.deviations = data[j];
      const unsigned states = 1 + random_below(4);
      c.reference_mask = uint8_t(1u << random_below(4));
      for (size_t i = 0; i < names; ++i) {
        const auto m = uint8_t(1u << random_below(states));
        if (m != c.reference_mask) data[j][c.size++] = {i,m};
      }
    }
    const topology_bound_input input{columns,width,names};
    memory_budget memory{1u << 20};
    topology_bound_meter work{allowance}, replay{allowance};
    error err{};
    shape_panel panel{{0,names/2,names-1},3};
    panel.blocks[0] = {{1,3,7},3};
    panel.blocks[1] = {{2,8},2};
    panel.blocks[2] = {{6},1};
    CHECK(price_shape_panel(input, memory, work, panel, err));
    CHECK(panel.lower >= panel.independent && panel.independent >= panel.singleton);
    CHECK(verify_shape_panel(input, panel, memory, replay, err));
    // Reserve varied amounts for discovery. Interruptions during a
    // tentative merge must preserve the previous complete panel.
    topology_bound_meter capped{trial % 2 ? allowance : 200'000};
    CHECK(propose_shape_panel(input, memory, capped, panel, err));
    if (panel.count) CHECK(verify_shape_panel(input, panel, memory, replay, err));
    CHECK(!memory.current());
  }
}

} // namespace

int main() {
  example();
  differential();
}
