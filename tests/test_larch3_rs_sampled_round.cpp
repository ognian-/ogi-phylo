#include "rs_sampled_round_fixture.hpp"
#include <unistd.h>

namespace {
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t mib=t::mib,none=t::none;
#define CHECK(x) SAMPLED_CHECK(x)
bool same(l::rs_fold_handle a,l::rs_fold_handle b) {
  return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;
}
bool same(l::rs_part_bank_handle a,l::rs_part_bank_handle b) {return a.owner==b.owner&&a.generation==b.generation;}
void inventory_equal(const l::workspace_snapshot& a,const l::workspace_snapshot& b) {
  CHECK(a.graph_count==b.graph_count&&a.fold_count==b.fold_count&&a.has_part_bank==b.has_part_bank&&
    a.private_owned_bytes==b.private_owned_bytes&&a.private_reserved_bytes==b.private_reserved_bytes);
  if(a.has_part_bank)CHECK(same(a.part_bank.handle,b.part_bank.handle)&&a.part_bank.version==b.part_bank.version&&
    a.part_bank.donor_count==b.part_bank.donor_count&&a.part_bank.derivations==b.part_bank.derivations);
}
void fixed_score(l::workspace& workspace,l::rs_fold_handle handle,const t::data& data,unsigned leaves,
    uint64_t total,uint64_t ua) {
  error err{};const auto* source=workspace.rs_fold_view(handle,err);CHECK(source);t::observations(*source,data,leaves);
  const auto value=t::score(t::read(*source),data);CHECK(value.total==total&&value.ua==ua);
  l::resident_rs_score_report report{};CHECK(workspace.rs_score(handle,{},report,err)&&
    report.scoring.completed&&report.scoring.score==total&&report.scoring.ua_score==ua&&
    report.scoring.sites==data.sites&&report.scoring.logical_leaves==leaves);
}
void selected_trace(const rs_locus_selection_metrics& report,const t::literal& source,
    uint64_t min,uint64_t max,uint64_t seed) {
  const auto eligible=t::eligible(source,min,max);CHECK(eligible.count);
  uint64_t state=seed,draws{};const auto ordinal=t::sample(state,eligible.count,draws),cut=eligible.ids[ordinal];
  CHECK(report.status==rs_status::complete&&report.prepared&&report.completed&&report.selected&&
    !report.no_eligible&&!report.cancelled&&report.eligible_loci==eligible.count&&
    report.selected_ordinal==ordinal&&report.selected_cut==cut&&report.min_leaves==min&&report.max_leaves==max&&
    report.logical_leaves==source.leaves&&report.part_leaves==t::population(t::members(source,cut))&&
    report.child_leaves[0]==t::population(t::members(source,source.left[cut]))&&
    report.child_leaves[1]==t::population(t::members(source,source.right[cut]))&&
    report.initial_rng_state==seed&&report.final_rng_state==state&&report.rng_draws==draws&&
    report.work==1+report.scan_work+report.draw_work+report.select_work&&report.scan_work&&report.select_work&&
    report.work<=16*source.count+draws+8);
}
void native_selector(const char* path,const t::data& data,storage_backend backend,unsigned expected_loci,
    uint64_t min,uint64_t max) {
  t::stage="independent eligible loci, stable current form order and unbiased ordinal selection";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto handle=t::load(workspace,"source",path);
    const auto* source=workspace.rs_fold_view(handle,err);CHECK(source);const auto original=t::read(*source);
    const auto eligible=t::eligible(original,min,max);CHECK(eligible.count==expected_loci);t::observations(*source,data,original.leaves);
    const auto whole=t::score(original,data);fixed_score(workspace,handle,data,original.leaves,whole.total,whole.ua);
    bool seen[64]{};uint64_t complete_work{};
    const uint64_t seeds[]{t::rejection_seed,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
    for(const auto seed:seeds) {
      auto state=seed;rs_locus_selection_metrics report{};
      CHECK(source->select_spr_locus(min,max,state,{},report,err));selected_trace(report,original,min,max,seed);
      CHECK(state==report.final_rng_state&&t::equal(original,original.root,t::read(*source),source->root()));
      seen[report.selected_ordinal]=true;if(seed==t::rejection_seed)complete_work=report.work;
      if(expected_loci==3&&seed==t::rejection_seed)CHECK(report.rng_draws==2&&report.selected_ordinal==1&&state==t::increment);
      if(expected_loci==1)CHECK(!report.rng_draws&&state==seed);
    }
    // These are exact deterministic ordinal controls, not a frequency test.
    for(unsigned i=0;i<expected_loci;++i)CHECK(seen[i]);
    if(expected_loci==2) {
      CHECK(t::population(t::members(original,eligible.ids[0]))==6&&t::population(t::members(original,eligible.ids[1]))==8);
      const auto first=t::legal(original,original.right[eligible.ids[0]]),second=t::legal(original,original.right[eligible.ids[1]]);
      CHECK(first.count!=second.count);
      for(unsigned endpoint=0;endpoint<2;++endpoint) {
        auto state=uint64_t{27};rs_locus_selection_metrics report{};const auto bound=endpoint?8u:6u;
        CHECK(source->select_spr_locus(bound,bound,state,{},report,err));selected_trace(report,original,bound,bound,27);
        CHECK(report.eligible_loci==1&&report.part_leaves==bound&&!report.rng_draws&&state==27);
      }
    }
    t::stage="selector resource, second-pass prefix, cancellation and invalid-band distinctions";
    for(unsigned mode=0;mode<7;++mode) {
      auto state=t::rejection_seed;rs_locus_selection_metrics report{};rs_context_limits limits{};ogi::stop_source stop{};
      uint64_t lo=min,hi=max;errc expected=errc::resource_limit;rs_status status=rs_status::incomplete;
      if(mode==0)limits.work.max_work=0;
      if(mode==1){CHECK(complete_work);limits.work.max_work=complete_work-1;}
      if(mode==2)limits.max_classes=source->observations().class_count()-1;
      if(mode==3){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
      if(mode==4){lo=0;expected=errc::invalid_graph;status=rs_status::invalid;}
      if(mode==5){lo=max+1;expected=errc::invalid_graph;status=rs_status::invalid;}
      if(mode==6){hi=0;expected=errc::invalid_graph;status=rs_status::invalid;}
      CHECK(!source->select_spr_locus(lo,hi,state,limits,report,err)&&err.code==expected&&report.status==status&&
        report.cancelled==(mode==3)&&!report.completed&&!report.selected&&!report.no_eligible&&
        report.selected_cut==none&&report.selected_ordinal==none&&!report.part_leaves&&
        !report.child_leaves[0]&&!report.child_leaves[1]&&state==report.final_rng_state);
      CHECK(t::equal(original,original.root,t::read(*source),source->root()));
      if(mode==1)CHECK(report.prepared&&report.eligible_loci==expected_loci&&report.select_work);
      if(mode==0||mode==2||mode==3||mode>=4)CHECK(state==t::rejection_seed&&!report.rng_draws);
    }
    rs_fold missing{};auto state=uint64_t{7};rs_locus_selection_metrics absent{};
    CHECK(!missing.select_spr_locus(min,max,state,{},absent,err)&&err.code==errc::invalid_graph&&
      absent.status==rs_status::invalid&&!absent.completed&&!absent.no_eligible&&state==7);
    if(expected_loci==3) {
      t::stage="unresolved root language is unsupported, never an empty locus domain";
      memory_budget donor_owner{16*mib},language_owner{16*mib},query{16*mib};{
        rs_fold donor{},language{};auto proposal_state=uint64_t{0};rs_locus_proposal_metrics proposal{};
        CHECK(donor.spr_locus_proposal_from(*source,eligible.ids[1],0,proposal_state,
          {.memory=&donor_owner,.storage=backend},query,{},proposal,err)&&proposal.completed&&proposal.verified);
        rs_union_metrics united{};CHECK(language.union_from(*source,donor,
          {.memory=&language_owner,.storage=backend},query,{},united,err)&&united.prepared&&
          language.usable()&&language.metrics().root_union&&!query.current());
        auto union_state=uint64_t{41};rs_locus_selection_metrics denied{};
        CHECK(!language.select_spr_locus(min,max,union_state,{},denied,err)&&err.code==errc::unsupported&&
          denied.status==rs_status::unsupported&&!denied.completed&&!denied.selected&&!denied.no_eligible&&
          !denied.rng_draws&&!denied.work&&union_state==41);
      }CHECK(!donor_owner.current()&&!language_owner.current()&&!query.current());
    }
    CHECK(workspace.drop_rs_fold(handle,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void round_trace(const l::resident_rs_part_bank_round_report& report,const t::prediction& expected) {
  CHECK(report.seed==expected.selection_state&&report.initial_rng_state==expected.selection_state&&
    report.final_rng_state==expected.final_state&&report.rng_draws==expected.draws&&
    report.draws_requested==2&&report.draws_attempted==2&&report.proposals_completed==2&&
    report.proposals_retained==2&&!report.duplicates&&report.eligible_moves[0]==6&&report.eligible_moves[1]==6);
  for(unsigned i=0;i<2;++i) {
    const auto& row=report.proposals[i];CHECK(row.slot==i&&row.ordinal==expected.proposal_ordinals[i]&&
      row.cut==expected.chosen[i].cut&&row.target==expected.chosen[i].target&&row.retained&&
      row.initial_rng_state==expected.proposal_initial[i]&&row.final_rng_state==expected.proposal_final[i]&&
      row.rng_draws==expected.proposal_draws[i]&&row.score==expected.single[i].total&&row.ua_score==expected.single[i].ua&&row.work);
  }
  CHECK(report.work==report.seed_work+report.proposal_work+report.enrichment_work+
    report.probe_work+report.rebase_work+report.final_work+report.control_work);
}
uint64_t sampled_strict(const char* path,const char* bank_path,const char* witness_path,
    const t::data& data,storage_backend backend,bool bnb) {
  t::stage="rejection selector stream continues into real donors and strict collective adoption";
  memory_budget memory{64*mib};uint64_t full_work{};t::prediction expected{};
  {
    l::workspace workspace{memory,t::options(backend)};error err{};const auto carrier=t::load(workspace,"carrier",path);
    const auto* source=workspace.rs_fold_view(carrier,err);CHECK(source);const auto original=t::read(*source);
    expected=t::predict(original,data,t::rejection_seed,6,6);
    CHECK(expected.ordinal==1&&expected.selection_draws==2&&expected.selection_state==t::increment&&
      expected.baseline.total==4&&!expected.baseline.ua&&expected.single[0].total==3&&!expected.single[0].ua&&
      expected.single[1].total==3&&!expected.single[1].ua&&expected.joint.total==2&&!expected.joint.ua);
    rs_part_joint_limits limits{};limits.bnb=bnb;limits.kernel.tile_classes=2;
    l::rs_part_bank_handle bank{};l::rs_fold_handle winner{};l::resident_rs_sampled_round_report report{};
    CHECK(workspace.create_rs_sampled_round("winner","bank",carrier,t::rejection_seed,2,6,6,limits,bank,winner,report,err));
    selected_trace(report.selection,original,6,6,t::rejection_seed);round_trace(report.round,expected);
    CHECK(report.status==rs_status::complete&&report.attempted&&report.completed&&report.published&&
      !report.no_eligible&&!report.cancelled&&same(report.source,carrier)&&same(report.bank,bank)&&same(report.result,winner)&&
      report.seed==t::rejection_seed&&report.initial_rng_state==t::rejection_seed&&report.draws_requested==2&&
      report.final_rng_state==expected.final_state&&report.rng_draws==expected.selection_draws+expected.draws&&
      report.selection_work==report.selection.work&&report.preparation_work==report.preparation.work&&
      report.round_work==report.round.work&&report.binding_work&&report.control_work&&
      report.work==report.selection_work+report.binding_work+report.preparation_work+report.round_work+report.control_work&&
      report.preparation.completed&&!report.preparation.published&&report.preparation.after.mode==l::rs_part_bank_mode::partitioned&&
      report.round.completed&&report.round.published&&report.round.enriched&&report.round.adopted&&report.round.context_rebuilt&&
      report.round.seed_verification.completed&&report.round.seed_verification.score==4&&!report.round.seed_verification.ua_score&&
      report.round.optimization.completed&&report.round.optimization.optimal&&report.round.optimization.verified&&
      report.round.optimization.derivations==4&&report.round.optimization.selected_derivation==3&&
      report.round.optimization.baseline_total==4&&report.round.optimization.score==2&&!report.round.optimization.ua_score&&
      report.round.optimization.bnb==bnb&&report.round.final_verification.completed&&
      report.round.final_verification.score==2&&!report.round.final_verification.ua_score&&
      report.round.after.mode==l::rs_part_bank_mode::partitioned&&report.round.after.donor_count==3&&report.round.after.version==4&&
      report.round.after.family.derivations==4&&report.round.after.family.slot_options[0]==2&&
      report.round.after.family.slot_options[1]==2&&report.round.rebase_preparation.seed_verified&&
      report.round.rebase_preparation.seed_score==2&&!report.round.rebase_preparation.seed_ua_score&&
      report.reserved_bytes>memory.current());
    // The cap is later exercised at exactly this completed trajectory minus1.
    full_work=report.work;const auto current=t::read(*workspace.rs_fold_view(winner,err));
    CHECK(t::equal(current,current.root,expected.combined,expected.combined.root)&&
      t::outside(original,original.root,current,current.root,t::members(original,expected.cut))&&
      t::equal(original,original.root,t::read(*source),source->root()));
    fixed_score(workspace,winner,data,18,2,0);CHECK(workspace.drop_rs_fold(carrier,err));
    l::resident_rs_part_bank_checkpoint_report saved{};
    CHECK(workspace.checkpoint_rs_part_bank(bank,bank_path,{},saved,err)&&saved.completed&&saved.published);
    CHECK(workspace.retire_rs_part_bank(bank,err));fixed_score(workspace,winner,data,18,2,0);
    l::resident_rs_checkpoint_report checkpoint{};
    CHECK(workspace.rs_checkpoint(winner,witness_path,{},checkpoint,err)&&checkpoint.checkpoint.completed&&
      checkpoint.checkpoint.verified&&checkpoint.checkpoint.published);
    CHECK(workspace.drop_rs_fold(winner,err));t::empty(workspace);
    l::rs_part_bank_handle restored{};l::resident_rs_part_bank_restore_report resumed{};
    CHECK(workspace.restore_rs_part_bank("restored",bank_path,{},restored,resumed,err)&&resumed.completed&&resumed.published);
    l::rs_part_bank_stats stats{};CHECK(workspace.inspect_rs_part_bank(restored,stats,err)&&
      stats.mode==l::rs_part_bank_mode::partitioned&&stats.version==4&&stats.donor_count==3&&stats.family.derivations==4);
    l::rs_fold_handle queried{};l::resident_rs_part_bank_query_report query{};
    CHECK(workspace.create_rs_part_bank_joint("query",restored,{},queried,query,err)&&query.optimization.completed&&
      query.optimization.selected_derivation==0&&query.optimization.selected_identity&&query.optimization.score==2&&
      !query.optimization.ua_score&&query.optimization.derivations==4);
    CHECK(workspace.retire_rs_part_bank(restored,err));fixed_score(workspace,queried,data,18,2,0);
    CHECK(workspace.drop_rs_fold(queried,err));t::empty(workspace);
  }CHECK(!memory.current());
  t::stage="existing explicit round raw-seed contract matches selected continued stream";
  {
    l::workspace workspace{memory,t::options(backend)};error err{};const auto carrier=t::load(workspace,"carrier",path);
    char name[48]{};t::leaf_name(6,name);l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report bound{};
    CHECK(workspace.begin_rs_part_bank("explicit",carrier,{t::text(name),6},{},l::rs_part_bank_mode::partitioned,bank,bound,err));
    l::rs_fold_handle winner{};l::resident_rs_part_bank_round_report report{};rs_part_joint_limits limits{};limits.bnb=bnb;
    CHECK(workspace.create_rs_part_bank_round("old",bank,expected.selection_state,2,limits,winner,report,err));
    round_trace(report,expected);CHECK(report.optimization.score==2&&report.adopted&&report.after.family.derivations==4);
    const auto actual=t::read(*workspace.rs_fold_view(winner,err));CHECK(t::equal(actual,actual.root,expected.combined,expected.combined.root));
    CHECK(workspace.drop_rs_fold(carrier,err)&&workspace.drop_rs_fold(winner,err));
    // Bank owns its retained identity/contributors after both named folds retire.
    l::rs_fold_handle retained{};l::resident_rs_part_bank_query_report fresh{};
    CHECK(workspace.create_rs_part_bank_joint("retained",bank,{},retained,fresh,err)&&fresh.optimization.score==2);
    CHECK(workspace.retire_rs_part_bank(bank,err));fixed_score(workspace,retained,data,18,2,0);
    CHECK(workspace.drop_rs_fold(retained,err));t::empty(workspace);
  }CHECK(!memory.current());
  {
    l::workspace workspace{memory,t::options(backend)};error err{};const auto witness=t::load(workspace,"reloaded",witness_path);
    fixed_score(workspace,witness,data,18,2,0);CHECK(workspace.drop_rs_fold(witness,err));t::empty(workspace);
  }CHECK(!memory.current()&&!unlink(bank_path)&&!unlink(witness_path));return full_work;
}
void no_eligible(const char* path,const t::data& data,storage_backend backend,uint64_t min,uint64_t max) {
  t::stage="completed empty locus domain consumes no RNG and publishes no bank or owned object";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto* fold=workspace.rs_fold_view(source,err);CHECK(fold);const auto original=t::read(*fold);
    CHECK(!t::eligible(original,min,max).count);const auto before=t::snapshot(workspace);
    const l::rs_part_bank_handle bank_sentinel{91,nullptr};const l::rs_fold_handle fold_sentinel{93,97,nullptr};
    auto bank=bank_sentinel;auto result=fold_sentinel;l::resident_rs_sampled_round_report report{};
    CHECK(workspace.create_rs_sampled_round("none","emptybank",source,27,2,min,max,{},bank,result,report,err)&&
      report.status==rs_status::complete&&report.completed&&report.no_eligible&&!report.published&&!report.cancelled&&
      report.selection.completed&&report.selection.prepared&&report.selection.no_eligible&&!report.selection.selected&&
      !report.selection.eligible_loci&&!report.selection.rng_draws&&!report.rng_draws&&report.initial_rng_state==27&&
      report.final_rng_state==27&&report.selection.selected_cut==none&&report.selection.selected_ordinal==none&&
      !report.selection.draw_work&&!report.selection.select_work&&report.selection.scan_work&&
      !report.binding_work&&!report.preparation_work&&!report.round_work&&!report.preparation.attempted&&!report.round.attempted&&
      same(bank,bank_sentinel)&&same(result,fold_sentinel));
    inventory_equal(before,t::snapshot(workspace));CHECK(t::equal(original,original.root,t::read(*fold),fold->root()));
    const auto value=t::score(original,data);fixed_score(workspace,source,data,original.leaves,value.total,value.ua);
    CHECK(workspace.drop_rs_fold(source,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void rejected(l::workspace& workspace,l::rs_fold_handle source,uint64_t seed,uint64_t draws,uint64_t min,uint64_t max,
    rs_part_joint_limits limits,errc code,rs_status status,bool cancelled=false,const char* dest="denied",const char* bankname="bank") {
  const auto before=t::snapshot(workspace);error err{};const auto* fold=workspace.rs_fold_view(source,err);CHECK(fold);
  const auto original=t::read(*fold);const l::rs_part_bank_handle bank_sentinel{81,nullptr};
  const l::rs_fold_handle result_sentinel{83,85,nullptr};auto bank=bank_sentinel;auto result=result_sentinel;
  l::resident_rs_sampled_round_report report{};
  CHECK(!workspace.create_rs_sampled_round(dest,bankname,source,seed,draws,min,max,limits,bank,result,report,err)&&
    err.code==code&&report.status==status&&report.cancelled==cancelled&&!report.completed&&!report.published&&!report.no_eligible&&
    !report.round.published&&!report.round.enriched&&!report.round.adopted&&!report.round.context_rebuilt&&
    same(bank,bank_sentinel)&&same(result,result_sentinel));
  inventory_equal(before,t::snapshot(workspace));CHECK(t::equal(original,original.root,t::read(*fold),fold->root()));
}
void failures(const char* path,uint64_t full_work,storage_backend backend) {
  t::stage="one cumulative work cap, class/source/memory limits, cancellation and atomic namespace failures";
  for(unsigned mode=0;mode<6;++mode) {
    memory_budget memory{64*mib};{
      auto options=t::options(backend);
      // Enough for the initial source and private preparation; insufficient
      // for all requested persistent holder LIMITS plus controller overlap.
      if(mode==5)options.aggregate_bytes=memory.limit()+options.output_bytes+2*options.controller_bytes+options.score_bytes;
      l::workspace workspace{memory,options};error err{};const auto source=t::load(workspace,"source",path);
      rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;ogi::stop_source stop{};
      if(mode==0)limits.kernel.work.max_work=0;
      if(mode==1){CHECK(full_work);limits.kernel.work.max_work=full_work-1;}
      if(mode==2)limits.kernel.max_classes=1;
      if(mode==3){CHECK(stop.request_stop());limits.kernel.cancellation=stop.get_token();}
      rejected(workspace,source,t::rejection_seed,mode==4?64:2,6,6,limits,errc::resource_limit,rs_status::incomplete,mode==3);
      if(!mode) {
        rejected(workspace,source,0,0,6,6,{},errc::malformed,rs_status::invalid);
        rejected(workspace,source,0,65,6,6,{},errc::malformed,rs_status::invalid);
        rejected(workspace,source,0,2,0,6,{},errc::invalid_graph,rs_status::invalid);
        rejected(workspace,source,0,2,7,6,{},errc::invalid_graph,rs_status::invalid);
        rejected(workspace,source,0,2,6,6,{},errc::malformed,rs_status::invalid,false,"same","same");
        rejected(workspace,source,0,2,6,6,{},errc::invalid_graph,rs_status::invalid,false,"source","bank");
        rejected(workspace,source,0,2,6,6,{},errc::invalid_graph,rs_status::invalid,false,"denied","source");
        rs_part_joint_limits invalid{};invalid.cache_right=true;
        rejected(workspace,source,0,2,6,6,invalid,errc::invalid_graph,rs_status::invalid);
        char name[48]{};t::leaf_name(6,name);l::rs_part_bank_handle existing{};l::resident_rs_part_bank_report prepared{};
        CHECK(workspace.begin_rs_part_bank("occupied",source,{t::text(name),6},{},l::rs_part_bank_mode::partitioned,existing,prepared,err));
        rejected(workspace,source,0,2,6,6,{},errc::invalid_graph,rs_status::invalid);
        CHECK(workspace.retire_rs_part_bank(existing,err));
      }
      CHECK(workspace.drop_rs_fold(source,err));t::empty(workspace);
    }CHECK(!memory.current());
  }
}
void singleton_round(const char* path,const t::data& data,storage_backend backend) {
  t::stage="singleton locus keeps raw seed identity and exact first-TOTAL on neutral full observations";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto original=t::read(*workspace.rs_fold_view(source,err));const auto expected=t::predict(original,data,31,6,6);
    CHECK(!expected.selection_draws&&expected.selection_state==31&&!expected.baseline.total&&!expected.joint.total);
    l::rs_part_bank_handle bank{};l::rs_fold_handle result{};l::resident_rs_sampled_round_report report{};
    CHECK(workspace.create_rs_sampled_round("neutral","bank",source,31,2,6,6,{},bank,result,report,err));
    selected_trace(report.selection,original,6,6,31);round_trace(report.round,expected);
    CHECK(report.completed&&report.published&&!report.round.adopted&&!report.round.context_rebuilt&&
      report.round.enriched&&report.round.ties==2&&!report.round.better&&!report.round.worse&&
      report.round.optimization.selected_derivation==0&&report.round.optimization.selected_identity&&
      !report.round.optimization.score&&!report.round.optimization.ua_score&&report.round.after.family.derivations==4&&
      report.round.after.version==3&&report.round.after.donor_count==2&&report.rng_draws==expected.draws);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.retire_rs_part_bank(bank,err));fixed_score(workspace,result,data,8,0,0);
    CHECK(workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current());
}
} // namespace

int main() {
  const auto strict=t::strict_data(),neutral=t::neutral_data(),weighted=t::weighted_data();
  char directory[]="/tmp/ogi-rs-sampled-XXXXXX";CHECK(mkdtemp(directory));char paths[7][180]{};
  for(unsigned i=0;i<7;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/sampled-%u.pb",directory,i)>0);
  t::write_fixture(paths[0],t::three_loci(),strict);t::write_fixture(paths[1],t::two_loci(),weighted);
  t::write_fixture(paths[2],t::singleton(),neutral);t::write_fixture(paths[3],t::comb(),strict);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  for(const auto backend:backends) {
    native_selector(paths[0],strict,backend,3,6,6);native_selector(paths[1],weighted,backend,2,6,8);
    native_selector(paths[2],neutral,backend,1,6,6);
    uint64_t bnb_work{};for(unsigned bnb=0;bnb<2;++bnb) {
      const auto work=sampled_strict(paths[0],paths[4],paths[5],strict,backend,bool(bnb));if(bnb)bnb_work=work;
    }
    failures(paths[0],bnb_work,backend);singleton_round(paths[2],neutral,backend);
    no_eligible(paths[0],strict,backend,18,18);no_eligible(paths[0],strict,backend,5,5);
    no_eligible(paths[3],strict,backend,6,18);
  }
  for(unsigned i=0;i<4;++i)CHECK(!unlink(paths[i]));CHECK(!rmdir(directory));
  puts("RS sampled round: exact uniform loci and continued rejection stream, coherent strict adoption, honest bounded outcomes and owned retirement hold");
}
