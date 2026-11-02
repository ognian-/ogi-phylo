#include "rs_chart_prefix_fixture.hpp"
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace p=rs_chart_prefix_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;namespace l=larch3;
uint64_t calls{},complete{},retained{},unavailable{},cursor_denials{},grammar_runs{};const char* stage="start";
[[noreturn]]void fail(const char* text,int line){fprintf(stderr,"resident prefix:%d %s stage=%s calls=%llu C=%llu R=%llu U=%llu\n",line,text,stage,
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
l::rs_part_bank_stats inspect(l::workspace& w,l::rs_part_bank_handle h){error e{};l::rs_part_bank_stats s{};CHECK(w.inspect_rs_part_bank(h,s,e));return s;}
l::rs_part_bank_handle bank(l::workspace& w,l::rs_fold_handle c,l::rs_fold_handle d){error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_report r{};
 CHECK(w.begin_rs_part_bank("bank",c,b::selector(),{},l::rs_part_bank_mode::partitioned,h,r,e)&&r.published&&w.add_rs_part_bank(h,d,{},r,e)&&r.changed);return h;}
rs_scaffold_outcome invoke(l::workspace& w,const char* name,l::rs_part_bank_handle h,uint64_t lo,uint64_t hi,uint64_t k,uint64_t rank,rs_context_limits limits,
 l::rs_fold_handle& output,l::resident_rs_chart_prefix_report& r,error& e,rs_chart_prefix_trace* trace=nullptr){
 ++calls;const auto value=w.create_rs_chart_prefix_bounds(name,h,lo,hi,k,rank,limits,output,r,e,trace);
 if(value==rs_scaffold_outcome::complete)++complete;else if(value==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
 fprintf(stderr,"resident_chart_prefix_proof call=%llu outcome=%u K=%llu rank=%llu initial=%u bound=%u published=%u work=%llu\n",(unsigned long long)calls,unsigned(value),
  (unsigned long long)r.prefix_count,(unsigned long long)r.prefix_ordinal,unsigned(r.prefix.initial.bounds.completed),unsigned(r.prefix.prefix_lower_bound_available),unsigned(r.published),(unsigned long long)r.work);return value;
}
void verified(l::workspace& w,l::rs_fold_handle h,const f::tree& tree,const f::data& d){error e{};const auto* value=w.rs_fold_view(h,e);CHECK(value);p::verified(*value,tree,d);}
void cursorless(l::workspace& w,l::rs_fold_handle h){error e{};l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_sampled_search_report r{};++cursor_denials;
 CHECK(w.create_rs_sampled_search("unexpected",h,1,{},out,r,e)==l::rs_sampled_search_outcome::unavailable&&e.code==errc::unsupported&&b::same(out,sentinel)&&!r.published&&!r.work);}
void account(const l::resident_rs_chart_prefix_report& r){const auto& a=r.prefix;
 CHECK(r.work==r.control_work+r.kernel_work&&r.kernel_work==a.work&&a.work==a.initial.work+a.setup_work+a.prefix_work+a.control_work);
 CHECK(a.source_copy_bytes==a.initial.source_copy_bytes+a.extra_copy_bytes&&!a.initial.bounds.selected_verification.completed&&!a.initial.bounds.selected_work);}
void tiny(const char* a,const char* d,const char* checkpoint,bool swapped,storage_backend backend){
 stage="ranked global point across prefix scope, immutable bank, retirement and reload";const auto data=f::tiny_data();
 const auto shape=f::tiny(swapped,!swapped);const auto dmn=p::tiny(swapped);const auto global=f::oracle(shape,data);
 memory_budget memory{64*f::mib},metadata{8*f::mib};{
  l::workspace w{memory,b::options(backend)};error e{};const auto carrier=b::load(w,"carrier",swapped?d:a),donor=b::load(w,"donor",swapped?a:d);const auto owner=bank(w,carrier,donor);
  const auto before=inspect(w,owner);CHECK(w.drop_rs_fold(carrier,e)&&w.drop_rs_fold(donor,e));
  rs_chart_prefix_trace trace{metadata};l::rs_fold_handle saved{};
  const unsigned ks[]{0,1,2};const uint64_t ranks[]{0,1,2};const char* names[]{"zero","proper","owned"};
  for(unsigned i=0;i<3;++i){unsigned digits[6]{};p::decode(dmn,ks[i],ranks[i],digits);const auto expected=p::prefix(dmn,ks[i],digits,data);
   l::resident_rs_chart_prefix_report r{};l::rs_fold_handle output{};
   CHECK(invoke(w,names[i],owner,3,5,ks[i],ranks[i],{},output,r,e,&trace)==rs_scaffold_outcome::complete&&r.published&&r.retained&&r.status==rs_status::complete);
   account(r);const auto& x=r.prefix;CHECK(x.completed&&x.initial.bounds.completed&&x.witness_verified&&x.global_upper_bound==global.total&&x.global_ua_score==global.ua&&
    x.prefix_lower_bound_available&&x.prefix_lower_bound==expected.lower&&x.prefix_refuted==(expected.lower>=global.total)&&x.suffix_derivations==expected.completions&&
    x.returned_prefix_witness==(ranks[i]==0)&&x.initial.bounds.lower_bound==3&&x.initial.bounds.upper_bound==global.total&&x.initial.bounds.fixed_total==global.total);
   if(!ks[i])CHECK(x.reused_initial_bound&&!x.tiles&&!x.classes_completed&&!x.node_class_cells&&!x.prefix_work);
   else CHECK(!x.reused_initial_bound&&x.classes_completed==2&&trace.assigned.size()==ks[i]);
   CHECK(trace.completed&&trace.initial.completed&&x.trace_copy_bytes==trace.copy_bytes&&trace.copy_bytes==trace.initial.copy_bytes+trace.assigned_copy_bytes&&trace.charge_bytes==metadata.current());
   verified(w,output,shape,data);b::bank_unchanged(before,inspect(w,owner));b::bank_unchanged(r.before,r.after);
   if(i<2)CHECK(w.drop_rs_fold(output,e));else saved=output;
  }
  cursorless(w,saved);CHECK(w.retire_rs_part_bank(owner,e));verified(w,saved,shape,data);cursorless(w,saved);
  CHECK(trace.assigned.size()==2&&trace.assigned[0].partition==1);trace.reset();CHECK(!metadata.current());
  l::resident_rs_checkpoint_report r{};CHECK(w.rs_checkpoint(saved,checkpoint,{},r,e)&&r.completed&&r.checkpoint.verified&&w.drop_rs_fold(saved,e)&&!w.object_count());
 }CHECK(!memory.current()&&!metadata.current());
 {l::workspace w{memory,b::options(backend)};const auto fresh=b::load(w,"fresh",checkpoint);verified(w,fresh,shape,data);cursorless(w,fresh);error e{};CHECK(w.drop_rs_fold(fresh,e)&&!w.object_count());}
 CHECK(!memory.current()&&!unlink(checkpoint));
}
void six(const char* a,const char* d){
 stage="proper refutation LB14>global13 and rawalias membership conservatism";memory_budget memory{64*f::mib};{
  l::workspace w{memory,b::options()};error e{};const auto carrier=b::load(w,"carrier",a),donor=b::load(w,"donor",d);const auto owner=bank(w,carrier,donor);const auto before=inspect(w,owner);
  for(unsigned k=1;k<=2;++k){l::rs_fold_handle result{};l::resident_rs_chart_prefix_report r{};
   CHECK(invoke(w,"owned",owner,3,6,k,1,{},result,r,e)==rs_scaffold_outcome::complete&&r.published&&r.retained&&r.prefix.global_upper_bound==13&&r.prefix.global_ua_score==1&&
    r.prefix.prefix_lower_bound==(k==1?12u:14u)&&r.prefix.prefix_refuted==(k==2)&&!r.prefix.returned_prefix_witness&&r.prefix.suffix_derivations==(k==1?64u:32u));
   account(r);verified(w,result,b::display(),b::observations());cursorless(w,result);CHECK(w.drop_rs_fold(result,e));b::bank_unchanged(before,inspect(w,owner));
  }
 }CHECK(!memory.current());
}
void guards(const char* a,const char* d){
 stage="typed K/rank/band guards and resource admission preserve bank/output namespace";memory_budget memory{64*f::mib};ogi::stop_source stop{};auto options=b::options();options.cancellation=stop.get_token();{
  l::workspace w{memory,options};error e{};const auto carrier=b::load(w,"carrier",a),donor=b::load(w,"donor",d);const auto owner=bank(w,carrier,donor);const auto before=inspect(w,owner);
  const auto count=w.object_count(),owned=w.owned_bytes(),reserved=w.reserved_bytes();
  const auto deny=[&](const char* name,uint64_t lo,uint64_t hi,uint64_t k,uint64_t rank,rs_context_limits limits={},rs_chart_prefix_trace* trace=nullptr){
   l::rs_fold_handle result{71,73,nullptr};const auto sentinel=result;l::resident_rs_chart_prefix_report r{};
   CHECK(invoke(w,name,owner,lo,hi,k,rank,limits,result,r,e,trace)==rs_scaffold_outcome::unavailable&&!r.published&&!r.prefix.witness_verified&&b::same(result,sentinel));
   CHECK(w.object_count()==count&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved);b::bank_unchanged(before,inspect(w,owner));};
  deny("zero",0,5,1,0);deny("backwards",5,3,1,0);deny("K",3,5,3,0);deny("rankzero",3,5,0,1);deny("ranklarge",3,5,1,2);
  deny("carrier",3,5,1,0);deny("bad-name",3,5,1,0);rs_context_limits limits{};limits.max_classes=1;deny("classes",3,5,1,0,limits);
  limits={};limits.work.max_work=0;deny("work",3,5,1,0,limits);memory_budget none{0};rs_chart_prefix_trace trace{none};deny("trace",3,5,1,0,{},&trace);trace.reset();CHECK(!none.current());
  CHECK(stop.request_stop());deny("cancelled",3,5,1,0);
 }CHECK(!memory.current());
}
void grammar(){
 stage="six authored captures/four full numeric expressions; supported workers1/4";memory_budget memory{16*f::mib};
 const char* invalid[]{"rs_chart_prefix_bounds(out,bank,3,5,1);","rs_chart_prefix_bounds(out,bank,3,5,1,0,0);","rs_chart_prefix_bounds(out,bank,3,5,1+,0);","rs_chart_prefix_bounds(7,bank,3,5,1,0);"};
 const char* valid[]{"const lo=1+2;const hi=lo+2;const k=3-2;rs_chart_prefix_bounds(out,bank,lo,hi,k,k-1);","rs_chart_prefix_bounds(out,bank,0,5,1,0);","rs_chart_prefix_bounds(out,bank,3,5,0,1);"};
 constexpr unsigned workers[]{1,4};for(auto n:workers){for(const auto program:invalid){l::command_frontend f{memory};error e{};++grammar_runs;CHECK(f.begin(b::text(program),e)&&f.refine(n,e)==l::parse_status::invalid&&e.code==errc::malformed);}
  for(const auto program:valid){l::command_frontend f{memory};error e{};++grammar_runs;CHECK(f.begin(b::text(program),e)&&f.refine(n,e)==l::parse_status::ready);}}
 CHECK(!memory.current());
}
}
int main(){char dir[]="/tmp/ogi-prefix-original-XXXXXX";CHECK(mkdtemp(dir));char paths[5][256]{};for(unsigned i=0;i<5;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/%u.pb",dir,i)>0);
 b::write(paths[0],f::tiny(),f::tiny_data());b::write(paths[1],f::tiny(true,false),f::tiny_data());b::write(paths[2],b::display(),b::observations());b::write(paths[3],b::display(15),b::observations());
 tiny(paths[0],paths[1],paths[4],false,storage_backend::chain);tiny(paths[0],paths[1],paths[4],true,storage_backend::cdra);six(paths[2],paths[3]);guards(paths[0],paths[1]);grammar();
 for(unsigned i=0;i<4;++i)CHECK(!unlink(paths[i]));CHECK(!rmdir(dir));CHECK(calls==19&&complete==8&&!retained&&unavailable==11&&cursor_denials==8&&grammar_runs==14&&p::fresh_scores==12);
 printf("PASS resident prefix actual_calls=%llu C=%llu R=%llu U=%llu cursorless=%llu grammar=%llu external_scores=%llu\n",(unsigned long long)calls,(unsigned long long)complete,
  (unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)cursor_denials,(unsigned long long)grammar_runs,(unsigned long long)p::fresh_scores);
}
