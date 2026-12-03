#pragma once
#include "rs_chart_compile_internal.hpp"

namespace matsen::rs_chart_builder_detail {
struct configuration_access {
  static bool inspect(const rs_chart_builder&,rs_chart_band&,rs_part_family_limits&,error&) noexcept;
};
}

namespace matsen {
struct rs_chart_builder::state {
  memory_budget& domain;
  rs_chart_builder_detail::version_owner current{};
  explicit state(memory_budget& owner) noexcept:domain{owner}{}
  ~state()=default;
};
}
