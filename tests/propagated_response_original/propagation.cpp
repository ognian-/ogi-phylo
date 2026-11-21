#include "chart_expectations.hpp"
#include <ogi_phylo/native_enrichment_response.hpp>
#include <ogi_phylo/native_enrichment_feedback.hpp>
namespace {
using namespace propagated_response_original;
uint64_t root_for(const fixture& f,uint8_t mask,uint64_t baseline){
 uint64_t found=UINT64_MAX;
 for(size_t e=0;e<f.edge_count;++e){const auto a=f.edges[e];if(a.parent!=1||a.clade!=0)continue;
  const auto d=literal_dictionary(f,a.child);if(d.count==1&&d.rows[0].columns==1&&d.rows[0].masks[0]==mask&&d.rows[0].baseline==baseline){PR_CHECK(found==UINT64_MAX);found=a.child;}}
 PR_CHECK(found!=UINT64_MAX);return found;
}
native_enrichment_response_limits response_limits(){native_enrichment_response_limits p{};p.enabled=true;p.max_hops=2;return p;}
native_enrichment_response_report compare(charted& before,charted& after,uint64_t root){
 native_enrichment_response_report r{};memory_budget memory{64*mib},query{64*mib};error err{};
 const native_enrichment_response_slot slot{root,1,0};const uint64_t nodes[]{1,0};const native_enrichment_response_path path{0,nodes,2};
 native_enrichment_response_request request{};request.source=&before.source;request.roots=&slot.source_root;request.count=1;request.slots=&slot;request.slot_count=1;request.paths=&path;request.path_count=1;
 {native_enrichment_response_comparison c;
  require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,response_limits(),{},7,r,err),err);
  PR_CHECK(r.baseline_available&&r.source_bound&&r.pattern_bound&&!query.current());
  require(c.finish(after.source,after.chart,query,r,err),err);
  PR_CHECK(r.available&&r.complete&&!r.capped&&r.source_binding==&after.source&&r.owner_revision==7&&!query.current());
 }PR_CHECK(!memory.current()&&!query.current());return r;
}
void literal_deltas(){
 const char siblings[]{'A','C'};
 for(char sibling:siblings){
  stage=sibling=='A'?"slot-cheaper-parent-attenuated":"slot-cheaper-parent-propagated";
  const auto old=literal_family(primary_a|expensive_ac,sibling),now=literal_family(primary_a|expensive_ac|cheap_ac,sibling);
  charted before{old},after{now};before.exact();after.exact();const auto r=compare(before,after,root_for(old,3,2));PR_CHECK(r.slots==1);
  const auto& s=r.slot[0];PR_CHECK(s.slot.available&&s.slot.before_rows==2&&s.slot.after_rows==2&&s.slot.new_profiles==0&&s.slot.cheaper_profiles==1&&s.slot.maximum_decrease==1&&s.slot.changed);
  PR_CHECK(s.source_root==root_for(now,3,2)&&s.parent==1&&s.clade==0&&s.parent_function.available);
  if(sibling=='A')PR_CHECK(!s.parent_function.changed&&!s.propagated&&s.parent_function.before_rows==1&&s.parent_function.after_rows==1);
  else PR_CHECK(s.parent_function.changed&&s.propagated&&s.parent_function.new_profiles==0&&s.parent_function.cheaper_profiles==1&&s.parent_function.maximum_decrease==1);
  bool parent{},ua{};for(size_t i=0;i<r.observations;++i){const auto& o=r.observation[i];
   if(o.kind==native_enrichment_response_kind::node&&o.source_node==1){parent=true;PR_CHECK(o.depth==0&&o.function.available);}
   if(o.kind==native_enrichment_response_kind::ua){ua=true;PR_CHECK(o.function.available&&!o.function.changed);}}
  PR_CHECK(parent&&ua);
 }
}
void new_equal_dominated(){
 stage="slot-new-key";const auto old=literal_family(cheap_ac),novel=literal_family(cheap_ac|primary_a),dominated=literal_family(cheap_ac|expensive_ac);
 charted before{old},after{novel},worse{dominated};before.exact();after.exact();worse.exact();
 const auto n=compare(before,after,root_for(old,3,1));PR_CHECK(n.slot[0].slot.new_profiles==1&&n.slot[0].slot.cheaper_profiles==0&&n.slot[0].slot.before_rows==1&&n.slot[0].slot.after_rows==2);
 stage="slot-equal-self-control";const auto same=compare(before,before,root_for(old,3,1));PR_CHECK(!same.slot[0].slot.changed&&!same.slot[0].slot.new_profiles&&!same.slot[0].slot.cheaper_profiles);
 stage="slot-cost-only-dominated";const auto d=compare(before,worse,root_for(old,3,1));PR_CHECK(!d.slot[0].slot.changed&&d.slot[0].slot.before_rows==1&&d.slot[0].slot.after_rows==1);
}
void unavailable_bounds(){
 const auto old=weighted_family(primary_a|expensive_ac),now=weighted_family(primary_a|expensive_ac|cheap_ac);
 charted before{old},after{now};before.exact();after.exact();
 const native_enrichment_response_slot slot{root_for(literal_family(primary_a|expensive_ac),3,2),1,0};
 native_enrichment_response_request request{};request.source=&before.source;request.roots=&slot.source_root;request.count=1;request.slots=&slot;request.slot_count=1;
 for(unsigned cap=0;cap<5;++cap){stage="bounded-unavailable-is-not-zero";auto p=response_limits();
  if(cap==0)p.max_work=1;if(cap==1)p.max_cells=1;if(cap==2)p.max_rows=1;if(cap==3)p.max_bytes=1;if(cap==4)p.max_patterns=1;
  memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
  {native_enrichment_response_comparison c;const bool prepared=c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,p,{},1,r,err);
   if(prepared&&r.baseline_available&&!r.capped)c.finish(after.source,after.chart,query,r,err);
   PR_CHECK(!r.available&&r.capped&&r.work<=p.max_work&&!query.current());}
  PR_CHECK(!memory.current()&&!query.current());
 }
 stage="cancelled-comparison-no-frame-authority";
 {memory_budget memory{64*mib},query{64*mib};ogi::stop_source stop;PR_CHECK(stop.request_stop());native_enrichment_response_report r{};error err{};
  {native_enrichment_response_comparison c;c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,response_limits(),{},1,r,err,stop.get_token());PR_CHECK(!r.available&&r.cancelled);}
  PR_CHECK(!memory.current()&&!query.current());}
 stage="finish-quota-never-refills-prepare-work";
 {memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
  {native_enrichment_response_comparison c;require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,response_limits(),{},1,r,err),err);const auto paid=r.work;
   c.finish(after.source,after.chart,query,r,err,{},1);PR_CHECK(!r.available&&r.capped&&r.work>=paid&&r.work<=paid+1);}
  PR_CHECK(!memory.current()&&!query.current());}
}
void stale_and_bad_slots(){
 stage="incomplete-old-chart-is-unavailable";const auto old=literal_family(primary_a|expensive_ac),now=literal_family(primary_a|expensive_ac|cheap_ac);
 auto limits=chart_limits();limits.max_states=1;charted incomplete{old,limits},before{old},after{now};PR_CHECK(!incomplete.metrics.completed);before.exact();after.exact();
 const native_enrichment_response_slot slot{root_for(old,3,2),1,0};native_enrichment_response_request request{};request.source=&before.source;request.roots=&slot.source_root;request.count=1;request.slots=&slot;request.slot_count=1;
 {memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
  {native_enrichment_response_comparison c;c.prepare(incomplete.source,incomplete.chart,after.source,after.source,request,memory,query,response_limits(),{},1,r,err);PR_CHECK(!r.available&&!r.baseline_available);}
  PR_CHECK(!memory.current()&&!query.current());}
 stage="finish-needs-exact-owned-chart-binding";
 {memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};charted other{now};other.exact();
  {native_enrichment_response_comparison c;require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,response_limits(),{},1,r,err),err);
   c.finish(after.source,other.chart,query,r,err);
   PR_CHECK(!r.available&&!r.complete&&(!r.source_binding||r.source_binding==&after.source)&&r.problem.code!=error{}.code);}
  PR_CHECK(!memory.current()&&!query.current());}
 stage="root-belongs-to-actual-physical-slot";
 {const native_enrichment_response_slot wrong{slot.source_root,0,0};request.slots=&wrong;memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
  {native_enrichment_response_comparison c;PR_CHECK(!c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,response_limits(),{},1,r,err)&&!r.available);}
  PR_CHECK(!memory.current()&&!query.current());}
}
void actual_ancestor_paths(){
 stage="two-explicit-physical-ancestor-paths";uint64_t old_parents[2]{},new_parents[2]{};
 const auto old=two_parent_paths(literal_family(primary_a|expensive_ac,'C'),old_parents);
 const auto now=two_parent_paths(literal_family(primary_a|expensive_ac|cheap_ac,'C'),new_parents);
 charted before{old},after{now};before.exact();after.exact();
 const native_enrichment_response_slot slot{root_for(old,3,2),1,0};
 const uint64_t first[]{1,old_parents[0],0},second[]{1,old_parents[1],0};
 const native_enrichment_response_path paths[]{{0,first,3},{0,second,3}};
 native_enrichment_response_request request{};request.source=&before.source;request.roots=&slot.source_root;request.count=1;request.slots=&slot;request.slot_count=1;request.paths=paths;request.path_count=2;
 memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
 {native_enrichment_response_comparison c;require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,response_limits(),{},8,r,err),err);
  require(c.finish(after.source,after.chart,query,r,err),err);PR_CHECK(r.available&&r.complete&&r.slot[0].paths==2&&r.slot[0].propagated);
  bool seen[2]{};for(size_t i=0;i<r.observations;++i){const auto& o=r.observation[i];for(size_t k=0;k<2;++k)if(o.kind==native_enrichment_response_kind::node&&o.source_node==new_parents[k]){
   seen[k]=true;PR_CHECK(o.depth==1&&o.function.available&&o.function.new_profiles==0&&o.function.cheaper_profiles==1&&o.function.maximum_decrease==1);}}
  PR_CHECK(seen[0]&&seen[1]&&!query.current());
 }PR_CHECK(!memory.current()&&!query.current());
}
void source_and_pattern_frames(){
 stage="mapped-runtime-group-and-original-pattern-frame";
 const auto old=weighted_family(primary_a|expensive_ac),plain=weighted_family(primary_a|expensive_ac|cheap_ac);uint64_t map[32]{};
 const auto now=permuted_fixture(plain,map);charted before{old},after{now};before.exact();after.exact();
 const auto selected=root_for(literal_family(primary_a|expensive_ac),3,2);
 const native_enrichment_response_slot slot{selected,1,0};const uint64_t nodes[]{1,0};const native_enrichment_response_path path{0,nodes,2};
 native_enrichment_response_request request{};request.source=&before.source;request.roots=&slot.source_root;request.count=1;request.slots=&slot;request.slot_count=1;request.paths=&path;request.path_count=1;
 {memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
  {native_enrichment_response_comparison c;require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,response_limits(),{},9,r,err),err);
   require(c.finish(after.source,after.chart,query,r,err),err);PR_CHECK(r.available&&r.pattern_bound&&r.source_bound&&r.slot[0].parent==map[1]&&r.slot[0].clade==1);
   PR_CHECK(r.slot[0].slot.cheaper_profiles==1&&r.slot[0].slot.maximum_decrease==4&&!r.slot[0].parent_function.changed);}
  PR_CHECK(!memory.current()&&!query.current());}
 stage="changed-original-reference-withdraws-feedback";
 auto bad=plain;bad.reference="AAAAAG";charted changed{bad};changed.exact();
 {memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
  {native_enrichment_response_comparison c;c.prepare(before.source,before.chart,changed.source,changed.source,request,memory,query,response_limits(),{},10,r,err);PR_CHECK(!r.available&&(!r.pattern_bound||!r.source_bound));}
  PR_CHECK(!memory.current()&&!query.current());}
}
void measured_feedback_loan(){
 stage="measured-propagation-preference-current-source-only";
 const auto old=literal_family(primary_a|expensive_ac,'C'),now=literal_family(primary_a|expensive_ac|cheap_ac,'C');
 charted before{old},after{now},clone{now};before.exact();after.exact();clone.exact();
 native_enrichment_checkpoint_policy cp{};cp.response=response_limits();cp.chart=chart_limits();
 cp.source_snapshot_bytes=64*mib;cp.chart_bytes=128*mib;cp.role_bytes=64*mib;cp.retained_bytes=64*mib;cp.aggregate_bytes=1024*mib;
 cp.max_session_calls=4;cp.session_max_work=4000000000ULL;cp.max_work=2000000000ULL;
 memory_budget control{4*mib};native_enrichment_checkpoint_session session;error err{};require(session.initialize(control,cp,err),err);
 native_enrichment_checkpoint_report initial{},measured{};require(session.checkpoint(before.source,1,nullptr,nullptr,cp,initial,err),err);
 const native_enrichment_response_slot slot{root_for(old,3,2),1,0};native_enrichment_response_request request{};
 request.source=&before.source;request.roots=&slot.source_root;request.count=1;request.slots=&slot;request.slot_count=1;
 require(session.checkpoint(after.source,2,nullptr,nullptr,cp,measured,err,{},&request),err);
 PR_CHECK(measured.response.available&&measured.response.complete&&measured.response.propagated_slots==1&&measured.chart.best_score==2);
 native_enrichment_feedback_policy policy{};policy.checkpoint=cp;
 native_enrichment_feedback_input input{};input.candidate_generation=2;input.source_nodes=before.source.nodes.size();input.source_edges=before.source.edges.size();
 input.candidate_nodes=after.source.nodes.size();input.candidate_edges=after.source.edges.size();input.before_best=2;input.candidate_best=2;input.next_seed=19;input.candidate_source=&after.source;
 const native_enrichment_feedback_mode modes[]{native_enrichment_feedback_mode::off,native_enrichment_feedback_mode::observe,native_enrichment_feedback_mode::steer};
 for(auto mode:modes){
  policy.mode=mode;native_enrichment_round_policy next{};next.selection.max_selected=2;next.targets.max_targets=2;
  native_enrichment_feedback_decision d{};require(decide_native_enrichment_feedback(policy,measured,input,next,d,err),err);
  if(mode==native_enrichment_feedback_mode::steer){PR_CHECK(d.current&&d.response_available&&d.response_preferred&&d.preferences.source==&after.source&&d.preferences.count==1&&d.preferences.exploration_slots==1);PR_CHECK(d.preferences.roots[0]==root_for(now,3,2));}
  else PR_CHECK(!d.response_preferred&&!d.preferences.count&&!next.selection.preferences.count);
 }
 policy.mode=native_enrichment_feedback_mode::steer;input.candidate_source=&clone.source;
 native_enrichment_round_policy next{};native_enrichment_feedback_decision stale{};require(decide_native_enrichment_feedback(policy,measured,input,next,stale,err),err);
 PR_CHECK(!stale.response_available&&!stale.response_preferred&&!stale.preferences.count);
 native_enrichment_checkpoint_session_report inspection{};require(session.inspect(inspection,err),err);PR_CHECK(!inspection.last.response.source_binding);
 session.reset();PR_CHECK(!control.current());
}
void copied_requests_and_declared_prefix(){
 const auto old=literal_family(primary_a|expensive_ac,'C'),now=literal_family(primary_a|expensive_ac|cheap_ac,'C');
 charted before{old},after{now};before.exact();after.exact();
 stage="request-coordinates-owned-after-prepare";
 {memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
  {native_enrichment_response_slot slot{root_for(old,3,2),1,0};uint64_t nodes[]{1,0};native_enrichment_response_path path{0,nodes,2};native_enrichment_response_request request{};
   request.source=&before.source;request.roots=&slot.source_root;request.count=1;request.slots=&slot;request.slot_count=1;request.paths=&path;request.path_count=1;
   native_enrichment_response_comparison c;require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,response_limits(),{},11,r,err),err);
   slot={};nodes[0]=nodes[1]=UINT64_MAX;path={};request={};
   require(c.finish(after.source,after.chart,query,r,err),err);PR_CHECK(r.available&&r.slot[0].slot.cheaper_profiles==1&&r.slot[0].propagated);}
  PR_CHECK(!memory.current()&&!query.current());}
 stage="declared-parent-only-prefix-remains-available";
 {memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};auto limits=response_limits();limits.max_hops=0;
  const native_enrichment_response_slot slot{root_for(old,3,2),1,0};native_enrichment_response_request request{};request.source=&before.source;request.roots=&slot.source_root;request.count=1;request.slots=&slot;request.slot_count=1;
  {native_enrichment_response_comparison c;require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,limits,{},12,r,err),err);require(c.finish(after.source,after.chart,query,r,err),err);
   PR_CHECK(r.available&&r.complete&&!r.capped&&r.slot[0].path_capped&&r.slot[0].propagated&&r.slot[0].parent_function.cheaper_profiles==1&&r.slot[0].ancestor_changes==0);}
  PR_CHECK(!memory.current()&&!query.current());}
}
} // namespace
int main(){literal_deltas();new_equal_dominated();unavailable_bounds();stale_and_bad_slots();actual_ancestor_paths();source_and_pattern_frames();measured_feedback_loan();copied_requests_and_declared_prefix();puts("independent propagated slot-response controls passed");}
