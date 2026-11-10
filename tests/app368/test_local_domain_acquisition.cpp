#include "app368_oracle.hpp"
namespace q=app368;using namespace ogi_phylo;
namespace gate {
struct probe{bool armed{};uint64_t attempts{},completed{},work{},reject_at{},mismatch_at{},cancel_at{};ogi::stop_source* stop{};} score{};
}
// ABI spelling is from the frozen public const score declaration, never an ELF.
extern "C" bool app368_real_score(const rs_fold*,rs_limits,rs_score_metrics&,error&,memory_budget*) noexcept
 asm("__real__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool app368_wrap_score(const rs_fold*,rs_limits,rs_score_metrics&,error&,memory_budget*) noexcept
 asm("__wrap__ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE");
extern "C" bool app368_wrap_score(const rs_fold* self,rs_limits limits,rs_score_metrics& m,error& e,memory_budget* memory)noexcept{
 auto& p=gate::score;const bool armed=p.armed;uint64_t ordinal{};if(armed){ordinal=++p.attempts;if(p.stop&&ordinal==p.cancel_at)p.stop->request_stop();if(ordinal==p.reject_at){m={};e={errc::resource_limit,ordinal,"App368 original fresh whole-score refusal"};return false;}}
 const bool ok=app368_real_score(self,limits,m,e,memory);if(armed&&ok&&m.completed){++p.completed;p.work+=m.work;if(ordinal==p.mismatch_at)++m.ua_score;}return ok;
}
namespace {
uint64_t committed{},fresh_calls{},refusals{},mismatches{},cancellations{},exact_members{},changed_sets{},no_growth{},outside_rows{},retained_contexts{};
void current(q::fixture& f,const q::language_value& initial){error e{};const auto m=q::inspect(f.domain);const auto* tree=f.domain.carrier_view(e);const auto* language=f.domain.language_view(e);CHECK368(tree&&language&&m.ready&&m.retained&&m.legacy_donors==0&&m.carrier_handles==1&&m.allowances.work_spent<=m.allowances.work_limit&&m.allowances.persistence_spent<=m.allowances.persistence_limit);q::verify(*tree,q::old::read_tree(*tree),f.input);const auto values=q::capture(*language);q::survivor_plan(initial,values);q::check_current_geometry(*language,*tree,m.ports);const auto answer=q::score(q::old::read_tree(*tree),f.input);CHECK368(m.score==answer.total&&m.ua==answer.ua);}
void rows(q::fixture& f,uint64_t initial_rng){const auto metrics=q::inspect(f.domain);uint64_t previous=initial_rng,new_contexts{},changes{},outside{},no_change{},adoptions{},starts{},moves{},sets[16]{};error e{};
 for(uint64_t ordinal=0;ordinal<metrics.loci;++ordinal){rs_local_locus_metrics row{};CHECK368(f.domain.inspect_locus(ordinal,row,e)&&row.committed&&row.member_count==row.selection.part_leaves&&row.member_count>=13&&row.member_count<=100&&row.initial_rng==previous&&row.no_change==(row.new_contexts==0&&!row.adopted));previous=row.next_rng;uint64_t members{};for(uint64_t n=0;n<row.member_count;++n){uint64_t leaf=q::none;CHECK368(f.domain.inspect_locus_member(ordinal,n,leaf,e)&&leaf<32&&!(members&(uint64_t{1}<<leaf)));members|=uint64_t{1}<<leaf;++exact_members;}CHECK368(q::population(members)==row.member_count);for(uint64_t prior=0;prior<ordinal;++prior)CHECK368(sets[prior]!=members);sets[ordinal]=members;
  // These are retained structural endpoints; distinct outer wrapped whole
  // gates provide the accepted carrier verification, never these local keys.
  CHECK368(row.detail_available&&row.search.prepared&&row.search.seed_verification.completed&&row.search.owned_local_endpoints&&row.search.endpoint_materializations==0&&row.search.endpoint_verifications==0&&row.search.round_verification_reserve==0&&row.search.selected_endpoints<=row.search.local_endpoints&&row.search.selected_endpoints<=2&&row.search.finish_reserved_work>0&&row.search.finish_work<=row.search.finish_reserved_work);CHECK368(row.starts==row.search.starts_attempted&&row.moves==row.search.moves_scored&&row.starts>=1&&row.starts<=3);
  for(uint64_t part=0;part<row.changed_parts;++part){uint64_t count{};CHECK368(f.domain.changed_member_count(ordinal,part,count,e)&&count);uint64_t changed{};for(uint64_t n=0;n<count;++n){uint64_t leaf=q::none;CHECK368(f.domain.inspect_changed_member(ordinal,part,n,leaf,e)&&leaf<32&&!(changed&(uint64_t{1}<<leaf)));changed|=uint64_t{1}<<leaf;}bool known{};for(auto key:q::plan_members)known=known||key==changed;CHECK368(known);++changed_sets;}
  new_contexts+=row.new_contexts;changes+=row.changed_parts;outside+=row.outside_changed;no_change+=row.no_change;adoptions+=row.adopted;starts+=row.starts;moves+=row.moves;++committed;
 }
 CHECK368(previous==metrics.next_rng&&new_contexts==metrics.new_contexts&&changes==metrics.changed_parts&&outside==metrics.outside_projections&&no_change==metrics.no_change&&adoptions==metrics.adoptions&&starts==metrics.starts&&moves==metrics.moves);retained_contexts+=metrics.new_contexts;outside_rows+=outside;no_growth+=no_change;
}
void same_frontier(q::fixture& a,q::fixture& b,bool same_calls){const auto x=q::inspect(a.domain),y=q::inspect(b.domain);CHECK368(x.loci==y.loci&&x.moves==y.moves&&x.starts==y.starts&&x.adoptions==y.adoptions&&x.next_rng==y.next_rng&&x.score==y.score&&x.ua==y.ua&&x.new_contexts==y.new_contexts&&x.changed_parts==y.changed_parts&&x.outside_projections==y.outside_projections&&x.no_change==y.no_change);if(same_calls)CHECK368(x.allowances.work_spent==y.allowances.work_spent&&x.allowances.persistence_spent==y.allowances.persistence_spent);error e{};const auto* af=a.domain.carrier_view(e);const auto* bf=b.domain.carrier_view(e);const auto* av=a.domain.language_view(e);const auto* bv=b.domain.language_view(e);CHECK368(af&&bf&&av&&bv);const auto at=q::old::read_tree(*af),bt=q::old::read_tree(*bf);CHECK368(q::same_ordered(at,at.root,bt,bt.root)&&q::same_language(q::capture(*av),q::capture(*bv)));}
uint64_t successful_prefix(){
 q::fixture f{};f.setup(q::data{2},3,2,3,q::allowances(41,73));
 const auto initial=q::capture(f.builder);f.retire_legacy();
 const auto before=q::inspect(f.domain);error e{};
 const auto* before_carrier=f.domain.carrier_view(e);const auto* before_language=f.domain.language_view(e);
 CHECK368(before_carrier&&before_language);
 const auto before_tree=q::old::read_tree(*before_carrier);const auto before_values=q::capture(*before_language);
 q::native_domain_metrics zero{};
 CHECK368(f.domain.advance(0,zero,e)==rs_local_spr_outcome::unavailable);
 const auto unchanged=q::inspect(f.domain);
 CHECK368(unchanged.ready==before.ready&&unchanged.retained==before.retained&&unchanged.revision==before.revision&&unchanged.score==before.score&&unchanged.ua==before.ua&&unchanged.loci==before.loci&&unchanged.next_rng==before.next_rng&&unchanged.allowances.work_spent==before.allowances.work_spent&&unchanged.allowances.persistence_spent==before.allowances.persistence_spent);
 const auto* after_carrier=f.domain.carrier_view(e);const auto* after_language=f.domain.language_view(e);
 CHECK368(after_carrier&&after_language);const auto after_tree=q::old::read_tree(*after_carrier);
 CHECK368(q::same_ordered(before_tree,before_tree.root,after_tree,after_tree.root)&&q::same_language(before_values,q::capture(*after_language)));
 q::check_current_geometry(*after_language,*after_carrier,unchanged.ports);
 gate::score={.armed=true};q::native_domain_metrics m{};e={};
 const auto outcome=f.domain.advance(1,m,e);gate::score.armed=false;
 fprintf(stderr,"App368 positive-prefix diagnostic outcome=%u error=%u:%s stop_error=%u:%s stop=%u work=%llu W_spent=%llu P_spent=%llu loci=%llu fresh_scores=%llu/%llu\n",
     unsigned(outcome),unsigned(e.code),e.message?e.message:"",
     unsigned(m.stop_error.code),m.stop_error.message?m.stop_error.message:"",
     unsigned(m.stop),(unsigned long long)m.work,
     (unsigned long long)m.allowances.work_spent,(unsigned long long)m.allowances.persistence_spent,
     (unsigned long long)m.loci,(unsigned long long)gate::score.completed,(unsigned long long)gate::score.attempts);
 CHECK368(outcome!=rs_local_spr_outcome::unavailable&&m.loci==1&&m.retained&&m.published&&m.allowances.work_spent>before.allowances.work_spent&&m.allowances.persistence_spent==before.allowances.persistence_spent&&gate::score.attempts==gate::score.completed&&gate::score.completed>=3&&gate::score.work>0);
 const auto calls=gate::score.attempts;fresh_calls+=calls;current(f,initial);rows(f,before.next_rng);return calls;
}
void replay_controls(){for(unsigned mode:{1u,2u}){q::fixture one{},split{},control{};one.setup(q::data{mode},3,2,3,q::allowances(101,211));split.setup(q::data{mode},3,2,3,q::allowances(101,211));control.setup(q::data{mode},3,2,3,q::allowances(101,211));const auto initial=q::capture(one.builder);const auto start=q::inspect(one.domain);one.retire_legacy();split.retire_legacy();control.retire_legacy();error e{};q::native_domain_metrics a{},b{},c{};CHECK368(one.domain.advance(2,a,e)!=rs_local_spr_outcome::unavailable);for(unsigned k=0;k<2;++k){CHECK368(split.domain.advance(1,b,e)!=rs_local_spr_outcome::unavailable);CHECK368(control.domain.advance(1,c,e)!=rs_local_spr_outcome::unavailable);same_frontier(split,control,true);if(b.completed)break;}same_frontier(one,split,false);current(one,initial);current(split,initial);rows(one,start.next_rng);rows(split,start.next_rng);CHECK368(a.loci>=1&&a.loci<=2);if(mode==1)CHECK368(a.adoptions==0&&a.score==q::score(one.literal,one.input).total);}}
void refused_gates(uint64_t final_call){
 for(unsigned variant=0;variant<3;++variant){
  q::fixture f{};f.setup(q::data{2},3,2,3,q::allowances(307,401));
  const auto initial=q::capture(f.builder);f.retire_legacy();const auto before=q::inspect(f.domain);
  error e{};const auto original=q::old::read_tree(*f.domain.carrier_view(e));
  const auto* before_language=f.domain.language_view(e);CHECK368(before_language);
  const auto original_language=q::capture(*before_language);
  gate::score={.armed=true};
  if(variant<2)gate::score.reject_at=variant?final_call:1;
  else gate::score.mismatch_at=final_call;
  q::native_domain_metrics stopped{};const auto outcome=f.domain.advance(1,stopped,e);gate::score.armed=false;
  fprintf(stderr,"App368 refused-gate diagnostic phase=%s variant=%u reject_at=%llu mismatch_at=%llu final_call=%llu attempts=%llu completed=%llu score_work=%llu outcome=%u ready=%u retained=%u loci=%llu RNG=%llu->%llu W=%llu->%llu P=%llu->%llu error=%u@%llu:%s stop_error=%u@%llu:%s\n",
      q::phase,variant,(unsigned long long)gate::score.reject_at,(unsigned long long)gate::score.mismatch_at,
      (unsigned long long)final_call,(unsigned long long)gate::score.attempts,(unsigned long long)gate::score.completed,
      (unsigned long long)gate::score.work,unsigned(outcome),unsigned(stopped.ready),unsigned(stopped.retained),
      (unsigned long long)stopped.loci,(unsigned long long)before.next_rng,(unsigned long long)stopped.next_rng,
      (unsigned long long)before.allowances.work_spent,(unsigned long long)stopped.allowances.work_spent,
      (unsigned long long)before.allowances.persistence_spent,(unsigned long long)stopped.allowances.persistence_spent,
      unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"",
      unsigned(stopped.stop_error.code),(unsigned long long)stopped.stop_error.offset,stopped.stop_error.message?stopped.stop_error.message:"");
  if(variant<2){
   CHECK368(outcome==rs_local_spr_outcome::retained_incomplete&&e.code==errc::resource_limit&&stopped.stop_error.code==errc::resource_limit&&stopped.stop==rs_locus_trajectory_stop::work_limit);
  }else{
   CHECK368(outcome==rs_local_spr_outcome::unavailable&&e.code==errc::invalid_graph&&stopped.stop_error.code==errc::invalid_graph&&stopped.stop==rs_locus_trajectory_stop::invalid);
  }
  CHECK368(e.message&&*e.message&&stopped.stop_error.message&&*stopped.stop_error.message);
  CHECK368(stopped.ready&&stopped.retained&&!stopped.completed&&!stopped.published&&stopped.loci==0&&stopped.next_rng==before.next_rng&&stopped.allowances.work_spent>=before.allowances.work_spent&&stopped.allowances.persistence_spent==before.allowances.persistence_spent);
  CHECK368(stopped.allowances.work_spent-before.allowances.work_spent>=gate::score.work);
  if(variant)CHECK368(gate::score.completed&&gate::score.work);
  const auto retained=q::inspect(f.domain);
  CHECK368(retained.ready&&retained.retained&&retained.revision==before.revision&&retained.loci==before.loci&&retained.next_rng==before.next_rng&&retained.score==before.score&&retained.ua==before.ua&&retained.carrier_handles==before.carrier_handles&&retained.whole_backings==before.whole_backings&&retained.allowances.work_spent==stopped.allowances.work_spent&&retained.allowances.persistence_spent==before.allowances.persistence_spent);
  const auto actual=q::old::read_tree(*f.domain.carrier_view(e));
  CHECK368(q::same_ordered(original,original.root,actual,actual.root));
  const auto* after_language=f.domain.language_view(e);CHECK368(after_language);
  CHECK368(q::same_language(original_language,q::capture(*after_language)));
  CHECK368(!f.roles.scratch.current()&&!f.roles.scratch.scratch_current());
  current(f,initial);
  if(variant<2)++refusals;else ++mismatches;
  {rs_fold prior{};q::native_domain_metrics alias{};CHECK368(f.domain.finish(prior,alias,e)&&prior.usable());f.domain.reset();q::verify(prior,original,f.input);}
  CHECK368(f.roles.empty()&&!f.legacy_backing.current());
 }
}
void cancellation(uint64_t final_call){
 for(unsigned late=0;late<2;++late){
  q::fixture f{};f.setup(q::data{2},3,2,3);const auto initial=q::capture(f.builder);f.retire_legacy();
  const auto before=q::inspect(f.domain);error e{};
  const auto original=q::old::read_tree(*f.domain.carrier_view(e));
  const auto* before_language=f.domain.language_view(e);CHECK368(before_language);
  const auto original_language=q::capture(*before_language);
  ogi::stop_source stop{};if(!late)stop.request_stop();
  gate::score={.armed=bool(late),.cancel_at=final_call,.stop=&stop};q::native_domain_metrics m{};
  const auto outcome=f.domain.advance(1,m,e,stop.get_token());gate::score.armed=false;
  CHECK368(outcome==rs_local_spr_outcome::retained_incomplete&&e.code==errc::resource_limit&&m.stop_error.code==errc::resource_limit&&m.stop==rs_locus_trajectory_stop::cancelled&&m.cancelled);
  CHECK368(e.message&&*e.message&&m.stop_error.message&&*m.stop_error.message);
  CHECK368(m.ready&&m.retained&&!m.completed&&!m.published&&m.loci==0&&m.next_rng==before.next_rng&&m.allowances.work_spent>=before.allowances.work_spent&&m.allowances.persistence_spent==before.allowances.persistence_spent);
  CHECK368(m.allowances.work_spent-before.allowances.work_spent>=gate::score.work);
  if(late)CHECK368(gate::score.completed&&gate::score.work);
  const auto retained=q::inspect(f.domain);
  CHECK368(retained.ready&&retained.retained&&retained.revision==before.revision&&retained.loci==before.loci&&retained.next_rng==before.next_rng&&retained.score==before.score&&retained.ua==before.ua&&retained.carrier_handles==before.carrier_handles&&retained.whole_backings==before.whole_backings&&retained.allowances.work_spent==m.allowances.work_spent&&retained.allowances.persistence_spent==before.allowances.persistence_spent);
  const auto actual=q::old::read_tree(*f.domain.carrier_view(e));
  CHECK368(q::same_ordered(original,original.root,actual,actual.root));
  const auto* after_language=f.domain.language_view(e);CHECK368(after_language);
  CHECK368(q::same_language(original_language,q::capture(*after_language)));
  CHECK368(!f.roles.scratch.current()&&!f.roles.scratch.scratch_current());
  current(f,initial);++cancellations;
  {rs_fold prior{};q::native_domain_metrics alias{};CHECK368(f.domain.finish(prior,alias,e)&&prior.usable());f.domain.reset();q::verify(prior,original,f.input);}
  CHECK368(f.roles.empty()&&!f.legacy_backing.current());
 }
}
void admission_bounds(){q::fixture source{};source.setup(q::data{1},0,1,1);error e{};const auto primary=q::cut(source.carrier,0xffff);for(unsigned which=0;which<3;++which){q::memory_roles roles{};rs_local_domain refused{};auto limits=q::policy(1,1);auto allowed=q::allowances();if(which==0)allowed.work_spent=allowed.work_limit+1;if(which==1)allowed.persistence_spent=allowed.persistence_limit+1;if(which==2)allowed.work_limit=600000000001;rs_local_domain_metrics m{};CHECK368(!refused.initialize(source.builder,source.carrier,primary,nullptr,0,19,limits,allowed,roles.budgets(),roles.output(),m,e));refused.reset();CHECK368(roles.empty());}
 // No remaining cumulative W is a refusal, not a new invocation grant.
 {q::memory_roles roles{};rs_local_domain refused{};rs_local_domain_metrics m{};auto allowed=q::allowances(q::work,19);CHECK368(!refused.initialize(source.builder,source.carrier,primary,nullptr,0,19,q::policy(1,1),allowed,roles.budgets(),roles.output(),m,e));refused.reset();CHECK368(roles.empty());}
 for(unsigned constrained:{0u,1u}){uint64_t caps[]{64*q::mib,64*q::mib,64*q::mib,64*q::mib,64*q::mib,64*q::mib,64*q::mib,64*q::mib};caps[constrained]=0;q::memory_roles roles{caps};rs_local_domain refused{};rs_local_domain_metrics m{};CHECK368(!refused.initialize(source.builder,source.carrier,primary,nullptr,0,19,q::policy(1,1),q::allowances(),roles.budgets(),roles.output(),m,e));refused.reset();CHECK368(roles.empty());}
}
}
int main(){q::phase="fresh-round-final-gates";const auto final_call=successful_prefix();q::phase="same-epoch-RNG-and-prefixes";replay_controls();q::phase="whole-gate-refusal-and-UA-mismatch";refused_gates(final_call);q::phase="cancellation";cancellation(final_call);q::phase="allowance-admission";admission_bounds();CHECK368(committed&&fresh_calls&&refusals==2&&mismatches==1&&cancellations==2&&exact_members);printf("App368 acquisition PASS committed=%llu fresh_whole_calls=%llu refusals=%llu UA_mismatches=%llu cancellations=%llu exact_members=%llu changed_sets=%llu structural_contexts=%llu outside_rows=%llu no_change=%llu\n",(unsigned long long)committed,(unsigned long long)fresh_calls,(unsigned long long)refusals,(unsigned long long)mismatches,(unsigned long long)cancellations,(unsigned long long)exact_members,(unsigned long long)changed_sets,(unsigned long long)retained_contexts,(unsigned long long)outside_rows,(unsigned long long)no_growth);}
