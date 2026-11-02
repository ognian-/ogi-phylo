#include "rs_chart_optimize_fixture.hpp"
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace g=rs_chart_optimize_test;namespace p=rs_chart_prefix_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;namespace l=larch3;
uint64_t calls{},complete{},retained{},unavailable{},cursor_denials{},grammar_runs{};const char* stage="start";
[[noreturn]]void fail(const char* x,int line){fprintf(stderr,"resident optimize:%d %s stage=%s calls=%llu C=%llu R=%llu U=%llu\n",line,x,stage,
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
l::rs_part_bank_stats inspect(l::workspace& w,l::rs_part_bank_handle h){error e{};l::rs_part_bank_stats s{};CHECK(w.inspect_rs_part_bank(h,s,e));return s;}
l::rs_part_bank_handle bank(l::workspace& w,l::rs_fold_handle a,l::rs_fold_handle d){error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_report r{};
 CHECK(w.begin_rs_part_bank("bank",a,b::selector(),{},l::rs_part_bank_mode::partitioned,h,r,e)&&r.published&&w.add_rs_part_bank(h,d,{},r,e)&&r.changed);return h;}
rs_scaffold_outcome invoke(l::workspace& w,const char* name,l::rs_part_bank_handle h,uint64_t lo,uint64_t hi,uint64_t prefixes,uint64_t witnesses,
 rs_context_limits limits,l::rs_fold_handle& point,l::resident_rs_chart_optimize_report& r,error& e,rs_chart_optimize_trace* trace=nullptr){
 ++calls;fprintf(stderr,"resident_optimize_start call=%llu prefixes=%llu witnesses=%llu\n",(unsigned long long)calls,(unsigned long long)prefixes,(unsigned long long)witnesses);fflush(stderr);
 const auto value=w.create_rs_chart_optimize(name,h,lo,hi,prefixes,witnesses,limits,point,r,e,trace);
 if(value==rs_scaffold_outcome::complete)++complete;else if(value==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
 fprintf(stderr,"resident_optimize_attempt call=%llu outcome=%u stop=%u initial=%u prefixes=%llu dp=%llu witness=%llu score=%llu improvements=%llu lower=%llu upper=%llu published=%u\n",(unsigned long long)calls,unsigned(value),unsigned(r.optimization.stop),unsigned(r.optimization.initial.bounds.completed),
  (unsigned long long)r.optimization.prefix_transactions,(unsigned long long)r.optimization.dp_attempts,(unsigned long long)r.optimization.witness_attempts,(unsigned long long)r.optimization.whole_score_attempts,(unsigned long long)r.optimization.improvements,(unsigned long long)r.optimization.lower_bound,(unsigned long long)r.optimization.upper_bound,unsigned(r.published));return value;
}
void verified(l::workspace& w,l::rs_fold_handle h,const f::tree& t,const f::data& d){error e{};const auto* point=w.rs_fold_view(h,e);CHECK(point);g::verified(*point,t,d);}
void cursorless(l::workspace& w,l::rs_fold_handle h){error e{};l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_sampled_search_report r{};++cursor_denials;
 CHECK(w.create_rs_sampled_search("unexpected",h,1,{},out,r,e)==l::rs_sampled_search_outcome::unavailable&&e.code==errc::unsupported&&b::same(out,sentinel)&&!r.published&&!r.work);}
void accounting(const l::resident_rs_chart_optimize_report& r){const auto& x=r.optimization;
 CHECK(r.work==r.control_work+r.kernel_work&&r.kernel_work==x.work&&x.work==x.initial.work+x.setup_work+x.control_work+x.restore_work+x.bound_work+x.witness_work&&
 x.source_copy_bytes==x.initial.source_copy_bytes+x.extra_copy_bytes&&!x.initial.bounds.selected_verification.completed&&!x.initial.bounds.selected_work&&x.verification_work<=x.initial.bounds.seed_work+x.witness_work);}
void disjoint(const char* a,const char* d,const char* checkpoint,bool swapped,storage_backend backend){
 stage="owned strictTOTAL gain and honest pending witness/prefix censors survive retirement";const auto data=b::observations();memory_budget memory{64*f::mib},metadata{8*f::mib};{
  l::workspace w{memory,b::options(backend)};error e{};const auto carrier=b::load(w,"carrier",swapped?d:a),donor=b::load(w,"donor",swapped?a:d);const auto owner=bank(w,carrier,donor);const auto before=inspect(w,owner);
  CHECK(w.drop_rs_fold(carrier,e)&&w.drop_rs_fold(donor,e));rs_chart_optimize_trace trace{metadata};l::rs_fold_handle saved{};const uint64_t prefixes[]{100,0,7,100},witnesses[]{1,1,1,0};
  for(unsigned i=0;i<4;++i){l::rs_fold_handle point{};l::resident_rs_chart_optimize_report r{};const auto value=invoke(w,i ? "owned" : "saved",owner,3,3,prefixes[i],witnesses[i],{},point,r,e,&trace);const auto& x=r.optimization;const bool done=swapped?i==0:i!=1;
   CHECK(value==(done?rs_scaffold_outcome::complete:rs_scaffold_outcome::retained_incomplete)&&r.published&&r.retained&&r.status==(done?rs_status::complete:rs_status::incomplete)&&x.completed==done&&x.optimal==done&&x.initial.bounds.completed&&x.initial.bounds.lower_bound==12&&x.initial.bounds.upper_bound==(swapped?14u:13u)&&x.initial.bounds.verification.ua_score==(swapped?2u:1u));
   accounting(r);const bool gain=swapped&&i==0;const auto total=gain||!swapped?13u:14u;CHECK(x.upper_bound==total&&x.verification.score==total&&x.verification.ua_score==(total==13?1u:2u)&&x.improvements==unsigned(gain)&&x.witness_attempts==unsigned(gain)&&x.whole_scores_completed==unsigned(gain)&&x.returned_identity==!gain&&x.lower_bound==(done?13u:12u));
   if(i==1)CHECK(x.stop==rs_chart_optimize_stop::prefix_limit&&!x.prefix_transactions&&!x.dp_attempts);
   else if(swapped&&i==2)CHECK(x.stop==rs_chart_optimize_stop::prefix_limit&&x.prefix_transactions==7&&!x.provisional_gains);
   else if(swapped&&i==3)CHECK(x.stop==rs_chart_optimize_stop::witness_limit&&x.prefix_transactions==8&&x.bounds_completed==8&&x.provisional_gains==1&&!x.witness_attempts);
   else CHECK(x.stop==rs_chart_optimize_stop::exhausted&&x.prefix_transactions==(swapped?8u:2u));
   verified(w,point,b::display(total==13?0:15),data);b::bank_unchanged(before,inspect(w,owner));b::bank_unchanged(r.before,r.after);
   if(i)CHECK(w.drop_rs_fold(point,e));else saved=point;
  }
  cursorless(w,saved);CHECK(w.retire_rs_part_bank(owner,e));verified(w,saved,b::display(),data);cursorless(w,saved);CHECK(trace.initial.domain.parts.size()==4);trace.reset();CHECK(!metadata.current());
  l::resident_rs_checkpoint_report report{};CHECK(w.rs_checkpoint(saved,checkpoint,{},report,e)&&report.completed&&report.checkpoint.verified&&w.drop_rs_fold(saved,e)&&!w.object_count());
 }CHECK(!memory.current()&&!metadata.current());
 {l::workspace w{memory,b::options(backend)};const auto point=b::load(w,"fresh",checkpoint);verified(w,point,b::display(),data);cursorless(w,point);error e{};CHECK(w.drop_rs_fold(point,e)&&!w.object_count());}
 CHECK(!memory.current()&&!unlink(checkpoint));
}
void nested(const char* a,const char* d){
 stage="bandpreorder nestedraw256, coarse4x4 and zeroport identitydomain";memory_budget memory{64*f::mib};{
  l::workspace w{memory,b::options()};error e{};const auto carrier=b::load(w,"carrier",d),donor=b::load(w,"donor",a);const auto owner=bank(w,carrier,donor);const auto before=inspect(w,owner);
  const uint64_t minimum[]{3,6,3,99},maximum[]{6,6,6,99},prefixes[]{100,100,0,0};
  for(unsigned i=0;i<4;++i){l::rs_fold_handle point{};l::resident_rs_chart_optimize_report r{};const auto value=invoke(w,"owned",owner,minimum[i],maximum[i],prefixes[i],1,{},point,r,e);const auto& x=r.optimization;
   CHECK(value==(i==2?rs_scaffold_outcome::retained_incomplete:rs_scaffold_outcome::complete)&&r.published&&r.retained&&x.witness_verified&&x.initial.bounds.completed);accounting(r);
   if(i<2)CHECK(x.upper_bound==13&&x.lower_bound==13&&x.selected_derivation==(i==0?51u:15u)&&x.initial.bounds.derivations==(i==0?256u:16u)&&x.improvements==1);
   else if(i==2)CHECK(x.upper_bound==14&&x.lower_bound==12&&x.stop==rs_chart_optimize_stop::prefix_limit&&!x.improved);
   else CHECK(x.upper_bound==14&&x.lower_bound==14&&x.stop==rs_chart_optimize_stop::root_bound&&!x.prefix_transactions&&!x.witness_attempts&&!x.initial.bounds.part_count);
   verified(w,point,b::display(i<2?0:15),b::observations());cursorless(w,point);CHECK(w.drop_rs_fold(point,e));b::bank_unchanged(before,inspect(w,owner));b::bank_unchanged(r.before,r.after);
  }
 }CHECK(!memory.current());
}
void guards(const char* a,const char* d){
 stage="typedbands/capacity/names/stale/cancellation preserve namespacebankandout";memory_budget memory{64*f::mib};ogi::stop_source stop{};auto options=b::options();options.cancellation=stop.get_token();{
  l::workspace w{memory,options};error e{};const auto carrier=b::load(w,"carrier",a),donor=b::load(w,"donor",d);const auto owner=bank(w,carrier,donor);const auto before=inspect(w,owner);const auto count=w.object_count(),owned=w.owned_bytes(),reserved=w.reserved_bytes();
  const auto deny=[&](const char* name,uint64_t lo,uint64_t hi,rs_context_limits limits={},rs_chart_optimize_trace* trace=nullptr,l::rs_part_bank_handle handle=l::rs_part_bank_handle{}){
   l::rs_fold_handle point{71,73,nullptr};const auto sentinel=point;l::resident_rs_chart_optimize_report r{};const auto target=handle.owner?handle:owner;
   CHECK(invoke(w,name,target,lo,hi,100,1,limits,point,r,e,trace)==rs_scaffold_outcome::unavailable&&!r.published&&!r.optimization.witness_verified&&b::same(point,sentinel));
   CHECK(w.object_count()==count&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved);b::bank_unchanged(before,inspect(w,owner));};
  deny("zero",0,3);deny("backwards",4,3);deny("carrier",3,3);deny("bad-name",3,3);rs_context_limits limits{};limits.max_classes=1;deny("classes",3,3,limits);
  limits={};limits.work.max_work=0;deny("work",3,3,limits);memory_budget none{0};rs_chart_optimize_trace trace{none};deny("trace",3,3,{},&trace);trace.reset();CHECK(!none.current());
  auto stale=owner;++stale.generation;deny("stale",3,3,{},nullptr,stale);CHECK(stop.request_stop());deny("cancelled",3,3);
 }CHECK(!memory.current());
}
void grammar(){
 stage="six authoredcaptures carryfourfullnumericexpressions withoutquotachange";memory_budget memory{16*f::mib};
 const char* invalid[]{"rs_chart_optimize(out,bank,3,3,8);","rs_chart_optimize(out,bank,3,3,8,1,2);","rs_chart_optimize(out,bank,3,3,8,1+);","rs_chart_optimize(8,bank,3,3,8,1);"};
 const char* valid[]{"const lo=1+2;const hi=lo+0;const prefixes=2*4;const extra=3-2;rs_chart_optimize(out,bank,lo,hi,prefixes,extra);","rs_chart_optimize(out,bank,3,3,0,0);","rs_chart_optimize(out,bank,0,3,8,1);"};
 constexpr unsigned workers[]{1,4};for(auto count:workers){for(const auto program:invalid){l::command_frontend front{memory};error e{};++grammar_runs;CHECK(front.begin(b::text(program),e)&&front.refine(count,e)==l::parse_status::invalid&&e.code==errc::malformed);}
  for(const auto program:valid){l::command_frontend front{memory};error e{};++grammar_runs;CHECK(front.begin(b::text(program),e)&&front.refine(count,e)==l::parse_status::ready);}}
 CHECK(!memory.current());
}
}
int main(){char dir[]="/tmp/ogi-chart-optimize-original-XXXXXX";CHECK(mkdtemp(dir));char paths[3][256]{};for(unsigned i=0;i<3;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/%u.pb",dir,i)>0);
 b::write(paths[0],b::display(),b::observations());b::write(paths[1],b::display(15),b::observations());
 disjoint(paths[0],paths[1],paths[2],false,storage_backend::chain);disjoint(paths[0],paths[1],paths[2],true,storage_backend::cdra);nested(paths[0],paths[1]);guards(paths[0],paths[1]);grammar();
 CHECK(!unlink(paths[0])&&!unlink(paths[1])&&!rmdir(dir));CHECK(calls==21&&complete==7&&retained==5&&unavailable==9&&cursor_denials==10&&grammar_runs==14&&g::fresh_scores==16);
 printf("PASS resident optimize calls=%llu C=%llu R=%llu U=%llu cursorless=%llu grammar=%llu external_scores=%llu\n",(unsigned long long)calls,(unsigned long long)complete,
  (unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)cursor_denials,(unsigned long long)grammar_runs,(unsigned long long)g::fresh_scores);
}
