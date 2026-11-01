#include "rs_sampled_search_fixture.hpp"
#include <unistd.h>

namespace {
bool counting_allocations{};
uint64_t allocation_count{},stop_allocation{},stop_requests{};
ogi::stop_source* allocation_stop{};
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes) {
  if(counting_allocations) {
    ++allocation_count;
    if(stop_allocation&&allocation_count==stop_allocation) {
      counting_allocations=false;auto* target=allocation_stop;
      if(target){++stop_requests;(void)target->request_stop();}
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
constexpr uint64_t mib=t::mib;
#define CHECK(x) SEARCH_CHECK(x)
uint64_t fresh_calls{},continued_calls{},saved_calls{},restored_calls{},score_calls{};

void same_handle(l::rs_fold_handle a,l::rs_fold_handle b) {
  CHECK(a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner);
}
void same_cursor(const l::rs_sampled_search_cursor& a,const l::rs_sampled_search_cursor& b,bool declared=true) {
  CHECK(a.available==b.available&&a.next_rng_state==b.next_rng_state&&a.lineage_rounds==b.lineage_rounds&&
    a.lineage_calls==b.lineage_calls&&a.lineage_work==b.lineage_work&&a.draws==b.draws&&
    a.min_leaves==b.min_leaves&&a.max_leaves==b.max_leaves&&a.max_work==b.max_work&&
    a.max_classes==b.max_classes&&a.tile_classes==b.tile_classes&&a.bnb==b.bnb&&
    a.cache_right==b.cache_right&&a.bound_early_cut==b.bound_early_cut&&a.last_outcome==b.last_outcome&&
    a.last_stop==b.last_stop&&(!declared||a.declared_history==b.declared_history));
}
void verify(l::workspace& workspace,l::rs_fold_handle handle,const t::literal& expected,const t::data& observations) {
  error err{};const auto* fold=workspace.rs_fold_view(handle,err);CHECK(fold);
  q::same_ids(t::read(*fold),expected);t::observations(*fold,observations,18);
  const auto value=t::score(expected,observations);l::resident_rs_score_report report{};++score_calls;
  CHECK(workspace.rs_score(handle,{},report,err)&&report.scoring.completed&&
    report.scoring.score==value.total&&report.scoring.ua_score==value.ua);
}
l::rs_fold_handle load(l::workspace& workspace,const char* path,rs_normalization normalization) {
  error err{};l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report report{};
  CHECK(workspace.load("raw",path,raw,err)&&workspace.create_rs_fold("source",raw,normalization,{},fold,report,err)&&
    workspace.drop_graph(raw,err));return fold;
}
l::rs_sampled_search_outcome fresh(l::workspace& workspace,const char* name,l::rs_fold_handle source,uint64_t seed,
    uint64_t rounds,rs_part_joint_limits limits,l::rs_fold_handle& result,l::resident_rs_sampled_search_report& report,
    error& err,uint64_t minimum=6,uint64_t maximum=6) {
  ++fresh_calls;return workspace.create_rs_sampled_search(name,source,seed,rounds,2,minimum,maximum,limits,result,report,err);
}
l::rs_sampled_search_outcome resume(l::workspace& workspace,const char* name,l::rs_fold_handle source,uint64_t rounds,
    rs_context_limits limits,l::rs_fold_handle& result,l::resident_rs_sampled_search_report& report,error& err) {
  ++continued_calls;return workspace.create_rs_sampled_search(name,source,rounds,limits,result,report,err);
}
bool save(l::workspace& workspace,l::rs_fold_handle source,const char* path,l::resident_rs_search_checkpoint_report& report,error& err,
    rs_checkpoint_limits limits={}) {
  ++saved_calls;return workspace.checkpoint_rs_sampled_search(source,path,limits,report,err);
}
bool restore(l::workspace& workspace,const char* name,const char* path,l::rs_fold_handle& result,
    l::resident_rs_search_restore_report& report,error& err,rs_checkpoint_limits limits={}) {
  ++restored_calls;return workspace.restore_rs_sampled_search(name,path,limits,result,report,err);
}
void step(const l::rs_sampled_search_step& actual,const s::step& expected,unsigned local_index) {
  const auto& family=expected.family;const auto& selection=actual.selection;
  CHECK(actual.completed&&selection.completed&&selection.selected&&!actual.cancelled&&
    selection.eligible_loci==expected.eligible.count&&selection.selected_cut==expected.selected_cut&&
    selection.selected_ordinal==expected.selected_ordinal&&selection.part_leaves==t::population(expected.anchor)&&
    selection.initial_rng_state==expected.initial_rng_state&&selection.final_rng_state==expected.selection_final_rng_state&&
    selection.rng_draws==expected.selection_rng_draws&&actual.initial_rng_state==expected.initial_rng_state&&
    actual.final_rng_state==family.final_rng_state&&actual.rng_draws==expected.selection_rng_draws+family.rng_draws&&
    actual.before_score==family.baseline.total&&actual.before_ua_score==family.baseline.ua&&
    actual.score==family.best.total&&actual.ua_score==family.best.ua&&actual.adopted==family.adopted&&
    actual.context_rebuilt==family.adopted&&actual.derivations==family.derivations&&actual.selected_partition==0&&
    actual.selected_derivation==family.selected&&actual.proposals_completed==family.proposal_count&&
    actual.proposals_retained==family.retained&&actual.duplicates==family.duplicates&&
    actual.candidates_scored+actual.covered_derivations==family.derivations);
  CHECK(actual.round_seed_verified&&!actual.round_seed_fresh_verified&&!actual.round_seed_work&&
    actual.round_seed_validation_work==1&&actual.round_seed_total==family.baseline.total&&
    actual.round_seed_ua==family.baseline.ua&&actual.round_seed_authority==
      (local_index?l::rs_round_seed_authority::search_previous_final:l::rs_round_seed_authority::search_initial));
  for(unsigned i=0;i<family.proposal_count;++i) {
    const auto& a=actual.proposals[i];const auto& b=family.proposals[i];
    CHECK(a.slot==b.slot&&a.ordinal==b.ordinal&&a.cut==b.chosen.cut&&a.target==b.chosen.target&&
      a.initial_rng_state==b.initial_rng_state&&a.final_rng_state==b.final_rng_state&&a.rng_draws==b.rng_draws&&
      a.score==b.value.total&&a.ua_score==b.value.ua&&a.retained==b.retained);
  }
  CHECK(actual.work==actual.selection_work+actual.binding_work+actual.preparation_work+actual.round_work+actual.control_work);
}
void complete(const l::resident_rs_sampled_search_report& report,const s::step* expected,unsigned count,
    const l::rs_sampled_search_cursor* before=nullptr) {
  CHECK(report.published&&report.retained&&!report.cancelled&&!report.checkpoint_is_initial&&report.rounds_completed==count&&
    report.rounds_attempted==count&&report.stop==l::rs_sampled_search_stop::round_limit&&
    report.outcome==l::rs_sampled_search_outcome::retained_incomplete&&report.seed_verification.completed&&report.seed_work>0&&
    report.seed_work==report.seed_verification.work&&report.seed_verification.score==expected[0].family.baseline.total&&
    report.seed_verification.ua_score==expected[0].family.baseline.ua&&report.checkpoint_verification.completed&&
    report.checkpoint_verification.score==expected[count-1].family.best.total&&report.checkpoint_verification.ua_score==expected[count-1].family.best.ua&&
    report.committed_rng_state==expected[count-1].family.final_rng_state&&report.attempted_rng_state==report.committed_rng_state&&
    report.seed_reuses==count&&report.local_banks_retired==count&&report.continued==bool(before));
  uint64_t raw{};for(unsigned i=0;i<count;++i){step(report.steps[i],expected[i],i);raw+=report.steps[i].rng_draws;}
  CHECK(report.rng_draws_completed==raw&&report.rng_draws_attempted==raw&&
    report.work==report.seed_work+report.selection_work+report.binding_work+report.preparation_work+report.round_work+report.control_work&&
    report.work<=report.max_work&&report.cursor_copy_bytes>=2*sizeof(l::rs_sampled_search_cursor)&&
    !(report.cursor_copy_bytes%sizeof(l::rs_sampled_search_cursor)));
  const auto& cursor=report.after_cursor;
  CHECK(cursor.available&&cursor.next_rng_state==report.committed_rng_state&&cursor.draws==2&&cursor.min_leaves==6&&cursor.max_leaves==6&&
    cursor.lineage_calls==(before?before->lineage_calls:0)+1&&cursor.lineage_rounds==(before?before->lineage_rounds:0)+count&&
    cursor.lineage_work==(before?before->lineage_work:0)+report.work&&cursor.last_outcome==report.outcome&&cursor.last_stop==report.stop&&
    cursor.declared_history==(before&&before->declared_history));
  if(before) {
    same_cursor(report.before_cursor,*before);CHECK(cursor.max_work==before->max_work&&cursor.max_classes==before->max_classes&&
      cursor.tile_classes==before->tile_classes&&cursor.bnb==before->bnb&&cursor.cache_right==before->cache_right&&
      cursor.bound_early_cut==before->bound_early_cut);
  }
}
void denied(l::workspace& workspace,l::rs_fold_handle source,errc expected=errc::unsupported) {
  error err{};const auto before=t::snapshot(workspace);const l::rs_fold_handle sentinel{91,97,nullptr};auto output=sentinel;
  l::resident_rs_sampled_search_report report{};
  CHECK(resume(workspace,"denied",source,1,{},output,report,err)==l::rs_sampled_search_outcome::unavailable&&
    err.code==expected&&!report.published&&!report.retained&&!report.seed_verification.completed&&!report.work&&
    !report.rounds_attempted&&report.continued);same_handle(output,sentinel);
  const auto after=t::snapshot(workspace);CHECK(after.fold_count==before.fold_count&&after.graph_count==before.graph_count&&
    after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);
}
uint64_t little(const uint8_t* bytes) {uint64_t out{};for(unsigned i=0;i<8;++i)out|=uint64_t(bytes[i])<<(8*i);return out;}
void put_little(uint8_t* bytes,uint64_t value) {for(unsigned i=0;i<8;++i)bytes[i]=uint8_t(value>>(8*i));}
size_t read_bytes(const char* path,uint8_t* bytes,size_t capacity) {
  FILE* file=fopen(path,"rb");CHECK(file);const auto count=fread(bytes,1,capacity,file);CHECK(count<capacity&&!ferror(file)&&!fclose(file));return count;
}
void write_bytes(const char* path,const uint8_t* bytes,size_t count) {
  FILE* file=fopen(path,"wbx");CHECK(file);CHECK(fwrite(bytes,1,count,file)==count&&!fclose(file));
}
void envelope(const char* path,const l::rs_sampled_search_cursor& cursor,const t::objective& value,uint64_t normalization) {
  uint8_t bytes[65536]{};const auto count=read_bytes(path,bytes,sizeof bytes);
  const uint8_t magic[]{'L','3','S','R','C','H',0,0},end[]{'L','3','S','R','E','N','D',0};
  CHECK(count>208&&!memcmp(bytes,magic,8)&&!memcmp(bytes+count-8,end,8));
  uint64_t fields[24]{};for(unsigned i=0;i<24;++i)fields[i]=little(bytes+8+8*i);
  CHECK(fields[0]==1&&fields[1]==1&&fields[2]==cursor.next_rng_state&&fields[3]==cursor.lineage_rounds&&
    fields[4]==cursor.lineage_calls&&fields[5]==cursor.lineage_work&&fields[6]==cursor.draws&&
    fields[7]==cursor.min_leaves&&fields[8]==cursor.max_leaves&&fields[9]==cursor.max_work&&
    fields[10]==cursor.max_classes&&fields[11]==cursor.tile_classes&&
    fields[12]==(uint64_t(cursor.bnb)|(uint64_t(cursor.cache_right)<<1)|(uint64_t(cursor.bound_early_cut)<<2))&&
    fields[13]==uint64_t(cursor.last_outcome)&&fields[14]==uint64_t(cursor.last_stop)&&fields[15]==normalization&&
    fields[16]==18&&fields[17]==8&&fields[18]>0&&fields[19]==35&&fields[20]==34&&
    fields[21]==value.total&&fields[22]==value.ua&&fields[23]+208==count);
}
void resident(const char* path,const char* mid,const s::trajectory& model,const t::data& observations,
    storage_backend backend,rs_normalization normalization,bool bnb) {
  t::stage="strict current2 equals resident1+1 and immutable source forks, with public fresh seed authority";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=load(workspace,path,normalization);
    denied(workspace,source);rs_part_joint_limits limits{};limits.bnb=bnb;limits.kernel.tile_classes=2;
    l::rs_fold_handle whole{},first{},second{},fork{},reset{};l::resident_rs_sampled_search_report full{},one{},two{},branch{},restarted{};
    CHECK(fresh(workspace,"whole",source,model.seed,2,limits,whole,full,err)==l::rs_sampled_search_outcome::retained_incomplete);
    complete(full,model.rows,2);verify(workspace,whole,model.rows[1].family.winner,observations);
    CHECK(fresh(workspace,"first",source,model.seed,1,limits,first,one,err)==l::rs_sampled_search_outcome::retained_incomplete);
    complete(one,model.rows,1);CHECK(one.steps[0].adopted&&model.rows[0].anchor!=model.rows[1].anchor);
    const auto cursor=one.after_cursor;CHECK(!cursor.declared_history&&cursor.bnb==bnb&&workspace.drop_rs_fold(source,err));
    CHECK(resume(workspace,"second",first,1,{},second,two,err)==l::rs_sampled_search_outcome::retained_incomplete);
    complete(two,&model.rows[1],1,&cursor);verify(workspace,second,model.rows[1].family.winner,observations);
    CHECK(resume(workspace,"fork",first,1,{},fork,branch,err)==l::rs_sampled_search_outcome::retained_incomplete);
    complete(branch,&model.rows[1],1,&cursor);same_cursor(two.before_cursor,branch.before_cursor);
    verify(workspace,fork,model.rows[1].family.winner,observations);
    CHECK(fresh(workspace,"reset",first,cursor.next_rng_state,1,limits,reset,restarted,err)==l::rs_sampled_search_outcome::retained_incomplete);
    complete(restarted,&model.rows[1],1);CHECK(restarted.after_cursor.lineage_calls==1&&restarted.after_cursor.lineage_rounds==1&&!restarted.after_cursor.declared_history);
    l::resident_rs_search_checkpoint_report saved{};CHECK(save(workspace,first,mid,saved,err)&&saved.completed&&saved.published&&
      saved.continuation_saved&&saved.wire_version==1&&saved.temp_cleaned&&saved.checkpoint.verified&&
      saved.work==saved.native_work+saved.frame_work&&saved.checkpoint.source_score.completed&&saved.checkpoint.reload_score.completed);
    same_cursor(saved.cursor,cursor);envelope(mid,cursor,model.rows[0].family.best,uint64_t(rs_normalization::explicit_binary));
    l::resident_rs_search_checkpoint_report collision{};CHECK(!save(workspace,first,mid,collision,err)&&err.code==errc::io&&
      !collision.published&&!collision.continuation_saved);envelope(mid,cursor,model.rows[0].family.best,uint64_t(rs_normalization::explicit_binary));
    l::rs_fold_handle alias{},united{};l::resident_rs_share_report share{};l::resident_rs_union_report unite{};
    CHECK(workspace.share_rs_fold("alias",first,alias,share,err)&&workspace.union_rs_folds("united",first,alias,{},united,unite,err));
    denied(workspace,alias);denied(workspace,united);const auto stale=first;
    CHECK(workspace.drop_rs_fold(first,err)&&workspace.drop_rs_fold(alias,err)&&workspace.drop_rs_fold(united,err));denied(workspace,stale,errc::invalid_graph);
    const auto replacement=t::load(workspace,"replacement",path);denied(workspace,replacement);
    CHECK(workspace.drop_rs_fold(replacement,err)&&workspace.drop_rs_fold(whole,err)&&workspace.drop_rs_fold(second,err)&&
      workspace.drop_rs_fold(fork,err)&&workspace.drop_rs_fold(reset,err));t::empty(workspace);
  }CHECK(!memory.current());
  {
    l::workspace workspace{memory,t::options(backend)};error err{};l::rs_fold_handle restored{},result{};
    l::resident_rs_search_restore_report restored_report{};
    CHECK(restore(workspace,"restored",mid,restored,restored_report,err)&&restored_report.completed&&restored_report.published&&
      restored_report.continuation_restored&&restored_report.cursor.available&&restored_report.cursor.declared_history&&
      restored_report.verification.completed&&restored_report.verification_work>0&&restored_report.work==
        restored_report.decode_work+restored_report.preparation_work+restored_report.verification_work);
    verify(workspace,restored,model.rows[0].family.winner,observations);
    l::resident_rs_sampled_search_report report{};
    CHECK(resume(workspace,"result",restored,1,{},result,report,err)==l::rs_sampled_search_outcome::retained_incomplete);
    complete(report,&model.rows[1],1,&restored_report.cursor);CHECK(report.after_cursor.declared_history);
    CHECK(workspace.drop_rs_fold(restored,err));verify(workspace,result,model.rows[1].family.winner,observations);
    CHECK(workspace.drop_rs_fold(result,err));t::empty(workspace);
  }CHECK(!memory.current()&&!unlink(mid));
}
void zero_and_censor(const char* path,const s::trajectory& model,const t::data& observations,storage_backend backend) {
  t::stage="zero-round verified initial cursors, renewed call allowance and committed checkpoint survive censors";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options(backend)};error err{};const auto source=t::load(workspace,"source",path);
    rs_part_joint_limits limits{};limits.bnb=true;l::rs_fold_handle zero{},zero_next{},first{},control{},limited{},partial{},recovered{};
    l::resident_rs_sampled_search_report no{},again{},one{},full{},prefix{},interrupted{},recovery{};
    CHECK(fresh(workspace,"zero",source,0,2,limits,zero,no,err,7,7)==l::rs_sampled_search_outcome::no_eligible&&
      no.published&&no.checkpoint_is_initial&&!no.rounds_completed&&no.after_cursor.available&&!no.after_cursor.next_rng_state&&
      !no.after_cursor.lineage_rounds&&no.after_cursor.lineage_calls==1&&no.seed_verification.completed);
    CHECK(resume(workspace,"zero_next",zero,1,{},zero_next,again,err)==l::rs_sampled_search_outcome::no_eligible&&
      again.continued&&again.published&&!again.rounds_completed&&!again.after_cursor.lineage_rounds&&again.after_cursor.lineage_calls==2&&
      !again.after_cursor.next_rng_state&&again.after_cursor.lineage_work==no.work+again.work&&again.seed_verification.completed&&again.seed_work>0);
    same_cursor(again.before_cursor,no.after_cursor);verify(workspace,zero_next,model.rows[0].current,observations);
    CHECK(fresh(workspace,"first",source,model.seed,1,limits,first,one,err)==l::rs_sampled_search_outcome::retained_incomplete);
    complete(one,model.rows,1);
    CHECK(resume(workspace,"control",first,1,{},control,full,err)==l::rs_sampled_search_outcome::retained_incomplete);
    complete(full,&model.rows[1],1,&one.after_cursor);
    rs_context_limits cap{};cap.work.max_work=full.seed_work+1;
    CHECK(resume(workspace,"limited",first,1,cap,limited,prefix,err)==l::rs_sampled_search_outcome::retained_incomplete&&
      prefix.stop==l::rs_sampled_search_stop::resource_limit&&prefix.published&&prefix.checkpoint_is_initial&&
      !prefix.rounds_completed&&prefix.seed_verification.completed&&prefix.committed_rng_state==one.after_cursor.next_rng_state&&
      prefix.after_cursor.lineage_calls==2&&prefix.after_cursor.lineage_rounds==1&&
      prefix.after_cursor.lineage_work==one.work+prefix.work&&prefix.after_cursor.max_work==one.after_cursor.max_work&&
      prefix.work<=prefix.max_work&&prefix.max_work==cap.work.max_work);
    verify(workspace,limited,model.rows[0].family.winner,observations);
    CHECK(full.work>full.seed_work+2);cap={};cap.work.max_work=full.work-1;
    CHECK(resume(workspace,"partial",first,1,cap,partial,interrupted,err)==l::rs_sampled_search_outcome::retained_incomplete&&
      interrupted.stop==l::rs_sampled_search_stop::resource_limit&&interrupted.published&&interrupted.checkpoint_is_initial&&
      interrupted.rounds_attempted==1&&!interrupted.rounds_completed&&!interrupted.steps[0].completed&&
      interrupted.committed_rng_state==one.after_cursor.next_rng_state&&
      interrupted.attempted_rng_state==model.rows[1].family.final_rng_state&&
      interrupted.attempted_rng_state!=interrupted.committed_rng_state&&interrupted.after_cursor.lineage_rounds==1&&
      interrupted.after_cursor.next_rng_state==one.after_cursor.next_rng_state&&
      interrupted.after_cursor.lineage_work==one.work+interrupted.work);
    verify(workspace,partial,model.rows[0].family.winner,observations);
    CHECK(resume(workspace,"recovered",limited,1,{},recovered,recovery,err)==l::rs_sampled_search_outcome::retained_incomplete);
    complete(recovery,&model.rows[1],1,&prefix.after_cursor);CHECK(recovery.after_cursor.lineage_calls==3);
    ogi::stop_source stop{};CHECK(stop.request_stop());cap={};cap.cancellation=stop.get_token();
    const l::rs_fold_handle sentinel{79,83,nullptr};auto cancelled=sentinel;l::resident_rs_sampled_search_report stopped{};
    CHECK(resume(workspace,"cancelled",first,1,cap,cancelled,stopped,err)==l::rs_sampled_search_outcome::unavailable&&
      err.code==errc::resource_limit&&stopped.cancelled&&!stopped.published&&!stopped.seed_verification.completed);
    same_handle(cancelled,sentinel);same_cursor(stopped.before_cursor,one.after_cursor);
    const l::rs_fold_handle handles[]{zero,zero_next,first,control,limited,partial,recovered,source};
    for(const auto handle:handles)CHECK(workspace.drop_rs_fold(handle,err));
    t::empty(workspace);workspace.clear();const auto replacement=t::load(workspace,"after_clear",path);denied(workspace,replacement);
    CHECK(workspace.drop_rs_fold(replacement,err));t::empty(workspace);
  }CHECK(!memory.current());
}
void overflow_history(const char* path,const char* mid,const char* changed,const s::trajectory& model) {
  t::stage="checkpoint-declared history cannot overflow native continuation or import score authority";
  memory_budget memory{64*mib};{
    l::workspace workspace{memory,t::options()};error err{};const auto source=t::load(workspace,"source",path);
    l::rs_fold_handle first{};l::resident_rs_sampled_search_report report{};rs_part_joint_limits limits{};limits.bnb=true;
    CHECK(fresh(workspace,"first",source,model.seed,1,limits,first,report,err)==l::rs_sampled_search_outcome::retained_incomplete);
    l::resident_rs_search_checkpoint_report saved{};CHECK(save(workspace,first,mid,saved,err));
    const auto cursor=report.after_cursor;
    for(unsigned mode=0;mode<3;++mode) {
      rs_checkpoint_limits cap{};ogi::stop_source stop{};
      if(mode==0)cap.work.max_work=1;
      if(mode==1)cap.max_output_bytes=207;
      if(mode==2){CHECK(stop.request_stop());cap.cancellation=stop.get_token();}
      l::resident_rs_search_checkpoint_report denied_save{};
      CHECK(!save(workspace,first,changed,denied_save,err,cap)&&err.code==errc::resource_limit&&
        !denied_save.published&&!denied_save.continuation_saved&&access(changed,F_OK)<0);
      same_cursor(denied_save.cursor,cursor);
    }
    CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(first,err));t::empty(workspace);
  }CHECK(!memory.current());
  uint8_t bytes[65536]{};const auto count=read_bytes(mid,bytes,sizeof bytes);
  for(unsigned mode=0;mode<6;++mode) {
    l::workspace workspace{memory,t::options()};error err{};rs_checkpoint_limits cap{};ogi::stop_source stop{};
    if(mode==0)cap.work.max_work=1;
    if(mode==1)cap.max_output_bytes=count-1;
    if(mode==2)cap.max_nodes=35;
    if(mode==3)cap.max_edges=34;
    if(mode==4)cap.max_record_bytes=1;
    if(mode==5){CHECK(stop.request_stop());cap.cancellation=stop.get_token();}
    const l::rs_fold_handle sentinel{29,31,nullptr};auto result=sentinel;l::resident_rs_search_restore_report report{};
    CHECK(!restore(workspace,"denied",mid,result,report,err,cap)&&err.code==errc::resource_limit&&
      !report.published&&!report.continuation_restored);same_handle(result,sentinel);t::empty(workspace);
  }CHECK(!memory.current());
  // These three values are DECLARED history, so the unchanged native payload
  // still restores freshly. Overflow rejection belongs to the new invocation.
  const unsigned fields[]{3,4,5};
  for(const auto field:fields) {
    const auto old=little(bytes+8+8*field);put_little(bytes+8+8*field,__UINT64_MAX__);write_bytes(changed,bytes,count);
    {
      l::workspace workspace{memory,t::options()};error err{};l::rs_fold_handle source{};l::resident_rs_search_restore_report restored{};
      CHECK(restore(workspace,"source",changed,source,restored,err)&&restored.cursor.declared_history&&restored.verification.completed);
      const l::rs_fold_handle sentinel{47,53,nullptr};auto output=sentinel;l::resident_rs_sampled_search_report report{};
      CHECK(resume(workspace,"overflow",source,1,{},output,report,err)==l::rs_sampled_search_outcome::unavailable&&
        err.code==errc::overflow&&!report.published&&!report.seed_verification.completed&&!report.work&&!report.rounds_attempted);
      same_handle(output,sentinel);l::rs_fold_handle reset{};rs_part_joint_limits limits{};limits.bnb=true;
      CHECK(fresh(workspace,"reset",source,model.rows[0].family.final_rng_state,1,limits,reset,report,err)==l::rs_sampled_search_outcome::retained_incomplete);
      complete(report,&model.rows[1],1);CHECK(!report.after_cursor.declared_history&&report.after_cursor.lineage_calls==1);
      CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(reset,err));t::empty(workspace);
    }CHECK(!memory.current()&&!unlink(changed));put_little(bytes+8+8*field,old);
  }CHECK(!unlink(mid));
}
void cancelled_boundary(const char* path,const s::trajectory& model,const t::data& observations) {
  t::stage="allocation N+1 stops the second attempt; cursor retains committed first boundary and drops stop token";
  uint64_t first_allocations{};
  for(unsigned pass=0;pass<2;++pass) {
    memory_budget memory{64*mib};{
      l::workspace workspace{memory,t::options()};error err{};const auto source=t::load(workspace,"source",path);
      ogi::stop_source stop{};rs_part_joint_limits limits{};limits.bnb=true;limits.kernel.tile_classes=2;
      limits.kernel.cancellation=stop.get_token();l::rs_fold_handle result{};l::resident_rs_sampled_search_report report{};
      allocation_count=stop_requests=0;allocation_stop=&stop;stop_allocation=pass?first_allocations+1:0;
      counting_allocations=true;
      const auto outcome=fresh(workspace,"result",source,model.seed,pass?2:1,limits,result,report,err);
      counting_allocations=false;allocation_stop=nullptr;
      CHECK(outcome==l::rs_sampled_search_outcome::retained_incomplete&&report.published);
      if(!pass) {
        first_allocations=allocation_count;CHECK(first_allocations&&!stop_requests&&!stop.stop_requested());complete(report,model.rows,1);
      }else {
        CHECK(stop_requests==1&&allocation_count==first_allocations+1&&stop.stop_requested()&&report.cancelled&&
          report.stop==l::rs_sampled_search_stop::cancelled&&report.rounds_completed==1&&report.rounds_attempted==2&&
          !report.steps[1].completed&&report.after_cursor.available&&report.after_cursor.lineage_calls==1&&
          report.after_cursor.lineage_rounds==1&&report.after_cursor.lineage_work==report.work&&
          report.after_cursor.next_rng_state==model.rows[0].family.final_rng_state&&report.after_cursor.last_stop==report.stop);
        l::rs_fold_handle resumed{};l::resident_rs_sampled_search_report next{};
        CHECK(resume(workspace,"resumed",result,1,{},resumed,next,err)==l::rs_sampled_search_outcome::retained_incomplete);
        complete(next,&model.rows[1],1,&report.after_cursor);verify(workspace,resumed,model.rows[1].family.winner,observations);
        CHECK(workspace.drop_rs_fold(resumed,err));
      }
      verify(workspace,result,model.rows[0].family.winner,observations);
      CHECK(workspace.drop_rs_fold(source,err)&&workspace.drop_rs_fold(result,err));t::empty(workspace);
    }CHECK(!memory.current());
  }
}
} // namespace

int main() {
  const auto model=s::strict_different_fixture();const auto observations=s::observations();
  CHECK(model.rows[0].family.adopted&&model.rows[0].anchor!=model.rows[1].anchor);
  char directory[]="/tmp/ogi-rs-search-continuation-XXXXXX";CHECK(mkdtemp(directory));char path[3][200]{};
  for(unsigned i=0;i<3;++i)CHECK(snprintf(path[i],sizeof path[i],"%s/continuation-%u",directory,i)>0);
  t::write_fixture(path[0],t::three_loci(),observations);
  resident(path[0],path[1],model,observations,storage_backend::chain,rs_normalization::input_order_left_comb,true);
  resident(path[0],path[1],model,observations,storage_backend::cdra,rs_normalization::lexical_left_comb,false);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  for(const auto backend:backends)zero_and_censor(path[0],model,observations,backend);
  cancelled_boundary(path[0],model,observations);
  overflow_history(path[0],path[1],path[2],model);
  CHECK(!unlink(path[0])&&!rmdir(directory));
  printf("RS owned search continuation: fresh_calls=%llu continued_calls=%llu checkpoint_calls=%llu restore_calls=%llu explicit_scores=%llu; strict resident/restored order, cursor lineage and ownership hold\n",
    static_cast<unsigned long long>(fresh_calls),static_cast<unsigned long long>(continued_calls),static_cast<unsigned long long>(saved_calls),
    static_cast<unsigned long long>(restored_calls),static_cast<unsigned long long>(score_calls));
}
