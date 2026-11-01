#include "rs_sampled_search_fixture.hpp"
#include <unistd.h>

namespace {
namespace s=rs_sampled_search_test;
namespace q=rs_part_bank_continuation_test;
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t mib=t::mib;
#define CHECK(x) SEARCH_CHECK(x)
uint64_t searches{},fresh_public_rounds{};
struct forecast {
  t::literal trees[9]{};t::objective values[9]{};uint64_t seeds[9]{};
  uint64_t cut[8]{},ordinal[8]{},anchor[8]{},eligible[8]{},raw_draws[8]{},selected[8]{};
  q::proposal proposals[8][2]{};
};
forecast predict(const t::literal& original,const t::data& observations,uint64_t seed,unsigned rounds) {
  CHECK(rounds&&rounds<=8);forecast out{};out.trees[0]=q::canonical(original);out.values[0]=t::score(out.trees[0],observations);out.seeds[0]=seed;
  for(unsigned i=0;i<rounds;++i) {
    // Reuse the HELD independently authored literal scorer/RNG/locus/family
    // model. No native report supplies expected choices or objective values.
    const auto step=s::advance(out.trees[i],observations,out.seeds[i],6,6);
    out.trees[i+1]=step.family.winner;out.values[i+1]=step.family.best;out.seeds[i+1]=step.family.final_rng_state;
    out.cut[i]=step.selected_cut;out.ordinal[i]=step.selected_ordinal;out.anchor[i]=step.anchor;out.eligible[i]=step.eligible.count;
    out.raw_draws[i]=step.selection_rng_draws+step.family.rng_draws;out.selected[i]=step.family.selected;
    for(unsigned p=0;p<2;++p)out.proposals[i][p]=step.family.proposals[p];
  }return out;
}
l::rs_fold_handle load(l::workspace& workspace,const char* path,rs_normalization normalization) {
  error err{};l::object_handle raw{};l::rs_fold_handle source{};l::resident_rs_fold_report report{};
  CHECK(workspace.load("raw",path,raw,err)&&workspace.create_rs_fold("source",raw,normalization,{},source,report,err)&&workspace.drop_graph(raw,err));
  return source;
}
void verify(l::workspace& workspace,l::rs_fold_handle result,const t::literal& expected,const t::data& observations) {
  error err{};const auto* view=workspace.rs_fold_view(result,err);CHECK(view);q::same_ids(t::read(*view),expected);t::observations(*view,observations,18);
  const auto value=t::score(expected,observations);l::resident_rs_score_report report{};
  CHECK(workspace.rs_score(result,{},report,err)&&report.scoring.completed&&report.scoring.score==value.total&&report.scoring.ua_score==value.ua);
}
void phases(const l::resident_rs_sampled_search_report& report) {
  CHECK(report.work==report.seed_work+report.selection_work+report.binding_work+report.preparation_work+report.round_work+report.control_work&&
    report.work<=report.max_work&&report.seed_verification.completed&&report.seed_verification.work>0&&
    report.seed_work==report.seed_verification.work&&report.checkpoint_verification.completed);
  uint64_t reused{};
  for(uint64_t i=0;i<report.rounds_attempted;++i) {
    const auto& row=report.steps[i];
    CHECK(row.work==row.selection_work+row.binding_work+row.preparation_work+row.round_work+row.control_work&&
      row.round_seed_validation_work<=row.round_work);
    if(row.round_seed_verified&&row.round_seed_authority!=l::rs_round_seed_authority::fresh)++reused;
  }CHECK(report.seed_reuses==reused);
}
void reused(const l::rs_sampled_search_step& actual,const forecast& expected,unsigned index) {
  CHECK(actual.round_seed_authority==(index?l::rs_round_seed_authority::search_previous_final:l::rs_round_seed_authority::search_initial)&&
    actual.round_seed_verified&&!actual.round_seed_fresh_verified&&!actual.round_seed_work&&actual.round_seed_validation_work==1&&
    actual.round_seed_total==expected.values[index].total&&actual.round_seed_ua==expected.values[index].ua&&
    actual.before_score==expected.values[index].total&&actual.before_ua_score==expected.values[index].ua);
}
uint64_t complete(const l::resident_rs_sampled_search_report& report,const forecast& expected,unsigned rounds,rs_normalization normalization) {
  phases(report);CHECK(report.rounds_attempted==rounds&&report.rounds_completed==rounds&&report.seed_reuses==rounds&&
    report.stop==l::rs_sampled_search_stop::round_limit&&report.outcome==l::rs_sampled_search_outcome::retained_incomplete&&
    report.published&&report.retained&&!report.checkpoint_is_initial&&!report.cancelled&&
    report.seed_verification.resolution==(normalization==rs_normalization::lexical_left_comb?
      rs_resolution::canonical_left_comb:rs_resolution::fixed_binary)&&report.seed_verification.score==expected.values[0].total&&
    report.seed_verification.ua_score==expected.values[0].ua&&report.checkpoint_verification.score==expected.values[rounds].total&&
    report.checkpoint_verification.ua_score==expected.values[rounds].ua&&report.committed_rng_state==expected.seeds[rounds]&&
    report.attempted_rng_state==expected.seeds[rounds]&&report.local_banks_retired==rounds);
  uint64_t raw{};
  for(unsigned i=0;i<rounds;++i) {
    const auto& row=report.steps[i];reused(row,expected,i);
    CHECK(row.completed&&row.selection.completed&&row.selection.selected&&row.selection.selected_cut==expected.cut[i]&&
      row.selection.selected_ordinal==expected.ordinal[i]&&row.selection.eligible_loci==expected.eligible[i]&&
      row.initial_rng_state==expected.seeds[i]&&row.final_rng_state==expected.seeds[i+1]&&row.rng_draws==expected.raw_draws[i]&&
      row.score==expected.values[i+1].total&&row.ua_score==expected.values[i+1].ua&&row.derivations==4&&
      row.selected_derivation==expected.selected[i]&&row.adopted==(expected.values[i+1].total<expected.values[i].total)&&
      row.context_rebuilt==row.adopted&&row.preparation_work&&row.round_work&&row.proposals_completed==2);
    for(unsigned p=0;p<2;++p) {
      const auto& actual=row.proposals[p];const auto& predicted=expected.proposals[i][p];
      CHECK(actual.slot==predicted.slot&&actual.ordinal==predicted.ordinal&&actual.cut==predicted.chosen.cut&&actual.target==predicted.chosen.target&&
        actual.initial_rng_state==predicted.initial_rng_state&&actual.final_rng_state==predicted.final_rng_state&&
        actual.score==predicted.value.total&&actual.ua_score==predicted.value.ua&&actual.retained==predicted.retained);
    }raw+=row.rng_draws;
  }CHECK(report.rng_draws_attempted==raw&&report.rng_draws_completed==raw);
  CHECK(report.seed_witness_copy_bytes%(rounds+1)==0);
  const auto packet=report.seed_witness_copy_bytes/(rounds+1);
  CHECK(packet>=sizeof(rs_score_metrics)+sizeof(const rs_fold*)&&packet<=sizeof(rs_score_metrics)+64);return packet;
}
l::rs_sampled_search_outcome search(l::workspace& workspace,const char* name,l::rs_fold_handle source,uint64_t seed,unsigned rounds,
    rs_part_joint_limits limits,l::rs_fold_handle& result,l::resident_rs_sampled_search_report& report,error& err,uint64_t min=6,uint64_t max=6) {
  ++searches;return workspace.create_rs_sampled_search(name,source,seed,rounds,2,min,max,limits,result,report,err);
}
void run_case(const char* path,const char* saved,const t::literal& original,const t::data& observations,uint64_t seed,unsigned rounds,
    storage_backend backend,rs_normalization normalization,bool bnb,bool public_score=false) {
  t::stage="private completed native WHOLE origins, exact current retarget and zero repeated score execution";
  const auto expected=predict(original,observations,seed,rounds);memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=load(workspace,path,normalization);
    if(public_score)verify(workspace,source,expected.trees[0],observations);
    l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=bnb;limits.kernel.tile_classes=2;
    CHECK(search(workspace,"result",source,seed,rounds,limits,result,report,err)==l::rs_sampled_search_outcome::retained_incomplete);
    (void)complete(report,expected,rounds,normalization);
    CHECK(workspace.drop_rs_fold(source,err));verify(workspace,result,expected.trees[rounds],observations);
    if(saved) {
      l::resident_rs_checkpoint_report checkpoint{};CHECK(workspace.rs_checkpoint(result,saved,{},checkpoint,err)&&checkpoint.completed&&checkpoint.checkpoint.published);
    }
    CHECK(workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void fresh(const l::resident_rs_part_bank_round_report& report,const t::objective& expected) {
  ++fresh_public_rounds;CHECK(report.seed_authority==l::rs_round_seed_authority::fresh&&report.seed_verified&&
    report.seed_total==expected.total&&report.seed_ua==expected.ua&&!report.seed_validation_work&&
    report.seed_verification.prepared&&report.seed_verification.completed&&report.seed_verification.status==rs_status::complete&&
    report.seed_verification.score==expected.total&&report.seed_verification.ua_score==expected.ua&&
    report.seed_verification.work>0&&report.seed_work==report.seed_verification.work);
}
void public_fresh(const char* path,const s::trajectory& original,const t::data& observations,storage_backend backend) {
  t::stage="public sampled, explicit and continued rounds never derive private authority from an equal/report/owned fold";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    l::rs_fold_handle searched{};l::resident_rs_sampled_search_report outer{};rs_part_joint_limits limits{};limits.bnb=true;
    CHECK(search(workspace,"searched",source,original.seed,1,limits,searched,outer,err)==l::rs_sampled_search_outcome::retained_incomplete);
    verify(workspace,searched,original.rows[0].family.winner,observations);
    const auto second=s::advance(original.rows[0].family.winner,observations,original.rows[0].family.final_rng_state,6,6);
    l::rs_part_bank_handle bank{};l::rs_fold_handle sampled{};l::resident_rs_sampled_round_report sample{};
    CHECK(workspace.create_rs_sampled_round("public_sample","bank",searched,second.initial_rng_state,2,6,6,limits,bank,sampled,sample,err));
    fresh(sample.round,second.family.baseline);q::trace(sample.round,second.family);
    CHECK(workspace.retire_rs_part_bank(bank,err)&&workspace.drop_rs_fold(sampled,err));
    char name[48]{};unsigned first_leaf{};while(!(original.rows[0].anchor&(uint64_t{1}<<first_leaf)))++first_leaf;t::leaf_name(first_leaf,name);
    l::resident_rs_part_bank_report prepared{};
    CHECK(workspace.begin_rs_part_bank("bank",source,{t::text(name),6},{},l::rs_part_bank_mode::partitioned,bank,prepared,err));
    l::rs_fold_handle first{},next{};l::resident_rs_part_bank_round_report report{};
    CHECK(workspace.create_rs_part_bank_round("first",bank,original.rows[0].selection_final_rng_state,2,limits,first,report,err));
    fresh(report,original.rows[0].family.baseline);q::trace(report,original.rows[0].family);
    const auto continued=q::advance(original.rows[0].family.after,observations,original.rows[0].family.final_rng_state,true);
    CHECK(workspace.create_rs_part_bank_round("next",bank,2,limits,next,report,err));fresh(report,continued.baseline);q::trace(report,continued);
    CHECK(workspace.retire_rs_part_bank(bank,err)&&workspace.drop_rs_fold(first,err)&&workspace.drop_rs_fold(next,err)&&
      workspace.drop_rs_fold(searched,err)&&workspace.drop_rs_fold(source,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void censored(const char* path,const t::literal& original,const t::data& observations,uint64_t seed,storage_backend backend) {
  t::stage="a reused inner seed in a later failed attempt never advances committed WHOLE/RNG checkpoint";
  const auto expected=predict(original,observations,seed,2);uint64_t work{},round_work{},packet{};
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=true;
    CHECK(search(workspace,"full",source,seed,2,limits,result,report,err)==l::rs_sampled_search_outcome::retained_incomplete);
    packet=complete(report,expected,2,rs_normalization::input_order_left_comb);work=report.work;round_work=report.steps[1].round_work;
    CHECK(work>round_work&&round_work>2&&workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current());{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=true;
    limits.kernel.work.max_work=work-round_work/2;
    CHECK(search(workspace,"prefix",source,seed,2,limits,result,report,err)==l::rs_sampled_search_outcome::retained_incomplete&&
      report.stop==l::rs_sampled_search_stop::resource_limit&&report.stop_error.code==errc::resource_limit&&
      report.rounds_completed==1&&report.rounds_attempted==2&&report.seed_reuses==2&&!report.steps[1].completed&&
      report.seed_witness_copy_bytes==2*packet&&report.committed_rng_state==expected.seeds[1]&&
      report.rng_draws_attempted>=report.rng_draws_completed&&report.checkpoint_verification.score==expected.values[1].total&&
      report.checkpoint_verification.ua_score==expected.values[1].ua);
    phases(report);reused(report.steps[1],expected,1);CHECK(workspace.drop_rs_fold(source,err));verify(workspace,result,expected.trees[1],observations);
    CHECK(workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void initial_checkpoint(const char* path,const t::literal& original,const t::data& observations,uint64_t seed,storage_backend backend,bool limited) {
  t::stage="initial noeligible/resource point stays freshly verified, shareable and independent of inner reuse";
  auto options=t::options(backend);if(limited)options.controller_bytes=1;
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,options};error err{};const auto source=t::load(workspace,"source",path);
    l::rs_fold_handle result{},alias{},joined{};l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=true;
    const auto outcome=search(workspace,"seed",source,seed,2,limits,result,report,err,limited?6:7,limited?6:7);
    CHECK(outcome==(limited?l::rs_sampled_search_outcome::retained_incomplete:l::rs_sampled_search_outcome::no_eligible)&&
      report.checkpoint_is_initial&&!report.seed_reuses&&!report.rounds_completed&&report.seed_verification.completed&&report.seed_work>0&&
      report.checkpoint_verification.completed&&report.checkpoint_verification.score==t::score(original,observations).total);
    phases(report);l::resident_rs_share_report share{};l::resident_rs_union_report unite{};
    CHECK(workspace.share_rs_fold("alias",result,alias,share,err)&&workspace.union_rs_folds("joined",result,alias,{},joined,unite,err)&&
      workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(result,err)&&workspace.drop_rs_fold(alias,err));
    verify(workspace,joined,original,observations);CHECK(workspace.drop_rs_fold(joined,err));t::empty(workspace);
  }CHECK(!memory.current());
}
} // namespace

int main() {
  const auto strict=s::strict_different_fixture(),neutral=s::repeated_fixture();const auto original=q::from_tree(t::three_loci());
  const auto observations=s::observations(),missing=s::neutral_observations();auto with_ua=observations;with_ua.reference[0]=with_ua.reference[6]=1;
  CHECK(t::score(original,with_ua).ua>0&&strict.rows[0].family.adopted&&strict.rows[0].anchor!=strict.rows[1].anchor);
  char directory[]="/tmp/ogi-rs-seed-authority-XXXXXX";CHECK(mkdtemp(directory));char path[4][190]{};
  for(unsigned i=0;i<4;++i)CHECK(snprintf(path[i],sizeof path[i],"%s/authority-%u.pb",directory,i)>0);
  t::write_fixture(path[0],t::three_loci(),observations);t::write_fixture(path[1],t::three_loci(),missing);t::write_fixture(path[2],t::three_loci(),with_ua);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  for(const auto backend:backends) {
    run_case(path[0],path[3],original,observations,strict.seed,2,backend,rs_normalization::input_order_left_comb,true);
    const auto first=predict(original,observations,strict.seed,2);
    run_case(path[3],nullptr,first.trees[2],observations,first.seeds[2],1,backend,rs_normalization::input_order_left_comb,true);CHECK(!unlink(path[3]));
    run_case(path[0],nullptr,original,observations,strict.seed,2,backend,rs_normalization::lexical_left_comb,false);
    run_case(path[1],nullptr,original,missing,neutral.seed,8,backend,rs_normalization::input_order_left_comb,true);
    run_case(path[2],nullptr,original,with_ua,strict.seed,2,backend,rs_normalization::input_order_left_comb,true,true);
    public_fresh(path[0],strict,observations,backend);censored(path[0],original,observations,strict.seed,backend);
    initial_checkpoint(path[0],original,observations,strict.seed,backend,false);initial_checkpoint(path[0],original,observations,strict.seed,backend,true);
  }
  CHECK(!unlink(path[0])&&!unlink(path[1])&&!unlink(path[2])&&!rmdir(directory));
  printf("RS private seed authority: actual search_calls=%llu fresh_public_round_controls=%llu; strict/current/neutral/lexical/nonzeroUA/restore/prefix lifetimes hold\n",
    static_cast<unsigned long long>(searches),static_cast<unsigned long long>(fresh_public_rounds));
}
