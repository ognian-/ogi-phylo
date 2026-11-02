#include "rs_chart_fixture.hpp"
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace f=rs_chart_test;namespace b=rs_scaffold_test;namespace l=larch3;
uint64_t calls{},completed{},retained{},unavailable{},cursor_denials{},grammar_runs{};const char* stage="start";
[[noreturn]]void fail(const char* text,int line){
  fprintf(stderr,"resident chart:%d %s stage=%s calls=%llu complete=%llu retained=%llu unavailable=%llu\n",line,text,stage,
    (unsigned long long)calls,(unsigned long long)completed,(unsigned long long)retained,(unsigned long long)unavailable);abort();
}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
l::rs_part_bank_stats inspect(l::workspace& w,l::rs_part_bank_handle bank){error e{};l::rs_part_bank_stats out{};CHECK(w.inspect_rs_part_bank(bank,out,e));return out;}
l::rs_part_bank_handle bank(l::workspace& w,l::rs_fold_handle carrier,l::rs_fold_handle donor){
  error e{};l::rs_part_bank_handle out{};l::resident_rs_part_bank_report r{};
  CHECK(w.begin_rs_part_bank("bank",carrier,b::selector(),{},l::rs_part_bank_mode::partitioned,out,r,e)&&r.completed&&r.published&&
    w.add_rs_part_bank(out,donor,{},r,e)&&r.changed&&r.after.donor_count==1);return out;
}
rs_scaffold_outcome invoke(l::workspace& w,const char* name,l::rs_part_bank_handle bank,uint64_t lo,uint64_t hi,rs_context_limits limits,
    l::rs_fold_handle& result,l::resident_rs_chart_report& report,error& e,rs_chart_trace* trace=nullptr){
  ++calls;const auto status=w.create_rs_chart_bounds(name,bank,lo,hi,limits,result,report,e,trace);
  if(status==rs_scaffold_outcome::complete)++completed;else if(status==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
  fprintf(stderr,"resident_chart_prefix call=%llu outcome=%u selection=%u parts=%llu published=%u seed=%u lb=%u work=%llu\n",
    (unsigned long long)calls,unsigned(status),unsigned(report.chart.selection_completed),(unsigned long long)report.chart.bounds.part_count,unsigned(report.published),
    unsigned(report.chart.bounds.seed_verification.completed),unsigned(report.chart.bounds.lower_bound_available),(unsigned long long)report.work);return status;
}
void verify(l::workspace& w,l::rs_fold_handle handle,const f::tree& want,const f::data& d){error e{};const auto* fold=w.rs_fold_view(handle,e);CHECK(fold);f::verified(*fold,want,d);}
void cursorless(l::workspace& w,l::rs_fold_handle source){
  error e{};l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_sampled_search_report r{};++cursor_denials;
  CHECK(w.create_rs_sampled_search("unexpected_cursor",source,1,rs_context_limits{},out,r,e)==l::rs_sampled_search_outcome::unavailable&&
    e.code==errc::unsupported&&b::same(out,sentinel)&&!r.published&&!r.work&&!r.seed_verification.completed);
}
void account(const l::resident_rs_chart_report& r){
  CHECK(r.work==r.control_work+r.kernel_work&&r.kernel_work==r.chart.work&&r.chart.work==r.chart.selection_work+r.chart.bounds.work);
  CHECK(r.chart.selection_compatibility_work<=r.chart.selection_work&&r.chart.hierarchy_work<=r.chart.bounds.compile_work&&r.chart.source_map_work<=r.chart.bounds.compile_work);
  CHECK(r.chart.source_copy_bytes==r.chart.selection_copy_bytes+r.chart.bounds.source_copy_bytes&&!r.chart.unique_whole_count_available&&!r.chart.unique_whole_count);
}
void tiny_and_retire(const char* a,const char* d,const char* checkpoint,storage_backend backend,bool swapped){
  stage="nested identity frontend, all-common carve, owned source retirement and fresh checkpoint reload";
  const auto data=f::tiny_data();const auto want=f::tiny(swapped,!swapped);const auto expected=f::oracle(want,data);
  memory_budget memory{64*f::mib},metadata{8*f::mib};{
    l::workspace w{memory,b::options(backend)};error e{};const auto carrier=b::load(w,"carrier",swapped?d:a),donor=b::load(w,"donor",swapped?a:d);
    const auto owner=bank(w,carrier,donor);const auto before=inspect(w,owner);CHECK(w.drop_rs_fold(carrier,e)&&w.drop_rs_fold(donor,e));
    rs_chart_trace trace{metadata};l::resident_rs_chart_report report{};l::rs_fold_handle result{};rs_context_limits limits{};limits.tile_classes=3;
    CHECK(invoke(w,"owned",owner,3,5,limits,result,report,e,&trace)==rs_scaffold_outcome::complete&&report.published&&report.retained&&report.status==rs_status::complete);
    account(report);const auto& c=report.chart;const auto& r=c.bounds;
    CHECK(c.selected_by_band&&c.selection_completed&&c.common_ports==2&&c.candidates==(swapped?2u:3u)&&c.excluded_ports==(swapped?0u:1u)&&c.maximal_ports==1&&c.nested_ports==1&&
      c.max_depth==2&&c.covered_leaves==5&&c.outside_leaves==2&&r.part_count==2&&r.derivations==4&&r.count_available&&r.lower_bound==3&&r.upper_bound==expected.total&&
      r.verification.ua_score==0&&r.requested_identity&&r.returned_identity&&r.requested_complete&&r.seed_verification.completed&&!r.selected_verification.completed);
    CHECK(trace.completed&&trace.domain.completed&&trace.domain.parts.size()==2&&trace.hierarchy.size()==2&&trace.domain.parts[0].part_leaves==5&&trace.domain.parts[1].part_leaves==3);
    CHECK(trace.hierarchy[0].ordinal==0&&trace.hierarchy[0].parent==f::none&&trace.hierarchy[0].depth==1&&
      trace.hierarchy[1].ordinal==1&&trace.hierarchy[1].parent==0&&trace.hierarchy[1].depth==2);
    for(unsigned p=0;p<2;++p){const auto& row=trace.domain.parts[p];CHECK(!row.requested.partition&&!row.requested.left&&!row.requested.right&&!row.returned_partition&&!row.returned_left&&!row.returned_right);}
    CHECK(c.trace_copy_bytes==trace.copy_bytes&&c.trace_charge_bytes==metadata.current()&&trace.copy_bytes==trace.domain.copy_bytes+trace.hierarchy_copy_bytes);
    b::bank_unchanged(before,inspect(w,owner));b::bank_unchanged(report.before,report.after);verify(w,result,want,data);cursorless(w,result);
    l::resident_rs_chart_report one{};l::rs_fold_handle child{};
    CHECK(invoke(w,"child_only",owner,3,3,{},child,one,e)==rs_scaffold_outcome::complete&&one.chart.bounds.part_count==1&&one.chart.max_depth==1&&one.chart.covered_leaves==3&&one.chart.outside_leaves==4);
    verify(w,child,want,data);CHECK(w.drop_rs_fold(child,e));b::bank_unchanged(before,inspect(w,owner));
    l::resident_rs_chart_report empty{};l::rs_fold_handle zero{};
    CHECK(invoke(w,"no_ports",owner,100,100,{},zero,empty,e)==rs_scaffold_outcome::complete&&!empty.chart.bounds.part_count&&!empty.chart.max_depth&&
      !empty.chart.covered_leaves&&empty.chart.outside_leaves==7&&empty.chart.bounds.equal_bounds&&empty.chart.bounds.lower_bound==expected.total);
    CHECK(w.drop_rs_fold(zero,e));b::bank_unchanged(before,inspect(w,owner));
    CHECK(w.retire_rs_part_bank(owner,e));verify(w,result,want,data);cursorless(w,result);
    // Value-only hierarchy/domain trace remains readable after every source
    // bank owner is retired; it is not borrowed native chart authority.
    CHECK(trace.hierarchy[1].parent==0&&trace.domain.parts[0].part_leaves==5);trace.reset();CHECK(!metadata.current());
    l::resident_rs_checkpoint_report saved{};CHECK(w.rs_checkpoint(result,checkpoint,{},saved,e)&&saved.completed&&saved.checkpoint.verified);
    CHECK(w.drop_rs_fold(result,e)&&!w.object_count());w.clear();
  }CHECK(!memory.current()&&!metadata.current());
  {l::workspace w{memory,b::options(backend)};error e{};const auto fresh=b::load(w,"fresh",checkpoint);verify(w,fresh,want,data);cursorless(w,fresh);
    CHECK(w.drop_rs_fold(fresh,e)&&!w.object_count());}
  CHECK(!memory.current()&&!unlink(checkpoint));
}
void six_and_forest(const char* a,const char* d,const char* c,const char* other){
  stage="frontend six-port raw aliases and true depth3 two-root geometry";
  memory_budget memory{64*f::mib},metadata{8*f::mib};{
    l::workspace w{memory,b::options()};error e{};const auto source=b::load(w,"carrier",a),donor=b::load(w,"donor",d);const auto owner=bank(w,source,donor);const auto before=inspect(w,owner);
    rs_chart_trace trace{metadata};l::rs_fold_handle result{};l::resident_rs_chart_report r{};
    CHECK(invoke(w,"six",owner,3,6,{},result,r,e,&trace)==rs_scaffold_outcome::complete&&r.chart.bounds.part_count==6&&r.chart.bounds.derivations==256&&
      r.chart.bounds.lower_bound==12&&r.chart.bounds.upper_bound==13&&r.chart.bounds.verification.ua_score==1&&!r.chart.bounds.equal_bounds&&
      r.chart.maximal_ports==2&&r.chart.nested_ports==4&&r.chart.max_depth==2&&r.chart.covered_leaves==12&&!r.chart.outside_leaves);
    const uint64_t parents[]{f::none,0,0,f::none,3,3};const uint64_t depths[]{1,2,2,1,2,2};
    CHECK(trace.hierarchy.size()==6);for(unsigned p=0;p<6;++p)CHECK(trace.hierarchy[p].ordinal==p&&trace.hierarchy[p].parent==parents[p]&&trace.hierarchy[p].depth==depths[p]);
    account(r);verify(w,result,b::display(),b::observations());b::bank_unchanged(before,inspect(w,owner));
    CHECK(w.drop_rs_fold(source,e)&&w.drop_rs_fold(donor,e)&&w.retire_rs_part_bank(owner,e));verify(w,result,b::display(),b::observations());cursorless(w,result);
    trace.reset();CHECK(w.drop_rs_fold(result,e)&&!w.object_count());
  }CHECK(!memory.current()&&!metadata.current());
  {l::workspace w{memory,b::options(storage_backend::cdra)};error e{};const auto source=b::load(w,"carrier",c),donor=b::load(w,"donor",other);const auto owner=bank(w,source,donor);
    l::rs_fold_handle result{};l::resident_rs_chart_report r{};CHECK(invoke(w,"forest",owner,3,5,{},result,r,e)==rs_scaffold_outcome::complete&&r.chart.bounds.part_count==4&&
      r.chart.maximal_ports==2&&r.chart.nested_ports==2&&r.chart.max_depth==3&&r.chart.covered_leaves==8&&r.chart.outside_leaves==1&&r.chart.bounds.equal_bounds);
    verify(w,result,f::forest(),f::all_a(9));CHECK(w.drop_rs_fold(source,e)&&w.drop_rs_fold(donor,e)&&w.retire_rs_part_bank(owner,e)&&w.drop_rs_fold(result,e)&&!w.object_count());
  }CHECK(!memory.current());
}
void guards(const char* a,const char* d){
  stage="typed ranges, namespace, classes/work/trace/cancel preserve bank and output handle";
  memory_budget memory{64*f::mib};ogi::stop_source stop{};auto options=b::options();options.cancellation=stop.get_token();{
    l::workspace w{memory,options};error e{};const auto source=b::load(w,"carrier",a),donor=b::load(w,"donor",d);const auto owner=bank(w,source,donor);const auto before=inspect(w,owner);
    const auto count=w.object_count(),owned=w.owned_bytes(),reserved=w.reserved_bytes();
    const auto denied=[&](const char* name,uint64_t lo,uint64_t hi,rs_context_limits limits={},rs_chart_trace* trace=nullptr){
      l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_chart_report r{};
      CHECK(invoke(w,name,owner,lo,hi,limits,out,r,e,trace)==rs_scaffold_outcome::unavailable&&!r.published&&!r.chart.bounds.witness_verified&&b::same(out,sentinel));
      CHECK(w.object_count()==count&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved);b::bank_unchanged(before,inspect(w,owner));
    };
    denied("zero",0,5);denied("backwards",5,3);denied("carrier",3,5);denied("bad-name",3,5);
    rs_context_limits limits{};limits.max_classes=1;denied("classes",3,5,limits);limits={};limits.work.max_work=0;denied("work",3,5,limits);
    memory_budget none{0};rs_chart_trace trace{none};denied("trace",3,5,{},&trace);trace.reset();CHECK(!none.current());
    // Unlike explicit selection of abcd, band4..4 validly excludes that
    // noncommon clade and returns a complete zero-port identity chart.
    l::rs_fold_handle empty{};l::resident_rs_chart_report no_common{};
    CHECK(invoke(w,"excluded",owner,4,4,{},empty,no_common,e)==rs_scaffold_outcome::complete&&!no_common.chart.bounds.part_count&&
      no_common.chart.excluded_ports==1&&no_common.chart.bounds.lower_bound==5&&no_common.chart.bounds.upper_bound==5);
    CHECK(w.drop_rs_fold(empty,e));b::bank_unchanged(before,inspect(w,owner));
    CHECK(stop.request_stop());denied("cancelled",3,5);
  }CHECK(!memory.current());
}
void grammar(){
  stage="grammar shapes and evaluated expressions with supported worker counts1/4";memory_budget memory{16*f::mib};
  const char* invalid[]{"rs_chart_bounds(out,bank,3);","rs_chart_bounds(out,bank,3,5,7);","rs_chart_bounds(out,bank,1+,5);","rs_chart_bounds(1,bank,3,5);"};
  constexpr unsigned worker_counts[]{1,4};for(unsigned workers:worker_counts){
    for(const char* program:invalid){l::command_frontend front{memory};error e{};++grammar_runs;
      CHECK(front.begin(b::text(program),e)&&front.refine(workers,e)==l::parse_status::invalid&&e.code==errc::malformed);}
    const char* valid[]{"const n=1+2;rs_chart_bounds(out,bank,n,n+2);","rs_chart_bounds(out,bank,0,5);","rs_chart_bounds(out,bank,5,3);"};
    for(const char* program:valid){l::command_frontend front{memory};error e{};++grammar_runs;
      CHECK(front.begin(b::text(program),e)&&front.refine(workers,e)==l::parse_status::ready);}
  }CHECK(!memory.current());
}
}
int main(){
  char dir[]="/tmp/ogi-chart-original-XXXXXX";CHECK(mkdtemp(dir));char paths[7][256]{};
  for(unsigned i=0;i<7;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/%u.pb",dir,i)>0);
  b::write(paths[0],f::tiny(),f::tiny_data());b::write(paths[1],f::tiny(true,false),f::tiny_data());
  b::write(paths[2],b::display(),b::observations());b::write(paths[3],b::display(15,4,true),b::observations());
  b::write(paths[4],f::forest(),f::all_a(9));b::write(paths[5],f::forest(true),f::all_a(9));
  tiny_and_retire(paths[0],paths[1],paths[6],storage_backend::chain,false);
  tiny_and_retire(paths[0],paths[1],paths[6],storage_backend::cdra,true);
  six_and_forest(paths[2],paths[3],paths[4],paths[5]);guards(paths[0],paths[1]);grammar();
  CHECK(calls==17&&completed==9&&!retained&&unavailable==8&&cursor_denials==7&&grammar_runs==14&&f::fresh_scores==11);
  for(unsigned i=0;i<6;++i)CHECK(!unlink(paths[i]));CHECK(!rmdir(dir));
  printf("PASS: resident chart actual_calls=%llu complete=%llu retained_incomplete=%llu unavailable=%llu cursorless_denials=%llu grammar_refinements=%llu external_owned_scores=%llu; identity frontend, nested raw aliases, source retirement and fresh checkpoint reload\n",
    (unsigned long long)calls,(unsigned long long)completed,(unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)cursor_denials,
    (unsigned long long)grammar_runs,(unsigned long long)f::fresh_scores);
}
