#pragma once
#include <ogi_phylo/rs_chart_builder.hpp>
#include <ogi/intrusive_owner.hpp>

namespace ogi_phylo::rs_chart_builder_detail {
struct version;
struct version_policy {
  static bool try_retain(version*) noexcept;
  static void release(version*) noexcept;
};
using version_owner=ogi::intrusive_owner<version,version_policy>;
static_assert(sizeof(version_owner)==sizeof(version*)&&alignof(version_owner)==alignof(version*));
struct configuration {
  rs_chart_band band{};rs_part_family_limits limits{};
  uint64_t initial_donors{},donors{},number{},domain_limit{};
};
// Immutable owner-qualified source/compiled snapshot. No cursor, numerical
// row, executor, meter, cancellation state or error survives these calls.
bool create(version_owner&,const rs_fold&,const rs_fold* const*,size_t,const uint64_t*,
    rs_chart_band,memory_budget&,memory_budget&,rs_part_family_limits,
    rs_chart_builder_update_metrics&,error&) noexcept;
bool append(version_owner&,const version&,const rs_fold&,memory_budget&,rs_context_limits,
    rs_chart_builder_update_metrics&,error&) noexcept;
void describe(const version&,rs_chart_builder_metrics&) noexcept;
configuration config(const version&) noexcept;
void roster(const version&,const rs_fold* const*&,const uint64_t*&,size_t&) noexcept;
bool port(const version&,uint64_t,rs_chart_builder_port_metrics&,error&) noexcept;
bool fragment(const version&,uint64_t,uint64_t (&)[4],error&) noexcept;
bool lineage(version&,uint64_t initial,uint64_t number,const rs_chart_builder_port_metrics*,size_t,error&) noexcept;
void restore_ceiling(version&,rs_part_family_limits) noexcept;
}
