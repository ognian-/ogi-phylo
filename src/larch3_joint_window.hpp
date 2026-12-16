#pragma once

#include "larch3_joint_temporal.hpp"

namespace matsen::larch3::window {

// A profile is a conditional minimum plus one four-state mask per site.
// A five-arm patch replaces three connected internal vertices. Shift
// retains up to two different neutral profiles per directed internal
// edge and prices a second, disjoint patch against each of them.
enum class mode { shift, single, larger, neutral };
struct report {
  uint64_t start{}, total{}, windows{}, shapes{}, equal{}, different{}, kept{};
  uint64_t carried{}, replies{}, span{}, first{}, second{};
  bool shifted{}, offered{};
};

// Same input and postorder output as temporal::bank. Single prices all
// five-arm windows. Larger prices six arms. Only neutral requests an
// equal-cost donor even when a strict alternative exists. On failure
// ignore dest. On success with no offer the input is copied to dest.
bool construct(size_t tips, size_t sites, const uint8_t* masks, const temporal::node* input,
               mode choice, temporal::node* dest, report&, memory_budget&,
               topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::window
