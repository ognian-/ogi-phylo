#pragma once
#include <ogi_phylo/rs_conditional_chart.hpp>
#include "rs_envelope_internal.hpp"

namespace ogi_phylo::rs_conditional_chart_detail {
// Numerical data belongs only to one live immutable owned-query session.
// buffer uses Libogi owned-byte backing with the existing QUERY provider.
class pattern_baseline {
  memory_budget& memory_;buffer<uint64_t> values_;
  const void* version_{};const rs_tree* observations_{};
  uint64_t classes_{},captured_{},next_{},total_{};bool attempted_{},capturing_{},ready_{};
 public:
  explicit pattern_baseline(memory_budget& memory) noexcept:memory_{memory},values_{memory,true}{}
  bool active() const noexcept{return ready_;}
  bool prepare(const void*,const rs_tree&,rs_envelope_detail::meter&,rs_conditional_pruning_metrics&,error&) noexcept;
  bool capture(uint64_t,uint64_t,rs_envelope_detail::meter&,rs_conditional_pruning_metrics&,error&) noexcept;
  bool publish(uint64_t,rs_envelope_detail::meter&,rs_conditional_pruning_metrics&,error&) noexcept;
  bool initialize_prefix(const void*,const rs_tree&,uint64_t&,rs_envelope_detail::meter&,rs_conditional_pruning_metrics&,error&) noexcept;
  bool accumulate(uint64_t,uint64_t,uint64_t&,rs_envelope_detail::meter&,rs_conditional_pruning_metrics&,error&) noexcept;
};
} // namespace ogi_phylo::rs_conditional_chart_detail
