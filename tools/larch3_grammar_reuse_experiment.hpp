#pragma once
#include "larch3_grammar_experiment.hpp"
#include <ogi_phylo/native_grammar_outside.hpp>
#include <ogi_phylo/native_grammar_profile_bank.hpp>

// Public executable contract for independent black-box tests:
// larch3-grammar-reuse-experiment SOURCE WITNESS REPORT [--output-prefix P]
// [--screen-only] [--expected-score N] [--scan-seconds N]. REPORT is exclusive
// JSONL. screen_summary.qualified requires complete outside>=2 and at least4
// changed distinct structural attachments. No qualifying port gives summary
// qualified=false,stop="no_qualifying_port", without pair comparisons/artifacts.
// Qualified complete execution emits two patch_comparison directions per bank
// proposal (complete,observations_preserved,productions_preserved), one complete
// equal profile_comparison, and comparison with repair_exact,
// outside_exact_for_accumulated_bank,equal and the compared numerical values.
// summary includes qualified,complete,stop,bank,patch_pairs_complete,
// profile_pairs_complete,root_comparisons,selected_context_verified,
// final_repair_exact. retirement includes execute_succeeded and enforced
// all_owned_roles_retired. Optional P.family.pb is the owned final grammar and
// P.context.pb a freshly assigned/independently verified whole Source-member
// tree. Exit0 includes honest caps/noqualifier;1 semantic/IO/ownership;2 CLI.
// --screen-mode materialize|preflight|paired controls structural screening
// (materialize is the initial default). --replay-port P:C restricts the
// catalogue to one actual proper Source port, preserving raw request order.
// Paired screening uses independent serial owners on the same raw prefix.
// screen_decision gives the full tuple, mode, complete decision and build flag.
// screen_arm gives attempts/decision/build/clone counts and complete phase cost;
// screen_mode_comparison gives complete/equal tuple+bank parity, and
// screen_source_comparison gives bidirectional final grammar equality.
// Unknown prefixes never grant complete parity. Qualification is unchanged.
// Explicit replay audits the raw structural prefix even when outside width or
// changed-count qualification fails; it does not authorize numerical queries
// or publication for an unqualified port. Decision/mode fields are strings:
// changed|represented|unsupported|unavailable and materialize|preflight.

namespace grammar_reuse_experiment {
using namespace grammar_experiment;
enum class structural_screen_mode : uint8_t {materialize,preflight,paired};
struct policy {
 options common{};
 uint64_t max_ports{4},screen_work{3200000000ULL},pair_work{6400000000ULL};
 bool screen_only{},replay_port{};
 structural_screen_mode screen_mode{structural_screen_mode::materialize};
 native_grammar_port replay{};
};
struct extra_roles {
 memory_budget preparation{256*mib},profiles{256*mib};
 uint64_t reservation() const noexcept {return preparation.limit()+profiles.limit();}
 bool retired() const noexcept {return !preparation.current()&&!profiles.current();}
 void report(report_file&) const noexcept;
};
struct port_plan {
 native_grammar_port port{};uint64_t root{},leaves{},pressure{},carrier{none},recipes{},raw_count{};
 native_grammar_patch_request recipe[16]{},raw[256]{};
};
struct screen_result {
 port_plan selected{};uint64_t matched_ports{},examined_ports{},changed{},attempted{},discovery_work{},work{},ns{};
 bool qualified{},capped{},deadline{},geometry_prefix_capped{};
};
bool parse_cli(int,char**,policy&) noexcept;void usage_cli() noexcept;
void patch_event(report_file&,const char*,uint64_t,uint64_t,const native_grammar_patch_report&,uint64_t,const error&) noexcept;
void preparation_event(report_file&,const char*,uint64_t,const native_grammar_patch_preparation_report&,uint64_t) noexcept;
bool screen(const graph&,const graph&,const dag_fitch_chart&,const policy&,roles&,extra_roles&,
 native_grammar_outside&,screen_result&,report_file&,error&) noexcept;
struct cold_local {
 graph local;buffer<uint64_t> nodes,edges,active,terminals;buffer<uint8_t> masks;
 dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};uint64_t root{none};
 cold_local(roles& r) noexcept:nodes{r.local_graph},edges{r.local_graph},active{r.local_scratch},terminals{r.local_scratch},masks{r.local_scratch}{}
};
bool prepare_cold_local(const graph&,uint64_t,uint64_t,const buffer<dag_fitch_chart_pattern_descriptor>&,
 const policy&,roles&,ledger&,cold_local&,report_file&,error&) noexcept;
bool compare_profiles(const cold_local&,const native_grammar_profile_bank&,uint64_t,uint64_t,
 const buffer<dag_fitch_chart_pattern_descriptor>&,uint64_t,const policy&,ledger&,report_file&,error&) noexcept;
bool compare_patch_graphs(const graph&,uint64_t,const graph&,uint64_t,uint64_t,roles&,ledger&,report_file&,error&) noexcept;
} // namespace grammar_reuse_experiment
