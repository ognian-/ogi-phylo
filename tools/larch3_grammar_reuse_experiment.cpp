#include "larch3_grammar_reuse_experiment.hpp"
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
#include <ogi_phylo/native_witness.hpp>

using namespace grammar_reuse_experiment;
namespace {
struct pair_result {
 uint64_t attempted{},patch_pairs{},profile_pairs{},root_comparisons{},queries{},prediction{},selected_total{none},selected_proposal{none};
 uint64_t work{},ns{},outside_choices{},novelty_measurements{},novelty_unknown{};bool complete{},capped{},deadline{},selected_verified{},novelty_initialized{};
 const char* stop{"paired_complete"};
};
void profile_event(report_file& out,const char* phase,uint64_t index,const native_grammar_profile_bank_report& p,uint64_t delta,uint64_t ns) noexcept {
 json_row row{out.stream,out.okay,"profile_bank"};row.s("phase",phase);row.u("proposal",index);row.u("work",p.work);row.u("work_delta",delta);row.u("ns",ns);row.u("rows",p.pending_rows);
 row.u("imported_nodes",p.imported_nodes);row.u("imported_rows",p.imported_rows);row.u("reused_nodes",p.reused_nodes);row.u("composed_nodes",p.composed_nodes);row.u("composition_rows",p.composition_rows);
 row.u("cached_families",p.cached_families);row.u("family_hits",p.family_hits);row.u("family_profile_rows",p.family_profile_rows);row.u("products",p.products);row.u("states",p.states);
 row.u("copy_bytes",p.copy_bytes);row.u("owner_peak_bytes",p.owner_peak_bytes);row.b("initialized",p.initialized);row.b("pending",p.pending);row.b("complete",p.complete);row.u("stop",uint64_t(p.stop));
}
bool prices(const graph& source,const dag_fitch_chart& base,native_grammar_outside& outside,native_grammar_profile_bank& bank,
 const native_grammar_patch_report& patch,uint64_t index,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,roles& memory,ledger& work,
 uint64_t began,const policy& p,pair_result& result,buffer<uint64_t>& selected_edges,buffer<uint8_t>& used_outside,report_file& out,error& err,uint64_t& upper) noexcept {
 native_grammar_profile_bank_report bank_report{};if(!bank.inspect(bank_report,err)||!bank_report.complete)return false;
 buffer<uint8_t> masks{memory.local_scratch};if(!masks.resize(patterns.size(),err))return false;upper=none;
 uint64_t prefix_stride{},outside_rows{};
 if(p.probe_context_prefixes){
  native_grammar_outside_report state{};if(!outside.inspect(state,err))return false;
  if(!checked_add(patterns.size(),1,prefix_stride))return fail(err,errc::overflow,index,"context prefix WORK stride overflows");
  outside_rows=state.target_rows;
 }
 for(uint64_t row=0;row<bank_report.pending_rows;++row){if(soft_stop(began,p.common))return fail(err,errc::resource_limit,index,"paired query soft deadline");
  native_grammar_profile_bank_row regional{};if(!bank.inspect_pending_row(row,regional,err))return false;
  for(uint64_t first=0;first<patterns.size();){dag_fitch_chart_profile_cell cells[64]{};size_t copied{};const auto count=size_t(smaller(64,patterns.size()-first));
   if(!work.debit(count,err)||!bank.copy_pending_profile(row,first,cells,count,copied,err)||copied!=count)return false;
   for(size_t j=0;j<count;++j){const auto& expected=patterns[first+j];if(cells[j].pattern!=expected.pattern||cells[j].representative_site!=expected.representative_site||cells[j].weight!=expected.weight||cells[j].reference!=expected.reference)
     return fail(err,errc::invalid_graph,first+j,"reused query pattern frame changed");masks[first+j]=cells[j].mask;}first+=count;
  }
  if(p.probe_context_prefixes){
   constexpr uint64_t prefixes[]{1,3};
   for(const auto requested:prefixes){
    const auto expected=smaller(requested,outside_rows);
    // query charges one stride for mask validation and one per coherent row.
    uint64_t allowance{};
    if(!checked_mul(requested+1,prefix_stride,allowance))return fail(err,errc::overflow,index,"context prefix WORK allowance overflows");
    allowance=smaller(allowance,smaller(work.remaining(),p.call_work));
    const bool attempted=expected&&allowance&&!soft_stop(began,p.common);
    native_grammar_outside_query prefix{};const auto prefix_began=clock_ns();
    if(attempted){
     const bool queried=outside.query(source,source,base,regional.baseline,masks.data(),masks.size(),prefix,err,{},allowance);
     if(!work.debit(prefix.work,err)||!queried)return false;
    }
    const auto ns=clock_ns()-prefix_began;
    if(prefix.rows_evaluated>expected)return fail(err,errc::invalid_graph,index,"context prefix evaluated beyond its expected rows");
    const bool available=attempted&&prefix.upper_available&&prefix.rows_evaluated==expected;
    json_row event{out.stream,out.okay,"query_prefix"};event.u("proposal",index);event.u("regional_row",row);
    event.u("requested_rows",requested);event.u("expected_rows",expected);event.u("rows_evaluated",prefix.rows_evaluated);
    event.u("upper",available?prefix.upper_bound:none);event.u("outside_row",available?prefix.row:none);
    event.u("work",prefix.work);event.u("ns",ns);event.b("attempted",attempted);event.b("available",available);
   }
  }
  native_grammar_outside_query query{};const auto query_began=clock_ns();const bool queried=outside.query(source,source,base,regional.baseline,masks.data(),masks.size(),query,err,{},work.remaining());
  if(!work.debit(query.work,err))return false;++result.queries;
  {json_row event{out.stream,out.okay,"query"};event.u("proposal",index);event.u("regional_row",row);event.u("inside",regional.baseline);event.u("lower",query.lower_bound);event.u("upper",query.upper_bound);
   event.b("lower_available",query.lower_available);event.b("upper_available",query.upper_available);event.b("exact",query.exact);event.b("complete",query.complete);event.u("outside_row",query.row);event.u("rows_evaluated",query.rows_evaluated);event.u("work",query.work);event.u("ns",clock_ns()-query_began);}
  if(!queried||!query.exact||!query.complete||!query.upper_available)return err.code!=errc::none?false:fail(err,errc::resource_limit,index,"outside query incomplete");
  if(query.row>=used_outside.size())return fail(err,errc::invalid_graph,query.row,"outside row exceeds captured limit");
  if(!used_outside[query.row]){used_outside[query.row]=1;++result.outside_choices;}upper=smaller(upper,query.upper_bound);
  if(query.upper_bound<result.selected_total){
   buffer<uint64_t> combined{memory.metadata},regional_edges{memory.metadata};native_grammar_outside_row context{};if(!outside.inspect_row(query.row,context,err))return false;
   uint64_t copied_work{};if(!checked_add(context.context_edges,1,copied_work))return fail(err,errc::overflow,index,"context copy WORK overflow");
   if(!work.debit(copied_work,err)||!combined.resize(size_t(context.context_edges),err))return false;size_t copied{};
   if(!outside.copy_context_edges(query.row,0,combined.data(),combined.size(),copied,err)||copied!=combined.size()||!combined.push(patch.attachment_edge,err))return false;
   native_grammar_profile_bank_witness_report witness{};const auto before=bank_report.work;
   const bool emitted=bank.copy_pending_edges(row,memory.metadata,memory.query,regional_edges,witness,err,{},smaller(p.call_work,work.remaining()));
   const auto emission_error=err;error inspect_error{};if(!bank.inspect(bank_report,inspect_error)){err=inspect_error;return false;}
   if(bank_report.work<before||!work.debit(bank_report.work-before,err))return false;err=emission_error;
   {json_row event{out.stream,out.okay,"regional_support"};event.u("proposal",index);event.u("row",row);event.u("work",bank_report.work-before);event.u("edges",witness.edges);event.b("complete",witness.completed);}
   if(!emitted||!witness.completed)return err.code!=errc::none?false:fail(err,errc::resource_limit,index,"regional support incomplete");
   if(!work.debit(regional_edges.size(),err))return false;for(const auto edge:regional_edges)if(!combined.push(edge,err))return false;
   selected_edges=static_cast<buffer<uint64_t>&&>(combined);result.selected_total=query.upper_bound;result.selected_proposal=index;
  }
 }
 return true;
}
bool paired(const graph& source,const dag_fitch_chart& base,dag_fitch_chart& repair,dag_fitch_chart_metrics& repaired,native_grammar_outside& outside,
 const port_plan& plan,const policy& p,roles& memory,extra_roles& extra,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
 graph& first,graph& second,const graph*& current,ledger& work,uint64_t began,pair_result& result,buffer<uint64_t>& selected_edges,report_file& out,error& err) noexcept {
 current=&source;result.prediction=repaired.best_score;
 native_grammar_patch_preparation preparation;native_grammar_patch_preparation_report prepared{};
 const native_grammar_patch_preparation_limits preparation_limits{source_nodes,source_edges,p.pair_work,256,p.root_union==root_union_mode::local};
 const bool initialized=preparation.initialize(source,plan.port.parent,plan.port.clade,extra.preparation,memory.query,preparation_limits,prepared,err);
 if(!work.debit(prepared.work,err))return false;preparation_event(out,"paired_initialize",none,prepared,prepared.work);if(!initialized)return false;
 if(!work.remaining())return fail(err,errc::resource_limit,0,"paired WORK exhausted before bank initialization");
 native_grammar_profile_bank bank;native_grammar_profile_bank_report profiles{};native_grammar_profile_bank_limits bank_limits{};bank_limits.max_work=work.remaining();
 const auto bank_began=clock_ns();const bool bank_ready=bank.initialize(source,source,base,plan.port,extra.profiles,memory.query,bank_limits,profiles,err);
 if(!work.debit(profiles.work,err))return false;profile_event(out,"initialize",none,profiles,profiles.work,clock_ns()-bank_began);if(!bank_ready||!profiles.initialized)return err.code!=errc::none?false:fail(err,errc::resource_limit,0,"profile bank initialization incomplete");
 response_novelty novelty{extra.novelty,patterns,work,began,p};novelty.initialize(source,base,plan.port,out);result.novelty_initialized=novelty.known();
 buffer<uint8_t> used_outside{memory.metadata};if(!used_outside.resize(4096,err))return false;
 graph* slots[]={&first,&second};memory_budget* providers[]={&memory.candidate0,&memory.candidate1};unsigned slot{};
 for(uint64_t index=0;index<plan.recipes;++index){
  if(soft_stop(began,p.common))return fail(err,errc::resource_limit,index,"paired soft deadline before proposal");
  if(!work.remaining())return fail(err,errc::resource_limit,index,"paired WORK exhausted before proposal");++result.attempted;
  if(!preparation.inspect(prepared,err))return false;graph& candidate=*slots[slot];native_grammar_patch_report patch{};const auto prepared_before=prepared.work;const auto patch_begin=clock_ns();
  const bool built=preparation.build(*current,plan.recipe[index],candidate,loading(*providers[slot]),memory.query,patch,err,{},smaller(p.call_work,work.remaining()));
  const auto build_error=err;error inspect_error{};if(!preparation.inspect(prepared,inspect_error)){err=inspect_error;return false;}
  if(prepared.work<prepared_before||!work.debit(prepared.work-prepared_before,err))return false;err=build_error;
  patch_event(out,"prepared",none,index,patch,prepared.work-prepared_before,err);
  {json_row row{out.stream,out.okay,"phase"};row.s("phase","prepared_patch_call");row.u("proposal",index);row.u("ns",clock_ns()-patch_begin);}
  if(!built||!patch.completed)return false;
  if(!patch.changed||!patch.single_port||!patch.prefix_preserved||!patch.observations_preserved||!patch.canonical_keys_unique)return fail(err,errc::invalid_graph,index,"screened prepared request changed classification");
  if(soft_stop(began,p.common))return fail(err,errc::resource_limit,index,"paired soft deadline before cold patch");
  {
   graph cold;native_grammar_patch_report reference{};native_grammar_patch_limits limits{};limits.max_work=smaller(p.call_work,work.remaining());limits.allow_region_local_union=p.root_union==root_union_mode::local;
   if(!finite(limits.max_work))return fail(err,errc::resource_limit,index,"paired WORK exhausted before cold patch");
   const bool cold_built=patch_native_grammar(*current,plan.recipe[index],cold,loading(memory.raw),memory.query,limits,reference,err);
   if(!work.debit(reference.work,err))return false;patch_event(out,"cold",none,index,reference,reference.work,err);
   if(!cold_built||!reference.completed)return false;if(!reference.changed)return fail(err,errc::invalid_graph,index,"screened cold request changed classification");
   if(soft_stop(began,p.common))return fail(err,errc::resource_limit,index,"paired soft deadline before patch comparison");
   if(!compare_patch_graphs(cold,reference.root,candidate,patch.root,index,memory,work,out,err,p.call_work))return false;++result.patch_pairs;
   if(soft_stop(began,p.common))return fail(err,errc::resource_limit,index,"paired soft deadline before regional pricing");
   cold_local local{memory};if(!prepare_cold_local(cold,reference.root,index,patterns,p,memory,work,local,out,err))return false;
   if(soft_stop(began,p.common))return fail(err,errc::resource_limit,index,"paired soft deadline before profile reuse");
   if(!bank.inspect(profiles,err))return false;const auto profile_before=profiles.work,profile_began=clock_ns();const bool priced=bank.prepare_pending(*current,candidate,preparation,memory.query,profiles,err,{},smaller(p.call_work,work.remaining()));
   if(profiles.work<profile_before||!work.debit(profiles.work-profile_before,err))return false;profile_event(out,"prepare_pending",index,profiles,profiles.work-profile_before,clock_ns()-profile_began);
   if(!priced||!profiles.complete)return err.code!=errc::none?false:fail(err,errc::resource_limit,index,"reused regional function incomplete");
   if(!compare_profiles(local,bank,profiles.pending_rows,index,patterns,began,p,work,out,err))return false;++result.profile_pairs;
  }
  novelty.prepare(bank,index,out);if(novelty.known())++result.novelty_measurements;else ++result.novelty_unknown;
  if(soft_stop(began,p.common))return fail(err,errc::resource_limit,index,"paired soft deadline before outside pricing");
  uint64_t upper{};if(!prices(source,base,outside,bank,patch,index,patterns,memory,work,began,p,result,selected_edges,used_outside,out,err,upper))return false;
  const auto prediction=smaller(result.prediction,upper);
  if(soft_stop(began,p.common))return fail(err,errc::resource_limit,index,"paired soft deadline before exact repair");
  if(!work.remaining())return fail(err,errc::resource_limit,index,"paired WORK exhausted before exact repair");
  const auto repair_before=repaired.work,repair_began=clock_ns();dag_fitch_chart_extension_limits extension{};extension.max_work=smaller(p.call_work,work.remaining());
  const bool extended=repair.extend_source(candidate,memory.query,extension,repaired,err,{},work.remaining());
  if(repaired.work<repair_before||!work.debit(repaired.work-repair_before,err))return false;
  if(repaired.extension.adopted){
   if(!preparation.adopt(candidate,err)||!bank.accept_pending(candidate,err))return false;novelty.accept(index,out);
   const graph* old=current;current=&candidate;result.prediction=prediction;slot^=1u;
   if(old!=&source){auto* retired=const_cast<graph*>(old);retired->~graph();::new(static_cast<void*>(retired))graph{};}
  }
  if(!extended){chart_report(out,"repair_extension_refusal",index,repaired,clock_ns()-repair_began,repaired.work-repair_before);return false;}
  const auto solve_before=repaired.work;const bool solved=repair.solve(memory.query,repaired,err,{},work.remaining());
  if(repaired.work<solve_before||!work.debit(repaired.work-solve_before,err))return false;chart_report(out,"repair",index,repaired,clock_ns()-repair_began,repaired.work-repair_before);
  const bool exact=solved&&repaired.completed&&repaired.optimal;
  {json_row row{out.stream,out.okay,"comparison"};row.u("proposal",index);row.u("predicted_root_upper",result.prediction);row.u("repaired_root",repaired.best_score);row.b("outside_exact_for_accumulated_bank",true);row.b("repair_exact",exact);row.b("equal",exact&&result.prediction==repaired.best_score);}
  if(!exact)return err.code!=errc::none?false:fail(err,errc::resource_limit,index,"exact root repair incomplete");
  if(result.prediction!=repaired.best_score)return fail(err,errc::invalid_graph,index,"reused outside prediction differs from exact whole root");++result.root_comparisons;
 }
 if(!preparation.inspect(prepared,err))return false;preparation_event(out,"paired_final",none,prepared,0);if(!bank.inspect(profiles,err))return false;profile_event(out,"final",none,profiles,0,0);
 result.complete=true;return true;
}
bool execute(const char* source_path,const char* witness_path,const policy& p,roles& memory,extra_roles& extra,report_file& out,error& err) noexcept {
 const auto all_begin=clock_ns();graph source,witness,baseline,first,second;
 {json_row row{out.stream,out.okay,"reuse_policy"};row.s("producer",producer_name(p.producer));row.s("admission_mode",admission_name(p.admission));row.s("generation",p.generation==proposal_generation::directed?"directed":"fixed");row.s("continuation",p.continuation==continuation_mode::current?"current":"off");row.s("value_policy",p.value_policy==value_policy_mode::response?"response":"price");row.s("neutral_pooling",p.neutral_pooling==neutral_pooling_mode::ports?"ports":"eager");row.u("neutral_pool_cap",2);row.s("port_selection",p.ports==port_selection::productive?"productive":"first");row.s("preparation",preparation_name(p.preparation));row.s("root_union",root_union_name(p.root_union));row.b("allow_region_local_union",p.root_union==root_union_mode::local);row.s("donor_operator",donor_operator_name(p.donor_operator));row.s("donor_catalogue",donor_catalogue_name(p.donor_catalogue));row.u("port_probes",p.port_probes);row.u("max_ports",p.max_ports);row.u("catalogue_prefix",p.common.discovery_limit);row.u("raw_recipe_prefix_per_port",p.producer==grammar_producer::four?240:p.common.discovery_limit);row.u("accepted_bank_cap",p.common.bank);
  row.u("four_skeleton_cap",16);row.u("four_forms_per_skeleton",15);
  row.u("response_novelty_work",response_novelty::max_work);row.u("response_novelty_unique_mask_cap",response_novelty::max_rows);row.u("response_novelty_owner_bytes",extra.novelty.limit());row.b("response_novelty_selection_gate",false);
  row.u("min_leaves",p.common.min_leaves);row.u("max_leaves",p.common.max_leaves);row.u("minimum_outside_rows",minimum_outside_rows(p));row.u("minimum_changed_attachments",p.generation==proposal_generation::directed?0:minimum_changes(p));row.u("discovery_work",p.common.discovery_work);row.u("screen_work",p.screen_work);row.u("pair_work",p.pair_work);
  row.u("call_work",p.call_work);row.u("publication_reserve_work",p.publication_reserve_work);row.u("selection_work",p.selection_work);row.u("selection_soft_ns",p.selection_ns);row.u("refresh_work",p.refresh_work);row.b("selection_work_explicit",p.selection_work_explicit);row.b("selection_time_explicit",p.selection_time_explicit);row.b("refresh_work_explicit",p.refresh_work_explicit);row.u("screen_soft_ns",p.common.scan_ns);row.u("pair_soft_ns",p.common.scan_ns);row.u("chart_work_per_owner",p.common.chart_work);row.u("cold_local_chart_work",p.common.local_work);row.u("outside_work_per_port",p.common.outside_work);
  row.u("outside_rows",4096);row.u("outside_products",1000000);row.u("outside_context_edges",1000000);row.u("profile_states",1000000);row.u("profile_products",1000000);row.u("profile_choices",4000000);
  row.u("reserved_bytes",memory.reservation()+extra.reservation());row.u("expected_score",p.common.expected_score);row.b("screen_only",p.screen_only);row.b("score_based_selection",false);row.b("external_input_membership_precheck_required",true);
  if(p.probe_context_prefixes)row.b("probe_context_prefixes",true);
  if(p.census_ports)row.u("census_ports",p.census_ports);
  row.s("screen_mode",p.screen_mode==structural_screen_mode::materialize?"materialize":p.screen_mode==structural_screen_mode::preflight?"preflight":"paired");row.b("replay_port",p.replay_port);if(p.replay_port){row.u("replay_parent",p.replay.parent);row.u("replay_clade",p.replay.clade);}
  const auto raw_cap=p.producer==grammar_producer::four?240:p.common.discovery_limit;row.u("screen_materialize_attempt_cap",raw_cap);row.u("screen_preflight_attempt_cap",raw_cap+p.common.bank);
  row.s("pressure","cap1M(sum_ancestor max(incoming_count-1,0)+sum_noncontinuation_sibling_groups max(sum_Base_child_frontier_rows-1,0))");row.s("rank",p.producer==grammar_producer::four?"leaves_desc,pressure_desc,parent_asc,clade_asc,representative_root_asc":"pressure_desc,leaves_desc,parent_asc,clade_asc,representative_root_asc");}
 if(memory.reservation()+extra.reservation()>16*gib)return fail(err,errc::resource_limit,0,"reuse experiment reservation exceeds16GiB");
 if(!load(source_path,source,memory.source,out,"source",err)||!load(witness_path,witness,memory.witness,out,"witness",err))return false;
 if(p.continuation==continuation_mode::current)return execute_current(source,witness,p,memory,extra,all_begin,out,err);
 if(!check_witness(source,witness,baseline,memory,p.common,out,err))return false;
 dag_fitch_chart base,repair;dag_fitch_chart_metrics base_report{},repaired{};
 if(!setup_chart(source,base,memory.base_chart,memory.query,p.common,base_report,out,"immutable_base",err)||
  (p.admission==admission_mode::legacy&&!p.census_ports&&!setup_chart(source,repair,memory.repair_chart,memory.query,p.common,repaired,out,"repair_baseline",err)))return false;
 buffer<dag_fitch_chart_pattern_descriptor> patterns{memory.metadata};if(!patterns.resize(size_t(base_report.patterns),err))return false;size_t copied{};const auto copy_begin=clock_ns();
 if(!base.copy_patterns(0,patterns.data(),patterns.size(),copied,err)||copied!=patterns.size())return false;uint64_t pattern_bytes{};
 if(!checked_mul(patterns.size(),sizeof(dag_fitch_chart_pattern_descriptor),pattern_bytes))return fail(err,errc::overflow,0,"Base descriptor payload overflow");memory.metadata.note_copy(pattern_bytes);
 {json_row row{out.stream,out.okay,"bootstrap_basis_copy"};row.u("patterns",patterns.size());row.u("copy_bytes",pattern_bytes);row.u("ns",clock_ns()-copy_begin);}
 if(p.admission!=admission_mode::legacy)return execute_admission(source,baseline,base,patterns,p,memory,extra,all_begin,out,err);
 native_grammar_outside outside;screen_result selected{};const bool screened=screen(source,baseline,base,p,memory,extra,outside,selected,out,err,p.census_ports?&patterns:nullptr);
 if(!screened){if(err.code!=errc::resource_limit)return false;out.problem("screen_cap",err);err={};selected.capped=true;}
 if(p.census_ports){
  const bool complete=screened&&!selected.capped&&!selected.deadline;
  json_row row{out.stream,out.okay,"summary"};row.u("witness_value",p.common.expected_score);row.u("source_initial_value",base_report.best_score);
  row.u("census_requested",p.census_ports);row.u("census_matched",selected.matched_ports);row.u("census_complete",selected.census_complete);
  row.u("census_examined_ports",selected.examined_ports);row.u("screen_work",selected.work);row.u("discovery_work",selected.discovery_work);row.u("all_in_ns",clock_ns()-all_begin);
  row.b("complete",complete);row.b("capped",!complete);row.b("catalogue_exhausted",selected.census_catalogue_exhausted);
  row.b("catalogue_prefix_capped",selected.geometry_prefix_capped);row.b("score_authority",false);
  row.s("stop",!complete?"census_resource_cap":selected.census_catalogue_exhausted?"census_catalogue_exhausted":"census_port_prefix");
  return true;
 }
 if(!selected.qualified){json_row row{out.stream,out.okay,"summary"};row.u("witness_value",p.common.expected_score);row.u("source_initial_value",base_report.best_score);row.u("bootstrap_span_gain",p.common.expected_score-base_report.best_score);row.s("producer",producer_name(p.producer));row.b("qualified",false);row.b("complete",screened&&!selected.capped&&!selected.deadline);row.s("stop",selected.capped||selected.deadline?"screen_cap":"no_qualifying_port");
  row.u("bank",0);row.u("patch_pairs_complete",0);row.u("profile_pairs_complete",0);row.u("root_comparisons",0);row.b("selected_context_verified",false);row.b("final_repair_exact",repaired.completed&&repaired.optimal);
  row.u("screen_work",selected.work);row.u("discovery_work",selected.discovery_work);row.u("all_in_ns",clock_ns()-all_begin);return true;}
 for(uint64_t i=0;i<selected.selected.recipes;++i){json_row row{out.stream,out.okay,"frozen_recipe"};row.u("proposal",i);request_fields(row,selected.selected.recipe[i]);}
 if(p.screen_only){json_row row{out.stream,out.okay,"summary"};row.u("witness_value",p.common.expected_score);row.u("source_initial_value",base_report.best_score);row.u("bootstrap_span_gain",p.common.expected_score-base_report.best_score);row.s("producer",producer_name(p.producer));row.b("qualified",true);row.b("complete",true);row.s("stop","screen_only");row.u("bank",selected.selected.recipes);row.u("patch_pairs_complete",0);row.u("profile_pairs_complete",0);row.u("root_comparisons",0);row.b("selected_context_verified",false);row.b("final_repair_exact",true);row.u("all_in_ns",clock_ns()-all_begin);return true;}
 const auto pair_begin=clock_ns();ledger work{p.pair_work,0};pair_result result{};buffer<uint64_t> selected_edges{memory.metadata};const graph* current=&source;
 const bool paired_ok=paired(source,base,repair,repaired,outside,selected.selected,p,memory,extra,patterns,first,second,current,work,pair_begin,result,selected_edges,out,err);
 if(!paired_ok){if(err.code!=errc::resource_limit)return false;out.problem("paired_cap",err);err={};result.capped=true;result.deadline=soft_stop(pair_begin,p.common);result.stop=result.deadline?"paired_soft_deadline":"paired_resource_cap";}
 bool selected_in_current=true;for(const auto edge:selected_edges)selected_in_current&=edge<current->edges.size();
 if(result.selected_total!=none&&!selected_edges.empty()&&selected_in_current&&!soft_stop(pair_begin,p.common)&&work.remaining()){
  error publication_error{};result.selected_verified=witness_from_edges(*current,source,selected_edges,result.selected_total,memory,work,p.common,out,publication_error,p.call_work);
  if(!result.selected_verified){if(publication_error.code!=errc::resource_limit){err=publication_error;return false;}out.problem("selected_publication_cap",publication_error);result.capped=true;result.stop="publication_cap";}
 }
 if(result.selected_total!=none&&!result.selected_verified){result.complete=false;result.capped=true;if(!selected_in_current)result.stop="selected_candidate_not_adopted";else if(soft_stop(pair_begin,p.common))result.stop="publication_soft_deadline";else if(!work.remaining())result.stop="publication_work_cap";else if(selected_edges.empty())result.stop="publication_support_unavailable";}
 if(current!=&source&&!save_family(*current,memory,p.common,out,err))return false;
 native_grammar_outside_report final_outside{};if(!outside.inspect(final_outside,err))return false;
 result.work=work.spent;result.ns=clock_ns()-pair_begin;
 {json_row row{out.stream,out.okay,"summary"};row.u("witness_value",p.common.expected_score);row.u("source_initial_value",base_report.best_score);row.u("bootstrap_span_gain",p.common.expected_score-base_report.best_score);row.s("producer",producer_name(p.producer));row.b("qualified",true);row.b("complete",result.complete&&result.selected_verified&&result.root_comparisons==selected.selected.recipes);row.s("stop",result.stop);
  row.u("bank",selected.selected.recipes);row.u("attempted",result.attempted);row.u("patch_pairs_complete",result.patch_pairs);row.u("profile_pairs_complete",result.profile_pairs);row.u("root_comparisons",result.root_comparisons);
  row.u("queries",result.queries);row.u("distinct_selected_outside_rows",result.outside_choices);row.u("outside_rows",final_outside.target_rows);row.u("outside_lifetime_work",final_outside.work);
  row.b("response_novelty_initialized",result.novelty_initialized);row.u("response_novelty_measurements",result.novelty_measurements);row.u("response_novelty_unknown",result.novelty_unknown);
  row.u("baseline",base_report.best_score);row.u("predicted_root_upper",result.prediction);row.u("final_chart_value",repaired.best_score);row.b("final_repair_exact",repaired.completed&&repaired.optimal);
  row.u("selected_context_total",result.selected_total);row.b("selected_context_verified",result.selected_verified);row.u("selected_proposal",result.selected_proposal);row.u("discovery_work",selected.discovery_work);row.u("screen_work",selected.work);row.u("pair_work",work.spent);
  row.u("screen_ns",selected.ns);row.u("pair_ns",result.ns);row.u("all_in_ns",clock_ns()-all_begin);row.b("screen_capped",selected.capped);row.b("pair_capped",result.capped);row.b("global_search_exhausted",false);}
 return true;
}
} // namespace

int main(int argc,char** argv) {
 policy p;if(!parse_cli(argc,argv,p)){usage_cli();return 2;}roles memory;extra_roles extra;report_file report;error err{};
 if(!report.open(argv[3],err)){fprintf(stderr,"grammar reuse experiment: %s\n",err.message);return 2;}
 bool okay=execute(argv[1],argv[2],p,memory,extra,report,err);if(!memory.retired()||!extra.retired()){okay=false;fail(err,errc::invalid_graph,0,"reuse experiment ownership did not retire");}
 if(!okay)report.problem("fatal",err);memory.budgets(report);extra.report(report);
 {json_row row{report.stream,report.okay,"retirement"};row.b("execute_succeeded",okay);row.b("all_owned_roles_retired",memory.retired()&&extra.retired());}
 const bool written=report.finish(err);if(!okay||!written){fprintf(stderr,"grammar reuse experiment: %s (code%d offset%llu)\n",err.message,int(err.code),(unsigned long long)err.offset);return 1;}return 0;
}
