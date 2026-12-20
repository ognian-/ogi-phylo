#pragma once

#include "topology_family_plan.hpp"
#include "topology_family_symbolic.hpp"

#include <ogi/io/byte_sink.hpp>

namespace matsen::family {

// Original one-based representatives of the probes settled in joint()
// and those left open. Each list includes multistate partitions.
struct joint_state {
  buffer<uint64_t> perfect, positive, unresolved;
  explicit joint_state(memory_budget& m) noexcept : perfect{m}, positive{m}, unresolved{m} {}
};

struct joint_pair {
  uint64_t first, second;
};

// The caller verifies the packing and compulsory hierarchy for this
// ceiling. Test the distinct-state minimum at each remaining informative
// partition. Rejecting that minimum excludes the clade for binary sites.
bool target(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
            const plan_prices& price, memory_budget&, topology_bound_meter&, ogi::io::byte_sink,
            error&) noexcept;

// Probe both values of the predicate "this partition is perfect". Carry
// the resulting necessities into later rounds until no value is excluded.
// If supplied, perfect_sites receives newly established binary supports
// in discovery order, one representative original coordinate per group.
// In this mode a contradiction fails instead of producing usable clades.
// A replay with a non-null data pointer supplies the complete prior TSV.
// Verify the recorded integer packings in place of solving the LPs.
bool joint(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
           const plan_prices& price, memory_budget&, topology_bound_meter&, ogi::io::byte_sink,
           error&, buffer<uint64_t>* perfect_sites = nullptr,
           buffer<uint64_t>* forbidden_sites = nullptr, joint_state* state = nullptr,
           ogi::string_view replay = {}) noexcept;

// Supply the state from a successful joint() over these same premises.
// Each pair uses two unresolved binary representatives. Rejection bit
// b = 2 * first_positive + second_positive names a complementary branch.
bool probe_pairs(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                 const plan_prices& price, const joint_state&, const buffer<joint_pair>&,
                 memory_budget&, topology_bound_meter&, ogi::io::byte_sink, buffer<uint8_t>& rejected,
                 error&) noexcept;

// Supply the verified branch rejections from probe_pairs(). Test the
// implications of each unresolved binary literal, returning only newly
// established required and forbidden binary representatives.
bool probe_closure(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                   const plan_prices& price, const joint_state&, const buffer<joint_pair>&,
                   const buffer<uint8_t>& rejected, memory_budget&, topology_bound_meter&,
                   ogi::io::byte_sink, buffer<uint64_t>& required, buffer<uint64_t>& forbidden,
                   error&) noexcept;

// Price one nonempty disjoint cell, with the full lists of required and
// forbidden clades already checked by the caller. Append one evidence row.
bool price_partition(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                     const plan_prices& price, const joint_state& state, symbolic_masks required,
                     symbolic_masks forbidden, memory_budget&, topology_bound_meter&,
                     ogi::io::byte_sink, bool& rejected, error&) noexcept;

// Additionally minimize each character on the entire cell hierarchy.
// Enforce forbidden local unions at junctions with at most six children.
bool price_hierarchy(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                     const plan_prices& price, const joint_state& state, symbolic_masks required,
                     symbolic_masks forbidden, memory_budget& memory, topology_bound_meter& work,
                     ogi::io::byte_sink sink, bool& rejected, error& err) noexcept;

struct wide_stats {
  uint64_t edges{}, triangles{};  // Positive projected gaps and triangles before repacking.
  uint64_t numerator{}, denominator{};  // Stronger bound, both zero for a contradiction.
};

// The same hierarchy with triangles of conflicting floor attainments.
// In the proof, equal partitions share the sum of their site capacities.
bool price_wide(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                const plan_prices& price, const joint_state& state, symbolic_masks required,
                symbolic_masks forbidden, memory_budget& memory, topology_bound_meter& work,
                ogi::io::byte_sink sink, bool& rejected, error& err, wide_stats* stats = nullptr,
                bool pooled = true, bool triangles = true) noexcept;

struct best_stats {
  uint64_t numerator[4]{}, denominator[4]{};
  unsigned winner{};
};

// Price the same cell in four modes. Bit 0 enables pooling and bit 1
// enables grid triangles. Return the stronger direct or packed bound
// in each mode and emit only the first strongest proof. A contradiction
// is common to every mode and represented by 0/0.
bool price_best(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                const plan_prices& price, const joint_state& state, symbolic_masks required,
                symbolic_masks forbidden, memory_budget& memory, topology_bound_meter& work,
                ogi::io::byte_sink sink, bool& rejected, error& err, best_stats& stats) noexcept;

}  // namespace matsen::family
