#pragma once

#include "larch3_joint_temporal.hpp"

namespace matsen::larch3::five {

// Bottom-up rows, tip IDs [0,tips), parent of row i = tips+i. Exactly
// one row must have a third child. Child order is significant.
struct node {
  uint32_t left{}, right{}, third{UINT32_MAX};
};

enum class mode { direct, resolve, ordinary };

struct report {
  uint64_t start{}, intermediate{}, total{}, candidates{}, debit{}, ties{};
  bool available{};
};

// Input: reference then tips, row-major, one byte per nonempty ACGT
// mask. Source: tips-2 rows. Output: tips-1 caller-owned binary rows.
// The output is a proposal only. The caller must materialize and verify
// it before changing the incumbent grammar. available means a strict gain.
// Failure clears the report. Ignore dest on failure.
bool construct(size_t tips, size_t sites, const uint8_t* masks, const node* nodes, mode choice,
               temporal::node* dest, report&, memory_budget&, topology_bound_meter&, error&) noexcept;

// On a binary tree, cross the outer cherries of each adjacent internal
// edge pair. Both input and output have tips-1 rows. Return the best
// crossing even on a loss, or the input if no crossing exists. Only
// available grants a strict improvement. Debit contracts both edges.
bool cross(size_t tips, size_t sites, const uint8_t* masks, const temporal::node* nodes,
           temporal::node* dest, report&, memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::five
