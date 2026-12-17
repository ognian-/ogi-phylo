#pragma once

#include "topology_certify_repack.hpp"

namespace matsen::larch3::topology_receipt_detail {

enum class attribution_generator : uint8_t {
  network, wedges, exchange, growth, targeted, transfer, compose, anchor, count
};

struct attribution_range {
  size_t first{}, end{}; // Half-open current primitive ordinals
  attribution_generator family{};
};

struct attribution_fit {
  // Checked charge incl. the common singleton floor, before any modular bonus.
  // Compute differences as rationals from the two reported fractions.
  uint64_t numerator{}, denominator{}, lower{}, work{}, pivots{}, paid{};
  bool available{}, converged{}, limited{}, restored{};
};

struct attribution_family {
  // offered counts distinct admitted rows with this tag. Credit is by
  // support at the strongest debit above any matching old inequality.
  // unique and paid exclude ties. shared and paid_shared include only
  // ties. violated is inclusive at the frozen pre-round prices.
  uint64_t offered{}, unique{}, shared{}, violated{}, paid{}, paid_shared{};
  attribution_fit without{};
};

struct attribution_report {
  attribution_fit base{}, all{};
  attribution_family family[size_t(attribution_generator::count)]{};
  // families is a bit mask. Overall unique and paid count distinct
  // supports including ties. shared is a subset of unique.
  uint64_t families{}, unique{}, shared{}, paid{}, work{};
  uint64_t reactivated{}; // extra matching dormant supports in all arms, including base
  bool complete{}; // all requested fits ran, possibly stopped at the pivot cap
};

// Diagnostic on an extended, already replayed bank. Only tagged new unit
// projections enter the comparison. Omit fresh cuts and other new primitives.
// Include all active old rows, the original warm selection (already shifted
// past inserted primitives) and prior basic rows. keep and carry have the
// OLD ordinals. Empty keep means all old rows. Ranges may overlap to express
// co-nominations. Duplicates discarded upstream cannot receive credit here.
// For each tagged support, include the strongest matching old row in
// every arm even if dormant. This measures added constraints separately
// from rediscovering a projection. Compositions are separately verified
// unit projections. Removing a generator leaves independently admitted
// rows intact, even when both were discovered from the same anchor.
//
// All arms use private copies of the old inverse and the same work and pivot
// limits. The inputs are immutable. No arm supplies a production certificate.
bool attribute_projections(const hybrid_bank& bank, size_t primitives, size_t old_primitives, size_t old_cuts,
                           const hybrid_repack& frozen, topology_weight_slate_view warm,
                           const hybrid_carry& carry, const buffer<uint8_t>& keep,
                           const attribution_range* ranges, size_t count, size_t pivots, uint64_t arm_work,
                           attribution_report& out, memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
