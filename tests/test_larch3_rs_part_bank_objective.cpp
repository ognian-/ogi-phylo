#include "rs_part_bank_objective_fixture.hpp"
#include <unistd.h>

namespace {
namespace o=rs_part_bank_objective_test;
namespace q=rs_part_bank_continuation_test;
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t none=t::none,mib=t::mib;
#define CHECK(x) OBJECTIVE_CHECK(x)
l::rs_part_bank_stats inspect(l::workspace& workspace,l::rs_part_bank_handle bank) {
  error err{};l::rs_part_bank_stats stats{};CHECK(workspace.inspect_rs_part_bank(bank,stats,err));return stats;
}
void stable(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& b) {
  CHECK(a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&a.version==b.version&&
    a.anchor_cut==b.anchor_cut&&a.donor_count==b.donor_count&&a.family.derivations==b.family.derivations&&
    a.family.seed_score==b.family.seed_score&&a.family.seed_ua_score==b.family.seed_ua_score&&
    a.cursor_available==b.cursor_available&&a.next_rng_state==b.next_rng_state&&a.lineage_rounds==b.lineage_rounds&&
    a.owned_bytes==b.owned_bytes&&a.reserved_bytes==b.reserved_bytes);
}
l::rs_part_bank_handle begin(l::workspace& workspace,l::rs_fold_handle source,const o::bank& model,l::rs_part_bank_mode mode,
    uint64_t sources=64) {
  error err{};const auto* fold=workspace.rs_fold_view(source,err);CHECK(fold);q::same_ids(t::read(*fold),model.language.carrier);
  char name[48]{};t::leaf_name(6,name);rs_part_family_limits limits{};limits.max_sources=sources;
  l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report report{};
  CHECK(workspace.begin_rs_part_bank("bank",source,{t::text(name),6},limits,mode,bank,report,err));
  q::cursor_equal(inspect(workspace,bank),model.language);return bank;
}
void verify(l::workspace& workspace,l::rs_fold_handle handle,const t::data& data,const o::round& model) {
  error err{};const auto* output=workspace.rs_fold_view(handle,err);CHECK(output);q::same_ids(t::read(*output),model.science.winner);
  t::observations(*output,data,18);l::resident_rs_score_report report{};
  CHECK(workspace.rs_score(handle,{},report,err)&&report.scoring.completed&&
    report.scoring.score==model.science.best.total&&report.scoring.ua_score==model.science.best.ua);
}
uint64_t perform(l::workspace& workspace,l::rs_part_bank_handle bank,const o::round& model,const t::data& data,
    const char* name,l::rs_fold_handle& output,l::resident_rs_part_bank_round_report& report,bool bnb=true) {
  error err{};rs_part_joint_limits limits{};limits.bnb=bnb;limits.kernel.tile_classes=2;
  const bool completed=model.science.continued?workspace.create_rs_part_bank_round(name,bank,2,limits,output,report,err):
    workspace.create_rs_part_bank_round(name,bank,model.science.initial_rng_state,2,limits,output,report,err);
  CHECK(completed&&report.status==rs_status::complete&&report.completed&&report.published&&!report.cancelled);
  o::trace(report,model);q::cursor_equal(inspect(workspace,bank),model.after.language);verify(workspace,output,data,model);return report.work;
}
void save(l::workspace& workspace,l::rs_part_bank_handle bank,const char* path) {
  error err{};l::resident_rs_part_bank_checkpoint_report report{};
  CHECK(workspace.checkpoint_rs_part_bank(bank,path,l::rs_part_bank_checkpoint_policy::continuation,{},report,err)&&
    report.completed&&report.published&&report.wire_version==3&&report.continuation_saved);
}
void same_file(const char* a,const char* b) {
  FILE* x=fopen(a,"rb"),*y=fopen(b,"rb");CHECK(x&&y);
  for(;;){const auto l=fgetc(x),r=fgetc(y);CHECK(l==r);if(l==EOF)break;}
  CHECK(!ferror(x)&&!ferror(y)&&!fclose(x)&&!fclose(y));
}
void primitive(const o::bank& model,const t::data& data,uint64_t seed,storage_backend backend) {
  t::stage="unverified materialization and held fresh wrapper agree with independent full trees, RNG and whole objectives";
  const auto expected=o::forecast(model,data,seed);memory_budget raw_memory{16*mib},source_memory{16*mib},query{16*mib};
  memory_budget first_owner{16*mib},first_fresh{16*mib},second_owner{16*mib},second_fresh{16*mib};
  memory_budget* outputs[]{&first_owner,&first_fresh,&second_owner,&second_fresh};
  {
    rs_fold bare[2]{},fresh[2]{};rs_locus_proposal_metrics materialized[2]{},verified[2]{};
    {
      graph raw{};error err{};CHECK(t::fixture(raw,{.memory=&raw_memory,.storage=backend},err,q::raw_tree(model.language.carrier),data));
      rs_fold source{};rs_fold_metrics prepared{};
      CHECK(source.initialize(raw,{.memory=&source_memory,.storage=backend},rs_normalization::input_order_left_comb,{},prepared,err));
      q::same_ids(t::read(source),model.language.carrier);const auto anchor=t::find(model.language.carrier,model.language.anchor);
      uint64_t state_a=seed,state_b=seed;
      for(unsigned i=0;i<2;++i) {
        CHECK(bare[i].spr_locus_materialize_from(source,anchor,i,state_a,{.memory=outputs[2*i],.storage=backend},query,{},materialized[i],err)&&
          materialized[i].status==rs_status::complete&&materialized[i].completed&&materialized[i].materialized&&!materialized[i].no_eligible&&
          !materialized[i].verified&&!materialized[i].verification.completed&&!materialized[i].score&&!materialized[i].ua_score&&
          !materialized[i].score_work&&bare[i].usable()&&!query.current());
        CHECK(fresh[i].spr_locus_proposal_from(source,anchor,i,state_b,{.memory=outputs[2*i+1],.storage=backend},query,{},verified[i],err)&&
          verified[i].completed&&verified[i].materialized&&verified[i].verified&&verified[i].verification.completed&&verified[i].score_work&&
          verified[i].score==expected.science.proposals[i].value.total&&verified[i].ua_score==expected.science.proposals[i].value.ua&&!query.current());
        q::same_ids(t::read(bare[i]),expected.science.proposals[i].tree);q::same_ids(t::read(fresh[i]),expected.science.proposals[i].tree);
        t::observations(bare[i],data,18);t::observations(fresh[i],data,18);
        CHECK(&bare[i].observations()==&source.observations()&&&fresh[i].observations()==&source.observations());
        const auto& row=expected.science.proposals[i];
        const rs_locus_proposal_metrics* reports[]{&materialized[i],&verified[i]};
        for(const auto* report:reports)CHECK(report->selected_slot==i&&report->selected_ordinal==row.ordinal&&
          report->selected_cut==row.chosen.cut&&report->selected_target==row.chosen.target&&
          report->initial_rng_state==row.initial_rng_state&&report->final_rng_state==row.final_rng_state&&report->rng_draws==row.rng_draws);
      }
      CHECK(state_a==state_b&&state_a==expected.science.final_rng_state);
      for(unsigned mode=0;mode<4;++mode) {
        memory_budget owner{mode==0?64:16*mib},scratch{mode==1?64:16*mib};{
          rs_fold denied{};rs_locus_proposal_metrics report{};rs_context_limits limits{};ogi::stop_source stop{};
          if(mode==2)limits.work.max_work=0;if(mode==3){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
          auto state=seed;
          CHECK(!denied.spr_locus_materialize_from(source,anchor,0,state,{.memory=&owner,.storage=backend},scratch,limits,report,err)&&
            err.code==errc::resource_limit&&report.status==rs_status::incomplete&&!report.completed&&!report.materialized&&!report.verified&&
            !report.verification.completed&&!report.score&&!report.ua_score&&!denied.usable()&&report.cancelled==(mode==3));
        }CHECK(!owner.current()&&!scratch.current());
      }
    }
    // The original raw graph and source fold have retired; the private source
    // budget remains alive while both outputs pin the original observations.
    CHECK(!raw_memory.current()&&source_memory.current());
    for(unsigned i=0;i<2;++i) {
      error err{};rs_score_metrics a{},b{};CHECK(bare[i].score({},a,err,&query)&&fresh[i].score({},b,err,&query)&&
        a.completed&&b.completed&&a.score==expected.science.proposals[i].value.total&&a.ua_score==expected.science.proposals[i].value.ua&&
        a.score==b.score&&a.ua_score==b.ua_score&&!query.current());
      CHECK(!materialized[i].verified&&!materialized[i].verification.completed&&!materialized[i].score_work);
    }
  }
  CHECK(!raw_memory.current()&&!source_memory.current()&&!query.current());for(const auto* owner:outputs)CHECK(!owner->current());
}
uint64_t warm_cold(const char* path,const char* mid,const char* warm_file,const char* cold_file,const t::data& data,
    const o::bank& base,uint64_t seed,storage_backend backend,l::rs_part_bank_mode mode,bool bnb) {
  t::stage="resident verified exact whole hit versus restored cold fallback, same actual family and cursor";
  const auto first=o::forecast(base,data,seed),warm=o::forecast(first.after,data,first.science.final_rng_state,true);
  const auto cold_before=o::cold(first.after);const auto cold=o::forecast(cold_before,data,first.science.final_rng_state,true);
  CHECK(first.fresh==2&&!first.hits&&warm.hits==1&&warm.fresh==1&&cold.hits==0&&cold.fresh==2&&warm.science.retained==1);
  CHECK(o::whole_equal(warm.science.winner,cold.science.winner)&&warm.after.language.next_rng_state==cold.after.language.next_rng_state);
  memory_budget memory{64*mib};uint64_t work{},cold_work{};
  {
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,mode);l::rs_fold_handle a{},b{};l::resident_rs_part_bank_round_report report{};
    perform(workspace,bank,first,data,"first",a,report,bnb);save(workspace,bank,mid);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err));
    work=perform(workspace,bank,warm,data,"warm",b,report,bnb);save(workspace,bank,warm_file);
    CHECK(report.proposals_objective_reused==1&&report.proposals_fresh_scored==1&&report.proposal_objective_match_work&&report.proposal_fresh_score_work);
    CHECK(workspace.retire_rs_part_bank(bank,err));verify(workspace,b,data,warm);CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
  }CHECK(!memory.current());
  {
    l::workspace workspace{memory,t::options(backend)};error err{};l::rs_part_bank_handle bank{};l::resident_rs_part_bank_restore_report restored{};
    CHECK(workspace.restore_rs_part_bank("restored",mid,{},bank,restored,err)&&restored.completed&&restored.continuation_restored);
    q::cursor_equal(inspect(workspace,bank),cold_before.language);l::rs_fold_handle b{};l::resident_rs_part_bank_round_report report{};
    cold_work=perform(workspace,bank,cold,data,"cold",b,report,bnb);save(workspace,bank,cold_file);
    CHECK(report.proposals_objective_reused==0&&report.proposals_fresh_scored==2);
    CHECK(workspace.retire_rs_part_bank(bank,err));verify(workspace,b,data,cold);CHECK(workspace.drop_rs_fold(b,err));t::empty(workspace);
  }CHECK(!memory.current());same_file(warm_file,cold_file);
  CHECK(cold_work);char rollback_file[512]{};const int length=snprintf(rollback_file,sizeof rollback_file,"%s.rollback",mid);
  CHECK(length>0&&size_t(length)<sizeof rollback_file);
  for(unsigned exact=0;exact<2;++exact) {
    t::stage="cold continued-round one-less/exact WORK isolated from independent restore allowance";
    {
      l::workspace workspace{memory,t::options(backend)};error err{};l::rs_part_bank_handle bank{};l::resident_rs_part_bank_restore_report restored{};
      CHECK(workspace.restore_rs_part_bank("boundary",mid,{},bank,restored,err)&&restored.completed&&restored.continuation_restored);
      q::cursor_equal(inspect(workspace,bank),cold_before.language);const auto before=inspect(workspace,bank);const auto inventory=t::snapshot(workspace);
      rs_part_joint_limits limits{};limits.bnb=bnb;limits.kernel.tile_classes=2;limits.kernel.work.max_work=cold_work-uint64_t(!exact);
      const l::rs_fold_handle sentinel{91,93,nullptr};auto result=exact?l::rs_fold_handle{}:sentinel;l::resident_rs_part_bank_round_report report{};
      const bool accepted=workspace.create_rs_part_bank_round("boundary_out",bank,2,limits,result,report,err);
      CHECK(report.max_work==limits.kernel.work.max_work&&report.work<=report.max_work&&report.continued);
      if(!exact) {
        CHECK(!accepted&&err.code==errc::resource_limit&&report.status==rs_status::incomplete&&!report.completed&&!report.published&&
          !report.cancelled&&!report.enriched&&!report.adopted&&!report.context_rebuilt&&result.owner==sentinel.owner&&
          result.slot==sentinel.slot&&result.generation==sentinel.generation);
        stable(before,inspect(workspace,bank));const auto after=t::snapshot(workspace);
        CHECK(after.graph_count==inventory.graph_count&&after.fold_count==inventory.fold_count&&
          after.private_owned_bytes==inventory.private_owned_bytes&&after.private_reserved_bytes==inventory.private_reserved_bytes);
        save(workspace,bank,rollback_file);same_file(mid,rollback_file);CHECK(!unlink(rollback_file));
      } else {
        CHECK(accepted&&report.status==rs_status::complete&&report.completed&&report.published&&!report.cancelled&&report.work==cold_work);
        o::trace(report,cold);q::cursor_equal(inspect(workspace,bank),cold.after.language);verify(workspace,result,data,cold);
        CHECK(report.proposals_objective_reused==0&&report.proposals_fresh_scored==2);
      }
      CHECK(workspace.retire_rs_part_bank(bank,err));
      if(exact){verify(workspace,result,data,cold);CHECK(workspace.drop_rs_fold(result,err));}
      t::empty(workspace);
    }CHECK(!memory.current());
  }
  CHECK(!unlink(mid)&&!unlink(warm_file)&&!unlink(cold_file));return work;
}
void different_whole(const char* path,const t::data& data,storage_backend backend) {
  t::stage="same local part with changed opposite child AFTER strict adoption is not a whole objective hit";
  const auto base=o::original();const auto first=o::forecast(base,data,t::increment);
  CHECK(first.science.adopted&&first.science.selected==1&&first.science.baseline.total==2&&first.science.best.total==1&&
    first.science.proposals[0].value.total==2&&first.after.donors[0].valid);
  const auto second=o::forecast(first.after,data,t::increment),third=o::forecast(second.after,data,t::increment);
  const auto& candidate=second.science.proposals[0].tree;const auto& old=first.after.language.donors[0];
  const auto current_anchor=t::find(candidate,base.language.anchor),old_anchor=t::find(old,base.language.anchor);
  CHECK(t::equal(candidate,candidate.left[current_anchor],old,old.left[old_anchor])&&!o::whole_equal(candidate,old)&&
    second.science.proposals[0].value.total==1&&first.after.donors[0].total==2&&!second.reused[0]&&!third.reused[0]&&
    !second.science.proposals[0].retained&&!third.science.proposals[0].retained);
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned);l::rs_fold_handle a{},b{},c{};
    l::resident_rs_part_bank_round_report report{};perform(workspace,bank,first,data,"first",a,report);
    CHECK(report.optimization.incumbents_verified&&report.rebase_preparation.seed_verified&&report.rebase_preparation.seed_score==1);
    perform(workspace,bank,second,data,"second",b,report);CHECK(!report.proposals[0].objective_reused&&report.proposals[0].fresh_score_work);
    perform(workspace,bank,third,data,"third",c,report);CHECK(!report.proposals[0].objective_reused&&report.proposals[0].fresh_score_work);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(a,err)&&workspace.drop_rs_fold(b,err)&&workspace.retire_rs_part_bank(bank,err));
    verify(workspace,c,data,third);CHECK(workspace.drop_rs_fold(c,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void unknown_add(const char* path,const char* manual_path,const t::data& data,const o::bank& base,uint64_t seed,storage_backend backend) {
  t::stage="ordinary add/add_pair and public full score do not create private whole certificates";
  const auto first=o::forecast(base,data,seed);auto manually=base;
  CHECK(q::add(manually.language,first.science.proposals[0].tree));manually.donors[0]={0,0,2,false};
  const auto expected=o::forecast(manually,data,seed);CHECK(!expected.reused[0]&&expected.science.duplicates>=1);
  t::write_fixture(manual_path,q::raw_tree(first.science.proposals[0].tree),data);
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned);const auto incoming=t::load(workspace,"manual",manual_path);
    const auto* a=workspace.rs_fold_view(source,err);const auto* b=workspace.rs_fold_view(incoming,err);
    CHECK(a&&b&&&a->observations()!=&b->observations());l::resident_rs_score_report scored{};
    CHECK(workspace.rs_score(incoming,{},scored,err)&&scored.scoring.completed&&scored.scoring.score==first.science.proposals[0].value.total);
    l::resident_rs_part_bank_report added{};CHECK(workspace.add_rs_part_bank(bank,incoming,{},added,err)&&added.completed&&added.changed);
    char name[48]{};t::leaf_name(0,name);l::resident_rs_part_bank_pair_add_report pair{};
    CHECK(workspace.add_rs_part_bank_pair(bank,incoming,{t::text(name),6},{},pair,err)&&pair.primary.completed);
    l::rs_fold_handle result{};l::resident_rs_part_bank_round_report report{};
    perform(workspace,bank,expected,data,"result",result,report);CHECK(report.proposals[0].fresh_score_work&&!report.proposals[0].objective_reused);
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(incoming,err)&&workspace.retire_rs_part_bank(bank,err));
    verify(workspace,result,data,expected);CHECK(workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current()&&!unlink(manual_path));
}
void failures(const char* path,const t::data& data,const o::bank& base,uint64_t seed,uint64_t work,storage_backend backend) {
  t::stage="failed materialize/match/fresh/enrichment prefixes preserve published certificates, cursor, family and outputs";
  const auto first=o::forecast(base,data,seed),next=o::forecast(first.after,data,first.science.final_rng_state,true);
  for(unsigned mode=0;mode<6;++mode) {
    memory_budget memory{64*mib};{
      auto options=t::options(backend);if(mode==5)options.aggregate_bytes=288*mib;
      l::workspace workspace{memory,options};error err{};const auto source=t::load(workspace,"source",path);
      const auto bank=begin(workspace,source,base,l::rs_part_bank_mode::partitioned,mode==4?3:64);
      l::rs_fold_handle a{};l::resident_rs_part_bank_round_report report{};perform(workspace,bank,first,data,"first",a,report);
      const auto before=inspect(workspace,bank);const auto inventory=t::snapshot(workspace);
      rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;ogi::stop_source stop{};
      if(mode==0)limits.kernel.work.max_work=0;if(mode==1){CHECK(work);limits.kernel.work.max_work=work-1;}
      if(mode==2)limits.kernel.max_classes=1;if(mode==3){CHECK(stop.request_stop());limits.kernel.cancellation=stop.get_token();}
      const l::rs_fold_handle sentinel{91,93,nullptr};auto result=sentinel;
      CHECK(!workspace.create_rs_part_bank_round("denied",bank,2,limits,result,report,err)&&err.code==errc::resource_limit&&
        report.status==rs_status::incomplete&&report.cancelled==(mode==3)&&report.continued&&!report.completed&&!report.published&&
        !report.enriched&&!report.adopted&&!report.context_rebuilt&&result.owner==sentinel.owner&&result.slot==sentinel.slot&&result.generation==sentinel.generation&&
        report.proposal_objective_match_work+report.proposal_fresh_score_work<=report.proposal_work);
      stable(before,inspect(workspace,bank));const auto after=t::snapshot(workspace);
      CHECK(after.graph_count==inventory.graph_count&&after.fold_count==inventory.fold_count&&
        after.private_owned_bytes==inventory.private_owned_bytes&&after.private_reserved_bytes==inventory.private_reserved_bytes);
      if(mode!=4&&mode!=5) {
        l::rs_fold_handle recovered{};perform(workspace,bank,next,data,"recovered",recovered,report);
        CHECK(report.proposals_objective_reused==1&&workspace.drop_rs_fold(recovered,err));
      }
      CHECK(workspace.drop_rs_fold(source,err)&&workspace.retire_rs_part_bank(bank,err)&&workspace.drop_rs_fold(a,err));t::empty(workspace);
    }CHECK(!memory.current());
  }
}
} // namespace

int main() {
  const auto data=t::strict_data(),opposite=o::opposite_data();const auto base=o::best_input(data);const auto seed=o::mixed_seed(base,data);
  char directory[]="/tmp/ogi-rs-objective-XXXXXX";CHECK(mkdtemp(directory));char paths[7][180]{};
  for(unsigned i=0;i<7;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/objective-%u.pb",directory,i)>0);
  t::write_fixture(paths[0],q::raw_tree(base.language.carrier),data);t::write_fixture(paths[1],t::three_loci(),opposite);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  const l::rs_part_bank_mode modes[]{l::rs_part_bank_mode::strict,l::rs_part_bank_mode::partitioned};
  for(const auto backend:backends) {
    primitive(base,data,seed,backend);uint64_t work{};
    for(const auto mode:modes)for(unsigned bnb=0;bnb<2;++bnb) {
      const auto measured=warm_cold(paths[0],paths[2],paths[3],paths[4],data,base,seed,backend,mode,bool(bnb));
      if(mode==l::rs_part_bank_mode::partitioned&&bnb)work=measured;
    }
    different_whole(paths[1],opposite,backend);unknown_add(paths[0],paths[5],data,base,seed,backend);
    failures(paths[0],data,base,seed,work,backend);
  }
  CHECK(!unlink(paths[0])&&!unlink(paths[1])&&!rmdir(directory));
  puts("RS whole-objective reuse: exact resident proof, fresh/cold controls, whole-scope negatives, authority and owned cleanup hold");
}
