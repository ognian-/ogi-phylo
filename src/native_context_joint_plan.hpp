#pragma once
#include <ogi_phylo/native_context_joint.hpp>
#include "native_context_witness_internal.hpp"
namespace ogi_phylo::native_context_detail {
struct joint_plan {
  buffer<uint64_t> active_nodes,terminal_source_nodes,terminal_witness_nodes;
  explicit joint_plan(memory_budget& owner) noexcept:active_nodes{owner},terminal_source_nodes{owner},terminal_witness_nodes{owner}{}
};
bool prepare_joint_plan(const graph&,const witness_data&,const uint64_t*,size_t,memory_budget&,
    native_context_joint_policy,joint_plan&,native_context_joint_report&,error&,ogi::stop_token) noexcept;
}
