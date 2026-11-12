#include "fixture.hpp"
namespace t=large377;using namespace ogi_phylo;
namespace {
void cold(const rs_local_domain& d,uint64_t seed){const auto m=t::inspect(d);const auto p=t::prepared(d);rs_local_query_summary q{};rs_local_refinement_summary old{};error e{};
 L377(m.ready&&!m.loci&&!m.moves&&!m.starts&&!m.adoptions&&m.next_rng==seed&&!m.attempt.present);
 L377(!p.open&&!p.summary.attempts&&!p.summary.work&&!p.summary.candidates_scored&&!p.summary.seed_evaluations);
 L377(d.inspect_query(q,e)&&!q.attempts&&!q.work&&d.inspect_refinement(old,e)&&!old.attempts&&!old.work);}
void policy(const t::fixture& f){rs_locus_trajectory_limits large{},moderate{},saved{};rs_local_experiment_geometry geometry{};error e{};
 L377(rs_large_locus_policy(1,t::calls(),large,e)&&rs_moderate_locus_policy(1,t::calls(),moderate,e));
 L377(large.experiment==rs_locus_experiment_kind::large&&large.domain==rs_locus_search_domain::whole_locus&&large.endpoint_storage==rs_locus_endpoint_storage::owned_local&&large.whole.min_leaves==301&&large.whole.max_leaves==1300&&large.search.local.max_nodes==100000&&large.search.local.kernel.tile_classes==64);
 L377(moderate.experiment==rs_locus_experiment_kind::moderate&&moderate.whole.min_leaves==101&&moderate.whole.max_leaves==300);
 const rs_local_refinement_limits old{};L377(old.retain==2&&old.max_spr_escapes==3&&old.max_neighborhoods==64&&old.max_trials==12672320);
 L377(f.owner.inspect_policy(saved,geometry,e)&&saved.experiment==large.experiment&&saved.whole.min_leaves==301&&saved.whole.max_leaves==1300&&saved.search.local.kernel.work.max_work==t::work&&saved.search.local.cut_batch>=1&&saved.search.local.cut_batch<=8);
 L377(geometry.local_nodes==2599&&geometry.raw_moves==6754801&&geometry.raw_moves==t::mul(geometry.local_nodes,geometry.local_nodes));
 const auto m=t::inspect(f.owner);L377(m.leaves==303&&m.ports==2&&m.classes==3&&m.allowances.work_limit==1200000000000ULL&&m.allowances.persistence_limit==1300000000000ULL&&m.allowances.work_spent>t::carried_w&&m.allowances.persistence_spent>=t::carried_p);
 ::printf("App377 ORIGINAL declared large geometry nodes=%llu conservative_raw=%llu actual_carrier_nodes=605 acquisition_band=301..1300 prepared_part=101 carried_W=%llu carried_P=%llu\n",(unsigned long long)geometry.local_nodes,(unsigned long long)geometry.raw_moves,(unsigned long long)t::carried_w,(unsigned long long)t::carried_p);
}
void closed_cost(const rs_local_domain_metrics& before,const rs_local_prepared_summary& history,const rs_local_prepared_metrics& m,const t::fixture& f){const auto after=t::inspect(f.owner);t::closed::epoch(before,after);
 L377(m.work==after.allowances.work_spent-before.allowances.work_spent&&m.work<=t::work&&after.allowances.work_spent<=after.allowances.work_limit&&m.summary.attempts==history.attempts+1&&m.summary.work==t::add(history.work,m.work));
 L377(m.summary.candidates_scored==t::add(history.candidates_scored,m.candidates_scored)&&m.summary.seed_evaluations==t::add(history.seed_evaluations,m.seed_evaluations));
 L377(m.retained<=16&&m.round.completed&&m.final.completed);if(m.adopted)L377(m.winner.completed&&after.score<before.score);else L377(after.score==before.score&&after.ua==before.ua);
 for(unsigned i=0;i<m.starts&&i<8;++i)L377(m.start[i].selected_endpoints<=2);
 L377(!f.memory.context.current()&&!f.memory.scratch.current());}
void adopt_refresh_lifetime(){t::literal_controls();t::fixture f{};policy(f);cold(f.owner,41);const auto before=t::inspect(f.owner);const auto history=t::prepared(f.owner).summary;const auto old_basis=t::basis(f.owner);f.retire();
 const auto adopted=t::run_current(f);closed_cost(before,history,adopted,f);const auto adopted_language=t::language(f.owner);L377(adopted_language.count>=2&&adopted_language.count<=adopted.retained+1);
 rs_local_prepared_start starts[8]{{},{rs_local_refinement_seed_kind::independent,0,0},{rs_local_refinement_seed_kind::perturbed,11,1},{rs_local_refinement_seed_kind::independent,UINT64_MAX,0},{rs_local_refinement_seed_kind::perturbed,29,2},{rs_local_refinement_seed_kind::independent,37,0},{rs_local_refinement_seed_kind::perturbed,41,3},{}};
 const auto current=t::inspect(f.owner);const auto prior=t::prepared(f.owner).summary;const auto prepared=t::begin(f,starts,8);L377(prepared.preparation_work&&prepared.starts==8);
 rs_local_prepared_metrics stale{};error e{};L377(f.owner.advance_prepared_refinement(old_basis,1,t::calls(),stale,e)==rs_local_refinement_outcome::unavailable&&stale.stale&&stale.work==prepared.work);
 const auto b=t::basis(f.owner);const auto prefix=t::drive(f,b,1);L377(prefix.retained&&prefix.retained<=16&&prefix.starts_started<=8&&prefix.starts_completed<=prefix.starts_started);
 // A bounded terminal prefix is publishable; it is not relabelled completed.
 if(!prefix.completed)L377(t::closed::numerical_terminal(prefix));
 const auto refreshed=t::publish(f,b);closed_cost(current,prior,refreshed,f);L377(!refreshed.adopted&&t::verify(f).total==10&&t::verify(f).ua==3);const auto refreshed_language=t::language(f.owner);L377(refreshed_language.count>=adopted_language.count&&refreshed_language.count<=17);
 rs_chart_session_limits query{};query.family.kernel=t::calls();rs_local_query_metrics combined{};const auto query_before=t::inspect(f.owner);L377(f.owner.query_and_adopt(t::basis(f.owner),query,combined,e)!=rs_scaffold_outcome::unavailable&&combined.finished&&!combined.adopted);
 const auto query_after=t::inspect(f.owner);L377(combined.work==query_after.allowances.work_spent-query_before.allowances.work_spent&&query_after.score==10&&query_after.ua==3&&t::prepared(f.owner).summary.attempts==refreshed.summary.attempts);t::verify(f);
 // Cold refresh after query has no old numerical plane or seed evaluation.
 const rs_local_prepared_start current_start{};const auto reopened=t::begin(f,&current_start,1);L377(reopened.preparation_work&&!reopened.seed_evaluations&&!reopened.candidates_scored);t::discard(f);
 const auto paid=t::inspect(f.owner).allowances;rs_fold output{};rs_local_domain_metrics finished{};L377(f.owner.finish(output,finished,e));f.owner.reset();L377(t::verify_fold(output).total==10&&t::verify_fold(output).ua==3);
 t::roles next_roles{};rs_local_domain next{};rs_local_domain_metrics initialized{};L377(t::initialize_new(next,output,f.source,next_roles,917,{t::ceiling,paid.work_spent,t::ceiling,paid.persistence_spent},initialized,e));
 cold(next,917);L377(initialized.allowances.work_spent>paid.work_spent&&initialized.allowances.persistence_spent>=paid.persistence_spent&&initialized.score==10&&initialized.ua==3);
 t::b::retire(output);L377(t::verify(next).total==10);next.reset();L377(next_roles.empty()&&f.memory.empty()&&!f.backing.current());
 ::printf("App377 ORIGINAL actual adopt TOTAL17->10 UA3 refresh_starts=%llu/%llu retained=%llu declared_cap16 displayed_words=%zu cold_history_zero paid_prefix_preserved\n",(unsigned long long)prefix.starts_started,(unsigned long long)prefix.starts,(unsigned long long)refreshed.retained,refreshed_language.count);
}
void refused_profile_and_cancel(){t::fixture f{};error e{};const auto* carrier=f.owner.carrier_view(e);L377(carrier);t::roles rejected_roles{};rs_local_domain rejected{};rs_local_domain_metrics m{};
 L377(!t::initialize_new(rejected,*carrier,f.source,rejected_roles,1,{t::ceiling+1,t::carried_w,t::ceiling,t::carried_p},m,e));L377(!rejected.carrier_view(e));rejected.reset();L377(rejected_roles.empty());
 const auto before=t::inspect(f.owner);const rs_local_prepared_start start{};t::begin(f,&start,1);const auto b=t::basis(f.owner);rs_local_prepared_metrics prefix{};L377(f.owner.advance_prepared_refinement(b,1,t::calls(),prefix,e)!=rs_local_refinement_outcome::unavailable&&prefix.retained);
 ogi::stop_source stop{};L377(stop.request_stop());rs_local_prepared_metrics cancelled{};L377(f.owner.advance_prepared_refinement(b,1,t::calls(),cancelled,e,stop.get_token())==rs_local_refinement_outcome::unavailable&&cancelled.cancelled&&!cancelled.open&&!cancelled.published&&!cancelled.adopted);
 const auto after=t::inspect(f.owner);L377(after.score==before.score&&after.ua==before.ua&&after.revision==before.revision&&after.allowances.work_spent>=before.allowances.work_spent+prefix.work&&t::verify(f).total==17);
 L377(!f.memory.context.current()&&!f.memory.scratch.current());const auto recovery=t::run_current(f);L377(recovery.adopted&&recovery.summary.attempts==cancelled.summary.attempts+1);
}
void provider_refusal_recovery(){t::fixture f{};f.retire();const auto before=t::inspect(f.owner);const auto held=f.memory.context.limit()-f.memory.context.current();error e{};L377(f.memory.context.charge(held,e));
 const rs_local_prepared_start start{};rs_local_prepared_metrics refused{};const auto ok=f.owner.begin_prepared_refinement(t::basis(f.owner),t::port(f.owner,f.part),&start,1,t::limits(),refused,e);f.memory.context.uncharge(held);
 L377(!ok&&!refused.open&&!refused.published&&!refused.adopted&&!f.memory.context.current()&&!f.memory.scratch.current());const auto after=t::inspect(f.owner);L377(after.revision==before.revision&&after.score==17&&after.ua==3&&after.allowances.work_spent>=before.allowances.work_spent&&t::verify(f).total==17);
 const auto recovered=t::run_current(f);L377(recovered.adopted&&t::verify(f).total==10);}
}
int main(){t::phase="large-policy-literal-adopt-refresh-carried-costs-cold-lifetime";adopt_refresh_lifetime();t::phase="profile-refusal-cancel-owned-prefix-recovery";refused_profile_and_cancel();t::phase="context-provider-refusal-recovery";provider_refusal_recovery();::puts("App377 ORIGINAL native PASS");}
