#include "rs_chart_prefix_fixture.hpp"
using namespace ogi_phylo;
namespace {
namespace p=rs_chart_prefix_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;
uint64_t calls{},complete{},retained{},unavailable{},probes{},separate_chart_calls{};const char* stage="start";
[[noreturn]]void fail(const char* what,int line){fprintf(stderr,"prefix native:%d %s stage=%s calls=%llu C=%llu R=%llu U=%llu probes=%llu\n",line,what,stage,
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)probes);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
struct query {const rs_scaffold_part* parts{};unsigned count{},k{};bool ranked{};uint64_t rank{},minimum{3},maximum{5};};
struct bytes {uint64_t domain{64*f::mib},query{64*f::mib},output{32*f::mib},trace{8*f::mib};};
struct observed {rs_chart_prefix_metrics r{};rs_scaffold_outcome outcome{};uint64_t output_peak{};};
rs_scaffold_outcome invoke(const rs_fold& carrier,const rs_fold* const* sources,unsigned n,query q,rs_fold& result,load_options output,
 memory_budget& domain,memory_budget& scratch,rs_part_family_limits limits,rs_chart_prefix_metrics& r,error& e,rs_chart_prefix_trace* trace){
 ++calls;const auto outcome=q.ranked?rs_part_family::chart_prefix_bounds(carrier,sources,n,rs_chart_band{q.minimum,q.maximum},q.k,q.rank,result,output,domain,scratch,limits,r,e,trace):
  rs_part_family::chart_prefix_bounds(carrier,sources,n,q.parts,q.count,q.k,result,output,domain,scratch,limits,r,e,trace);
 if(outcome==rs_scaffold_outcome::complete)++complete;else if(outcome==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
 fprintf(stderr,"chart_prefix_proof call=%llu outcome=%u initial=%u seed=%u validated=%u K=%llu classes=%llu available=%u refuted=%u work=%llu\n",
  (unsigned long long)calls,unsigned(outcome),unsigned(r.initial.bounds.completed),unsigned(r.initial.bounds.seed_verification.completed),unsigned(r.prefix_validated),
  (unsigned long long)r.prefix_count,(unsigned long long)r.classes_completed,unsigned(r.prefix_lower_bound_available),unsigned(r.prefix_refuted),(unsigned long long)r.work);return outcome;
}
void accounting(const rs_chart_prefix_metrics& r,rs_part_family_limits limits){
 CHECK(r.work==r.initial.work+r.setup_work+r.prefix_work+r.control_work&&r.work<=limits.kernel.work.max_work);
 CHECK(r.initial.work==r.initial.selection_work+r.initial.bounds.work&&r.source_copy_bytes==r.initial.source_copy_bytes+r.extra_copy_bytes);
 if(!r.prefix_lower_bound_available)CHECK(!r.prefix_lower_bound&&!r.prefix_refuted);
 if(!r.initial.bounds.completed)CHECK(!r.prefix_lower_bound_available&&!r.completed&&!r.reused_initial_bound);
 if(!r.prefix_validated||!r.witness_verified)CHECK(!r.returned_prefix_witness);
 CHECK(!r.initial.bounds.selected_verification.completed&&!r.initial.bounds.selected_work);
}
observed run(const rs_fold& carrier,const rs_fold* const* sources,unsigned n,query q,const f::tree& identity,const f::data& data,
 uint64_t root_lower,uint64_t lower,uint64_t suffix,bool suffix_available=true,rs_part_family_limits limits={},bytes memory={},bool full=true,storage_backend backend=storage_backend::chain){
 memory_budget domain{memory.domain},scratch{memory.query},output{memory.output},metadata{memory.trace};observed out{};
 {rs_fold result{};rs_chart_prefix_trace trace{metadata};error e{};out.outcome=invoke(carrier,sources,n,q,result,{.memory=&output,.storage=backend},domain,scratch,limits,out.r,e,&trace);
  out.output_peak=output.peak();const auto& r=out.r;accounting(r,limits);CHECK(!domain.current()&&!scratch.current()&&!domain.scratch_current()&&!scratch.scratch_current());
  const auto expected=f::oracle(identity,data);
  if(full){CHECK(out.outcome==rs_scaffold_outcome::complete&&e.code==errc::none&&r.outcome==out.outcome&&r.status==rs_status::complete&&r.completed&&r.witness_verified&&
    r.initial.bounds.completed&&r.initial.bounds.requested_identity&&r.initial.bounds.returned_identity&&r.initial.bounds.requested_complete&&
    r.initial.bounds.lower_bound==root_lower&&r.initial.bounds.upper_bound==expected.total&&r.initial.bounds.fixed_total==expected.total&&
    r.global_upper_bound==expected.total&&r.global_ua_score==expected.ua&&r.prefix_validated&&r.prefix_count==q.k&&r.prefix_lower_bound_available&&r.prefix_lower_bound==lower&&
    r.prefix_refuted==(lower>=expected.total)&&r.complete_assignment==(q.k==r.initial.bounds.part_count)&&r.ranked==q.ranked&&r.suffix_count_available==suffix_available);
   if(suffix_available)CHECK(r.suffix_derivations==suffix);
   CHECK(r.initial.bounds.verification.score==expected.total&&r.initial.bounds.verification.ua_score==expected.ua&&r.initial.bounds.seed_verification.completed);
   if(!q.k)CHECK(r.reused_initial_bound&&!r.tiles&&!r.classes_completed&&!r.node_class_cells&&!r.prefix_work);
   else CHECK(!r.reused_initial_bound&&r.classes_completed==r.initial.bounds.classes&&r.tiles&&r.node_class_cells);
   if(q.ranked)CHECK(r.prefix_ordinal_available&&r.prefix_ordinal==q.rank);
  }else if(out.outcome==rs_scaffold_outcome::unavailable)CHECK(!result.usable()&&!output.current()&&!r.witness_verified&&!r.prefix_lower_bound_available);
  else CHECK(out.outcome==rs_scaffold_outcome::retained_incomplete&&result.usable()&&r.witness_verified&&!r.completed);
  if(r.witness_verified){const auto current=output.current(),peak=output.peak();p::verified(result,identity,data);CHECK(output.current()==current&&output.peak()==peak);
   CHECK(r.global_upper_bound==expected.total&&r.global_ua_score==expected.ua);}
  CHECK(r.trace_copy_bytes==trace.copy_bytes&&r.trace_capacity_bytes==trace.capacity_bytes&&r.trace_charge_bytes==trace.charge_bytes&&trace.charge_bytes==metadata.current());
  CHECK(trace.copy_bytes==trace.initial.copy_bytes+trace.assigned_copy_bytes);
  if(trace.completed){CHECK(trace.assigned.size()==q.k&&r.prefix_validated);bool zero=true;
   for(unsigned i=0;i<q.k;++i){const auto& a=trace.assigned[i];CHECK(a.ordinal==i);zero=zero&&!a.partition&&!a.left&&!a.right;
    if(q.parts)CHECK(a.cut==q.parts[i].cut&&a.partition==q.parts[i].partition&&a.left==q.parts[i].left&&a.right==q.parts[i].right);}
   if(r.witness_verified)CHECK(r.returned_prefix_witness==zero);
  }
  if(full){CHECK(trace.completed&&trace.initial.completed);for(size_t i=0;i<trace.initial.domain.parts.size();++i){const auto& a=trace.initial.domain.parts[i];
    CHECK(!a.requested.partition&&!a.requested.left&&!a.requested.right&&!a.returned_partition&&!a.returned_left&&!a.returned_right);}}
  trace.reset();CHECK(!metadata.current());
 }CHECK(!domain.current()&&!scratch.current()&&!output.current()&&!metadata.current());return out;
}
void tiny_cases(bool swapped,storage_backend backend){
 stage="all tiny weighted per-class prefix minima, global identity outsidebranch and exactKN";
 const auto data=f::tiny_data();const auto shape=f::tiny(swapped,!swapped);memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,shape,data,backend);f::initialize(donor,owners,f::tiny(!swapped,swapped),data,backend,true);const rs_fold* sources[]{&donor};
  const auto literal=p::tiny(swapped,swapped);rs_part_family_limits limits{};limits.kernel.tile_classes=swapped?3:1;
  for(unsigned k=0;k<=2;++k)for(uint64_t rank=0;rank<p::product(literal,0,k);++rank){unsigned digits[6]{};p::decode(literal,k,rank,digits);rs_scaffold_part ports[2]{};
   p::descriptors(carrier,literal,k,digits,ports);const auto expected=p::prefix(literal,k,digits,data);
   const auto r=run(carrier,sources,1,{ports,2,k},shape,data,3,expected.lower,expected.completions,true,limits,{},true,backend);
   CHECK(r.r.prefix_ordinal_available&&r.r.prefix_ordinal==rank);
   if(swapped&&k==1&&rank==1)CHECK(expected.lower==5&&r.r.global_upper_bound==4&&r.r.prefix_refuted&&!r.r.returned_prefix_witness);
  }
  const auto ranked=p::tiny(swapped,false);
  for(unsigned k=0;k<=2;++k)for(uint64_t rank=0;rank<p::product(ranked,0,k);++rank){unsigned digits[6]{};p::decode(ranked,k,rank,digits);rs_scaffold_part ports[2]{};
   p::descriptors(carrier,ranked,k,digits,ports);const auto expected=p::prefix(ranked,k,digits,data);
   run(carrier,sources,1,{ports,2,k,true,rank,3,5},shape,data,3,expected.lower,expected.completions,true,limits,{},true,backend);
  }
  if(!swapped){stage="separate held complete chart witness for a nonrefuted bettercompletion, never prefixadoption";
   memory_budget domain{64*f::mib},scratch{64*f::mib},output{32*f::mib};{rs_fold result{};rs_scaffold_part parts[2]{};f::tiny_parts(carrier,parts);parts[0].partition=parts[1].partition=1;
    rs_chart_metrics report{};error e{};++separate_chart_calls;CHECK(rs_part_family::chart_bounds(carrier,sources,1,parts,2,result,{.memory=&output},domain,scratch,{},report,e)==rs_scaffold_outcome::complete&&report.bounds.upper_bound==4);
    p::verified(result,f::tiny(true,false),data);
   }CHECK(!domain.current()&&!scratch.current()&&!output.current());}
 }CHECK(!owners.current());
}
void six_cases(){
 stage="generalN6 prefix raw-rank digits, absolute suffix restoration and aliases";const auto data=b::observations();memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(),data);f::initialize(donor,owners,b::display(15),data,storage_backend::chain,true);const rs_fold* sources[]{&donor};
  constexpr bool modes[]{false,true};for(bool ranked:modes){const auto d=p::six(ranked);
   for(unsigned k=0;k<=6;++k){const auto total=p::product(d,0,k);const uint64_t ranks[]{0,1,total-1};
    for(unsigned j=0;j<(k?3u:1u);++j){const auto rank=ranks[j];unsigned digits[6]{};p::decode(d,k,rank,digits);rs_scaffold_part parts[6]{};p::descriptors(carrier,d,k,digits,parts);
     const auto expected=p::prefix(d,k,digits,data);query q{parts,6,k,ranked,rank,3,6};rs_part_family_limits limits{};limits.kernel.tile_classes=1;
     const auto r=run(carrier,sources,1,q,b::display(),data,12,expected.lower,expected.completions,true,limits);
     if(ranked&&k==2&&rank==1)CHECK(expected.lower==14&&r.r.global_upper_bound==13&&r.r.prefix_refuted&&!r.r.returned_prefix_witness);
     if(k==1&&rank==1)CHECK(expected.lower==12&&!r.r.returned_prefix_witness);
    }
   }
  }
 }CHECK(!owners.current());
}
void shapes(){
 stage="zero one disjoint reductions and depth3/N65 without countspecialization";memory_budget owners{128*f::mib};{
  const auto data=f::tiny_data();rs_fold carrier{},donor{};f::initialize(carrier,owners,f::tiny(),data);f::initialize(donor,owners,f::tiny(true,false),data);const rs_fold* sources[]{&donor};
  run(carrier,sources,1,{nullptr,0,0,true,0,100,100},f::tiny(),data,5,5,1);
  run(carrier,sources,1,{nullptr,1,1,true,1,3,3},f::tiny(),data,3,3,1);
 }CHECK(!owners.current());
 {const auto data=b::observations();rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(),data);f::initialize(donor,owners,b::display(15),data);const rs_fold* sources[]{&donor};
  auto d=p::six();d.count=4;for(unsigned i=0;i<4;++i){d.logical[i]=i+2;d.radix[i]=2;}unsigned digits[6]{};p::decode(d,2,3,digits);const auto expected=p::prefix(d,2,digits,data);
  run(carrier,sources,1,{nullptr,4,2,true,3,3,3},b::display(),data,12,expected.lower,4);
 }CHECK(!owners.current());
 {const auto data=f::all_a(9);rs_fold carrier{},donor{};f::initialize(carrier,owners,f::forest(),data);f::initialize(donor,owners,f::forest(true),data);const rs_fold* sources[]{&donor};
  const auto r=run(carrier,sources,1,{nullptr,4,4,true,15,3,5},f::forest(),data,0,0,1);CHECK(r.r.initial.max_depth==3&&!r.r.returned_prefix_witness);
 }CHECK(!owners.current());
 {const auto data=f::all_a(68);rs_fold carrier{},donor{};f::initialize(carrier,owners,f::chain(),data);f::initialize(donor,owners,f::chain(true),data);const rs_fold* sources[]{&donor};
  rs_scaffold_part parts[65]{};for(unsigned i=0;i<65;++i)parts[i]={f::cut(carrier,0,67-i),0,0,0};parts[0].left=1;
  const auto high=run(carrier,sources,1,{parts,65,65},f::chain(),data,0,0,1);CHECK(!high.r.prefix_ordinal_available&&!high.r.returned_prefix_witness);
  run(carrier,sources,1,{nullptr,65,65,true,__UINT64_MAX__,3,67},f::chain(),data,0,0,1);
  run(carrier,sources,1,{nullptr,65,0,true,0,3,67},f::chain(),data,0,0,0,false);
  run(carrier,sources,1,{nullptr,65,1,true,1,3,67},f::chain(),data,0,0,0,false);
  run(carrier,sources,1,{nullptr,65,2,true,1,3,67},f::chain(),data,0,0,uint64_t{1}<<63);
 }CHECK(!owners.current());
}
void guards_and_censors(){
 stage="invalidprefix rejects, retainedglobal phases, classpartial and separateverifier scratch";
 const auto data=f::tiny_data();memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,f::tiny(),data);f::initialize(donor,owners,f::tiny(true,false),data);const rs_fold* sources[]{&donor};rs_scaffold_part ports[2]{};f::tiny_parts(carrier,ports);ports[0].partition=1;
  rs_part_family_limits limits{};limits.kernel.tile_classes=1;query q{ports,2,1};
  const auto denied=[&](query bad,const rs_fold* const* inputs,unsigned n=1){CHECK(run(carrier,inputs,n,bad,f::tiny(),data,3,4,2,true,limits,{},false).outcome==rs_scaffold_outcome::unavailable);};
  auto bad=q;bad.k=3;denied(bad,sources);bad={nullptr,2,0,true,1,3,5};denied(bad,sources);bad={nullptr,2,1,true,2,3,5};denied(bad,sources);
  ports[1].partition=1;denied(q,sources);ports[1].partition=0;ports[0].partition=2;denied(q,sources);ports[0].partition=1;
  bad={nullptr,2,1,true,0,0,5};denied(bad,sources);bad={nullptr,2,1,true,0,5,3};denied(bad,sources);denied(q,nullptr,1);
  for(unsigned which=0;which<3;++which){auto wrong=data;if(which==0)wrong.masks[0][0]=4;else if(which==1)wrong.reference[0]=1;else wrong.identity="foreign";
   rs_fold other{};f::initialize(other,owners,f::tiny(true,false),wrong);const rs_fold* input[]{&other};denied(q,input);}
  memory_budget adomain{64*f::mib},aquery{64*f::mib},aoutput{32*f::mib};
  for(unsigned alias=0;alias<5;++alias){rs_fold result{};rs_chart_prefix_metrics r{};error e{};rs_chart_prefix_trace t{adomain};
   CHECK(invoke(carrier,sources,1,q,result,{.memory=alias==1?&adomain:alias==3?&owners:alias==4?&aquery:&aoutput},adomain,alias==0?adomain:aquery,{},r,e,alias==2?&t:nullptr)==rs_scaffold_outcome::unavailable);
   CHECK(!result.usable()&&!adomain.current()&&!aquery.current()&&!aoutput.current());}
  const auto full=run(carrier,sources,1,q,f::tiny(),data,3,4,2,true,limits);
  bytes exact{};exact.output=full.output_peak;const auto tight=run(carrier,sources,1,q,f::tiny(),data,3,4,2,true,limits,exact);CHECK(tight.outcome==rs_scaffold_outcome::complete);
  for(unsigned which=0;which<4;++which){bytes capacity{};if(which==0)capacity.domain=0;else if(which==1)capacity.query=0;else if(which==2)capacity.output=0;else capacity.trace=0;
   CHECK(run(carrier,sources,1,q,f::tiny(),data,3,4,2,true,limits,capacity,false).outcome==rs_scaffold_outcome::unavailable);}
  auto cap=limits;cap.kernel.max_classes=1;CHECK(run(carrier,sources,1,q,f::tiny(),data,3,4,2,true,cap,{},false).outcome==rs_scaffold_outcome::unavailable);
  ogi::stop_source stop{};CHECK(stop.request_stop());cap=limits;cap.kernel.cancellation=stop.get_token();const auto stopped=run(carrier,sources,1,q,f::tiny(),data,3,4,2,true,cap,{},false);CHECK(stopped.outcome==rs_scaffold_outcome::unavailable&&stopped.r.cancelled);
  uint64_t low{},high=full.r.work;unsigned iterations{};
  while(low+1<high){CHECK(++iterations<=64);++probes;const auto mid=low+(high-low)/2;cap=limits;cap.kernel.work.max_work=mid;
   const auto r=run(carrier,sources,1,q,f::tiny(),data,3,4,2,true,cap,{},false);CHECK(r.outcome!=rs_scaffold_outcome::complete);
   if(r.r.initial.bounds.completed)high=mid;else low=mid;}
  cap=limits;cap.kernel.work.max_work=high;const auto initial=run(carrier,sources,1,q,f::tiny(),data,3,4,2,true,cap,{},false);
  CHECK(initial.outcome==rs_scaffold_outcome::retained_incomplete&&initial.r.initial.bounds.completed&&!initial.r.prefix_lower_bound_available);
  low=high;high=full.r.work;iterations=0;
  while(low+1<high){CHECK(++iterations<=64);++probes;const auto mid=low+(high-low)/2;cap=limits;cap.kernel.work.max_work=mid;
   const auto r=run(carrier,sources,1,q,f::tiny(),data,3,4,2,true,cap,{},false);CHECK(r.outcome!=rs_scaffold_outcome::complete);
   if(r.r.classes_completed)high=mid;else low=mid;}
  cap=limits;cap.kernel.work.max_work=high;const auto partial=run(carrier,sources,1,q,f::tiny(),data,3,4,2,true,cap,{},false);
  CHECK(partial.outcome==rs_scaffold_outcome::retained_incomplete&&partial.r.initial.bounds.completed&&partial.r.classes_completed==1&&!partial.r.prefix_lower_bound_available&&!partial.r.prefix_refuted);
 }CHECK(!owners.current());
}
void retirement(){
 stage="sources retire before ownedglobalpoint fresh score and valuetrace";const auto data=f::tiny_data();memory_budget owners{64*f::mib},domain{64*f::mib},scratch{64*f::mib},output{32*f::mib},metadata{8*f::mib};
 {rs_fold result{};rs_chart_prefix_trace trace{metadata};{
   rs_fold carrier{},donor{};f::initialize(carrier,owners,f::tiny(true,false),data);f::initialize(donor,owners,f::tiny(),data);const rs_fold* sources[]{&donor};rs_scaffold_part parts[2]{};f::tiny_parts(carrier,parts,true);parts[0].partition=1;
   rs_chart_prefix_metrics r{};error e{};CHECK(invoke(carrier,sources,1,{parts,2,1},result,{.memory=&output},domain,scratch,{},r,e,&trace)==rs_scaffold_outcome::complete&&r.prefix_lower_bound==5&&r.global_upper_bound==4);
  }CHECK(trace.completed&&trace.assigned.size()==1&&trace.assigned[0].partition==1);p::verified(result,f::tiny(true,false),data);trace.reset();
 }CHECK(!owners.current()&&!domain.current()&&!scratch.current()&&!output.current()&&!metadata.current());
}
}
int main(){tiny_cases(false,storage_backend::chain);tiny_cases(true,storage_backend::cdra);six_cases();shapes();guards_and_censors();retirement();
 CHECK(calls==102+probes&&complete==78&&calls==complete+retained+unavailable&&separate_chart_calls==1&&p::fresh_scores==complete+retained+separate_chart_calls);
 printf("PASS prefix native actual_calls=%llu complete=%llu retained=%llu unavailable=%llu probes=%llu held_chart_calls=%llu external_scores=%llu\n",(unsigned long long)calls,
  (unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)probes,(unsigned long long)separate_chart_calls,(unsigned long long)p::fresh_scores);
}
