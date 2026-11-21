#pragma once
#include <ogi_phylo/native_context_joint.hpp>
#include <ogi_phylo/larch3_native_dag_chart.hpp>

namespace ogi_phylo::larch3 {
// One finite joint solve over an owned ordinary whole FAMILY and the original
// WITNESS, with 1..8 explicit ORIGINAL-W runtime carriers. Their exact incoming
// attachments, proper disjoint leaf sets, full fixed scaffold, reference and
// terminal observations are checked afresh; artifact origin IDs are not proof.
// No hidden full-chart fallback or retained controller is created.
//
// The lifted family value includes the fixed offset once. Its availability,
// exactness and exact nonwinner receipt are separate from a selected owned
// whole tree. A freshly verified baseline is retained on a resource cap or
// nonwinner; it wins ties. A baseline output is not a family-optimum attainer.
// Whole TOTAL/actual UA require fresh full assignment and verification of the
// published output. Inputs/preparation may retire after that ownership transfer.
//
// Captured chart-work/states/combinations cap only the native chart kernel.
// Preparation and whole publication have separate positive finite allowances
// narrowed by max-node-site-work; all graph/provider limits remain finite.
// The output allowance must permit exactly one owned tree. chart_enrich keeps
// its grammar-only contract and normal union/adoption remains explicit.
struct resident_native_chart_join_report {
  native_context_joint_policy policy{};
  native_context_joint_report joint{};
  native_dag_chart_budget output{};
  uint64_t carriers[8]{};size_t carrier_count{},requested_carrier_count{};
  uint32_t family_slot{__UINT32_MAX__},witness_slot{__UINT32_MAX__},output_slot{__UINT32_MAX__};
  uint64_t family_generation{},witness_generation{},output_generation{},output_nodes{},output_edges{};
  uint64_t output_allowance{},private_reserved_bytes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
} // namespace ogi_phylo::larch3
