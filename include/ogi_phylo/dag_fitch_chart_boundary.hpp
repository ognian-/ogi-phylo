#pragma once
#include <stdint.h>
namespace ogi_phylo {
// Exact frozen exterior response at one fixed attachment: at original column
// i, O_i(s)=c_i+[s not in outside_masks[i]], and outside_constant=sum_i c_i.
// Caller establishes provenance from a checked whole witness/carrier and pins
// the exterior/attachment while this family is searched. The chart validates
// byte/domain/extent only; this view is not a whole-observation proof.
// Masks use A/C/G/T bits1/2/4/8 and must be1..15. ALL original reference
// columns, including invariant columns, occur once in reference order.
// A zero-column view permits a null pointer. Constant may be zero, but never
// UINT64_MAX; all score sums remain checked. This is a call-only immutable
// borrow: initialization consumes exact mask counts into private chart storage.
struct dag_fitch_chart_boundary {
  const uint8_t* outside_masks{};
  uint64_t columns{},outside_constant{};
};
enum class dag_fitch_chart_objective : uint8_t {reference_ua,fixed_exterior_graft};
} // namespace ogi_phylo
