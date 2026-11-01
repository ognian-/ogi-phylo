#include "rs_sampled_search_fixture.hpp"
#include <unistd.h>

namespace {
bool count_mallocs{};
uint64_t malloc_calls{},stop_at_malloc{},allocation_stop_requests{};
ogi::stop_source* allocation_stop{};
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes) {
  if(count_mallocs) {
    ++malloc_calls;
    if(stop_at_malloc&&malloc_calls==stop_at_malloc) {
      // Stop callbacks may themselves allocate: disarm before requesting it.
      count_mallocs=false;auto* target=allocation_stop;
      if(target){++allocation_stop_requests;(void)target->request_stop();}
    }
  }
  return __real_malloc(bytes);
}

namespace {
namespace s=rs_sampled_search_test;
namespace q=rs_part_bank_continuation_test;
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t mib=t::mib,none=t::none;
#define CHECK(x) SEARCH_CHECK(x)
uint64_t search_calls{},actual_locus_attempts{},actual_completed_rounds{},public_round_controls{},explicit_scores{},owned_checkpoints{},public_shares{},same_backing_unions{};

l::rs_sampled_search_outcome search(l::workspace& workspace,const char* name,l::rs_fold_handle source,uint64_t seed,
    uint64_t rounds,uint64_t draws,uint64_t min,uint64_t max,rs_part_joint_limits limits,l::rs_fold_handle& result,
    l::resident_rs_sampled_search_report& report,error& err) {
  ++search_calls;const auto outcome=workspace.create_rs_sampled_search(name,source,seed,rounds,draws,min,max,limits,result,report,err);
  actual_locus_attempts+=report.rounds_attempted;actual_completed_rounds+=report.rounds_completed;return outcome;
}
void same_handle(l::rs_fold_handle a,l::rs_fold_handle b) {
  CHECK(a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner);
}
void verify(l::workspace& workspace,l::rs_fold_handle result,const t::literal& expected,const t::data& observations) {
  error err{};const auto* view=workspace.rs_fold_view(result,err);CHECK(view);
  q::same_ids(t::read(*view),expected);t::observations(*view,observations,18);
  const auto objective=t::score(expected,observations);l::resident_rs_score_report report{};++explicit_scores;
  CHECK(workspace.rs_score(result,{},report,err)&&report.scoring.completed&&
    report.scoring.score==objective.total&&report.scoring.ua_score==objective.ua);
}
void full_step(const l::rs_sampled_search_step& actual,const s::step& expected,const t::data& observations,bool bnb) {
  const auto& selection=actual.selection;const auto& model=expected.family;
  CHECK(selection.prepared&&selection.completed&&selection.selected&&!selection.no_eligible&&!selection.cancelled&&
    selection.eligible_loci==expected.eligible.count&&selection.selected_ordinal==expected.selected_ordinal&&
    selection.selected_cut==expected.selected_cut&&selection.part_leaves==t::population(expected.anchor)&&
    selection.initial_rng_state==expected.initial_rng_state&&selection.final_rng_state==expected.selection_final_rng_state&&
    selection.rng_draws==expected.selection_rng_draws&&selection.classes==s::classes(observations)&&selection.sites==8&&selection.logical_leaves==18);
  CHECK(selection.child_leaves[0]==t::population(t::members(expected.current,expected.current.left[expected.selected_cut]))&&
    selection.child_leaves[1]==t::population(t::members(expected.current,expected.current.right[expected.selected_cut])));
  CHECK(actual.completed&&!actual.no_eligible&&!actual.no_eligible_proposals&&!actual.cancelled&&
    actual.initial_rng_state==expected.initial_rng_state&&actual.final_rng_state==model.final_rng_state&&
    actual.rng_draws==expected.selection_rng_draws+model.rng_draws&&
    actual.before_score==model.baseline.total&&actual.before_ua_score==model.baseline.ua&&
    actual.score==model.best.total&&actual.ua_score==model.best.ua&&actual.adopted==model.adopted&&actual.context_rebuilt==model.adopted&&
    actual.derivations==model.derivations&&actual.selected_partition==0&&actual.selected_derivation==model.selected&&
    actual.bank_version==model.after.donor_count+1&&actual.donor_count==model.after.donor_count&&
    actual.proposals_completed==model.proposal_count&&actual.proposals_retained==model.retained&&actual.duplicates==model.duplicates);
  CHECK(actual.candidates_scored+actual.covered_derivations==model.derivations&&
    (bnb||(actual.candidates_scored==model.derivations&&!actual.covered_derivations)));
  for(unsigned i=0;i<model.proposal_count;++i) {
    const auto& row=actual.proposals[i];const auto& predicted=model.proposals[i];
    CHECK(row.slot==predicted.slot&&row.ordinal==predicted.ordinal&&row.cut==predicted.chosen.cut&&row.target==predicted.chosen.target&&
      row.initial_rng_state==predicted.initial_rng_state&&row.final_rng_state==predicted.final_rng_state&&row.rng_draws==predicted.rng_draws&&
      row.score==predicted.value.total&&row.ua_score==predicted.value.ua&&row.retained==predicted.retained);
  }
  CHECK(actual.work==actual.selection_work+actual.binding_work+actual.preparation_work+actual.round_work+actual.control_work&&
    actual.selection_work==selection.work&&actual.preparation_work&&actual.round_work);
}
void full_report(const l::resident_rs_sampled_search_report& actual,const s::trajectory& model,const t::data& observations,
    unsigned rounds,bool bnb) {
  CHECK(rounds&&rounds<=2);const auto initial=t::score(model.rows[0].current,observations);
  const auto& last=model.rows[rounds-1].family;
  CHECK(actual.outcome==l::rs_sampled_search_outcome::retained_incomplete&&actual.stop==l::rs_sampled_search_stop::round_limit&&
    actual.status==rs_status::incomplete&&actual.attempted&&actual.retained&&actual.published&&!actual.checkpoint_is_initial&&!actual.cancelled&&
    actual.rounds_attempted==rounds&&actual.rounds_completed==rounds&&actual.local_banks_retired==rounds&&
    actual.seed==model.seed&&actual.initial_rng_state==model.seed&&actual.committed_rng_state==last.final_rng_state&&
    actual.attempted_rng_state==last.final_rng_state&&actual.seed_verification.completed&&
    actual.seed_verification.score==initial.total&&actual.seed_verification.ua_score==initial.ua&&
    actual.checkpoint_verification.completed&&actual.checkpoint_verification.score==last.best.total&&actual.checkpoint_verification.ua_score==last.best.ua);
  uint64_t rng{},improvements{},selection{},binding{},preparation{},round{},control{},rows{};
  for(unsigned i=0;i<rounds;++i) {
    full_step(actual.steps[i],model.rows[i],observations,bnb);const auto& step=actual.steps[i];
    rng+=step.rng_draws;improvements+=step.adopted;selection+=step.selection_work;binding+=step.binding_work;
    preparation+=step.preparation_work;round+=step.round_work;control+=step.control_work;rows+=step.proposals_completed;
  }
  CHECK(actual.rng_draws_completed==rng&&actual.rng_draws_attempted==rng&&actual.improvements==improvements&&
    actual.selection_work==selection&&actual.binding_work==binding&&actual.preparation_work==preparation&&actual.round_work==round&&
    actual.control_work>=control&&actual.trace_row_copy_bytes==rows*sizeof(l::rs_part_round_proposal)&&
    actual.work==actual.seed_work+actual.selection_work+actual.binding_work+actual.preparation_work+actual.round_work+actual.control_work&&
    actual.work<=actual.max_work);
}
void owned_file(const char* path,l::workspace& workspace,l::rs_fold_handle result,const t::literal& expected,const t::data& observations,
    storage_backend backend) {
  error err{};l::resident_rs_checkpoint_report saved{};++owned_checkpoints;
  CHECK(workspace.rs_checkpoint(result,path,{},saved,err)&&saved.completed&&saved.checkpoint.completed&&saved.checkpoint.published);
  memory_budget reload_memory{64*mib};{
    l::workspace reload{reload_memory,t::options(backend)};const auto fold=t::load(reload,"fresh",path);
    verify(reload,fold,expected,observations);CHECK(reload.drop_rs_fold(fold,err));t::empty(reload);
  }CHECK(!reload_memory.current()&&!unlink(path));
}
void completed(const char* path,const char* output,const s::trajectory& model,const t::data& observations,
    storage_backend backend,bool bnb,unsigned rounds=2) {
  t::stage="current-locus search commits verified checkpoints without public intermediate objects";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto before=t::snapshot(workspace);rs_part_joint_limits limits{};limits.bnb=bnb;limits.kernel.tile_classes=2;
    l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};
    CHECK(search(workspace,"result",source,model.seed,rounds,2,6,6,limits,result,report,err)==l::rs_sampled_search_outcome::retained_incomplete);
    full_report(report,model,observations,rounds,bnb);same_handle(report.result,result);
    const auto after=t::snapshot(workspace);CHECK(!before.has_part_bank&&!after.has_part_bank&&
      after.fold_count==before.fold_count+1&&after.graph_count==before.graph_count+1&&workspace.object_count()==2);
    const auto* original=workspace.rs_fold_view(source,err);CHECK(original);q::same_ids(t::read(*original),model.rows[0].current);
    CHECK(workspace.drop_rs_fold(source,err));verify(workspace,result,model.rows[rounds-1].family.winner,observations);
    owned_file(output,workspace,result,model.rows[rounds-1].family.winner,observations,backend);
    CHECK(workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void public_controls(const char* path,const s::trajectory& model,const t::data& observations,storage_backend backend) {
  t::stage="independently executed ordinary sampled-round controls agree with literal current domains";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};auto current=t::load(workspace,"source",path);
    const char* names[]{"control0","control1"};
    for(unsigned i=0;i<2;++i) {
      const auto& predicted=model.rows[i];l::rs_part_bank_handle bank{};l::rs_fold_handle result{};
      l::resident_rs_sampled_round_report report{};rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;
      ++public_round_controls;CHECK(workspace.create_rs_sampled_round(names[i],"control_bank",current,predicted.initial_rng_state,
        2,6,6,limits,bank,result,report,err)&&report.completed&&report.published);
      CHECK(report.selection.selected_cut==predicted.selected_cut&&report.selection.selected_ordinal==predicted.selected_ordinal&&
        report.selection.eligible_loci==predicted.eligible.count&&report.selection.final_rng_state==predicted.selection_final_rng_state);
      q::trace(report.round,predicted.family);verify(workspace,result,predicted.family.winner,observations);
      CHECK(workspace.retire_rs_part_bank(bank,err)&&workspace.drop_rs_fold(current,err));current=result;
    }
    CHECK(workspace.drop_rs_fold(current,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void consume_composed(l::workspace& workspace,l::rs_fold_handle source,l::rs_fold_handle result,const t::literal& expected,
    const t::data& observations,const char* output,storage_backend backend) {
  error err{};l::rs_fold_handle alias{},composed{};l::resident_rs_share_report shared{};l::resident_rs_union_report united{};
  ++public_shares;CHECK(workspace.share_rs_fold("seed_alias",result,alias,shared,err)&&shared.shared&&shared.published);
  ++same_backing_unions;CHECK(workspace.union_rs_folds("seed_composed",result,alias,{},composed,united,err));
  CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(result,err));
  verify(workspace,alias,expected,observations);CHECK(workspace.drop_rs_fold(alias,err));
  verify(workspace,composed,expected,observations);
  if(output)owned_file(output,workspace,composed,expected,observations,backend);
  CHECK(workspace.drop_rs_fold(composed,err));
}
void no_eligible(const char* path,const char* output,const s::trajectory& model,const t::data& observations,storage_backend backend) {
  t::stage="complete empty current band retains verified seed without RNG or a bank";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    CHECK(!t::eligible(model.rows[0].current,7,7).count);l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};
    CHECK(search(workspace,"seed",source,model.seed,2,2,7,7,{},result,report,err)==l::rs_sampled_search_outcome::no_eligible&&
      report.outcome==l::rs_sampled_search_outcome::no_eligible&&report.stop==l::rs_sampled_search_stop::no_eligible&&
      report.status==rs_status::complete&&report.retained&&report.published&&report.checkpoint_is_initial&&!report.cancelled&&
      report.rounds_attempted==1&&!report.rounds_completed&&!report.local_banks_retired&&
      report.committed_rng_state==model.seed&&report.attempted_rng_state==model.seed&&!report.rng_draws_completed&&!report.rng_draws_attempted&&
      report.steps[0].no_eligible&&!report.steps[0].completed&&report.steps[0].selection.no_eligible&&
      report.steps[0].selection.completed&&!report.steps[0].selection.rng_draws&&!report.steps[0].proposals_completed&&
      report.seed_verification.completed&&report.checkpoint_verification.completed);
    consume_composed(workspace,source,result,model.rows[0].current,observations,output,backend);t::empty(workspace);
  }CHECK(!memory.current());
}
void one_draw(const char* path,const s::trajectory& model,const t::data& observations,storage_backend backend) {
  t::stage="one configured proposal probes its exact two-display finite family";
  const auto& expected=model.rows[0];const auto& candidate=expected.family.proposals[0];
  const bool adopted=candidate.value.total<expected.family.baseline.total;
  const auto& winner=adopted?candidate.tree:expected.current;const auto value=t::score(winner,observations);
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=true;
    CHECK(search(workspace,"result",source,model.seed,1,1,6,6,limits,result,report,err)==l::rs_sampled_search_outcome::retained_incomplete&&
      report.stop==l::rs_sampled_search_stop::round_limit&&report.rounds_completed==1&&report.steps[0].derivations==2&&
      report.steps[0].proposals_completed==1&&report.steps[0].selected_derivation==uint64_t(adopted)&&
      report.steps[0].adopted==adopted&&report.committed_rng_state==candidate.final_rng_state&&
      report.steps[0].selection.selected_cut==expected.selected_cut&&
      report.steps[0].proposals[0].cut==candidate.chosen.cut&&report.steps[0].proposals[0].target==candidate.chosen.target&&
      report.steps[0].proposals[0].score==candidate.value.total&&report.steps[0].proposals[0].ua_score==candidate.value.ua&&
      report.checkpoint_verification.completed&&report.checkpoint_verification.score==value.total&&report.checkpoint_verification.ua_score==value.ua);
    CHECK(workspace.drop_rs_fold(source,err));verify(workspace,result,q::canonical(winner),observations);
    CHECK(workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void eight_neutral(const char* path,const s::trajectory& model,const t::data& observations) {
  t::stage="configured upper bound8 accepts all attempts without interpreting repeated neutral draws as convergence";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options()};error err{};const auto source=t::load(workspace,"source",path);
    l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=true;
    CHECK(search(workspace,"result",source,model.seed,8,2,6,6,limits,result,report,err)==l::rs_sampled_search_outcome::retained_incomplete&&
      report.stop==l::rs_sampled_search_stop::round_limit&&report.rounds_completed==8&&report.rounds_attempted==8&&
      report.local_banks_retired==8&&!report.improvements&&!report.checkpoint_is_initial&&report.published);
    auto current=model.rows[0].current;auto state=model.seed;uint64_t draws{};
    for(unsigned i=0;i<8;++i) {
      const auto expected=s::advance(current,observations,state,6,6);full_step(report.steps[i],expected,observations,true);
      current=expected.family.winner;state=expected.family.final_rng_state;draws+=expected.selection_rng_draws+expected.family.rng_draws;
    }
    CHECK(report.committed_rng_state==state&&report.attempted_rng_state==state&&report.rng_draws_completed==draws&&
      report.rng_draws_attempted==draws&&!report.checkpoint_verification.score&&!report.checkpoint_verification.ua_score);
    CHECK(workspace.drop_rs_fold(source,err));verify(workspace,result,current,observations);
    CHECK(workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void unchanged(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& b) {
  CHECK(a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&a.version==b.version&&
    a.anchor_cut==b.anchor_cut&&a.donor_count==b.donor_count&&a.family.derivations==b.family.derivations&&
    a.family.context.identity_total==b.family.context.identity_total&&a.family.context.baseline_ua==b.family.context.baseline_ua&&
    a.owned_bytes==b.owned_bytes&&a.reserved_bytes==b.reserved_bytes&&a.cursor_available==b.cursor_available&&
    a.next_rng_state==b.next_rng_state&&a.lineage_rounds==b.lineage_rounds);
}
void prior_bank(const char* path,const s::trajectory& model,const t::data& observations,storage_backend backend) {
  t::stage="unrelated public bank, handle generation and source owner survive private multi-locus work";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    char leaf[48]{};t::leaf_name(0,leaf);l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report prepared{};
    CHECK(workspace.begin_rs_part_bank("held",source,{t::text(leaf),6},{},l::rs_part_bank_mode::partitioned,bank,prepared,err));
    l::rs_part_bank_stats before{},after{};CHECK(workspace.inspect_rs_part_bank(bank,before,err));
    l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=true;
    CHECK(search(workspace,"result",source,model.seed,2,2,6,6,limits,result,report,err)==l::rs_sampled_search_outcome::retained_incomplete);
    full_report(report,model,observations,2,true);CHECK(workspace.inspect_rs_part_bank(bank,after,err));unchanged(before,after);
    l::rs_part_bank_handle found{};CHECK(workspace.lookup_rs_part_bank("held",found,err)&&found.owner==bank.owner&&found.generation==bank.generation);
    CHECK(workspace.retire_rs_part_bank(bank,err));l::rs_part_bank_handle replacement{};
    CHECK(workspace.begin_rs_part_bank("after",result,{t::text(leaf),6},{},replacement,prepared,err)&&replacement.generation==bank.generation+1);
    CHECK(workspace.retire_rs_part_bank(replacement,err)&&workspace.drop_rs_fold(source,err));verify(workspace,result,model.rows[1].family.winner,observations);
    CHECK(workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void prefix_checkpoint(l::workspace& workspace,l::rs_fold_handle result,const l::resident_rs_sampled_search_report& report,
    const s::trajectory& model,const t::data& observations,l::rs_sampled_search_stop stop) {
  CHECK(report.outcome==l::rs_sampled_search_outcome::retained_incomplete&&report.stop==stop&&report.status==rs_status::incomplete&&
    report.retained&&report.published&&report.seed_verification.completed&&report.checkpoint_verification.completed&&
    report.rounds_completed<2&&report.rounds_attempted>=report.rounds_completed&&
    report.rng_draws_attempted>=report.rng_draws_completed&&
    report.committed_rng_state==model.seed+t::increment*report.rng_draws_completed&&
    report.attempted_rng_state==model.seed+t::increment*report.rng_draws_attempted&&
    report.stop_error.code==errc::resource_limit&&report.cancelled==(stop==l::rs_sampled_search_stop::cancelled));
  const auto completed=unsigned(report.rounds_completed);
  const auto& expected=completed?model.rows[completed-1].family.winner:model.rows[0].current;
  const auto value=t::score(expected,observations);
  CHECK(report.checkpoint_is_initial==(completed==0)&&report.checkpoint_verification.score==value.total&&
    report.checkpoint_verification.ua_score==value.ua&&report.work<=report.max_work&&
    report.work==report.seed_work+report.selection_work+report.binding_work+report.preparation_work+report.round_work+report.control_work);
  for(unsigned i=0;i<completed;++i)full_step(report.steps[i],model.rows[i],observations,true);
  if(completed)CHECK(report.committed_rng_state==model.rows[completed-1].family.final_rng_state);
  verify(workspace,result,expected,observations);
}
void capped(const char* path,const s::trajectory& model,const t::data& observations,storage_backend backend) {
  t::stage="one cumulative allowance retains only earlier verified immutable whole/RNG prefixes";
  uint64_t second_round_work{},whole_work{},peak_reservation{};memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;
    CHECK(search(workspace,"result",source,model.seed,2,2,6,6,limits,result,report,err)==l::rs_sampled_search_outcome::retained_incomplete);
    full_report(report,model,observations,2,true);second_round_work=report.steps[1].round_work;whole_work=report.work;peak_reservation=report.reserved_bytes;
    verify(workspace,result,model.rows[1].family.winner,observations);
    CHECK(second_round_work>4&&whole_work>second_round_work&&peak_reservation>1);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current());
  for(unsigned mode=0;mode<4;++mode) {
    auto options=t::options(backend);if(mode==2)options.controller_bytes=1;if(mode==3)options.aggregate_bytes=peak_reservation-1;
    {
      l::workspace workspace{memory,options};error err{};const auto source=t::load(workspace,"source",path);
      const auto original=t::snapshot(workspace);l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};
      rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;
      if(mode==0)limits.kernel.work.max_work=whole_work-second_round_work/2;
      CHECK(search(workspace,"retained",source,model.seed,2,mode==1?64:2,6,6,limits,result,report,err)==l::rs_sampled_search_outcome::retained_incomplete);
      prefix_checkpoint(workspace,result,report,model,observations,l::rs_sampled_search_stop::resource_limit);
      if(mode==0)CHECK(report.rounds_completed==1&&report.rounds_attempted==2&&
        !report.steps[1].completed&&report.attempted_rng_state!=report.committed_rng_state);
      if(mode==1||mode==2)CHECK(!report.rounds_completed&&report.checkpoint_is_initial);
      const auto after=t::snapshot(workspace);CHECK(!after.has_part_bank&&after.fold_count==original.fold_count+1&&workspace.object_count()==2);
      const auto* unchanged=workspace.rs_fold_view(source,err);CHECK(unchanged);q::same_ids(t::read(*unchanged),model.rows[0].current);
      if(report.checkpoint_is_initial)
        consume_composed(workspace,source,result,model.rows[0].current,observations,nullptr,backend);
      else CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(result,err));
      t::empty(workspace);
    }CHECK(!memory.current());
  }
}
void cancelled_second(const char* path,const s::trajectory& model,const t::data& observations,storage_backend backend) {
  t::stage="allocation N+1 requests existing token after the independently verified first checkpoint";
  uint64_t one_round_allocations{};
  for(unsigned pass=0;pass<2;++pass) {
    memory_budget memory{64*mib};
    {
      l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
      l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};ogi::stop_source stop{};
      rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;limits.kernel.cancellation=stop.get_token();
      CHECK(!count_mallocs);malloc_calls=allocation_stop_requests=0;allocation_stop=&stop;stop_at_malloc=pass?one_round_allocations+1:0;
      count_mallocs=true;
      const auto outcome=search(workspace,"result",source,model.seed,pass?2:1,2,6,6,limits,result,report,err);
      count_mallocs=false;allocation_stop=nullptr;
      CHECK(outcome==l::rs_sampled_search_outcome::retained_incomplete);
      if(!pass) {
        one_round_allocations=malloc_calls;CHECK(one_round_allocations&&!allocation_stop_requests&&!stop.stop_requested());
        full_report(report,model,observations,1,true);
        verify(workspace,result,model.rows[0].family.winner,observations);
      }else {
        CHECK(allocation_stop_requests==1&&malloc_calls==one_round_allocations+1&&stop.stop_requested());
        prefix_checkpoint(workspace,result,report,model,observations,l::rs_sampled_search_stop::cancelled);
        CHECK(report.rounds_completed==1&&report.rounds_attempted==2&&!report.steps[1].completed&&
          report.committed_rng_state==model.rows[0].family.final_rng_state&&report.rng_draws_attempted>=report.rng_draws_completed);
      }
      CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(result,err));t::empty(workspace);
    }CHECK(!memory.current());
  }
}
void unavailable(const char* path,const s::trajectory& model,storage_backend backend) {
  t::stage="invalid, stale, occupied and pre-seed censors publish no result and preserve original inventory";
  memory_budget memory{64*mib};
  for(unsigned mode=0;mode<12;++mode) {
    auto options=t::options(backend);if(mode==9)options.score_bytes=1;
    {
      l::workspace workspace{memory,options};error err{};auto source=t::load(workspace,"source",path);
      if(mode==6)CHECK(workspace.drop_rs_fold(source,err));
      const auto before=t::snapshot(workspace);const l::rs_fold_handle sentinel{81,83,nullptr};auto result=sentinel;
      l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=true;ogi::stop_source stop{};
      if(mode==7){CHECK(stop.request_stop());limits.kernel.cancellation=stop.get_token();}
      if(mode==8)limits.kernel.work.max_work=1;
      if(mode==10)limits.kernel.max_classes=1;
      const auto rounds=mode==0?0u:mode==1?9u:2u;
      const auto draws=mode==2?0u:mode==3?65u:2u;
      const auto minimum=mode==4?0u:mode==11?7u:6u;
      CHECK(search(workspace,mode==5?"source":"denied",source,model.seed,rounds,draws,minimum,6,limits,result,report,err)==
        l::rs_sampled_search_outcome::unavailable&&!report.published&&!report.retained&&report.outcome==l::rs_sampled_search_outcome::unavailable);
      same_handle(result,sentinel);const auto after=t::snapshot(workspace);
      CHECK(after.fold_count==before.fold_count&&after.graph_count==before.graph_count&&after.has_part_bank==before.has_part_bank&&
        after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);
      if(mode<5||mode==11)CHECK(err.code==errc::malformed&&report.stop==l::rs_sampled_search_stop::invalid&&!report.work&&!report.rounds_attempted);
      if(mode==5||mode==6)CHECK(err.code==errc::invalid_graph&&report.stop==l::rs_sampled_search_stop::invalid);
      if(mode>=7&&mode<11)CHECK(err.code==errc::resource_limit&&!report.seed_verification.completed&&
        report.stop==(mode==7?l::rs_sampled_search_stop::cancelled:l::rs_sampled_search_stop::resource_limit));
      if(mode!=6)CHECK(workspace.drop_rs_fold(source,err));t::empty(workspace);
    }CHECK(!memory.current());
  }
}
void unsupported(const char* path,const char* alternate,const s::trajectory& model,storage_backend backend) {
  t::stage="an unresolved union is unavailable rather than silently normalized or retained as a fixed seed";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};
    const auto first=t::load(workspace,"one",path);const auto second=t::load(workspace,"two",alternate);
    l::rs_fold_handle grammar{};l::resident_rs_union_report united{};
    CHECK(workspace.union_rs_folds("ensemble",first,second,{},grammar,united,err));
    const auto* ensemble=workspace.rs_fold_view(grammar,err);CHECK(ensemble&&ensemble->metrics().root_union);
    const auto before=t::snapshot(workspace);const l::rs_fold_handle sentinel{91,97,nullptr};auto result=sentinel;
    l::resident_rs_sampled_search_report report{};
    CHECK(search(workspace,"denied",grammar,model.seed,2,2,6,6,{},result,report,err)==l::rs_sampled_search_outcome::unavailable&&
      err.code==errc::unsupported&&!report.retained&&!report.published);
    same_handle(result,sentinel);const auto after=t::snapshot(workspace);
    CHECK(after.fold_count==before.fold_count&&after.graph_count==before.graph_count&&!after.has_part_bank&&
      after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);
    CHECK(workspace.drop_rs_fold(grammar,err)&&workspace.drop_rs_fold(first,err)&&workspace.drop_rs_fold(second,err));t::empty(workspace);
  }CHECK(!memory.current());
}
} // namespace

int main() {
  const auto required=s::strict_different_fixture(),repeated=s::repeated_fixture();
  const auto observations=s::observations(),neutral=s::neutral_observations();
  CHECK(s::classes(observations)==7&&s::classes(neutral)==2&&required.rows[0].family.adopted&&
    required.rows[0].anchor!=required.rows[1].anchor&&
    !t::outside(required.rows[0].current,required.rows[0].current.root,required.rows[1].current,required.rows[1].current.root,required.rows[1].anchor));
  char directory[]="/tmp/ogi-rs-search-XXXXXX";CHECK(mkdtemp(directory));char paths[4][180]{};
  for(unsigned i=0;i<4;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/search-%u.pb",directory,i)>0);
  t::write_fixture(paths[0],t::three_loci(),observations);t::write_fixture(paths[1],t::three_loci(),neutral);
  t::write_fixture(paths[3],q::raw_tree(required.rows[0].family.winner),observations);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  for(const auto backend:backends) {
    completed(paths[0],paths[2],required,observations,backend,false);
    completed(paths[0],paths[2],required,observations,backend,true);
    completed(paths[0],paths[2],required,observations,backend,true,1);
    completed(paths[1],paths[2],repeated,neutral,backend,true);
    public_controls(paths[0],required,observations,backend);
    no_eligible(paths[0],paths[2],required,observations,backend);
    one_draw(paths[0],required,observations,backend);
    prior_bank(paths[0],required,observations,backend);
    capped(paths[0],required,observations,backend);
    cancelled_second(paths[0],required,observations,backend);
    unavailable(paths[0],required,backend);
    unsupported(paths[0],paths[3],required,backend);
  }
  eight_neutral(paths[1],repeated,neutral);
  CHECK(!count_mallocs&&!unlink(paths[0])&&!unlink(paths[1])&&!unlink(paths[3])&&!rmdir(directory));
  printf("RS sampled search: strict current-locus refresh, useful censored whole/RNG checkpoints, private lifetimes; actual search_calls=%llu actual_locus_attempts=%llu actual_completed_rounds=%llu public_round_controls=%llu explicit_scores=%llu owned_checkpoints=%llu public_shares=%llu same_backing_unions=%llu\n",
    static_cast<unsigned long long>(search_calls),static_cast<unsigned long long>(actual_locus_attempts),
    static_cast<unsigned long long>(actual_completed_rounds),static_cast<unsigned long long>(public_round_controls),
    static_cast<unsigned long long>(explicit_scores),static_cast<unsigned long long>(owned_checkpoints),
    static_cast<unsigned long long>(public_shares),static_cast<unsigned long long>(same_backing_unions));
}
