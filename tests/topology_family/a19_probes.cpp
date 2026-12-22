#include "../../src/topology_family_probe.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen::larch3::family_commands;

void check(bool value, int line) {
  if (!value) {
    fprintf(stderr, "lazy suffix check failed at %d\n", line);
    exit(1);
  }
}
#define CHECK(x) check(bool(x), __LINE__)

// Ask each suffix both as a separate query and as part of a deeper one.
// Reuse only the one-step negative cache across targets, changing labels,
// widths, available terminal clades and the other prohibitions.
void compare(probe_tail& chart, unsigned n, unsigned target, probe_negative& negative, probe_work& bill) {
  const auto full = (1u << n) - 1;
  CHECK(chart.build(n, target));
  unsigned count[probe_tail::extent]{};
  auto read = [&](unsigned s, bool& ok) noexcept {
    CHECK(s <= full && ++count[s] == 1);
    ok = !chart.blocked[s];
    return true;
  };
  lazy_probe search{chart, target, negative, bill};
  for (unsigned s = full + 1; s-- > 0;) {
    for (unsigned state = 1; state <= 3; ++state) {
      bool allowed{};
      CHECK(search.available(s, read, allowed));
      if (allowed) CHECK(search.possible(s, state, read, allowed));
      CHECK(allowed == bool(chart.ways[s][state]));
      if (!allowed || !s) continue;
      // The first valid next digit is the same in descending order.
      for (unsigned choices = s; choices;) {
        const auto digit = 31u - __builtin_clz(choices);
        choices ^= 1u << digit;
        const auto next = s ^ (1u << digit);
        const auto m = probe_tail::join(state, chart.label[digit]);
        bool yes{};
        CHECK(search.available(next, read, yes));
        if (yes) CHECK(search.possible(next, m, read, yes));
        CHECK(yes == bool(chart.ways[next][m]));
        if (yes) break;
        CHECK(choices);
      }
    }
  }
}

}  // namespace

int main() {
  probe_tail d{};
  probe_negative failures{};
  probe_work bill{};
  unsigned codes = 1;
  for (unsigned n = 1; n <= 6; ++n) {
    codes *= 3;
    const unsigned full = (1u << n) - 1;
    for (unsigned code = 0; code < codes; ++code) {
      unsigned value = code;
      for (unsigned j = 0; j < n; ++j) {
        d.label[j] = uint8_t(1 + value % 3);
        value /= 3;
      }
      for (unsigned target = 1; target <= 3; ++target) {
        for (unsigned restricted = 0; restricted < 3; ++restricted) {
          for (unsigned s = 0; s <= full; ++s)
            d.blocked[s] = restricted == 1 ? s == 0 : restricted == 2 && ((s + code) % 7 == 1);
          compare(d, n, target, failures, bill);
        }
      }
    }
  }
  CHECK(bill.validations > bill.hits && bill.hits > 0 && bill.tests == 0);
  for (unsigned slot = 0; slot < probe_tail::limit; ++slot) {
    unsigned used{};
    for (const auto digit : marker_order) used |= 1u << marker_digit(digit, slot);
    CHECK(used == 63 && marker_digit(marker_order[5], slot) == slot);
  }
  // Errors in a membership read must propagate as errors.
  lazy_probe interrupted{d, 1, failures, bill};
  auto stop = [](unsigned, bool&) noexcept { return false; };
  bool result{};
  CHECK(!interrupted.possible(1, 2, stop, result));
}
