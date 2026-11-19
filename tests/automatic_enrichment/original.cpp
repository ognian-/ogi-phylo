#include "oracle.hpp"
#include <ogi_phylo/context_target_plan.hpp>
namespace {
using namespace automatic_original;
struct target_fixture {
  // Isolated planner policy/geometry unit: 100/70 are synthetic trusted-row
  // ranking weights, not a numerical tension certificate for this all-A tree.
  // The planner deliberately does not verify tau arithmetic. Real tension's
  // numerical producer contract is checked independently in patterns.cpp.
  tree_harness h{targeting_tree()};dag_witness_tension_row rows[max_nodes]{};size_t count{};
  uint64_t outer{},nested{},a{},b{},c{},pair{};
  target_fixture(){outer=runtime_clade(h.input,h.initial,3);nested=runtime_clade(h.input,h.initial,4);a=runtime_clade(h.input,h.initial,6);b=runtime_clade(h.input,h.initial,7);c=runtime_clade(h.input,h.initial,5);pair=runtime_clade(h.input,h.initial,8);
    uint64_t pending[max_nodes]{h.witness.root};size_t used=1;while(used){const auto n=pending[--used];auto& r=rows[count];r.preorder=count++;r.witness_node=r.source_node=n;r.parent_witness=h.initial.parent[n];r.subtree_leaves=uint64_t(__builtin_popcountll(h.initial.leaves_under(n)));for(uint64_t p=0;p<h.initial.slots;++p)r.subtree_nodes+=h.initial.active[p]&&h.initial.below(p,n);r.is_ua=n==h.initial.ua;r.is_tree_root=n==h.initial.whole_root();r.is_leaf=h.initial.leaf[n]>=0;r.proper=!r.is_ua&&!r.is_tree_root&&!r.is_leaf;r.complete=true;r.tau=n==outer?100:n==nested?70:0;const auto& v=h.witness.nodes[n];for(uint64_t k=v.outgoing_count;k-->0;)pending[used++]=h.witness.edges[h.witness.outgoing[v.outgoing_begin+k]].child;}NC_CHECK(count==h.witness.nodes.size());
  }
  context_target_limits limits() const{return {.min_leaves=2,.max_leaves=4,.max_hot_carriers=2,.max_targets=4,.coverage_targets=3,.max_witness_nodes=128,.max_work=1000000};}
};
void targets(){
  stage="automatic-maximal-affordable-frontier-zero-tau-overlap";target_fixture f;memory_budget query{32*mib},out{32*mib};buffer<context_target> selected{out};context_target_report report{};auto& err=f.h.err;const auto before=fingerprint(f.h.witness);auto limits=f.limits();
  require(plan_context_targets(f.h.witness,f.rows,f.count,query,limits,selected,report,err),err);NC_CHECK(report.completed&&report.stop==context_target_stop::none&&selected.size()==4&&report.selected==4&&report.coverage_selected==3&&report.exploration_selected==1&&report.zero_tau_selected==4&&report.overlapping_pairs==1&&report.hot_carriers_available==2&&report.hot_carriers_selected==2&&report.candidate_rows==4);
  const uint64_t expected[]{f.a,f.b,f.c,f.pair};
  for(size_t i=0;i<selected.size();++i){const auto& t=selected[i];NC_CHECK(t.witness_node==expected[i]&&t.own_tau==0&&t.carrier_witness==f.outer&&t.inherited_pressure==100&&t.tension_row<f.count&&f.rows[t.tension_row].witness_node==t.witness_node&&f.rows[t.carrier_row].witness_node==f.outer&&t.descendant_distance>0);NC_CHECK(t.origin==(i<3?context_target_origin::coverage:context_target_origin::exploration));uint64_t nodes{};for(uint64_t n=0;n<f.h.initial.slots;++n)nodes+=f.h.initial.active[n]&&f.h.initial.below(n,t.witness_node);const auto leaves=uint64_t(__builtin_popcountll(f.h.initial.leaves_under(t.witness_node)));NC_CHECK(t.subtree_nodes==nodes&&t.subtree_leaves==leaves&&t.estimated_structural_work==nodes*leaves&&!t.estimate_saturated);for(size_t j=0;j<i;++j)NC_CHECK(selected[j].witness_node!=t.witness_node);}
  NC_CHECK(report.work>0&&report.work<=limits.max_work&&!query.current()&&fingerprint(f.h.witness)==before);
  limits.max_targets=2;limits.coverage_targets=1;require(plan_context_targets(f.h.witness,f.rows,f.count,query,limits,selected,report,err),err);NC_CHECK(selected.size()==2&&selected[0].witness_node==f.a&&selected[1].witness_node==f.b&&report.truncated&&report.unselected_candidates==2&&report.unselected_frontier>0);
  limits=f.limits();limits.max_hot_carriers=1;require(plan_context_targets(f.h.witness,f.rows,f.count,query,limits,selected,report,err),err);NC_CHECK(report.completed&&report.hot_carriers_available==2&&report.hot_carriers_selected==1&&report.hot_carriers_omitted==1&&report.truncated&&selected.size()==4);
  for(size_t i=0;i<f.count;++i)f.rows[i].tau=0;require(plan_context_targets(f.h.witness,f.rows,f.count,query,limits,selected,report,err),err);NC_CHECK(report.completed&&selected.empty()&&!report.hot_carriers_available&&!report.candidate_rows);
}
void target_refusals(){
  for(unsigned kind=0;kind<5;++kind){stage="automatic-target-caps-invalid-geometry-cancel";target_fixture f;memory_budget query{32*mib},out{32*mib};buffer<context_target> selected{out};auto& err=f.h.err;require(selected.push({.witness_node=91},err),err);context_target_report report{};auto limits=f.limits();ogi::stop_source cancelled{};if(kind==0)limits.max_work=1;if(kind==1)f.rows[2].complete=false;if(kind==2)++f.rows[2].subtree_leaves;if(kind==3)cancelled.request_stop();bool ok{};
    if(kind==4){memory_budget tiny{1};ok=plan_context_targets(f.h.witness,f.rows,f.count,tiny,limits,selected,report,err);NC_CHECK(!tiny.current());}else ok=plan_context_targets(f.h.witness,f.rows,f.count,query,limits,selected,report,err,kind==3?cancelled.get_token():ogi::stop_token{});
    NC_CHECK(!ok&&!report.completed&&selected.empty()&&!query.current());if(kind==0)NC_CHECK(report.stop==context_target_stop::work_limit&&report.work<=1);if(kind==3)NC_CHECK(report.cancelled&&report.stop==context_target_stop::cancelled);
  }
  stage="automatic-target-preflight-preserves-caller-state";target_fixture f;memory_budget query{32*mib},out{32*mib};buffer<context_target> selected{out};auto& err=f.h.err;require(selected.push({.witness_node=91},err),err);context_target_report report{.work=73,.completed=true};auto limits=f.limits();limits.min_leaves=5;limits.max_leaves=4;NC_CHECK(!plan_context_targets(f.h.witness,f.rows,f.count,query,limits,selected,report,err)&&selected.size()==1&&selected[0].witness_node==91&&report.work==73&&report.completed);
}
struct arrivals {
  uint64_t best{none},accepted{},starts{};uint64_t fingerprint{1469598103934665603ULL};
  static void event(void* ptr,const native_context_event& e) noexcept {auto& v=*static_cast<arrivals*>(ptr);if(e.score<v.best)v.best=e.score;if(e.kind==native_context_event_kind::accepted){NC_CHECK(e.score<e.previous_score);++v.accepted;}if(e.kind==native_context_event_kind::start)++v.starts;v.fingerprint=hash_bytes(v.fingerprint,&e.kind,sizeof e.kind);v.fingerprint=hash_bytes(v.fingerprint,&e.start,sizeof e.start);v.fingerprint=hash_bytes(v.fingerprint,&e.step,sizeof e.step);v.fingerprint=hash_bytes(v.fingerprint,&e.score,sizeof e.score);}
};
struct outcomes {
  tree_harness& h;region_model models[native_context_max_outcomes]{};native_context_outcome receipts[native_context_max_outcomes]{};size_t count{};bool refuse{};
  explicit outcomes(tree_harness& owner):h{owner}{}
  static bool sink(void* ptr,const graph& whole,const native_context_outcome& receipt,error& err) noexcept {
    auto& o=*static_cast<outcomes*>(ptr);NC_CHECK(o.count<native_context_max_outcomes&&receipt.index==o.count+1&&receipt.start<native_context_max_starts&&receipt.verification.score==receipt.score&&receipt.verification.ua_score==receipt.ua_score);
    const auto m=o.h.verify(whole,receipt.score,receipt.ua_score);for(size_t i=0;i<o.count;++i)NC_CHECK(!same_tree(m,m.ua,o.models[i],o.models[i].ua));o.models[o.count]=m;o.receipts[o.count++]=receipt;
    if(o.refuse){err.code=errc::resource_limit;return false;}return true;
  }
  void check(const native_context_report& r,const region_model& primary,uint64_t regret){
    NC_CHECK(r.published&&r.whole_verified&&r.outcomes.sink_calls==count&&r.outcomes.retained>=1&&r.outcomes.retained<=native_context_max_outcomes);
    for(size_t i=0;i<count;++i){NC_CHECK(receipts[i].score>=r.score&&receipts[i].score-r.score<=regret&&!same_tree(primary,primary.ua,models[i],models[i].ua));const auto truth=exact_score(h.input,models[i]);NC_CHECK(truth.total==receipts[i].score&&truth.ua==receipts[i].ua_score);}
    NC_CHECK(!h.owner.current()&&!h.scratch.current());
  }
};
native_context_report run(tree_harness& h,outcomes& capture,arrivals& trace,native_context_limits limits){native_context_report r{};limits.observer=&arrivals::event;limits.observer_context=&trace;limits.outcome_sink=&outcomes::sink;limits.outcome_context=&capture;require(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,r,h.err),h.err);const auto primary=h.verify(h.output,r.score,r.ua_score);capture.check(r,primary,limits.outcomes.max_regret);NC_CHECK(r.score==trace.best&&r.accepted==trace.accepted);return r;}
void neutral_diversity_and_exact_dedup(){
  stage="neutral-four-state-structural-diversity-whole-verification";tree_harness h{four_state_star()};outcomes saved{h};arrivals trace;auto limits=h.limits();limits.outcomes.max_count=4;limits.outcomes.max_regret=0;const auto before=fingerprint(h.witness);const auto r=run(h,saved,trace,limits);NC_CHECK(r.score==3&&r.ua_score==0&&!r.accepted&&saved.count>0&&saved.count<=3&&r.outcomes.published==saved.count&&r.outcomes.retained==saved.count+1&&r.outcomes.enabled&&!r.outcomes.refused&&fingerprint(h.witness)==before);
  for(size_t i=0;i<saved.count;++i){NC_CHECK(saved.receipts[i].score==3);NC_CHECK(!same_tree(h.initial,h.initial.ua,saved.models[i],saved.models[i].ua));}
  stage="same-rooted-two-leaf-topology-not-diverse-across-restarts";tree_harness pair{free_root()};outcomes none_saved{pair};arrivals pair_trace;const auto pair_report=run(pair,none_saved,pair_trace,pair.limits());NC_CHECK(pair_report.score==1&&pair_report.ua_score==1&&none_saved.count==0&&pair_report.outcomes.retained==1);
}
void regret_and_optional_refusal(){
  stage="strict-improvement-final-regret-and-optional-retention-isolation";uint64_t baseline_trials{},baseline_accepted{},baseline_trace{};
  for(unsigned kind=0;kind<8;++kind){tree_harness h{hard_polytomy()};outcomes saved{h};arrivals trace;auto limits=h.limits();limits.outcomes.max_regret=0;if(kind==0)limits.outcomes.max_count=1;if(kind==2)limits.outcomes.max_bytes=0;if(kind==3)limits.outcomes.max_work=0;if(kind==4)limits.outcomes.max_publication_work=1;if(kind==5)saved.refuse=true;if(kind==6)limits.outcomes.max_bytes=1;if(kind==7)limits.outcomes.max_work=1;const auto r=run(h,saved,trace,limits);NC_CHECK(r.initial_score==2&&r.score==1&&r.accepted&&r.outcomes.published<=3);
    if(kind==0){baseline_trials=r.trials;baseline_accepted=r.accepted;baseline_trace=trace.fingerprint;NC_CHECK(!saved.count&&r.outcomes.retained==1);}else NC_CHECK(r.trials==baseline_trials&&r.accepted==baseline_accepted&&trace.fingerprint==baseline_trace);
    for(size_t i=0;i<saved.count;++i)NC_CHECK(saved.receipts[i].score==1);
    if(kind==2||kind==3||kind==6||kind==7)NC_CHECK(r.outcomes.refused&&!saved.count&&r.outcomes.retained==1);if(kind==4)NC_CHECK(!saved.count&&r.outcomes.publication_error.code!=errc::none);if(kind==5&&saved.count)NC_CHECK(saved.count==1&&r.outcomes.sink_error.code==errc::resource_limit);
  }
}
void borrowed_lease_owned_primary(){
  stage="retained-value-topologies-and-owned-primary-after-provider-retirement";const auto f=four_state_star();memory_budget output_memory{32*mib},verify{32*mib};graph primary;region_model models[native_context_max_outcomes]{};size_t count{};error err{};
  {tree_harness h{f};outcomes saved{h};arrivals trace;auto limits=h.limits();limits.outcomes.max_regret=0;limits.observer=&arrivals::event;limits.observer_context=&trace;limits.outcome_sink=&outcomes::sink;limits.outcome_context=&saved;native_context_report r{};require(search_native_context(h.witness,h.target,h.owner,h.scratch,primary,options(output_memory),limits,r,err),err);const auto m=h.verify(primary,r.score,r.ua_score);saved.check(r,m,0);count=saved.count;for(size_t i=0;i<count;++i)models[i]=saved.models[i];NC_CHECK(count>0);}
  require(validate_semantics(primary,options(verify),err),err);exact_leaf_observations(f,primary,err);const auto m=model_of(f,primary);NC_CHECK(exact_score(f,m)==(region_score{3,0})&&endpoint_score(f,primary,err)==(region_score{3,0}));for(size_t i=0;i<count;++i)NC_CHECK(exact_score(f,models[i])==(region_score{3,0}));NC_CHECK(!verify.current());
}
}
int main(){targets();target_refusals();neutral_diversity_and_exact_dedup();regret_and_optional_refusal();borrowed_lease_owned_primary();puts("automatic enrichment independent original controls passed");return 0;}
