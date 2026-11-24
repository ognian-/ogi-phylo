#include "oracle.hpp"
#include <ogi_phylo/native_context_search.hpp>

namespace {
using namespace context_original;
#define C_CALL(x) do {if(!(x)){fprintf(stderr,"context error=%u at=%llu: %s\n",unsigned(err.code),static_cast<unsigned long long>(err.offset),err.message);NC_CHECK(false);}}while(false)
struct observation {
  const fixture& input;region_model initial,current,best;bool full{},open{};
  uint64_t score{},best_score{},start_count{},accepted{},root_accepts{},above_descents{};
  uint64_t initial_scores[8]{},final_scores[8]{},steps[8]{};
  uint64_t local_to_whole[region_slots]{};
  observation(const fixture& f,const region_model& m,bool complete):input{f},initial{m},current{m},best{m},full{complete},score{exact_score(f,m).total},best_score{score}{}
  region_model whole(const native_context_event& e,uint64_t* mapping) const {
    NC_CHECK(e.nodes&&e.node_count&&initial.slots+e.node_count<region_slots&&e.root<e.node_count&&e.nodes[e.root].active);
    auto m=initial;for(uint64_t n=0;n<initial.slots;++n)if(initial.member[n]){m.active[n]=false;m.member[n]=false;}m.slots=initial.slots+e.node_count;
    bool named[region_slots]{};uint64_t leaves{};
    for(size_t n=0;n<e.node_count;++n)if(e.nodes[n].active){const auto& value=e.nodes[n];const auto id=value.witness_leaf==none?initial.slots+n:value.witness_leaf;NC_CHECK(id<region_slots);mapping[n]=id;m.active[id]=m.member[id]=true;m.leaf[id]=-1;
      if(value.witness_leaf!=none){NC_CHECK(id<initial.slots&&initial.member[id]&&initial.leaf[id]>=0&&!named[id]&&value.children==0);named[id]=true;m.leaf[id]=initial.leaf[id];++leaves;}
      else NC_CHECK(value.children>0);
    }
    for(size_t n=0;n<e.node_count;++n)if(e.nodes[n].active){const auto id=mapping[n];if(n==e.root){NC_CHECK(e.nodes[n].parent==none);m.parent[id]=initial.attachment;}
      else {NC_CHECK(e.nodes[n].parent<e.node_count&&e.nodes[e.nodes[n].parent].active);m.parent[id]=mapping[e.nodes[n].parent];}
      uint64_t count{},previous=none;for(auto child=e.nodes[n].first;child!=none;child=e.nodes[child].next){NC_CHECK(child<e.node_count&&e.nodes[child].active&&e.nodes[child].parent==n&&e.nodes[child].previous==previous&&++count<=e.node_count);previous=child;}NC_CHECK(count==e.nodes[n].children&&previous==e.nodes[n].last);
    }
    m.carrier=mapping[e.root];NC_CHECK(leaves==uint64_t(__builtin_popcountll(initial.original_region_leaves)));region_invariant(initial,m);return m;
  }
  static void event(void* raw,const native_context_event& e) noexcept {
    auto& s=*static_cast<observation*>(raw);NC_CHECK(e.start<8);uint64_t mapping[region_slots]{};const auto after=s.whole(e,mapping);const auto exact=exact_score(s.input,after);NC_CHECK(e.score==exact.total);
    if(e.kind==native_context_event_kind::start){NC_CHECK(!s.open&&e.step==0);s.open=true;++s.start_count;s.initial_scores[e.start]=e.score;s.steps[e.start]=0;if(e.start==0)NC_CHECK(same_tree(s.initial,s.initial.ua,after,after.ua));}
    else if(e.kind==native_context_event_kind::accepted){NC_CHECK(s.open&&e.previous_score==s.score&&e.score<s.score&&e.step==s.steps[e.start]+1);++s.steps[e.start];++s.accepted;if(s.initial_scores[e.start]>s.best_score)++s.above_descents;
      if(s.full)NC_CHECK(neighbors(s.input,s.current,true).score==e.score);NC_CHECK(e.cut<e.node_count&&e.target<e.node_count);auto replay=s.current;NC_CHECK(regraft_root(replay,s.local_to_whole[e.cut],s.local_to_whole[e.target],s.full));NC_CHECK(same_tree(replay,replay.ua,after,after.ua));if(e.root_changed)++s.root_accepts;
    }else {NC_CHECK(e.kind==native_context_event_kind::finished&&s.open&&e.score==s.score);s.open=false;s.final_scores[e.start]=e.score;}
    s.current=after;s.score=e.score;for(size_t n=0;n<e.node_count;++n)if(e.nodes[n].active)s.local_to_whole[n]=mapping[n];if(e.score<s.best_score){s.best_score=e.score;s.best=after;}
  }
};
struct harness {
  fixture input;error problem{};memory_budget raw_memory{32*mib},witness_memory{32*mib},owner{64*mib},scratch{64*mib},output_memory{32*mib},verification{32*mib};graph raw,witness,output;uint64_t target{};region_model initial;
  explicit harness(const fixture& f,uint64_t source_target=3):input{f}{auto& err=problem;build_fixture(f,raw_memory,raw,err);tree_fitch canonical;C_CALL(canonical.initialize(raw,options(scratch),err));fitch_metrics assigned{};C_CALL(canonical.reassign(witness,options(witness_memory),{},assigned,err));C_CALL(canonical.verify(witness,options(verification),{},err));initial=model_of(input,witness);
    auto original=fixture_model(f,whole_edges(f));NC_CHECK(same_tree(original,original.ua,initial,initial.ua));const auto leaves=original.leaves_under(source_target);uint64_t original_depth{};for(auto n=source_target;n!=original.ua;n=original.parent[n]){NC_CHECK(n<original.slots);++original_depth;}target=none;
    for(uint64_t n=0;n<initial.slots;++n)if(initial.active[n]&&initial.leaf[n]<0&&n!=initial.ua&&n!=initial.whole_root()&&initial.leaves_under(n)==leaves){uint64_t depth{};for(auto p=n;p!=initial.ua;p=initial.parent[p]){NC_CHECK(p<initial.slots);++depth;}if(depth==original_depth){NC_CHECK(target==none);target=n;}}NC_CHECK(target!=none);initial.select_region(target);NC_CHECK(exact_score(input,initial).total==assigned.score);
  }
  native_context_limits limits(observation& trace,native_context_engine engine=native_context_engine::full){return {.engine=engine,.starts=1,.rounds=8,.seed=1,.sampled_targets=40,.max_target_leaves=64,.max_nodes=1024,.max_classes=128,.max_work=200000000,.max_trials=100000,.max_accepts=64,.max_nni_steps=64,.max_publication_work=200000000,.observer=&observation::event,.observer_context=&trace};}
};
void check_output(harness& h,const native_context_report& r,const observation& seen,bool uncapped=true){auto& err=h.problem;NC_CHECK(r.published&&r.whole_verified&&h.output.finalized);C_CALL(validate_semantics(h.output,options(h.verification),err));exact_leaf_observations(h.input,h.output,err);
  auto m=model_of(h.input,h.output);const auto truth=exact_score(h.input,m),records=endpoint_score(h.input,h.output,err);NC_CHECK(truth==records&&r.score==truth.total&&r.ua_score==truth.ua&&r.verification.score==truth.total&&r.verification.ua_score==truth.ua&&r.score<=exact_score(h.input,h.initial).total);
  bool found=false;for(uint64_t n=0;n<m.slots;++n)if(m.active[n]&&m.leaves_under(n)==h.initial.original_region_leaves){auto candidate=m;candidate.carrier=n;candidate.attachment=candidate.parent[n];if(same_tree(h.initial,h.initial.ua,candidate,candidate.ua,h.initial.carrier,n)){found=true;break;}}NC_CHECK(found);
  if(uncapped){NC_CHECK(r.score==seen.best_score&&r.started==seen.start_count&&r.accepted==seen.accepted&&!seen.open);for(size_t s=0;s<8;++s)if(r.starts[s].started&&!r.starts[s].duplicate){NC_CHECK(r.starts[s].initial_score==seen.initial_scores[s]&&r.starts[s].final_score==seen.final_scores[s]&&r.starts[s].accepted==seen.steps[s]);}}
  NC_CHECK(!h.owner.current()&&!h.scratch.current()&&!h.verification.current());
}
void literal_root_control(){stage="independent-root-slot-literal";const auto f=root_edge();auto m=fixture_model(f,whole_edges(f));m.select_region(3);NC_CHECK(exact_score(f,m)==(region_score{2,0}));const auto full=neighbors(f,m,true),proper=neighbors(f,m,false);NC_CHECK(full.score==1&&full.src==8&&full.dst==3&&proper.score==2);auto edited=m;NC_CHECK(regraft_root(edited,8,3,true)&&exact_score(f,edited)==(region_score{1,0}));region_invariant(m,edited);
  for(unsigned mode=0;mode<2;++mode){stage="native-root-slot-full-vs-incremental";harness h{f};auto& err=h.problem;const auto fingerprint_before=fingerprint(h.witness);observation seen{h.input,h.initial,!mode};auto limits=h.limits(seen,mode?native_context_engine::incremental:native_context_engine::full);native_context_report report{};C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err));check_output(h,report,seen);
    NC_CHECK(report.score==(mode?2:1)&&report.ua_score==0&&report.engine==limits.engine);if(!mode)NC_CHECK(seen.root_accepts&&report.root_changes&&report.starts[0].complete_neighborhood);else NC_CHECK(!report.root_changes&&!report.starts[0].complete_neighborhood&&report.starts[0].sampled_no_gain);NC_CHECK(fingerprint(h.witness)==fingerprint_before);
  }
}
void free_root_and_nary(){
  {stage="free-local-root-with-outside-constant";harness h{free_root()};auto& err=h.problem;observation seen{h.input,h.initial,true};auto limits=h.limits(seen);native_context_report report{};C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err));NC_CHECK(report.initial_score==1&&report.score==1&&report.ua_score==1);check_output(h,report,seen);}
  {stage="four-state-nary-identity";harness h{four_state_star()};auto& err=h.problem;observation seen{h.input,h.initial,true};auto limits=h.limits(seen);native_context_report report{};C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err));NC_CHECK(report.initial_score==3&&report.score==3&&!report.accepted);check_output(h,report,seen);NC_CHECK(same_tree(h.initial,h.initial.ua,seen.current,seen.current.ua));}
  {stage="unary-identity-and-exterior";harness h{unary_context()};auto& err=h.problem;observation seen{h.input,h.initial,true};auto limits=h.limits(seen);native_context_report report{};C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err));NC_CHECK(report.initial_score==1&&report.score==1&&report.ua_score==1&&!report.accepted);check_output(h,report,seen);NC_CHECK(same_tree(h.initial,h.initial.ua,seen.current,seen.current.ua));}
}
void incremental_positive(){stage="incremental-NNI-positive-and-whole-context";harness h{nni_positive()};auto& err=h.problem;observation seen{h.input,h.initial,false};auto limits=h.limits(seen,native_context_engine::incremental);native_context_report report{};C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err));NC_CHECK(report.initial_score==2&&report.score==1&&report.accepted&&report.nni_accepted);check_output(h,report,seen);NC_CHECK(!report.starts[0].complete_neighborhood&&report.starts[0].sampled_no_gain);}
void hard_polytomy_control(){stage="hard-polytomy-literal-two-versus-refinement-one";const auto f=hard_polytomy();auto initial=fixture_model(f,whole_edges(f));initial.select_region(3);uint64_t children[region_live]{};NC_CHECK(initial.children(initial.carrier,children)==4&&exact_score(f,initial)==(region_score{2,0}));NC_CHECK(neighbors(f,initial,true).score==1);
  auto refined=initial;NC_CHECK(regraft_root(refined,6,7,false)&&exact_score(f,refined)==(region_score{1,0}));region_invariant(initial,refined);NC_CHECK(regraft_root(refined,4,5,false)&&refined.children(refined.carrier,children)==2&&exact_score(f,refined)==(region_score{1,0}));region_invariant(initial,refined);
  harness h{f};auto& err=h.problem;observation seen{h.input,h.initial,true};auto limits=h.limits(seen);native_context_report report{};C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err));NC_CHECK(report.initial_score==2&&seen.initial_scores[0]==2&&report.score==1&&report.ua_score==0&&report.accepted&&seen.accepted);check_output(h,report,seen);
}
void multifurcation_exchange_control() {
  for(unsigned mode=0;mode<2;++mode){
    const bool nested=mode!=0;
    stage="multifurcation-exchange-arity-and-strict-score";
    fixture f{"multifurcation-exchange","A",9};
    add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);
    add(f,3,4,0);add(f,3,5,1);add(f,nested?4:3,6,2);add(f,4,7,0);add(f,4,8,1);
    f.names[2]="outside";f.names[5]="outer-c";f.names[6]="middle";f.names[7]="inner-a";f.names[8]="inner-c";
    f.states[2]=f.states[7]="A";f.states[5]=f.states[8]="C";f.states[6]=nested?"C":"A";
    auto expected=fixture_model(f,whole_edges(f));expected.select_region(3);
    NC_CHECK(exact_score(f,expected)==(region_score{2,0}));
    expected.parent[7]=3;expected.parent[5]=4;
    NC_CHECK(exact_score(f,expected)==(region_score{1,0}));
    harness h{f};auto& err=h.problem;observation unused{h.input,h.initial,true};auto limits=h.limits(unused);
    limits.observer=nullptr;limits.starts=0;limits.multifurcation_exchange=true;
    const auto original=fingerprint(h.witness);native_context_report report{};
    C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err));
    const auto actual=model_of(f,h.output);
    NC_CHECK(same_tree(expected,expected.ua,actual,actual.ua)&&fingerprint(h.witness)==original);
    NC_CHECK(report.multifurcation_exchange&&report.initial_score==2&&report.score==1&&report.ua_score==0);
    NC_CHECK(report.requested_starts==1&&report.starts[0].complete_neighborhood&&report.completed);
    NC_CHECK(report.trials==(nested?7:9)&&report.accepted==1&&report.exchange_accepted==1&&report.starts[0].exchange_accepted==1);
    NC_CHECK(!report.nni_accepted&&!report.spr_accepted&&!report.root_changes);
    check_output(h,report,unused,false);
  }
  stage="multifurcation-exchange-star-preserves-arity";
  harness h{hard_polytomy()};auto& err=h.problem;observation seen{h.input,h.initial,true};auto limits=h.limits(seen);
  limits.multifurcation_exchange=true;native_context_report report{};
  C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err));
  NC_CHECK(report.score==2&&report.trials==0&&report.completed&&report.starts[0].complete_neighborhood);
  check_output(h,report,seen);
}
void independent_starts(){stage="independent-starts-above-global-best";bool demonstrated=false;
  for(uint64_t seed=1;seed<=8&&!demonstrated;++seed){harness h{optimal_root_edge()};auto& err=h.problem;observation seen{h.input,h.initial,true};auto limits=h.limits(seen);limits.starts=8;limits.seed=seed;native_context_report report{};C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err));check_output(h,report,seen);NC_CHECK(report.initial_score==1&&report.score==1&&report.requested_starts==8);demonstrated=seen.above_descents>0&&report.distinct_starts>1;
    for(size_t s=0;s<8;++s)if(report.starts[s].started&&!report.starts[s].duplicate&&report.starts[s].completed){NC_CHECK(report.starts[s].final_score==1&&report.starts[s].complete_neighborhood);}
  }
  NC_CHECK(demonstrated);
}
void limits_and_cleanup(){
  for(unsigned kind=0;kind<7;++kind){stage="native-context-finite-caps-refusal-cleanup";harness h{root_edge()};auto& err=h.problem;observation seen{h.input,h.initial,true};auto limits=h.limits(seen);native_context_report report{};const auto fingerprint_before=fingerprint(h.witness);bool ok{};
    if(kind==0)limits.max_work=1;if(kind==1)limits.max_trials=1;if(kind==2)limits.max_accepts=1;if(kind==3)limits.max_publication_work=1;
    if(kind==4)limits.starts=9;if(kind==5)limits.max_work=0;
    if(kind==6){memory_budget tiny{1};ok=search_native_context(h.witness,h.target,tiny,h.scratch,h.output,options(h.output_memory),limits,report,err);NC_CHECK(!tiny.current());}
    else ok=search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err);
    NC_CHECK(fingerprint(h.witness)==fingerprint_before&&report.trials<=limits.max_trials&&report.accepted<=limits.max_accepts);
    if(kind<3)NC_CHECK(report.work<=limits.max_work);if(kind==1)NC_CHECK(!report.starts[0].complete_neighborhood);if(kind==3||kind==4||kind==5||kind==6)NC_CHECK(!ok&&!report.published);
    if(report.published){NC_CHECK(ok);check_output(h,report,seen,false);}else NC_CHECK(!ok);
    NC_CHECK(!h.owner.current()&&!h.scratch.current());
  }
  for(unsigned kind=0;kind<4;++kind){stage="native-context-invalid-target-and-alias";harness h{root_edge()};auto& err=h.problem;observation seen{h.input,h.initial,true};auto limits=h.limits(seen);native_context_report report{};auto target=h.target;
    if(kind==0)target=h.witness.root;if(kind==1)target=h.initial.whole_root();if(kind==2){target=none;for(uint64_t n=0;n<h.initial.slots;++n)if(h.initial.leaf[n]>=0){target=n;break;}}
    const auto fingerprint_before=fingerprint(h.witness);const bool ok=kind==3?search_native_context(h.witness,target,h.witness_memory,h.scratch,h.output,options(h.output_memory),limits,report,err):search_native_context(h.witness,target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err);
    NC_CHECK(!ok&&!report.published&&!seen.accepted&&fingerprint(h.witness)==fingerprint_before&&!h.owner.current()&&!h.scratch.current());
  }
  stage="native-context-pre-requested-cancellation";harness h{root_edge()};auto& err=h.problem;observation seen{h.input,h.initial,true};auto limits=h.limits(seen);native_context_report report{};ogi::stop_source cancelled{};NC_CHECK(cancelled.request_stop());const auto before=fingerprint(h.witness);
  NC_CHECK(!search_native_context(h.witness,h.target,h.owner,h.scratch,h.output,options(h.output_memory),limits,report,err,cancelled.get_token())&&report.cancelled&&report.stop==native_context_stop::cancelled&&!report.published&&!seen.accepted&&fingerprint(h.witness)==before&&!h.owner.current()&&!h.scratch.current());
}
void owned_after_retirement(){stage="native-context-owned-output-after-provider-retirement";const auto f=root_edge();memory_budget output_memory{32*mib},verify{32*mib};graph output;error err{};
  {harness h{f};observation seen{h.input,h.initial,true};auto limits=h.limits(seen);native_context_report report{};C_CALL(search_native_context(h.witness,h.target,h.owner,h.scratch,output,options(output_memory),limits,report,err));NC_CHECK(report.published&&report.score==1&&report.ua_score==0);}
  C_CALL(validate_semantics(output,options(verify),err));exact_leaf_observations(f,output,err);const auto m=model_of(f,output);NC_CHECK(exact_score(f,m)==(region_score{1,0})&&endpoint_score(f,output,err)==(region_score{1,0})&&!verify.current());
}
} // namespace
int main(){literal_root_control();free_root_and_nary();hard_polytomy_control();multifurcation_exchange_control();incremental_positive();independent_starts();limits_and_cleanup();owned_after_retirement();puts("native context search independent controls passed");return 0;}
