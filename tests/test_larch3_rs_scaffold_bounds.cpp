#include "rs_scaffold_fixture.hpp"
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace f=rs_scaffold_test;namespace l=larch3;
uint64_t calls{},completed{},unavailable{};const char* stage="start";
[[noreturn]]void failed(const char* text,int line){fprintf(stderr,"resident scaffold:%d %s stage=%s calls=%llu completed=%llu unavailable=%llu\n",line,text,stage,
  (unsigned long long)calls,(unsigned long long)completed,(unsigned long long)unavailable);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
l::rs_part_bank_stats inspect(l::workspace& w,l::rs_part_bank_handle bank){error e{};l::rs_part_bank_stats out{};CHECK(w.inspect_rs_part_bank(bank,out,e));return out;}
l::rs_part_bank_handle bank(l::workspace& w,l::rs_fold_handle carrier,l::rs_fold_handle donor){
  error e{};l::rs_part_bank_handle out{};l::resident_rs_part_bank_report report{};
  CHECK(w.begin_rs_part_bank("bank",carrier,f::selector(),{},l::rs_part_bank_mode::partitioned,out,report,e)&&
    report.completed&&report.published&&w.add_rs_part_bank(out,donor,{},report,e)&&report.changed&&report.after.donor_count==1);return out;
}
rs_scaffold_outcome invoke(l::workspace& w,const char* name,l::rs_part_bank_handle bank,uint64_t minimum,uint64_t maximum,
    rs_context_limits limits,l::rs_fold_handle& result,l::resident_rs_scaffold_report& report,error& e,rs_scaffold_trace* trace=nullptr){
  ++calls;const auto value=w.create_rs_scaffold_bounds(name,bank,minimum,maximum,limits,result,report,e,trace);
  if(value==rs_scaffold_outcome::complete)++completed;else if(value==rs_scaffold_outcome::unavailable)++unavailable;
  fprintf(stderr,"resident_scaffold_prefix call=%llu outcome=%u carve=%u parts=%llu published=%u work=%llu seed=%u lb=%u\n",
    (unsigned long long)calls,unsigned(value),unsigned(report.carve_completed),(unsigned long long)report.parts,unsigned(report.published),
    (unsigned long long)report.work,unsigned(report.bounds.seed_verification.completed),unsigned(report.bounds.lower_bound_available));return value;
}
void verify(l::workspace& w,l::rs_fold_handle result,const f::data& d,unsigned mask){
  error e{};const auto* fold=w.rs_fold_view(result,e);CHECK(fold);f::verified(*fold,f::display(mask),d,mask==0?13:mask==15?14:15,mask==0?1:mask==15?2:3);
}
void cursorless(l::workspace& w,l::rs_fold_handle source){
  error e{};l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_sampled_search_report report{};
  CHECK(w.create_rs_sampled_search("unexpected_cursor",source,1,rs_context_limits{},out,report,e)==l::rs_sampled_search_outcome::unavailable&&
    e.code==errc::unsupported&&f::same(out,sentinel)&&!report.published&&!report.work&&!report.seed_verification.completed);
}
void query_and_retire(const char* carrier_path,const char* donor_path,const char* saved,storage_backend backend,bool swapped){
  stage="frontend identity U, complete donor list, deterministic maximal carve, immutable bank, owned checkpoint";
  memory_budget memory{64*f::mib},metadata{8*f::mib};const auto data=f::observations();
  {l::workspace w{memory,f::options(backend)};error e{};const auto carrier=f::load(w,"carrier",swapped?donor_path:carrier_path);
    const auto donor=f::load(w,"donor",swapped?carrier_path:donor_path);const auto b=bank(w,carrier,donor);const auto before=inspect(w,b);
    const auto* carrier_view=w.rs_fold_view(carrier,e);CHECK(carrier_view);uint64_t expected_cut[4]{};
    for(unsigned p=0;p<4;++p)expected_cut[p]=f::cut(*carrier_view,3*p);
    // The bank retains complete sources while their original names retire.
    CHECK(w.drop_rs_fold(carrier,e)&&w.drop_rs_fold(donor,e));
    rs_scaffold_trace trace{metadata};l::rs_fold_handle result{};l::resident_rs_scaffold_report report{};rs_context_limits limits{};limits.tile_classes=3;
    CHECK(invoke(w,"owned",b,3,3,limits,result,report,e,&trace)==rs_scaffold_outcome::complete&&report.published&&report.carve_completed&&
      report.parts==4&&!report.no_ports&&report.bounds.lower_bound==12&&report.bounds.upper_bound==(swapped?14u:13u)&&
      report.bounds.verification.ua_score==(swapped?2u:1u)&&report.bounds.requested_identity&&report.bounds.returned_identity&&
      report.bounds.requested_complete&&!report.bounds.selected_verification.completed&&report.bounds.seed_verification.completed);
    CHECK(report.work==report.carve_work+report.kernel_work+report.control_work&&report.kernel_work==report.bounds.work);
    CHECK(trace.parts.size()==4&&trace.partitions.size()==8&&trace.completed);
    for(unsigned p=0;p<4;++p)CHECK(trace.parts[p].ordinal==p&&trace.parts[p].requested.cut==expected_cut[p]&&
      !trace.parts[p].requested.partition&&!trace.parts[p].requested.left&&!trace.parts[p].requested.right);
    f::bank_unchanged(before,inspect(w,b));f::bank_unchanged(report.before,report.after);verify(w,result,data,swapped?15:0);trace.reset();CHECK(!metadata.current());
    cursorless(w,result);
    l::rs_fold_handle coarse{};l::resident_rs_scaffold_report maximal{};
    CHECK(invoke(w,"coarse",b,2,12,{},coarse,maximal,e,&trace)==rs_scaffold_outcome::complete&&maximal.parts==2&&
      trace.parts.size()==2&&trace.parts[0].part_leaves==6&&trace.parts[1].part_leaves==6&&maximal.bounds.lower_bound==12);
    trace.reset();CHECK(w.drop_rs_fold(coarse,e));f::bank_unchanged(before,inspect(w,b));
    l::rs_fold_handle empty{};l::resident_rs_scaffold_report zero{};
    CHECK(invoke(w,"empty",b,100,100,{},empty,zero,e,&trace)==rs_scaffold_outcome::complete&&zero.no_ports&&!zero.parts&&
      zero.bounds.equal_bounds&&zero.bounds.lower_bound==zero.bounds.upper_bound&&zero.bounds.upper_bound==(swapped?14u:13u));
    CHECK(trace.parts.empty()&&trace.partitions.empty());trace.reset();CHECK(w.drop_rs_fold(empty,e));f::bank_unchanged(before,inspect(w,b));
    CHECK(w.retire_rs_part_bank(b,e));verify(w,result,data,swapped?15:0);cursorless(w,result);
    l::resident_rs_checkpoint_report checkpoint{};CHECK(w.rs_checkpoint(result,saved,{},checkpoint,e)&&checkpoint.completed&&checkpoint.checkpoint.verified);
    CHECK(w.drop_rs_fold(result,e)&&!w.object_count());w.clear();
  }CHECK(!memory.current()&&!metadata.current());
  {l::workspace w{memory,f::options(backend)};const auto fresh=f::load(w,"fresh",saved);verify(w,fresh,data,swapped?15:0);cursorless(w,fresh);
    error e{};CHECK(w.drop_rs_fold(fresh,e)&&!w.object_count());}
  CHECK(!memory.current()&&!unlink(saved));
}
void guards(const char* a,const char* b){
  stage="namespace/bands/missing complete donor clades/class/trace/work/cancel leave bank and handle unchanged";
  memory_budget memory{64*f::mib};ogi::stop_source stop{};auto options=f::options();options.cancellation=stop.get_token();
  {l::workspace w{memory,options};error e{};const auto source=f::load(w,"carrier",a),donor=f::load(w,"donor",b);const auto owner=bank(w,source,donor);const auto before=inspect(w,owner);
    const auto count=w.object_count(),owned=w.owned_bytes(),reserved=w.reserved_bytes();
    const auto deny=[&](const char* name,uint64_t minimum,uint64_t maximum,rs_context_limits limits={},rs_scaffold_trace* trace=nullptr){
      l::rs_fold_handle result{71,73,nullptr};const auto sentinel=result;l::resident_rs_scaffold_report report{};
      CHECK(invoke(w,name,owner,minimum,maximum,limits,result,report,e,trace)==rs_scaffold_outcome::unavailable&&!report.published&&
        !report.bounds.witness_verified&&!report.bounds.lower_bound_available&&f::same(result,sentinel));
      f::bank_unchanged(before,inspect(w,owner));CHECK(w.object_count()==count&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved);
    };
    deny("zero",0,3);deny("backwards",4,3);deny("carrier",3,3);deny("bad-name",3,3);
    // AB is a proper current carrier clade, but does not exist in the whole
    // donor. The contributor may not be silently omitted for these ports.
    deny("missing",2,2);auto limited=rs_context_limits{};limited.max_classes=1;deny("class_cap",3,3,limited);
    limited={};limited.work.max_work=0;deny("work_cap",3,3,limited);
    memory_budget no_metadata{0};rs_scaffold_trace trace{no_metadata};deny("trace_cap",3,3,{},&trace);trace.reset();CHECK(!no_metadata.current());
    CHECK(stop.request_stop());deny("cancelled",3,3);
  }CHECK(!memory.current());
}
void grammar(){
  stage="authored grammar arity and evaluated expressions; typed range validation follows refinement";
  memory_budget memory{16*f::mib};{
    const char* invalid[]{"rs_scaffold_bounds(out,bank,3);","rs_scaffold_bounds(out,bank,3,3,3);","rs_scaffold_bounds(out,bank,1+,3);"};
    for(const char* input:invalid){l::command_frontend frontend{memory};error e{};
      CHECK(frontend.begin(f::text(input),e)&&frontend.refine(4,e)==l::parse_status::invalid&&e.code==errc::malformed);}
    l::command_frontend frontend{memory};error e{};
    CHECK(frontend.begin(f::text("const n=1+2;rs_scaffold_bounds(out,bank,n,n);"),e)&&frontend.refine(4,e)==l::parse_status::ready);
    const char* typed_denials[]{"rs_scaffold_bounds(out,bank,0,3);","rs_scaffold_bounds(out,bank,4,3);"};
    for(const char* input:typed_denials){l::command_frontend range{memory};error err{};
      CHECK(range.begin(f::text(input),err)&&range.refine(4,err)==l::parse_status::ready);}
  }CHECK(!memory.current());
}
}
int main(){
  char directory[]="/tmp/ogi-scaffold-native-XXXXXX";CHECK(mkdtemp(directory));char a[256]{},b[256]{},saved[256]{};
  CHECK(snprintf(a,sizeof a,"%s/carrier.pb",directory)>0&&snprintf(b,sizeof b,"%s/donor.pb",directory)>0&&snprintf(saved,sizeof saved,"%s/owned.pb",directory)>0);
  const auto data=f::observations();f::write(a,f::display(),data);f::write(b,f::display(15,4,true),data);
  query_and_retire(a,b,saved,storage_backend::chain,false);query_and_retire(a,b,saved,storage_backend::cdra,true);
  guards(a,b);grammar();CHECK(!unlink(a)&&!unlink(b)&&!rmdir(directory));
  printf("PASS: resident scaffold actual_calls=%llu complete=%llu unavailable=%llu; identity-not-optimizer, maximal carve/zeroports, immutable bank, owned fresh checkpoint and cursorless retirement\n",
    (unsigned long long)calls,(unsigned long long)completed,(unsigned long long)unavailable);
}
