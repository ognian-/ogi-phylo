#include "rs_chart_prefix_fanout_fixture.hpp"
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace g=rs_chart_fanout_test;namespace p=rs_chart_prefix_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;namespace l=larch3;
uint64_t calls{},complete{},retained{},unavailable{},cursor_denials{},grammar_runs{};const char* stage="start";
[[noreturn]]void fail(const char* x,int line){fprintf(stderr,"resident fanout:%d %s stage=%s calls=%llu C=%llu R=%llu U=%llu\n",line,x,stage,
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
l::rs_part_bank_stats inspect(l::workspace& w,l::rs_part_bank_handle h){error e{};l::rs_part_bank_stats s{};CHECK(w.inspect_rs_part_bank(h,s,e));return s;}
l::rs_part_bank_handle bank(l::workspace& w,l::rs_fold_handle a,l::rs_fold_handle d){error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_report r{};
 CHECK(w.begin_rs_part_bank("bank",a,b::selector(),{},l::rs_part_bank_mode::partitioned,h,r,e)&&r.published&&w.add_rs_part_bank(h,d,{},r,e)&&r.changed);return h;}
rs_scaffold_outcome invoke(l::workspace& w,const char* name,l::rs_part_bank_handle h,uint64_t lo,uint64_t hi,uint64_t k,uint64_t rank,uint64_t maximum,
 rs_context_limits limits,l::rs_fold_handle& point,l::resident_rs_chart_fanout_report& r,error& e,rs_chart_fanout_trace* trace=nullptr){
 ++calls;fprintf(stderr,"resident_fanout_start call=%llu K=%llu rank=%llu max_children=%llu\n",(unsigned long long)calls,(unsigned long long)k,(unsigned long long)rank,(unsigned long long)maximum);fflush(stderr);
 const auto value=w.create_rs_chart_prefix_fanout(name,h,lo,hi,k,rank,maximum,limits,point,r,e,trace);
 if(value==rs_scaffold_outcome::complete)++complete;else if(value==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
 fprintf(stderr,"resident_fanout_attempt call=%llu outcome=%u parent=%u child_transactions=%llu dp=%llu completed=%llu split=%u published=%u\n",(unsigned long long)calls,unsigned(value),
  unsigned(r.fanout.parent.completed),(unsigned long long)r.fanout.child_transactions,(unsigned long long)r.fanout.dp_attempts,(unsigned long long)r.fanout.children_completed,unsigned(r.fanout.split_lower_bound_available),unsigned(r.published));return value;
}
void verified(l::workspace& w,l::rs_fold_handle h,const f::tree& t,const f::data& d){error e{};const auto* point=w.rs_fold_view(h,e);CHECK(point);g::verified(*point,t,d);}
void cursorless(l::workspace& w,l::rs_fold_handle h){error e{};l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_sampled_search_report r{};++cursor_denials;
 CHECK(w.create_rs_sampled_search("unexpected",h,1,{},out,r,e)==l::rs_sampled_search_outcome::unavailable&&e.code==errc::unsupported&&b::same(out,sentinel)&&!r.published&&!r.work);}
void accounting(const l::resident_rs_chart_fanout_report& r){const auto& x=r.fanout;
 CHECK(r.work==r.control_work+r.kernel_work&&r.kernel_work==x.work&&x.work==x.parent.work+x.setup_work+x.control_work+x.child_work&&x.child_work==x.restore_work+x.bound_work);
 CHECK(x.source_copy_bytes==x.parent.source_copy_bytes+x.extra_copy_bytes&&!x.parent.initial.bounds.selected_verification.completed&&!x.parent.initial.bounds.selected_work);}
void disjoint(const char* a,const char* d,const char* checkpoint,bool swapped,storage_backend backend){
 stage="weighted split13 versus parent12 with unchangedGLOBAL13or14 and ownedretirement";const auto data=b::observations();const auto identity=b::display(swapped?15:0);const auto global=f::oracle(identity,data);
 memory_budget memory{64*f::mib},metadata{8*f::mib};{
  l::workspace w{memory,b::options(backend)};error e{};const auto carrier=b::load(w,"carrier",swapped?d:a),donor=b::load(w,"donor",swapped?a:d);const auto owner=bank(w,carrier,donor);const auto before=inspect(w,owner);
  CHECK(w.drop_rs_fold(carrier,e)&&w.drop_rs_fold(donor,e));rs_chart_fanout_trace trace{metadata};l::rs_fold_handle saved{};const uint64_t maxima[]{0,1,2,9};
  for(auto maximum:maxima){l::rs_fold_handle result{};l::resident_rs_chart_fanout_report r{};const auto value=invoke(w,"owned",owner,3,3,0,0,maximum,{},result,r,e,&trace);const auto started=maximum<2?maximum:2;
   CHECK(value==(maximum<2?rs_scaffold_outcome::retained_incomplete:rs_scaffold_outcome::complete)&&r.published&&r.retained&&r.status==(maximum<2?rs_status::incomplete:rs_status::complete));
   accounting(r);const auto& x=r.fanout;CHECK(x.parent.completed&&x.parent.initial.bounds.completed&&x.parent.prefix_lower_bound==12&&x.parent.initial.bounds.lower_bound==12&&
    x.global_upper_bound==global.total&&x.global_ua_score==global.ua&&x.children==2&&x.child_transactions==started&&x.dp_attempts==started&&x.children_completed==started&&
    x.split_lower_bound_available==(maximum>=2)&&trace.children.size()==started&&trace.completed==(maximum>=2));
   if(maximum>=2)CHECK(x.stop==rs_chart_fanout_stop::children_complete&&x.split_lower_bound==13&&x.split_refuted==!swapped);
   else CHECK(x.stop==rs_chart_fanout_stop::child_limit&&!x.split_lower_bound&&!x.split_refuted);
   for(unsigned i=0;i<started;++i){const auto& row=trace.children[i];const auto total=(bool(i)^swapped)?14u:13u;
    CHECK(row.ordinal==i&&row.partition==i&&!row.left&&!row.right&&row.completed&&row.lower_bound_available&&row.lower_bound==total&&
     row.returned_prefix_witness==(i==0)&&row.refuted==(total>=global.total));}
   verified(w,result,identity,data);b::bank_unchanged(before,inspect(w,owner));b::bank_unchanged(r.before,r.after);
   if(maximum<9)CHECK(w.drop_rs_fold(result,e));else saved=result;
  }
  cursorless(w,saved);CHECK(w.retire_rs_part_bank(owner,e));verified(w,saved,identity,data);cursorless(w,saved);
  CHECK(trace.completed&&trace.children[1].lower_bound==(swapped?13u:14u));trace.reset();CHECK(!metadata.current());
  l::resident_rs_checkpoint_report r{};CHECK(w.rs_checkpoint(saved,checkpoint,{},r,e)&&r.completed&&r.checkpoint.verified&&w.drop_rs_fold(saved,e)&&!w.object_count());
 }CHECK(!memory.current()&&!metadata.current());
 {l::workspace w{memory,b::options(backend)};const auto point=b::load(w,"fresh",checkpoint);verified(w,point,identity,data);cursorless(w,point);error e{};CHECK(w.drop_rs_fold(point,e)&&!w.object_count());}
 CHECK(!memory.current()&&!unlink(checkpoint));
}
void nested(const char* a,const char* d){
 stage="nested rawalias parent/nonmembership and N6 childsplit13";memory_budget memory{64*f::mib};{
  l::workspace w{memory,b::options()};error e{};const auto carrier=b::load(w,"carrier",a),donor=b::load(w,"donor",d);const auto owner=bank(w,carrier,donor);const auto before=inspect(w,owner);
  const uint64_t ks[]{0,1,1},ranks[]{0,1,1},maxima[]{4,2,1};
  for(unsigned i=0;i<3;++i){l::rs_fold_handle result{};l::resident_rs_chart_fanout_report r{};const auto outcome=invoke(w,"owned",owner,3,6,ks[i],ranks[i],maxima[i],{},result,r,e);
   CHECK(outcome==(i==2?rs_scaffold_outcome::retained_incomplete:rs_scaffold_outcome::complete)&&r.published&&r.retained&&r.fanout.parent.completed&&r.fanout.global_upper_bound==13&&r.fanout.global_ua_score==1);
   if(i==0)CHECK(r.fanout.children==4&&r.fanout.children_completed==4&&r.fanout.split_lower_bound==12);
   else {CHECK(!r.fanout.parent.returned_prefix_witness&&r.fanout.children==2);if(i==1)CHECK(r.fanout.split_lower_bound_available&&r.fanout.split_lower_bound==13);else CHECK(!r.fanout.split_lower_bound_available);}
   accounting(r);verified(w,result,b::display(),b::observations());cursorless(w,result);CHECK(w.drop_rs_fold(result,e));b::bank_unchanged(before,inspect(w,owner));
  }
 }CHECK(!memory.current());
}
void guards(const char* a,const char* d){
 stage="typedrange/rank/namespace and boundedbudget guards leavebank/handleunchanged";memory_budget memory{64*f::mib};ogi::stop_source stop{};auto options=b::options();options.cancellation=stop.get_token();{
  l::workspace w{memory,options};error e{};const auto carrier=b::load(w,"carrier",a),donor=b::load(w,"donor",d);const auto owner=bank(w,carrier,donor);const auto before=inspect(w,owner);const auto count=w.object_count(),owned=w.owned_bytes(),reserved=w.reserved_bytes();
  const auto deny=[&](const char* name,uint64_t lo,uint64_t hi,uint64_t k,uint64_t rank,rs_context_limits limits={},rs_chart_fanout_trace* trace=nullptr){
   l::rs_fold_handle result{71,73,nullptr};const auto sentinel=result;l::resident_rs_chart_fanout_report r{};
   CHECK(invoke(w,name,owner,lo,hi,k,rank,2,limits,result,r,e,trace)==rs_scaffold_outcome::unavailable&&!r.published&&!r.fanout.witness_verified&&b::same(result,sentinel));
   CHECK(w.object_count()==count&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved);b::bank_unchanged(before,inspect(w,owner));};
  deny("zero",0,3,0,0);deny("backwards",4,3,0,0);deny("K",3,3,5,0);deny("rankzero",3,3,0,1);deny("ranklarge",3,3,1,2);
  deny("carrier",3,3,0,0);deny("bad-name",3,3,0,0);rs_context_limits limits{};limits.max_classes=1;deny("classes",3,3,0,0,limits);
  limits={};limits.work.max_work=0;deny("work",3,3,0,0,limits);memory_budget none{0};rs_chart_fanout_trace trace{none};deny("trace",3,3,0,0,{},&trace);trace.reset();CHECK(!none.current());
  CHECK(stop.request_stop());deny("cancelled",3,3,0,0);
 }CHECK(!memory.current());
}
void grammar(){
 stage="seven authoredcaptures carryallfivefullnumericexpressions withinheldquotas";memory_budget memory{16*f::mib};
 const char* invalid[]{"rs_chart_prefix_fanout(out,bank,3,3,0,0);","rs_chart_prefix_fanout(out,bank,3,3,0,0,2,2);","rs_chart_prefix_fanout(out,bank,3,3,0,0,1+);","rs_chart_prefix_fanout(8,bank,3,3,0,0,2);"};
 const char* valid[]{"const lo=1+2;const hi=lo+0;const k=2-2;const rank=k+0;rs_chart_prefix_fanout(out,bank,lo,hi,k,rank,1+1);","rs_chart_prefix_fanout(out,bank,3,3,0,0,0);","rs_chart_prefix_fanout(out,bank,0,3,0,0,2);"};
 constexpr unsigned workers[]{1,4};for(auto count:workers){for(const auto program:invalid){l::command_frontend front{memory};error e{};++grammar_runs;CHECK(front.begin(b::text(program),e)&&front.refine(count,e)==l::parse_status::invalid&&e.code==errc::malformed);}
  for(const auto program:valid){l::command_frontend front{memory};error e{};++grammar_runs;CHECK(front.begin(b::text(program),e)&&front.refine(count,e)==l::parse_status::ready);}}
 CHECK(!memory.current());
}
}
int main(){char dir[]="/tmp/ogi-fanout-original-XXXXXX";CHECK(mkdtemp(dir));char paths[3][256]{};for(unsigned i=0;i<3;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/%u.pb",dir,i)>0);
 b::write(paths[0],b::display(),b::observations());b::write(paths[1],b::display(15),b::observations());
 disjoint(paths[0],paths[1],paths[2],false,storage_backend::chain);disjoint(paths[0],paths[1],paths[2],true,storage_backend::cdra);nested(paths[0],paths[1]);guards(paths[0],paths[1]);grammar();
 CHECK(!unlink(paths[0])&&!unlink(paths[1])&&!rmdir(dir));CHECK(calls==22&&complete==6&&retained==5&&unavailable==11&&cursor_denials==9&&grammar_runs==14&&p::fresh_scores==15);
 printf("PASS resident fanout calls=%llu C=%llu R=%llu U=%llu cursorless=%llu grammar=%llu external_scores=%llu\n",(unsigned long long)calls,(unsigned long long)complete,
  (unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)cursor_denials,(unsigned long long)grammar_runs,(unsigned long long)p::fresh_scores);
}
