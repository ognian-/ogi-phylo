#pragma once
#include <ogi_phylo/rs_chart_builder.hpp>

namespace ogi_phylo::rs_chart_builder_detail {
struct version;
struct configuration {
  rs_chart_band band{};rs_part_family_limits limits{};
  uint64_t initial_donors{},donors{},number{},domain_limit{};
};
// Immutable owner-qualified source/compiled snapshot. No cursor, numerical
// row, executor, meter, cancellation state or error survives these calls.
[[nodiscard]] bool retain(version*) noexcept;
void release(version*&) noexcept;
bool create(version*&,const rs_fold&,const rs_fold* const*,size_t,const uint64_t*,
    rs_chart_band,memory_budget&,memory_budget&,rs_part_family_limits,
    rs_chart_builder_update_metrics&,error&) noexcept;
bool append(version*&,const version&,const rs_fold&,memory_budget&,rs_context_limits,
    rs_chart_builder_update_metrics&,error&) noexcept;
void describe(const version&,rs_chart_builder_metrics&) noexcept;
configuration config(const version&) noexcept;
void roster(const version&,const rs_fold* const*&,const uint64_t*&,size_t&) noexcept;
bool port(const version&,uint64_t,rs_chart_builder_port_metrics&,error&) noexcept;
bool fragment(const version&,uint64_t,uint64_t (&)[4],error&) noexcept;
bool lineage(version&,uint64_t initial,uint64_t number,const rs_chart_builder_port_metrics*,size_t,error&) noexcept;
void restore_ceiling(version&,rs_part_family_limits) noexcept;
}
