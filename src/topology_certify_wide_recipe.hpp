#pragma once

#include "topology_certify_hybrid_rows.hpp"
#include <ogi/string_view.hpp>

namespace matsen::larch3::topology_receipt_detail {

struct frame;
struct recipe_cut {
  size_t first{}, count{};
  uint64_t divisor{};
};

// Version 5 ordinals put the flat primitive bank before any integer cuts.
// Discovery and replay use the same decoder. Only replay grants an endpoint.
struct wide_recipe {
  buffer<hybrid_primitive> primitives;
  buffer<hybrid_label> labels;
  buffer<recipe_cut> cuts;
  buffer<hybrid_multiplier> inputs;
  buffer<topology_weight_selection> selection;

  explicit wide_recipe(memory_budget& m) noexcept
      : primitives{m, true}, labels{m, true}, cuts{m, true}, inputs{m, true}, selection{m, true} {}

  bool decode(const frame&, memory_budget&, topology_bound_meter&, error&) noexcept;

private:
  bool pairs(ogi::string_view, bool, size_t, topology_bound_meter&, error&) noexcept;
};

} // namespace matsen::larch3::topology_receipt_detail
