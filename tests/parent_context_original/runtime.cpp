#include "fixture.hpp"
#include "../global_chart_feedback/helper.hpp"
#include <unistd.h>

namespace {
using namespace parent_context_original;
namespace old=global_feedback_original;

native_enrichment_round_policy round_policy(){
 auto p=ordinary_round_original::retained_policy(2,true);
 p.targets.min_leaves=p.targets.max_leaves=4;p.targets.max_targets=2;
 auto& s=p.selection;s.candidates.min_leaves=s.candidates.max_leaves=4;
 s.candidates.max_source_nodes=64;s.candidates.max_source_edges=128;s.candidates.max_work=1000000;
 s.extraction.max_source_nodes=64;s.extraction.max_source_edges=128;
 s.extraction.max_part_nodes=64;s.extraction.max_part_edges=128;s.extraction.max_part_leaves=5;
 s.extraction.max_work=1000000;s.max_matching_work=1000000;s.max_work=10000000;
 s.seed=7;s.preferences.max_parent_leaves=5;
 p.context.engine=native_context_engine::full;p.context.starts=4;p.context.rounds=8;p.context.seed=7;
 p.context.max_target_leaves=5;p.context.max_nodes=128;p.context.max_classes=512;
 p.context.max_work=100000000;p.context.max_trials=100000;p.context.max_accepts=64;p.context.max_nni_steps=64;
 p.context.outcomes.max_count=1;
 auto& e=p.retained_enrichment.portfolio.region;e.enrichment=p.context;e.max_source_variants=1;
 e.extraction=s.extraction;e.boundary.max_target_leaves=5;p.retained_enrichment.capture.max_candidates=0;
 p.retained_joint.chart=chart_limits();p.retained_joint.role_bytes=32*mib;
 p.retained_joint.retained_bytes=64*mib;p.retained_joint.aggregate_bytes=1024*mib;
 // Reservation charges inherited phase LIMITS, including their coexistence.
 p.aggregate_bytes=8*1024*mib;return p;
}

void change_matches(const native_enrichment_response_change& actual,const dictionary& before,const dictionary& after){
 uint64_t added{},cheaper{},decrease{};
 for(size_t b=0;b<before.count;++b){size_t matches{};
  for(size_t a=0;a<after.count;++a)if(same_masks(before.rows[b],after.rows[a])){++matches;PR_CHECK(after.rows[a].baseline<=before.rows[b].baseline);}
  PR_CHECK(matches==1);
 }
 for(size_t a=0;a<after.count;++a){size_t b=before.count;
  for(size_t k=0;k<before.count;++k)if(same_masks(after.rows[a],before.rows[k])){PR_CHECK(b==before.count);b=k;}
  if(b==before.count)++added;
  else if(after.rows[a].baseline<before.rows[b].baseline){++cheaper;const auto d=before.rows[b].baseline-after.rows[a].baseline;if(d>decrease)decrease=d;}
 }
 PR_CHECK(actual.available&&actual.before_rows==before.count&&actual.after_rows==after.count&&
          actual.new_profiles==added&&actual.cheaper_profiles==cheaper&&
          actual.maximum_decrease==decrease&&actual.changed==bool(added||cheaper));
}

dictionary literal_port(const fixture& observations,const graph& g,uint64_t parent,uint64_t clade){
 // The older helper copies EVERY actual alternative and descendant. Its
 // independent complete-parse/Sankoff oracle forms the P/P-prime envelope.
 const auto f=old::source_fixture(observations,g);
 PR_CHECK(parent<g.nodes.size()&&parent!=g.root);
 const auto copied_parent=parent<g.root?parent+1:parent;
 uint64_t groups[64]{};size_t count{},copied_group=64;const auto& n=g.nodes[parent];
 for(uint64_t k=0;k<n.outgoing_count;++k){const auto& e=g.edges[g.outgoing[n.outgoing_begin+k]];size_t i{};
  for(;i<count&&groups[i]!=e.clade;++i){}if(i==count){PR_CHECK(count<64);groups[count++]=e.clade;}
  if(e.clade==clade)copied_group=i;
 }
 PR_CHECK(copied_group<count);return literal_slot(f,copied_parent,copied_group);
}

void owned(const fixture& f,const graph& family,const graph& best,uint64_t total,error& err){
 memory_budget query{64*mib};require(validate_semantics(family,options(query),err),err);
 native_chart_test::exact_leaf_observations(f,family,err);
 PR_CHECK(family.text_equal(family.reference_id,{reinterpret_cast<const uint8_t*>("ref"),3}));
 const auto exact=old::verified(f,best,err);PR_CHECK(exact.total==total&&exact.ua==0&&!query.current());
 const auto wanted=old::model_of(f,best);old::span_recognizer member{f,family,wanted};
 PR_CHECK(member.accepts(family.root,wanted.ua));
}

void reload(const graph& input,graph& output,memory_budget& memory,error& err){
 char path[]="/tmp/larch3-parent-context-XXXXXX";const int fd=mkstemp(path);PR_CHECK(fd>=0&&close(fd)==0&&unlink(path)==0);
 memory_budget writer{mib};require(save_native(input,path,writer,err),err);PR_CHECK(!writer.current());
 FILE* file=fopen(path,"rb");PR_CHECK(file&&fseek(file,0,SEEK_END)==0);const auto bytes=ftell(file);
 PR_CHECK(bytes>0&&bytes<16*1048576&&fseek(file,0,SEEK_SET)==0);auto* data=static_cast<uint8_t*>(malloc(size_t(bytes)));
 PR_CHECK(data&&fread(data,1,size_t(bytes),file)==size_t(bytes)&&fclose(file)==0&&unlink(path)==0);
 const bool loaded=load_native({data,size_t(bytes)},options(memory),output,err);
 const bool finalized=loaded&&finalize_graph(output,options(memory),err);free(data);require(finalized,err);
}

void measured_parent_context_round(){
 const auto observations=coupling(15,false,true);
 memory_budget family_memory{128*mib},best_memory{128*mib},control_family_memory{128*mib},control_best_memory{128*mib};
 graph family,best,control_family,control_best;error err{};
 {
  stage="actual-retained-checkpoint-child-change-flat-parent";
  const auto before=coupling(7,false,true);memory_budget before_memory{64*mib},source_memory{64*mib};graph old_source,source;
  build_fixture(before.f,before_memory,old_source,err);build_fixture(observations.f,source_memory,source,err);
  checked_witness w{true};const auto old_hash=fingerprint(old_source),source_hash=fingerprint(source),w_hash=fingerprint(w.value);
  auto cp=checkpoint_policy();cp.response.max_hops=3;
  memory_budget session_memory{4*mib};native_enrichment_checkpoint_session session;require(session.initialize(session_memory,cp,err),err);
  native_enrichment_checkpoint_report initial{},measured{};
  require(session.checkpoint(old_source,1,nullptr,nullptr,cp,initial,err),err);
  const native_enrichment_response_slot trigger{before.xa,before.parent,0};
  native_enrichment_response_request request{};request.source=&old_source;request.roots=&trigger.source_root;request.count=1;request.slots=&trigger;request.slot_count=1;
  require(session.checkpoint(source,2,nullptr,nullptr,cp,measured,err,{},&request),err);
  PR_CHECK(initial.family_value_exact&&initial.chart.best_score==2&&measured.family_value_exact&&measured.chart.best_score==2&&
           measured.current_source_ready&&measured.cost_complete&&!measured.censored&&measured.response.available&&measured.response.complete&&
           measured.response.source_binding==&source&&measured.response.slots==1);
  const auto& changed=measured.response.slot[0];
  PR_CHECK(changed.source_root==observations.xa&&changed.parent==observations.parent&&changed.clade==0&&changed.complete&&
           changed.slot.changed&&!changed.parent_function.changed&&changed.parent_function.available&&!changed.propagated);
  change_matches(changed.slot,literal_slot(before.f,before.parent,0),literal_slot(observations.f,observations.parent,0));
  const auto fixed_parent=literal_dictionary(before.f,before.parent);
  same_dictionary(fixed_parent,literal_dictionary(observations.f,observations.parent));
  change_matches(changed.parent_function,fixed_parent,fixed_parent);

  stage="fresh-same-Source-parent-loan-drives-retained-producer";
  native_enrichment_feedback_policy policy{};policy.mode=native_enrichment_feedback_mode::steer;policy.checkpoint=cp;
  policy.parent_context={true,1,5};policy.work_soft_limit=4000000000ULL;policy.peak_soft_limit=4*1024*mib;
  native_enrichment_feedback_input input{};input.candidate_generation=2;input.source_nodes=old_source.nodes.size();input.source_edges=old_source.edges.size();
  input.candidate_nodes=source.nodes.size();input.candidate_edges=source.edges.size();input.before_best=input.candidate_best=2;input.next_seed=7;input.candidate_source=&source;
  auto focused=round_policy();native_enrichment_feedback_decision decision{};
  require(decide_native_enrichment_feedback(policy,measured,input,focused,decision,err),err);
  PR_CHECK(decision.current&&decision.parent_context_available&&decision.parent_context_planned&&
           decision.preferences.source==&source&&decision.preferences.parent_count==1&&
           focused.selection.preferences.source==&source&&focused.selection.preferences.parent_count==1&&!focused.selection.explore_first);
  const auto& loan=focused.selection.preferences.parents[0];
  PR_CHECK(loan.child==changed.source_root&&loan.parent==changed.parent&&loan.clade==changed.clade&&loan.trigger_slot==0&&
           focused.selection.preferences.max_parent_leaves==5);
  auto ordinary=round_policy();native_enrichment_feedback_decision control_decision{};policy.parent_context.enabled=false;
  require(decide_native_enrichment_feedback(policy,measured,input,ordinary,control_decision,err),err);
  PR_CHECK(!control_decision.parent_context_planned&&!ordinary.selection.preferences.parent_count);
  native_enrichment_round_report control{},result{};
  require(run_native_enrichment_round(source,&w.value,control_family,options(control_family_memory),control_best,options(control_best_memory),ordinary,control,err),err);
  require(run_native_enrichment_round(source,&w.value,family,options(family_memory),best,options(best_memory),focused,result,err),err);
  const auto number=[](uint64_t n){return static_cast<unsigned long long>(n);};
  fprintf(stderr,"parent_runtime round retained=%u complete=%u union=%u family=%u checkpoint=%u incumbent_verified=%u incumbent_union_added=%u contains_baseline=%u best=%llu ua=%llu stage=%u deferred=%u\n",
          unsigned(result.retained_path),unsigned(result.round_complete),unsigned(result.union_complete),unsigned(result.family_available),
          unsigned(result.checkpoint_available),unsigned(result.incumbent_verified),unsigned(result.incumbent_union_added),
          unsigned(result.retained_contains_baseline),number(result.best_total),number(result.best_ua),unsigned(result.stage),unsigned(result.deferred_error.code));
  fprintf(stderr,"parent_runtime selection count=%llu complete=%u parent_focus=%u parent_selected=%llu attempted_targets=%llu\n",
          number(result.selection.count),unsigned(result.selection.completed),unsigned(result.selection.parent_focus_active),
          number(result.selection.parent_selected),number(result.attempted_targets));
  for(size_t k=0;k<result.selection.count&&k<native_context_portfolio_capacity;++k){const auto& local=result.retained_enrichment.local[k];
   const auto& region=result.retained_enrichment.preparation.regions[k];
   fprintf(stderr,"parent_runtime region index=%zu root=%llu kind=%u origin=%u attempted=%u matched=%u local_ready=%u primary_q=%llu prepared=%u starts=%llu trials=%llu completed=%u score=%llu stop=%u search_error=%u region_error=%u sink_error=%u\n",
           k,number(result.selection.selected[k].source_root),unsigned(result.selection.selected[k].structural.kind),unsigned(result.selection.selected[k].origin),
           unsigned(region.attempted),unsigned(region.clade_matched),unsigned(local.local_ready),number(local.primary_q),unsigned(local.search.prepared),
           number(local.search.started),number(local.search.trials),unsigned(local.search.completed),number(local.search.score),unsigned(local.search.stop),
           unsigned(local.search.stop_error.code),unsigned(result.retained_enrichment.preparation.region_errors[k].code),unsigned(local.sink_error.code));
  }
  PR_CHECK(result.retained_path&&result.round_complete&&result.union_complete&&result.family_available&&result.checkpoint_available&&
           result.incumbent_verified&&result.retained_contains_baseline&&result.best_total==1&&result.best_ua==0);
  const auto original_w=old::model_of(observations.f,w.value);
  old::span_recognizer original_w_member{observations.f,family,original_w};
  PR_CHECK(original_w_member.accepts(family.root,original_w.ua));
  PR_CHECK(control.retained_path&&control.round_complete&&control.best_total==2&&control.best_ua==0&&!control.selection.parent_selected);
  const auto& selected=result.selection;
  PR_CHECK(selected.completed&&selected.count==2&&selected.parent_source_bound&&selected.parent_focus_active&&
           selected.parent_selected==1&&selected.exploration_selected==1&&selected.ranking.ordinary_count>=1);
  size_t parent_index=selected.count;const auto p_taxa=old::named_clade(observations.f,source,observations.parent);
  const auto h_taxa=old::named_clade(observations.f,source,observations.other);
  for(size_t k=0;k<selected.count;++k){const auto& choice=selected.selected[k];
   if(choice.structural.kind==native_chart_part_kind::parent_context){PR_CHECK(parent_index==selected.count);parent_index=k;
    PR_CHECK(choice.origin==native_context_selection_origin::parent_context&&choice.source_root==observations.parent&&
             choice.structural.trigger_child==loan.child&&choice.structural.trigger_clade==loan.clade&&choice.structural.trigger_slot==loan.trigger_slot&&
             old::named_clade(observations.f,w.value,choice.original_w_carrier)==p_taxa);
   }else PR_CHECK(choice.origin==native_context_selection_origin::exploration&&old::named_clade(observations.f,source,choice.source_root)==h_taxa);
  }
  PR_CHECK(parent_index<selected.count);
  const auto& local=result.retained_enrichment.local[parent_index];
  const auto& region=result.retained_enrichment.preparation.regions[parent_index];
  PR_CHECK(region.attempted&&region.clade_matched&&local.attempted&&local.local_ready&&local.sink_succeeded&&
           local.search.attempted&&local.search.prepared&&local.search.started>0&&local.search.trials>0&&local.primary_q==1);
  old::source_span_preserved(observations.f,source,family);old::source_span_preserved(observations.f,source,control_family);
  owned(observations.f,family,best,1,err);owned(observations.f,control_family,control_best,2,err);

  stage="post-parent-port-envelope-and-selected-root-bit-join";
  uint64_t roots[8]{};for(size_t k=0;k<selected.count;++k)roots[k]=selected.selected[k].source_root;
  native_enrichment_response_request post_request{};post_request.source=&source;post_request.roots=roots;post_request.count=selected.count;
  native_enrichment_checkpoint_report post{};require(session.checkpoint(family,3,nullptr,nullptr,cp,post,err,{},&post_request),err);
  PR_CHECK(post.family_value_exact&&post.chart.best_score==1&&post.cost_complete&&post.response.available&&post.response.complete&&post.response.source_binding==&family);
  memory_budget chart_memory{128*mib},scratch{64*mib};dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};
  require(chart.initialize(family,family,chart_memory,scratch,chart_limits(),metrics,err),err);require(chart.solve(scratch,metrics,err),err);
  PR_CHECK(metrics.completed&&metrics.optimal&&metrics.best_score==1&&!scratch.current());
  size_t joined{};const auto g_taxa=old::named_clade(observations.f,source,observations.grandparent);
  for(size_t k=0;k<post.response.slots;++k){const auto& slot=post.response.slot[k];if(!(slot.request_root_bits&(uint64_t{1}<<parent_index)))continue;
   PR_CHECK(old::named_clade(observations.f,family,slot.source_root)==p_taxa&&old::named_clade(observations.f,family,slot.parent)==g_taxa&&
            slot.complete&&slot.slot.available&&slot.slot.changed);
   const auto actual=literal_port(observations.f,family,slot.parent,slot.clade);
   same_dictionary(actual,chart_slot(observations.f,family,chart,slot.parent,slot.clade,err));
   change_matches(slot.slot,fixed_parent,actual);uint64_t q=none;
   for(size_t row=0;row<actual.count;++row){const auto value=actual.rows[row].baseline+!(actual.rows[row].masks[0]&2);if(value<q)q=value;}
   PR_CHECK(q==1&&slot.propagated&&slot.parent_function.available&&slot.parent_function.changed);++joined;
   // The original P vertex may stay flat when P-prime changes its root
   // partition. The function above is the ALL-alternative incoming port.
  }
  PR_CHECK(joined&&fingerprint(old_source)==old_hash&&fingerprint(source)==source_hash&&fingerprint(w.value)==w_hash);
  session.reset();PR_CHECK(!session_memory.current());
 }
 stage="owned-parent-family-and-best-after-all-input-retirement";
 owned(observations.f,family,best,1,err);owned(observations.f,control_family,control_best,2,err);
 memory_budget reloaded_family_memory{128*mib},reloaded_best_memory{128*mib};graph reloaded_family,reloaded_best;
 reload(family,reloaded_family,reloaded_family_memory,err);reload(best,reloaded_best,reloaded_best_memory,err);
 owned(observations.f,reloaded_family,reloaded_best,1,err);
 old::source_span_preserved(observations.f,family,reloaded_family);
 old::source_span_preserved(observations.f,reloaded_family,family);
}
}
int main(){measured_parent_context_round();puts("independent measured parent-context retained runtime passed");}
