#include "region_oracle.hpp"
#include <ogi_phylo/fitch.hpp>
#include <stdio.h>

// Source-only independent test target test_native_dag_chart_region -> ogi_phylo.
// Root owns compilation, runtime, data and ASan/UBSan. Original observations
// and regraft/whole-score expectations come only from region_oracle.hpp.

namespace {
using namespace native_region_test;
#define REGION_CALL(x) do {if(!(x)){fprintf(stderr,"region error=%u offset=%llu message=%s\n",unsigned(err.code),static_cast<unsigned long long>(err.offset),err.message);NC_CHECK(false);}}while(false)
region_model fixture_model(const fixture& f){region_model m;m.slots=f.node_count;m.ua=0;
  for(size_t n=0;n<f.node_count;++n){m.active[n]=true;if(f.leaf(n))m.leaf[n]=int(n);}
  for(size_t e=0;e<f.edge_count;++e){const auto a=f.edges[e];NC_CHECK(m.parent[a.child]==spr_no_id);m.parent[a.child]=a.parent;}m.select_region(2);return m;}
void literal_controls(){
  stage="region-independent-literal-controls";
  {const auto f=inside_aacc();const auto m=fixture_model(f);NC_CHECK(exact_score(f,m)==(region_score{2,0}));NC_CHECK(enumerate_regrafts(f,m,true).score==1);}
  {const auto f=exterior_gain();const auto m=fixture_model(f);NC_CHECK(exact_score(f,m)==(region_score{2,0}));const auto inside=enumerate_regrafts(f,m,true),global=enumerate_regrafts(f,m,false);
    NC_CHECK(inside.pairs==0&&inside.score==2&&global.score==1);auto forbidden=m;NC_CHECK(regraft(forbidden,9,11,forbidden.slots,false)&&exact_score(f,forbidden).total==1);}
  {const auto f=rebase_boundary();const auto m=fixture_model(f);NC_CHECK(exact_score(f,m)==(region_score{3,1}));size_t profitable{};
    for(uint64_t dst=0;dst<m.slots;++dst){auto candidate=m;region_edit move{};if(!regraft(candidate,3,dst,candidate.slots,true,&move))continue;
      if(exact_score(f,candidate).total<3){++profitable;NC_CHECK(dst==8&&move.suppressed&&move.old_parent==2&&move.bridge_child==4&&candidate.carrier==4&&exact_score(f,candidate)==(region_score{2,0}));region_invariant(m,candidate);}}
    NC_CHECK(profitable==1);}
  {const auto f=neutral_star();const auto m=fixture_model(f);NC_CHECK(exact_score(f,m)==(region_score{0,0}));NC_CHECK(enumerate_regrafts(f,m,true).pairs>0);}
}
struct trace {
  const fixture* observations{};region_model initial{},current{};region_score score{};bool regional{true};
  radius_spr_optimizer_accepted_event events[region_events]{};size_t count{},rebases{},graft_pairs{};
  trace(const fixture& f,const region_model& m,bool inside=true):observations{&f},initial{m},current{m},score{exact_score(f,m)},regional{inside}{}
  static void accepted(void* context,const radius_spr_optimizer_accepted_event& event) noexcept {
    auto& self=*static_cast<trace*>(context);NC_CHECK(self.count<region_events);
    NC_CHECK(event.before_score==self.score.total&&event.before_ua_score==self.score.ua);
    if(event.move.src>=self.initial.slots||event.move.dst>=self.initial.slots)++self.graft_pairs;
    const auto old_carrier=self.current.carrier;region_edit move{};
    NC_CHECK(regraft(self.current,event.move.src,event.move.dst,event.move.new_parent,self.regional,&move));
    NC_CHECK(move.old_parent==event.move.old_parent&&move.old_destination_parent==event.move.old_destination_parent&&move.suppressed==event.move.suppressed&&move.bridge_child==event.move.bridge_child);
    if(self.current.carrier!=old_carrier)++self.rebases;
    const auto score=exact_score(*self.observations,self.current);NC_CHECK(score.total<=self.score.total&&event.score==score.total&&event.ua_score==score.ua);
    NC_CHECK(event.neutral==(score.total==self.score.total));if(!event.pulse)NC_CHECK(score.total<self.score.total);
    if(self.regional)region_invariant(self.initial,self.current);self.score=score;self.events[self.count++]=event;
  }
};
struct harness {
  fixture input;error problem{};
  memory_budget raw_memory{32*mib},source_memory{32*mib},work_memory{32*mib},score_a,score_b,controller_memory{32*mib},output_memory{32*mib},verify_memory{32*mib};
  graph raw,source,output;working_tree working;ogi::stop_source cancellation{};sampling_executor executor;radius_spr_optimizer_lane lanes[2]{};
  explicit harness(const fixture& f,uint64_t score_limit=32*mib):input{f},score_a{score_limit},score_b{score_limit}{auto& err=problem;
    build_fixture(input,raw_memory,raw,err);tree_fitch original;REGION_CALL(original.initialize(raw,options(raw_memory),err));fitch_metrics fm{};
    REGION_CALL(original.reassign(source,options(source_memory),{},fm,err));REGION_CALL(original.verify(source,options(verify_memory),{},err));
    REGION_CALL(working.initialize(source,options(work_memory),err,{.additional_node_slots=128}));lanes[0].memory=&score_a;lanes[1].memory=&score_b;
    REGION_CALL(executor.initialize(2,{.memory=&controller_memory,.workers=2,.aggregate_owned_bytes=uint64_t{1}<<30,.cancellation=cancellation.get_token()},err));
  }
  region_model model() const {auto m=model_of(input,working);m.select_region(2);return m;}
  radius_spr_optimizer_job job(trace& observation){radius_spr_optimizer_job j{};j.working=&working;j.lanes=lanes;j.lane_count=2;j.output=&output;j.output_options=options(output_memory);
    j.operation.radius=16;j.operation.max_passes=8;j.operation.max_commits=16;j.operation.source_batch=4;j.operation.max_source_visits=10000;j.operation.max_pairs=100000;j.operation.max_publication_work=1000000;
    j.algorithm.numeric_source_removal=true;j.algorithm.direct_sparse_build=true;j.algorithm.numeric_source_bytes=4*mib;j.algorithm.numeric_source_records=10000;j.algorithm.numeric_source_work=1000000;
    j.operation.include_ancestors=true;j.operation.new_graft_tail=true;j.operation.wide_regions=true;j.accepted=&trace::accepted;j.accepted_context=&observation;j.region_source=&source;j.region_root=2;return j;}
};
void check_report(const fixture& f,const trace& observation,const radius_spr_optimizer_job& job){
  const auto& r=job.report;NC_CHECK(r.score_known&&r.initial_score==exact_score(f,observation.initial).total&&r.initial_ua_score==exact_score(f,observation.initial).ua);
  NC_CHECK(r.score==observation.score.total&&r.ua_score==observation.score.ua&&r.accepted_moves==observation.count&&r.accepted_moves<=job.operation.max_commits&&r.pairs_considered<=job.operation.max_pairs&&r.sources_visited<=job.operation.max_source_visits);
  NC_CHECK(!r.converged&&r.regional&&r.initial_region_root==observation.initial.carrier&&r.region_root==observation.current.carrier&&r.region_rebases==observation.rebases);
  size_t members{},leaves{};for(uint64_t n=0;n<observation.initial.slots;++n)if(observation.initial.member[n]){++members;leaves+=observation.initial.leaf[n]>=0;}
  NC_CHECK(r.region_nodes==members&&r.region_leaves==leaves);
  if(r.regional_converged||r.stop==radius_spr_optimizer_stop::regional_plateau){NC_CHECK(r.completed&&r.regional_converged&&r.stop==radius_spr_optimizer_stop::regional_plateau);
    NC_CHECK(enumerate_regrafts(f,observation.current,true).score==observation.score.total);}
}
void check_output(harness& h,const trace& observation,const radius_spr_optimizer_job& job){auto& err=h.problem;NC_CHECK(job.report.published&&h.output.finalized&&!h.working.trial_pending());
  REGION_CALL(validate_semantics(h.output,options(h.verify_memory),err));exact_leaf_observations(h.input,h.output,err);const auto output=model_of(h.input,h.output),working=model_of(h.input,h.working);
  NC_CHECK(same_tree(observation.current,observation.current.ua,output,output.ua)&&same_tree(observation.current,observation.current.ua,working,working.ua));
  NC_CHECK(exact_score(h.input,output)==observation.score&&endpoint_score(h.input,h.output,err)==observation.score);check_report(h.input,observation,job);
  NC_CHECK(!h.score_a.current()&&!h.score_b.current()&&!h.verify_memory.current());
}
void positive_inside(){
  for(unsigned variant=0;variant<3;++variant){stage="region-positive-whole-tree-controls";harness h{inside_aacc()};auto& err=h.problem;trace observed{h.input,h.model()};auto job=h.job(observed);const auto before=fingerprint(h.source);
    if(variant==1){job.operation.event_baseline=false;job.algorithm.trial_scoring=fitch_trial_scoring::sparse;job.algorithm.direct_sparse_build=false;}
    if(variant==2){job.operation.source_batch=1;job.operation.changed_neighborhood=false;job.algorithm.numeric_source_removal=true;job.algorithm.numeric_source_bytes=4*mib;job.algorithm.numeric_source_records=10000;job.algorithm.numeric_source_work=1000000;}
    REGION_CALL(h.executor.run_radius_spr_optimizer(job,err));NC_CHECK(job.report.score==1&&job.report.accepted_moves&&job.report.regional_converged&&job.report.stop==radius_spr_optimizer_stop::regional_plateau);
    check_output(h,observed,job);NC_CHECK(fingerprint(h.source)==before);
  }
}
void forbidden_exterior(){
  for(unsigned variant=0;variant<2;++variant){stage="region-exterior-would-improve-but-forbidden";harness h{exterior_gain()};auto& err=h.problem;trace observed{h.input,h.model()};auto job=h.job(observed);const auto before=fingerprint(h.source);
    if(variant){job.operation.event_baseline=false;job.algorithm.trial_scoring=fitch_trial_scoring::sparse;job.operation.changed_neighborhood=false;}
    REGION_CALL(h.executor.run_radius_spr_optimizer(job,err));NC_CHECK(!observed.count&&job.report.score==2&&job.report.regional_converged&&job.report.stop==radius_spr_optimizer_stop::regional_plateau);
    NC_CHECK(enumerate_regrafts(h.input,observed.current,false).score==1);check_output(h,observed,job);NC_CHECK(fingerprint(h.source)==before);
  }
  stage="region-disabled-ignores-source-pointer-global-control";harness h{exterior_gain()};auto& err=h.problem;trace observed{h.input,h.model(),false};auto job=h.job(observed);
  job.region_root=spr_no_id;job.region_source=&h.raw;job.operation.max_commits=1;REGION_CALL(h.executor.run_radius_spr_optimizer(job,err));
  NC_CHECK(!job.report.regional&&job.report.accepted_moves==1&&job.report.score==1&&job.report.published&&!job.report.converged);
  REGION_CALL(validate_semantics(h.output,options(h.verify_memory),err));exact_leaf_observations(h.input,h.output,err);const auto out=model_of(h.input,h.output);
  NC_CHECK(same_tree(observed.current,observed.current.ua,out,out.ua)&&exact_score(h.input,out)==observed.score&&endpoint_score(h.input,h.output,err)==observed.score);
}
void carrier_rebase_and_tail(){
  for(unsigned bounded=0;bounded<2;++bounded){stage="region-carrier-bridge-rebind-and-graft-tail";harness h{rebase_boundary()};auto& err=h.problem;trace observed{h.input,h.model()};auto job=h.job(observed);
    const uint64_t priority[]{3};job.priority_source=&h.source;job.initial_priority_sources=priority;job.initial_priority_count=1;job.operation.source_batch=1;job.operation.max_commits=bounded?1:16;
    REGION_CALL(h.executor.run_radius_spr_optimizer(job,err));NC_CHECK(observed.count==1&&observed.events[0].move.src==3&&observed.events[0].move.dst==8);
    NC_CHECK(observed.rebases==1&&job.report.region_root==4&&job.report.region_rebases==1&&job.report.initial_ua_score==1&&job.report.ua_score==0&&job.report.score==2);
    NC_CHECK(job.report.initial_priority_applied&&job.report.initial_priority_sources==1);
    if(bounded)NC_CHECK(job.report.stop==radius_spr_optimizer_stop::commit_limit&&!job.report.regional_converged);
    else NC_CHECK(job.report.regional_converged&&job.report.graft_tail_sources&&job.report.graft_tail_sources_visited&&job.report.graft_tail_completed);
    check_output(h,observed,job);
  }
}
struct neutral_receipt {radius_spr_optimizer_accepted_event events[region_events]{};size_t count{};region_model final{};uint64_t rng{},draws{},pairs{},graft_pairs{};};
neutral_receipt neutral_run(bool reuse){stage="region-neutral-domain-and-seed-replay";harness h{neutral_star()};auto& err=h.problem;trace observed{h.input,h.model()};auto job=h.job(observed);
  job.operation.neutral_pulses=3;job.operation.neutral_steps=4;job.operation.neutral_pairs=10000;job.operation.neutral_seed=0x12345678;job.operation.neutral_cohort_reuse=reuse;
  const auto before=fingerprint(h.source);REGION_CALL(h.executor.run_radius_spr_optimizer(job,err));NC_CHECK(job.report.neutral_commits&&job.report.score==0&&job.report.ua_score==0&&job.report.neutral_rng_draws);
  NC_CHECK(job.report.neutral_pairs_considered<=job.operation.neutral_pairs&&job.report.pairs_considered<=job.operation.max_pairs);check_output(h,observed,job);NC_CHECK(fingerprint(h.source)==before);
  neutral_receipt receipt{};receipt.count=observed.count;receipt.final=observed.current;receipt.rng=job.report.neutral_rng_state;receipt.draws=job.report.neutral_rng_draws;receipt.pairs=job.report.neutral_pairs_considered;receipt.graft_pairs=observed.graft_pairs;
  for(size_t n=0;n<observed.count;++n)receipt.events[n]=observed.events[n];return receipt;
}
void neutral_replay(){for(unsigned reuse=0;reuse<2;++reuse){const auto a=neutral_run(reuse),b=neutral_run(reuse);
  NC_CHECK(a.count==b.count&&a.rng==b.rng&&a.draws==b.draws&&a.pairs==b.pairs&&a.graft_pairs==b.graft_pairs&&same_tree(a.final,a.final.ua,b.final,b.final.ua));
  for(size_t n=0;n<a.count;++n){const auto& x=a.events[n];const auto& y=b.events[n];
    NC_CHECK(x.ordinal==y.ordinal&&x.before_score==y.before_score&&x.before_ua_score==y.before_ua_score&&x.score==y.score&&x.ua_score==y.ua_score&&x.neutral==y.neutral&&x.pulse==y.pulse);
    NC_CHECK(x.move.src==y.move.src&&x.move.dst==y.move.dst&&x.move.old_parent==y.move.old_parent&&x.move.old_destination_parent==y.move.old_destination_parent&&x.move.new_parent==y.move.new_parent&&x.move.bridge_child==y.move.bridge_child&&x.move.suppressed==y.move.suppressed);}
}}
uint64_t work_fingerprint(const working_tree& work){uint64_t h=1469598103934665603ULL;
  for(uint64_t n=0;n<work.node_slots();++n){const auto& value=work.node_at(n);h=hash_bytes(h,&value,sizeof value);}
  for(uint64_t e=0;e<work.edge_slots();++e){const auto& value=work.edge_at(e);h=hash_bytes(h,&value,sizeof value);}return h;
}
void invalid_admission(){
  for(unsigned kind=0;kind<10;++kind){stage="region-invalid-stale-basis-normalization-priority";harness h{inside_aacc()};auto& err=h.problem;trace observed{h.input,h.model()};auto job=h.job(observed);spr_trial_token pending{};bool has_pending=false;
    if(kind==0)job.region_source=nullptr;if(kind==1)job.region_source=&h.raw;if(kind==2)job.region_root=h.source.root;
    if(kind==3)job.region_root=h.working.tree_root();if(kind==4)job.region_root=5;if(kind==5)job.region_root=h.source.nodes.size()+1;
    if(kind==6)job.operation.normalize_zero_edges=true;
    if(kind==7){spr_result moved{};REGION_CALL(h.working.apply(6,8,moved,err));}
    if(kind==8){spr_result moved{};REGION_CALL(h.working.begin_trial(6,8,moved,pending,err));has_pending=true;}
    const uint64_t outside_priority[]{9};if(kind==9){job.priority_source=&h.source;job.initial_priority_sources=outside_priority;job.initial_priority_count=1;}
    const auto work_before=work_fingerprint(h.working),source_before=fingerprint(h.source);const auto nodes=h.working.node_slots(),edges=h.working.edge_slots();
    NC_CHECK(!h.executor.run_radius_spr_optimizer(job,err)&&err.code==errc::invalid_graph&&!observed.count&&!job.report.published);
    NC_CHECK(work_fingerprint(h.working)==work_before&&h.working.node_slots()==nodes&&h.working.edge_slots()==edges&&fingerprint(h.source)==source_before&&!h.score_a.current()&&!h.score_b.current()&&!h.output_memory.current());
    if(has_pending)REGION_CALL(h.working.rollback_trial(pending,err));
  }
}
void caps_cancel_cleanup(){
  for(unsigned kind=0;kind<6;++kind){stage="region-shared-caps-cancel-and-failure-cleanup";const auto f=kind==3?neutral_star():inside_aacc();harness h{f,kind==5?1:32*mib};auto& err=h.problem;trace observed{h.input,h.model()};auto job=h.job(observed);
    radius_spr_optimizer_stop wanted=radius_spr_optimizer_stop::none;
    if(kind==0){job.operation.max_source_visits=1;wanted=radius_spr_optimizer_stop::source_limit;}
    if(kind==1){job.operation.max_pairs=1;wanted=radius_spr_optimizer_stop::pair_limit;}
    if(kind==2){job.operation.max_passes=1;wanted=radius_spr_optimizer_stop::pass_limit;}
    if(kind==3){job.operation.neutral_pulses=2;job.operation.neutral_steps=2;job.operation.neutral_pairs=1;job.operation.neutral_cohort_reuse=true;wanted=radius_spr_optimizer_stop::neutral_pair_limit;}
    if(kind==4)job.operation.max_publication_work=1;
    const auto before=fingerprint(h.source);const bool ok=h.executor.run_radius_spr_optimizer(job,err);NC_CHECK(!job.report.converged&&fingerprint(h.source)==before&&!h.working.trial_pending());
    NC_CHECK(job.report.accepted_moves==observed.count&&job.report.accepted_moves<=job.operation.max_commits&&job.report.pairs_considered<=job.operation.max_pairs&&job.report.sources_visited<=job.operation.max_source_visits);
    NC_CHECK(job.report.normalization_work<=job.operation.max_publication_work&&job.report.materialization_work<=job.operation.max_publication_work-job.report.normalization_work);
    if(kind<4)NC_CHECK(job.report.stop==wanted&&!job.report.regional_converged);
    if(kind==3)NC_CHECK(job.report.neutral_pairs_considered<=1);
    if(kind==4)NC_CHECK(!ok&&!job.report.published&&err.code==errc::resource_limit);
    if(job.report.score_known)NC_CHECK(job.report.score==observed.score.total&&job.report.ua_score==observed.score.ua);
    const auto current=model_of(h.input,h.working);NC_CHECK(same_tree(observed.current,observed.current.ua,current,current.ua));region_invariant(observed.initial,observed.current);
    if(job.report.published){NC_CHECK(ok);check_output(h,observed,job);}else NC_CHECK(!ok);
    if(kind==5)NC_CHECK(!observed.count&&err.code==errc::resource_limit&&!job.report.published);
    NC_CHECK(!h.score_a.current()&&!h.score_b.current());
  }
  for(unsigned repeat=0;repeat<3;++repeat){harness h{inside_aacc()};auto& err=h.problem;trace observed{h.input,h.model()};auto job=h.job(observed);
    const auto before=work_fingerprint(h.working),source_before=fingerprint(h.source);NC_CHECK(h.cancellation.request_stop());
    NC_CHECK(!h.executor.run_radius_spr_optimizer(job,err)&&job.report.cancelled&&job.status==sampling_job_status::cancelled&&!observed.count&&!job.report.converged&&!job.report.published);
    NC_CHECK(work_fingerprint(h.working)==before&&fingerprint(h.source)==source_before&&!h.score_a.current()&&!h.score_b.current()&&!h.output_memory.current());
  }
}
void owned_after_retirement(){stage="region-owned-output-provider-retirement";const auto f=rebase_boundary();memory_budget output_memory{32*mib},verify_memory{32*mib};graph output;region_model expected{};error err{};
  {harness h{f};trace observed{h.input,h.model()};auto job=h.job(observed);const uint64_t priority[]{3};job.priority_source=&h.source;job.initial_priority_sources=priority;job.initial_priority_count=1;job.operation.source_batch=1;job.operation.max_commits=1;
    job.output=&output;job.output_options=options(output_memory);REGION_CALL(h.executor.run_radius_spr_optimizer(job,err));NC_CHECK(job.report.published&&job.report.score==2&&job.report.ua_score==0);check_report(f,observed,job);expected=observed.current;
  }
  REGION_CALL(validate_semantics(output,options(verify_memory),err));exact_leaf_observations(f,output,err);const auto actual=model_of(f,output);
  NC_CHECK(same_tree(expected,expected.ua,actual,actual.ua)&&exact_score(f,actual)==(region_score{2,0})&&endpoint_score(f,output,err)==(region_score{2,0}));NC_CHECK(!verify_memory.current());
}
} // namespace
int main(){literal_controls();positive_inside();forbidden_exterior();carrier_rebase_and_tail();neutral_replay();invalid_admission();caps_cancel_cleanup();owned_after_retirement();puts("native inside-clade SPR independent fixtures passed");return 0;}
