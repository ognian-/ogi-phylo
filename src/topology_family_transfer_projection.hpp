#pragma once

#include "topology_family_priced.hpp"

namespace matsen::larch3::family_commands {

// A perfect site uses exactly one connected component of each observed
// state, rooted at the fixed reference. Every edge between components
// therefore displays the union of the derived states below that edge.
// Test this necessary condition on the current signed clade assignment.
// A successful test is only a relaxation, never a feasibility claim.
struct state_projection {
  priced_extension& s;
  buffer<uint64_t> mask{s.memory, true};

  bool possible(unsigned states, size_t site, bool& result) noexcept {
    const auto& col = s.input.columns[site - 1];
    if (!s.work.take(s.width) || !s.work.take(col.size)) return false;
    for (auto& x : mask) x = 0;
    for (size_t j = 0; j < col.size; ++j) {
      const auto [tip, bits] = col.deviations[j];
      if (bits & states) mask[tip / 64] |= uint64_t{1} << (tip % 64);
    }
    result = false;
    for (unsigned negative = 0; negative < 2; ++negative) {
      const auto rows = negative ? s.avoid() : s.need();
      for (size_t j = 0; j < rows.count; ++j) {
        if (!s.work.take(s.width)) return false;
        uint64_t common{}, left{}, right{};
        for (size_t k = 0; k < s.width; ++k) {
          const auto x = mask[k], y = rows.data[j * s.width + k];
          common |= x & y;
          left |= x & ~y;
          right |= y & ~x;
        }
        if (negative ? !left && !right : common && left && right) return true;
      }
    }
    result = true;
    return true;
  }

  bool paid(size_t site, bool& forced) noexcept {
    const auto& col = s.input.columns[site - 1];
    unsigned derived{};
    if (!s.work.take(1 + col.size)) return false;
    for (size_t k = 0; k < col.size; ++k) derived |= col.deviations[k].mask;
    if (derived >= 16) return s.invalid(site, "invalid projected DNA mask");
    forced = false;
    if (!(derived & (derived - 1))) return true;  // already handled as a binary question
    // forest[S] permits any collection of component trees on S. For
    // one tree, try each root r in S and attach a forest on S minus r.
    bool forest[16]{}, tree[16]{};
    forest[0] = true;
    if (!s.work.take(16 * 32)) return false;
    for (unsigned set = 1; set <= derived; ++set) {
      if (set & ~derived) continue;
      bool allowed{};
      if (!possible(set, site, allowed)) return false;
      for (auto bits = set; allowed && bits; bits &= bits - 1)
        tree[set] |= forest[set ^ (bits & (0u - bits))];
      for (auto sub = set; sub; sub = (sub - 1) & set)
        forest[set] |= tree[sub] && forest[set ^ sub];
    }
    forced = !forest[derived];
    return true;
  }

  // Rebuild extra positive commitments independently on each projection.
  // Never transplant one from a sibling or use it to settle another site.
  bool condition(joint_state& out, byte_sink evidence) noexcept {
    if (!s.work.take(s.width) || !mask.resize(s.width, s.err)) return false;
    auto push = [&](buffer<uint64_t>& dst, uint64_t v) noexcept {
      return s.work.take() && (dst.size() < dst.capacity() || s.work.take(dst.size())) &&
             dst.push(v, s.err);
    };
    for (auto v : s.state.perfect) if (!push(out.perfect, v)) return false;
    for (auto v : s.state.positive) if (!push(out.positive, v)) return false;
    bool first = true;
    for (auto v : s.state.unresolved) {
      bool forced{};
      if (!paid(v, forced) || !push(forced ? out.positive : out.unresolved, v)) return false;
      if (!forced) continue;
      if ((!first && !evidence.write(",")) || !write_uint(evidence, v)) return false;
      first = false;
    }
    return (!first || evidence.write("-")) && evidence.write("\n");
  }
};

}  // namespace matsen::larch3::family_commands
