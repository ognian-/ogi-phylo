#include "rs_scaffold_fixture.hpp"
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace f=rs_scaffold_test;namespace l=larch3;
uint64_t calls{},complete{},retained{},unavailable{};const char* stage="start";
[[noreturn]]void failed(const char* text,int line){fprintf(stderr,"resident optimize original:%d %s stage=%s calls=%llu complete=%llu retained=%llu unavailable=%llu\n",line,text,stage,
  (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
l::rs_part_bank_stats inspect(l::workspace& w,l::rs_part_bank_handle owner){error e{};l::rs_part_bank_stats r{};CHECK(w.inspect_rs_part_bank(owner,r,e));return r;}
l::rs_part_bank_handle begin(l::workspace& w,l::rs_fold_handle carrier,l::rs_fold_handle donor){
  l::rs_part_bank_handle owner{};l::resident_rs_part_bank_report r{};error e{};
  CHECK(w.begin_rs_part_bank("bank",carrier,f::selector(),{},l::rs_part_bank_mode::partitioned,owner,r,e)&&
    w.add_rs_part_bank(owner,donor,{},r,e)&&r.changed&&r.after.donor_count==1);return owner;
}
rs_scaffold_outcome invoke(l::workspace& w,const char* name,l::rs_part_bank_handle owner,uint64_t minimum,uint64_t maximum,uint64_t extra,rs_context_limits limits,
    l::rs_fold_handle& result,l::resident_rs_scaffold_optimize_report& r,error& e,rs_scaffold_trace* trace=nullptr){
  ++calls;fprintf(stderr,"resident_optimize_attempt call=%llu\n",(unsigned long long)calls);
  const auto status=w.create_rs_scaffold_optimize(name,owner,minimum,maximum,extra,limits,result,r,e,trace);
  if(status==rs_scaffold_outcome::complete)++complete;else if(status==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
  fprintf(stderr,"resident_optimize_prefix call=%llu outcome=%u stop=%u work=%llu parts=%llu published=%u fixed=%llu transactions=%llu scores=%llu\n",
    (unsigned long long)calls,unsigned(status),unsigned(r.optimization.stop),(unsigned long long)r.work,(unsigned long long)r.parts,unsigned(r.published),
    (unsigned long long)r.optimization.fixed_completed,(unsigned long long)r.optimization.witness_attempts,(unsigned long long)r.optimization.whole_score_attempts);return status;
}
void verify(l::workspace& w,l::rs_fold_handle result,unsigned bits){error e{};const auto* view=w.rs_fold_view(result,e);CHECK(view);
  f::verified(*view,f::display(bits),f::observations(),bits?14:13,bits?2:1);}
void cursorless(l::workspace& w,l::rs_fold_handle source){
  l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_sampled_search_report r{};error e{};
  CHECK(w.create_rs_sampled_search("unexpected_cursor",source,1,rs_context_limits{},out,r,e)==l::rs_sampled_search_outcome::unavailable&&
    e.code==errc::unsupported&&f::same(out,sentinel)&&!r.published&&!r.work&&!r.seed_verification.completed);
}
void persistence(const char* a,const char* b,const char* saved,storage_backend backend,bool swapped,uint64_t extra,bool reductions){
  stage="immutable bank, last-tuple owned gain or honest zero-budget witness, checkpoint and fresh reload";
  const auto bits=swapped&&!extra?15u:0u;memory_budget memory{64*f::mib},metadata{8*f::mib};
  {l::workspace w{memory,f::options(backend)};error e{};const auto carrier=f::load(w,"carrier",swapped?b:a),donor=f::load(w,"donor",swapped?a:b);
    const auto bank=begin(w,carrier,donor);const auto before=inspect(w,bank);CHECK(w.drop_rs_fold(carrier,e)&&w.drop_rs_fold(donor,e));
    rs_scaffold_trace trace{metadata};l::rs_fold_handle result{};l::resident_rs_scaffold_optimize_report report{};rs_context_limits limits{};limits.tile_classes=3;
    CHECK(invoke(w,"owned",bank,3,3,extra,limits,result,report,e,&trace)==(swapped&&!extra?rs_scaffold_outcome::retained_incomplete:rs_scaffold_outcome::complete)&&report.published&&report.parts==4);
    const auto& r=report.optimization;CHECK(r.initial.lower_bound==12&&r.lower_bound==(bits?12u:13u)&&r.upper_bound==(bits?14u:13u)&&
      r.verification.ua_score==(bits?2u:1u)&&r.fixed_completed==15&&r.visited_derivations==16&&r.whole_score_attempts==uint64_t(swapped&&extra)&&
      r.whole_scores_completed==r.whole_score_attempts&&r.witness_attempts==r.whole_score_attempts&&r.returned_identity==!bool(swapped&&extra));
    CHECK(report.work==report.carve_work+report.kernel_work+report.control_work&&report.kernel_work==r.work);
    CHECK(trace.parts.size()==4&&trace.partitions.size()==8);for(const auto& p:trace.parts)CHECK(!p.requested.partition&&!p.requested.left&&!p.requested.right&&p.returned_partition==uint64_t(swapped&&extra));
    f::bank_unchanged(before,inspect(w,bank));f::bank_unchanged(report.before,report.after);verify(w,result,bits);trace.reset();cursorless(w,result);
    if(reductions){l::rs_fold_handle coarse{},empty{};l::resident_rs_scaffold_optimize_report c{},z{};
      CHECK(invoke(w,"coarse",bank,2,12,1,{},coarse,c,e,&trace)==rs_scaffold_outcome::complete&&c.parts==2&&c.optimization.upper_bound==13);
      CHECK(trace.parts.size()==2);for(const auto& p:trace.parts)CHECK(!p.returned_partition&&p.returned_left==1&&p.returned_right==1);
      trace.reset();verify(w,coarse,0);CHECK(w.drop_rs_fold(coarse,e));
      CHECK(invoke(w,"empty",bank,100,100,0,{},empty,z,e,&trace)==rs_scaffold_outcome::complete&&z.no_ports&&!z.parts&&z.optimization.stop==rs_scaffold_optimize_stop::root_bound&&
        z.optimization.upper_bound==14&&!z.optimization.fixed_attempts&&!z.optimization.whole_score_attempts);
      trace.reset();verify(w,empty,15);CHECK(w.drop_rs_fold(empty,e));f::bank_unchanged(before,inspect(w,bank));}
    CHECK(w.retire_rs_part_bank(bank,e));verify(w,result,bits);cursorless(w,result);l::resident_rs_checkpoint_report checkpoint{};
    CHECK(w.rs_checkpoint(result,saved,{},checkpoint,e)&&checkpoint.completed&&checkpoint.checkpoint.verified&&w.drop_rs_fold(result,e)&&!w.object_count());
  }CHECK(!memory.current()&&!metadata.current());
  {l::workspace w{memory,f::options(backend)};const auto fresh=f::load(w,"fresh",saved);verify(w,fresh,bits);cursorless(w,fresh);error e{};CHECK(w.drop_rs_fold(fresh,e)&&!w.object_count());}
  CHECK(!memory.current()&&!unlink(saved));
}
void guards(const char* a,const char* b){
  stage="typed bands/namespace/limits/trace/cancel before publication keep handles and bank unchanged";
  memory_budget memory{64*f::mib};ogi::stop_source stop{};auto options=f::options();options.cancellation=stop.get_token();
  {l::workspace w{memory,options};error e{};const auto carrier=f::load(w,"carrier",a),donor=f::load(w,"donor",b);const auto bank=begin(w,carrier,donor);
    const auto before=inspect(w,bank);const auto count=w.object_count(),owned=w.owned_bytes(),reserved=w.reserved_bytes();
    const auto deny=[&](const char* name,uint64_t minimum,uint64_t maximum,rs_context_limits limits={},rs_scaffold_trace* trace=nullptr,l::rs_part_bank_handle owner={}){
      if(!owner.owner)owner=bank;l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_scaffold_optimize_report r{};
      CHECK(invoke(w,name,owner,minimum,maximum,0,limits,out,r,e,trace)==rs_scaffold_outcome::unavailable&&!r.published&&!r.optimization.witness_verified&&f::same(out,sentinel));
      f::bank_unchanged(before,inspect(w,bank));CHECK(w.object_count()==count&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved);
    };
    deny("zero",0,3);deny("backwards",4,3);deny("carrier",3,3);auto limits=rs_context_limits{};limits.max_classes=1;deny("classes",3,3,limits);
    limits={};limits.work.max_work=0;deny("work",3,3,limits);memory_budget no_metadata{0};rs_scaffold_trace trace{no_metadata};deny("trace",3,3,{},&trace);trace.reset();
    const l::rs_part_bank_handle unknown{bank.generation+1,bank.owner};deny("unknown",3,3,{},nullptr,unknown);
    CHECK(stop.request_stop());deny("cancelled",3,3);
  }CHECK(!memory.current());
}
void grammar(){
  stage="authored full expressions and typed zero-extra policy at supported P1/P4 refinement";
  constexpr unsigned workers[]{1,4};memory_budget memory{16*f::mib};{
    for(const auto parallelism:workers){const char* invalid[]{"rs_scaffold_optimize(out,bank,3,3);","rs_scaffold_optimize(out,bank,3,3,0,1);","rs_scaffold_optimize(out,bank,1+,3,0);"};
      for(const auto* source:invalid){l::command_frontend frontend{memory};error e{};CHECK(frontend.begin(f::text(source),e)&&frontend.refine(parallelism,e)==l::parse_status::invalid&&e.code==errc::malformed);}
      const char* valid[]{"const n=1+2;const extra=1-1;rs_scaffold_optimize(out,bank,n,n,extra);","rs_scaffold_optimize(out,bank,0,3,0);","rs_scaffold_optimize(out,bank,4,3,0);"};
      for(const auto* source:valid){l::command_frontend frontend{memory};error e{};CHECK(frontend.begin(f::text(source),e)&&frontend.refine(parallelism,e)==l::parse_status::ready);}
    }
  }CHECK(!memory.current());
}
}
int main(){
  char directory[]="/tmp/ogi-scaffold-optimize-XXXXXX";CHECK(mkdtemp(directory));char a[256]{},b[256]{},saved[256]{};
  CHECK(snprintf(a,sizeof a,"%s/carrier.pb",directory)>0&&snprintf(b,sizeof b,"%s/donor.pb",directory)>0&&snprintf(saved,sizeof saved,"%s/owned.pb",directory)>0);
  f::write(a,f::display(),f::observations());f::write(b,f::display(15,4,true),f::observations());
  persistence(a,b,saved,storage_backend::chain,true,1,true);persistence(a,b,saved,storage_backend::cdra,true,0,false);persistence(a,b,saved,storage_backend::chain,false,0,false);
  guards(a,b);grammar();CHECK(!unlink(a)&&!unlink(b)&&!rmdir(directory));
  printf("PASS: resident scaffold optimizer actual_calls=%llu complete=%llu retained_incomplete=%llu unavailable=%llu; immutable bank, certified13 vs initial12, budget0retained14, coarse slot reset, cursorless owned checkpoint/fresh reload, grammarP1/P4\n",
    (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);
}
