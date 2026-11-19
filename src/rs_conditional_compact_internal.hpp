#pragma once
#include <ogi_phylo/rs_conditional_chart.hpp>
#include "rs_conditional_reuse_internal.hpp"

namespace ogi_phylo::rs_conditional_chart_detail::compact {
// Query-local compiled coordinates and complete class-major numerical rows.
// OWNER is the existing LOCAL_OWNER role; temporary/runtime banks use SCRATCH.
// Source grammar is borrowed only until prepare completes. No whole donor,
// paused cursor or numerical authority escapes this owner.
class prepared_query {
  enum class kind : uint8_t {fixed,path,binary,port,choice};
  struct operation {kind type{};uint64_t left{},right{},first{},count{},record{};};
  struct partition {uint64_t first[2]{},count[2]{};};
  struct port {uint64_t node{},first{},count{};};
  struct fixed_instruction {uint64_t leaf{__UINT64_MAX__},left{},right{};};
  struct region {uint64_t first{},count{};};
  struct record {kind type{};uint64_t first{},count{};};
  struct selected {uint64_t partition{},left{},right{};bool fixed{};};
  struct reference_change {uint64_t node{};bool increase{};};
  memory_budget& owner_;memory_budget& scratch_;
  const rs_envelope_detail::query* source_{};const rs_fold* carrier_{};
  const rs_tree* observations_{};const void* version_{};
  uint64_t root_{__UINT64_MAX__},classes_{},maximum_region_{},width_{};
  bool compiled_{},ready_{},selected_{},tile_ready_{},selection_initialized_{};
  buffer<operation> operations_;buffer<partition> partitions_;buffer<port> ports_;
  buffer<uint64_t> alternatives_,path_regions_;buffer<fixed_instruction> instructions_;
  buffer<region> regions_;buffer<record> records_;buffer<transfer> rows_;
  buffer<selected> selectors_,staged_selectors_;buffer<uint8_t> expanded_;
  buffer<uint64_t> references_,active_,indices_,changed_;buffer<reference_change> pending_;
  buffer<message> plane_;
  response_reuse reuse_;
  response_metrics responses_{};rs_conditional_compact_metrics progress_{};
  bool fixed_region(uint64_t,uint64_t&,meter&) noexcept;
  bool region_value(uint64_t,uint64_t,buffer<message>&,message&,meter&) noexcept;
  bool port_value(const operation&,uint64_t,uint64_t,uint64_t,message&,meter&) noexcept;
  bool append_message(buffer<message>&,const message&,meter&) noexcept;
  bool prepare_reuse(meter&) noexcept;
  bool queue_reference(uint64_t,bool,meter&) noexcept;
  bool queue_inputs(uint64_t,bool,meter&) noexcept;
  bool drain_references(meter&) noexcept;
  bool copies(uint64_t,uint64_t,meter&) noexcept;
  void observe() noexcept;
 public:
  prepared_query(memory_budget& owner,memory_budget& scratch) noexcept;
  prepared_query(const prepared_query&)=delete;prepared_query& operator=(const prepared_query&)=delete;
  bool compile(const rs_envelope_detail::query&,uint64_t root,const buffer<uint64_t>& port_nodes,
      const void* version,const rs_fold&,meter&) noexcept;
  bool prepare(uint64_t width,meter&) noexcept;
  bool select_prefix(const rs_conditional_chart_choice*,size_t,meter&) noexcept;
  bool evaluate_tile(const void* version,const rs_fold&,uint64_t first,uint64_t count,uint64_t width,
      meter&,uint64_t& node_class_cells) noexcept;
  const message* root_response(uint64_t column) const noexcept;
  const rs_conditional_compact_metrics& metrics() noexcept {observe();return progress_;}
};
} // namespace ogi_phylo::rs_conditional_chart_detail::compact
