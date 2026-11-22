// Finite one-port direct grammar production and frozen-witness SPR controls.
#include "larch3_grammar_experiment.hpp"
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
#include <ogi_phylo/native_grammar_outside.hpp>
#include <string.h>

using namespace grammar_experiment;
namespace {
struct local_result {uint64_t upper{none};bool exact{};bool deadline{};};
bool local_cap(const char* phase,report_file& out,error& err) noexcept {
 if(err.code!=errc::none&&err.code!=errc::resource_limit)return false;
 if(err.code!=errc::none)out.problem(phase,err);err={};return true;
}
bool price_local(const graph& candidate,const native_grammar_patch_report& patch,uint64_t index,const graph& source,
 const dag_fitch_chart& base_chart,native_grammar_outside& outside,bool outside_ready,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
 roles& memory,ledger& work,uint64_t scan_begin,const options& opt,report_file& out,
 uint64_t& selected_total,uint64_t& selected_proposal,buffer<uint64_t>& selected_edges,uint64_t& queries,uint64_t& exact_queries,
 local_result& result,error& err) noexcept {
 graph local;buffer<uint64_t> node_map{memory.local_graph},edge_map{memory.local_graph};native_chart_part_extraction_report extracted{};
 if(!work.remaining())return true;
 const bool extracted_ok=extract_native_chart_part(candidate,patch.root,local,loading(memory.local_graph),memory.query,
  extraction(smaller(opt.local_work,work.remaining())),extracted,err,&node_map,&edge_map);
 if(!work.debit(extracted.work,err))return false;
 {json_row row{out.stream,out.okay,"local_extraction"};row.u("proposal",index);row.u("work",extracted.work);row.u("ns",extracted.total_ns);row.u("copy_bytes",extracted.copy_bytes);row.b("complete",extracted.completed);}
 if(!extracted_ok||!extracted.completed)return local_cap("local_extraction_cap",out,err);
 uint64_t root=none;for(size_t i=0;i<node_map.size();++i)if(node_map[i]==patch.root)root=i;
 if(root==none)return fail(err,errc::invalid_graph,index,"local extraction lost proposal root");
 buffer<uint64_t> active{memory.local_scratch},terminals{memory.local_scratch};buffer<uint8_t> terminal_masks{memory.local_scratch};
 const auto basis_before=work.spent;
 if(!local_basis(local,patterns,active,terminals,terminal_masks,work,err))return local_cap("local_basis_cap",out,err);
 {json_row row{out.stream,out.okay,"local_basis"};row.u("proposal",index);row.u("work",work.spent-basis_before);row.u("patterns",patterns.size());row.u("terminals",terminals.size());row.u("mask_cells",terminal_masks.size());}
 if(soft_stop(scan_begin,opt)||!work.remaining()){result.deadline=soft_stop(scan_begin,opt);return true;}
 dag_fitch_chart local_chart;dag_fitch_chart_metrics charted{};const auto began=clock_ns();
 const dag_fitch_chart_profile_basis basis{active.data(),active.size(),terminals.data(),terminals.size(),terminal_masks.data(),terminal_masks.size(),patterns.data(),patterns.size(),0};
 const auto limit=smaller(opt.local_work,work.remaining());
 const bool solved=local_chart.initialize_profiles(local,memory.local_chart,memory.local_scratch,chart_limits(limit,true),basis,charted,err)&&
  charted.initialized&&local_chart.solve(memory.local_scratch,charted,err);
 if(!work.debit(charted.work,err))return false;
 chart_report(out,"local_profiles",index,charted,clock_ns()-began,charted.work);
 if(!solved||!charted.completed||!charted.optimal)return local_cap("local_chart_cap",out,err);
 dag_fitch_chart_node_metrics root_metrics{};
 if(!local_chart.inspect_node(root,root_metrics,err)||!root_metrics.frontier_complete)return false;
 {json_row row{out.stream,out.okay,"regional_frontier"};row.u("proposal",index);row.u("local_root",root);row.u("source_root",patch.root);
  row.u("rows",root_metrics.frontier_rows);row.b("complete",root_metrics.frontier_complete);row.b("outside_available",outside_ready);}
 if(!outside_ready)return true;
 buffer<uint8_t> masks{memory.local_scratch};if(!masks.resize(patterns.size(),err))return false;
 result.exact=true;
 for(uint64_t ordinal=0;ordinal<root_metrics.frontier_rows;++ordinal){
  if(soft_stop(scan_begin,opt)||!work.remaining()){result.exact=false;result.deadline=soft_stop(scan_begin,opt);break;}
  dag_fitch_chart_frontier_row regional{};if(!local_chart.inspect_frontier(root,ordinal,regional,err))return false;
  if(patterns.size()>work.remaining()){result.exact=false;break;}
  for(size_t p=0;p<patterns.size();++p){if(!work.debit(1,err))return false;dag_fitch_chart_profile_cell cell{};size_t copied{};
   if(!local_chart.copy_profile(root,ordinal,p,&cell,1,copied,err)||copied!=1||cell.pattern!=patterns[p].pattern||cell.weight!=patterns[p].weight||
    cell.representative_site!=patterns[p].representative_site||cell.reference!=patterns[p].reference)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,p,"local profile changed original pattern basis");masks[p]=cell.mask;
  }
  native_grammar_outside_query queried{};const auto query_begin=clock_ns();
  const bool query_ok=outside.query(source,source,base_chart,regional.baseline,masks.data(),masks.size(),queried,err,{},work.remaining());
  if(!work.debit(queried.work,err))return false;++queries;if(queried.exact)++exact_queries;
  result.exact&=query_ok&&queried.complete&&queried.exact;
  {json_row row{out.stream,out.okay,"query"};row.u("proposal",index);row.u("regional_row",ordinal);row.u("inside",regional.baseline);row.u("lower",queried.lower_bound);row.u("upper",queried.upper_bound);
   row.b("lower_available",queried.lower_available);row.b("upper_available",queried.upper_available);row.b("exact",queried.exact);row.b("complete",queried.complete);row.u("outside_row",queried.row);
   row.u("work",queried.work);row.u("ns",clock_ns()-query_begin);row.u("stop",uint64_t(queried.stop));}
  if(!query_ok&&!local_cap("outside_query_cap",out,err))return false;
  if(queried.upper_available){result.upper=smaller(result.upper,queried.upper_bound);
   if(queried.upper_bound<selected_total){
    buffer<uint64_t> combined{memory.metadata};native_grammar_outside_row exterior{};
    if(!outside.inspect_row(queried.row,exterior,err))return false;uint64_t support_cells{};
    if(!checked_add(exterior.context_edges,1,support_cells))return fail(err,errc::overflow,index,"outside context copy WORK overflow");
    if(!work.debit(support_cells,err)){result.exact=false;if(!local_cap("outside_context_capture_cap",out,err))return false;break;}
    if(!combined.resize(size_t(exterior.context_edges),err))return false;
    size_t copied{};if(!outside.copy_context_edges(queried.row,0,combined.data(),combined.size(),copied,err)||copied!=combined.size())return false;
    if(!combined.push(patch.attachment_edge,err))return false;
    if(!region_edges(local_chart,regional.state_id,edge_map,combined,memory.local_scratch,work,err)){
     result.exact=false;if(!local_cap("regional_context_capture_cap",out,err))return false;break;
    }
    selected_edges=static_cast<buffer<uint64_t>&&>(combined);selected_total=queried.upper_bound;selected_proposal=index;
   }
  }
 }
 return true;
}
bool execute(const char* source_path,const char* witness_path,const options& opt,roles& memory,report_file& out,error& err) noexcept {
 const auto began=clock_ns();graph source,witness,baseline,candidate0,candidate1;
 {json_row row{out.stream,out.okay,"policy"};row.b("spr_control_only",opt.spr_only);row.u("bank",opt.bank);row.u("min_leaves",opt.min_leaves);row.u("max_leaves",opt.max_leaves);row.u("discovery_limit",opt.discovery_limit);
  row.u("expected_score",opt.expected_score);row.u("chart_work_per_owner",opt.chart_work);row.u("local_work_per_proposal",opt.local_work);row.u("outside_work_lifetime",opt.outside_work);
  row.u("proposal_work_cumulative",opt.proposal_work);row.u("discovery_work_cumulative",opt.discovery_work);row.u("soft_scan_ns",opt.scan_ns);row.u("reserved_bytes",memory.reservation());
  row.u("source_node_cap",source_nodes);row.u("source_edge_cap",source_edges);row.u("chart_state_cap",1000000);row.u("chart_product_cap",1000000);row.u("pattern_cap",1000000);
  row.u("local_state_cap",100000);row.u("local_product_cap",100000);row.u("outside_row_cap",4096);row.u("outside_product_cap",1000000);row.u("outside_context_edge_cap",1000000);
  row.s("selection","leaf_count_desc_runtime_asc;first_exact_W_match;lowest_incoming_port;all_port_roots_stored_nested_edges_two_rotations");
  row.s("scan_scope","shared_W_preparation,discovery,outside,bank,repair_or_SPR;input_checks_and_direct_baseline_charts_separate");row.b("relaxation",false);row.b("input_W_Source_membership_external_precheck_required",true);}
 if(memory.reservation()>16*gib)return fail(err,errc::resource_limit,memory.reservation(),"experiment role reservation exceeds16GiB");
 if(!load(source_path,source,memory.source,out,"source",err)||!load(witness_path,witness,memory.witness,out,"witness",err)||!check_witness(source,witness,baseline,memory,opt,out,err))return false;
 {const auto start=clock_ns();validation_metrics valid{};if(!validate_semantics(source,loading(memory.query),err,&valid))return false;
  json_row row{out.stream,out.okay,"source_validation"};row.u("ns",clock_ns()-start);row.u("nodes",valid.nodes_checked);row.u("edges",valid.edges_checked);row.b("complete",true);}
 dag_fitch_chart base_chart,repair_chart;dag_fitch_chart_metrics base{},repaired{};buffer<dag_fitch_chart_pattern_descriptor> patterns{memory.metadata};
 if(!opt.spr_only){
  if(!baseline_chart(source,base_chart,memory.base_chart,memory.query,opt,base,out,"base_inside",err)||!baseline_chart(source,repair_chart,memory.repair_chart,memory.query,opt,repaired,out,"repair_baseline",err))return false;
  if(!patterns.resize(size_t(base.patterns),err))return false;size_t copied{};if(!base_chart.copy_patterns(0,patterns.data(),patterns.size(),copied,err)||copied!=patterns.size())return false;
 }
 const auto scan_begin=clock_ns();ledger discovery{opt.discovery_work,0},proposal{opt.proposal_work,0};native_context_witness shared;native_context_witness_report shared_report{};
 const bool prepared=shared.initialize(baseline,memory.witness_preparation,memory.query,{.max_nodes=source_nodes,.max_classes=1000000,.max_work=discovery.remaining()},shared_report,err);
 if(!discovery.debit(shared_report.work,err))return false;
 {json_row row{out.stream,out.okay,"witness_preparation"};row.u("work",shared_report.work);row.u("ns",shared_report.prepare_ns);row.b("complete",shared_report.prepared);}if(!prepared)return false;
 buffer<native_grammar_patch_request> bank{memory.metadata};uint64_t carrier=none;
 if(!discover(source,shared,opt,memory,discovery,scan_begin,bank,carrier,out,err)){
  if(err.code!=errc::resource_limit)return false;out.problem("discovery_cap",err);err={};json_row row{out.stream,out.okay,"summary"};row.b("complete",false);row.s("stop","discovery_cap");row.u("discovery_work",discovery.spent);return true;
 }
 if(bank.empty()){json_row row{out.stream,out.okay,"summary"};row.b("complete",false);row.s("stop","no_matching_port_or_discovery_cap");row.u("proposal_work",proposal.spent);row.u("discovery_work",discovery.spent);return true;}
 if(opt.spr_only){const bool searched=run_spr(baseline,source,carrier,scan_begin,opt,memory,proposal,out,err);
  json_row row{out.stream,out.okay,"summary"};row.s("mode","spr_control");row.b("execute_succeeded",searched);row.u("discovery_work",discovery.spent);row.u("proposal_work",proposal.spent);
  row.u("scan_ns",clock_ns()-scan_begin);row.u("total_ns",clock_ns()-began);row.u("witness_carrier",carrier);row.b("search_exhausted",false);return searched;}
 if(soft_stop(scan_begin,opt)){json_row row{out.stream,out.okay,"summary"};row.b("complete",false);row.s("stop","discovery_soft_deadline");row.u("discovery_work",discovery.spent);return true;}
 native_grammar_outside outside;native_grammar_outside_report outside_report{};native_grammar_outside_limits outside_limits{};
 outside_limits.max_work=smaller(opt.outside_work,proposal.remaining());outside_limits.max_rows=4096;outside_limits.max_context_edges=1000000;
 const bool outside_ok=outside.initialize(source,source,base_chart,{bank[0].parent,bank[0].clade},memory.outside,memory.query,outside_limits,outside_report,err);
 if(!proposal.debit(outside_report.work,err))return false;
 {json_row row{out.stream,out.okay,"outside_preparation"};row.u("work",outside_report.work);row.u("ns",outside_report.total_ns);row.u("rows",outside_report.target_rows);row.u("products",outside_report.products);
  row.u("stop",uint64_t(outside_report.stop));row.b("initialized",outside_report.initialized);row.b("complete",outside_report.completed);row.u("owner_peak_bytes",outside_report.owner_peak_bytes);row.u("copy_bytes",outside_report.copy_bytes);}
 if(!outside_ok&&!local_cap("outside_preparation_cap",out,err))return false;
 const bool outside_ready=outside_ok&&outside_report.initialized;
 graph* current=&source;graph* slots[]={&candidate0,&candidate1};memory_budget* slot_memory[]={&memory.candidate0,&memory.candidate1};unsigned next_slot{};
 uint64_t attempted{},applied{},compared{},queries{},exact_queries{},prediction=base.best_score,selected_total=none,selected_proposal=none;
 buffer<uint64_t> selected_edges{memory.metadata};bool all_exact=outside_report.completed,stopped=false;const char* stop_reason="bank_complete";
 for(size_t index=0;index<bank.size();++index){
  if(soft_stop(scan_begin,opt)||!proposal.remaining()){stopped=true;stop_reason=soft_stop(scan_begin,opt)?"soft_deadline":"proposal_work_limit";break;}
  ++attempted;graph& candidate=*slots[next_slot];native_grammar_patch_report patch{};native_grammar_patch_limits limits{};limits.max_work=smaller(200000000,proposal.remaining());
  const auto patch_begin=clock_ns();error patch_error{};const bool patched=patch_native_grammar(*current,bank[index],candidate,loading(*slot_memory[next_slot]),memory.query,limits,patch,patch_error);
  if(!proposal.debit(patch.work,err))return false;
  {json_row row{out.stream,out.okay,"patch"};row.u("proposal",index);row.u("old_root",bank[index].root);row.u("nested_edge",bank[index].nested_edge);row.u("variant",uint64_t(bank[index].reassociation));row.u("work",patch.work);row.u("ns",clock_ns()-patch_begin);
   row.u("new_root",patch.root);row.u("attachment_edge",patch.attachment_edge);row.u("added_nodes",patch.added_nodes);row.u("added_edges",patch.added_edges);row.u("copy_bytes",patch.copy_bytes);row.u("error",uint64_t(patch_error.code));
   row.b("complete",patch.completed);row.b("changed",patch.changed);row.b("prefix_preserved",patch.prefix_preserved);row.b("single_port",patch.single_port);row.b("canonical_keys_unique",patch.canonical_keys_unique);}
  if(!patched||!patch.completed){candidate.~graph();::new(static_cast<void*>(&candidate))graph{};
   if(patch_error.code==errc::unsupported){out.problem("patch_refusal",patch_error);continue;}
   if(patch_error.code==errc::resource_limit){out.problem("patch_cap",patch_error);stopped=true;all_exact=false;stop_reason="patch_cap";break;}err=patch_error;return false;}
  if(!patch.prefix_preserved||!patch.observations_preserved||!patch.single_port||!patch.canonical_keys_unique)return fail(err,errc::invalid_graph,index,"patch failed to establish registered additive footprint");
  if(!patch.changed){candidate.~graph();::new(static_cast<void*>(&candidate))graph{};continue;}
  ++applied;local_result priced{};
  if(!price_local(candidate,patch,index,source,base_chart,outside,outside_ready,patterns,memory,proposal,scan_begin,opt,out,selected_total,selected_proposal,selected_edges,queries,exact_queries,priced,err))return false;
  all_exact&=priced.exact;const auto candidate_prediction=smaller(prediction,priced.upper);
  if(priced.deadline||soft_stop(scan_begin,opt)){stopped=true;stop_reason="soft_deadline_before_repair";break;}
  if(!proposal.remaining()){stopped=true;stop_reason="proposal_work_limit";break;}
  const auto previous_work=repaired.work,repair_begin=clock_ns();dag_fitch_chart_extension_limits extension{};extension.max_work=smaller(200000000,proposal.remaining());
  const bool adopted=repair_chart.extend_source(candidate,memory.query,extension,repaired,err,{},proposal.remaining());
  if(!proposal.debit(repaired.work-previous_work,err))return false;
  if(repaired.extension.adopted){graph* old=current;current=&candidate;prediction=candidate_prediction;next_slot^=1u;if(old!=&source){old->~graph();::new(static_cast<void*>(old))graph{};}}
  if(!adopted){chart_report(out,"repair_refusal",index,repaired,clock_ns()-repair_begin,repaired.work-previous_work);
   if(err.code!=errc::resource_limit&&err.code!=errc::unsupported)return false;out.problem("repair_refusal",err);err={};all_exact=false;stopped=true;stop_reason="repair_refusal";break;}
  const auto before_solve=repaired.work;const bool solved=repair_chart.solve(memory.query,repaired,err,{},proposal.remaining());
  if(!proposal.debit(repaired.work-before_solve,err))return false;chart_report(out,"repair",index,repaired,clock_ns()-repair_begin,repaired.work-previous_work);
  const bool repair_exact=solved&&repaired.completed&&repaired.optimal;
  if(all_exact&&repair_exact&&prediction!=repaired.best_score)return fail(err,errc::invalid_graph,index,"outside prediction disagrees with exact additive root repair");
  {json_row row{out.stream,out.okay,"comparison"};row.u("proposal",index);row.u("predicted_root_upper",prediction);row.u("repaired_root",repaired.best_score);
   row.b("outside_exact_for_accumulated_bank",all_exact);row.b("repair_exact",repair_exact);row.b("equal",repair_exact&&all_exact&&prediction==repaired.best_score);row.u("proposal_work_cumulative",proposal.spent);}
  if(repair_exact)++compared;else {if(err.code!=errc::none&&err.code!=errc::resource_limit)return false;if(err.code!=errc::none)out.problem("repair_cap",err);err={};all_exact=false;stopped=true;stop_reason="repair_cap";break;}
  if(priced.deadline){stopped=true;stop_reason="soft_deadline";break;}
 }
 bool selected_verified=false,selected_in_current=true;
 for(const auto edge:selected_edges)selected_in_current&=edge<current->edges.size();
 if(selected_total!=none&&!selected_in_current){json_row row{out.stream,out.okay,"context_publication_refusal"};row.s("reason","selected_candidate_not_adopted");row.b("published",false);}
 if(selected_total!=none&&!selected_edges.empty()&&selected_in_current&&proposal.remaining()){
  error publication_error{};selected_verified=witness_from_edges(*current,source,selected_edges,selected_total,memory,proposal,opt,out,publication_error);
  if(!selected_verified){out.problem("context_publication",publication_error);if(publication_error.code!=errc::resource_limit){err=publication_error;return false;}}
 }
 if(current!=&source&&!save_family(*current,memory,opt,out,err))return false;
 if(outside_ready&&!outside.inspect(outside_report,err))return false;
 {json_row row{out.stream,out.okay,"summary"};row.b("complete",!stopped&&attempted==bank.size()&&all_exact&&compared==applied&&(selected_total==none||selected_verified));row.s("stop",stop_reason);
  row.u("bank",bank.size());row.u("attempted",attempted);row.u("applied",applied);row.u("exact_repair_comparisons",compared);row.u("queries",queries);row.u("exact_queries",exact_queries);
  row.u("baseline",base.best_score);row.u("final_exact_value",repaired.best_score);row.b("final_repair_exact",repaired.completed&&repaired.optimal);row.u("outside_prediction_upper",prediction);
  row.u("selected_context_total",selected_total);row.u("selected_proposal",selected_proposal);row.b("selected_context_verified",selected_verified);row.u("discovery_work",discovery.spent);row.u("proposal_work",proposal.spent);
  row.u("outside_lifetime_work",outside_report.work);row.u("scan_ns",clock_ns()-scan_begin);row.u("total_ns",clock_ns()-began);row.u("witness_carrier",carrier);row.b("search_exhausted",false);}
 return true;
}
} // namespace

int main(int argc,char** argv) {
 options opt;if(!parse(argc,argv,opt)){usage();return 2;}roles memory;report_file report;error err{};
 if(!report.open(argv[3],err)){fprintf(stderr,"grammar experiment: %s\n",err.message);return 2;}
 bool okay=execute(argv[1],argv[2],opt,memory,report,err);if(!memory.retired()){okay=false;fail(err,errc::invalid_graph,0,"experiment owned roles did not retire");}
 if(!okay)report.problem("fatal",err);memory.budgets(report);
 {json_row row{report.stream,report.okay,"retirement"};row.b("execute_succeeded",okay);row.b("all_owned_roles_retired",memory.retired());}
 const bool written=report.finish(err);if(!okay||!written){fprintf(stderr,"grammar experiment: %s (code%d offset%llu)\n",err.message,int(err.code),(unsigned long long)err.offset);return 1;}return 0;
}
