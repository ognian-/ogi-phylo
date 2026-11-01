#include "rs_locus_round_fixture.hpp"
#include <ogi_phylo/rs_locus_round.hpp>
#include <ogi_phylo/rs_part_family.hpp>
#include <unistd.h>

namespace {
namespace t=rs_locus_round_test;
namespace f=rs_part_family_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t mib=t::mib,none=t::none;
#define CHECK(x) ROUND_CHECK(x)

bool same(l::rs_fold_handle a,l::rs_fold_handle b) {
  return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;
}
bool outside(const t::literal& a,uint64_t x,const t::literal& b,uint64_t y,uint64_t anchor) {
  const auto am=t::members(a,x),bm=t::members(b,y);
  if(am==anchor||bm==anchor)return am==bm;
  if(a.leaf[x]!=none||b.leaf[y]!=none)return a.leaf[x]==b.leaf[y];
  return outside(a,a.left[x],b,b.left[y],anchor)&&outside(a,a.right[x],b,b.right[y],anchor);
}
void fixed_score(l::workspace& workspace,l::rs_fold_handle handle,const f::data& data,
    uint64_t total,uint64_t ua) {
  error err{};const auto* fold=workspace.rs_fold_view(handle,err);CHECK(fold);t::observations(*fold,data);
  const auto literal=t::read(*fold);const auto independent=t::exhaustive(literal,data);
  CHECK(independent.total==total&&independent.ua==ua);
  l::resident_rs_score_report report{};CHECK(workspace.rs_score(handle,{},report,err)&&
    report.scoring.completed&&report.scoring.score==total&&report.scoring.ua_score==ua);
}
void trace(const l::resident_rs_part_bank_round_report& report,const t::prediction& expected) {
  CHECK(report.seed==expected.seed&&report.initial_rng_state==expected.seed&&
    report.final_rng_state==expected.final_state&&report.rng_draws==expected.draws);
  CHECK(report.draws_requested==2&&report.draws_attempted==2&&report.proposals_completed==2&&
    report.proposals_retained==2&&!report.duplicates&&report.eligible_moves[0]==6&&report.eligible_moves[1]==6);
  uint64_t consumed{},state=expected.seed;
  for(unsigned i=0;i<2;++i) {
    const auto& row=report.proposals[i];const auto ordinal=t::sample(state,6,consumed);
    CHECK(row.slot==i&&row.ordinal==ordinal&&row.ordinal==expected.ordinals[i]&&
      row.cut==expected.selected[i].cut&&row.target==expected.selected[i].target&&row.retained&&
      row.score==3&&!row.ua_score&&row.rng_draws&&row.work);
    CHECK(row.final_rng_state==state);
  }
  CHECK(report.work==report.seed_work+report.proposal_work+report.enrichment_work+
    report.probe_work+report.rebase_work+report.final_work+report.control_work);
}
void native_proposals(const char* path,const f::data& data,storage_backend backend) {
  t::stage="actual seeded native proposals match independent legal moves and4/3/3/2 oracle";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto handle=t::load(workspace,"source",path);
    const auto* source=workspace.rs_fold_view(handle,err);CHECK(source);const auto original=t::read(*source);
    const auto anchor=t::find(original,63);const auto predicted=t::strict_prediction(original,anchor);
    CHECK(t::exhaustive(original,data).total==4);
    memory_budget first_owner{16*mib},second_owner{16*mib},query{16*mib},family_owner{16*mib},winner_owner{16*mib};{
      rs_fold first{},second{},winner{};uint64_t state=predicted.seed;
      rs_locus_proposal_metrics reports[2]{};rs_fold* outputs[]{&first,&second};
      memory_budget* owners[]{&first_owner,&second_owner};
      for(unsigned i=0;i<2;++i) {
        CHECK(outputs[i]->spr_locus_proposal_from(*source,anchor,i,state,
          {.memory=owners[i],.storage=backend},query,{},reports[i],err));
        const auto& report=reports[i];CHECK(report.status==rs_status::complete&&report.prepared&&
          report.completed&&report.verified&&!report.no_eligible&&!report.cancelled&&
          report.selected_slot==i&&report.selected_ordinal==predicted.ordinals[i]&&
          report.selected_cut==predicted.selected[i].cut&&report.selected_target==predicted.selected[i].target&&
          report.eligible_moves[0]==6&&report.eligible_moves[1]==6&&report.classes==2&&report.sites==2&&
          report.logical_leaves==8&&report.score==3&&!report.ua_score&&report.verification.completed&&
          report.verification.score==3&&!report.verification.ua_score&&!query.current());
        const auto literal=t::read(*outputs[i]);CHECK(t::equal(literal,literal.root,predicted.donors[i],predicted.donors[i].root));
        CHECK(outside(original,original.root,literal,literal.root,63));t::observations(*outputs[i],data);
        const auto expected=t::exhaustive(literal,data);CHECK(expected.total==3&&!expected.ua);
      }CHECK(state==predicted.final_state);
      const rs_fold* donors[]{&first,&second};rs_part_family family{};rs_part_family_metrics prepared{};
      CHECK(family.initialize(*source,anchor,donors,2,family_owner,query,{},prepared,err)&&
        prepared.derivations==4&&prepared.slot_options[0]==2&&prepared.slot_options[1]==2);
      // Literal state enumeration supplies every complete coherent tree value.
      const uint64_t expected_totals[]{4,3,3,2};
      for(unsigned left=0;left<2;++left)for(unsigned right=0;right<2;++right) {
        rs_part_display_metrics score{};CHECK(family.score_display(left,right,query,{},score,err)&&
          score.completed&&score.contextual_total==expected_totals[2*left+right]);
      }
      rs_part_joint_limits limits{};limits.bnb=true;rs_part_joint_metrics result{};
      CHECK(family.optimize(winner,{.memory=&winner_owner,.storage=backend},query,limits,result,err)&&
        result.completed&&result.optimal&&result.verified&&result.derivations==4&&result.score==2&&!result.ua_score&&
        result.candidates_scored+result.covered_derivations==4&&result.incumbents_verified&&
        result.incumbents_verified==result.provisional_gains&&result.final_display.verification.completed);
      const auto whole=t::read(winner);const auto value=t::exhaustive(whole,data);
      CHECK(value.total==2&&!value.ua&&t::cherry(whole,0,2)&&t::cherry(whole,3,5));
    }CHECK(!first_owner.current()&&!second_owner.current()&&!winner_owner.current()&&!query.current()&&!family_owner.current());
    t::stage="native proposal output/query/work/cancel limits withdraw staged output";
    for(unsigned mode=0;mode<4;++mode) {
      memory_budget limited_output{mode==0?64:16*mib},limited_query{mode==1?64:16*mib};
      {
        rs_fold denied{};rs_locus_proposal_metrics report{};rs_context_limits limits{};
        ogi::stop_source stop{};if(mode==2)limits.work.max_work=0;
        if(mode==3) {CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
        uint64_t state=predicted.seed;
        CHECK(!denied.spr_locus_proposal_from(*source,anchor,0,state,
          {.memory=&limited_output,.storage=backend},limited_query,limits,report,err)&&
          err.code==errc::resource_limit&&report.status==rs_status::incomplete&&!report.completed&&
          !report.verified&&!report.score&&!report.ua_score&&!denied.usable()&&source->usable()&&
          !limited_output.current()&&!limited_query.current());
        if(mode==3)CHECK(report.cancelled);
      }CHECK(!limited_output.current()&&!limited_query.current());
    }
    CHECK(workspace.drop_rs_fold(handle,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void strict_round(const char* path,const char* bank_path,const char* witness_path,
    const f::data& data,storage_backend backend,bool bnb) {
  t::stage="generated collective strict adoption rebase and persistent owned lifetime";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};
    const auto carrier=t::load(workspace,"carrier",path);const auto* source=workspace.rs_fold_view(carrier,err);CHECK(source);
    const auto original=t::read(*source);const auto predicted=t::strict_prediction(original,t::find(original,63));
    rs_part_family_limits ceilings{};ceilings.max_sources=3;const auto bank=t::begin(workspace,carrier,6,ceilings);
    CHECK(workspace.drop_rs_fold(carrier,err));
    rs_part_joint_limits limits{};limits.bnb=bnb;limits.kernel.tile_classes=1;
    l::rs_fold_handle winner{};l::resident_rs_part_bank_round_report report{};
    CHECK(workspace.create_rs_part_bank_round("winner",bank,predicted.seed,2,limits,winner,report,err));trace(report,predicted);
    CHECK(report.status==rs_status::complete&&report.attempted&&report.completed&&report.published&&
      report.enriched&&report.adopted&&report.context_rebuilt&&!report.no_eligible&&!report.cancelled&&
      report.seed_verification.completed&&report.seed_verification.score==4&&!report.seed_verification.ua_score&&
      report.optimization.completed&&report.optimization.optimal&&report.optimization.verified&&
      report.optimization.derivations==4&&report.optimization.baseline_total==4&&report.optimization.score==2&&
      !report.optimization.ua_score&&report.optimization.bnb==bnb&&report.final_verification.completed&&
      report.final_verification.score==2&&!report.final_verification.ua_score&&
      report.rebase_preparation.prepared&&report.rebase_preparation.seed_verified&&
      report.rebase_preparation.seed_score==2&&!report.rebase_preparation.seed_ua_score&&
      report.before.version==1&&report.after.donor_count==3&&report.after.version==4&&
      report.after.family.derivations==4&&report.after.family.slot_options[0]==2&&report.after.family.slot_options[1]==2&&
      report.after.family.seed_score==2&&!report.after.family.seed_ua_score&&!report.query.current_bytes&&report.output.current_bytes);
    fixed_score(workspace,winner,data,2,0);const auto current=t::read(*workspace.rs_fold_view(winner,err));
    CHECK(outside(original,original.root,current,current.root,63)&&t::cherry(current,0,2)&&t::cherry(current,3,5));
    // The new carrier is identity ordinal0 for future queries. The source-count
    // derived version remains compatible with the existing saved-bank format.
    l::rs_fold_handle queried{};l::resident_rs_part_bank_query_report query{};
    CHECK(workspace.create_rs_part_bank_joint("query",bank,{},queried,query,err)&&
      query.optimization.completed&&query.optimization.derivations==4&&query.optimization.selected_derivation==0&&
      query.optimization.selected_identity&&query.optimization.baseline_total==2&&query.optimization.score==2);
    CHECK(workspace.drop_rs_fold(queried,err));
    l::resident_rs_part_bank_checkpoint_report saved{};
    CHECK(workspace.checkpoint_rs_part_bank(bank,bank_path,{},saved,err)&&saved.completed&&saved.published);
    CHECK(workspace.retire_rs_part_bank(bank,err));fixed_score(workspace,winner,data,2,0);
    l::resident_rs_checkpoint_report checkpoint{};
    CHECK(workspace.rs_checkpoint(winner,witness_path,{},checkpoint,err)&&checkpoint.checkpoint.completed&&
      checkpoint.checkpoint.verified&&checkpoint.checkpoint.published);
    CHECK(workspace.drop_rs_fold(winner,err));t::empty(workspace);
    l::rs_part_bank_handle restored{};l::resident_rs_part_bank_restore_report resumed{};
    CHECK(workspace.restore_rs_part_bank("restored",bank_path,{},restored,resumed,err)&&resumed.completed&&resumed.published);
    const auto stats=t::inspect(workspace,restored);CHECK(stats.version==4&&stats.donor_count==3&&
      stats.family.derivations==4&&stats.family.seed_score==2&&!stats.family.seed_ua_score);
    l::rs_fold_handle resumed_winner{};l::resident_rs_part_bank_query_report fresh{};
    CHECK(workspace.create_rs_part_bank_joint("resumed",restored,{},resumed_winner,fresh,err)&&
      fresh.optimization.completed&&fresh.optimization.selected_identity&&fresh.optimization.selected_derivation==0&&
      fresh.optimization.derivations==4&&fresh.optimization.score==2&&!fresh.optimization.ua_score);
    CHECK(workspace.retire_rs_part_bank(restored,err));fixed_score(workspace,resumed_winner,data,2,0);
    CHECK(workspace.drop_rs_fold(resumed_winner,err));t::empty(workspace);
  }CHECK(!memory.current());
  memory_budget fresh_owner{64*mib};{
    l::workspace fresh{fresh_owner,t::options(backend)};error err{};const auto loaded=t::load(fresh,"fresh",witness_path);
    fixed_score(fresh,loaded,data,2,0);CHECK(fresh.drop_rs_fold(loaded,err));t::empty(fresh);
  }CHECK(!fresh_owner.current()&&!unlink(bank_path)&&!unlink(witness_path));
}
void nonimproving(const char* path,const f::data& data,bool neutral,storage_backend backend) {
  t::stage=neutral?"neutral proposals enrich and duplicate round preserves version":"worse complete proposals remain retained donors";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto carrier=t::load(workspace,"carrier",path);
    const auto original=t::read(*workspace.rs_fold_view(carrier,err));const auto anchor=t::find(original,63);
    // Choose a seed in the independent pair model that destroys both good
    // cherries in the strict best carrier, so both proposals are actually worse.
    uint64_t seed{};const auto left=t::legal(original,original.left[anchor]),right=t::legal(original,original.right[anchor]);
    if(!neutral)for(;seed<4096;++seed) {
      uint64_t state=seed,draws{};const auto a=t::move(original,left.pairs[t::sample(state,left.count,draws)]);
      const auto b=t::move(original,right.pairs[t::sample(state,right.count,draws)]);
      if(!t::cherry(a,0,2)&&!t::cherry(b,3,5))break;
    }CHECK(seed<4096);
    const auto baseline=t::exhaustive(original,data);CHECK(baseline.total==(neutral?0u:2u)&&!baseline.ua);
    const auto bank=t::begin(workspace,carrier);CHECK(workspace.drop_rs_fold(carrier,err));
    for(unsigned repeat=0;repeat<2;++repeat) {
      const auto before=t::inspect(workspace,bank);const auto inventory=t::snapshot(workspace);
      l::rs_fold_handle winner{};l::resident_rs_part_bank_round_report report{};rs_part_joint_limits limits{};limits.bnb=true;
      CHECK(workspace.create_rs_part_bank_round("winner",bank,seed,2,limits,winner,report,err)&&report.completed&&
        report.published&&!report.adopted&&!report.context_rebuilt&&!report.no_eligible&&report.proposals_completed==2&&
        report.optimization.completed&&report.optimization.optimal&&report.optimization.selected_identity&&
        report.optimization.selected_derivation==0&&report.optimization.score==baseline.total&&!report.optimization.ua_score&&
        report.final_verification.completed&&report.final_verification.score==baseline.total);
      if(neutral)CHECK(report.ties==2&&!report.better&&!report.worse);else CHECK(report.worse==2&&!report.better&&!report.ties);
      if(!repeat)CHECK(report.enriched&&report.proposals_retained==2&&!report.duplicates&&
        report.after.donor_count==2&&report.after.version==3&&report.after.family.derivations==4);
      else {CHECK(!report.enriched&&!report.proposals_retained&&report.duplicates==2);t::stable(before,t::inspect(workspace,bank));}
      fixed_score(workspace,winner,data,baseline.total,0);CHECK(workspace.drop_rs_fold(winner,err));
      if(repeat) {const auto after=t::snapshot(workspace);CHECK(after.private_owned_bytes==inventory.private_owned_bytes&&
        after.private_reserved_bytes==inventory.private_reserved_bytes);}
    }
    CHECK(workspace.retire_rs_part_bank(bank,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void no_eligible_and_fallback(const char* empty_path,const char* fallback_path,const f::data& data) {
  t::stage="no legal proposal and empty-preferred-slot fallback have explicit scope";
  for(unsigned kind=0;kind<2;++kind) {
    memory_budget memory{64*mib};{
      l::workspace workspace{memory,t::options()};error err{};const auto handle=t::load(workspace,"source",kind?fallback_path:empty_path);
      const auto* source=workspace.rs_fold_view(handle,err);CHECK(source);const auto literal=t::read(*source);
      const uint64_t anchor=t::find(literal,kind?31:15);memory_budget output{16*mib},query{16*mib};{
        rs_fold proposed{};uint64_t state=0;rs_locus_proposal_metrics native{};
        CHECK(proposed.spr_locus_proposal_from(*source,anchor,0,state,{.memory=&output},query,{},native,err)&&
          native.prepared&&native.completed&&!native.eligible_moves[0]&&!query.current());
        if(!kind)CHECK(native.no_eligible&&!native.verified&&!proposed.usable()&&!native.eligible_moves[1]&&
          !native.rng_draws&&!state&&!output.current());
        else CHECK(!native.no_eligible&&native.verified&&proposed.usable()&&native.eligible_moves[1]==6&&
          native.selected_slot==1&&native.rng_draws&&state==native.final_rng_state);
      }CHECK(!output.current()&&!query.current());
      if(!kind) {
        const auto bank=t::begin(workspace,handle,4);const auto before=t::inspect(workspace,bank);
        CHECK(workspace.drop_rs_fold(handle,err));l::rs_fold_handle result{};l::resident_rs_part_bank_round_report report{};
        CHECK(workspace.create_rs_part_bank_round("identity",bank,0,2,{},result,report,err)&&report.completed&&report.published&&
          report.no_eligible&&!report.enriched&&!report.adopted&&!report.context_rebuilt&&!report.proposals_completed&&
          !report.rng_draws&&!report.initial_rng_state&&!report.final_rng_state&&report.optimization.completed&&
          report.optimization.derivations==1&&report.optimization.selected_identity);
        t::stable(before,t::inspect(workspace,bank));fixed_score(workspace,result,data,report.seed_verification.score,
          report.seed_verification.ua_score);CHECK(workspace.retire_rs_part_bank(bank,err)&&workspace.drop_rs_fold(result,err));
      }else CHECK(workspace.drop_rs_fold(handle,err));t::empty(workspace);
    }CHECK(!memory.current());
  }
}
void rejected(l::workspace& workspace,l::rs_part_bank_handle bank,uint64_t seed,uint64_t draws,
    rs_part_joint_limits limits,errc expected_error,rs_status expected_status,bool expected_cancelled=false,
    const char* name="denied") {
  const auto before=t::inspect(workspace,bank);const auto inventory=t::snapshot(workspace);
  const l::rs_fold_handle sentinel{91,78,nullptr};auto result=sentinel;
  l::resident_rs_part_bank_round_report report{};error err{};
  CHECK(!workspace.create_rs_part_bank_round(name,bank,seed,draws,limits,result,report,err)&&
    err.code==expected_error&&report.status==expected_status&&report.cancelled==expected_cancelled&&
    same(result,sentinel)&&!report.completed&&!report.published&&!report.enriched&&
    !report.adopted&&!report.context_rebuilt&&!report.query.current_bytes&&!report.output.current_bytes);
  t::stable(before,t::inspect(workspace,bank));const auto after=t::snapshot(workspace);
  CHECK(after.fold_count==inventory.fold_count&&after.graph_count==inventory.graph_count&&
    after.private_owned_bytes==inventory.private_owned_bytes&&after.private_reserved_bytes==inventory.private_reserved_bytes);
}
void failures(const char* path,uint64_t full_work,storage_backend backend) {
  t::stage="draw/source/work/cancellation/namespace failures preserve bank and destination";
  for(unsigned mode=0;mode<7;++mode) {
    memory_budget memory{64*mib};{
      auto options=t::options(backend);
      if(mode==6)options.aggregate_bytes=memory.limit()+options.output_bytes+options.controller_bytes+options.score_bytes;
      l::workspace workspace{memory,options};error err{};const auto carrier=t::load(workspace,"carrier",path);
      const auto tree=t::read(*workspace.rs_fold_view(carrier,err));const auto prediction=t::strict_prediction(tree,t::find(tree,63));
      rs_part_family_limits ceilings{};if(mode==0)ceilings.max_sources=2;
      if(mode==4)ceilings.max_options=1;if(mode==5)ceilings.max_derivations=2;
      const auto bank=t::begin(workspace,carrier,6,ceilings);rs_part_joint_limits limits{};limits.bnb=true;
      ogi::stop_source stop{};
      if(mode==1)limits.kernel.work.max_work=0;
      if(mode==2) {CHECK(full_work);limits.kernel.work.max_work=full_work-1;}
      if(mode==3) {CHECK(stop.request_stop());limits.kernel.cancellation=stop.get_token();}
      rejected(workspace,bank,prediction.seed,2,limits,errc::resource_limit,rs_status::incomplete,mode==3);
      if(mode==0) {
        rejected(workspace,bank,prediction.seed,0,{},errc::malformed,rs_status::invalid);
        rejected(workspace,bank,prediction.seed,65,{},errc::malformed,rs_status::invalid);
        rejected(workspace,bank,prediction.seed,1,{},errc::invalid_graph,rs_status::invalid,false,"carrier");
        rejected(workspace,bank,prediction.seed,1,{},errc::invalid_graph,rs_status::invalid,false,"bank");
      }
      CHECK(workspace.retire_rs_part_bank(bank,err)&&workspace.drop_rs_fold(carrier,err));t::empty(workspace);
    }CHECK(!memory.current());
  }
}
uint64_t measured_work(const char* path,storage_backend backend) {
  memory_budget memory{64*mib};uint64_t work{};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto carrier=t::load(workspace,"carrier",path);
    const auto tree=t::read(*workspace.rs_fold_view(carrier,err));const auto prediction=t::strict_prediction(tree,t::find(tree,63));
    const auto bank=t::begin(workspace,carrier);rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;
    l::rs_fold_handle result{};l::resident_rs_part_bank_round_report report{};
    CHECK(workspace.create_rs_part_bank_round("winner",bank,prediction.seed,2,limits,result,report,err)&&report.completed);
    work=report.work;CHECK(work>report.seed_work+report.proposal_work+report.enrichment_work+report.probe_work);
    CHECK(workspace.retire_rs_part_bank(bank,err)&&workspace.drop_rs_fold(result,err)&&workspace.drop_rs_fold(carrier,err));t::empty(workspace);
  }CHECK(!memory.current());return work;
}
} // namespace

int main() {
  const auto strict=t::strict_data(),neutral=t::neutral_data();
  const auto a=f::exhaustive(f::display(0,0),strict),b=f::exhaustive(f::display(1,0),strict),
    c=f::exhaustive(f::display(0,1),strict),d=f::exhaustive(f::display(1,1),strict);
  CHECK(a.total==4&&b.total==3&&c.total==3&&d.total==2&&!a.ua&&!b.ua&&!c.ua&&!d.ua);
  char directory[]="/tmp/ogi-rs-round-XXXXXX";CHECK(mkdtemp(directory));char paths[7][180]{};
  for(unsigned i=0;i<7;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/round-%u.pb",directory,i)>0);
  t::write_fixture(paths[0],f::display(0,0),strict);t::write_fixture(paths[1],f::display(1,1),strict);
  t::write_fixture(paths[2],f::display(0,0),neutral);t::write_fixture(paths[3],t::empty_pair_domain(),strict);
  t::write_fixture(paths[4],t::fallback_domain(),strict);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  for(const auto backend:backends) {
    native_proposals(paths[0],strict,backend);
    for(unsigned bnb=0;bnb<2;++bnb)strict_round(paths[0],paths[5],paths[6],strict,backend,bool(bnb));
    nonimproving(paths[1],strict,false,backend);nonimproving(paths[2],neutral,true,backend);
    failures(paths[0],measured_work(paths[0],backend),backend);
  }
  no_eligible_and_fallback(paths[3],paths[4],strict);
  for(unsigned i=0;i<5;++i)CHECK(!unlink(paths[i]));CHECK(!rmdir(directory));
  puts("RS explicit-anchor round: generated strict recombination, seeded scopes, preserved domains, atomic failures and owned retirement hold");
}
