#include "fixture.hpp"
namespace t=app381;using namespace ogi_phylo;
namespace {
struct result{rs_local_prepared_metrics numerical{},published{};t::values language{};t::key final{};};
result run(rs_local_prepared_spr_policy policy,unsigned schedule,bool invariant=false,bool neutral=false,bool deep=false){
 t::fixture f{invariant,neutral,deep,12672320,policy==rs_local_prepared_spr_policy::first_improving_cut};const auto manual=t::enumerate(f);const auto actual_base=t::joint_checkpoint(f,{});const auto before=t::inspect(f.owner);const auto opened=t::begin(f,policy);const auto context_work=opened.context.work,preparation_work=opened.preparation_work;f.retire();
 auto m=opened;uint64_t positives{},pending_returns{},calls{};bool saw_spr_to_nni=false,tail_exercised=false;
 while(!m.completed&&!t::terminal(m)&&calls++<1024){const auto old=m;uint64_t cuts{},neighborhoods=1;bool scalar=false;
  switch(schedule){case 0:scalar=true;neighborhoods=3;break;case 1:cuts=0;neighborhoods=3;break;case 2:cuts=1;break;case 3:cuts=(calls%3)+1;break;case 4:cuts=1;if(positives>=2||tail_exercised){cuts=0;scalar=true;tail_exercised=true;}break;default:cuts=2;neighborhoods=2;if(positives>=2||tail_exercised){cuts=0;tail_exercised=true;}break;}
  m=t::step(f,neighborhoods,cuts,t::work,2,scalar);t::accounting(m);
  A381(m.context.work==context_work&&m.preparation_work==preparation_work&&m.seed_evaluations==1);
  A381(m.work>=old.work&&m.copy_bytes>=old.copy_bytes&&m.candidates_scored>=old.candidates_scored);
  if(m.spr.pending){++pending_returns;A381(m.start[0].spr_attempted==1&&m.start[0].spr_completed==0&&m.spr.neighborhood==1&&m.active_start==0);
   if(old.spr.pending){A381(m.spr.next_cut>old.spr.next_cut&&m.spr.neighborhood_cuts>old.spr.neighborhood_cuts);if(m.spr.candidates_scored>old.spr.candidates_scored&&(!m.active_classes||m.spr.tiles>old.spr.tiles))++positives;}
  }
  if(old.accepted_spr&&m.start[0].nni_attempted>old.start[0].nni_attempted)saw_spr_to_nni=true;
  if(schedule==2&&m.spr.pending)t::report("one-cut-same-neighborhood",m);
 }
 A381(calls<1024&&m.completed&&!t::terminal(m)&&m.seed_evaluations==1&&m.start[0].spr_attempted==1&&m.start[0].nni_plateau);
 const auto expected_spr=(policy==rs_local_prepared_spr_policy::first_improving_cut&&!invariant&&!neutral)?manual.first_pairs:manual.count;
 A381(m.spr.candidates_scored==expected_spr&&m.candidates_scored==manual.nni*(1+uint64_t(!invariant&&!neutral))+expected_spr);
 if(schedule>=2&&policy==rs_local_prepared_spr_policy::best_complete)A381(pending_returns&&positives>=2);
 if(schedule>=4&&policy==rs_local_prepared_spr_policy::best_complete)A381(tail_exercised);
 if(!invariant&&!neutral){A381(m.accepted_spr==1&&m.start[0].nni_attempted==2&&m.start[0].endpoint_total==manual.minimum);if(schedule>=2)A381(saw_spr_to_nni||m.start[0].nni_attempted==2);}
 if(invariant||neutral)A381(!m.accepted_spr&&!m.accepted_nni&&m.start[0].spr_completed==1&&m.start[0].spr_plateau&&!m.spr.pending);
 if(m.active_classes){if(policy==rs_local_prepared_spr_policy::first_improving_cut)A381(m.spr.batch.requested==1);else {A381(m.spr.batch.requested>=1&&m.spr.batch.requested<=8);if(schedule<=1)A381(m.spr.batch.requested==8);}if(schedule==2)A381(m.spr.batch.max_cuts_used==1);else A381(m.spr.batch.max_cuts_used<=(policy==rs_local_prepared_spr_policy::first_improving_cut?1u:8u));}
 const auto numerical=m;const auto published=t::publish(f);error e{};const auto* whole=f.owner.carrier_view(e);A381(whole);const auto truth=t::verify(*whole,f.input);const auto final=t::h::local_key(t::h::snapshot(*whole),f.group);
 if(!invariant&&!neutral){A381(truth.total==manual.minimum&&truth.ua==0&&published.adopted);A381(t::base::equal(final,policy==rs_local_prepared_spr_policy::best_complete?manual.best:manual.first));}
 else A381(truth.total==manual.seed&&!published.adopted);
 t::epoch(before,t::inspect(f.owner));A381(t::inspect(f.owner).allowances.work_spent-before.allowances.work_spent==published.work);
 auto values=t::language(f.owner,f.group,f.input);A381(values.count&&published.summary.candidates_scored==published.candidates_scored&&published.summary.seed_evaluations==1);
 const auto independent_candidates=manual.nni*(1+uint64_t(!invariant&&!neutral))+expected_spr;
 const auto actual=t::joint_checkpoint(f,{0,0,0,independent_candidates,1},&published.summary);
 A381(actual.actual==actual_base.actual+independent_candidates+1&&actual.prepared_candidates==independent_candidates&&actual.prepared_seeds==1);
 t::report("partition-final",published);return {numerical,published,values,final};
}
void captured_cap(){t::fixture f{true};t::begin(f,rs_local_prepared_spr_policy::best_complete,2);auto m=t::step(f,1,1);A381(m.next_spr&&!m.spr.attempted&&m.start[0].nni_attempted==1);uint64_t positives{};
 for(unsigned n=0;!m.completed&&n<1024;++n){const auto old=m;m=t::step(f,1,1);A381(m.start[0].spr_attempted==1&&m.start[0].nni_attempted==1&&m.seed_evaluations==1);if(old.spr.pending&&m.spr.candidates_scored>old.spr.candidates_scored&&m.spr.cuts_completed>old.spr.cuts_completed)++positives;}
 A381(m.completed&&positives>=2&&m.start[0].spr_completed==1&&m.start[0].spr_plateau&&!m.spr.pending);t::publish(f);
}
void acceptance_spends_quota(){t::fixture f{false,false,false,12672320,true};rs_local_prepared_start current{};auto policy=t::limits(rs_local_prepared_spr_policy::first_improving_cut,6);policy.max_spr_escapes=2;rs_local_prepared_metrics m{};error e{};A381(f.owner.begin_prepared_refinement(t::basis(f.owner),t::base::port(f.owner,f.part),&current,1,policy,m,e));bool accepted=false,second=false;
 for(unsigned n=0;!m.completed&&n<1024;++n){const auto old=m;m=t::step(f,6,1);A381(m.spr.cuts_completed-old.spr.cuts_completed<=1);A381(m.seed_evaluations==1);if(m.accepted_spr>old.accepted_spr)accepted=true;if(accepted&&m.spr.neighborhood==2){second=true;A381(m.start[0].spr_attempted==2);}}
 A381(accepted&&second&&m.completed&&m.accepted_spr==1&&m.start[0].spr_plateau);t::publish(f);
}
}
int main(){for(const auto p:{rs_local_prepared_spr_policy::best_complete,rs_local_prepared_spr_policy::first_improving_cut}){t::phase="partition-equivalence-new-weights-all-patterns";const auto control=run(p,0);for(unsigned schedule=1;schedule<6;++schedule){const auto candidate=run(p,schedule);t::same_numerical(control.numerical,candidate.numerical);t::same_values(control.language,candidate.language);A381(t::base::equal(control.final,candidate.final));}}
 t::phase="invariant-reference-UA-and-neutral-ties";for(bool invariant:{false,true}){const auto control=run(rs_local_prepared_spr_policy::best_complete,0,invariant,!invariant);const auto split=run(rs_local_prepared_spr_policy::best_complete,2,invariant,!invariant);t::same_numerical(control.numerical,split.numerical);t::same_values(control.language,split.language);}
 t::phase="deep-cursor-lifetime";const auto deep=run(rs_local_prepared_spr_policy::best_complete,2,false,false,true);A381(deep.numerical.spr.candidates_scored);
 t::phase="resume-admitted-neighborhood-at-captured-cap";captured_cap();t::phase="acceptance-cannot-refill-zero-cut-tail";acceptance_spends_quota();::puts("App381 ORIGINAL numerical PASS partition1/variable/mixed/scalar/typed0 full-pattern DP ties exact keys candidates/J FIRST1 BEST8 NNI-SPR-NNI captured-cap continuation");}

