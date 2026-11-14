#include "wire.hpp"
#include "continued_extension.hpp"

namespace t=app385;
namespace i=app385_integration;
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;

namespace {
void fresh_ordinary_file(const char* file,const rs_fold& carrier,const t::literal& original){
 memory_budget memory{64*t::mib};{
  graph ordinary{};t::graph_for(ordinary,memory,t::snapshot(carrier),original.input);
  native_save_metrics saved{};error e{};A385(save_native(ordinary,file,memory,e,saved));
 }A385(!memory.current());
}

void restore_process(const char* archive,const char* expected_file){
 t::phase="new-process-normal-owned-restore";
 i::choices expected{};auto saved=i::load_manifest(expected_file,expected);t::literal original{saved.neutral!=0};
 t::roles memory{};rs_local_domain owner{};const auto extra=i::restore(owner,archive,memory);
 uint64_t actual_domain[22]{},actual_history[19]{},actual_trials[5]{};
 i::domain_cells(t::inspect(owner),actual_domain);saved.domain[18]=t::add(saved.domain[18],extra);
 A385(!::memcmp(saved.domain,actual_domain,sizeof actual_domain));
 i::summary_cells(t::summary(owner),actual_history);A385(!::memcmp(saved.enrichment,actual_history,sizeof actual_history));
 i::trial_cells(i::trials(owner),actual_trials);A385(!::memcmp(saved.trials,actual_trials,sizeof actual_trials));
 rs_local_query_summary queries{};error e{};A385(owner.inspect_query(queries,e));
 uint64_t actual_query[27]{};i::query_cells(queries,actual_query);A385(!::memcmp(actual_query,saved.query,sizeof actual_query));
 i::choices restored{};i::capture(owner,original,restored);i::same(expected,restored);
 const auto minimum=i::verify_choices(restored,original,&owner);const auto* carrier=owner.carrier_view(e);A385(carrier);
 const auto truth=t::verify(*carrier,original);A385(truth.total==t::inspect(owner).score&&truth.ua==t::inspect(owner).ua&&minimum<=truth.total);
 // A fresh process and wider request cannot refill the actually exhausted
 // saved policy; paid validation refusals consume their real admitted rounds.
 memory_budget source_memory{64*t::mib};{
  graph matching{};t::graph_for(matching,source_memory,t::snapshot(*carrier),original.input);
  const auto before=t::inspect(owner);const auto history=t::summary(owner);auto wider=t::limits();wider.cumulative.max_rounds=16;
  A385(history.bound&&history.attempts==i::held_rounds&&history.policy.max_rounds==i::held_rounds);i::enrichment_available(before,history,wider,false);
  rs_local_enrichment_metrics refused{};
  A385(!owner.enrich_ordinary_part(t::basis(owner),matching,restored.ordinal[0],wider,refused,e)&&!refused.attempted&&!refused.published&&!refused.work);
  i::same_domain(before,t::inspect(owner));i::same(history,t::summary(owner));
 }A385(!source_memory.current());owner.reset();A385(memory.empty());
 ::puts("App385 Original new-process normal owned restore PASS exact_choices original_observations paid_W_P_J_RNG history finite_policy");
}

void native_owned(const char* executable,const char* directory,bool neutral){
 t::phase=neutral?"native-neutral-two-part-equal-row-growth":"native-strict-two-part-growth-adopt-refresh";
 t::fixture source{neutral};t::roles memory{};rs_local_domain owner{};error e{};rs_local_domain_metrics created{};
 A385(t::admitted(t::initialize(owner,source,memory,created,e),e,"native initialize")&&created.ready&&created.ports==2);
 const auto initial=t::verify(source.carrier,source.source);A385(created.score==initial.total&&created.ua==initial.ua);
 i::choices old{};i::capture(owner,source.source,old);A385(old.count[0]==1&&old.count[1]==1);
 i::verify_choices(old,source.source,&owner);
 memory_budget ordinary_memory{64*t::mib};{
  graph ordinary{};t::graph_for(ordinary,ordinary_memory,source.source);
  for(unsigned call=0;call<4;++call){
   const unsigned selected=call%2;const auto before=t::inspect(owner);const auto before_history=t::summary(owner);const auto before_trials=i::trials(owner);
   i::choices prior{};i::capture(owner,source.source,prior);rs_local_enrichment_metrics enriched{};
   A385(t::admitted(owner.enrich_ordinary_part(t::basis(owner),ordinary,prior.ordinal[selected],i::finite(),enriched,e),e,"native enrich"));
   const auto after=t::inspect(owner);i::accounting(before,after,enriched,before_trials,i::trials(owner));
   A385(enriched.summary.attempts==before_history.attempts+1&&enriched.summary.finished==before_history.finished+1&&enriched.summary.failures==before_history.failures);
   i::choices current{};i::capture(owner,source.source,current);i::subset(prior,current);i::subset(old,current);
   A385(current.count[1-selected]==prior.count[1-selected]);
   if(call<2)A385(enriched.published&&current.count[selected]>prior.count[selected]);
   const auto minimum=i::verify_choices(current,source.source,&owner);A385(minimum<=initial.total);
   A385(!memory.context.current()&&!memory.local.current()&&!memory.scratch.current());
  }
  i::choices grown{};i::capture(owner,source.source,grown);A385(grown.count[0]>=2&&grown.count[1]>=2);
  const auto independent_minimum=i::verify_choices(grown,source.source,&owner);
  const auto before_query=t::inspect(owner);rs_local_query_metrics query{};
  A385(owner.query_and_adopt(t::basis(owner),t::query_limits(),query,e)!=rs_scaffold_outcome::unavailable&&query.finished&&query.summary.last.verified);
  const auto after_query=t::inspect(owner);A385(after_query.score==independent_minimum&&after_query.moves==before_query.moves&&after_query.next_rng==before_query.next_rng);
  if(neutral)A385(!query.adopted&&after_query.score==before_query.score);
  else A385(query.adopted&&after_query.score<before_query.score&&query.winner.completed&&query.winner.score==after_query.score);
  i::choices adopted{};i::capture(owner,source.source,adopted);i::subset(grown,adopted);i::subset(old,adopted);i::verify_choices(adopted,source.source,&owner);
  const auto* carrier=owner.carrier_view(e);A385(carrier);const auto truth=t::verify(*carrier,source.source);A385(truth.total==after_query.score&&truth.ua==after_query.ua);
  if(!neutral){
   const auto before=t::inspect(owner);const auto history=t::summary(owner);const auto before_trials=i::trials(owner);rs_local_enrichment_metrics refused{};
   const auto limits=i::finite();i::enrichment_available(before,history,limits);
   A385(!owner.enrich_ordinary_part(t::basis(owner),ordinary,adopted.ordinal[0],limits,refused,e));
   i::paid_refusal(before,t::inspect(owner),history,t::summary(owner),before_trials,i::trials(owner),refused,limits,adopted.ordinal[0],e,i::stale_ordinary_mismatch);
   i::choices unchanged{};i::capture(owner,source.source,unchanged);i::same(adopted,unchanged);
  }
  // Conversion is explicit test transport, never an implicit enrichment bridge.
  memory_budget fresh_memory{64*t::mib};{
   graph matching{};t::graph_for(matching,fresh_memory,t::snapshot(*carrier),source.source.input);
   const auto before=t::inspect(owner);const auto before_history=t::summary(owner);const auto old_trials=i::trials(owner);rs_local_enrichment_metrics enriched{};i::enrichment_available(before,before_history,i::finite());
   A385(t::admitted(owner.enrich_ordinary_part(t::basis(owner),matching,adopted.ordinal[0],i::finite(),enriched,e),e,"native fresh matching ordinary"));
   i::accounting(before,t::inspect(owner),enriched,old_trials,i::trials(owner));A385(enriched.summary.attempts==t::add(before_history.attempts,1));
   i::choices refreshed{};i::capture(owner,source.source,refreshed);i::subset(adopted,refreshed);i::verify_choices(refreshed,source.source,&owner);
   // Finish this same finite history using explicit matching input. These are
   // real additional calls, rather than synthetic increments or a new policy.
   while(t::summary(owner).attempts<i::held_rounds){
    const auto prior=t::inspect(owner);const auto paid=t::summary(owner);const auto prior_J=i::trials(owner);i::choices prior_choices{};i::capture(owner,source.source,prior_choices);i::enrichment_available(prior,paid,i::finite());rs_local_enrichment_metrics extra{};
    A385(owner.enrich_ordinary_part(t::basis(owner),matching,prior_choices.ordinal[1],i::finite(),extra,e));i::accounting(prior,t::inspect(owner),extra,prior_J,i::trials(owner));A385(extra.summary.attempts==t::add(paid.attempts,1));i::choices next{};i::capture(owner,source.source,next);i::subset(prior_choices,next);i::subset(adopted,next);i::verify_choices(next,source.source,&owner);
   }A385(t::summary(owner).attempts==i::held_rounds);
  }A385(!fresh_memory.current());
 }
 A385(!ordinary_memory.current());t::retire(source.carrier);
 i::choices final_choices{};i::capture(owner,source.source,final_choices);i::subset(old,final_choices);i::verify_choices(final_choices,source.source,&owner);
 char archive[1024]{},manifest[1024]{};t::path(archive,directory,neutral?"App385-native-neutral.l3":"App385-native-strict.l3");t::path(manifest,directory,neutral?"App385-native-neutral.expect":"App385-native-strict.expect");
 i::checkpoint(owner,archive,memory);i::save_manifest(manifest,i::expected(owner,neutral),final_choices);
 app385_wire::roundtrip_and_legacy(directory,archive,owner,source.source,final_choices);
 // Exec, not only fork: no live owner, source pointer, guard or cache survives.
 i::new_process(executable,archive,manifest);
 const auto saved=t::inspect(owner);const auto history=t::summary(owner);const auto paid_trials=i::trials(owner);owner.reset();A385(memory.empty()&&!source.backing.current());
 t::roles restored_memory{};rs_local_domain restored{};const auto extra=i::restore(restored,archive,restored_memory);auto expected=saved;expected.allowances.persistence_spent=t::add(expected.allowances.persistence_spent,extra);
 i::same_domain(expected,t::inspect(restored));i::same(history,t::summary(restored));i::same(paid_trials,i::trials(restored));
 i::choices restored_choices{};i::capture(restored,source.source,restored_choices);i::same(final_choices,restored_choices);i::verify_choices(restored_choices,source.source,&restored);
 restored.reset();A385(restored_memory.empty()&&::unlink(archive)==0&&::unlink(manifest)==0);
}

void workspace_owned(const char* directory,bool neutral){
 t::phase=neutral?"workspace-neutral-two-part-exact-language":"workspace-strict-adoption-explicit-refresh";
 t::fixture source{neutral};char ordinary_file[1024]{},fresh_file[1024]{},archive[1024]{},bootstrap_file[1024]{};
 t::path(ordinary_file,directory,neutral?"App385-workspace-neutral.pb":"App385-workspace-strict.pb");t::path(fresh_file,directory,neutral?"App385-workspace-neutral-fresh.pb":"App385-workspace-strict-fresh.pb");t::path(archive,directory,neutral?"App385-workspace-neutral.l3":"App385-workspace-strict.l3");t::path(bootstrap_file,directory,neutral?"App385-workspace-neutral-bootstrap.l3":"App385-workspace-strict-bootstrap.l3");t::write_native(ordinary_file,source.source);
 // The workspace fresh-experiment facade has no genuine-protection argument.
 // A normal owned checkpoint carries the exact protected native owner into
 // the actual workspace enrichment/query/checkpoint facade instead.
 rs_local_domain_metrics bootstrap_state{};
 {t::roles memory{};rs_local_domain seed{};error e{};rs_local_domain_metrics created{};A385(t::initialize(seed,source,memory,created,e));i::checkpoint(seed,bootstrap_file,memory);bootstrap_state=t::inspect(seed);seed.reset();A385(memory.empty());}
 memory_budget main_memory{512*t::mib};{
  workspace w{main_memory,t::options()};error e{};object_handle ordinary{};rs_fold_handle source_fold{};resident_rs_fold_report folded{};
  A385(w.load("ordinary385",ordinary_file,ordinary,e)&&w.create_rs_fold("source385",ordinary,rs_normalization::input_order_left_comb,{t::work},source_fold,folded,e));
  rs_local_domain_handle owner{};resident_rs_local_persistence_report created{};uint64_t bootstrap_extra{};
  A385(t::admitted(w.restore_rs_local_domain("owner385",bootstrap_file,t::persistence(),bootstrap_extra,owner,created,e),e,"workspace protected bootstrap restore")&&created.persistence.restored);
  auto bootstrap_expected=bootstrap_state;bootstrap_expected.allowances.persistence_spent=t::add(bootstrap_expected.allowances.persistence_spent,bootstrap_extra);i::same_domain(bootstrap_expected,i::inspect(w,owner));
  i::choices original{};i::capture(w,owner,source.source,original);A385(original.count[0]==1&&original.count[1]==1);
  for(unsigned call=0;call<4;++call){
   const unsigned selected=call%2;const auto before=i::inspect(w,owner);const auto history=i::summary(w,owner);const auto old_trials=i::trials(w,owner);
   i::choices old{};i::capture(w,owner,source.source,old);resident_rs_local_enrichment_report enriched{};
   A385(t::admitted(w.enrich_rs_local_domain(owner,ordinary,before.revision,old.ordinal[selected],i::finite(),enriched,e),e,"workspace enrich"));
   i::accounting(before,i::inspect(w,owner),enriched.enrichment,old_trials,i::trials(w,owner));A385(enriched.enrichment.summary.attempts==history.attempts+1);
   i::choices current{};i::capture(w,owner,source.source,current);i::subset(old,current);i::subset(original,current);A385(current.count[1-selected]==old.count[1-selected]);
   if(call<2)A385(enriched.enrichment.published&&current.count[selected]>old.count[selected]);
   i::verify_choices(current,source.source);
  }
  i::choices grown{};i::capture(w,owner,source.source,grown);A385(grown.count[0]>=2&&grown.count[1]>=2);
  const auto independent_minimum=i::verify_choices(grown,source.source);
  const auto before_query=i::inspect(w,owner);resident_rs_local_query_report query{};
  A385(w.query_rs_local_domain(owner,before_query.revision,t::query_limits(),query,e)!=rs_scaffold_outcome::unavailable&&query.query.finished&&query.query.summary.last.verified);
  const auto after_query=i::inspect(w,owner);A385(after_query.score==independent_minimum);if(neutral)A385(!query.query.adopted&&after_query.score==before_query.score);else A385(query.query.adopted&&after_query.score<before_query.score);
  i::choices adopted{};i::capture(w,owner,source.source,adopted);i::subset(grown,adopted);i::subset(original,adopted);
  i::verify_choices(adopted,source.source);
  if(!neutral){
   const auto before=i::inspect(w,owner);const auto history=i::summary(w,owner);const auto prior_J=i::trials(w,owner);const auto limits=i::finite();i::enrichment_available(before,history,limits);resident_rs_local_enrichment_report refused{};
   A385(!w.enrich_rs_local_domain(owner,ordinary,before.revision,adopted.ordinal[0],limits,refused,e));
   i::paid_refusal(before,i::inspect(w,owner),history,i::summary(w,owner),prior_J,i::trials(w,owner),refused.enrichment,limits,adopted.ordinal[0],e,i::stale_ordinary_mismatch);i::choices unchanged{};i::capture(w,owner,source.source,unchanged);i::same(adopted,unchanged);
  }
  rs_fold_handle adopted_fold{};resident_rs_local_domain_report materialized{};
  A385(w.finish_rs_local_domain("adopted385",owner,adopted_fold,materialized,e));
  // Whole scalar verification uses the public original masks and outside
  // structure; there is no dependency on workspace provenance counters.
  const auto actual_tree=t::snapshot(i::view(w,adopted_fold));const auto actual=t::verify(i::view(w,adopted_fold),source.source);
  A385(actual.total==after_query.score&&actual.ua==after_query.ua);
  for(unsigned p=0;p<2;++p)t::find(actual_tree,t::members(source.source.whole,source.source.part_roots[p]));
  fresh_ordinary_file(fresh_file,i::view(w,adopted_fold),source.source);object_handle matching{};A385(w.load("matching385",fresh_file,matching,e));
  const auto before_fresh=i::inspect(w,owner);const auto before_fresh_history=i::summary(w,owner);const auto old_trials=i::trials(w,owner);resident_rs_local_enrichment_report fresh{};i::enrichment_available(before_fresh,before_fresh_history,i::finite());
  A385(t::admitted(w.enrich_rs_local_domain(owner,matching,before_fresh.revision,adopted.ordinal[0],i::finite(),fresh,e),e,"workspace fresh ordinary"));i::accounting(before_fresh,i::inspect(w,owner),fresh.enrichment,old_trials,i::trials(w,owner));A385(fresh.enrichment.summary.attempts==t::add(before_fresh_history.attempts,1));
  while(i::summary(w,owner).attempts<i::held_rounds){
   const auto prior=i::inspect(w,owner);const auto paid=i::summary(w,owner);const auto prior_J=i::trials(w,owner);i::choices prior_choices{};i::capture(w,owner,source.source,prior_choices);i::enrichment_available(prior,paid,i::finite());resident_rs_local_enrichment_report extra{};
   A385(w.enrich_rs_local_domain(owner,matching,prior.revision,prior_choices.ordinal[1],i::finite(),extra,e));i::accounting(prior,i::inspect(w,owner),extra.enrichment,prior_J,i::trials(w,owner));A385(extra.enrichment.summary.attempts==t::add(paid.attempts,1));i::choices next{};i::capture(w,owner,source.source,next);i::subset(prior_choices,next);i::subset(adopted,next);i::verify_choices(next,source.source);
  }A385(i::summary(w,owner).attempts==i::held_rounds);
  A385(w.drop_graph(matching,e)&&w.drop_graph(ordinary,e)&&w.drop_rs_fold(source_fold,e)&&w.drop_rs_fold(adopted_fold,e));
  i::choices final_choices{};i::capture(w,owner,source.source,final_choices);i::subset(adopted,final_choices);i::subset(original,final_choices);
  resident_rs_local_persistence_report checkpoint{};A385(w.checkpoint_rs_local_domain(owner,archive,t::persistence(),checkpoint,e)&&checkpoint.persistence.published);
  const auto saved=i::inspect(w,owner);const auto saved_history=i::summary(w,owner);const auto saved_trials=i::trials(w,owner);A385(w.drop_rs_local_domain(owner,e));
  uint64_t extra{};rs_local_domain_handle restored{};resident_rs_local_persistence_report imported{};
  A385(w.restore_rs_local_domain("restored385",archive,t::persistence(),extra,restored,imported,e)&&imported.persistence.restored&&extra==imported.persistence.work);
  auto expected=saved;expected.allowances.persistence_spent=t::add(expected.allowances.persistence_spent,extra);i::same_domain(expected,i::inspect(w,restored));i::same(saved_history,i::summary(w,restored));i::same(saved_trials,i::trials(w,restored));
  i::choices restored_choices{};i::capture(w,restored,source.source,restored_choices);i::same(final_choices,restored_choices);
  i::verify_choices(restored_choices,source.source);
  object_handle restored_matching{};A385(w.load("restored_matching385",fresh_file,restored_matching,e));const auto before_limit=i::inspect(w,restored);const auto held=i::summary(w,restored);const auto held_J=i::trials(w,restored);auto wider=i::finite();wider.cumulative.max_rounds=16;i::enrichment_available(before_limit,held,wider,false);resident_rs_local_enrichment_report refused{};
  A385(held.attempts==i::held_rounds&&held.policy.max_rounds==i::held_rounds&&!w.enrich_rs_local_domain(restored,restored_matching,before_limit.revision,restored_choices.ordinal[0],wider,refused,e)&&!refused.enrichment.attempted&&!refused.enrichment.published&&!refused.enrichment.work);i::same_domain(before_limit,i::inspect(w,restored));i::same(held,i::summary(w,restored));i::same(held_J,i::trials(w,restored));A385(w.drop_graph(restored_matching,e));
  rs_fold_handle final{};A385(w.finish_rs_local_domain("final385",restored,final,materialized,e)&&w.drop_rs_local_domain(restored,e));
  const auto truth=t::verify(i::view(w,final),source.source);A385(truth.total==saved.score&&truth.ua==saved.ua&&w.drop_rs_fold(final,e));
  workspace_snapshot empty{};A385(w.list_objects(empty,e)&&!empty.has_local_domain&&!empty.graph_count&&!empty.fold_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes);
 }A385(!main_memory.current()&&::unlink(ordinary_file)==0&&::unlink(fresh_file)==0&&::unlink(archive)==0&&::unlink(bootstrap_file)==0);
}
} // namespace

int main(int argc,char** argv){
 if(argc==3&&!::strcmp(argv[1],"--continued")){app385_continued::run(argv[2]);return 0;}
 if(argc==4&&!::strcmp(argv[1],"--restore")){restore_process(argv[2],argv[3]);return 0;}
 A385(argc==2);native_owned(argv[0],argv[1],false);native_owned(argv[0],argv[1],true);workspace_owned(argv[1],false);workspace_owned(argv[1],true);
 ::puts("App385 Original integration PASS native_workspace two_proper_disjoint_mandatory_parts both_parts_repeated exact_structural_growth equal_row_neutral_diversity strict_query_adoption stale_ordinary_refusal explicit_fresh_graph old_choices_survive_rebase normal_owned_new_process_restore finite_history");
}
