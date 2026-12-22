#pragma once

#include <stdint.h>

namespace matsen::larch3::family_commands {

// A comb prefix is fixed. S names the children still to be attached, so
// the current clade is cut minus their union, irrespective of past order.
// Tabulate exactly how many suffix permutations are legal and how many
// also reach the required root mask at a single binary observation.
struct probe_tail {
  static constexpr unsigned limit = 6, extent = 1u << limit;
  uint8_t label[limit]{};
  bool blocked[extent]{};
  uint16_t legal[extent]{}, ways[extent][4]{};

  static constexpr unsigned join(unsigned x, unsigned y) noexcept {
    return (x & y) ? (x & y) : (x | y);
  }

  bool build(unsigned n, unsigned target) noexcept {
    if (!n || n > limit || !target || target > 3) return false;
    for (unsigned i = 0; i < n; ++i)
      if (!label[i] || label[i] > 3) return false;
    for (unsigned s = 0; s < (1u << n); ++s) {
      legal[s] = 0;
      for (unsigned m = 1; m <= 3; ++m) ways[s][m] = 0;
      if (blocked[s]) continue;
      if (!s) {
        legal[s] = ways[s][target] = 1;
        continue;
      }
      for (unsigned rest = s; rest; rest &= rest - 1) {
        const auto i = __builtin_ctz(rest);
        const auto next = s ^ (1u << i);
        legal[s] += legal[next];
        for (unsigned m = 1; m <= 3; ++m)
          ways[s][m] += ways[next][join(m, label[i])];
      }
    }
    return true;
  }
};

}  // namespace matsen::larch3::family_commands
