#include "rs_chart_prefix_fanout_fixture.hpp"
using namespace ogi_phylo;
namespace {
namespace g=rs_chart_fanout_test;namespace p=rs_chart_prefix_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;
uint64_t calls{},complete{},retained{},unavailable{},probes{},prefix_controls{},chart_controls{};bool trace_cap_complete{};const char* stage="start";
[[noreturn]]void fail(const char* x,int line){fprintf(stderr,"fanout native:%d %s stage=%s calls=%llu C=%llu R=%llu U=%llu probes=%llu controls=%llu\n",line,x,stage,
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)probes,(unsigned long long)prefix_controls);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
struct request {const rs_scaffold_part* parts{};unsigned count{},k{};uint64_t limit{__UINT64_MAX__};bool ranked{};uint64_t rank{},minimum{3},maximum{5};};
struct capacity {uint64_t domain{64*f::mib},query{64*f::mib},output{32*f::mib},trace{8*f::mib};};
struct observed {rs_chart_fanout_metrics r{};rs_scaffold_outcome outcome{};rs_chart_child_metrics rows[4]{};unsigned row_count{};uint64_t output_peak{},trace_peak{};};
rs_scaffold_outcome invoke(const rs_fold& carrier,const rs_fold* const* donors,unsigned count,request q,rs_fold& result,load_options output,memory_budget& domain,
 memory_budget& query,rs_part_family_limits limits,rs_chart_fanout_metrics& r,error& e,rs_chart_fanout_trace* trace){
 ++calls;fprintf(stderr,"fanout_start call=%llu K=%u rank=%llu max_children=%llu\n",(unsigned long long)calls,q.k,(unsigned long long)q.rank,(unsigned long long)q.limit);fflush(stderr);
 const auto value=q.ranked?rs_part_family::chart_prefix_fanout(carrier,donors,count,rs_chart_band{q.minimum,q.maximum},q.k,q.rank,q.limit,result,output,domain,query,limits,r,e,trace):
  rs_part_family::chart_prefix_fanout(carrier,donors,count,q.parts,q.count,q.k,q.limit,result,output,domain,query,limits,r,e,trace);
 if(value==rs_scaffold_outcome::complete)++complete;else if(value==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
 fprintf(stderr,"fanout_attempt call=%llu outcome=%u initial=%u parent=%u transactions=%llu dp=%llu completed=%llu classes=%llu split=%u work=%llu\n",(unsigned long long)calls,unsigned(value),
  unsigned(r.parent.initial.bounds.completed),unsigned(r.parent.completed),(unsigned long long)r.child_transactions,(unsigned long long)r.dp_attempts,
  (unsigned long long)r.children_completed,(unsigned long long)r.classes_completed,unsigned(r.split_lower_bound_available),(unsigned long long)r.work);return value;
}
void held_prefix(const rs_fold& carrier,const rs_fold* const* donors,unsigned count,const rs_chart_fanout_trace& trace,unsigned k,const rs_chart_child_metrics& child,
 const f::tree& identity,const f::data& data,uint64_t lower){
 memory_budget domain{64*f::mib},query{64*f::mib},output{32*f::mib};{rs_scaffold_part parts[65]{};
  const auto n=trace.parent.initial.domain.parts.size();CHECK(n<=65);
  for(unsigned i=0;i<n;++i)parts[i].cut=trace.parent.initial.domain.parts[i].requested.cut;
  for(unsigned i=0;i<k;++i){const auto& a=trace.parent.assigned[i];parts[i]={a.cut,a.partition,a.left,a.right};}
  parts[k].partition=child.partition;parts[k].left=child.left;parts[k].right=child.right;rs_fold result{};rs_chart_prefix_metrics r{};error e{};++prefix_controls;
  fprintf(stderr,"held_prefix_start=%llu\n",(unsigned long long)prefix_controls);fflush(stderr);
  const auto value=rs_part_family::chart_prefix_bounds(carrier,donors,count,parts,n,k+1,result,{.memory=&output},domain,query,{},r,e);
  fprintf(stderr,"held_prefix_control call=%llu outcome=%u lower=%llu\n",(unsigned long long)prefix_controls,unsigned(value),(unsigned long long)r.prefix_lower_bound);
  CHECK(value==rs_scaffold_outcome::complete&&r.prefix_lower_bound_available&&r.prefix_lower_bound==lower);g::verified(result,identity,data);
 }CHECK(!domain.current()&&!query.current()&&!output.current());
}
observed run(const rs_fold& carrier,const rs_fold* const* donors,unsigned count,request q,const f::tree& identity,const f::data& data,const g::expected& expected,
 rs_part_family_limits limits={},capacity bytes={},bool normal=true,bool controls=false,storage_backend backend=storage_backend::chain){
 memory_budget domain{bytes.domain},query{bytes.query},output{bytes.output},metadata{bytes.trace};observed answer{};
 {rs_fold result{};rs_chart_fanout_trace trace{metadata};error e{};answer.outcome=invoke(carrier,donors,count,q,result,{.memory=&output,.storage=backend},domain,query,limits,answer.r,e,&trace);
  const auto& r=answer.r;const auto score=f::oracle(identity,data);answer.output_peak=output.peak();answer.trace_peak=metadata.peak();
  CHECK(!domain.current()&&!query.current()&&!domain.scratch_current()&&!query.scratch_current());
  CHECK(r.work==r.parent.work+r.setup_work+r.control_work+r.child_work&&r.work<=limits.kernel.work.max_work&&r.child_work==r.restore_work+r.bound_work);
  CHECK(r.source_copy_bytes==r.parent.source_copy_bytes+r.extra_copy_bytes);
  CHECK(!r.parent.initial.bounds.selected_verification.completed&&!r.parent.initial.bounds.selected_work);
  if(!r.split_lower_bound_available)CHECK(!r.split_lower_bound&&!r.split_refuted);
  if(!r.parent.completed)CHECK(!r.child_transactions&&!r.dp_attempts&&!r.children_completed&&!r.split_lower_bound_available);
  if(normal||answer.outcome==rs_scaffold_outcome::complete){const bool terminal=q.k==r.parent.initial.bounds.part_count;const auto started=terminal?0:(q.limit<expected.children?q.limit:expected.children);const bool all=terminal||started==expected.children;
   CHECK(answer.outcome==(all?rs_scaffold_outcome::complete:rs_scaffold_outcome::retained_incomplete)&&r.outcome==answer.outcome&&r.status==(all?rs_status::complete:rs_status::incomplete)&&r.completed==all&&r.witness_verified&&r.terminal==terminal&&
    r.parent.completed&&r.parent.initial.bounds.completed&&r.parent.prefix_validated&&r.parent.prefix_lower_bound_available&&r.parent.prefix_lower_bound==expected.parent_lower&&
    r.parent.initial.bounds.lower_bound==expected.initial_lower&&r.parent.initial.bounds.upper_bound==score.total&&r.global_upper_bound==score.total&&r.global_ua_score==score.ua&&
    r.parent.returned_prefix_witness==expected.parent_zero&&r.parent.prefix_ordinal_available==expected.parent_rank_available&&r.max_children==q.limit);
   if(expected.parent_rank_available)CHECK(r.parent.prefix_ordinal==expected.parent_rank);
   CHECK(r.child_transactions==started&&r.dp_attempts==started&&r.children_completed==started&&trace.children.size()==started&&trace.completed==all);
   if(terminal)CHECK(r.stop==rs_chart_fanout_stop::terminal_prefix&&!r.children&&!r.split_lower_bound_available&&!r.children_refuted);
   else {CHECK(r.children_count_available&&r.children==expected.children&&r.next_port==q.k&&r.stop==(all?rs_chart_fanout_stop::children_complete:rs_chart_fanout_stop::child_limit));
    CHECK(r.split_lower_bound_available==all);if(all)CHECK(r.split_lower_bound==expected.split&&r.split_refuted==(expected.split>=score.total));}
  }else if(answer.outcome==rs_scaffold_outcome::unavailable)CHECK(!result.usable()&&!output.current()&&!r.witness_verified&&!r.split_lower_bound_available);
  else CHECK(answer.outcome==rs_scaffold_outcome::retained_incomplete&&!r.completed&&r.witness_verified);
  if(r.witness_verified){const auto held=output.current(),peak=output.peak();g::verified(result,identity,data);CHECK(output.current()==held&&output.peak()==peak&&r.global_upper_bound==score.total&&r.global_ua_score==score.ua);}
  CHECK(trace.children.size()<=4&&r.child_trace_rows==trace.children.size());answer.row_count=unsigned(trace.children.size());
  uint64_t row_work{},restore{},bound{},tiles{},classes{},cells{},dp{},done{},refuted{};
  for(unsigned i=0;i<trace.children.size();++i){const auto& row=trace.children[i];answer.rows[i]=row;
   CHECK(row.ordinal==i&&i<expected.children&&row.partition==expected.rows[i].partition&&row.left==expected.rows[i].left&&row.right==expected.rows[i].right&&
    row.work==row.restore_work+row.bound_work&&row.returned_prefix_witness==(r.parent.returned_prefix_witness&&i==0));
   if(row.completed){CHECK(row.lower_bound_available&&row.lower_bound==expected.rows[i].lower&&row.refuted==(row.lower_bound>=score.total)&&row.classes_completed==r.parent.initial.bounds.classes);
    CHECK(row.prefix_ordinal_available==expected.child_ranks_available);if(row.prefix_ordinal_available)CHECK(row.prefix_ordinal==expected.parent_rank*expected.children+i);
    if(controls)held_prefix(carrier,donors,count,trace,q.k,row,identity,data,expected.rows[i].lower);
   }else CHECK(!row.lower_bound_available&&!row.lower_bound&&!row.refuted);
   row_work+=row.work;restore+=row.restore_work;bound+=row.bound_work;tiles+=row.tiles;classes+=row.classes_completed;cells+=row.node_class_cells;
   dp+=row.dp_started;done+=row.completed;refuted+=row.refuted;
  }
  CHECK(row_work==r.child_work&&restore==r.restore_work&&bound==r.bound_work&&tiles==r.tiles&&classes==r.classes_completed&&cells==r.node_class_cells&&dp==r.dp_attempts&&done==r.children_completed&&refuted==r.children_refuted);
  CHECK(r.trace_copy_bytes==trace.copy_bytes&&r.trace_capacity_bytes==trace.capacity_bytes&&r.trace_charge_bytes==trace.charge_bytes&&trace.charge_bytes==metadata.current());
  CHECK(trace.copy_bytes==trace.parent.copy_bytes+trace.child_copy_bytes&&trace.child_copy_bytes>=2*trace.children.size()*sizeof(rs_chart_child_metrics));
  trace.reset();CHECK(!metadata.current());
 }CHECK(!domain.current()&&!query.current()&&!output.current()&&!metadata.current());return answer;
}
void tiny(bool swapped,storage_backend backend){
 stage="literal tiny raw parent and complete child bounds, arbitraryorder and terminals";const auto data=f::tiny_data();const auto identity=f::tiny(swapped,!swapped);memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,identity,data,backend);f::initialize(donor,owners,f::tiny(!swapped,swapped),data,backend,true);const rs_fold* inputs[]{&donor};
  constexpr bool modes[]{false,true};for(bool ranked:modes){const auto d=p::tiny(swapped,ranked?false:swapped);
   for(unsigned k=0;k<2;++k)for(uint64_t rank=0;rank<p::product(d,0,k);++rank){unsigned digits[6]{};p::decode(d,k,rank,digits);rs_scaffold_part parts[2]{};p::descriptors(carrier,d,k,digits,parts);
    rs_part_family_limits limits{};limits.kernel.tile_classes=swapped?3:1;
    run(carrier,inputs,1,{parts,2,k,2,ranked,rank,3,5},identity,data,g::finite(d,k,rank,data),limits,{},true,true,backend);
   }
   unsigned digits[6]{};const uint64_t rank=ranked?2:3;p::decode(d,2,rank,digits);rs_scaffold_part parts[2]{};p::descriptors(carrier,d,2,digits,parts);
   run(carrier,inputs,1,{parts,2,2,0,ranked,rank,3,5},identity,data,g::finite(d,2,rank,data),{}, {},true,false,backend);
  }
 }CHECK(!owners.current());
}
void disjoint(bool swapped){
 stage="weighted parent12 children13/14 split13; globalpoint neveradopted";const auto data=b::observations();const auto identity=b::display(swapped?15:0);const auto d=g::disjoint(swapped);memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,identity,data);f::initialize(donor,owners,b::display(swapped?0:15),data);const rs_fold* inputs[]{&donor};const auto expected=g::finite(d,0,0,data);
  CHECK(expected.parent_lower==12&&expected.rows[0].lower==(swapped?14u:13u)&&expected.rows[1].lower==(swapped?13u:14u)&&expected.split==13);
  run(carrier,inputs,1,{nullptr,4,0,2,true,0,3,3},identity,data,expected,{}, {},true,true);
  if(!swapped){const uint64_t limits[]{0,1,9};for(const auto maximum:limits)run(carrier,inputs,1,{nullptr,4,0,maximum,true,0,3,3},identity,data,expected,{}, {},true,true);}
  else {memory_budget domain{64*f::mib},query{64*f::mib},output{32*f::mib};{rs_fold point{};rs_scaffold_part parts[4]{};b::parts(carrier,parts,4,15);rs_chart_metrics r{};error e{};++chart_controls;
    fprintf(stderr,"held_chart_start=%llu\n",(unsigned long long)chart_controls);fflush(stderr);
    CHECK(rs_part_family::chart_bounds(carrier,inputs,1,parts,4,point,{.memory=&output},domain,query,{},r,e)==rs_scaffold_outcome::complete&&r.bounds.upper_bound==13);
    g::verified(point,b::display(),data);
   }CHECK(!domain.current()&&!query.current()&&!output.current());}
 }CHECK(!owners.current());
}
void six(){
 stage="N6 nested rawalias parents, partitionLEFT/RIGHT resets and finite siblingproofs";const auto data=b::observations();memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(),data);f::initialize(donor,owners,b::display(15),data,storage_backend::chain,true);const rs_fold* inputs[]{&donor};
  constexpr bool modes[]{false,true};for(bool ranked:modes){const auto d=p::six(ranked);
   for(unsigned k=0;k<6;++k){const auto total=p::product(d,0,k);const uint64_t ranks[]{0,1,total-1};for(unsigned j=0;j<(k?3u:1u);++j){unsigned digits[6]{};const auto rank=ranks[j];p::decode(d,k,rank,digits);rs_scaffold_part parts[6]{};p::descriptors(carrier,d,k,digits,parts);
     rs_part_family_limits limits{};limits.kernel.tile_classes=1;run(carrier,inputs,1,{parts,6,k,9,ranked,rank,3,6},b::display(),data,g::finite(d,k,rank,data),limits,{},true,true);}}
   unsigned digits[6]{};p::decode(d,6,255,digits);rs_scaffold_part parts[6]{};p::descriptors(carrier,d,6,digits,parts);run(carrier,inputs,1,{parts,6,6,0,ranked,255,3,6},b::display(),data,g::finite(d,6,255,data));
  }
  const auto d=p::six(true);unsigned digits[6]{};p::decode(d,2,1,digits);rs_scaffold_part parts[6]{};p::descriptors(carrier,d,2,digits,parts);
  const auto held=run(carrier,inputs,1,{parts,6,2,0,true,1,3,6},b::display(),data,g::finite(d,2,1,data));CHECK(held.r.parent.prefix_refuted&&!held.r.split_refuted&&!held.r.split_lower_bound_available);
 }CHECK(!owners.current());
}
void shapes(){
 stage="terminalN0/N1, depth3 and N65 overflowingextendedranks";memory_budget owners{128*f::mib};{
  const auto data=f::tiny_data();rs_fold carrier{},donor{};f::initialize(carrier,owners,f::tiny(),data);f::initialize(donor,owners,f::tiny(true,false),data);const rs_fold* inputs[]{&donor};
  auto zero=p::tiny();zero.count=0;run(carrier,inputs,1,{nullptr,0,0,0,true,0,100,100},f::tiny(),data,g::finite(zero,0,0,data));
  auto one=p::tiny();one.count=1;one.logical[0]=1;run(carrier,inputs,1,{nullptr,1,0,2,true,0,3,3},f::tiny(),data,g::finite(one,0,0,data),{}, {},true,true);
 }CHECK(!owners.current());
 {const auto data=f::all_a(9);rs_fold carrier{},donor{};f::initialize(carrier,owners,f::forest(),data);f::initialize(donor,owners,f::forest(true),data);const rs_fold* inputs[]{&donor};auto expected=g::all_a(2);expected.rows[0].left=0;expected.rows[1].left=1;
  const uint64_t maxima[]{0,1,2};for(auto maximum:maxima)run(carrier,inputs,1,{nullptr,4,0,maximum,true,0,3,5},f::forest(),data,expected,{}, {},true,true);
 }CHECK(!owners.current());
 {const auto data=f::all_a(68);rs_fold carrier{},donor{};f::initialize(carrier,owners,f::chain(),data);f::initialize(donor,owners,f::chain(true),data);const rs_fold* inputs[]{&donor};
  auto expected=g::all_a(2,false);expected.parent_rank=__UINT64_MAX__;expected.child_ranks_available=false;expected.rows[0].partition=0;expected.rows[1].partition=1;expected.rows[1].left=0;
  run(carrier,inputs,1,{nullptr,65,64,2,true,__UINT64_MAX__,3,67},f::chain(),data,expected,{}, {},true,true);
  run(carrier,inputs,1,{nullptr,65,64,1,true,__UINT64_MAX__,3,67},f::chain(),data,expected,{}, {},true,true);
  run(carrier,inputs,1,{nullptr,65,0,2,true,0,3,67},f::chain(),data,g::all_a(2),{}, {},true,true);
  auto terminal=g::all_a(0,false);terminal.parent_rank=__UINT64_MAX__;run(carrier,inputs,1,{nullptr,65,65,0,true,__UINT64_MAX__,3,67},f::chain(),data,terminal);
  rs_scaffold_part parts[65]{};for(unsigned i=0;i<65;++i)parts[i]={f::cut(carrier,0,67-i),0,0,0};parts[0].left=1;terminal.parent_rank_available=false;
  run(carrier,inputs,1,{parts,65,65,0},f::chain(),data,terminal);
 }CHECK(!owners.current());
}
void guards_censors(){
 stage="invalidparent, ownerbudgetfences, transactionDPclass prefixes and oneoutputcap";const auto data=b::observations();const auto d=g::disjoint();const auto expected=g::finite(d,0,0,data);memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(),data);f::initialize(donor,owners,b::display(15),data);const rs_fold* inputs[]{&donor};rs_scaffold_part parts[4]{};b::parts(carrier,parts,4);request q{parts,4,0,2};rs_part_family_limits limits{};limits.kernel.tile_classes=1;
  const auto deny=[&](request bad,const rs_fold* const* sources,unsigned n=1){CHECK(run(carrier,sources,n,bad,b::display(),data,expected,limits,{},false).outcome==rs_scaffold_outcome::unavailable);};
  auto bad=q;bad.k=5;deny(bad,inputs);bad={nullptr,4,0,2,true,1,3,3};deny(bad,inputs);bad={nullptr,4,1,2,true,2,3,3};deny(bad,inputs);
  parts[1].partition=1;deny(q,inputs);parts[1].partition=0;parts[0].partition=2;bad=q;bad.k=1;deny(bad,inputs);parts[0].partition=0;
  bad={nullptr,4,0,2,true,0,0,3};deny(bad,inputs);bad={nullptr,4,0,2,true,0,4,3};deny(bad,inputs);deny(q,nullptr,1);
  for(unsigned which=0;which<3;++which){auto wrong=data;if(which==0)wrong.masks[0][0]=4;else if(which==1)wrong.reference[0]=1;else wrong.identity="foreign";rs_fold other{};f::initialize(other,owners,b::display(15),wrong);const rs_fold* sources[]{&other};deny(q,sources);}
  memory_budget adomain{64*f::mib},aquery{64*f::mib},aoutput{32*f::mib};for(unsigned alias=0;alias<5;++alias){rs_fold result{};rs_chart_fanout_metrics r{};error e{};rs_chart_fanout_trace trace{adomain};
   CHECK(invoke(carrier,inputs,1,q,result,{.memory=alias==1?&adomain:alias==3?&owners:alias==4?&aquery:&aoutput},adomain,alias==0?adomain:aquery,{},r,e,alias==2?&trace:nullptr)==rs_scaffold_outcome::unavailable);
   CHECK(!result.usable()&&!adomain.current()&&!aquery.current()&&!aoutput.current());}
  const auto full=run(carrier,inputs,1,q,b::display(),data,expected,limits);capacity tight{};tight.output=full.output_peak;run(carrier,inputs,1,q,b::display(),data,expected,limits,tight);
  for(unsigned which=0;which<4;++which){capacity c{};if(which==0)c.domain=0;else if(which==1)c.query=0;else if(which==2)c.output=0;else c.trace=0;CHECK(run(carrier,inputs,1,q,b::display(),data,expected,limits,c,false).outcome==rs_scaffold_outcome::unavailable);}
  auto cap=limits;cap.kernel.max_classes=1;CHECK(run(carrier,inputs,1,q,b::display(),data,expected,cap,{},false).outcome==rs_scaffold_outcome::unavailable);
  ogi::stop_source stop{};CHECK(stop.request_stop());cap=limits;cap.kernel.cancellation=stop.get_token();const auto stopped=run(carrier,inputs,1,q,b::display(),data,expected,cap,{},false);CHECK(stopped.outcome==rs_scaffold_outcome::unavailable&&stopped.r.cancelled);
  for(unsigned boundary=0;boundary<3;++boundary){uint64_t low{},high=full.r.work;unsigned iterations{};
   const auto reached=[&](const observed& x){return boundary==0?x.r.child_transactions>0:boundary==1?x.r.children_completed>0:x.r.classes_completed>2;};
   while(low+1<high){CHECK(++iterations<=64);++probes;const auto mid=low+(high-low)/2;cap=limits;cap.kernel.work.max_work=mid;const auto x=run(carrier,inputs,1,q,b::display(),data,expected,cap,{},false);CHECK(x.outcome!=rs_scaffold_outcome::complete);if(reached(x))high=mid;else low=mid;}
   cap=limits;cap.kernel.work.max_work=high;const auto x=run(carrier,inputs,1,q,b::display(),data,expected,cap,{},false);
   CHECK(x.outcome==rs_scaffold_outcome::retained_incomplete&&x.r.parent.completed&&x.r.parent.initial.bounds.completed&&!x.r.split_lower_bound_available&&!x.r.split_refuted);
   if(boundary==0)CHECK(x.r.child_transactions==1&&!x.r.dp_attempts&&!x.r.children_completed);
   else if(boundary==1)CHECK(x.r.children_completed==1&&x.row_count>=1&&x.rows[0].completed&&x.rows[0].lower_bound==13);
   else CHECK(x.r.children_completed==1&&x.r.classes_completed==3&&x.row_count==2&&x.rows[0].completed&&!x.rows[1].completed&&!x.rows[1].lower_bound_available);
  }
  capacity tracecap{};tracecap.trace=full.r.parent.trace_charge_bytes;const auto trace_case=run(carrier,inputs,1,q,b::display(),data,expected,limits,tracecap,false);trace_cap_complete=trace_case.outcome==rs_scaffold_outcome::complete;
  fprintf(stderr,"fanout_trace_capacity_case outcome=%u initial=%u parent=%u transactions=%llu dp=%llu completed=%llu\n",unsigned(trace_case.outcome),unsigned(trace_case.r.parent.initial.bounds.completed),unsigned(trace_case.r.parent.completed),
   (unsigned long long)trace_case.r.child_transactions,(unsigned long long)trace_case.r.dp_attempts,(unsigned long long)trace_case.r.children_completed);
 }CHECK(!owners.current());
}
void retirement(){
 stage="globalpoint and completedvaluerows surviveallsourcewrappers";const auto data=b::observations();memory_budget owners{64*f::mib},domain{64*f::mib},query{64*f::mib},output{32*f::mib},metadata{8*f::mib};{
  rs_fold result{};rs_chart_fanout_trace trace{metadata};{rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(15),data);f::initialize(donor,owners,b::display(),data);const rs_fold* inputs[]{&donor};rs_chart_fanout_metrics r{};error e{};
   CHECK(invoke(carrier,inputs,1,{nullptr,4,0,2,true,0,3,3},result,{.memory=&output},domain,query,{},r,e,&trace)==rs_scaffold_outcome::complete&&r.split_lower_bound==13&&r.global_upper_bound==14);
  }CHECK(trace.completed&&trace.children.size()==2&&trace.children[0].lower_bound==14&&trace.children[1].lower_bound==13);g::verified(result,b::display(15),data);trace.reset();
 }CHECK(!owners.current()&&!domain.current()&&!query.current()&&!output.current()&&!metadata.current());
}
}
int main(){tiny(false,storage_backend::chain);tiny(true,storage_backend::cdra);disjoint(false);disjoint(true);six();shapes();guards_censors();retirement();
 CHECK(calls==95+probes&&complete==63+trace_cap_complete&&calls==complete+retained+unavailable&&prefix_controls==121&&chart_controls==1&&p::fresh_scores==complete+retained+prefix_controls+chart_controls);
 printf("PASS fanout native calls=%llu C=%llu R=%llu U=%llu probes=%llu held_prefix=%llu held_chart=%llu external_scores=%llu\n",(unsigned long long)calls,(unsigned long long)complete,
  (unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)probes,(unsigned long long)prefix_controls,(unsigned long long)chart_controls,(unsigned long long)p::fresh_scores);
}
