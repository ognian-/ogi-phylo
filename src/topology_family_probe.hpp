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

// Existence only. The first successful walk still descends in the
// original digit order. States are local to one menu. A single-edge
// failure may cross menus only after revalidating its entire residual
// prohibition table (one child), mask, label and target.
struct probe_negative {
  bool absent[4][4][4][2]{};
};
struct probe_work {
  uint64_t states{}, edges{}, reads{}, tests{}, validations{}, hits{}, marker{}, attempts{}, fallback{};
  uint64_t lookups{}, unions{}, available{}, joined{}, menus{};
  // Reads of the actual clades, XORs, prohibition scans and full joins are
  // charged directly at their native widths by the caller.
  uint64_t logic() const noexcept {
    return states + edges + lookups + reads + available + 4 * validations + hits;
  }
};

inline unsigned marker_digit(unsigned digit, unsigned slot) noexcept {
  return digit == 0 ? slot : digit == slot ? 0u : digit;
}
inline constexpr unsigned marker_order[probe_tail::limit]{5, 4, 2, 1, 3, 0};

struct probe_trace {
  probe_negative failures{};
  bool lazy{}, any{};
};
struct lazy_probe {
  const probe_tail& chart;
  unsigned target;
  probe_negative& negative;
  probe_work& bill;
  uint8_t memo[probe_tail::extent][4]{};
  uint8_t legal[probe_tail::extent]{};

  template <class Read>
  bool available(unsigned subset, Read& read, bool& ok) noexcept {
    ++bill.available;
    auto& value = legal[subset];
    if (!value) {
      ++bill.reads;
      if (!read(subset, ok)) return false;
      value = ok ? 2 : 1;
    } else ok = value == 2;
    return true;
  }

  template <class Read>
  bool possible(unsigned rest, unsigned state, Read& read, bool& answer) noexcept {
    ++bill.lookups;
    auto& value = memo[rest][state];
    if (value) { answer = value == 2; return true; }
    bool* guard{};
    if (rest && !(rest & (rest-1))) {
      ++bill.validations;
      const auto label = chart.label[__builtin_ctz(rest)];
      bool permitted{};
      if (!available(0, read, permitted)) return false;
      guard = &negative.absent[state][label][target][permitted];
      if (*guard) {
        ++bill.hits;
        answer = false;
        value = 1;
        return true;
      }
    }
    ++bill.states;
    answer = !rest && state == target;
    for (unsigned remaining = rest; remaining && !answer; remaining &= remaining-1) {
      ++bill.edges;
      const auto i = __builtin_ctz(remaining);
      const auto next = rest ^ (1u << i);
      bool ok{};
      if (!available(next, read, ok)) return false;
      const auto joined = probe_tail::join(state, chart.label[i]);
      if (ok && !possible(next, joined, read, answer)) return false;
    }
    value = answer ? 2 : 1;
    if (guard && !answer) *guard = true;
    return true;
  }
};

}  // namespace matsen::larch3::family_commands
