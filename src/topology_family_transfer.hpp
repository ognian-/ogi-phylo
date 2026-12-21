#pragma once

#include "topology_family_target.hpp"

namespace matsen::topology_certify_detail {
struct conflict_basis;
}

namespace matsen::family {

// A selected inequality uses its zero-based index. Other keys use two
// or three one-based site representatives. Hierarchy-only cuts (bound
// nonzero) are specific to their old context and are never transferred.
struct price_origin {
  size_t first, second;
  uint64_t bound{};
  size_t third{};
};

struct transfer_receipt {
  const buffer<price_origin>& bank;
  uint64_t active{}, numerator{}, denominator{};
  ogi::string_view kind{}, certificate{};
  uint64_t base{}, direct{}, direct_den{};
  // Non-null for native search. Term indices address the sorted bank.
  buffer<repack_term>* proposal{};
};

size_t transfer_index(const buffer<price_origin>&, price_origin) noexcept;

bool check_transfer(transfer_receipt&, const slack_rows&, const buffer<price_origin>&,
                    const buffer<uint64_t>& floors, const topology_certify_detail::conflict_basis&,
                    uint64_t ceiling, memory_budget&, topology_bound_meter&, error&) noexcept;

bool price_transfer(topology_bound_input, uint64_t ceiling, const hierarchy_plan&,
                    const plan_prices&, const joint_state&, symbolic_masks required,
                    symbolic_masks forbidden, memory_budget&, topology_bound_meter&,
                    transfer_receipt&, error&) noexcept;

}  // namespace matsen::family

namespace matsen::larch3::family_commands {

struct priced_extension;
bool transfer(priced_extension&) noexcept;

}  // namespace matsen::larch3::family_commands
