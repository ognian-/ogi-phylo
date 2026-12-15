#pragma once

#include "larch3_joint_contacts.hpp"

namespace matsen::larch3 {

// Exact per-panel price of one decoded offer, including its unchanged
// exterior. This class has no chart or proof publication authority.
class joint_panel {
  struct row {
    uint64_t cost{};
    uint8_t masks[8]{};
  };
  struct votes;
  const plateau_detail::tree& t;
  const joint_pilot_report& report;
  buffer<row> inside, outside, assembled;
  topology_bound_meter& work;
  error& err;

  uint64_t close(const row&, const row&) const noexcept;
 public:
  joint_panel(const plateau_detail::tree& initial, const joint_pilot_report& r,
              memory_budget& memory, topology_bound_meter& meter, error& problem) noexcept
      : t{initial}, report{r}, inside{memory, true}, outside{memory, true}, assembled{memory, true},
        work{meter}, err{problem} {}
  bool prepare(uint64_t& base) noexcept;
  bool price(const joint_contact_trial&, uint64_t& total) noexcept;
};

// A term is one distinct three-contact event set in one frozen bounded
// expansion, weighted by its positive pilot saving. Bit indices are local
// to the same contact table, irrespective of how a bundle is ordered.
struct joint_cubic_term {
  uint64_t mask{}, gain{};
  uint64_t anchor{}, partner{}, third{};
  double first{}, second{};
};

// Direct uses M^T 1 as the contact direction. Spectral advances it under
// M^T M. Both decode the same sparse terms and sort them in proposal order.
bool order_joint_cubic(buffer<joint_cubic_term>& terms, bool spectral, uint64_t& iterations,
                       topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3
