#pragma once
#include "larch3_grammar_experiment.hpp"
#include <ogi_phylo/leaf_set.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/native_witness.hpp>
#include <ogi_phylo/native_grammar_profile_bank.hpp>
#include <ogi_phylo/native_grammar_literal.hpp>
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
namespace grammar_endpoint {
using namespace grammar_experiment;
enum class recipe_policy : uint8_t {controls,production,both};
enum class port_selection : uint8_t {ready,goal};
struct settings {
 const char* source{};const char* prefix{};bool replay{true},reference{true},attribution{true};recipe_policy policy{};
 port_selection selection{};const char* focus_basis{};const char* focus_names[128]{};uint64_t focus_id{none},focus_count{};
 uint64_t work{20000000000ULL},ns{120000000000ULL},discovery{100000000},call{200000000},outside{200000000};
 uint64_t cuts{4},minimum{4},maximum{128},macros{6},candidates{256},bits{6},subsets{64},orders{2};
 uint64_t expected_start{none},expected_target{none};
 uint64_t production_nodes{32},production_edges{256};
};
struct memory {
 roles common;memory_budget target{512*mib},endpoint{512*mib},merge{gib},reference{512*mib},facts{256*mib},preparation{256*mib},profiles{256*mib};
 uint64_t reservation() const noexcept;bool retired() const noexcept;void report(report_file&) const noexcept;
};
struct meter {
 settings p;ledger total,discovery;uint64_t began,start_score{none},target_score{none};report_file& out;
 uint64_t recipe_count{},cut_count{},subset_count{},order_count{},initial_value{none},final_value{none},lower{},upper{none};
 bool source_member{},reference_member{},target_member{},value_exact{},production_capped{};
 uint64_t focus_target{none},focus_target_bytes{},focus_basis_bytes{},focus_comparison_work{};bool focus_bound{};
 meter(const settings& s,report_file& f) noexcept:p{s},total{s.work,0},discovery{s.discovery,0},began{clock_ns()},out{f}{}
 bool take(uint64_t,error&,bool discover=false) noexcept;
 uint64_t available() const noexcept{return total.remaining();}
 uint64_t call() const noexcept{return smaller(p.call,available());}
};
struct group {uint64_t parent{},clade{},begin{},count{};leaf_set_handle leaves{};};
struct shape {
 memory_budget& owner;const graph* source{};buffer<leaf_set_handle> leaves;buffer<uint64_t> offsets,sorted;buffer<group> groups;
 explicit shape(memory_budget& m) noexcept:owner{m},leaves{m},offsets{m},sorted{m},groups{m}{}
};
class universe {
 const graph* original_{};memory_budget& memory_;storage_pool pool_;leaf_set_store sets_;buffer<uint64_t> names_,owners_;buffer<leaf_set_handle> blocks_;
 public:
 explicit universe(memory_budget& m) noexcept:memory_{m},names_{m},owners_{m},blocks_{m}{}
 bool initialize(const graph&,meter&,error&) noexcept;
 void report(meter&) const noexcept;
 bool build(const graph&,shape&,memory_budget&,meter&,error&,bool tree=false) noexcept;
 bool partition(const shape&,uint64_t,const shape&,uint64_t,meter&,error&) const noexcept;
 bool unite(leaf_set_handle,leaf_set_handle,leaf_set_handle&,bool&,meter&,error&) noexcept;
 bool resolve_focus(const shape&,const settings&,uint64_t&,const char*&,meter&,error&) noexcept;
};
struct match_row {uint64_t target{},first{},count{};};
class membership {
 const shape& source_;const shape& target_;meter& work_;memory_budget& memory_;uint64_t covered_{};
 public:
 buffer<match_row> rows;buffer<uint64_t> first,count,choices,target_order;buffer<uint8_t> targets;
 membership(const shape& s,const shape& t,memory_budget& m,meter& w) noexcept:source_{s},target_{t},work_{w},memory_{m},rows{m},first{m},count{m},choices{m},target_order{m},targets{m}{}
 bool initialize(error&) noexcept;
 bool has(uint64_t,uint64_t,uint64_t&,error&) const noexcept;
 bool witness(uint64_t,uint64_t,buffer<uint64_t>&,error&) const noexcept;
 uint64_t covered() const noexcept;
 bool report(const char*,uint64_t,uint64_t,buffer<uint64_t>*,report_file&,error&) const noexcept;
};
struct cut {native_grammar_port port{};uint64_t root{},target{},leaves{},missing{};};
struct node_ref {uint64_t base{none},creator{none},connector{none};};
struct edge_ref {node_ref parent{},child{};uint64_t clade{none},captured{none};};
struct frozen_family {node_ref parent{};uint64_t clade{},first{},count{};bool post{};};
struct recipe {
 native_grammar_patch_request actual{};uint64_t cut_id{},dependencies{},nodes[128]{},node_count{},old_nodes{},old_edges{},added_edges{};
 node_ref parent{},root{},donors[3]{};edge_ref nested{},second{};frozen_family families[12]{};uint64_t family_count{};
 bool production{};uint64_t production_first{},production_count{},production_children{},production_child_count{},witness_first{},witness_count{},root_local{none};
};
struct recipe_receipt : native_grammar_patch_report {uint64_t production_nodes[128]{};uint64_t production_count{};bool production{};};
struct production_child {node_ref node{};uint64_t local{none};};
struct production_row {uint64_t target{},first{},count{};};
struct production_inventory {
 buffer<production_row> rows;buffer<production_child> children;buffer<edge_ref> witnesses;
 explicit production_inventory(memory_budget& m) noexcept:rows{m},children{m},witnesses{m}{}
};
struct production_plan {
 buffer<production_row> rows;buffer<uint64_t> children,witnesses;uint64_t root{none},reused{},edges{};bool changed{};
 uint64_t blocker_node{none},blocker_target{none};
 explicit production_plan(memory_budget& m) noexcept:rows{m},children{m},witnesses{m}{}
};
// One explicit immutable Current epoch. Reset before adoption/retirement; the
// object is branch-local and dies before its Source slots, never a pointer cache.
struct production_epoch {
 native_grammar_literal_preparation core;native_grammar_literal_preparation_report observed{};
 const graph* current{};memory& mem;meter& shared;uint64_t branch{},generation{},limit{},charged{},initialization_work{};
 bool attempted{},ready{},inspected{};error problem{};
 production_epoch(memory& m,meter& w,uint64_t b) noexcept:mem{m},shared{w},branch{b}{}
 ~production_epoch();
 bool ensure(const graph&,bool,uint64_t,error&) noexcept;
 uint64_t allowance(bool,uint64_t) const noexcept;
 bool account(uint64_t,bool,error&) noexcept;
 void reset() noexcept;
};
struct goal_obligation {
 cut actual{};uint64_t parent_record{none},blocker{none},blocker_target{none};bool carrier{},continued{};
};
struct goal_state {
 buffer<goal_obligation> obligations;buffer<uint64_t> target_rank;uint64_t target{none},placement_target{none},used{},probes{};
 uint64_t carrier_candidates{},eligible_ports{};
 bool attempted{},regional_member{},truncated{},unsupported{};const char* status{"no_goal"};
 explicit goal_state(memory_budget& m) noexcept:obligations{m},target_rank{m}{}
};
bool port_contains(const graph&,uint64_t,uint64_t,uint64_t,const membership&,meter&,error&,bool&) noexcept;
bool select_goal(const shape&,const shape&,const membership&,const buffer<uint64_t>&,const buffer<uint64_t>&,universe&,buffer<cut>&,goal_state&,memory&,meter&,error&) noexcept;
bool refresh_goal(const graph&,const shape&,const shape&,const membership&,universe&,production_epoch&,buffer<cut>&,goal_state&,memory&,meter&,uint64_t,error&) noexcept;
void report_goal(const goal_state&,bool,const buffer<cut>&,meter&) noexcept;
void report_focus(meter&,const char*,uint64_t,uint64_t,bool) noexcept;
bool plan_production(const graph&,const shape&,const shape&,const membership&,const cut&,universe&,production_epoch&,production_plan&,memory&,meter&,error&) noexcept;
bool freeze_production(const graph&,const production_plan&,const cut&,uint64_t,const buffer<recipe>&,uint64_t,uint64_t,
 production_inventory&,recipe&,memory&,meter&,error&) noexcept;
bool build_production(const graph&,const shape&,const shape&,universe&,production_epoch&,const recipe&,const production_inventory&,const recipe_receipt*,uint64_t,
 graph&,const load_options&,recipe_receipt&,memory&,meter&,error&) noexcept;
struct value {uint64_t lower{},upper{none};bool exact{},upper_available{},member{},fixed{true},feasible{true},complete{},constructed{};};
bool parse(int,char**,settings&) noexcept;void usage() noexcept;
void request_fields(json_row&,const native_grammar_patch_request&) noexcept;
const char* producer(native_grammar_patch_kind) noexcept;
bool input_check(const graph&,const graph&,bool,memory&,meter&,uint64_t&,error&) noexcept;
bool save(const graph&,const char*,memory&,meter&,error&) noexcept;
bool execute(const char*,const char*,memory&,meter&,error&) noexcept;
bool replay(const graph&,const graph&,const graph&,universe&,const shape&,const shape&,memory&,meter&,error&) noexcept;
}
