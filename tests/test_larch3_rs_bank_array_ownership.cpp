#include "rs_preparation_reuse_fixture.hpp"
#include "rs_locus_round_fixture.hpp"
#include <unistd.h>
using namespace ogi_phylo;
namespace p=preparation356;
namespace f=rs_part_family_test;
namespace t=rs_locus_round_test;
namespace l=ogi_phylo::larch3;
namespace {
bool allocation_armed{};uint64_t allocation_target{},allocation_calls{};bool allocation_hit{};
uint64_t stages{},restores{},failed_stages{},failed_restores{},late_append_failures{},old_histories{},rebases{},full_scores{};
const char* phase="setup";
[[noreturn]]void failed(const char* text,int line){fprintf(stderr,"bank-array357:%d %s phase=%s\n",line,text,phase);abort();}
#define BANK357_CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct fault {
  explicit fault(uint64_t target){BANK357_CHECK(!allocation_armed);allocation_target=target;allocation_calls=0;allocation_hit=false;allocation_armed=true;}
  ~fault(){allocation_armed=false;}
};
struct paths {
  char source[6][768]{},archive[768]{},strict[768]{},rebased[768]{},winner[768]{};
  explicit paths(const char* directory){
    for(unsigned i=0;i<6;++i)BANK357_CHECK(snprintf(source[i],sizeof source[i],"%s/roster-%u.pb",directory,i)>0);
    BANK357_CHECK(snprintf(archive,sizeof archive,"%s/roster.bank",directory)>0);
    BANK357_CHECK(snprintf(strict,sizeof strict,"%s/strict.pb",directory)>0);
    BANK357_CHECK(snprintf(rebased,sizeof rebased,"%s/rebased.bank",directory)>0);
    BANK357_CHECK(snprintf(winner,sizeof winner,"%s/rebased-winner.pb",directory)>0);
  }
};
void emit(const paths& q){const auto data=f::observations();
  p::write(q.source[0],f::display(0,0),data);p::write(q.source[1],f::display(0,0,true),data);
  p::write(q.source[2],f::display(1,0,true),data);p::write(q.source[3],f::display(0,1,true),data);
  p::write(q.source[4],f::display(2,0,true),data);p::write(q.source[5],f::display(1,0,true,true),data);
  t::write_fixture(q.strict,f::display(0,0),t::strict_data());
}
l::rs_part_bank_stats stats(l::workspace& w,l::rs_part_bank_handle h){l::rs_part_bank_stats r{};error e{};BANK357_CHECK(w.inspect_rs_part_bank(h,r,e));return r;}
void same_bank(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& b){
  BANK357_CHECK(a.version==b.version&&a.mode==b.mode&&a.anchor_cut==b.anchor_cut&&a.donor_count==b.donor_count);
  BANK357_CHECK(a.family.derivations==b.family.derivations&&a.family.partition_count==b.family.partition_count);
  BANK357_CHECK(a.family.seed_score==b.family.seed_score&&a.family.seed_ua_score==b.family.seed_ua_score);
  BANK357_CHECK(a.cursor_available==b.cursor_available&&a.next_rng_state==b.next_rng_state&&a.lineage_rounds==b.lineage_rounds);
}
void same_history(const l::resident_rs_chart_session_report& a,const l::resident_rs_chart_session_report& b){
  BANK357_CHECK(a.progress.phase==b.progress.phase&&a.progress.work==b.progress.work&&a.progress.prefixes_completed==b.progress.prefixes_completed);
  BANK357_CHECK(a.progress.advances==b.progress.advances&&a.progress.next_depth==b.progress.next_depth&&a.progress.next_ordinal==b.progress.next_ordinal);
  BANK357_CHECK(a.progress.search.upper_bound==b.progress.search.upper_bound&&a.progress.search.lower_bound==b.progress.search.lower_bound);
  BANK357_CHECK(a.progress.search.initial.bounds.derivations==b.progress.search.initial.bounds.derivations);
  BANK357_CHECK(a.limits.family.kernel.work.max_work==b.limits.family.kernel.work.max_work);
}
void empty(l::workspace& w){l::workspace_snapshot r{};error e{};BANK357_CHECK(w.list_objects(r,e));
  BANK357_CHECK(!w.object_count()&&!r.graph_count&&!r.fold_count&&!r.has_part_bank&&!r.private_owned_bytes&&!r.private_reserved_bytes);}
void score_roster_point(l::workspace& w,l::rs_fold_handle h){error e{};const auto* point=w.rs_fold_view(h,e);BANK357_CHECK(point);
  const auto actual=p::read_literal(*point);bool contained{};
  for(unsigned x=0;x<3;++x)for(unsigned y=0;y<2;++y){const auto candidate=f::display(x,y);contained=contained||p::same_tree(actual,actual.root,candidate,candidate.root);}
  BANK357_CHECK(contained);p::observations(*point,f::observations());
  l::resident_rs_score_report score{};BANK357_CHECK(w.rs_score(h,{},score,e)&&score.scoring.completed&&score.scoring.score==20&&score.scoring.ua_score==2);++full_scores;
}
struct setup {
  l::rs_part_bank_handle bank{};l::rs_chart_session_handle old{};
  l::resident_rs_chart_session_report history{};
};
setup initial(l::workspace& w,const paths& q){error e{};setup s{};
  const auto carrier=p::load(w,"carrier",q.source[0]);l::resident_rs_part_bank_report begun{};
  BANK357_CHECK(w.begin_rs_part_bank("bank",carrier,{p::text("family-complete-original-leaf-a"),6},{},l::rs_part_bank_mode::partitioned,s.bank,begun,e));
  BANK357_CHECK(w.drop_rs_fold(carrier,e));
  for(unsigned i=1;i<5;++i){const auto donor=p::load(w,"donor",q.source[i]);l::resident_rs_part_bank_chart_add_report r{};
    BANK357_CHECK(w.add_rs_part_bank_chart(s.bank,donor,6,6,{},r,e)&&r.published&&r.source_added&&r.after.donor_count==i);
    BANK357_CHECK(w.drop_rs_fold(donor,e));}
  BANK357_CHECK(stats(w,s.bank).family.derivations==6);
  BANK357_CHECK(w.begin_rs_chart_session("old",s.bank,{6,6},{},s.old,s.history,e));
  BANK357_CHECK(s.history.progress.phase==rs_chart_session_phase::paused&&s.history.progress.search.upper_bound==20&&s.history.progress.search.initial.bounds.lower_bound==18);
  return s;
}
void finish_old(l::workspace& w,setup& s){error e{};l::resident_rs_chart_session_report state{};
  BANK357_CHECK(w.inspect_rs_chart_session(s.old,state,e));same_history(s.history,state);++old_histories;
  BANK357_CHECK(w.advance_rs_chart_session(s.old,1,state,e));
  l::rs_fold_handle result{};BANK357_CHECK(w.finish_rs_chart_session("old_point",s.old,result,state,e));
  score_roster_point(w,result);BANK357_CHECK(w.drop_rs_chart_session(s.old,e)&&w.drop_rs_fold(result,e));
}
uint64_t stage_case(const paths& q,uint64_t target,bool save=false){
  phase="actual donor-array stage construction, borrowed roster, failed prefix release and old history";
  memory_budget memory{64*p::mib};uint64_t calls{};
  {l::workspace w{memory,p::options()};error e{};auto s=initial(w,q);const auto donor=p::load(w,"rotation",q.source[5]);
   const auto before=stats(w,s.bank);l::resident_rs_part_bank_chart_add_report r{};bool ok{},hit{};
   {fault fail{target};ok=w.add_rs_part_bank_chart(s.bank,donor,6,6,{},r,e);calls=allocation_calls;hit=allocation_hit;}
   ++stages;
   if(!ok){BANK357_CHECK(hit&&!r.published&&!r.source_added);same_bank(before,stats(w,s.bank));++failed_stages;
     late_append_failures+=r.append.attempted;
     l::resident_rs_chart_session_report old{};BANK357_CHECK(w.inspect_rs_chart_session(s.old,old,e));same_history(s.history,old);
     // A real staged-prefix failure must not poison the next ordinary stage.
     BANK357_CHECK(w.add_rs_part_bank_chart(s.bank,donor,6,6,{},r,e)&&r.published&&r.source_added);
   }else BANK357_CHECK(r.published&&r.source_added);
   BANK357_CHECK(r.after.version==before.version+1&&r.after.donor_count==before.donor_count+1&&r.after.family.derivations==7);
   BANK357_CHECK(w.drop_rs_fold(donor,e));
   if(save){l::resident_rs_part_bank_checkpoint_report saved{};BANK357_CHECK(w.checkpoint_rs_part_bank(s.bank,q.archive,{},saved,e)&&saved.completed&&saved.published);}
   BANK357_CHECK(w.retire_rs_part_bank(s.bank,e));finish_old(w,s);empty(w);
  }
  BANK357_CHECK(!memory.current()&&!allocation_armed);return calls;
}
uint64_t restore_case(const paths& q,uint64_t target){
  phase="restored fixed-count donor wrapper arrays, provider lifetime and retired old roster";
  memory_budget memory{64*p::mib};uint64_t calls{};
  {l::workspace w{memory,p::options()};error e{};auto s=initial(w,q);BANK357_CHECK(w.retire_rs_part_bank(s.bank,e));
   l::rs_part_bank_handle loaded{};l::resident_rs_part_bank_restore_report r{};bool ok{},hit{};
   {fault fail{target};ok=w.restore_rs_part_bank("restored",q.archive,{},loaded,r,e);calls=allocation_calls;hit=allocation_hit;}
   ++restores;
   if(!ok){BANK357_CHECK(hit&&!r.completed&&!r.published&&!loaded.generation);++failed_restores;
     l::rs_part_bank_handle absent{};BANK357_CHECK(!w.lookup_rs_part_bank("restored",absent,e));
     l::resident_rs_chart_session_report old{};BANK357_CHECK(w.inspect_rs_chart_session(s.old,old,e));same_history(s.history,old);
     BANK357_CHECK(w.restore_rs_part_bank("restored",q.archive,{},loaded,r,e)&&r.completed&&r.published);
   }
   BANK357_CHECK(stats(w,loaded).donor_count==5&&stats(w,loaded).family.derivations==7);
   BANK357_CHECK(w.retire_rs_part_bank(loaded,e));finish_old(w,s);empty(w);
  }
  BANK357_CHECK(!memory.current()&&!allocation_armed);return calls;
}
void work_and_cancel(const paths& q){
  phase="public work and cancellation stage prefixes preserve old donor version";
  memory_budget memory{64*p::mib};
  {l::workspace w{memory,p::options()};error e{};auto s=initial(w,q);const auto donor=p::load(w,"rotation",q.source[5]);
   const auto before=stats(w,s.bank);ogi::stop_source stop{};BANK357_CHECK(stop.request_stop());
   for(unsigned i=0;i<2;++i){rs_context_limits limits{};if(!i)limits.work.max_work=0;else limits.cancellation=stop.get_token();
     l::resident_rs_part_bank_chart_add_report r{};BANK357_CHECK(!w.add_rs_part_bank_chart(s.bank,donor,6,6,limits,r,e)&&!r.published&&!r.source_added);
     same_bank(before,stats(w,s.bank));l::resident_rs_chart_session_report old{};BANK357_CHECK(w.inspect_rs_chart_session(s.old,old,e));same_history(s.history,old);}
   BANK357_CHECK(w.drop_rs_fold(donor,e)&&w.retire_rs_part_bank(s.bank,e));finish_old(w,s);empty(w);
  }
  BANK357_CHECK(!memory.current());
}
void rebase(const paths& q){
  phase="existing strict adoption rebase retains old carrier and independent history";
  const auto data=t::strict_data();memory_budget memory{64*p::mib};
  {l::workspace w{memory,t::options()};error e{};const auto carrier=t::load(w,"carrier",q.strict);
   const auto* source=w.rs_fold_view(carrier,e);BANK357_CHECK(source);const auto original=t::read(*source);
   const auto predicted=t::strict_prediction(original,t::find(original,63));
   const auto bank=t::begin(w,carrier,6);BANK357_CHECK(w.drop_rs_fold(carrier,e));
   l::rs_chart_session_handle old{};l::resident_rs_chart_session_report history{};
   BANK357_CHECK(w.begin_rs_chart_session("pre_rebase",bank,{6,6},{},old,history,e));
   l::rs_fold_handle winner{};l::resident_rs_part_bank_round_report r{};
   BANK357_CHECK(w.create_rs_part_bank_round("winner",bank,predicted.seed,2,{},winner,r,e));
   BANK357_CHECK(r.completed&&r.published&&r.adopted&&r.context_rebuilt&&r.after.donor_count==3&&r.after.family.seed_score==2&&!r.after.family.seed_ua_score);++rebases;
   l::resident_rs_chart_session_report observed{};BANK357_CHECK(w.inspect_rs_chart_session(old,observed,e));same_history(history,observed);
   l::resident_rs_part_bank_checkpoint_report saved{};BANK357_CHECK(w.checkpoint_rs_part_bank(bank,q.rebased,{},saved,e)&&saved.published);
   BANK357_CHECK(w.retire_rs_part_bank(bank,e));
   const auto* point=w.rs_fold_view(winner,e);BANK357_CHECK(point);t::observations(*point,data);
   const auto chosen=t::read(*point);const auto independent=t::exhaustive(chosen,data);
   BANK357_CHECK(independent.total==2&&!independent.ua&&t::cherry(chosen,0,2)&&t::cherry(chosen,3,5));
   l::resident_rs_checkpoint_report checkpoint{};BANK357_CHECK(w.rs_checkpoint(winner,q.winner,{},checkpoint,e)&&checkpoint.checkpoint.verified&&checkpoint.checkpoint.published);
   BANK357_CHECK(w.drop_rs_fold(winner,e));
   l::rs_fold_handle previous{};BANK357_CHECK(w.finish_rs_chart_session("old_seed",old,previous,observed,e));
   const auto* seed=w.rs_fold_view(previous,e);BANK357_CHECK(seed);const auto old_score=t::exhaustive(t::read(*seed),data);
   BANK357_CHECK(old_score.total==4&&!old_score.ua);BANK357_CHECK(w.drop_rs_chart_session(old,e)&&w.drop_rs_fold(previous,e));
   l::rs_part_bank_handle restored{};l::resident_rs_part_bank_restore_report reload{};
   BANK357_CHECK(w.restore_rs_part_bank("rebased",q.rebased,{},restored,reload,e)&&reload.published&&reload.after.donor_count==3&&reload.after.family.seed_score==2);
   BANK357_CHECK(w.retire_rs_part_bank(restored,e));empty(w);
  }
  BANK357_CHECK(!memory.current());
}
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){
  if(allocation_armed){++allocation_calls;if(allocation_target&&allocation_calls==allocation_target){allocation_hit=true;return nullptr;}}
  return __real_malloc(bytes);
}
int main(){char directory[]="/tmp/ogi-bank-array357-XXXXXX";BANK357_CHECK(mkdtemp(directory));paths q{directory};emit(q);
  const auto stage_allocations=stage_case(q,0,true);BANK357_CHECK(stage_allocations);
  const auto stage_prefix=stage_allocations<128?stage_allocations:128;
  for(uint64_t i=1;i<=stage_prefix;++i)stage_case(q,i);
  if(stage_allocations>stage_prefix)stage_case(q,stage_allocations);
  stage_case(q,stage_allocations+1);
  const auto restore_allocations=restore_case(q,0);BANK357_CHECK(restore_allocations);
  const auto restore_prefix=restore_allocations<128?restore_allocations:128;
  for(uint64_t i=1;i<=restore_prefix;++i)restore_case(q,i);
  if(restore_allocations>restore_prefix)restore_case(q,restore_allocations);
  restore_case(q,restore_allocations+1);work_and_cancel(q);rebase(q);
  BANK357_CHECK(failed_stages&&failed_restores&&late_append_failures&&old_histories==stages+restores+1&&rebases==1);
  printf("bank-array357 stage_cases=%llu stage_failures=%llu append_attempted_failures=%llu restore_cases=%llu restore_failures=%llu histories=%llu rebase=%llu score_checks=%llu artifacts=%s PASS\n",
    (unsigned long long)stages,(unsigned long long)failed_stages,(unsigned long long)late_append_failures,
    (unsigned long long)restores,(unsigned long long)failed_restores,(unsigned long long)old_histories,
    (unsigned long long)rebases,(unsigned long long)full_scores,directory);
}
