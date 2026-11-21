#include "oracle.hpp"
#include <ogi_phylo/native_enrichment_round.hpp>
#include <ogi_phylo/save_native.hpp>
namespace {
using namespace bounded_round_original;
native_enrichment_round_policy policy(){
  native_enrichment_round_policy p{};p.eager_reference=true;p.seed_basis=false;p.initial_chart.max_work=200000000;p.final_chart.max_work=200000000;
  p.tension.max_work=200000000;p.targets.min_leaves=2;p.targets.max_leaves=5;p.targets.max_targets=1;p.targets.coverage_targets=1;p.targets.max_hot_carriers=8;p.targets.max_work=1000000;
  p.context.engine=native_context_engine::full;p.context.starts=3;p.context.rounds=8;p.context.seed=7;p.context.max_target_leaves=5;p.context.max_nodes=1024;p.context.max_classes=128;
  p.context.max_work=200000000;p.context.max_trials=100000;p.context.max_accepts=512;p.context.max_nni_steps=512;p.context.max_publication_work=200000000;
  p.context.outcomes.max_count=1;p.context.outcomes.max_bytes=mib;p.context.outcomes.max_work=1000000;p.context.outcomes.max_publication_work=200000000;
  p.role_bytes=16*mib;p.merge_bytes=32*mib;p.aggregate_bytes=512*mib;p.assignment.max_active_sites=128;p.assignment.max_node_site_work=1000000;p.map_work=1000000;return p;
}
struct owned_round {
  memory_budget family_memory{32*mib},best_memory{32*mib};graph family,best;native_enrichment_round_report report{};error err{};
  bool run(const graph& source,const graph* prior,native_enrichment_round_policy p,ogi::stop_token stop={}) {
    return run_native_enrichment_round(source,prior,family,options(family_memory),best,options(best_memory),p,report,err,stop);
  }
};
struct stop_at_finish {
  ogi::stop_source* source{};bool fired{};
  static void observe(void* context,const native_context_event& event) noexcept {
    auto& self=*static_cast<stop_at_finish*>(context);
    if(event.kind==native_context_event_kind::finished&&!self.fired){self.fired=true;(void)self.source->request_stop();}
  }
};
void checked_output(const fixture& observations,const owned_round& r){
  error err{};NC_CHECK(r.report.checkpoint_available&&r.report.family_available&&r.family.finalized&&r.best.finalized);
  const auto score=check_whole(observations,r.best,err);NC_CHECK(score.total==r.report.best_total&&score.ua==r.report.best_ua&&r.report.best_verification.score==score.total&&r.report.best_verification.ua_score==score.ua);
  memory_budget query{32*mib};require(validate_semantics(r.family,options(query),err),err);exact_leaf_observations(observations,r.family,err);NC_CHECK(r.family.text_equal(r.family.reference_id,{reinterpret_cast<const uint8_t*>("ref"),3})&&!query.current());
  NC_CHECK(r.report.family_nodes==r.family.nodes.size()&&r.report.family_edges==r.family.edges.size());
  if(!r.report.source_family_fallback)NC_CHECK(member(observations,r.family,r.best));
}
void completed_round(){stage="bounded-round-real-proper-carrier-and-independent-span";const auto observations=supported_tension();const auto truth=exhaustive(observations);NC_CHECK(truth.minimum==6&&truth.count==3);
  error err{};memory_budget source_memory{32*mib};graph source;build_fixture(observations,source_memory,source,err);const auto original=fingerprint(source);owned_round r;auto p=policy();
  require(r.run(source,nullptr,p),r.err);checked_output(observations,r);preserves_span(observations,source,r.family);NC_CHECK(fingerprint(source)==original&&r.report.baseline_verified&&r.report.baseline_total==truth.minimum);
  NC_CHECK(truth.independent_site_minimum==4&&r.report.initial_tension.initial_lower_bound==4&&r.report.initial_tension.final_clamped_total==6&&r.report.initial_tension.tau_sum==2);
  NC_CHECK(r.report.selected==1&&r.report.attempted_targets==1&&r.report.targets[0].attempted&&r.report.targets[0].whole_checkpoint_available&&r.report.targets[0].search.published&&r.report.targets[0].search.whole_verified);
  NC_CHECK(r.report.targets[0].search.initial_score==r.report.baseline_total&&r.report.targets[0].selected.inherited_pressure>0&&r.report.targets[0].selected.subtree_leaves<=5);
  NC_CHECK(r.report.round_complete&&r.report.next_steering_ready&&r.report.union_complete&&!r.report.source_family_fallback&&r.report.final_span_optimum_available&&r.report.final_family_witness_verified&&r.report.chart_gain_available);
  const auto emitted=source_fixture(observations,r.family);const auto enriched=exhaustive(emitted);NC_CHECK(enriched.minimum==r.report.best_total&&enriched.minimum>=5&&enriched.minimum<=truth.minimum);
  NC_CHECK(r.report.final_chart.completed&&r.report.final_chart.optimal&&r.report.final_chart.best_score==enriched.minimum&&r.report.final_family_witness_total==enriched.minimum);
  NC_CHECK(r.report.best_individual_total>=r.report.best_total&&r.report.additional_chart_gain==r.report.best_individual_total-r.report.best_total);
  NC_CHECK(r.report.extra_ingested==0&&r.report.primary_ingested==1&&r.report.targets[0].extra_ingested==0);
  NC_CHECK(r.report.all_contexts_complete==r.report.targets[0].search.completed);
  NC_CHECK(r.report.next_tension.completed&&r.report.next_tension.telescoping_verified&&r.report.next_tension.source_nodes==r.family.nodes.size()&&r.report.next_tension.source_edges==r.family.edges.size()&&r.report.next_tension.final_clamped_total==r.report.best_total);
  NC_CHECK(r.report.next_plan.completed&&r.report.next_selected==r.report.next_plan.selected&&r.report.next_selected<=1);
  const auto best_shape=model_of(observations,r.best);
  uint64_t preorder[max_nodes]{},pending[max_nodes]{r.best.root};size_t count{},used=1;
  while(used){const auto n=pending[--used];NC_CHECK(count<max_nodes);preorder[count++]=n;const auto& node=r.best.nodes[n];for(uint64_t k=node.outgoing_count;k-->0;){NC_CHECK(used<max_nodes);pending[used++]=r.best.edges[r.best.outgoing[node.outgoing_begin+k]].child;}}
  NC_CHECK(count==r.best.nodes.size());
  for(size_t i=0;i<r.report.next_selected;++i){const auto& target=r.report.next_targets[i];NC_CHECK(target.tension_row<count&&target.carrier_row<count&&preorder[target.tension_row]==target.witness_node&&preorder[target.carrier_row]==target.carrier_witness&&target.witness_node<r.best.nodes.size()&&target.carrier_witness<r.best.nodes.size()&&target.subtree_leaves==uint64_t(__builtin_popcountll(best_shape.leaves_under(target.witness_node)))&&target.inherited_pressure>0);}
}
void prior_checkpoint_and_fresh_generation(){stage="outside-family-incumbent-union-and-fresh-steering";const auto observations=supported_tension();const auto prior_fixture=outside_span_better();NC_CHECK(exhaustive(prior_fixture).minimum==5);
  error err{};memory_budget source_memory{32*mib},raw_memory{32*mib},prior_memory{32*mib},query{32*mib};graph source,raw,prior;
  build_fixture(observations,source_memory,source,err);build_fixture(prior_fixture,raw_memory,raw,err);tree_fitch assign;require(assign.initialize(raw,options(query),err),err);fitch_metrics assigned{};require(assign.reassign(prior,options(prior_memory),{},assigned,err),err);require(assign.verify(prior,options(query),{},err),err);NC_CHECK(check_whole(observations,prior,err).total==5&&!member(observations,source,prior));
  const auto source_before=fingerprint(source),prior_before=fingerprint(prior);auto p=policy();p.targets.max_leaves=2;owned_round complete;
  require(complete.run(source,&prior,p),complete.err);checked_output(observations,complete);preserves_span(observations,source,complete.family);NC_CHECK(complete.report.incumbent_verified&&complete.report.incumbent_union_added&&complete.report.union_complete&&!complete.report.source_family_fallback&&complete.report.best_total==5&&complete.report.best_individual_total==5);
  NC_CHECK(complete.report.initial_chart.best_score==6&&complete.report.initial_tension.final_clamped_total==6&&complete.report.final_chart.completed&&complete.report.final_chart.optimal&&complete.report.final_chart.best_score==5);
  NC_CHECK(complete.report.round_complete&&complete.report.next_steering_ready&&complete.report.next_tension.source_nodes==complete.family.nodes.size()&&complete.report.next_tension.final_clamped_total==5&&complete.report.next_tension.checked_witness_total==5);
  const auto shape=source_fixture(observations,complete.family);NC_CHECK(exhaustive(shape).minimum==5);
  // A new call sees the published grammar and supplies the best whole witness;
  // a cheaper seed must not replace it with a worse global checkpoint.
  stage="repeat-call-global-incumbent-survives-postchart-cap";auto continued=p;continued.seed_basis=true;continued.final_chart.max_work=1;owned_round next;
  require(next.run(complete.family,&complete.best,continued),next.err);checked_output(observations,next);NC_CHECK(next.report.checkpoint_available&&next.report.incumbent_verified&&next.report.best_total<=complete.report.best_total);
  NC_CHECK(!next.report.round_complete&&!next.report.next_steering_ready&&!next.report.final_span_optimum_available&&!next.report.chart_gain_available&&next.report.deferred_error.code!=errc::none);
  NC_CHECK(next.report.final_chart.work<=continued.final_chart.max_work&&!next.report.final_chart.completed&&!next.report.next_tension.completed&&!next.report.next_plan.completed);
  // Also interrupt a union whose prior was genuinely outside its input span.
  stage="outside-source-prior-survives-postchart-refusal";p.final_chart.max_work=1;owned_round capped;
  require(capped.run(source,&prior,p),capped.err);checked_output(observations,capped);NC_CHECK(capped.report.best_total==5&&capped.report.incumbent_verified&&capped.report.incumbent_union_added&&!capped.report.round_complete&&!capped.report.next_steering_ready&&!capped.report.final_span_optimum_available&&!capped.report.chart_gain_available&&capped.report.deferred_error.code!=errc::none);
  stage="joined-downstream-cancellation-retains-only-checked-authority";p=policy();ogi::stop_source stop;stop_at_finish joined{&stop};p.context.observer=&stop_at_finish::observe;p.context.observer_context=&joined;owned_round interrupted;
  const bool checkpoint=interrupted.run(source,&prior,p,stop.get_token());NC_CHECK(joined.fired&&!interrupted.report.round_complete&&!interrupted.report.next_steering_ready);
  if(checkpoint){checked_output(observations,interrupted);NC_CHECK(interrupted.report.cancelled&&interrupted.report.best_total==5&&interrupted.report.deferred_error.code!=errc::none&&!interrupted.report.final_span_optimum_available&&!interrupted.report.chart_gain_available);}
  NC_CHECK(fingerprint(source)==source_before&&fingerprint(prior)==prior_before&&!query.current());
}
void owned_zero_target_and_refusals(){stage="zero-target-actual-UA-and-input-retirement";const auto observations=free_root();owned_round r;memory_budget source_memory{32*mib};
  {error err{};graph source;build_fixture(observations,source_memory,source,err);const auto before=fingerprint(source);require(r.run(source,nullptr,policy()),r.err);NC_CHECK(fingerprint(source)==before);}
  NC_CHECK(!source_memory.current());checked_output(observations,r);NC_CHECK(r.report.baseline_total==1&&r.report.baseline_ua==1&&r.report.best_total==1&&r.report.best_ua==1&&r.report.selected==0&&r.report.attempted_targets==0&&r.report.round_complete&&r.report.next_steering_ready);
  stage="optional-retention-refusal-does-not-erase-primary";const auto f=supported_tension();memory_budget input{32*mib};graph source;error err{};build_fixture(f,input,source,err);const auto original=fingerprint(source);auto p=policy();p.context.outcomes.max_count=3;p.context.outcomes.max_bytes=1;owned_round optional;
  require(optional.run(source,nullptr,p),optional.err);checked_output(f,optional);NC_CHECK(optional.report.targets[0].search.outcomes.refused&&optional.report.targets[0].search.published&&optional.report.primary_ingested==1&&optional.report.extra_ingested==0&&optional.report.best_total<=optional.report.baseline_total);
  stage="early-cap-and-cancellation-no-output-authority";p=policy();p.initial_chart.max_work=1;owned_round early;NC_CHECK(!early.run(source,nullptr,p)&&!early.report.checkpoint_available&&!early.report.round_complete&&!early.report.next_steering_ready);p=policy();ogi::stop_source stop;NC_CHECK(stop.request_stop());owned_round cancelled;NC_CHECK(!cancelled.run(source,nullptr,p,stop.get_token())&&!cancelled.report.checkpoint_available&&!cancelled.report.round_complete);
  NC_CHECK(fingerprint(source)==original);
}
void reservation(){stage="explicit-coexistence-reservation-and-overflow";auto p=policy();error err{};uint64_t bytes{};const uint64_t expected=12*p.role_bytes+p.merge_bytes+64*mib;
  require(native_enrichment_round_reservation(p,32*mib,32*mib,bytes,err),err);NC_CHECK(bytes==expected);
  p.context.outcomes.max_count=3;require(native_enrichment_round_reservation(p,32*mib,32*mib,bytes,err),err);NC_CHECK(bytes==expected+p.context.outcomes.max_bytes);
  const auto required=bytes;p.aggregate_bytes=required-1;bytes=741;NC_CHECK(!native_enrichment_round_reservation(p,32*mib,32*mib,bytes,err)&&bytes==741);
  p=policy();p.role_bytes=UINT64_MAX-1;p.aggregate_bytes=UINT64_MAX-1;NC_CHECK(!native_enrichment_round_reservation(p,32*mib,32*mib,bytes,err)&&bytes==741);
  p=policy();NC_CHECK(!native_enrichment_round_reservation(p,0,32*mib,bytes,err)&&bytes==741);p.role_bytes=0;NC_CHECK(!native_enrichment_round_reservation(p,32*mib,32*mib,bytes,err)&&bytes==741);
}
void unary_fallback_is_scoped_and_owned(){
  stage="unsupported-degenerate-unary-union-keeps-checked-owned-fallback";const auto f=nested_tension();const auto truth=exhaustive(f);NC_CHECK(truth.minimum==5&&truth.count==3);owned_round fallback;memory_budget source_memory{32*mib};
  {error err{};graph source;build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);require(fallback.run(source,nullptr,policy()),fallback.err);
    checked_output(f,fallback);preserves_span(f,source,fallback.family);NC_CHECK(fingerprint(source)==before);
    NC_CHECK(fallback.report.source_family_fallback&&!fallback.report.union_complete&&fallback.report.deferred_error.code==errc::unsupported);
    NC_CHECK(fallback.report.baseline_total==5&&fallback.report.best_total>=4&&fallback.report.best_total<=5&&!fallback.report.round_complete&&!fallback.report.next_steering_ready&&!fallback.report.final_span_optimum_available&&!fallback.report.chart_gain_available);
    NC_CHECK(exhaustive(source_fixture(f,fallback.family)).minimum==5);if(fallback.report.best_total==4)NC_CHECK(!member(f,fallback.family,fallback.best));
  }
  NC_CHECK(!source_memory.current());checked_output(f,fallback);NC_CHECK(exhaustive(source_fixture(f,fallback.family)).minimum==5);
}
void write_fixtures(const char* source_path,const char* prior_path){
  stage="independently-authored-frontend-fixture-export";const auto f=supported_tension(),prior_f=outside_span_better();error err{};memory_budget source_memory{32*mib},raw_memory{32*mib},prior_memory{32*mib},query{32*mib},writer{mib};graph source,raw,prior;
  build_fixture(f,source_memory,source,err);build_fixture(prior_f,raw_memory,raw,err);tree_fitch assign;fitch_metrics generated{};require(assign.initialize(raw,options(query),err),err);require(assign.reassign(prior,options(prior_memory),{},generated,err),err);require(assign.verify(prior,options(query),{},err),err);NC_CHECK(check_whole(f,prior,err).total==5);
  require(save_native(source,source_path,writer,err),err);require(save_native(prior,prior_path,writer,err),err);NC_CHECK(!writer.current()&&!query.current());
}
void verify_file(const char* path,uint64_t expected){
  stage="independent-frontend-whole-output-score";FILE* file=fopen(path,"rb");NC_CHECK(file&&fseek(file,0,SEEK_END)==0);const auto bytes=ftell(file);NC_CHECK(bytes>0&&bytes<1048576&&fseek(file,0,SEEK_SET)==0);
  auto* input=static_cast<uint8_t*>(malloc(size_t(bytes)));NC_CHECK(input&&fread(input,1,size_t(bytes),file)==size_t(bytes)&&fclose(file)==0);
  memory_budget memory{32*mib};error err{};graph witness;const bool loaded=load_native({input,size_t(bytes)},options(memory),witness,err);const bool finalized=loaded&&finalize_graph(witness,options(memory),err);free(input);require(finalized,err);const auto score=check_whole(supported_tension(),witness,err);NC_CHECK(score.total==expected&&score.ua==0);
}
}
int main(int argc,char** argv){
  if(argc==4&&!strcmp(argv[1],"--write-fixtures")){write_fixtures(argv[2],argv[3]);return 0;}
  if(argc==4&&!strcmp(argv[1],"--verify-whole")){char* end{};const auto expected=strtoull(argv[3],&end,10);NC_CHECK(end&&!*end);verify_file(argv[2],expected);return 0;}
  NC_CHECK(argc==1);reservation();unary_fallback_is_scoped_and_owned();completed_round();prior_checkpoint_and_fresh_generation();owned_zero_target_and_refusals();puts("bounded enrichment independent round passed");return 0;
}
