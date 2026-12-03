#pragma once
#include <ogi_phylo/context_target_plan.hpp>

namespace ogi_phylo::native_context_detail {
// A geometry-only counterpart to the tension planner. The checked TREE IDs
// index rows directly. An explicit target uses the same min/max leaf band.
bool plan_geometry_context_targets(const graph&,const buffer<uint64_t>& source_map,
    context_target_limits,uint64_t explicit_target,memory_budget& scratch,
    buffer<dag_witness_tension_row>& rows,buffer<uint64_t>& selected,
    buffer<context_target>& planned,uint64_t& work,error&,ogi::stop_token={}) noexcept;
}
