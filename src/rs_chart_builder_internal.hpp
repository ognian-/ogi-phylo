#pragma once
#include "rs_chart_compile_internal.hpp"

namespace ogi_phylo::rs_chart_builder_detail {
struct configuration_access {
  static bool inspect(const rs_chart_builder&,rs_chart_band&,rs_part_family_limits&,error&) noexcept;
};
}

namespace ogi_phylo {
struct rs_chart_builder::state {
  memory_budget& domain;
  rs_chart_builder_detail::version* current{};
  explicit state(memory_budget& owner) noexcept:domain{owner}{}
  ~state(){rs_chart_builder_detail::release(current);}
};
}
