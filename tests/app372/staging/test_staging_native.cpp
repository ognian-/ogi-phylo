#include "staging_fixture.hpp"
namespace s=staging372;using namespace ogi_phylo;
namespace {
uint64_t cuts{},committed_partial{},cancelled_prefix{},allocation_prefix{},short_prefix{};
struct baseline {uint64_t initial_work{},call_work{},score{},ua{};};
void members(const rs_local_domain& owner){error e{};for(uint64_t i=0;i<101;++i){uint64_t leaf=__UINT64_MAX__;S372(owner.inspect_locus_member(0,i,leaf,e)&&leaf==i);}}
void retain(s::native_owner& n,const rs_local_domain_metrics& after,const char* directory){
 char archive[1024]{};s::previous::path(archive,directory,"staging.native.archive");s::previous::io_roles io{};rs_local_domain_persistence_metrics saved{};error e{};
 S372(n.owner.checkpoint(archive,io.budgets(n.memory.roles.scratch),io.io,s::previous::persistence(),saved,e)&&saved.completed&&saved.published&&io.empty());
 S372(saved.carrier.verified&&saved.carrier.reload_score.completed&&saved.carrier.reload_score.score==after.score&&saved.carrier.reload_score.ua_score==after.ua);s::previous::same_attempt(after.attempt,saved.domain.attempt);
 archive372::bytes wire;wire.read(archive);const auto frame=s::read_archive(wire,after.moves);S372((frame.version==2||frame.version==3)&&frame.epoch_words==37&&frame.epoch[30]==1);
 s::resources reload_memory{};
 {rs_local_domain reload{};s::previous::io_roles reload_io{};rs_local_domain_persistence_metrics loaded{};uint64_t extra{};
  S372(reload.restore(archive,reload_memory.roles.budgets(),reload_memory.roles.output(),reload_io.budgets(reload_memory.roles.scratch),reload_io.io,s::previous::persistence(),extra,loaded,e)&&loaded.restored&&loaded.completed&&reload_io.empty());
  const auto restored=s::inspect(reload);s::restored(saved.domain,restored);s::previous::empty(loaded.domain.attempt);members(reload);s::policy(reload);
  rs_local_locus_metrics history{};S372(reload.inspect_locus(0,history,e)&&history.committed&&history.member_count==101&&history.moves==after.moves&&history.starts==after.starts);
  rs_fold detached{},reloaded{};rs_local_domain_metrics finished{},loaded_finish{};
  S372(n.owner.finish(detached,finished,e)&&reload.finish(reloaded,loaded_finish,e));n.owner.reset();reload.reset();
  // All source/owner wrappers are gone. Providers outlive these owned witnesses.
  s::whole(detached,n.input,after.score,after.ua);s::whole(reloaded,n.input,after.score,after.ua);S372(!io.io.current());
 }
 S372(reload_memory.empty());archive372::bytes unchanged;unchanged.read(archive);S372(wire.size==unchanged.size&&!memcmp(wire.data,unchanged.data,size_t(wire.size))&&unlink(archive)==0);
}
baseline control(bool all_a){s::resources memory{};baseline result{};
 {s::native_owner n{memory,{all_a}};s::policy(n.owner);const auto before=s::inspect(n.owner);error e{};const auto* source=n.owner.carrier_view(e);S372(source);s::whole(*source,n.input,before.score,before.ua);
  rs_local_domain_metrics out{};n.owner.advance(1,out,e);const auto after=s::inspect(n.owner);s::previous::closed(before,out,after);rs_local_locus_metrics row{};S372(n.owner.inspect_locus(0,row,e));s::row(before,out,row,n.input);members(n.owner);
  S372(row.search.starts_finished);if(!all_a)S372(s::useful(before,after,row));const auto* carrier=n.owner.carrier_view(e);S372(carrier);s::whole(*carrier,n.input,after.score,after.ua);result={before.allowances.work_spent,out.work,after.score,after.ua};
 }
 S372(memory.empty()&&result.call_work);return result;
}
void partial_prefix(const baseline& high,const char* directory){bool found{};
 for(unsigned numerator:s::fractions){s::resources memory{};const auto cap=s::lower_cap(high.initial_work,high.call_work,numerator);
  {s::native_owner n{memory,{},cap};const auto before=s::inspect(n.owner);error e{};const auto* carrier=n.owner.carrier_view(e);S372(carrier);const auto original=s::shape(*carrier);rs_local_domain_metrics out{};
   n.owner.advance(1,out,e);const auto after=s::inspect(n.owner);s::previous::closed(before,out,after);++cuts;
   if(out.attempt.committed){rs_local_locus_metrics row{};S372(n.owner.inspect_locus(0,row,e));s::row(before,out,row,n.input);members(n.owner);const auto* held=n.owner.carrier_view(e);S372(held);s::whole(*held,n.input,after.score,after.ua);
    if(s::partial(row)&&s::useful(before,after,row)){S372(row.search.stop!=rs_local_spr_search_stop::none);++committed_partial;found=true;retain(n,after,directory);}
   }else s::rollback(n,before,out,original);
  }
  S372(memory.empty());if(found)break;
 }
 S372(found&&committed_partial);
}
void failures(const baseline& high){
 // One remaining unit is admitted, but cannot fund this literal source pass.
 {s::resources memory{};{s::native_owner n{memory,{},high.initial_work+1};const auto before=s::inspect(n.owner);error e{};const auto* source=n.owner.carrier_view(e);S372(source);const auto original=s::shape(*source);rs_local_domain_metrics out{};n.owner.advance(1,out,e);const auto after=s::inspect(n.owner);s::previous::closed(before,out,after);s::rollback(n,before,out,original);S372(!out.attempt.search_returned&&!out.attempt.starts_finished);++short_prefix;}S372(memory.empty());}
 for(unsigned mode=0;mode<2;++mode){s::resources memory{};
  {s::native_owner n{memory};const auto before=s::inspect(n.owner);error e{};const auto* source=n.owner.carrier_view(e);S372(source);const auto original=s::shape(*source);ogi::stop_source stop{};rs_local_domain_metrics out{};
   staging372_fault::arm(mode==1,mode==0?&stop:nullptr);n.owner.advance(1,out,e,stop.get_token());const auto observed=staging372_fault::disarm();const auto after=s::inspect(n.owner);s::previous::closed(before,out,after);s::rollback(n,before,out,original);
   S372(observed.completed&&after.allowances.work_spent>before.allowances.work_spent);if(mode==0){S372(stop.stop_requested()&&out.cancelled&&out.attempt.cancelled);++cancelled_prefix;}else{S372(observed.hit&&e.code==errc::resource_limit&&out.attempt.failure_code==errc::resource_limit);++allocation_prefix;}
  }S372(memory.empty());
 }
 S372(short_prefix&&cancelled_prefix&&allocation_prefix);
}
}
int main(int argc,char** argv){S372(argc==2);s::phase="all-A independent zero lower bound";control(true);s::phase="high-work literal mixed control";const auto high=control(false);s::phase="finite public WORK cuts require actual committed partial alternative";partial_prefix(high,argv[1]);s::phase="short cancellation allocation prefixes preserve canonical boundary";failures(high);
 printf("App372 ORIGINAL staging/native PASS cuts=%llu committed_partial=%llu short=%llu cancelled=%llu allocation=%llu\n",(unsigned long long)cuts,(unsigned long long)committed_partial,(unsigned long long)short_prefix,(unsigned long long)cancelled_prefix,(unsigned long long)allocation_prefix);
}
