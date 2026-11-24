#pragma once
#include <ogi_phylo/native_context_search.hpp>
#include <ogi_phylo/rs_tree.hpp>
#include <ogi/sort.hpp>
#include "native_context_witness_internal.hpp"
#include <ogi_phylo/native_context_local.hpp>

namespace ogi_phylo {enum class native_context_preparation_mode : uint8_t;struct native_context_boundary_batch_report;}
namespace ogi_phylo::native_context_detail {
struct active_profile_request;
constexpr uint64_t none=native_context_none,infinity=__UINT64_MAX__/4;
using local_node=native_context_node;
struct pattern {uint64_t row{},weight{};};
struct word {uint64_t valid{},uniform{};};
struct saved_node {uint64_t id{};local_node value{};};
struct edit {saved_node saved[16]{};size_t count{};uint64_t root{},old_changed{none},graft{none};bool active{};};
struct publication_result {
  uint64_t score{},ua_score{},copy_bytes{},work{},ns{};
  fitch_metrics assignment{};fitch_validation_metrics verification{};
  bool published{},whole_verified{};
};
struct state;
struct retained_outcome {
  native_context_outcome provenance{};uint64_t root{},key_count{},clade_count{};bool active{};
  native_context_local_origin local_origin{native_context_local_origin::accepted};
  uint64_t response_inside{};
};
struct outcome_retirement_sample {
  memory_budget& memory;native_context_outcome_report* report{};
  ~outcome_retirement_sample() noexcept;
};
struct outcome_store {
  memory_budget memory;
  // Reverse destruction order: buffers, sample, then the private budget.
  outcome_retirement_sample retirement;
  buffer<local_node> topologies;
  buffer<uint64_t> keys,clades,order,minimum,stack,children,key,bits,clade_ids,signature;
  buffer<uint64_t> responses,response,primary_response;
  retained_outcome records[native_context_max_outcomes]{};
  uint64_t selected[native_context_max_outcomes]{},selected_count{},slots{},leaf_words{},key_stride{},clade_stride{},count{},key_count{},clade_count{};
  bool active{},capturing{},capture_closed{};
  uint64_t response_stride{},response_inside{},primary_inside{};
  bool response_active{},primary_response_ready{};
  explicit outcome_store(native_context_outcome_limits) noexcept;
  bool take(state&,uint64_t=1) noexcept;void refuse(state&,error) noexcept;
  void release(state&) noexcept;
  void initialize(state&) noexcept;bool describe(state&,const local_node*,uint64_t) noexcept;
  bool compare_rows(state&,const uint64_t*,const uint64_t*,int&) noexcept;
  bool distance(state&,const uint64_t*,uint64_t,const uint64_t*,uint64_t,uint64_t&) noexcept;
  bool equal_key(state&,uint64_t,bool&) noexcept;
  void disable_response(state&,error) noexcept;bool take_response(state&,uint64_t=1) noexcept;
  bool make_response(state&,uint64_t,uint64_t,bool) noexcept;
  bool copy_response(state&,uint64_t*,const uint64_t*) noexcept;
  bool equal_response(state&,const uint64_t*,uint64_t,const uint64_t*,uint64_t,bool&) noexcept;
  bool novel_response(state&,const uint64_t*,uint64_t,uint64_t,bool&) noexcept;
  void remember_primary(state&,uint64_t,bool) noexcept;
  void observe(state&,native_context_event_kind,uint64_t,uint64_t) noexcept;
  void consider(state&,const local_node*,uint64_t,native_context_outcome,native_context_local_origin,bool=false) noexcept;
  void capture(state&,uint64_t) noexcept;
  void finish(state&) noexcept;void publish(state&,const load_options&) noexcept;
};
struct state {
  const graph& witness;uint64_t target;memory_budget& owner;memory_budget& scratch;
  native_context_limits limits;native_context_report& report;error& err;ogi::stop_token cancellation;
  rs_tree observations{};
  const witness_data* shared_witness{};const state* prepared_source{};
  buffer<uint64_t> witness_logical,witness_local,local_witness,leaf_ids,leaf_ordinal,path;
  buffer<uint8_t> member,raw_masks,raw_outside,boundary_masks,variable;
  buffer<uint64_t> raw_classes;
  buffer<uint64_t> raw_weights,active_rows;
  buffer<pattern> patterns;buffer<word> words;
  buffer<uint64_t> leaf_planes,outside_planes,column_weights;
  buffer<local_node> identity,nodes,best_nodes;
  buffer<uint64_t> masks,trial_masks,costs,trial_costs,dirty,done,dirty_list,remaining,queue,pool;
  buffer<uint64_t> key,keys,key_offsets,key_counts,minimum,sort_children;
  native_context_warm_starts warm_plan{};buffer<local_node> warm_nodes;
  uint64_t warm_roots[native_context_max_warm_starts]{},warm_inputs[native_context_max_warm_starts]{},warm_scores[native_context_max_warm_starts]{},warm_count{};
  outcome_store outcomes;
  native_context_local_policy local_policy{};native_context_local_report* local_report{};
  uint64_t active_start{},active_step{};
  uint64_t root{},identity_root{},best_root{},slots{},word_count{},base_internal{},current_score{},best_score{},generation{},rng{},began{},outside_constant{};
  bool halted{},preparing{true};
  uint64_t inactive_total{},active_identity_total{},variable_count{},variable_sites{};
  bool projected{},variable_statistics{};
  state(const graph&,uint64_t,memory_budget&,memory_budget&,native_context_limits,native_context_report&,error&,ogi::stop_token) noexcept;
  bool take(uint64_t n=1) noexcept;bool boundary() noexcept;bool arithmetic(uint64_t&,uint64_t) noexcept;
  const state& basis() const noexcept {return prepared_source?*prepared_source:*this;}
  const rs_tree& observed() const noexcept {return prepared_source?prepared_source->observed():shared_witness?shared_witness->observations:observations;}
  uint64_t logical_leaf(uint64_t id) const noexcept {return prepared_source?prepared_source->logical_leaf(id):shared_witness?shared_witness->logical[size_t(id)]:witness_logical[size_t(id)];}
  const buffer<uint64_t>& leaves() const noexcept {return basis().leaf_ids;}
  const buffer<uint64_t>& ordinals() const noexcept {return basis().leaf_ordinal;}
  const buffer<uint8_t>& members() const noexcept {return basis().member;}
  bool prepare_target() noexcept;bool prepare(bool boundary_only=false) noexcept;
  bool prepare_search(uint64_t extent=0) noexcept;bool prepare_warm() noexcept;
  bool initialize_cache() noexcept;bool seed(uint64_t) noexcept;
  bool canonical_key() noexcept;bool duplicate_seed(bool&) noexcept;
  void notify(native_context_event_kind,uint64_t,uint64_t,uint64_t,uint64_t=none,uint64_t=none,bool=false) noexcept;
  uint64_t weighted(uint64_t,uint64_t) const noexcept;uint64_t mask_at(uint64_t,uint64_t,uint64_t,bool) const noexcept;
  bool calculate(uint64_t,bool,uint64_t&) noexcept;uint64_t attached(uint64_t,bool) const noexcept;
  bool legal(uint64_t,uint64_t,bool) noexcept;
  bool save_for_edit(edit&,uint64_t) noexcept;
  bool replace_slot(edit&,uint64_t,uint64_t,uint64_t,const local_node&) noexcept;
  bool begin(uint64_t,uint64_t,edit&) noexcept;
  bool begin_exchange(uint64_t,uint64_t,edit&) noexcept;
  void rollback(edit&) noexcept;
  bool evaluate(edit&,uint64_t&) noexcept;bool retain_best(uint64_t,bool=false) noexcept;bool commit(edit&,uint64_t) noexcept;
  bool query(uint64_t,uint64_t,bool,uint64_t&,bool&) noexcept;
  bool accept_pair(uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,bool) noexcept;
  bool full_round(uint64_t,uint64_t,bool&) noexcept;bool nni_round(uint64_t,uint64_t,bool&) noexcept;bool sampled_round(uint64_t,uint64_t,bool&) noexcept;
  bool exchange_round(uint64_t,uint64_t,bool&) noexcept;
  bool search() noexcept;bool publish(graph&,const load_options&) noexcept;
  bool publish_local(const local_node*,size_t,uint64_t,uint64_t,graph&,const load_options&,uint64_t,publication_result&,error&) noexcept;
  uint64_t draw(uint64_t) noexcept;
};
bool context_class_dp(const state&,uint64_t,uint64_t*,uint64_t&,context_work&) noexcept;
bool context_class_outside(state&,uint64_t,const uint64_t*,context_work&) noexcept;
bool finish_context_outside(state* const*,size_t,uint64_t,context_work&) noexcept;
bool prepare_context_outside(state* const*,size_t,context_work&,uint64_t& shared_work,uint64_t* processed=nullptr) noexcept;
bool prepare_context_active(state* const*,size_t,uint64_t,native_context_preparation_mode,const active_profile_request&,
    context_work&,native_context_boundary_batch_report&) noexcept;
bool map_context_tree(const state&,const graph&,buffer<local_node>&,uint64_t&,uint64_t&,context_work&) noexcept;
bool search_context_local(const state&,const native_context_boundary*,memory_budget&,memory_budget&,native_context_limits,
    native_context_warm_starts,native_context_local_policy,native_context_local_report&,error&,ogi::stop_token) noexcept;
bool materialize_context_local(const state&,const native_context_local_topology&,graph&,const load_options&,memory_budget&,
    uint64_t,native_context_local_materialization_report&,error&,ogi::stop_token) noexcept;
bool capture_context_responses(const state& prepared,const native_context_boundary*,const native_context_local_batch&,
    native_context_response_capture,native_context_response_report&,error&,ogi::stop_token) noexcept;
}
