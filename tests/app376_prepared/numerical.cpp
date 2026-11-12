#include "fixture.hpp"
namespace t=prep376;using namespace ogi_phylo;
namespace {
void retained(const t::fixture& f){const auto values=t::language(f);t::distinct(values);const auto admissible=t::legal_keys(f.source,f.protected_pair);
 for(unsigned i=0;i<values.count;++i){A376(t::closed::contains(admissible,values.local[i]));const auto whole=t::closed::replace_part(f.source,values.local[i]);const auto truth=t::math::score(whole,f.observations);
  A376(values.total[i]==truth.total&&values.ua[i]==truth.ua);if(f.protected_pair)A376(t::closed::has(whole,t::pair06()));}}
void partitioned(bool neutral,bool protect){t::fixture small{neutral,protect},large{neutral,protect};t::oracle_controls(small.source,small.observations,protect);
 const auto starts=t::declarations();const auto before=t::inspect(small.owner),other_before=t::inspect(large.owner);
 auto a=t::begin(small,starts.rows,starts.count),b=t::begin(large,starts.rows,starts.count);
 const auto x=t::basis(small.owner),y=t::basis(large.owner);small.retire();large.retire();
 uint64_t previous_work=a.work,previous_trials{};bool observed_spr{};
 for(unsigned n=0;!a.completed&&n<1024;++n){a=t::step(small,x,1+(n%3));A376(a.work>=previous_work&&a.candidates_scored+a.seed_evaluations>=previous_trials);
  previous_work=a.work;previous_trials=a.candidates_scored+a.seed_evaluations;observed_spr=observed_spr||a.next_spr;
  const auto now=t::inspect(small.owner);A376(now.revision==before.revision&&now.score==before.score&&now.ua==before.ua);
  A376(t::basis(small.owner).generation==x.generation&&t::basis(small.owner).revision==x.revision);}
 A376(a.completed&&a.starts==8&&a.starts_started<=8&&a.starts_completed<=a.starts_started&&a.retained<=16);
 b=t::complete(large,y,512);A376(b.completed);t::declared(a,starts.rows,starts.count);t::declared(b,starts.rows,starts.count);t::same_live(a,b);
 const auto pa=t::publish(small,x),pb=t::publish(large,y);t::accounting(before,pa,small);t::accounting(other_before,pb,large);
 t::verify(small);t::verify(large);retained(small);retained(large);t::closed::same_values(t::language(small),t::language(large));
 A376(pa.adopted==pb.adopted&&t::inspect(small.owner).score==t::inspect(large.owner).score&&t::inspect(small.owner).ua==t::inspect(large.owner).ua);
 if(neutral)A376(!pa.adopted&&t::inspect(small.owner).score==before.score);else if(!protect)A376(pa.adopted&&t::inspect(small.owner).score<before.score);
 const auto closed=t::prepared(small.owner);A376(!closed.open&&!closed.preparation_work&&!closed.search_work&&!closed.retained&&closed.summary.attempts==1&&closed.summary.finished==1);
 A376(!small.memory.context.current()&&!small.memory.scratch.current()&&!large.memory.context.current()&&!large.memory.scratch.current());
 ::printf("App376 ORIGINAL partition neutral=%u protection=%u retained=%llu starts=%llu completed=%llu candidates=%llu seed_evaluations=%llu actual_next_SPR_observed=%u whole_TOTAL=%llu whole_UA=%llu\n",unsigned(neutral),unsigned(protect),(unsigned long long)pa.retained,(unsigned long long)a.starts,(unsigned long long)a.starts_completed,(unsigned long long)a.candidates_scored,(unsigned long long)a.seed_evaluations,unsigned(observed_spr),(unsigned long long)t::inspect(small.owner).score,(unsigned long long)t::inspect(small.owner).ua);
}
void phase(){t::fixture split{true},uninterrupted{true};const rs_local_prepared_start start{};
 const auto limits=t::limits(512,128,16);const auto before=t::inspect(split.owner);t::begin(split,&start,1,limits);t::begin(uninterrupted,&start,1,limits);
 const auto b=t::basis(split.owner),c=t::basis(uninterrupted.owner);split.retire();uninterrupted.retire();
 auto first=t::step(split,b,1);A376(first.open&&!first.completed&&first.next_spr&&first.start[0].nni_completed==1&&first.start[0].spr_attempted==0&&first.seed_evaluations==1);
 const auto original_preparation=first.preparation_work;auto last=t::complete(split,b,1),whole=t::complete(uninterrupted,c,512);
 A376(last.completed&&whole.completed&&last.preparation_work==original_preparation);t::declared(last,&start,1);t::declared(whole,&start,1);t::same_live(last,whole);A376(last.start[0].nni_plateau&&last.start[0].spr_plateau);
 const auto result=t::publish(split,b);t::accounting(before,result,split);t::publish(uninterrupted,c);t::closed::same_values(t::language(split),t::language(uninterrupted));
 A376(!result.adopted&&result.summary.last.max_neighborhoods==512&&result.summary.last.max_spr_escapes==128&&result.summary.last.retain_limit==16);
 // A new cold owner and a new session use a fresh preparation. No cross-carrier
 // or cross-query warm-reuse speedup is required by this test.
 const auto next_basis=t::basis(split.owner);const auto second=t::begin(split,&start,1);A376(second.preparation_work);
 t::step(split,next_basis);const auto discarded=t::discard(split);A376(discarded.summary.discards==1&&discarded.summary.attempts==2);
 rs_chart_session_limits query{};query.family=t::old::family();rs_local_query_metrics queried{};error e{};
 A376(split.owner.query_and_adopt(t::basis(split.owner),query,queried,e)!=rs_scaffold_outcome::unavailable&&queried.finished);
 const auto after_query=t::begin(split,&start,1);A376(after_query.preparation_work&&!after_query.seed_evaluations);t::discard(split);t::verify(split);
}
void same_seed_cold(){for(bool perturbed:{false,true}){t::fixture a{},b{};const rs_local_prepared_start start{perturbed?rs_local_refinement_seed_kind::perturbed:rs_local_refinement_seed_kind::independent,UINT64_MAX,perturbed?3u:0u};
  t::begin(a,&start,1);t::begin(b,&start,1);const auto x=t::basis(a.owner),y=t::basis(b.owner);a.retire();b.retire();const auto left=t::complete(a,x,1),right=t::complete(b,y,512);A376(left.completed&&right.completed);t::declared(left,&start,1);t::declared(right,&start,1);t::same_live(left,right);
  // A basis-equal generated start can be an honest duplicate. If no endpoint
  // exists it is discarded; otherwise both deterministic unions must agree.
  if(left.retained){t::publish(a,x);t::publish(b,y);t::closed::same_values(t::language(a),t::language(b));t::verify(a);t::verify(b);}else{t::discard(a);t::discard(b);}
 }}
}
int main(){t::phase="four-state-bruteforce-weighted-partitioned";partitioned(false,false);t::phase="required-clade-distinct-union";partitioned(false,true);
 t::phase="neutral-structural-retention";partitioned(true,false);t::phase="actual-NNI-to-SPR-phase-and-expanded-public-limits";phase();
 t::phase="explicit-u64-seed-cold-controls";same_seed_cold();::puts("App376 ORIGINAL numerical PASS");}
