#pragma once
#include <ogi_phylo/native_grammar_patch.hpp>
#include <ogi_phylo/native_context_witness.hpp>
#include <ogi_phylo/native_chart_part.hpp>
#include <ogi_phylo/fitch.hpp>
#include <stdio.h>

namespace grammar_experiment {
using namespace ogi_phylo;
inline constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20,gib=uint64_t{1}<<30;
inline constexpr uint64_t source_nodes=1000000,source_edges=4000000;
inline bool finite(uint64_t n) noexcept {return n&&n!=none;}
inline uint64_t smaller(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
struct json_row {
 FILE* file;bool& okay;
 json_row(FILE*,bool&,const char*) noexcept;
 ~json_row();
 void string(const char*) noexcept;void key(const char*) noexcept;
 void u(const char*,uint64_t) noexcept;void b(const char*,bool) noexcept;void s(const char*,const char*) noexcept;
};
struct report_file {
 FILE* stream{};bool okay{true};
 ~report_file();bool open(const char*,error&) noexcept;bool finish(error&) noexcept;
 void problem(const char*,const error&) noexcept;
};
struct options {
 uint64_t bank{16},min_leaves{4},max_leaves{128},discovery_limit{256},expected_score{11870};
 uint64_t chart_work{200000000000ULL},local_work{200000000},outside_work{200000000};
 uint64_t proposal_work{3200000000ULL},discovery_work{100000000},scan_ns{30000000000ULL};
 const char* output_prefix{};bool spr_only{};
};
bool parse(int,char**,options&) noexcept;void usage() noexcept;
struct roles {
 memory_budget source{512*mib},witness{512*mib},baseline{512*mib};
 memory_budget base_chart{2*gib},repair_chart{2*gib},outside{256*mib};
 memory_budget candidate0{512*mib},candidate1{512*mib},query{512*mib};
 memory_budget metadata{128*mib},witness_preparation{128*mib};
 memory_budget local_graph{256*mib},local_chart{256*mib},local_scratch{128*mib};
 memory_budget raw{512*mib},assigned{512*mib},verification{256*mib},writer{16*mib};
 uint64_t reservation() const noexcept;void budgets(report_file&) const noexcept;bool retired() const noexcept;
};
load_options loading(memory_budget&) noexcept;fitch_options assignment() noexcept;
dag_fitch_chart_limits chart_limits(uint64_t,bool local=false) noexcept;
struct ledger {
 uint64_t limit{},spent{};
 uint64_t remaining() const noexcept {return spent<limit?limit-spent:0;}
 bool debit(uint64_t,error&) noexcept;
};
bool load(const char*,graph&,memory_budget&,report_file&,const char*,error&) noexcept;
bool check_witness(const graph&,const graph&,graph&,roles&,const options&,report_file&,error&) noexcept;
void chart_report(report_file&,const char*,uint64_t,const dag_fitch_chart_metrics&,uint64_t,uint64_t) noexcept;
bool baseline_chart(const graph&,dag_fitch_chart&,memory_budget&,memory_budget&,const options&,dag_fitch_chart_metrics&,report_file&,const char*,error&) noexcept;
bool soft_stop(uint64_t,const options&) noexcept;
native_chart_part_extraction_limits extraction(uint64_t) noexcept;
// Geometry only. One typed port, every existing root alternative in that group,
// stored nested edges then A/C and B/C reassociations. No score-based reselection.
bool discover(const graph&,const native_context_witness&,const options&,roles&,ledger&,uint64_t,
 buffer<native_grammar_patch_request>&,uint64_t&,report_file&,error&) noexcept;
bool local_basis(const graph&,const buffer<dag_fitch_chart_pattern_descriptor>&,buffer<uint64_t>&,
 buffer<uint64_t>&,buffer<uint8_t>&,ledger&,error&) noexcept;
bool region_edges(const dag_fitch_chart&,uint64_t state,const buffer<uint64_t>&,
 buffer<uint64_t>&,memory_budget&,ledger&,error&) noexcept;
bool witness_from_edges(const graph&,const graph&,const buffer<uint64_t>&,uint64_t,
 roles&,ledger&,const options&,report_file&,error&,uint64_t max_call_work=200000000) noexcept;
bool save_family(const graph&,roles&,const options&,report_file&,error&) noexcept;
bool run_spr(const graph&,const graph&,uint64_t,uint64_t,const options&,roles&,ledger&,report_file&,error&) noexcept;
} // namespace grammar_experiment
