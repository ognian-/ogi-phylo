#pragma once

#include "topology_certify_branch.hpp"
#include "topology_certify_repack.hpp"

namespace matsen::larch3::topology_receipt_detail {

// The site and occurrence columns never move. Primitive IDs and cut IDs
// are compacted together with every reference to them. The copied basis
// belongs to this matrix and is only a numerical hint for the first node.
struct branch_bank {
  hybrid_bank bank;
  wide_recipe rows;
  hybrid_carry carry;
  uint64_t neighbors{}, dependencies{}, violated{};
  explicit branch_bank(memory_budget& m) noexcept : bank{m}, rows{m}, carry{m} {}
  branch_bank(const branch_bank&) = delete;
  branch_bank& operator=(const branch_bank&) = delete;
};

// 'weights' is the original weighted premise size, before any virtual
// projections. Keep the paid support, a compatible basis and up to extra
// neighbors. An allowance at least the full row count requests all rows.
// If supplied, the integer point forces in its violated rows.
bool compact_branch_bank(const hybrid_bank&, const wide_recipe&, size_t weights, const hybrid_repack&,
                         const hybrid_carry* seed, size_t extra, const buffer<uint32_t>* survivor,
                         memory_budget&, topology_bound_meter&, branch_bank&, error&) noexcept;

struct branch_bank_report {
  branch_fixed_audit* fixed{};
  uint64_t rows{}, neighbors{}, dependencies{}, violated{}, repairs{}, work{}, recalled{};
  // Count a closure once on first solve or external replay. A duplicate
  // is a successful replay from a private repair prefix, not an inferred
  // equivalence between boxes solved independently. repair_leaves counts
  // all leaves offered for such replay, including those never reached.
  uint64_t distinct_leaves{}, duplicate_leaves{}, duplicate_work{}, repair_leaves{};
  // Accepted from the caller only, excluding any private repair replay.
  uint64_t initial_splits{}, initial_leaves{};
};

// Use branch_report's leases across extraction, search, full-matrix
// separation and any retries. A compact proof suffices, but a surviving
// point must satisfy every full row before it can guide another pass.
// With reuse_growth, only a survivor from this invocation can supply
// numerical advice to the next repair. No inverse enters a checkpoint.
bool compact_branch_hybrid(const frame&, const claim&, const wide_recipe&, const hybrid_bank&,
                           size_t weights, const hybrid_repack&, uint64_t target, size_t extra,
                           memory_budget&, topology_bound_meter&, branch_report&, branch_bank_report&,
                           error&) noexcept;
} // namespace matsen::larch3::topology_receipt_detail
