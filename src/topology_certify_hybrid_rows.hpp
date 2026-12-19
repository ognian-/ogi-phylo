#pragma once

#include "topology_certify_hybrid_math.hpp"
#include "topology_certify_structure.hpp"

namespace matsen {

enum class hybrid_kind : uint8_t { weight, clause, bridge, incidence, shape, diversity, connector, network, cycle, triple, center, fiber, hidden, paths };

constexpr bool is_projection(hybrid_kind kind) noexcept {
  return kind == hybrid_kind::diversity || kind == hybrid_kind::connector || kind == hybrid_kind::network;
}

struct hybrid_primitive {
  hybrid_kind kind{};
  // Zero-based weight row, clause or block ordinal in the verified receipt.
  // For incidence, index is the requested debit and [first,first+count)
  // identifies all of the charged labels in the supplied label array.
  // For a shared shape, index counts the named tips. The label span holds
  // (0, rank) for each tip followed by (one-based site, integer factor).
  // Diversity is a checkpoint recipe with an excess and (site,1) labels.
  // Connector uses the same labels with a checked contact or metric floor.
  // Network additionally requires a complete exclusion at every skipped floor.
  // Publish it as an ordinary weighted projection after checking.
  // Cycle adds index units of bipartite nullity to two original checked
  // weighted projections. Its single label holds their ordered ordinals.
  // Triple and center use (a,b), (a,c), charging all shared sites with
  // multiplicity. For a center, b < c with a distinct but unrestricted.
  // Fiber uses the same labels, but index is the sum of the arm ranks.
  // Hidden terms use (projection,site), one projection and an ordered multiset (at most two copies per site).
  // Paths uses index = one-based target, then (0,weight ordinal) and
  // (1,singleton site) labels, followed by (2+u,v) terminal pairs.
  // Terminal 0 is UA, terminal i+1 is the named leaf of rank i.
  uint64_t index{};
  size_t first{}, count{};
};

struct hybrid_label {
  // A genotype is identified by its first occurrence among named ranks,
  // followed by the fixed reference. Both block and tip are zero based.
  uint64_t block{}, tip{};
};

struct topology_counted_block;
// The starting floor must already have been established on this block.
// On interruption, floor includes only completely excluded levels.
bool advance_hybrid_network(const topology_counted_block&, size_t width, uint64_t goal,
                            memory_budget&, topology_bound_meter&, uint64_t& floor, bool& capped,
                            error&) noexcept;

// The caller must have completely replayed both premise banks on input.
// Only unconditional structural floors may be used for bridge rows.
// Reconstruct one integer-scaled inequality per term, in supplied order.
// Optional upgrades receives one advisory debit per input, zero for
// non-diversity rows, except underpriced connectors in network mode.
// Potential receives the absolute floor for eligible network probes, zero
// otherwise. Neither array can relax validation of the supplied debit.
// Only an append-only search may pass a previously validated prefix. A
// generated pair/triple may cite an earlier projection using its primitive
// ordinal plus weights.rows.size(). Wire replay never accepts that extension.
// Operand restores can check edited projections and try the attachment
// chart before enumerating networks. The requested debit stays fixed.
// Failure clears the output. Success confers no bound until packing replay.
bool build_hybrid_rows(topology_bound_input input, const topology_structure_bank& structure,
                       const topology_weighted_bank& weights, const hybrid_primitive* terms,
                       size_t count, const hybrid_label* labels, size_t label_count,
                       memory_budget&, topology_bound_meter&, hybrid_bank&, error&,
                       buffer<uint64_t>* upgrades = nullptr, buffer<uint64_t>* potential = nullptr,
                       const hybrid_primitive* prior = nullptr, size_t prior_count = 0,
                       bool operand_restore = false) noexcept;

} // namespace matsen
