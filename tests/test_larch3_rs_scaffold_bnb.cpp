#include "rs_scaffold_bnb_fixture.hpp"
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace f=rs_scaffold_test;namespace b=rs_scaffold_bnb_test;namespace l=larch3;
uint64_t calls{},complete{},retained{},unavailable{};const char* stage="start";
[[noreturn]]void failed(const char* text,int line){fprintf(stderr,"resident BnB:%d %s stage=%s calls=%llu complete=%llu retained=%llu unavailable=%llu\n",line,text,stage,
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
l::rs_part_bank_stats inspect(l::workspace& w,l::rs_part_bank_handle bank){l::rs_part_bank_stats r{};error e{};CHECK(w.inspect_rs_part_bank(bank,r,e));return r;}
l::rs_part_bank_handle begin(l::workspace& w,l::rs_fold_handle carrier,l::rs_fold_handle donor){l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report r{};error e{};
 CHECK(w.begin_rs_part_bank("bank",carrier,f::selector(),{},l::rs_part_bank_mode::partitioned,bank,r,e)&&w.add_rs_part_bank(bank,donor,{},r,e)&&r.changed);return bank;}
rs_scaffold_outcome invoke(l::workspace& w,const char* name,l::rs_part_bank_handle bank,uint64_t minimum,uint64_t maximum,uint64_t extra,rs_context_limits limits,
 l::rs_fold_handle& out,l::resident_rs_scaffold_optimize_report& report,error& e,rs_scaffold_trace* trace=nullptr,bool legacy=false){
 ++calls;fprintf(stderr,"resident_bnb_attempt call=%llu\n",(unsigned long long)calls);
 const auto result=legacy?w.create_rs_scaffold_optimize(name,bank,minimum,maximum,extra,limits,out,report,e,trace):
 w.create_rs_scaffold_optimize(name,bank,minimum,maximum,extra,rs_scaffold_search_mode::prefix_bnb,limits,out,report,e,trace);
 if(result==rs_scaffold_outcome::complete)++complete;else if(result==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
 fprintf(stderr,"resident_bnb_prefix call=%llu mode=%u outcome=%u stop=%u work=%llu bounds=%llu leaves=%llu covered=%llu published=%u\n",
 (unsigned long long)calls,unsigned(report.optimization.mode),unsigned(result),unsigned(report.optimization.stop),(unsigned long long)report.work,
 (unsigned long long)report.optimization.bounds_completed,(unsigned long long)report.optimization.fixed_completed,(unsigned long long)report.optimization.prefix_pruned_derivations,unsigned(report.published));return result;
}
void verify(l::workspace& w,l::rs_fold_handle out,const b::model& truth){const auto& row=truth.domain.rows[truth.selected];error e{};const auto* view=w.rs_fold_view(out,e);CHECK(view);
 f::verified(*view,f::display(row.bits),f::observations(),row.total,row.weighted_ua);}
void cursorless(l::workspace& w,l::rs_fold_handle source){l::rs_fold_handle result{71,73,nullptr};const auto sentinel=result;l::resident_rs_sampled_search_report r{};error e{};
 CHECK(w.create_rs_sampled_search("unexpected_cursor",source,1,rs_context_limits{},result,r,e)==l::rs_sampled_search_outcome::unavailable&&e.code==errc::unsupported&&f::same(result,sentinel)&&!r.published&&!r.work);}
void persistence(const char* a,const char* c,const char* saved,storage_backend backend,bool swapped,uint64_t extra,bool coarse=false,bool control=false){
 stage="proper-prefix trace, immutable retained bank, owned retirement/checkpoint/fresh reload";
 const b::model truth{swapped,coarse,extra};memory_budget memory{64*f::mib},metadata{8*f::mib};{
  l::workspace w{memory,f::options(backend)};error e{};const auto carrier=f::load(w,"carrier",swapped?c:a),donor=f::load(w,"donor",swapped?a:c);const auto bank=begin(w,carrier,donor);const auto before=inspect(w,bank);
  CHECK(w.drop_rs_fold(carrier,e)&&w.drop_rs_fold(donor,e));rs_scaffold_trace trace{metadata};l::rs_fold_handle result{};l::resident_rs_scaffold_optimize_report report{};rs_context_limits limits{};limits.tile_classes=3;
  CHECK(invoke(w,"owned",bank,coarse?2:3,coarse?12:3,extra,limits,result,report,e,&trace)==(truth.completed?rs_scaffold_outcome::complete:rs_scaffold_outcome::retained_incomplete)&&report.published);
  const auto& r=report.optimization;CHECK(r.mode==rs_scaffold_search_mode::prefix_bnb&&r.prefix_requested&&r.profile_ready&&r.initial.lower_bound==12&&r.upper_bound==truth.upper&&
   r.bounds_completed==truth.bounds&&r.fixed_completed==truth.fixed&&r.visited_derivations==b::population(truth.visited)&&r.prefix_pruned_derivations==b::population(truth.covered)&&
   r.witness_attempts==truth.witnesses&&r.whole_score_attempts==truth.witnesses&&r.whole_scores_completed==truth.witnesses&&r.selected_derivation==truth.selected&&r.completed==truth.completed);
  CHECK(report.work==report.carve_work+report.control_work+report.kernel_work&&report.kernel_work==r.work&&r.work==r.initial.work+r.setup_work+r.control_work+r.fixed_work+r.witness_work+r.profile_work+r.bound_work);
  b::trace(trace,truth);verify(w,result,truth);f::bank_unchanged(before,inspect(w,bank));f::bank_unchanged(report.before,report.after);trace.reset();CHECK(!metadata.current());
  if(control){l::rs_fold_handle old{};l::resident_rs_scaffold_optimize_report legacy{};
   CHECK(invoke(w,"exhaustive",bank,3,3,1,limits,old,legacy,e,&trace,true)==rs_scaffold_outcome::complete&&legacy.optimization.mode==rs_scaffold_search_mode::exhaustive&&
    !legacy.optimization.prefix_requested&&!legacy.optimization.profile_work&&!legacy.optimization.bound_work&&!legacy.optimization.prefix_trace_rows&&legacy.optimization.fixed_completed==15&&trace.prefixes.empty());
   verify(w,old,truth);trace.reset();CHECK(w.drop_rs_fold(old,e));f::bank_unchanged(before,inspect(w,bank));}
  CHECK(w.retire_rs_part_bank(bank,e));verify(w,result,truth);cursorless(w,result);l::resident_rs_checkpoint_report checkpoint{};
  CHECK(w.rs_checkpoint(result,saved,{},checkpoint,e)&&checkpoint.completed&&checkpoint.checkpoint.verified&&w.drop_rs_fold(result,e)&&!w.object_count());
 }CHECK(!memory.current()&&!metadata.current());
 {l::workspace w{memory,f::options(backend)};const auto out=f::load(w,"fresh",saved);verify(w,out,truth);cursorless(w,out);error e{};CHECK(w.drop_rs_fold(out,e)&&!w.object_count());}
 CHECK(!memory.current()&&!unlink(saved));
}
void guards(const char* a,const char* c){
 stage="typed limits and malformed bands preserve namespace, handles and bank";
 memory_budget memory{64*f::mib};ogi::stop_source stop{};auto options=f::options();options.cancellation=stop.get_token();{
  l::workspace w{memory,options};error e{};const auto carrier=f::load(w,"carrier",a),donor=f::load(w,"donor",c);const auto bank=begin(w,carrier,donor);const auto before=inspect(w,bank);
  const auto count=w.object_count(),owned=w.owned_bytes(),reserved=w.reserved_bytes();
  const auto deny=[&](const char* name,uint64_t minimum,uint64_t maximum,rs_context_limits limits={},rs_scaffold_trace* trace=nullptr,l::rs_part_bank_handle selected={}){
   if(!selected.owner)selected=bank;l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_scaffold_optimize_report r{};
   CHECK(invoke(w,name,selected,minimum,maximum,0,limits,out,r,e,trace)==rs_scaffold_outcome::unavailable&&!r.published&&!r.optimization.witness_verified&&f::same(out,sentinel));
   f::bank_unchanged(before,inspect(w,bank));CHECK(w.object_count()==count&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved);};
  deny("zero",0,3);deny("backwards",4,3);deny("carrier",3,3);auto limits=rs_context_limits{};limits.max_classes=1;deny("classes",3,3,limits);
  limits={};limits.work.max_work=0;deny("work",3,3,limits);memory_budget empty{0};rs_scaffold_trace trace{empty};deny("trace",3,3,{},&trace);trace.reset();
  deny("unknown",3,3,{},nullptr,{bank.generation+1,bank.owner});CHECK(stop.request_stop());deny("cancel",3,3);
 }CHECK(!memory.current());
}
void grammar(){
 stage="authored BnB command full numeric expressions P1/P4; legacy syntax held";
 constexpr unsigned workers[]{1,4};memory_budget memory{16*f::mib};{
  for(const auto worker:workers){const char* invalid[]{"rs_scaffold_optimize_bnb(out,bank,3,3);","rs_scaffold_optimize_bnb(out,bank,3,3,0,1);","rs_scaffold_optimize_bnb(out,bank,1+,3,0);"};
   for(const auto* text:invalid){l::command_frontend front{memory};error e{};CHECK(front.begin(f::text(text),e)&&front.refine(worker,e)==l::parse_status::invalid&&e.code==errc::malformed);}
   const char* valid[]{"const n=1+2;const extra=1-1;rs_scaffold_optimize_bnb(out,bank,n,n,extra);","rs_scaffold_optimize_bnb(out,bank,0,3,0);","rs_scaffold_optimize_bnb(out,bank,4,3,0);","const n=3;rs_scaffold_optimize(out,bank,n,n,0);"};
   for(const auto* text:valid){l::command_frontend front{memory};error e{};CHECK(front.begin(f::text(text),e)&&front.refine(worker,e)==l::parse_status::ready);}
  }
 }CHECK(!memory.current());
}
}
int main(){char directory[]="/tmp/ogi-scaffold-bnb-XXXXXX";CHECK(mkdtemp(directory));char a[256]{},c[256]{},saved[256]{};
 CHECK(snprintf(a,sizeof a,"%s/carrier.pb",directory)>0&&snprintf(c,sizeof c,"%s/donor.pb",directory)>0&&snprintf(saved,sizeof saved,"%s/owned.pb",directory)>0);
 f::write(a,f::display(),f::observations());f::write(c,f::display(15,4,true),f::observations());
 persistence(a,c,saved,storage_backend::chain,true,1,false,true);persistence(a,c,saved,storage_backend::cdra,true,0);persistence(a,c,saved,storage_backend::chain,false,0);persistence(a,c,saved,storage_backend::chain,true,1,true);
 guards(a,c);grammar();CHECK(!unlink(a)&&!unlink(c)&&!rmdir(directory));
 printf("PASS: resident scaffold BnB actual_calls=%llu complete=%llu retained_incomplete=%llu unavailable=%llu; independent propertrace/coverage, held exhaustive, owned retirement/freshcheckpoint/cursorless, grammarP1/P4\n",
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);}
