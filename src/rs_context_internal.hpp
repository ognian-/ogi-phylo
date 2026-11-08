#pragma once

#include <ogi_phylo/rs_context.hpp>
#include <ogi/interval.hpp>

namespace ogi_phylo::rs_context_detail {

struct meter {
  const rs_context_limits& limits;
  uint64_t& work;
  bool& cancelled;
  error& err;
  bool take(uint64_t count=1) noexcept;
};
struct fixed_node {
  uint64_t source{},parent{__UINT64_MAX__},logical_leaf{__UINT64_MAX__};
  uint64_t children_begin{},child_count{};
  bool selected{};
};
struct fixed_tree {
  buffer<fixed_node> nodes;
  buffer<uint64_t> children,members;
  uint64_t cut{__UINT64_MAX__};
  explicit fixed_tree(memory_budget& memory) noexcept
    :nodes{memory,true},children{memory,true},members{memory,true}{}
};
// Exact ordered fixed subtrees shared across roots. Children precede parents;
// an edge list retains repeated-child multiplicity. This is not an OR family.
struct inside_dag_node {
  uint64_t logical_leaf{__UINT64_MAX__},children_begin{},child_count{};
};
struct inside_dag {
  buffer<inside_dag_node> nodes;buffer<uint64_t> children,roots;
  explicit inside_dag(memory_budget& memory) noexcept
    :nodes{memory,true},children{memory,true},roots{memory,true}{}
};
struct message {uint64_t minimum{};uint8_t states{};};
struct cost_row {uint64_t cost[4]{};};
struct inside_profile_tile {
  uint64_t cut{__UINT64_MAX__};buffer<cost_row>* capture{};const buffer<cost_row>* replay{};
  uint64_t captured{},replayed{},work{};
};

// Natural infeasible-state infinity absorbs addition; finite costs may not
// overflow into that reserved value.
bool sum_cost(uint64_t,uint64_t,uint64_t&,error&) noexcept;
// Parent-before-child local records for only the requested fixed subtree.
// Members are the sorted canonical logical ranks below selected_cut.
bool prepare_tree(const rs_fold&,uint64_t root_source,uint64_t selected_cut,
                  fixed_tree&,meter&) noexcept;
bool fixed_members(const fixed_tree&,uint64_t cut,buffer<uint64_t>&,memory_budget&,meter&) noexcept;
// Caller supplies nodes*stride messages and stride selected-inside rows.
bool inside_tile(const rs_fold& mask_owner,const rs_tree& global_classes,
                 const fixed_tree&,uint64_t first_class,uint64_t count,uint64_t stride,
                 ogi::span<message>,buffer<cost_row>& selected_inside,meter&,
                 uint64_t& node_class_cells) noexcept;
bool inside_tile(const rs_fold& mask_owner,const rs_tree& global_classes,
                 const fixed_tree&,uint64_t first_class,uint64_t count,uint64_t stride,
                 buffer<message>&,buffer<cost_row>& selected_inside,meter&,
                 uint64_t& node_class_cells) noexcept;
// Dense scratch columns borrow explicitly selected global class IDs. An empty
// index is an empty domain, distinct from the contiguous identity overloads.
// Each mapped node/class read charges one additional WORK unit.
bool inside_tile_indexed(const rs_fold&,const rs_tree&,const fixed_tree&,
    ogi::span<const uint64_t> global_ids,uint64_t first_index,uint64_t count,uint64_t stride,
    buffer<message>&,buffer<cost_row>& selected_inside,meter&,uint64_t& node_class_cells) noexcept;
// One physical traversal extracts both raw selected-cut rows. The caller
// accounts the completed second-row copies, including a failed tile prefix.
bool inside_pair_tile(const rs_fold&,const rs_tree&,const fixed_tree&,uint64_t second_cut,
    uint64_t first_class,uint64_t count,uint64_t stride,buffer<message>&,
    buffer<cost_row>&,buffer<cost_row>&,meter&,uint64_t& node_class_cells,uint64_t& second_rows) noexcept;

// Caller supplies unique_nodes*stride messages. Every class/root response is
// read from its root message after this complete tile; no outside/reference
// closure or weight enters these unweighted inside messages.
bool inside_dag_tile(const rs_fold& mask_owner,const rs_tree& global_classes,
    const inside_dag&,uint64_t first_class,uint64_t count,uint64_t stride,
    buffer<message>&,meter&,uint64_t& node_class_cells) noexcept;

// One proven unchanged internal cut is a childless boundary in this otherwise
// ordinary parent-before-child skeleton. The owning constructor validates its
// ordered subtree; this kernel verifies observation/class rows at injection.
bool inside_boundary_tile(const rs_fold& mask_owner,const rs_tree& global_classes,
    const fixed_tree& skeleton,const rs_context& original_inside,uint64_t first_class,uint64_t count,uint64_t stride,
    buffer<message>&,buffer<cost_row>& selected_inside,meter&,uint64_t& node_class_cells,
    uint64_t& reused_classes) noexcept;

// The constructor proves a second, disjoint unchanged subtree. Only the primary
// cut supplies selected_inside; both roles contribute raw inside messages.
bool inside_two_boundary_tile(const rs_fold& mask_owner,const rs_tree& global_classes,
    const fixed_tree& skeleton,const rs_context& primary_inside,uint64_t auxiliary_cut,
    const rs_context& auxiliary_inside,uint64_t first_class,uint64_t count,uint64_t stride,
    buffer<message>&,buffer<cost_row>& selected_inside,meter&,uint64_t& node_class_cells,
    uint64_t& reused_classes) noexcept;
bool inside_active_profile_tile(const rs_fold&,const rs_tree&,const fixed_tree&,const rs_context& primary_inside,
    const rs_context* auxiliary_inside,uint64_t auxiliary_cut,inside_profile_tile&,uint64_t first_class,
    uint64_t count,uint64_t stride,buffer<message>&,buffer<cost_row>&,meter&,uint64_t& node_class_cells,
    uint64_t& reused_classes) noexcept;

} // namespace ogi_phylo::rs_context_detail
