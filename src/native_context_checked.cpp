#include "native_context_checked.hpp"
#include "native_context_witness_internal.hpp"
#include <ogi_phylo/native_witness.hpp>
namespace ogi_phylo::native_context_detail {
const witness_data* checked_context_access::data(const native_context_witness& shared) noexcept {
  return shared.usable()?shared.data_:nullptr;
}
bool checked_context_access::check_witness(const graph& witness,graph& canonical,const load_options& output,
    const load_options& query,fitch_options algorithm,checked_context_report& report,error& problem,ogi::stop_token stop) noexcept {
  report=checked_context_report{};problem={};
  const auto joined=[&]() noexcept {return !stop.stop_requested()||fail(problem,errc::unsupported,0,"checked context witness cancelled");};
  if(!query.memory||query.root_boundary.storage||query.root_boundary.genome.id||query.root_boundary.genome.count||
     output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
    return fail(problem,errc::invalid_graph,0,"checked context witness needs ordinary reference-UA query ownership");
  if(!joined())return false;
  tree_fitch checked;
  if(!checked.initialize(witness,query,problem)||!joined()||
     !checked.reassign(canonical,output,algorithm,report.assignment,problem)||!joined()||
     !checked.verify(canonical,query,algorithm,problem,&report.verification)||!joined()||
     !check_native_observations(witness,canonical,*query.memory,problem))return false;
  uint64_t literal{},ua{};if(!native_tree_records(canonical,literal,ua,problem))return false;
  if(report.assignment.score!=report.verification.score||report.assignment.ua_score!=report.verification.ua_score||
     literal!=report.assignment.score||ua!=report.assignment.ua_score)
    return fail(problem,errc::invalid_graph,literal,"fresh context witness assignment/verification/literal TOTAL/UA disagree");
  if(!joined())return false;report.checked=true;return true;
}
bool checked_context_access::initialize_witness(native_context_witness& shared,const graph& witness,graph& canonical,
    const load_options& output,const load_options& query,fitch_options algorithm,memory_budget& observations_owner,
    native_context_witness_limits limits,checked_context_report& report,error& problem,ogi::stop_token stop) noexcept {
  report=checked_context_report{};
  if(shared.data_)return fail(problem,errc::invalid_graph,0,"checked context witness owner is not unused");
  if(!witness.finalized||witness.root>=witness.nodes.size()||witness.nodes[witness.root].kind!=node_kind::ua||
     witness.nodes[witness.root].genome.id||witness.nodes[witness.root].genome.count)
    return fail(problem,errc::invalid_graph,0,"checked context preparation requires an original reference UA");
  if(!check_witness(witness,canonical,output,query,algorithm,report,problem,stop))return false;
  if(!shared.initialize(witness,observations_owner,*query.memory,limits,report.observations,problem,stop))return false;
  if(stop.stop_requested()){shared.reset();return fail(problem,errc::unsupported,report.observations.work,"checked context observations cancelled");}
  shared.checked_total_=report.assignment.score;shared.checked_ua_=report.assignment.ua_score;shared.checked_baseline_=true;
  return true;
}
bool checked_context_access::initialize_batch(const native_context_witness& shared,const uint64_t* carriers,
    native_context_boundary* const* outputs,size_t count,memory_budget& owner,memory_budget& scratch,
    native_context_boundary_limits limits,native_context_preparation_mode mode,const active_profile_request& profiles,
    native_context_boundary_report* reports,native_context_boundary_batch_report& report,error& problem,ogi::stop_token stop) noexcept {
  return native_context_boundary::initialize_checked_batch(shared,carriers,outputs,count,owner,scratch,limits,mode,profiles,reports,report,problem,stop);
}
} // namespace ogi_phylo::native_context_detail
