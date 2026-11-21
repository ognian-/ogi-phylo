#pragma once
#include "native_context_joint_plan.hpp"
#include "native_context_checked.hpp"
namespace ogi_phylo::native_context_detail {
struct joint_profiles {
  memory_budget& memory;
  buffer<dag_fitch_chart_pattern_descriptor> patterns;
  buffer<uint8_t> masks;
  buffer<uint64_t> hashes,index;
  const joint_plan& plan;native_context_joint_policy policy;native_context_joint_report& report;ogi::stop_token stop;
  uint64_t fringe_minima{},active_identity{},active_columns{};
  joint_profiles(memory_budget& owner,const joint_plan& p,native_context_joint_policy l,native_context_joint_report& r,ogi::stop_token s) noexcept:
    memory{owner},patterns{owner},masks{owner},hashes{owner},index{owner},plan{p},policy{l},report{r},stop{s}{}
  bool append(const active_class_view&,error&) noexcept;
  static bool receive(void* self,const active_class_view& row,error& err) noexcept {return static_cast<joint_profiles*>(self)->append(row,err);}
};
}
