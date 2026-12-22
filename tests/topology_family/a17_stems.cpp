#include "../../src/topology_family_probe.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using matsen::larch3::family_commands::probe_tail;
void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "conditioned tail check failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

// Walk every ordering literally. The transition table under test indexes
// by remaining children, while this oracle grows a named prefix.
struct oracle {
  const probe_tail& chart;
  unsigned full, target;
  unsigned legal{}, accepted{};

  void walk(unsigned used, unsigned state) {
    if (chart.blocked[full ^ used]) return;
    if (used == full) {
      ++legal;
      accepted += state == target;
      return;
    }
    for (unsigned k = 0; k < probe_tail::limit; ++k)
      if ((full & (1u << k)) && !(used & (1u << k))) {
        const auto m = chart.label[k];
        walk(used | (1u << k), (state & m) ? state & m : state | m);
      }
  }
};
}  // namespace

int main() {
  probe_tail d{};
  CHECK(!d.build(0, 1) && !d.build(7, 1) && !d.build(1, 0) && !d.build(1, 4));
  d.label[0] = 4;
  CHECK(!d.build(1, 1));
  unsigned patterns = 1;
  for (unsigned n = 1; n <= 6; ++n) {
    patterns *= 3;
    const unsigned full = (1u << n) - 1;
    for (unsigned code = 0; code < patterns; ++code) {
      unsigned value = code;
      for (unsigned k = 0; k < n; ++k) {
        d.label[k] = uint8_t(1 + value % 3);
        value /= 3;
      }
      for (unsigned restricted = 0; restricted <= 1; ++restricted) {
        for (unsigned s = 0; s <= full; ++s)
          d.blocked[s] = restricted && (s == 1 || s == 6 || s == 12 || s == 14 ||
                                         (s == full && code % 17 == 0));
        for (unsigned target = 1; target <= 3; ++target) {
          CHECK(d.build(n, target));
          for (unsigned m = 1; m <= 3; ++m) {
            oracle score{d, full, target};
            score.walk(0, m);
            CHECK(d.legal[full] == score.legal && d.ways[full][m] == score.accepted);
          }
        }
      }
    }
  }
}
