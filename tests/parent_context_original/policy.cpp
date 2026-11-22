#include "fixture.hpp"

namespace {
using namespace parent_context_original;
using mode=native_enrichment_feedback_mode;
using decision=native_enrichment_feedback_decision;
using request=native_chart_part_parent_request;

native_enrichment_round_policy round_policy(){
  native_enrichment_round_policy p{};
  p.selection.candidates.min_leaves=p.selection.candidates.max_leaves=4;
  p.selection.candidates.max_parts=64;p.selection.max_selected=3;p.selection.max_attempts=64;
  p.targets.min_leaves=p.targets.max_leaves=4;p.targets.max_targets=3;
  p.context.max_target_leaves=p.selection.extraction.max_part_leaves=64;
  auto& region=p.retained_enrichment.portfolio.region;
  region.extraction.max_part_leaves=region.boundary.max_target_leaves=64;
  region.enrichment.max_target_leaves=64;
  return p;
}
native_enrichment_feedback_policy feedback_policy(){
  native_enrichment_feedback_policy p{};p.mode=mode::steer;
  p.checkpoint.response.enabled=true;p.parent_context.enabled=true;
  p.parent_context.max_requests=1;return p;
}
bool same_request(const request& a,const request& b){
  return a.child==b.child&&a.parent==b.parent&&a.clade==b.clade&&a.trigger_slot==b.trigger_slot;
}
// Capture the actual object bytes before the call: off/observe must not write
// any producer input, including controls outside this test's chosen examples.
struct producer_snapshot {
  unsigned char bytes[sizeof(native_enrichment_round_policy)];
  explicit producer_snapshot(const native_enrichment_round_policy& p){memcpy(bytes,&p,sizeof p);}
  void unchanged(const native_enrichment_round_policy& p)const{PR_CHECK(!memcmp(bytes,&p,sizeof p));}
};
struct sample {
  coupling_input input{coupling(15,false,true)};
  memory_budget source_memory{64*mib},clone_memory{64*mib};graph source,clone;error err{};
  native_enrichment_checkpoint_report measured{};native_enrichment_feedback_input in{};
  sample(){
    build_fixture(input.f,source_memory,source,err);build_fixture(input.f,clone_memory,clone,err);
    auto& r=measured;r.generation=41;r.source_nodes=source.nodes.size();r.source_edges=source.edges.size();
    r.source_columns=1;r.attempted=r.price_complete=r.frontiers_complete=r.cost_complete=true;
    r.current_source_ready=true;r.status=native_enrichment_checkpoint_status::exact;
    r.stage=native_enrichment_checkpoint_stage::complete;r.route=native_enrichment_checkpoint_route::retained_repair;
    r.chart.attempted=r.chart.initialized=r.chart.completed=r.chart.optimal=true;
    r.chart.nodes=r.source_nodes;r.chart.edges=r.source_edges;r.chart.sites=r.chart.patterns=1;
    r.chart.work=r.price.work=r.frontiers.work=1;r.metered_work=3;r.private_peak_bytes=1;
    auto& response=r.response;response.source_binding=&source;response.owner_revision=7;
    response.attempted=response.baseline_available=response.source_bound=response.pattern_bound=true;
    response.complete=response.available=true;response.requested_roots=4;response.slots=4;
    response.paths=4;response.observations=8;response.blocked_parents=3;
    const uint64_t children[]{input.xa,input.xs,input.parent,input.other};
    const uint64_t parents[]{input.parent,input.parent,input.grandparent,input.f.edges[0].child};
    for(size_t k=0;k<4;++k){auto& s=response.slot[k];s.source_root=children[k];s.parent=parents[k];s.clade=k==3?1:0;
      s.request_root_bits=uint64_t{1}<<k;s.complete=true;s.paths=1;s.observations=2;
      s.slot={1,2,1,0,0,true,true,false};s.parent_function={1,1,0,0,0,true,false,false};
      if(k==3){s.parent_function=s.slot;s.propagated=true;}
      response.observation[2*k]={native_enrichment_response_kind::port,k,parents[k],s.clade,0,none,s.slot};
      response.observation[2*k+1]={native_enrichment_response_kind::node,k,parents[k],0,0,none,s.parent_function};}
    // A separate known-positive propagated child remains preferable to flat parents.
    response.preferences=1;response.propagated_slots=1;
    response.preference[0]={input.other,1,0,1,0,0};
    in={41,r.source_nodes,r.source_edges,r.source_nodes,r.source_edges,2,2,0,919,&source};
  }
  decision decide(native_enrichment_feedback_policy policy,native_enrichment_checkpoint_report report,
                  native_enrichment_feedback_input input,native_enrichment_round_policy& next){
    decision d{};require(decide_native_enrichment_feedback(policy,report,input,next,d,err),err);return d;
  }
};
void bounded_deterministic_and_neutral(){
  stage="fresh-flat-parent-suggestions-are-bounded-deduplicated-exact-source-loans";
  sample s;auto policy=feedback_policy();auto next=round_policy();
  const auto a=s.decide(policy,s.measured,s.in,next);
  PR_CHECK(a.current&&a.response_available&&a.response_preferred&&a.parent_context_available&&a.parent_context_planned);
  PR_CHECK(a.parent_suggested==1&&a.parent_suggestions_omitted==1&&a.parent_duplicates==1);
  PR_CHECK(a.preferences.source==&s.source&&a.preferences.parent_count==1&&a.preferences.count==1&&
           a.preferences.roots[0]==s.input.other&&a.preferences.exploration_slots==1);
  const request expected{s.input.xa,s.input.parent,0,0};
  PR_CHECK(same_request(a.parent_suggestions[0],expected)&&same_request(a.preferences.parents[0],expected));
  PR_CHECK(a.preferences.max_parent_leaves==64&&a.preferences.max_parent_leaves>next.targets.max_leaves);
  auto repeated=round_policy();const auto b=s.decide(policy,s.measured,s.in,repeated);
  PR_CHECK(a.parent_suggested==b.parent_suggested&&a.parent_duplicates==b.parent_duplicates&&
           a.parent_suggestions_omitted==b.parent_suggestions_omitted&&a.next_seed==b.next_seed&&
           same_request(a.parent_suggestions[0],b.parent_suggestions[0]));
  // Planning does not require or invent a whole-score improvement.
  auto worse=s.in;worse.candidate_best=3;auto worse_next=round_policy();
  PR_CHECK(s.decide(policy,s.measured,worse,worse_next).parent_context_planned);

  stage="observe-and-off-preserve-producer-inputs-and-grant-no-loan";
  const mode modes[]{mode::off,mode::observe};
  for(auto m:modes){policy.mode=m;auto preserved=round_policy();
    preserved.selection.preferences.source=&s.source;preserved.selection.preferences.count=1;
    preserved.selection.preferences.roots[0]=s.input.other;const producer_snapshot snapshot{preserved};
    const auto d=s.decide(policy,s.measured,s.in,preserved);snapshot.unchanged(preserved);
    PR_CHECK(!d.parent_context_planned&&!d.preferences.parent_count&&!d.preferences.source&&
             !d.response_preferred&&!d.steered&&!d.defer_neutral&&!d.spend_neutral_exploration);
    if(m==mode::observe)PR_CHECK(d.parent_context_available&&d.parent_suggested==1);}
  policy=feedback_policy();policy.parent_context.enabled=false;next=round_policy();
  const auto off=s.decide(policy,s.measured,s.in,next);
  PR_CHECK(!off.parent_context_planned&&!off.preferences.parent_count&&off.response_preferred&&off.preferences.count==1);
}
void unavailable_never_grants_parents(){
  stage="unknown-capped-cancelled-stale-and-mismatched-reports-never-loan-parents";
  sample s;const auto policy=feedback_policy();
  for(size_t k=0;k<17;++k){auto r=s.measured;auto in=s.in;auto next=round_policy();
    if(k==0)r.response.available=false;if(k==1)r.response.capped=true;
    if(k==2)r.response.cancelled=true;if(k==3)r.response.complete=false;
    if(k==4)r.response.source_bound=false;if(k==5)r.response.pattern_bound=false;
    if(k==6)r.response.baseline_available=false;if(k==7)r.response.source_binding=&s.clone;
    if(k==8)++in.candidate_generation;if(k==9)++in.candidate_nodes;if(k==10)++in.candidate_edges;
    if(k==11)in.candidate_source=&s.clone;if(k==12)in.candidate_source=nullptr;
    if(k==13){r.attempted=false;r.chart.initialized=false;r.status=native_enrichment_checkpoint_status::unattempted;}
    for(size_t j=0;j<3;++j){if(k==14)r.response.slot[j].slot.available=false;
      if(k==15)r.response.slot[j].parent_function.available=false;if(k==16)r.response.slot[j].parent_function.changed=true;}
    const auto d=s.decide(policy,r,in,next);
    PR_CHECK(!d.parent_context_planned&&!d.preferences.parent_count);}
}
void hard_caps_and_inactive_focus(){
  stage="parent-ceiling-is-the-hard-minimum-independent-of-child-band";
  sample s;auto policy=feedback_policy();
  for(size_t k=0;k<6;++k){auto next=round_policy();auto& region=next.retained_enrichment.portfolio.region;
    const uint64_t bound=9+k;
    if(k==0)policy.parent_context.max_parent_leaves=bound;if(k==1)next.context.max_target_leaves=bound;
    if(k==2)next.selection.extraction.max_part_leaves=bound;if(k==3)region.extraction.max_part_leaves=bound;
    if(k==4)region.boundary.max_target_leaves=bound;if(k==5)region.enrichment.max_target_leaves=bound;
    const auto d=s.decide(policy,s.measured,s.in,next);
    PR_CHECK(d.parent_context_planned&&d.preferences.max_parent_leaves==bound);policy=feedback_policy();}
  auto next=round_policy();next.retained_enrichment.portfolio.region.enrich=false;
  next.retained_enrichment.portfolio.region.enrichment.max_target_leaves=5;
  const auto inactive=s.decide(policy,s.measured,s.in,next);
  PR_CHECK(inactive.parent_context_planned&&inactive.preferences.source==&s.source&&
           inactive.preferences.parent_count&&inactive.preferences.max_parent_leaves==64);
  next.selection.preferences=inactive.preferences;native_enrichment_round_policy prepared{};
  require(prepare_native_enrichment_round_policy(next,true,prepared,s.err),s.err);
  PR_CHECK(prepared.selection.preferences.parent_count==inactive.preferences.parent_count&&
           prepared.selection.preferences.max_parent_leaves==64);

  stage="ordinary-opportunity-and-inactive-allowances-gate-parent-focus";
  for(size_t k=0;k<9;++k){policy=feedback_policy();next=round_policy();
    if(k==0)next.selection.max_selected=1;if(k==1)next.targets.max_targets=1;
    if(k==2)next.selection.candidates.max_parts=1;if(k==3)next.selection.max_attempts=1;
    if(k==4)next.selection.explore_first=true;if(k==5)next.eager_reference=true;
    if(k==6)policy.max_checkpoints=0;if(k==7)policy.max_total_work=0;
    if(k==8)policy.checkpoint.response.enabled=false;
    const auto d=s.decide(policy,s.measured,s.in,next);
    PR_CHECK(!d.parent_context_planned&&!d.preferences.parent_count);}
  stage="pressure-retains-ordinary-exploration-and-disables-parent-focus";
  policy=feedback_policy();policy.work_soft_limit=1;next=round_policy();
  const auto pressure=s.decide(policy,s.measured,s.in,next);
  PR_CHECK(pressure.pressure&&pressure.steered&&next.selection.max_selected==1&&next.selection.explore_first&&
           !pressure.parent_context_planned&&!pressure.preferences.parent_count);
}
} // namespace
int main(){bounded_deterministic_and_neutral();unavailable_never_grants_parents();hard_caps_and_inactive_focus();
  puts("independent pure parent-context feedback decisions passed");}
