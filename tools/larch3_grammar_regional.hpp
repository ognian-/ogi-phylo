#pragma once
#include "larch3_grammar_experiment.hpp"
#include <ogi_phylo/native_grammar_literal.hpp>
#include <ogi_phylo/native_context_boundary.hpp>
#include <ogi_phylo/native_context_response.hpp>
#include <ogi_phylo/native_witness.hpp>
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include <string.h>

namespace grammar_regional {
using namespace grammar_experiment;
struct settings {
 uint64_t work{20000000000ULL},ns{120000000000ULL},call{200000000},search_work{2000000000};
 uint64_t trials{1000000},accepts{100000},starts{},rounds{},sampled{40},seed{1};
 uint64_t minimum{40},maximum{150},regions{8},outcomes{3},macros{4},production_nodes{32},production_edges{256};
 native_context_engine engine{native_context_engine::automatic};
 bool multifurcation_exchange{};
 uint64_t carriers[8]{},carrier_count{};const char* prefix{};
};
struct native_usage {uint64_t peak{},current{},copies{};bool saturated{},drained{true};};
struct memory {
 memory_budget source{512*mib},input_witness{512*mib},working_witness{512*mib},chart{2*gib};
 memory_budget candidate0{512*mib},candidate1{512*mib},query{512*mib},metadata{128*mib};
 memory_budget witness_preparation{128*mib},boundaries{512*mib},boundary_scratch{128*mib};
 memory_budget search{512*mib},search_scratch{256*mib},topology_capture{32*mib},response_copy{128*mib};
 memory_budget local_literal{256*mib},literal_preparation{256*mib},literal_plan{128*mib},witness_map{128*mib};
 memory_budget raw{512*mib},publication{512*mib},verification{256*mib},writer{16*mib};
 native_usage retention{},response{},response_scratch{};
 static constexpr uint64_t reservation=9088*mib;
 bool retired() const noexcept;void report(report_file&) const noexcept;
};
struct meter {
 const settings& p;report_file& out;ledger work;uint64_t began,trials{},accepted{};
 meter(const settings& a,report_file& b) noexcept:p{a},out{b},work{a.work,0},began{clock_ns()}{}
 bool live(error&) const noexcept;bool debit(uint64_t,error&) noexcept;
 uint64_t remaining() const noexcept {return work.remaining();}
 uint64_t call() const noexcept {return smaller(p.call,remaining());}
 uint64_t ns_remaining() const noexcept {const auto n=clock_ns()-began;return n<p.ns?p.ns-n:0;}
};
struct region {
 uint64_t ordinal{},carrier{},carrier_wire{none},leaves{},nodes{},selected_edge{none};
 uint64_t parent_input_wire{none},anchor_input_wire{none};native_grammar_literal_port port{};
};
struct captured {
 buffer<native_context_node> nodes;buffer<native_context_response_cell> cells;buffer<uint64_t> sites;
 native_context_local_topology topology{};const graph* witness{};uint64_t index{},inside{},copy_work{},copy_bytes{};
 bool copied{},response_ready{};
 captured(memory& m) noexcept:nodes{m.topology_capture},cells{m.response_copy},sites{m.response_copy}{}
 void reset(memory& m) noexcept {nodes=buffer<native_context_node>{m.topology_capture};cells=buffer<native_context_response_cell>{m.response_copy};sites=buffer<uint64_t>{m.response_copy};topology={};witness=nullptr;index=inside=copy_work=copy_bytes=0;copied=response_ready=false;}
 native_context_local_topology view() const noexcept {auto r=topology;r.nodes=nodes.data();r.node_count=nodes.size();return r;}
};
struct captures {
 captured rows[16];uint64_t count{};
 explicit captures(memory& m) noexcept:rows{captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m},captured{m}}{}
 void reset(memory& m) noexcept {for(auto& r:rows)r.reset(m);count=0;}
};
struct statistics {
 uint64_t selected{},attempted{},completed{},censored{},macros{},initial{none},value{none},working{none},working_ua{none};
 bool exact{},source_member{},dense{},schedule_complete{},complete{},capped{},published{},whole_verified{};
 const char* stop{"bounded_complete"};
};
void phase(meter&,const char*,const char*,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,bool=true,bool=true) noexcept;
bool perform_search(const graph& working,const region&,const native_context_boundary&,
 memory&,meter&,captures&,native_context_local_report&,statistics&,error&) noexcept;
bool parse(int,char**,settings&) noexcept;void usage() noexcept;
bool execute(const char*,const char*,memory&,meter&,statistics&,error&) noexcept;
}
