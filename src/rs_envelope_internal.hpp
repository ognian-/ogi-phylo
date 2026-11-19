#pragma once

#include <ogi_phylo/rs_fold.hpp>

namespace ogi_phylo::rs_envelope_detail {
struct meter {
  const rs_envelope_limits& limits;uint64_t& work;bool& cancelled;error& err;
  bool take(uint64_t count=1) noexcept;
};
struct node {
  rs_form_ref ref{};uint64_t logical_leaf{__UINT64_MAX__};
  uint64_t partitions_begin{},partition_count{},children_begin{},child_count{};
  bool output_root{};
  // Zero-edge OR of complete rooted alternatives in CHILDREN. It owns no
  // partitions/slots. Raw inside costs are elementwise minima of child raw
  // inside costs; the outgoing unit message is formed only after this OR.
  bool pure_choice{};
};
struct slot {uint64_t children_begin{},child_count{};};
struct counts {
  uint64_t reachable_forms{},partitions{},slots{},alternatives{},memo_hits{},memo_probes{};
};
struct query {
  memory_budget& memory;
  buffer<node> nodes;
  buffer<rs_fold_partition> partitions;
  buffer<slot> slots;
  buffer<uint64_t> children,index,order,members,seeds;
  counts metrics{};
  bool has_pure_choices{};
  explicit query(memory_budget& owner) noexcept
    :memory{owner},nodes{owner,true},partitions{owner,true},slots{owner,true},
     children{owner,true},index{owner,true},order{owner,true},members{owner,true},seeds{owner,true}{}
};
struct message {uint64_t minimum{};uint8_t states{};};
struct cost_row {uint64_t cost[4]{};};

// Exact sorted union of canonical logical leaf ranks under the selected roots.
bool collect_members(query&,meter&) noexcept;
} // namespace ogi_phylo::rs_envelope_detail
