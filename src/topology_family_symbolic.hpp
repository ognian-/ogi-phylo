#pragma once

#include "topology_family_math.hpp"

namespace matsen::family {

// Each borrowed row has ceil(tips/64) words, least significant word first.
struct symbolic_masks {
  const uint64_t* data{};
  size_t count{};  // rows
};
struct symbolic_region {
  size_t begin{}, count{};  // range in children
};
struct symbolic_member {
  natural count{};
  size_t begin{}, regions{};  // child-before-parent range in regions, root last
};
struct symbolic_result {
  size_t tips{}, words{}, families{};
  natural total{}, sum{};  // distinct union and sum with multiplicity
  symbolic_member members[8]{};
  natural intersections[256]{};  // indexed by nonempty member subset
  buffer<symbolic_region> regions;
  buffer<size_t> children;  // rank for tips, tips + global region index otherwise
  buffer<uint64_t> masks;   // region j starts at j * words
  explicit symbolic_result(memory_budget& m) noexcept : regions{m}, children{m}, masks{m} {}
};

// Each member requires a laminar set of proper nontrivial clades. The common
// query further constrains all members. Incompatible conditions give zero
// counts and empty region ranges. Naturals remain owned by the supplied math.
bool symbolic(size_t tips, const symbolic_masks* required, size_t families, symbolic_masks query,
              family_math&, memory_budget&, topology_bound_meter&, symbolic_result&, error&) noexcept;

}  // namespace matsen::family
