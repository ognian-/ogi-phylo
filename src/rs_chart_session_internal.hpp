#pragma once
#include <ogi_phylo/rs_chart_session.hpp>
#include "rs_scaffold_internal.hpp"
#include "rs_chart_compile_internal.hpp"

namespace ogi_phylo::rs_chart_session_detail {
struct core;
struct batch;
// Keep the old stack DFS frame's layout/copy charge, including the optional
// trace parent. Resident sessions never retain historical trace row IDs.
struct frame {
  uint64_t next{},rank{},parent_row{__UINT64_MAX__};
  bool rank_available{true},identity{true};
};
struct output_configuration {
  storage_backend storage{storage_backend::chain};bool force_hash_collisions{};
  uint64_t max_nodes{100000000},max_edges{400000000};
};
struct core_view {
  const rs_scaffold_detail::domain* domain{};
  const buffer<rs_chart_hierarchy_metrics>* hierarchy{};
  const buffer<frame>* frames{};
  const buffer<rs_scaffold_part>* incumbent{};
  uint64_t depth{};
};
bool create(core*&,const rs_fold* const* ordered,size_t count,const uint64_t* aliases,rs_chart_band,
    output_configuration,memory_budget& primary,memory_budget& alternate,memory_budget& domain,memory_budget& query,
    rs_chart_session_limits,rs_chart_optimize_metrics&,rs_fold& incumbent,uint64_t& role,error&,
    rs_chart_execution_detail::context* =nullptr,rs_chart_builder_detail::version* =nullptr,
    uint64_t* projection_work=nullptr,uint64_t* projection_copy_bytes=nullptr) noexcept;
void destroy(core*&) noexcept;
bool advance(core&,uint64_t quota,uint64_t& completed,error&,ogi::stop_token,
    rs_chart_execution_detail::context* =nullptr) noexcept;
bool inspect(const core&,core_view&,error&) noexcept;
uint64_t option_source_ordinal(const core&,const rs_fold&) noexcept;
bool position(const core&,uint64_t& depth,uint64_t& ordinal,error&) noexcept;
// These bridge operations are synchronous and retain no decoded spans. The
// codec validates framing/identity/history first; the bridge validates local
// shape/coordinate authority against the rebuilt finite chart again.
bool restore(core&,const frame*,size_t,uint64_t depth,const rs_scaffold_part* selection,
    const rs_scaffold_part* incumbent,const rs_chart_optimize_metrics&,rs_chart_session_limits frozen_core_limits,error&) noexcept;
bool materialize(core&,const rs_scaffold_part*,size_t,rs_fold&,const load_options&,
    rs_limits,uint64_t& work,rs_score_metrics&,error&,ogi::stop_token) noexcept;
}

namespace ogi_phylo {
struct rs_chart_session::state {
  memory_budget& primary;memory_budget& alternate;memory_budget& domain;memory_budget& query;
  rs_chart_session_detail::output_configuration output{};
  rs_chart_session_limits limits{};rs_chart_band band{};rs_chart_session_metrics progress{};
  buffer<rs_fold*> sources;buffer<uint64_t> aliases;
  // Logical aliases use the first validated source ordinal for every actual
  // map/family/option consumer. Identity still retains ALL ordered sources.
  buffer<const rs_fold*> qualified;
  rs_fold incumbent;rs_chart_session_detail::core* engine{};
  rs_chart_builder_detail::version_owner compiled{};
  state(memory_budget& p,memory_budget& a,memory_budget& d,memory_budget& q) noexcept
    :primary{p},alternate{a},domain{d},query{q},sources{d,true},aliases{d,true},qualified{d,true}{}
  ~state();
  void retire_domain() noexcept;
  bool synchronize(error&) noexcept;
};
}
