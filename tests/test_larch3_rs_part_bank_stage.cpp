#include "rs_part_bank_stage_fixture.hpp"
#include <ogi_phylo/rs_part_family.hpp>
#include <unistd.h>

namespace {
namespace s=rs_part_bank_stage_test;
namespace o=rs_part_bank_objective_test;
namespace q=rs_part_bank_continuation_test;
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t mib=t::mib,none=t::none;
#define CHECK(x) STAGE_CHECK(x)
l::rs_part_bank_stats inspect(l::workspace& workspace,l::rs_part_bank_handle bank) {
  error err{};l::rs_part_bank_stats out{};CHECK(workspace.inspect_rs_part_bank(bank,out,err));return out;
}
void stable(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& b) {
  CHECK(a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&a.version==b.version&&
    a.donor_count==b.donor_count&&a.anchor_cut==b.anchor_cut&&a.family.derivations==b.family.derivations&&
    a.cursor_available==b.cursor_available&&a.next_rng_state==b.next_rng_state&&a.lineage_rounds==b.lineage_rounds&&
    a.family.seed_score==b.family.seed_score&&a.family.seed_ua_score==b.family.seed_ua_score&&
    a.owned_bytes==b.owned_bytes&&a.reserved_bytes==b.reserved_bytes);
}
l::rs_part_bank_handle begin(l::workspace& workspace,l::rs_fold_handle source,const o::bank& model,l::rs_part_bank_mode mode,uint64_t cap=64) {
  error err{};const auto* view=workspace.rs_fold_view(source,err);CHECK(view);q::same_ids(t::read(*view),model.language.carrier);
  char name[48]{};t::leaf_name(6,name);rs_part_family_limits limits{};limits.max_sources=cap;
  l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report report{};
  CHECK(workspace.begin_rs_part_bank("bank",source,{t::text(name),6},limits,mode,bank,report,err));return bank;
}
void verify(l::workspace& workspace,l::rs_fold_handle result,const o::round& model,const t::data& data) {
  error err{};const auto* fold=workspace.rs_fold_view(result,err);CHECK(fold);q::same_ids(t::read(*fold),model.science.winner);
  t::observations(*fold,data,18);l::resident_rs_score_report score{};
  CHECK(workspace.rs_score(result,{},score,err)&&score.scoring.completed&&score.scoring.score==model.science.best.total&&score.scoring.ua_score==model.science.best.ua);
}
void perform(l::workspace& workspace,l::rs_part_bank_handle bank,const o::round& model,const t::data& data,const char* name,
    l::rs_fold_handle& result,l::resident_rs_part_bank_round_report& report,bool bnb=true) {
  error err{};rs_part_joint_limits limits{};limits.bnb=bnb;limits.kernel.tile_classes=2;
  CHECK(model.science.continued?workspace.create_rs_part_bank_round(name,bank,2,limits,result,report,err):
    workspace.create_rs_part_bank_round(name,bank,model.science.initial_rng_state,2,limits,result,report,err));
  CHECK(report.completed&&report.published&&report.status==rs_status::complete&&!report.cancelled);
  s::trace(report,model);q::cursor_equal(inspect(workspace,bank),model.after.language);verify(workspace,result,model,data);
}
void save(l::workspace& workspace,l::rs_part_bank_handle bank,const char* path) {
  error err{};l::resident_rs_part_bank_checkpoint_report report{};
  CHECK(workspace.checkpoint_rs_part_bank(bank,path,l::rs_part_bank_checkpoint_policy::continuation,{},report,err)&&report.completed&&report.published);
}
void same_file(const char* a,const char* b) {
  FILE* x=fopen(a,"rb"),*y=fopen(b,"rb");CHECK(x&&y);
  for(;;){const auto u=fgetc(x),v=fgetc(y);CHECK(u==v);if(u==EOF)break;}
  CHECK(!ferror(x)&&!ferror(y)&&!fclose(x)&&!fclose(y));
}
void row(l::workspace& workspace,l::rs_part_bank_handle bank,uint64_t partition,uint64_t a,uint64_t b,
    uint64_t options_a,uint64_t options_b,uint64_t offset,uint64_t count) {
  error err{};rs_part_partition_metrics actual{};CHECK(workspace.inspect_rs_part_bank_partition(bank,partition,actual,err)&&
    actual.slot_leaves[0]==a&&actual.slot_leaves[1]==b&&actual.slot_options[0]==options_a&&actual.slot_options[1]==options_b&&
    actual.derivation_offset==offset&&actual.derivations==count);
}
void complete_family_control(const rs_fold& carrier,const rs_fold* const* donors,size_t count,const o::round& prediction,
    const t::data& data,storage_backend backend,const rs_fold* extra=nullptr) {
  memory_budget owner{32*mib},query{16*mib},output{16*mib};{
    rs_part_family family{};rs_part_family_metrics prepared{};error err{};
    const auto cut=t::find(prediction.before.language.carrier,prediction.before.language.anchor);
    CHECK(family.initialize_partitioned(carrier,cut,donors,count,owner,query,{},prepared,err));
    const auto expected_count=prediction.science.derivations+uint64_t(extra!=nullptr);
    CHECK(prepared.derivations==expected_count&&prepared.partition_count==(extra?2u:1u));
    const auto options=q::language(prediction.after.language);uint64_t ordinal{};
    for(unsigned partition=0;partition<(extra?2u:1u);++partition) {
      const auto left=partition?1u:options.count[0],right=partition?1u:options.count[1];
      for(unsigned a=0;a<left;++a)for(unsigned b=0;b<right;++b,++ordinal) {
        rs_fold display{};rs_part_display_metrics report{};
        CHECK(family.materialize_display(partition,a,b,display,{.memory=&output,.storage=backend},query,{},report,err)&&
          report.completed&&report.verified&&report.materialized&&report.partition==partition&&report.derivation==ordinal&&
          report.partition_derivation==uint64_t(a)*right+b);
        const auto expected=partition?t::read(*extra):prediction.science.family[ordinal];
        q::same_ids(t::read(display),expected);t::observations(display,data,18);const auto value=t::score(expected,data);
        CHECK(report.score==value.total&&report.ua_score==value.ua&&report.verification.completed&&!query.current());
      }
    }CHECK(ordinal==expected_count);
  }CHECK(!owner.current()&&!query.current()&&!output.current());
}
void generated_sources(const rs_fold& source,const o::round& model,rs_fold (&donors)[2],memory_budget& a,memory_budget& b,
    memory_budget& query,storage_backend backend) {
  memory_budget* owners[]{&a,&b};error err{};auto state=model.science.initial_rng_state;
  const auto cut=t::find(model.before.language.carrier,model.before.language.anchor);
  for(unsigned i=0;i<2;++i) {
    rs_locus_proposal_metrics report{};CHECK(donors[i].spr_locus_proposal_from(source,cut,i,state,
      {.memory=owners[i],.storage=backend},query,{},report,err)&&report.completed&&report.verified);
    q::same_ids(t::read(donors[i]),model.science.proposals[i].tree);
  }CHECK(state==model.science.final_rng_state&&!query.current());
}
void cases(const char* path,const char* mid,const char* warm_wire,const char* cold_wire,const o::bank& base,const t::data& data,
    uint64_t seed,s::pattern kind,storage_backend backend,l::rs_part_bank_mode mode,bool bnb) {
  t::stage="grow-hit, hit-genuine-RIGHTgrow and all-hit preserve full current language and first-TOTAL";
  const auto first=o::forecast(base,data,seed),next=o::forecast(first.after,data,first.science.final_rng_state,true);
  s::check_order(first.after.language,next,kind,data);const auto cold_before=o::cold(first.after);
  const auto cold=o::forecast(cold_before,data,first.science.final_rng_state,true);
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,mode);l::rs_fold_handle a{},b{};l::resident_rs_part_bank_round_report report{};
    perform(workspace,bank,first,data,"first",a,report,bnb);save(workspace,bank,mid);
    perform(workspace,bank,next,data,"next",b,report,bnb);
    CHECK(report.family_stages_skipped==next.hits);save(workspace,bank,warm_wire);
    const auto options=q::language(next.after.language);row(workspace,bank,0,3,3,options.count[0],options.count[1],0,next.science.derivations);
    const auto* carrier=workspace.rs_fold_view(source,err);CHECK(carrier);
    memory_budget first_a{16*mib},first_b{16*mib},next_a{16*mib},next_b{16*mib},query{16*mib};{
      rs_fold initial_donors[2]{},following_donors[2]{};
      generated_sources(*carrier,first,initial_donors,first_a,first_b,query,backend);
      generated_sources(*carrier,next,following_donors,next_a,next_b,query,backend);
      const rs_fold* actual_sources[4]{&initial_donors[0],&initial_donors[1]};size_t count=2;
      for(unsigned i=0;i<2;++i)if(next.science.proposals[i].retained)actual_sources[count++]=&following_donors[i];
      complete_family_control(*carrier,actual_sources,count,next,data,backend);
    }CHECK(!first_a.current()&&!first_b.current()&&!next_a.current()&&!next_b.current()&&!query.current());
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err)&&workspace.retire_rs_part_bank(bank,err));
    verify(workspace,b,next,data);CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
  }CHECK(!memory.current());
  {
    l::workspace workspace{memory,t::options(backend)};error err{};l::rs_part_bank_handle bank{};l::resident_rs_part_bank_restore_report restored{};
    CHECK(workspace.restore_rs_part_bank("restored",mid,{},bank,restored,err)&&restored.completed);l::rs_fold_handle b{};
    l::resident_rs_part_bank_round_report report{};perform(workspace,bank,cold,data,"cold",b,report,bnb);
    CHECK(!report.family_stages_skipped&&report.proposals_fresh_scored==2&&report.proposals[0].family_stage_work&&report.proposals[1].family_stage_work);
    save(workspace,bank,cold_wire);CHECK(workspace.retire_rs_part_bank(bank,err));verify(workspace,b,cold,data);
    CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
  }CHECK(!memory.current());same_file(warm_wire,cold_wire);CHECK(!unlink(mid)&&!unlink(warm_wire)&&!unlink(cold_wire));
}
void later_partition_offset(const char* path,const char* other_path,const o::bank& base,const t::data& data,uint64_t seed,storage_backend backend) {
  t::stage="genuine RIGHT growth inserts A0B2 and shifts a later partition offset4-to6";
  const auto first=o::forecast(base,data,seed),next=o::forecast(first.after,data,first.science.final_rng_state,true);
  CHECK(next.reused[0]&&!next.reused[1]&&next.science.proposals[1].retained);s::check_order(first.after.language,next,s::pattern::hit_right_growth,data);
  const auto alternative=s::other_partition(base);CHECK(t::score(alternative,data).total==3);t::write_fixture(other_path,q::raw_tree(alternative),data);
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned);l::rs_fold_handle a{},b{};
    l::resident_rs_part_bank_round_report report{};perform(workspace,bank,first,data,"first",a,report);
    const auto incoming=t::load(workspace,"other",other_path);l::resident_rs_part_bank_report added{};
    CHECK(workspace.add_rs_part_bank(bank,incoming,{},added,err)&&added.completed&&added.changed);
    const auto before=inspect(workspace,bank);CHECK(before.family.partition_count==2&&before.family.derivations==5&&before.donor_count==3&&before.version==4);
    row(workspace,bank,0,3,3,2,2,0,4);row(workspace,bank,1,2,4,1,1,4,1);
    rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;
    CHECK(workspace.create_rs_part_bank_round("next",bank,2,limits,b,report,err)&&report.completed&&report.published&&
      report.family_stages_skipped==1&&report.proposals[0].family_stage_skipped&&!report.proposals[0].family_stage_work&&
      !report.proposals[1].family_stage_skipped&&report.proposals[1].family_stage_work==report.enrichment_work&&
      report.proposals[0].objective_source==next.source[0]&&report.proposals[0].objective_reused&&
      !report.proposals[1].objective_reused&&report.proposals[1].objective_source==none&&
      report.proposals[1].retained&&report.proposals_retained==1&&report.duplicates==1&&!report.adopted&&
      report.before.version==4&&report.after.version==5&&report.after.donor_count==4&&report.after.family.derivations==7&&
      report.optimization.derivations==7&&report.optimization.selected_derivation==0&&report.optimization.score==3&&!report.optimization.ua_score&&
      report.work==report.seed_work+report.proposal_work+report.enrichment_work+report.probe_work+report.rebase_work+report.final_work+report.control_work);
    row(workspace,bank,0,3,3,2,3,0,6);row(workspace,bank,1,2,4,1,1,6,1);
    const auto after=inspect(workspace,bank);CHECK(after.lineage_rounds==2&&after.next_rng_state==next.science.final_rng_state);
    const auto* carrier=workspace.rs_fold_view(source,err);const auto* extra=workspace.rs_fold_view(incoming,err);CHECK(carrier&&extra);
    memory_budget first_a{16*mib},first_b{16*mib},next_a{16*mib},next_b{16*mib},query{16*mib};{
      rs_fold old_donors[2]{},new_donors[2]{};generated_sources(*carrier,first,old_donors,first_a,first_b,query,backend);
      generated_sources(*carrier,next,new_donors,next_a,next_b,query,backend);
      const rs_fold* before_sources[]{&old_donors[0],&old_donors[1],extra};
      const rs_fold* after_sources[]{&old_donors[0],&old_donors[1],extra,&new_donors[1]};
      complete_family_control(*carrier,before_sources,3,first,data,backend,extra);
      complete_family_control(*carrier,after_sources,4,next,data,backend,extra);
      // Native public materialization above checks EVERY exact global display;
      // mathematically old p1 ordinal4 moves behind the new p0 domain to6.
      CHECK(o::whole_equal(t::read(*extra),alternative));
    }CHECK(!first_a.current()&&!first_b.current()&&!next_a.current()&&!next_b.current()&&!query.current());
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(incoming,err)&&workspace.drop_rs_fold(a,err)&&workspace.retire_rs_part_bank(bank,err));
    verify(workspace,b,next,data);CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
  }CHECK(!memory.current()&&!unlink(other_path));
}
void miss_after_adoption(const char* path,const t::data& data,storage_backend backend) {
  t::stage="strict changed-opposite whole miss uses ordinary positive-work admission";
  const auto base=o::original();const auto first=o::forecast(base,data,t::increment),next=o::forecast(first.after,data,t::increment);
  CHECK(first.science.adopted&&first.science.selected==1&&!next.reused[0]&&!next.science.proposals[0].retained);
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned);l::rs_fold_handle a{},b{};l::resident_rs_part_bank_round_report report{};
    perform(workspace,bank,first,data,"first",a,report);perform(workspace,bank,next,data,"next",b,report);
    CHECK(!report.proposals[0].family_stage_skipped&&report.proposals[0].family_stage_work&&report.proposals[0].fresh_score_work);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err)&&workspace.retire_rs_part_bank(bank,err));
    verify(workspace,b,next,data);CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void failures(const char* path,const o::bank& base,const t::data& data,uint64_t seed,bool first_hit,storage_backend backend) {
  t::stage="failed prefix after skip/growth/partial ordinary stage preserves earlier published family, certificates and cursor";
  const auto first=o::forecast(base,data,seed),next=o::forecast(first.after,data,first.science.final_rng_state,true);
  uint64_t whole_work{},prefix{},stage_work{};memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned);l::rs_fold_handle a{},b{};l::resident_rs_part_bank_round_report report{};
    perform(workspace,bank,first,data,"first",a,report);perform(workspace,bank,next,data,"next",b,report);
    whole_work=report.work;stage_work=report.proposals[0].family_stage_work;
    prefix=report.seed_work+report.proposals[0].work+report.proposals[0].family_stage_work+2;
    CHECK(report.proposals[0].family_stage_skipped==first_hit&&whole_work>prefix);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err)&&workspace.drop_rs_fold(b,err)&&workspace.retire_rs_part_bank(bank,err));t::empty(workspace);
  }CHECK(!memory.current());
  for(unsigned mode=0;mode<7;++mode) {
    if(mode==2&&first_hit)continue;
    auto options=t::options(backend);if(mode==6)options.aggregate_bytes=288*mib;
    {
      l::workspace workspace{memory,options};error err{};const auto source=t::load(workspace,"source",path);
      const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned,mode==5?3:64);l::rs_fold_handle a{};
      l::resident_rs_part_bank_round_report report{};perform(workspace,bank,first,data,"first",a,report);
      const auto before=inspect(workspace,bank);const auto inventory=t::snapshot(workspace);rs_part_joint_limits limits{};
      limits.bnb=true;limits.kernel.tile_classes=2;ogi::stop_source stop{};
      if(mode==0)limits.kernel.work.max_work=whole_work-1;if(mode==1)limits.kernel.work.max_work=prefix;
      if(mode==2){CHECK(stage_work>2);limits.kernel.work.max_work=prefix-stage_work+stage_work/2;}
      if(mode==3){CHECK(stop.request_stop());limits.kernel.cancellation=stop.get_token();}
      if(mode==4)limits.kernel.max_classes=1;
      const l::rs_fold_handle sentinel{71,73,nullptr};auto result=sentinel;
      CHECK(!workspace.create_rs_part_bank_round("denied",bank,2,limits,result,report,err)&&err.code==errc::resource_limit&&
        report.status==rs_status::incomplete&&report.cancelled==(mode==3)&&!report.completed&&!report.published&&!report.enriched&&!report.adopted&&
        result.slot==sentinel.slot&&result.generation==sentinel.generation&&result.owner==sentinel.owner);
      stable(before,inspect(workspace,bank));const auto after=t::snapshot(workspace);
      CHECK(after.graph_count==inventory.graph_count&&after.fold_count==inventory.fold_count&&
        after.private_owned_bytes==inventory.private_owned_bytes&&after.private_reserved_bytes==inventory.private_reserved_bytes);
      if(mode==1)CHECK(report.proposals_completed==1&&report.proposals[0].family_stage_skipped==first_hit&&
        report.family_stages_skipped==uint64_t(first_hit)&&report.enrichment_work==report.proposals[0].family_stage_work);
      if(mode==2)CHECK(report.proposals_completed==1&&report.proposals[0].family_stage_work>0&&
        report.proposals[0].family_stage_work<stage_work&&report.enrichment_work==report.proposals[0].family_stage_work);
      if(mode<5) {
        l::rs_fold_handle recovered{};perform(workspace,bank,next,data,"recovered",recovered,report);
        CHECK(workspace.drop_rs_fold(recovered,err));
      }
      CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err)&&workspace.retire_rs_part_bank(bank,err));t::empty(workspace);
    }CHECK(!memory.current());
  }
}
} // namespace

int main() {
  const auto data=s::weighted_data(),opposite=o::opposite_data();const auto base=o::best_input(t::strict_data());
  const s::pattern patterns[]{s::pattern::grow_hit,s::pattern::hit_right_growth,s::pattern::all_hit};uint64_t seeds[3]{};
  for(unsigned i=0;i<3;++i)seeds[i]=s::seed(base,data,patterns[i]);
  char directory[]="/tmp/ogi-rs-stage-XXXXXX";CHECK(mkdtemp(directory));char paths[7][180]{};
  for(unsigned i=0;i<7;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/stage-%u.pb",directory,i)>0);
  t::write_fixture(paths[0],q::raw_tree(base.language.carrier),data);t::write_fixture(paths[1],t::three_loci(),opposite);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  const l::rs_part_bank_mode modes[]{l::rs_part_bank_mode::strict,l::rs_part_bank_mode::partitioned};
  for(const auto backend:backends) {
    for(unsigned i=0;i<3;++i)for(const auto mode:modes)for(unsigned bnb=0;bnb<2;++bnb)
      cases(paths[0],paths[2],paths[3],paths[4],base,data,seeds[i],patterns[i],backend,mode,bool(bnb));
    later_partition_offset(paths[0],paths[5],base,data,seeds[1],backend);
    miss_after_adoption(paths[1],opposite,backend);
    failures(paths[0],base,data,seeds[0],false,backend);failures(paths[0],base,data,seeds[1],true,backend);
  }
  CHECK(!unlink(paths[0])&&!unlink(paths[1])&&!rmdir(directory));
  puts("RS family stage skip: exact certified duplicates, retained staged growth, shifted full order/offsets and atomic prefixes hold");
}
