#pragma once
#include "rs_local_contributor_domain_internal.hpp"
namespace ogi_phylo::rs_local_contributor_detail {
struct line_probe_metrics {
  uint64_t work{},copy_bytes{},prefixes{},total{},ua{};
  bool attempted{},completed{},censored{},verified{},improved{},cancelled{};
};
// Labels stay free; exterior topology is current identity, inside is complete.
// Returned coordinates address the unrestricted model. No query owner escapes.
bool line_probe(const values&,const rs_fold&,uint64_t,rs_local_domain_budgets,
    const load_options&,uint64_t,rs_chart_session_limits,
    buffer<rs_conditional_chart_choice>&,line_probe_metrics&,error&) noexcept;
}
