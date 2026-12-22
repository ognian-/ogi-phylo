#pragma once
#include "topology_family_mixed.hpp"

namespace matsen::larch3::family_commands::marked_splits::mixed {

// Each marked split has a multiplicity of distinct tokens. Requiring at
// least one of its tokens multiplies by (1+t)^weight-1. Retain the four
// needed coefficients only. The exact unconstrained mark histogram has
// already certified that every compatible set has at most 64 tokens.
struct powers {
  uint64_t c[5]{};
  bool include(size_t weight, powers& result) const noexcept {
    if (!weight || weight > max_degree) return false;
    for (size_t j = 1; j <= 4; ++j) {
      __uint128_t v{};
      for (size_t k = 1; k <= j && k <= weight; ++k)
        v += __uint128_t(binomial(weight, k))*c[j-k];
      if (v > UINT64_MAX) return false;
      result.c[j] = uint64_t(v);
    }
    return true;
  }
};

struct clique_walk {
  run& job;
  uint64_t clades[vertices]{};
  size_t fixed{}, n{};
  struct edge {
    uint64_t side{};
    size_t weight{};
    unsigned eligible{};
    __uint128_t later{};
  } marks[max_sides]{};

  bool add(uint64_t side, size_t weight, unsigned eligible) noexcept {
    if (!side || !weight || n >= max_sides)
      return fail(job.err, errc::invalid_graph, n, "invalid fourth moment menu");
    if (!job.work.take(n + 1)) return false;
    for (size_t i = 0; i < n; ++i) {
      const auto x = marks[i].side;
      if (side == x) return fail(job.err, errc::invalid_graph, n, "duplicate fourth moment split");
      if (!(side & x) || (side & x) == side || (side & x) == x)
        marks[i].later |= __uint128_t(1) << n;
    }
    marks[n++] = {side, weight, eligible};
    return true;
  }
  template<class Visitor>
  bool visit(__uint128_t available, size_t depth, const powers& accumulated,
             unsigned eligible, Visitor& use) noexcept {
    for (; available; available &= available-1) {
      if (!job.work.take(44 + (depth+fixed+1)*(depth+fixed+1))) return false;
      const auto i = uint64_t(available) ? __builtin_ctzll(uint64_t(available)) :
                                        64+__builtin_ctzll(uint64_t(available>>64));
      const auto& item = marks[i];
      powers mass{};
      if (!accumulated.include(item.weight, mass))
        return fail(job.err, errc::invalid_graph, i, "fourth mark multiplicity");
      clades[fixed+depth] = item.side;
      const auto active = eligible & item.eligible;
      if (mass.c[3] || mass.c[4]) {
        shape x{};
        if (!refine(clades, fixed+depth+1, 0, 0, x))
          return fail(job.err, errc::invalid_graph, i, "invalid fourth moment hierarchy");
        if (!use(x, mass, active)) return false;
      }
      if (depth < 3 && !visit(available & item.later, depth+1, mass, active, use)) return false;
    }
    return true;
  }
  template<class Visitor>
  bool run_all(Visitor& use) noexcept {
    if (!fixed || fixed > vertices-4)
      return fail(job.err, errc::invalid_graph, fixed, "unsupported fourth moment junction");
    const auto full = n == 128 ? ~__uint128_t(0) : (__uint128_t(1)<<n)-1;
    return visit(full, 0, powers{{1}}, ~0u, use);
  }
};

}  // namespace matsen::larch3::family_commands::marked_splits::mixed
