#include "larch3_grammar_reuse_experiment.hpp"
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/native_witness.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include <string.h>

namespace grammar_reuse_experiment {
namespace {
constexpr uint64_t selection_cap=1200000000,selection_ns_cap=10000000000ULL,refresh_cap=400000000,
 attempt_cap=1936,directed_attempt_cap=2336,copy_rows_cap=1000000;
enum class stage {actual,selection,refresh,seed};
bool selection_stage(stage value) noexcept {return value==stage::selection||value==stage::seed;}
const char* stage_name(stage value) noexcept {return value==stage::seed?"seed":value==stage::selection?"scan":value==stage::refresh?"refresh":"structural";}
const char* decision_name(native_grammar_patch_decision value) noexcept {return value==native_grammar_patch_decision::changed?"changed":value==native_grammar_patch_decision::represented?"represented":value==native_grammar_patch_decision::unsupported?"unsupported":"unavailable";}
native_grammar_patch_catalogue_limits catalogue_limits(const policy& p,uint64_t requests=256) noexcept {
 return {256,requests,p.donor_catalogue==donor_catalogue_mode::diverse?native_grammar_patch_family_order::diverse:native_grammar_patch_family_order::balanced,32640};
}
bool catalogue_choices(native_grammar_patch_preparation& preparation,const graph& current,const uint64_t* seeds,size_t count,
 roles& memory,const policy& p,buffer<native_grammar_patch_request>& output,native_grammar_patch_catalogue_report& report,error& err,uint64_t work) noexcept {
 const auto limits=catalogue_limits(p);
 return p.donor_operator==donor_operator_mode::fragment?
  preparation.catalogue_fragments(current,seeds,count,memory.metadata,memory.query,limits,output,report,err,{},work):
  preparation.catalogue_donors(current,seeds,count,memory.metadata,memory.query,limits,output,report,err,{},work);
}
struct arm_budget {
 ledger owned_total{};ledger& total;ledger selection{selection_cap,0},refresh{refresh_cap,0},novelty{response_novelty::max_work,0};
 uint64_t began{},selection_ns{},selection_began{},ceiling{none},planning_reserve{},selection_time_limit{selection_ns_cap};const policy& p;bool screening{},enforce_selection_time{true},enforce_refresh{},timer_overflow{};
 arm_budget(const policy& value) noexcept:owned_total{value.pair_work,0},total{owned_total},selection{value.selection_work,0},refresh{value.refresh_work,0},began{clock_ns()},selection_time_limit{value.selection_ns},p{value}{}
 arm_budget(const policy& value,ledger& shared,uint64_t start) noexcept:total{shared},selection{shared.remaining(),0},refresh{0,0},novelty{0,0},began{start},p{value},screening{true},enforce_selection_time{false}{}
 uint64_t available(stage value=stage::actual) const noexcept {
  if(screening){const auto left=smaller(total.remaining(),ceiling>total.spent?ceiling-total.spent:0);return selection_stage(value)?smaller(left>planning_reserve?left-planning_reserve:0,selection.remaining()):value==stage::refresh&&enforce_refresh?smaller(left,refresh.remaining()):left;}
  uint64_t reserve{};if(!checked_add(p.publication_reserve_work,novelty.remaining(),reserve)||(value!=stage::refresh&&!checked_add(reserve,refresh.remaining(),reserve)))return 0;
  auto left=total.remaining()>reserve?total.remaining()-reserve:0;
  if(selection_stage(value))left=smaller(left,selection.remaining());else if(value==stage::refresh)left=smaller(left,refresh.remaining());return left;
 }
 bool pay(uint64_t work,stage value,error& err) noexcept {
  if(work>available(value))return fail(err,errc::resource_limit,total.spent,"admission phase reservation exhausted");
  if(!total.debit(work,err))return false;return screening&&!enforce_refresh&&value==stage::refresh?true:selection_stage(value)?selection.debit(work,err):value==stage::refresh?refresh.debit(work,err):true;
 }
 bool live(stage value,uint64_t phase_began,error& err) const noexcept {
  if(soft_stop(began,p.common))return fail(err,errc::resource_limit,total.spent,"admission arm soft deadline");
  if(timer_overflow)return fail(err,errc::overflow,selection_ns,"admission selection timer overflow");
  if(enforce_selection_time&&selection_stage(value)){uint64_t elapsed{};if(!checked_add(selection_ns,clock_ns()-(selection_began?selection_began:phase_began),elapsed))return fail(err,errc::overflow,selection_ns,"admission selection timer overflow");if(elapsed>=selection_time_limit)return fail(err,errc::resource_limit,selection.spent,"admission accumulated selection deadline");}
  if(!available(value))return fail(err,errc::resource_limit,total.spent,"admission phase WORK unavailable");return true;
 }
 void begin_selection() noexcept {selection_began=clock_ns();}
 void end_selection() noexcept {uint64_t next{};if(!checked_add(selection_ns,clock_ns()-selection_began,next))timer_overflow=true;else selection_ns=next;selection_began=0;}
};
struct copied_function {
 buffer<uint64_t> baselines;buffer<uint8_t> masks;uint64_t value{none},upper{none},winner{none},context{none},queries{};bool complete{},exact{},upper_available{};
 explicit copied_function(memory_budget& memory) noexcept:baselines{memory},masks{memory}{}
 copied_function(copied_function&&)=default;copied_function& operator=(copied_function&&)=default;
};
struct arm_result {
 uint64_t initial{},value{},adoptions{},strict{},exploratory{},descriptions{},complete_trials{},unknown_trials{},prepared_calls{},cold_calls{},prepared_clones{},cold_clones{},ns{};
 bool complete{},capped{},deadline{},chart_matches{true},publication{};const char* stop{"bounded_prefix_complete"};
};
struct preparation_snapshot {
 native_grammar_patch_preparation& owner;native_grammar_patch_preparation_report& known;report_file& out;
 ~preparation_snapshot(){auto report=known;error inspection{};if(owner.inspect(report,inspection))known=report;preparation_event(out,"arm_final",none,known,0);}
};
bool capture_trial(const native_grammar_profile_bank& bank,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
 copied_function& function,memory_budget& memory,arm_budget& budget,stage phase,uint64_t phase_began,error& err) noexcept {
 native_grammar_profile_bank_report report{};if(!bank.inspect(report,err))return false;
 if(!report.trial||!report.trial_complete||!report.trial_rows||report.trial_rows>copy_rows_cap)return fail(err,errc::resource_limit,report.trial_rows,"complete bounded trial function unavailable");
 uint64_t cells{};if(!checked_mul(report.trial_rows,patterns.size(),cells)||cells>__SIZE_MAX__||report.trial_rows>__SIZE_MAX__)return fail(err,errc::overflow,report.trial_rows,"trial copy plane overflow");
 if(!budget.live(phase,phase_began,err)||!budget.pay(report.trial_rows+cells,phase,err)||!function.baselines.resize(size_t(report.trial_rows),err)||!function.masks.resize(size_t(cells),err))return false;
 for(uint64_t row=0;row<report.trial_rows;++row){if(!budget.live(phase,phase_began,err))return false;native_grammar_profile_bank_trial_row entry{};if(!bank.inspect_trial_row(row,entry,err))return false;function.baselines[row]=entry.baseline;memory.note_copy(sizeof(uint64_t));
  for(uint64_t first=0;first<patterns.size();){dag_fitch_chart_profile_cell copied_cells[64]{};size_t copied{};const auto count=size_t(smaller(64,patterns.size()-first));
   if(!budget.live(phase,phase_began,err)||!budget.pay(count,phase,err)||!bank.copy_trial_profile(row,first,copied_cells,count,copied,err)||copied!=count)return false;memory.note_copy(uint64_t(count)*sizeof(dag_fitch_chart_profile_cell));
   for(size_t j=0;j<count;++j){const auto& wanted=patterns[first+j];const auto& got=copied_cells[j];if(got.pattern!=wanted.pattern||got.representative_site!=wanted.representative_site||got.weight!=wanted.weight||got.reference!=wanted.reference)
     return fail(err,errc::invalid_graph,first+j,"trial copy original pattern frame changed");function.masks[row*patterns.size()+first+j]=got.mask;}memory.note_copy(count);first+=count;
  }
 }function.complete=true;return true;
}
bool price_copy(const graph& source,const dag_fitch_chart& base,native_grammar_outside& outside,copied_function& function,
 size_t patterns,arm_budget& budget,stage phase,uint64_t phase_began,error& err) noexcept {
 for(uint64_t row=0;row<function.baselines.size();++row){if(!budget.live(phase,phase_began,err))return false;native_grammar_outside_query query{};
  const auto* masks=patterns?function.masks.data()+row*patterns:nullptr;
  const bool queried=outside.query(source,source,base,function.baselines[row],masks,patterns,query,err,{},budget.available(phase));
  if(!budget.pay(query.work,phase,err))return false;++function.queries;
  if(query.upper_available&&(!function.upper_available||query.upper_bound<function.upper)){function.upper_available=true;function.upper=query.upper_bound;function.winner=row;function.context=query.row;}
  if(!queried||!query.complete||!query.exact||!query.upper_available)return err.code!=errc::none?false:fail(err,errc::resource_limit,row,"trial outside query incomplete");
 }function.exact=function.complete&&function.upper_available;function.value=function.exact?function.upper:none;return function.exact;
}
bool evaluate(const graph& source,const graph& current,const dag_fitch_chart& base,native_grammar_outside& outside,native_grammar_patch_preparation& preparation,
 native_grammar_profile_bank& bank,const native_grammar_patch_request& request,uint64_t raw,uint64_t round,const char* arm,stage phase,
 const buffer<dag_fitch_chart_pattern_descriptor>& patterns,roles& memory,arm_budget& budget,arm_result& result,copied_function& function,
 bool price,native_grammar_patch_decision& decision,report_file& out,error& err,bool represented_seed=false) noexcept {
 const auto began=clock_ns();if(!budget.live(phase,began,err))return false;native_grammar_patch_preflight_report described{};
 const bool okay=preparation.describe_trial(current,request,memory.query,described,err,{},smaller(budget.p.call_work,budget.available(phase)));++result.descriptions;
 if(!budget.pay(described.work,phase,err))return false;decision=described.decision;
 {json_row row{out.stream,out.okay,"trial_description"};row.s("arm",arm);row.s("stage",stage_name(phase));row.u("round",round);row.u("raw_recipe",raw);row.s("decision",decision_name(decision));row.b("complete",okay&&described.completed);row.u("work",described.work);row.u("copy_bytes",described.copy_bytes);row.u("ns",described.total_ns);row.u("error",uint64_t(err.code));row.u("rejection_code",uint64_t(described.rejection.code));row.s("rejection_reason",described.rejection.message);row.b("source_constructed",false);preflight_fields(row,described);}
 if(!okay||!described.completed){++result.unknown_trials;return false;}
 if(decision!=(represented_seed?native_grammar_patch_decision::represented:native_grammar_patch_decision::changed)||!price)return true;
 native_grammar_profile_bank_report report{};if(!bank.inspect(report,err))return false;const auto before=report.work,bank_copy_before=report.copy_bytes,copy_before=memory.metadata.tracked_copy_bytes(),profile_began=clock_ns(),work_before=budget.total.spent;
 if(report.stop!=native_grammar_profile_bank_stop::none){++result.unknown_trials;return fail(err,errc::resource_limit,report.work,"admission trial bank has a terminal cap; no reset or refill");}
 const bool prepared=bank.prepare_trial(current,preparation,memory.query,report,err,{},smaller(budget.p.call_work,budget.available(phase)));
 if(report.work<before||!budget.pay(report.work-before,phase,err))return false;
 const bool captured=prepared&&report.trial_complete&&capture_trial(bank,patterns,function,memory.metadata,budget,phase,began,err);
 const auto copy_after=memory.metadata.tracked_copy_bytes();
 {json_row row{out.stream,out.okay,"trial_function"};row.s("arm",arm);row.s("stage",stage_name(phase));row.u("round",round);row.u("raw_recipe",raw);row.u("rows",report.trial_rows);row.u("patterns",patterns.size());row.b("complete",captured);row.b("unknown",!captured);row.u("work",budget.total.spent-work_before);row.u("copy_bytes",copy_before==none||copy_after==none||copy_after<copy_before?none:copy_after-copy_before);row.u("bank_copy_bytes",bank_copy_before==none||report.copy_bytes==none||report.copy_bytes<bank_copy_before?none:report.copy_bytes-bank_copy_before);row.u("ns",clock_ns()-profile_began);row.b("source_constructed",false);}
 const auto pricing_began=clock_ns(),pricing_before=budget.total.spent;const bool priced=captured&&price_copy(source,base,outside,function,patterns.size(),budget,phase,began,err);
 bank.discard_trial();
 {json_row row{out.stream,out.okay,"trial_value"};row.s("arm",arm);row.s("stage",stage_name(phase));row.u("round",round);row.u("raw_recipe",raw);row.u("exact_value",priced?function.value:none);row.u("lower_bound",priced?function.value:0);row.u("attained_upper",function.upper_available?function.upper:none);row.b("attained_upper_available",function.upper_available);row.b("complete",priced);row.b("exact",priced);row.b("unknown",!priced);row.u("queries",function.queries);row.u("winning_regional_row",function.winner);row.u("winning_outside_row",function.context);row.u("work",budget.total.spent-pricing_before);row.u("ns",clock_ns()-pricing_began);}
 if(priced)++result.complete_trials;else ++result.unknown_trials;
 return priced?true:err.code!=errc::none?false:fail(err,errc::resource_limit,raw,"trial function or H incomplete");
}
bool compare_preview(const copied_function& function,const native_grammar_profile_bank& bank,uint64_t proposal,uint64_t raw,const char* arm,
 const buffer<dag_fitch_chart_pattern_descriptor>& patterns,memory_budget& memory,arm_budget& budget,uint64_t& actual_winner,report_file& out,error& err) noexcept {
 const auto began=clock_ns(),before=budget.total.spent;native_grammar_profile_bank_report report{};if(!bank.inspect(report,err)||!report.complete)return false;
 if(report.pending_rows!=function.baselines.size())return fail(err,errc::invalid_graph,proposal,"preview and actual function widths differ");actual_winner=none;
 for(uint64_t row=0;row<function.baselines.size();++row){bool found=false;
  for(uint64_t other=0;other<report.pending_rows&&!found;++other){if(!budget.live(stage::actual,began,err)||!budget.pay(1,stage::actual,err))return false;native_grammar_profile_bank_row candidate{};if(!bank.inspect_pending_row(other,candidate,err))return false;bool same=true;
   for(uint64_t first=0;first<patterns.size()&&same;){dag_fitch_chart_profile_cell cells[64]{};size_t copied{};const auto count=size_t(smaller(64,patterns.size()-first));
    if(!budget.live(stage::actual,began,err)||!budget.pay(count,stage::actual,err)||!bank.copy_pending_profile(other,first,cells,count,copied,err)||copied!=count)return false;
    memory.note_copy(uint64_t(count)*sizeof(dag_fitch_chart_profile_cell));
    for(size_t j=0;j<count;++j){const auto& wanted=patterns[first+j];if(cells[j].pattern!=wanted.pattern||cells[j].representative_site!=wanted.representative_site||cells[j].weight!=wanted.weight||cells[j].reference!=wanted.reference)return fail(err,errc::invalid_graph,first+j,"actual preview comparison pattern frame changed");same&=cells[j].mask==function.masks[row*patterns.size()+first+j];}first+=count;
   }
   if(same){if(candidate.baseline!=function.baselines[row])return fail(err,errc::invalid_graph,row,"preview and actual same-mask costs differ");found=true;if(row==function.winner)actual_winner=other;}
  }if(!found)return fail(err,errc::invalid_graph,row,"preview and actual full functions differ");
 }
 if(actual_winner==none)return fail(err,errc::invalid_graph,proposal,"preview winner absent from actual function");
 json_row row{out.stream,out.okay,"preview_actual_comparison"};row.s("arm",arm);row.u("proposal",proposal);row.u("raw_recipe",raw);row.u("rows",report.pending_rows);row.u("patterns",patterns.size());row.u("work",budget.total.spent-before);row.u("ns",clock_ns()-began);row.b("complete",true);row.b("equal",true);row.b("h_verified_by_full_function_equality",true);row.b("actual_h_requeried",false);return true;
}
bool select(const graph& source,const graph& current,const dag_fitch_chart& base,native_grammar_outside& outside,native_grammar_patch_preparation& preparation,
 native_grammar_profile_bank& bank,const port_plan& plan,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,const char* arm,bool demand,
 uint64_t round,bool (&used)[256],roles& memory,arm_budget& budget,arm_result& result,uint64_t& selected,copied_function& best,bool& prefix_complete,report_file& out,error& err) noexcept {
 selected=none;prefix_complete=true;budget.begin_selection();
 struct selection_footer {arm_budget& budget;~selection_footer(){budget.end_selection();}} measured{budget};
 for(uint64_t raw=0;raw<plan.raw_count;++raw){if(used[raw])continue;copied_function candidate{memory.metadata};native_grammar_patch_decision decision{};
  const bool evaluated=evaluate(source,current,base,outside,preparation,bank,plan.raw[raw],raw,round,arm,stage::selection,patterns,memory,budget,result,candidate,demand,decision,out,err);
  if(!demand)used[raw]=true;
  if(!evaluated){bank.discard_trial();if(err.code!=errc::resource_limit&&err.code!=errc::unsupported)return false;out.problem("admission_selection_prefix",err);err={};prefix_complete=false;result.capped=true;break;}
  if(decision!=native_grammar_patch_decision::changed)continue;
  if(!demand){selected=raw;return true;}
  if(!budget.pay(1,stage::selection,err)){out.problem("admission_ranking_cap",err);err={};prefix_complete=false;result.capped=true;break;}
  if(candidate.value>=result.value&&result.exploratory>=2)continue;
  if(selected==none||candidate.value<best.value||(candidate.value==best.value&&raw<selected)){selected=raw;best=static_cast<copied_function&&>(candidate);}
 }
 return true;
}
bool same_donor_key(const native_grammar_patch_request& a,const native_grammar_patch_request& b) noexcept {
 const auto same=[](native_grammar_patch_block x,native_grammar_patch_block y) noexcept {return x.parent==y.parent&&x.clade==y.clade;};
 if(a.kind!=b.kind||a.parent!=b.parent||a.clade!=b.clade||a.root!=b.root)return false;
 if(a.kind==native_grammar_patch_kind::donor_fragment){
  if(a.topology>=3||b.topology>=3)return false;
  // Canonical binary-form identity: unordered INNER pair plus OUTER family.
  // All three actual donor coordinates participate, even after pool reorder.
  constexpr uint8_t partition[3][3]{{0,1,2},{0,2,1},{1,2,0}};
  const auto* x=partition[a.topology];const auto* y=partition[b.topology];
  return same(a.donors[x[2]],b.donors[y[2]])&&
   ((same(a.donors[x[0]],b.donors[y[0]])&&same(a.donors[x[1]],b.donors[y[1]]))||
    (same(a.donors[x[0]],b.donors[y[1]])&&same(a.donors[x[1]],b.donors[y[0]])));
 }
 return a.kind==native_grammar_patch_kind::donor_join&&
  ((same(a.donors[0],b.donors[0])&&same(a.donors[1],b.donors[1]))||(same(a.donors[0],b.donors[1])&&same(a.donors[1],b.donors[0])));
}
void catalogue_event(const native_grammar_patch_catalogue_report& report,bool complete,const char* arm,const char* phase,uint64_t round,const policy& p,report_file& out,const error& err,const char* kind="directed_catalogue") noexcept {
 json_row row{out.stream,out.okay,kind};row.s("arm",arm);row.s("stage",phase);row.u("round",round);row.u("preparation_generation",report.generation);row.u("preparation_revision",report.revision);row.u("seeds",report.seeds);row.u("roots",report.roots);row.u("visited_nodes",report.visited_nodes);row.u("visited_groups",report.visited_groups);row.u("families",report.families);row.u("duplicate_hits",report.duplicate_hits);row.u("pairs",report.pairs);row.u("compatible_pairs",report.compatible_pairs);row.u("requests",report.requests);row.u("work",report.work);row.u("copy_bytes",report.copy_bytes);row.u("set_node_visits",report.set_node_visits);row.u("set_ns",report.set_ns);row.u("ns",report.total_ns);row.u("error",uint64_t(err.code));row.b("complete",complete);row.b("unknown",!complete);row.b("family_truncated",report.family_truncated);row.b("request_truncated",report.request_truncated);row.b("source_constructed",false);row.s("donor_operator",donor_operator_name(p.donor_operator));row.s("donor_catalogue",donor_catalogue_name(p.donor_catalogue));row.u("fragment_triples",report.fragment_triples);row.u("fingerprint_matches",report.fingerprint_matches);row.u("exact_cover_checks",report.exact_cover_checks);row.b("pair_truncated",report.pair_truncated);
}
bool select_directed(const graph& source,const graph& current,const dag_fitch_chart& base,native_grammar_outside& outside,native_grammar_patch_preparation& preparation,
 native_grammar_profile_bank& bank,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,const char* arm,uint64_t round,
 const native_grammar_patch_request* accepted,uint64_t accepted_count,roles& memory,arm_budget& budget,arm_result& result,uint64_t& selected,
 native_grammar_patch_request& selected_request,copied_function& best,bool& prefix_complete,report_file& out,error& err) noexcept {
 selected=none;prefix_complete=true;budget.begin_selection();struct footer {arm_budget& budget;~footer(){budget.end_selection();}} measured{budget};
 buffer<native_grammar_patch_request> roots{memory.metadata},pairs{memory.metadata};native_grammar_patch_catalogue_report catalogue{};
 if(!budget.live(stage::selection,budget.selection_began,err))return false;
 bool enumerated=preparation.catalogue_roots(current,memory.metadata,memory.query,catalogue_limits(budget.p,32),roots,catalogue,err,{},smaller(budget.p.call_work,budget.available(stage::selection)));
 if(!budget.pay(catalogue.work,stage::selection,err))return false;catalogue_event(catalogue,enumerated&&catalogue.completed,arm,"roots",round,budget.p,out,err);
 if(!enumerated||!catalogue.completed)return err.code!=errc::none?false:fail(err,errc::resource_limit,round,"directed root catalogue incomplete");
 struct seed {uint64_t root{},value{};} beam[4]{};uint64_t count{};bool seed_prefix_complete=true;
 for(uint64_t raw=0;raw<roots.size();++raw){copied_function function{memory.metadata};native_grammar_patch_decision decision{};
  const bool priced=evaluate(source,current,base,outside,preparation,bank,roots[raw],raw,round,arm,stage::seed,patterns,memory,budget,result,function,true,decision,out,err,true);
  const bool complete=priced&&decision==native_grammar_patch_decision::represented&&function.exact;
  {json_row row{out.stream,out.okay,"directed_seed_value"};row.s("arm",arm);row.u("round",round);row.u("raw_recipe",raw);request_fields(row,roots[raw]);row.u("current_before",result.value);row.u("exact_value",complete?function.value:none);row.b("complete",complete);row.b("exact",complete);row.b("unknown",!complete);row.b("represented",decision==native_grammar_patch_decision::represented);row.b("existing_root_invariant_ok",complete&&function.value>=result.value);}
  if(complete&&function.value<result.value)return fail(err,errc::invalid_graph,roots[raw].root,"an attached seed root improves the exact current grammar");
  if(!priced){bank.discard_trial();if(err.code!=errc::resource_limit&&err.code!=errc::unsupported)return false;out.problem("directed_seed_prefix",err);err={};seed_prefix_complete=false;prefix_complete=false;result.capped=true;break;}
  if(!complete){seed_prefix_complete=false;prefix_complete=false;result.capped=true;continue;}if(!budget.pay(4,stage::selection,err))return false;const bool full=count==4;uint64_t at=full?3:count++;
  if(full&&(beam[3].value<function.value||(beam[3].value==function.value&&beam[3].root<roots[raw].root)))continue;
  beam[at]={roots[raw].root,function.value};while(at&&(beam[at].value<beam[at-1].value||(beam[at].value==beam[at-1].value&&beam[at].root<beam[at-1].root))){const auto prior=beam[at-1];beam[at-1]=beam[at];beam[at]=prior;--at;}
 }
 if(!count)return true;native_grammar_profile_bank_report bank_report{};if(!bank.inspect(bank_report,err))return false;
 if(bank_report.stop!=native_grammar_profile_bank_stop::none)return fail(err,errc::resource_limit,bank_report.work,"directed seed bank terminal cap; no refill");
 uint64_t seeds[4]{};for(uint64_t i=0;i<count;++i){seeds[i]=beam[i].root;json_row row{out.stream,out.okay,"directed_seed_choice"};row.s("arm",arm);row.u("round",round);row.u("ordinal",i);row.u("root",beam[i].root);row.u("exact_value",beam[i].value);row.u("identity_anchor",beam[0].root);row.b("seed_prefix_complete",seed_prefix_complete);row.b("global_seed_claim",false);}
 if(!budget.live(stage::selection,budget.selection_began,err))return false;catalogue={};
 enumerated=catalogue_choices(preparation,current,seeds,size_t(count),memory,budget.p,pairs,catalogue,err,smaller(budget.p.call_work,budget.available(stage::selection)));
 if(!budget.pay(catalogue.work,stage::selection,err))return false;catalogue_event(catalogue,enumerated&&catalogue.completed,arm,"donors",round,budget.p,out,err);
 if(!enumerated||!catalogue.completed)return err.code!=errc::none?false:fail(err,errc::resource_limit,round,"directed donor catalogue incomplete");
 for(uint64_t raw=0;raw<pairs.size();++raw){
  {json_row row{out.stream,out.okay,"directed_request"};row.s("arm",arm);row.u("round",round);row.u("raw_recipe",raw);request_fields(row,pairs[raw]);}
  if(!budget.pay(accepted_count+1,stage::selection,err))return false;bool used=false;for(uint64_t i=0;i<accepted_count;++i)used|=same_donor_key(accepted[i],pairs[raw]);
  copied_function candidate{memory.metadata};native_grammar_patch_decision decision{native_grammar_patch_decision::unavailable};bool evaluated=true;
  if(!used)evaluated=evaluate(source,current,base,outside,preparation,bank,pairs[raw],raw,round,arm,stage::selection,patterns,memory,budget,result,candidate,true,decision,out,err);
  const bool complete=evaluated&&!used&&decision==native_grammar_patch_decision::changed&&candidate.exact;char margin[32]{};
  if(complete){if(candidate.value<result.value)snprintf(margin,sizeof(margin),"%llu",(unsigned long long)(result.value-candidate.value-1));else snprintf(margin,sizeof(margin),"-%llu",(unsigned long long)(candidate.value-result.value+1));}
  {json_row row{out.stream,out.okay,"directed_candidate"};row.s("arm",arm);row.u("round",round);row.u("raw_recipe",raw);row.u("current_before",result.value);row.u("exact_value",complete?candidate.value:none);row.s("completion_margin",margin);row.s("decision",used?"used":decision_name(decision));row.b("complete",complete);row.b("exact",complete);row.b("unknown",!evaluated);row.b("strict_eligible",complete&&candidate.value<result.value);row.b("used_key_skip",used);}
  if(!evaluated){bank.discard_trial();if(err.code!=errc::resource_limit&&err.code!=errc::unsupported)return false;out.problem("directed_candidate_prefix",err);err={};prefix_complete=false;result.capped=true;break;}
  if(!complete||(candidate.value>=result.value&&result.exploratory>=2))continue;
  if(selected==none||candidate.value<best.value||(candidate.value==best.value&&raw<selected)){selected=raw;selected_request=pairs[raw];best=static_cast<copied_function&&>(candidate);}
 }
 return true;
}
bool collect_support(const graph& source,native_grammar_outside& outside,native_grammar_profile_bank& bank,const copied_function& preview,
 uint64_t actual_row,const native_grammar_patch_report& patch,roles& memory,arm_budget& budget,buffer<uint64_t>& support,report_file& out,error& err) noexcept {
 const auto began=clock_ns(),before=budget.total.spent;native_grammar_outside_row context{};if(!outside.inspect_row(preview.context,context,err))return false;
 if(!budget.pay(context.context_edges+1,stage::actual,err)||!support.resize(size_t(context.context_edges),err))return false;size_t copied{};
 if(!outside.copy_context_edges(preview.context,0,support.data(),support.size(),copied,err)||copied!=support.size())return false;memory.metadata.note_copy(context.context_edges*sizeof(uint64_t));
 if(!support.push(patch.attachment_edge,err))return false;memory.metadata.note_copy(sizeof(uint64_t));
 native_grammar_profile_bank_report profile{};if(!bank.inspect(profile,err))return false;const auto old_work=profile.work;buffer<uint64_t> regional{memory.metadata};native_grammar_profile_bank_witness_report receipt{};
 const bool emitted=bank.copy_pending_edges(actual_row,memory.metadata,memory.query,regional,receipt,err,{},smaller(budget.p.call_work,budget.available()));const error cause=err;error inspection{};if(!bank.inspect(profile,inspection)){err=inspection;return false;}
 if(profile.work<old_work||!budget.pay(profile.work-old_work,stage::actual,err))return false;err=cause;if(!emitted||!receipt.completed)return false;
 if(!budget.pay(regional.size(),stage::actual,err))return false;for(const auto edge:regional){if(!support.push(edge,err))return false;memory.metadata.note_copy(sizeof(uint64_t));}
 if(!budget.pay(support.size(),stage::actual,err))return false;for(const auto edge:support)if(edge>=source.edges.size())return fail(err,errc::invalid_graph,edge,"trial support references a nonactual candidate edge");
 json_row row{out.stream,out.okay,"admission_support"};row.u("edges",support.size());row.u("work",budget.total.spent-before);row.u("ns",clock_ns()-began);row.b("complete",true);return true;
}
bool apply_candidate(const graph& source,const graph*& current,graph& candidate,memory_budget& provider,dag_fitch_chart& repair,dag_fitch_chart_metrics& repaired,
 native_grammar_patch_preparation& preparation,native_grammar_profile_bank& bank,native_grammar_outside& outside,response_novelty& novelty,
 const native_grammar_patch_request& request,const copied_function& preview,uint64_t raw,uint64_t proposal,const char* arm,
 const buffer<dag_fitch_chart_pattern_descriptor>& patterns,const policy& p,roles& memory,arm_budget& budget,arm_result& result,buffer<uint64_t>& incumbent,report_file& out,error& err) noexcept {
 const auto began=clock_ns();if(!budget.live(stage::actual,began,err))return false;native_grammar_patch_report patch{};++result.prepared_calls;
 const bool built=preparation.build(*current,request,candidate,loading(provider),memory.query,patch,err,{},smaller(budget.p.call_work,budget.available()));
 result.prepared_clones+=candidate.finalized&&candidate.nodes.size()!=0;if(!budget.pay(patch.work,stage::actual,err))return false;patch_event(out,"prepared",none,proposal,patch,patch.work,err);
 if(!built||!patch.completed)return false;if(!patch.changed||!patch.single_port||!patch.prefix_preserved||!patch.observations_preserved||!patch.canonical_keys_unique)return fail(err,errc::invalid_graph,raw,"refreshed trial and actual patch classification differ");
 if(!budget.live(stage::actual,began,err))return false;
 {
  graph cold;native_grammar_patch_report reference{};native_grammar_patch_limits limits{};limits.max_work=smaller(budget.p.call_work,budget.available());limits.allow_region_local_union=p.root_union==root_union_mode::local;++result.cold_calls;
  const bool copied=patch_native_grammar(*current,request,cold,loading(memory.raw),memory.query,limits,reference,err);result.cold_clones+=cold.finalized&&cold.nodes.size()!=0;
  if(!budget.pay(reference.work,stage::actual,err))return false;patch_event(out,"cold",none,proposal,reference,reference.work,err);if(!copied||!reference.completed)return false;
  if(!reference.changed)return fail(err,errc::invalid_graph,raw,"cold patch and refreshed trial classification differ");
  ledger comparison{budget.available(),0};const bool equal=compare_patch_graphs(cold,reference.root,candidate,patch.root,proposal,memory,comparison,out,err,p.call_work);if(!budget.pay(comparison.spent,stage::actual,err)||!equal)return false;
  if(!budget.live(stage::actual,began,err))return false;cold_local local{memory};ledger pricing{budget.available(),0};
  const bool priced=prepare_cold_local(cold,reference.root,proposal,patterns,p,memory,pricing,local,out,err);if(!budget.pay(pricing.spent,stage::actual,err)||!priced)return false;
  native_grammar_profile_bank_report profiles{};if(!bank.inspect(profiles,err))return false;const auto before=profiles.work;
  if(!budget.live(stage::actual,began,err))return false;const bool prepared=bank.prepare_pending(*current,candidate,preparation,memory.query,profiles,err,{},smaller(budget.p.call_work,budget.available()));
  if(profiles.work<before||!budget.pay(profiles.work-before,stage::actual,err))return false;
  if(!prepared||!profiles.complete)return err.code!=errc::none?false:fail(err,errc::resource_limit,raw,"actual pending profile function incomplete");
  ledger functions{budget.available(),0};const bool same=compare_profiles(local,bank,profiles.pending_rows,proposal,patterns,budget.began,p,functions,out,err);if(!budget.pay(functions.spent,stage::actual,err)||!same)return false;
 }
 uint64_t actual_row{};if(!compare_preview(preview,bank,proposal,raw,arm,patterns,memory.metadata,budget,actual_row,out,err))return false;
 const auto novelty_before=budget.novelty.spent;novelty.prepare(bank,proposal,out);if(!budget.total.debit(budget.novelty.spent-novelty_before,err))return false;
 const bool strict=preview.value<result.value;buffer<uint64_t> proposed_support{memory.metadata};if(strict&&!collect_support(candidate,outside,bank,preview,actual_row,patch,memory,budget,proposed_support,out,err))return false;
 if(!budget.live(stage::actual,began,err))return false;const auto before_value=result.value,prediction=smaller(before_value,preview.value),repair_before=repaired.work,repair_began=clock_ns();
 dag_fitch_chart_extension_limits extension{};extension.max_work=smaller(budget.p.call_work,budget.available());const bool extended=repair.extend_source(candidate,memory.query,extension,repaired,err,{},budget.available());
 if(repaired.work<repair_before||!budget.pay(repaired.work-repair_before,stage::actual,err))return false;if(repaired.extension.adopted)result.chart_matches=false;
 if(extended&&!repaired.extension.adopted)return fail(err,errc::invalid_graph,raw,"private root repair did not bind actual candidate");
 bool solved=false;if(extended){const auto solve_before=repaired.work;solved=repair.solve(memory.query,repaired,err,{},budget.available());if(repaired.work<solve_before||!budget.pay(repaired.work-solve_before,stage::actual,err))return false;}
 const bool exact=solved&&repaired.completed&&repaired.optimal;
 {json_row row{out.stream,out.okay,"admission_comparison"};row.s("arm",arm);row.u("proposal",proposal);row.u("raw_recipe",raw);row.u("current_before",before_value);row.u("joined_exact",preview.value);row.u("predicted_union",prediction);row.u("repaired_root",exact?repaired.best_score:none);row.u("work",repaired.work-repair_before);row.u("ns",clock_ns()-repair_began);row.b("repair_exact",exact);row.b("equal",exact&&repaired.best_score==prediction);row.b("private_chart_adopted",repaired.extension.adopted);row.b("source_adopted",false);}
 if(!exact)return err.code!=errc::none?false:fail(err,errc::resource_limit,raw,"private exact root repair incomplete");
 if(repaired.best_score!=prediction)return fail(err,errc::invalid_graph,raw,"complete trial H differs from private exact root");
 if(!preparation.adopt(candidate,err)||!bank.accept_pending(candidate,err))return false;novelty.accept(proposal,out);
 const graph* old=current;current=&candidate;result.value=prediction;result.chart_matches=true;++result.adoptions;if(strict){++result.strict;incumbent=static_cast<buffer<uint64_t>&&>(proposed_support);}else ++result.exploratory;
 if(old!=&source){auto* retired=const_cast<graph*>(old);retired->~graph();::new(static_cast<void*>(retired))graph{};}
 {json_row row{out.stream,out.okay,"admission_commit"};row.s("arm",arm);row.u("proposal",proposal);row.u("raw_recipe",raw);row.u("current_best",result.value);row.u("nodes",current->nodes.size());row.u("edges",current->edges.size());row.b("strict",strict);row.b("exploratory",!strict);row.b("source_adopted",true);}return true;
}
void final_bank_event(native_grammar_profile_bank& bank,const char* arm,report_file& out,native_grammar_profile_bank_report* drained=nullptr) noexcept {
 bank.discard_trial();native_grammar_profile_bank_report report{};error err{};const bool available=bank.inspect(report,err);
 if(available&&drained)*drained=report;
 json_row row{out.stream,out.okay,"arm_profile_bank_final"};row.s("arm",arm);row.b("available",available);row.b("initialized",report.initialized);row.b("pending",report.pending);row.b("trial",report.trial);row.b("complete",report.complete);row.b("trial_complete",report.trial_complete);row.u("stop",uint64_t(report.stop));row.u("error",uint64_t(err.code));
 row.u("work",report.work);row.u("copy_bytes",report.copy_bytes);row.u("states",report.states);row.u("active_states",report.active_states);row.u("products",report.products);row.u("choices",report.choices);row.u("attempts",report.attempts);row.u("adoptions",report.adoptions);row.u("discards",report.discards);
 row.u("imported_nodes",report.imported_nodes);row.u("imported_rows",report.imported_rows);row.u("reused_nodes",report.reused_nodes);row.u("composed_nodes",report.composed_nodes);row.u("composition_rows",report.composition_rows);row.u("cached_families",report.cached_families);row.u("family_hits",report.family_hits);row.u("family_profile_rows",report.family_profile_rows);
 row.u("pending_rows",report.pending_rows);row.u("trial_rows",report.trial_rows);row.u("trial_attempts",report.trial_attempts);row.u("trial_discards",report.trial_discards);row.u("trial_work",report.trial_work);row.u("trial_states",report.trial_states);row.u("trial_products",report.trial_products);row.u("trial_choices",report.trial_choices);row.u("trial_composed_nodes",report.trial_composed_nodes);row.u("owner_current_bytes",report.owner_current_bytes);row.u("owner_peak_bytes",report.owner_peak_bytes);
}
bool run_arm(const graph& source,const dag_fitch_chart& base,const port_plan& plan,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
 const buffer<uint64_t>& initial_support,uint64_t initial,const char* arm,bool demand,bool directed,const policy& p,roles& memory,extra_roles& extra,arm_result& result,report_file& out,error& err) noexcept {
 arm_budget budget{p};graph first,second;dag_fitch_chart repair;dag_fitch_chart_metrics repaired{};native_grammar_outside outside;native_grammar_patch_preparation preparation;native_grammar_profile_bank bank;
 native_grammar_patch_preparation_report prepared_lifetime{};preparation_snapshot final_preparation{preparation,prepared_lifetime,out};
 const graph* current=&source;buffer<uint64_t> incumbent{memory.metadata};response_novelty novelty{extra.novelty,patterns,budget.novelty,budget.began,p};result.initial=initial;result.value=initial;
 const bool executed=[&]() noexcept {
  if(!budget.live(stage::actual,budget.began,err))return false;options options=p.common;options.chart_work=smaller(options.chart_work,budget.available());
  const bool bootstrapped=setup_chart(source,repair,memory.repair_chart,memory.query,options,repaired,out,"arm_repair_baseline",err);
  if(!budget.pay(repaired.work,stage::actual,err))return false;result.chart_matches=repaired.initialized;if(!bootstrapped)return false;
  if(repaired.best_score!=initial)return fail(err,errc::invalid_graph,0,"isolated arm Base value differs from frozen Base");
  if(!budget.live(stage::actual,budget.began,err))return false;auto& prepared=prepared_lifetime;
  const bool prepared_ok=preparation.initialize(source,plan.port.parent,plan.port.clade,extra.preparation,memory.query,{source_nodes,source_edges,budget.available(),p.generation==proposal_generation::directed?directed_attempt_cap:attempt_cap,p.root_union==root_union_mode::local},prepared,err);
  if(!budget.pay(prepared.work,stage::actual,err))return false;preparation_event(out,"arm_initialize",none,prepared,prepared.work);if(!prepared_ok)return false;
  if(!budget.live(stage::actual,budget.began,err))return false;native_grammar_profile_bank_report profiles{};native_grammar_profile_bank_limits bank_limits{};bank_limits.max_work=budget.available();
  const bool bank_ok=bank.initialize(source,source,base,plan.port,extra.profiles,memory.query,bank_limits,profiles,err);if(!budget.pay(profiles.work,stage::actual,err))return false;if(!bank_ok||!profiles.initialized)return false;
  if(!budget.live(stage::actual,budget.began,err))return false;native_grammar_outside_report context{};native_grammar_outside_limits outside_limits{};outside_limits.max_work=smaller(p.common.outside_work,budget.available());outside_limits.max_rows=4096;outside_limits.max_context_edges=1000000;
  const bool outside_ok=outside.initialize(source,source,base,plan.port,memory.outside,memory.query,outside_limits,context,err);if(!budget.pay(context.work,stage::actual,err))return false;
  {json_row row{out.stream,out.okay,"arm_outside"};row.s("arm",arm);row.u("work",context.work);row.u("rows",context.target_rows);row.u("ns",context.total_ns);row.b("complete",outside_ok&&context.completed&&context.initialized);}
  if(!outside_ok||!context.completed||!context.initialized)return err.code!=errc::none?false:fail(err,errc::resource_limit,0,"arm outside preparation incomplete");
  const auto novelty_before=budget.novelty.spent;novelty.initialize(source,base,plan.port,out);if(!budget.total.debit(budget.novelty.spent-novelty_before,err))return false;
  bool used[256]{};native_grammar_patch_request accepted[8]{};uint64_t accepted_count{};graph* slots[]={&first,&second};memory_budget* providers[]={&memory.candidate0,&memory.candidate1};unsigned slot{};
  for(uint64_t round=0;round<p.common.bank;++round){copied_function ranked{memory.metadata};uint64_t selected{};bool prefix_complete{};
   native_grammar_patch_request selected_request{};
   if(directed){if(!select_directed(source,*current,base,outside,preparation,bank,patterns,arm,round,accepted,accepted_count,memory,budget,result,selected,selected_request,ranked,prefix_complete,out,err))return false;}
   else{if(!select(source,*current,base,outside,preparation,bank,plan,patterns,arm,demand,round,used,memory,budget,result,selected,ranked,prefix_complete,out,err))return false;if(selected!=none)selected_request=plan.raw[selected];}
   if(selected==none){result.stop=result.capped?"selection_prefix_capped":"no_eligible_trial";break;}
   const auto ranked_value=demand?ranked.value:none;
   {json_row row{out.stream,out.okay,"admission_choice"};row.s("arm",arm);row.u("round",round);row.u("proposal",result.adoptions);row.u("raw_recipe",selected);row.u("current_before",result.value);row.u("ranked_exact_value",ranked_value);row.b("strict",demand&&ranked_value<result.value);row.b("exploratory",demand&&ranked_value>=result.value);row.b("ranking_complete_prefix",prefix_complete);row.b("refresh_required",true);row.b("global_ranking_claim",false);}
   ranked=copied_function{memory.metadata}; // ranking retains no authority over the fresh CURRENT trial
   copied_function refreshed{memory.metadata};native_grammar_patch_decision decision{};
   if(!evaluate(source,*current,base,outside,preparation,bank,selected_request,selected,round,arm,stage::refresh,patterns,memory,budget,result,refreshed,true,decision,out,err))return false;
   if(!directed)used[selected]=true;if(decision!=native_grammar_patch_decision::changed){bank.discard_trial();continue;}
   if(demand&&refreshed.value>=result.value&&result.exploratory>=2){result.stop="exploration_cap";break;}
   if(!apply_candidate(source,current,*slots[slot],*providers[slot],repair,repaired,preparation,bank,outside,novelty,selected_request,refreshed,selected,result.adoptions,arm,patterns,p,memory,budget,result,incumbent,out,err))return false;
   if(directed)accepted[accepted_count++]=selected_request;slot^=1u;
  }
  return true;
 }();
 if(!executed){if(err.code==errc::none)fail(err,errc::resource_limit,budget.total.spent,"admission arm incomplete");
  if(err.code!=errc::resource_limit&&err.code!=errc::unsupported)return false;out.problem("admission_arm_cap",err);err={};result.capped=true;result.stop=soft_stop(budget.began,p.common)?"arm_soft_deadline":"arm_resource_cap";}
 // Final publication uses the retained proven incumbent, not a staged chart.
 policy published=p;char prefix[4096]{};if(p.common.output_prefix){const auto length=snprintf(prefix,sizeof(prefix),"%s.%s",p.common.output_prefix,arm);
  if(length<0||size_t(length)>=sizeof(prefix))return fail(err,errc::overflow,0,"admission arm output prefix too long");published.common.output_prefix=prefix;}
 if(!soft_stop(budget.began,p.common)&&budget.total.remaining()){
  ledger publication{budget.total.remaining(),0};error refusal{};const auto& support=incumbent.empty()?initial_support:incumbent;
  result.publication=witness_from_edges(*current,source,support,result.value,memory,publication,published.common,out,refusal,p.call_work);
  if(!budget.total.debit(publication.spent,err))return false;
  if(!result.publication){if(refusal.code!=errc::resource_limit){err=refusal;return false;}out.problem("admission_publication_cap",refusal);result.capped=true;result.stop="publication_cap";}
 }else{result.capped=true;result.stop=soft_stop(budget.began,p.common)?"publication_soft_deadline":"publication_work_cap";}
 if(!save_family(*current,memory,published.common,out,err))return false;
 final_bank_event(bank,arm,out);
 result.deadline=soft_stop(budget.began,p.common);result.ns=clock_ns()-budget.began;result.complete=executed&&!result.capped&&result.publication;
 {json_row row{out.stream,out.okay,"arm_summary"};row.s("arm",arm);row.s("stop",result.stop);row.u("initial_value",initial);row.u("witness_value",p.common.expected_score);row.u("source_initial_value",initial);row.u("bootstrap_span_gain",p.common.expected_score-initial);row.u("new_edit_gain",initial-result.value);row.u("retained_value",result.value);row.u("adoptions",result.adoptions);row.u("strict_adoptions",result.strict);row.u("exploratory_adoptions",result.exploratory);row.u("descriptions",result.descriptions);row.u("complete_trials",result.complete_trials);row.u("unknown_trials",result.unknown_trials);row.u("prepared_build_calls",result.prepared_calls);row.u("cold_build_calls",result.cold_calls);row.u("prepared_clone_outputs",result.prepared_clones);row.u("cold_clone_outputs",result.cold_clones);row.u("selection_work",budget.selection.spent);row.u("selection_ns",budget.selection_ns);row.u("refresh_work",budget.refresh.spent);row.u("arm_work",budget.total.spent);row.u("ns",result.ns);row.b("complete",result.complete);row.b("capped",result.capped);row.b("deadline",result.deadline);row.b("retained_root_exact",true);row.b("staged_chart_matches_retained",result.chart_matches);row.b("publication_verified",result.publication);}
 return true;
}
bool bootstrap_support(const graph& source,dag_fitch_chart& base,roles& memory,buffer<uint64_t>& support,uint64_t& value,const policy& p,report_file& out,error& err) noexcept {
 const auto began=clock_ns();dag_fitch_chart_metrics chart{};if(!base.inspect(chart,err)||!chart.completed||!chart.optimal)return false;value=chart.best_score;
 graph tree;buffer<uint64_t> nodes{memory.metadata},edges{memory.metadata};dag_fitch_chart_witness_metrics receipt{};
 const bool emitted=base.materialize_source_witness(tree,loading(memory.raw),memory.query,receipt,err,&nodes,&edges,{},p.call_work);
 uint64_t checked{};bool valid=emitted&&receipt.completed;if(valid)for(const auto edge:edges){++checked;if(edge>=source.edges.size()){valid=fail(err,errc::invalid_graph,edge,"baseline chart witness edge map is not actual Source");break;}}
 uint64_t capture_work{};if(!checked_add(receipt.work,checked,capture_work))return fail(err,errc::overflow,receipt.work,"baseline capture WORK overflow");
 {json_row row{out.stream,out.okay,"baseline_tree_capture"};row.u("work",capture_work);row.u("map_validation_work",checked);row.u("copy_bytes",receipt.copy_bytes);row.u("ns",clock_ns()-began);row.u("edges",edges.size());row.b("complete",valid);row.b("proposal_source_clone",false);row.u("tree_outputs",tree.finalized?1:0);}
 if(!valid)return err.code!=errc::none?false:fail(err,errc::resource_limit,receipt.work,"baseline support capture incomplete");
 support=static_cast<buffer<uint64_t>&&>(edges);return true;
}
#include "larch3_grammar_reuse_continuation.hpp"
} // namespace
bool execute_current(const graph& source,const graph& witness,const policy& p,roles& memory,extra_roles& extra,uint64_t began,report_file& out,error& err) noexcept {
 return run_current(source,witness,p,memory,extra,began,out,err);
}
namespace {
void screen_binding_event(report_file& out,const char* phase,const port_plan& plan,uint64_t port_index,bool shared,
 const native_grammar_patch_preparation_report& report,uint64_t revision_before,uint64_t revision_after,uint64_t delta,bool complete,bool retired) noexcept {
 json_row row{out.stream,out.okay,"screen_preparation_binding"};row.s("phase",phase);row.s("mode",shared?"shared":"per-port");row.u("port_index",port_index);row.u("parent",plan.port.parent);row.u("clade",plan.port.clade);
 row.u("generation",report.generation);row.u("revision_before",revision_before);row.u("revision_after",revision_after);row.u("work",report.work);row.u("work_delta",delta);row.u("attempts",report.attempts);
 row.u("rebind_attempts",report.rebind_attempts);row.u("rebind_work",report.rebind_work);row.u("rebind_successes",report.rebind_successes);row.u("copy_bytes",report.copy_bytes);
 row.b("complete",complete);row.b("numeric_owners_retired",retired);row.b("source_constructed",false);
}
} // namespace
bool probe_productive_port(const graph& source,const dag_fitch_chart& base,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
 const port_plan& plan,uint64_t port_index,const policy& p,roles& memory,extra_roles& extra,ledger& work,productive_screen_totals& totals,uint64_t shared_began,
 productive_port_result& result,report_file& out,error& err,productive_preparation* shared) noexcept {
 if((shared!=nullptr)!=(p.preparation==preparation_mode::shared))return fail(err,errc::invalid_graph,port_index,"productive preparation mode/owner mismatch");
 const auto began=clock_ns(),work_before=work.spent;arm_budget budget{p,work,shared_began};native_grammar_patch_preparation_report prepared{};native_grammar_profile_bank_report bank_metrics{};
 const uint64_t attempt_limit=(shared?35:34)*p.port_probes+290*p.max_ports,state_limit=1000000*p.max_ports,product_limit=1000000*p.max_ports,choice_limit=4000000*p.max_ports;
 bool okay=false,binding_ready=shared&&shared->ready;const auto attempts_before=shared?shared->report.attempts:0;
 {
  native_grammar_patch_preparation private_preparation;auto& preparation=shared?shared->owner:private_preparation;
  if(shared)prepared=shared->report;
  okay=[&]() noexcept {
   if(totals.attempts>=attempt_limit)return fail(err,errc::resource_limit,totals.attempts,"productive screen attempt budget exhausted");
   if(!budget.live(stage::actual,began,err))return false;
   const bool retired=!memory.outside.current()&&!extra.profiles.current();
   if(!retired)return fail(err,errc::invalid_graph,port_index,"productive numeric owners must retire before port binding");
   const auto revision_before=preparation.revision(),binding_before=prepared.work;bool initialized{};const char* phase="initialize";
   if(shared&&shared->attempted){
    if(!shared->ready)return fail(err,errc::resource_limit,port_index,"shared Base initialization failed; no retry or refill");
    if(prepared.adoptions||prepared.pending||prepared.trial||!preparation.is_for(source))return fail(err,errc::invalid_graph,port_index,"shared port binding needs idle exact Base");
    phase="rebind";initialized=preparation.rebind_port(source,plan.port.parent,plan.port.clade,memory.query,prepared,err,{},smaller(budget.p.call_work,budget.available()));
   }else{
    if(shared){shared->attempted=true;shared->initialize_calls=1;}
    initialized=preparation.initialize(source,plan.port.parent,plan.port.clade,extra.preparation,memory.query,
     {source_nodes,source_edges,budget.available(),shared?attempt_limit:smaller(324,attempt_limit-totals.attempts),p.root_union==root_union_mode::local},prepared,err);
    if(shared)shared->ready=initialized&&prepared.prepared;
   }
   if(initialized)binding_ready=prepared.prepared;
   if(prepared.work<binding_before)return fail(err,errc::invalid_graph,port_index,"preparation binding WORK counter regressed");
   const auto binding_delta=prepared.work-binding_before;
   if(!budget.pay(binding_delta,stage::actual,err))return false;
   preparation_event(out,phase[0]=='r'?"productive_rebind":"productive_initialize",port_index,prepared,binding_delta);
   screen_binding_event(out,phase,plan,port_index,shared!=nullptr,prepared,revision_before,preparation.revision(),binding_delta,initialized,retired);
   if(shared)shared->report=prepared;if(!initialized)return false;
   buffer<native_grammar_patch_request> roots{memory.metadata},pairs{memory.metadata};native_grammar_patch_catalogue_report catalogue{};
   if(!budget.live(stage::actual,began,err))return false;
   bool enumerated=preparation.catalogue_roots(source,memory.metadata,memory.query,catalogue_limits(p,32),roots,catalogue,err,{},smaller(budget.p.call_work,budget.available()));
   if(!budget.pay(catalogue.work,stage::actual,err))return false;catalogue_event(catalogue,enumerated&&catalogue.completed,"productive_screen","roots",0,p,out,err,"prefilter_catalogue");
   if(!enumerated||!catalogue.completed)return err.code!=errc::none?false:fail(err,errc::resource_limit,port_index,"prefilter roots incomplete");
   if(roots.empty()){result.prefix_complete=true;return true;}uint64_t seeds[4]{};const auto count=smaller(4,roots.size());for(uint64_t i=0;i<count;++i)seeds[i]=roots[i].root;
   if(!budget.live(stage::actual,began,err))return false;catalogue={};
   enumerated=catalogue_choices(preparation,source,seeds,size_t(count),memory,p,pairs,catalogue,err,smaller(budget.p.call_work,budget.available()));
   if(!budget.pay(catalogue.work,stage::actual,err))return false;catalogue_event(catalogue,enumerated&&catalogue.completed,"productive_screen","donors",0,p,out,err,"prefilter_catalogue");
   if(!enumerated||!catalogue.completed)return err.code!=errc::none?false:fail(err,errc::resource_limit,port_index,"prefilter donors incomplete");
   for(uint64_t raw=0;raw<pairs.size()&&raw<32;++raw){if(!budget.live(stage::actual,began,err))return false;native_grammar_patch_preflight_report checked{};
    const bool described=preparation.preflight(source,pairs[raw],memory.query,checked,err,{},smaller(budget.p.call_work,budget.available()));if(!budget.pay(checked.work,stage::actual,err))return false;
    {json_row row{out.stream,out.okay,"prefilter_description"};row.u("port_index",port_index);row.u("raw_recipe",raw);request_fields(row,pairs[raw]);row.s("decision",decision_name(checked.decision));row.b("complete",described&&checked.completed);row.b("unknown",!described||!checked.completed);row.u("work",checked.work);row.u("copy_bytes",checked.copy_bytes);row.u("ns",checked.total_ns);row.u("error",uint64_t(err.code));row.u("rejection_code",uint64_t(checked.rejection.code));row.u("rejection_offset",checked.rejection.offset);row.s("rejection_reason",checked.rejection.message);row.b("source_constructed",false);preflight_fields(row,checked);}
    if(!described||!checked.completed)return err.code!=errc::none?false:fail(err,errc::resource_limit,raw,"prefilter description incomplete");
    if(checked.decision==native_grammar_patch_decision::changed){result.structural_changed=true;break;}
   }
   result.prefix_complete=true;if(!result.structural_changed)return true;
   // Promotion is charged before ANY numeric-owner initialization attempt.
   if(totals.promoted>=p.max_ports)return fail(err,errc::resource_limit,totals.promoted,"productive screen promotion cap");++totals.promoted;result.promoted=true;
   native_grammar_outside outside;native_grammar_profile_bank bank;
   struct snapshot {native_grammar_profile_bank& bank;native_grammar_profile_bank_report& metrics;report_file& out;
    ~snapshot(){final_bank_event(bank,"productive_screen",out);error ignored{};bank.inspect(metrics,ignored);}
   } observed{bank,bank_metrics,out};
   if(!budget.live(stage::actual,began,err))return false;native_grammar_outside_report context{};native_grammar_outside_limits outside_limits{};
   outside_limits.max_work=smaller(p.common.outside_work,budget.available());outside_limits.max_rows=4096;outside_limits.max_context_edges=1000000;
   const bool outside_ok=outside.initialize(source,source,base,plan.port,memory.outside,memory.query,outside_limits,context,err);if(!budget.pay(context.work,stage::actual,err))return false;
   {json_row row{out.stream,out.okay,"screen_outside"};row.u("port_index",port_index);row.u("parent",plan.port.parent);row.u("clade",plan.port.clade);row.u("work",context.work);row.u("rows",context.target_rows);row.u("products",context.products);row.u("copy_bytes",context.copy_bytes);row.u("ns",context.total_ns);row.b("complete",context.completed);row.b("initialized",context.initialized);row.u("stop",uint64_t(context.stop));}
   if(!outside_ok||!context.completed||!context.initialized||!context.target_rows)return err.code!=errc::none?false:fail(err,errc::resource_limit,port_index,"productive outside unavailable or incomplete");
   if(totals.states>=state_limit||totals.products>=product_limit||totals.choices>=choice_limit)return fail(err,errc::resource_limit,port_index,"productive aggregate bank capacity exhausted");
   if(!budget.live(stage::actual,began,err))return false;native_grammar_profile_bank_limits limits{};
   limits.max_work=budget.available();limits.max_states=smaller(1000000,state_limit-totals.states);limits.max_products=smaller(1000000,product_limit-totals.products);limits.max_choices=smaller(4000000,choice_limit-totals.choices);
   const bool bank_ok=bank.initialize(source,source,base,plan.port,extra.profiles,memory.query,limits,bank_metrics,err);if(!budget.pay(bank_metrics.work,stage::actual,err))return false;
   if(!bank_ok||!bank_metrics.initialized)return err.code!=errc::none?false:fail(err,errc::resource_limit,port_index,"productive bank unavailable");
   dag_fitch_chart_metrics inside{};if(!base.inspect(inside,err))return false;if(!inside.completed||!inside.optimal)return fail(err,errc::invalid_graph,port_index,"productive query needs exact immutable Base");
   arm_result numeric{};numeric.initial=inside.best_score;numeric.value=inside.best_score;copied_function best{memory.metadata};uint64_t selected{};bool prefix_complete{};
   const bool priced=select_directed(source,source,base,outside,preparation,bank,patterns,"productive_screen",0,nullptr,0,memory,budget,numeric,selected,result.request,best,prefix_complete,out,err);
   if(selected!=none&&best.exact){result.exact=true;result.value=best.value;}
   result.prefix_complete=priced&&prefix_complete&&!numeric.capped;result.unknown=!result.prefix_complete;return priced;
  }();
  // The lambda has destroyed bank/outside and all copied numeric functions.
  // Revoke the remaining preparation trial BEFORE the next port can rebind.
  const auto cause=err;error inspection{};auto inspected_report=prepared;const bool inspected=preparation.inspect(inspected_report,inspection);if(inspected)prepared=inspected_report;
  if(shared)shared->available=inspected;
  if(inspected&&binding_ready){
   const auto revision_before=preparation.revision(),discard_before=prepared.work;
   if(prepared.pending||prepared.adoptions||!preparation.is_for(source))return fail(err,errc::invalid_graph,port_index,"productive preparation left Base or staged a graph");
   preparation.discard();native_grammar_patch_preparation_report discarded{};
   if(!preparation.inspect(discarded,inspection)){err=inspection;return false;}
   if(discarded.work<discard_before)return fail(err,errc::invalid_graph,port_index,"preparation discard WORK counter regressed");
   const auto delta=discarded.work-discard_before;if(!budget.pay(delta,stage::actual,err))return false;prepared=discarded;
   const bool retired=!memory.outside.current()&&!extra.profiles.current();
   if(!retired||prepared.pending||prepared.trial)return fail(err,errc::invalid_graph,port_index,"productive numeric leases survived port retirement");
   preparation_event(out,"productive_discard",port_index,prepared,delta);
   screen_binding_event(out,"discard",plan,port_index,shared!=nullptr,prepared,revision_before,preparation.revision(),delta,true,retired);
  }else if(binding_ready){err=inspection;return false;}
  if(shared)shared->report=prepared;preparation_event(out,"productive_final",port_index,prepared,0);err=cause;
 }
 if(prepared.attempts<attempts_before)return fail(err,errc::invalid_graph,port_index,"shared attempt counter regressed");
 result.work=work.spent-work_before;result.ns=clock_ns()-began;result.attempts=prepared.attempts-attempts_before;result.states=bank_metrics.states;result.products=bank_metrics.products;result.choices=bank_metrics.choices;
 auto next=totals;
 if(!checked_add(next.attempts,result.attempts,next.attempts)||!checked_add(next.states,result.states,next.states)||!checked_add(next.products,result.products,next.products)||!checked_add(next.choices,result.choices,next.choices))return fail(err,errc::overflow,port_index,"productive aggregate counters overflow");
 totals=next;
 if(!okay){if(err.code==errc::none)fail(err,errc::resource_limit,work.spent,"productive port probe incomplete");if(err.code!=errc::resource_limit&&err.code!=errc::unsupported)return false;out.problem("productive_port_unresolved",err);err={};result.unknown=true;result.prefix_complete=false;}
 if(result.unknown)++totals.unknown_ports;
 {json_row row{out.stream,out.okay,"productive_port_probe"};row.u("port_index",port_index);row.u("parent",plan.port.parent);row.u("clade",plan.port.clade);row.u("exact_Q",result.exact?result.value:none);row.u("work",result.work);row.u("ns",result.ns);row.u("attempts",result.attempts);row.u("states",result.states);row.u("products",result.products);row.u("choices",result.choices);row.b("structural_changed",result.structural_changed);row.b("promoted",result.promoted);row.b("exact_value_available",result.exact);row.b("prefix_complete",result.prefix_complete);row.b("unknown",result.unknown);row.b("source_constructed",false);}return true;
}
bool execute_admission(const graph& source,const graph& witness,dag_fitch_chart& base,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,
 const policy& p,roles& memory,extra_roles& extra,uint64_t all_begin,report_file& out,error& err) noexcept {
 buffer<uint64_t> initial_support{memory.metadata};uint64_t initial{};
 if(!bootstrap_support(source,base,memory,initial_support,initial,p,out,err)){
  if(err.code!=errc::resource_limit)return false;out.problem("admission_common_setup_cap",err);err={};json_row row{out.stream,out.okay,"summary"};row.s("admission_mode",admission_name(p.admission));row.b("qualified",false);row.b("complete",false);row.s("stop","common_setup_cap");row.u("all_in_ns",clock_ns()-all_begin);return true;}
 native_grammar_outside screened_outside;screen_result selected{};
 // Baseline TREE support is complete before any outside captures the Base frame.
 const bool screened=screen(source,witness,base,p,memory,extra,screened_outside,selected,out,err,&patterns);screened_outside.reset();
 if(!screened){if(err.code!=errc::resource_limit)return false;out.problem("admission_port_screen_cap",err);err={};selected.capped=true;}
 if(!selected.qualified){json_row row{out.stream,out.okay,"summary"};row.s("admission_mode",admission_name(p.admission));row.u("witness_value",p.common.expected_score);row.u("source_initial_value",initial);row.u("bootstrap_span_gain",p.common.expected_score-initial);row.b("qualified",false);row.b("complete",screened&&!selected.capped&&!selected.deadline);row.s("stop",selected.capped||selected.deadline?"screen_cap":"no_qualifying_port");row.u("all_in_ns",clock_ns()-all_begin);return true;}
 const auto& plan=selected.selected;
 {json_row row{out.stream,out.okay,"admission_policy"};row.s("mode",admission_name(p.admission));row.u("max_admissions",p.common.bank);row.u("max_exploratory",2);row.u("max_rounds",p.common.bank);row.u("raw_count",plan.raw_count);row.u("selection_work",p.selection_work);row.u("selection_soft_ns",p.selection_ns);row.u("refresh_work",p.refresh_work);row.u("call_work",p.call_work);row.u("arm_work",p.pair_work);row.u("arm_soft_ns",p.common.scan_ns);row.u("max_preparation_attempts",p.generation==proposal_generation::directed?directed_attempt_cap:attempt_cap);row.u("copy_max_rows",copy_rows_cap);row.u("function_storage_limit_bytes",memory.metadata.limit());row.u("publication_work_reserve",p.publication_reserve_work);row.u("novelty_work_reserve",response_novelty::max_work);row.b("trials_construct_source",false);row.b("inter_macro_synergy_claim",false);}
 if(p.generation==proposal_generation::directed){json_row row{out.stream,out.okay,"generation_policy"};row.s("generation","directed");row.s("control_arm","fixed_four_demand");row.s("directed_arm","directed_donors");row.u("root_cap",32);row.u("seed_beam",4);row.u("donor_family_cap",256);row.u("donor_pair_cap",256);row.s("donor_operator",donor_operator_name(p.donor_operator));row.s("donor_catalogue",donor_catalogue_name(p.donor_catalogue));row.u("donor_request_cap",p.donor_operator==donor_operator_mode::fragment?255:256);row.u("fragment_pair_cap",p.donor_operator==donor_operator_mode::fragment?32640:0);row.u("fragment_forms_per_triple",p.donor_operator==donor_operator_mode::fragment?3:0);row.u("description_attempt_cap",2320);row.u("catalogue_call_cap",16);row.u("total_preparation_attempt_cap",directed_attempt_cap);row.b("global_seed_claim",false);}
 for(uint64_t raw=0;raw<plan.raw_count;++raw){json_row row{out.stream,out.okay,"frozen_raw_recipe"};row.u("raw_recipe",raw);request_fields(row,plan.raw[raw]);}
 if(p.screen_only){json_row row{out.stream,out.okay,"summary"};row.s("admission_mode",admission_name(p.admission));row.u("witness_value",p.common.expected_score);row.u("source_initial_value",initial);row.u("bootstrap_span_gain",p.common.expected_score-initial);row.b("qualified",true);row.b("complete",p.ports==port_selection::first||(!selected.capped&&!selected.deadline));row.s("stop","screen_only");row.b("screen_incomplete",selected.capped||selected.deadline);row.u("all_in_ns",clock_ns()-all_begin);return true;}
 arm_result structural{},demand{};bool okay=true;const bool directed=p.generation==proposal_generation::directed;const char* control_name=directed?"fixed_four_demand":"structural";const char* demand_name=directed?"directed_donors":"demand";
 if(p.admission==admission_mode::structural||p.admission==admission_mode::paired){
  {json_row row{out.stream,out.okay,"arm_begin"};row.s("arm",control_name);row.u("baseline",initial);row.u("source_nodes",source.nodes.size());row.u("source_edges",source.edges.size());}
  okay=run_arm(source,base,plan,patterns,initial_support,initial,control_name,directed,false,p,memory,extra,structural,out,err);
  {json_row row{out.stream,out.okay,"arm_end"};row.s("arm",control_name);}if(!okay)return false;
 }
 if(p.admission==admission_mode::demand||p.admission==admission_mode::paired){
  {json_row row{out.stream,out.okay,"arm_begin"};row.s("arm",demand_name);row.u("baseline",initial);row.u("source_nodes",source.nodes.size());row.u("source_edges",source.edges.size());}
  okay=run_arm(source,base,plan,patterns,initial_support,initial,demand_name,true,directed,p,memory,extra,demand,out,err);
  {json_row row{out.stream,out.okay,"arm_end"};row.s("arm",demand_name);}if(!okay)return false;
 }
 const auto structural_clones=structural.prepared_clones+structural.cold_clones,demand_clones=demand.prepared_clones+demand.cold_clones;
 if(p.admission==admission_mode::paired){json_row row{out.stream,out.okay,directed?"generation_summary":"admission_summary"};row.u(directed?"fixed_four_demand_clone_outputs":"structural_clone_outputs",structural_clones);row.u(directed?"directed_donors_clone_outputs":"demand_clone_outputs",demand_clones);row.u("saved_clone_outputs",structural_clones>demand_clones?structural_clones-demand_clones:0);row.b(directed?"directed_uses_fewer_clones":"demand_uses_fewer_clones",demand_clones<structural_clones);}
 const bool complete=(p.admission==admission_mode::demand||structural.complete)&&(p.admission==admission_mode::structural||demand.complete)&&
  (p.ports==port_selection::first||(!selected.capped&&!selected.deadline));
 {json_row row{out.stream,out.okay,"summary"};row.s("admission_mode",admission_name(p.admission));row.u("witness_value",p.common.expected_score);row.u("source_initial_value",initial);row.u("bootstrap_span_gain",p.common.expected_score-initial);row.b("qualified",true);row.b("complete",complete);row.s("stop",complete?"admission_complete":"admission_cap");row.b("screen_incomplete",selected.capped||selected.deadline);row.u(directed?"fixed_four_demand_value":"structural_value",p.admission==admission_mode::demand?none:structural.value);row.u(directed?"directed_donors_value":"demand_value",p.admission==admission_mode::structural?none:demand.value);row.u("discovery_work",selected.discovery_work);row.u("screen_work",selected.work);row.u("all_in_ns",clock_ns()-all_begin);row.b("global_search_exhausted",false);}return true;
}
} // namespace grammar_reuse_experiment
