#include "rs_chart_optimize_fixture.hpp"
using namespace ogi_phylo;
namespace {
namespace g=rs_chart_optimize_test;namespace p=rs_chart_prefix_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;
uint64_t calls{},complete{},retained{},unavailable{},probes{},fixed_calls{},controls{},proper_rows{},post_gain_rows{};const char* stage="start";
[[noreturn]]void fail(const char* x,int line){fprintf(stderr,"optimize native:%d %s stage=%s calls=%llu C=%llu R=%llu U=%llu probes=%llu external=%llu\n",line,x,stage,
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)probes,(unsigned long long)g::fresh_scores);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
struct request {const rs_scaffold_part* parts{};unsigned count{};bool band{};uint64_t minimum{3},maximum{3},prefixes{__UINT64_MAX__},witnesses{1};};
struct capacity {uint64_t domain{64*f::mib},query{64*f::mib},output{32*f::mib},trace{8*f::mib};};
struct observed {rs_chart_optimize_metrics r{};rs_scaffold_outcome outcome{};uint64_t output_peak{},trace_peak{},initial_trace_charge{},proper{},after_gain{},rows{},first_lower{},first_depth{};};
rs_scaffold_outcome invoke(const rs_fold& carrier,const rs_fold* const* sources,unsigned n,request q,rs_fold& result,load_options out,memory_budget& domain,memory_budget& query,
 rs_part_family_limits limits,rs_chart_optimize_metrics& r,error& e,rs_chart_optimize_trace* trace,bool probe=false){
 ++calls;if(probe)++probes;else ++fixed_calls;fprintf(stderr,"optimize_start call=%llu probe=%u prefixes=%llu witnesses=%llu\n",(unsigned long long)calls,unsigned(probe),(unsigned long long)q.prefixes,(unsigned long long)q.witnesses);fflush(stderr);
 const auto value=q.band?rs_part_family::chart_optimize(carrier,sources,n,rs_chart_band{q.minimum,q.maximum},result,out,domain,query,limits,q.prefixes,q.witnesses,r,e,trace):
  rs_part_family::chart_optimize(carrier,sources,n,q.parts,q.count,result,out,domain,query,limits,q.prefixes,q.witnesses,r,e,trace);
 if(value==rs_scaffold_outcome::complete)++complete;else if(value==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
 fprintf(stderr,"optimize_attempt call=%llu outcome=%u stop=%u initial=%u prefixes=%llu dp=%llu done=%llu gain=%llu witness=%llu score=%llu improvements=%llu lower=%llu upper=%llu work=%llu\n",(unsigned long long)calls,unsigned(value),unsigned(r.stop),unsigned(r.initial.bounds.completed),
  (unsigned long long)r.prefix_transactions,(unsigned long long)r.dp_attempts,(unsigned long long)r.bounds_completed,(unsigned long long)r.provisional_gains,(unsigned long long)r.witness_attempts,(unsigned long long)r.whole_score_attempts,(unsigned long long)r.improvements,(unsigned long long)r.lower_bound,(unsigned long long)r.upper_bound,(unsigned long long)r.work);return value;
}
void frozen(const rs_chart_metrics& a,const rs_chart_metrics& z){CHECK(a.work==z.work&&a.source_copy_bytes==z.source_copy_bytes&&a.bounds.lower_bound==z.bounds.lower_bound&&a.bounds.upper_bound==z.bounds.upper_bound&&
 a.bounds.fixed_total==z.bounds.fixed_total&&a.bounds.verification.score==z.bounds.verification.score&&a.bounds.verification.ua_score==z.bounds.verification.ua_score&&a.bounds.completed==z.bounds.completed&&a.bounds.classes==z.bounds.classes&&a.bounds.derivations==z.bounds.derivations);}
observed run(const rs_fold& carrier,const rs_fold* const* sources,unsigned n,request q,const f::tree& identity,const f::data& data,const g::finite* finite=nullptr,
 rs_part_family_limits limits={},capacity bytes={},storage_backend backend=storage_backend::chain,bool probe=false){
 memory_budget domain{bytes.domain},query{bytes.query},output{bytes.output},metadata{bytes.trace};observed answer{};
 {rs_fold result{};rs_chart_optimize_trace trace{metadata};error e{};answer.outcome=invoke(carrier,sources,n,q,result,{.memory=&output,.storage=backend},domain,query,limits,answer.r,e,&trace,probe);const auto& r=answer.r;
  answer.output_peak=output.peak();answer.trace_peak=metadata.peak();answer.initial_trace_charge=trace.initial.charge_bytes;
  CHECK(!domain.current()&&!query.current()&&!domain.scratch_current()&&!query.scratch_current());
  CHECK(r.outcome==answer.outcome&&r.work==r.initial.work+r.setup_work+r.control_work+r.restore_work+r.bound_work+r.witness_work&&r.work<=limits.kernel.work.max_work);
  CHECK(r.source_copy_bytes==r.initial.source_copy_bytes+r.extra_copy_bytes);
  CHECK(r.prefix_transactions<=q.prefixes&&r.dp_attempts<=r.prefix_transactions&&r.bounds_completed<=r.dp_attempts&&r.exact_leaves_completed<=r.bounds_completed&&r.pruned_prefixes<=r.bounds_completed);
  CHECK(r.witness_attempts<=q.witnesses&&r.emission_attempts<=r.witness_attempts&&r.emissions_completed<=r.emission_attempts&&r.whole_score_attempts<=r.emissions_completed&&r.whole_scores_completed<=r.whole_score_attempts&&r.improvements<=r.whole_scores_completed&&r.improved==bool(r.improvements));
  CHECK(r.verification_work<=r.initial.bounds.seed_work+r.witness_work&&!r.initial.bounds.selected_verification.completed&&!r.initial.bounds.selected_work);
  if(answer.outcome!=rs_scaffold_outcome::unavailable)CHECK(r.max_prefixes==q.prefixes&&r.max_extra_witnesses==q.witnesses);
  if(r.initial.bounds.completed)CHECK(r.seed_emission_attempts==1&&r.seed_emissions_completed==1&&r.seed_score_attempts==1&&r.seed_scores_completed==1);
  if(r.completed)CHECK(answer.outcome==rs_scaffold_outcome::complete&&r.status==rs_status::complete&&r.optimal&&r.lower_bound_available&&r.lower_bound==r.upper_bound&&
   (r.stop==rs_chart_optimize_stop::root_bound||r.stop==rs_chart_optimize_stop::exhausted)&&r.initial.bounds.completed);
  else CHECK(!r.optimal&&answer.outcome!=rs_scaffold_outcome::complete);
  if(!r.initial.bounds.completed)CHECK(!r.prefix_transactions&&!r.dp_attempts&&!r.witness_attempts);
  if(r.lower_bound_available&&!r.completed)CHECK(r.initial.bounds.lower_bound_available&&r.lower_bound==r.initial.bounds.lower_bound);
  if(!r.lower_bound_available)CHECK(!r.lower_bound);
  if(r.witness_verified){CHECK(answer.outcome!=rs_scaffold_outcome::unavailable&&result.usable()&&r.verification.completed&&r.verification.score==r.upper_bound);
   f::tree expected=identity;
   if(r.improved){CHECK(finite&&trace.selected.size()==finite->count);unsigned digits[6]{};uint64_t rank{};
    for(unsigned i=0;i<finite->count;++i){const auto& selected=trace.selected[i];CHECK(selected.ordinal==i);digits[i]=g::digit(*finite,i,selected.partition,selected.left,selected.right);rank=rank*finite->radix[i]+digits[i];}
    expected=g::whole(*finite,digits);CHECK(r.selected_derivation_available&&r.selected_derivation==rank&&!r.returned_identity);
   }else CHECK(r.returned_identity);
   const auto wanted=f::oracle(expected,data),seed=f::oracle(identity,data);CHECK(r.upper_bound==wanted.total&&r.verification.ua_score==wanted.ua&&r.initial.bounds.upper_bound==seed.total&&r.initial.bounds.verification.ua_score==seed.ua);
   const auto held=output.current(),peak=output.peak();g::verified(result,expected,data);CHECK(output.current()==held&&output.peak()==peak);
   if(finite&&r.completed){unsigned zero[6]{};const auto truth=g::prefix(*finite,0,zero,data);CHECK(r.upper_bound==truth.best_total&&r.initial.bounds.lower_bound==truth.lower);}
  }else CHECK(answer.outcome==rs_scaffold_outcome::unavailable&&!result.usable()&&!output.current());
  CHECK(trace.prefixes.size()==r.prefix_trace_rows&&trace.prefixes.size()<=r.prefix_transactions&&trace.completed==r.completed&&trace.selected.size()<=r.initial.bounds.part_count);
  uint64_t row_work{},restore{},bound{},tiles{},classes{},cells{},dp{},done{},pruned{},exact{};unsigned path[512][6]{};
  CHECK(trace.prefixes.size()<=512);answer.rows=trace.prefixes.size();
  for(unsigned i=0;i<trace.prefixes.size();++i){const auto& row=trace.prefixes[i];if(!i){answer.first_lower=row.lower_bound;answer.first_depth=row.depth;}CHECK(row.depth&&row.depth<=r.initial.bounds.part_count&&row.exact==(row.depth==r.initial.bounds.part_count)&&row.work==row.restore_work+row.bound_work);
   if(finite){CHECK(row.depth<=finite->count);if(row.parent_row!=__UINT64_MAX__){CHECK(row.parent_row<i&&trace.prefixes[row.parent_row].depth+1==row.depth);for(unsigned j=0;j<row.depth-1;++j)path[i][j]=path[row.parent_row][j];}else CHECK(row.depth==1);
    path[i][row.depth-1]=g::digit(*finite,unsigned(row.depth-1),row.partition,row.left,row.right);CHECK(row.ordinal==path[i][row.depth-1]);uint64_t rank{};for(unsigned j=0;j<row.depth;++j)rank=rank*finite->radix[j]+path[i][j];CHECK(row.prefix_ordinal_available&&row.prefix_ordinal==rank);
    if(row.completed){const auto want=g::prefix(*finite,unsigned(row.depth),path[i],data);CHECK(row.lower_bound_available&&row.lower_bound==want.lower&&row.classes_completed==r.initial.bounds.classes&&row.pruned==(row.lower_bound>=row.upper_bound));}
   }
   if(!row.completed)CHECK(!row.lower_bound_available&&!row.lower_bound&&!row.pruned);
   if(row.pruned&&row.depth<r.initial.bounds.part_count){++answer.proper;++proper_rows;}
   if(row.upper_bound<r.initial.bounds.upper_bound){++answer.after_gain;++post_gain_rows;}
   row_work+=row.work;restore+=row.restore_work;bound+=row.bound_work;tiles+=row.tiles;classes+=row.classes_completed;cells+=row.node_class_cells;dp+=row.dp_started;done+=row.completed;pruned+=row.pruned;exact+=row.completed&&row.exact;
  }
  CHECK(row_work<=r.restore_work+r.bound_work&&restore<=r.restore_work&&bound<=r.bound_work&&tiles<=r.bound_tiles&&classes<=r.bound_classes_completed&&cells<=r.bound_node_class_cells&&dp<=r.dp_attempts&&done<=r.bounds_completed);
  if(trace.prefixes.size()==r.prefix_transactions)CHECK(row_work==r.restore_work+r.bound_work&&restore==r.restore_work&&bound==r.bound_work&&tiles==r.bound_tiles&&classes==r.bound_classes_completed&&cells==r.bound_node_class_cells&&dp==r.dp_attempts&&done==r.bounds_completed&&pruned==r.pruned_prefixes&&exact==r.exact_leaves_completed);
  CHECK(r.trace_copy_bytes==trace.copy_bytes&&r.trace_capacity_bytes==trace.capacity_bytes&&r.trace_charge_bytes==trace.charge_bytes&&trace.charge_bytes==metadata.current()&&trace.copy_bytes==trace.initial.copy_bytes+trace.prefix_copy_bytes+trace.selected_copy_bytes);
  trace.reset();CHECK(!metadata.current());
 }CHECK(!domain.current()&&!query.current()&&!output.current()&&!metadata.current());return answer;
}
void held_controls(const rs_fold& carrier,const rs_fold* const* inputs,const f::data& data,const g::finite& d){
 rs_scaffold_part parts[4]{};unsigned zero[6]{};p::descriptors(carrier,d,0,zero,parts);
 for(unsigned kind=0;kind<3;++kind){memory_budget domain{64*f::mib},query{64*f::mib},output{32*f::mib};{
  rs_fold point{};error e{};++controls;fprintf(stderr,"held_chart_control_start=%llu kind=%u\n",(unsigned long long)controls,kind);fflush(stderr);
  if(!kind){rs_chart_metrics r{};CHECK(rs_part_family::chart_bounds(carrier,inputs,1,parts,4,point,{.memory=&output},domain,query,{},r,e)==rs_scaffold_outcome::complete&&r.bounds.lower_bound==12&&r.bounds.upper_bound==14);}
  else if(kind==1){parts[0].partition=1;rs_chart_prefix_metrics r{};CHECK(rs_part_family::chart_prefix_bounds(carrier,inputs,1,parts,4,1,point,{.memory=&output},domain,query,{},r,e)==rs_scaffold_outcome::complete&&r.prefix_lower_bound_available&&r.prefix_lower_bound==13&&r.global_upper_bound==14);parts[0].partition=0;}
  else {rs_chart_fanout_metrics r{};CHECK(rs_part_family::chart_prefix_fanout(carrier,inputs,1,parts,4,0,2,point,{.memory=&output},domain,query,{},r,e)==rs_scaffold_outcome::complete&&r.split_lower_bound_available&&r.split_lower_bound==13&&r.parent.initial.bounds.lower_bound==12&&r.global_upper_bound==14);}
  g::verified(point,b::display(15),data);fprintf(stderr,"held_chart_control_done=%llu\n",(unsigned long long)controls);
 }CHECK(!domain.current()&&!query.current()&&!output.current());}
}
void disjoint(bool swapped,storage_backend backend){
 stage="literal weighted16 wholes and all proper prefix minima, pending lastgain and firstTOTAL";const auto data=b::observations();const auto identity=b::display(swapped?15:0);const auto d=g::disjoint(swapped);memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,identity,data,backend);f::initialize(donor,owners,b::display(swapped?0:15),data,backend,true);const rs_fold* inputs[]{&donor};const auto source_charge=owners.current();rs_scaffold_part parts[4]{};unsigned zero[6]{};p::descriptors(carrier,d,0,zero,parts);request q{parts,4};rs_part_family_limits limits{};limits.kernel.tile_classes=1;
  const auto full=run(carrier,inputs,1,q,identity,data,&d,limits,{},backend);CHECK(full.outcome==rs_scaffold_outcome::complete&&full.r.stop==rs_chart_optimize_stop::exhausted&&full.r.initial.bounds.lower_bound==12&&full.r.upper_bound==13&&full.proper);
  CHECK(full.r.prefix_transactions==(swapped?8u:2u)&&full.r.identity_skipped==0&&full.r.witness_attempts==unsigned(swapped)&&full.r.whole_scores_completed==unsigned(swapped)&&full.r.improvements==unsigned(swapped));
  if(swapped){held_controls(carrier,inputs,data,d);CHECK(full.r.selected_derivation==15&&full.r.pruned_prefixes==4&&full.r.exact_leaves_completed==2&&full.r.verification.ua_score==1);
   q.witnesses=0;const auto pending=run(carrier,inputs,1,q,identity,data,&d,limits,{},backend);CHECK(pending.outcome==rs_scaffold_outcome::retained_incomplete&&pending.r.stop==rs_chart_optimize_stop::witness_limit&&pending.r.upper_bound==14&&pending.r.lower_bound==12&&pending.r.prefix_transactions==8&&pending.r.provisional_gains==1&&!pending.r.witness_attempts&&pending.r.bounds_completed==8);frozen(full.r.initial,pending.r.initial);
   q.witnesses=1;q.prefixes=0;const auto root=run(carrier,inputs,1,q,identity,data,&d,limits);CHECK(root.r.stop==rs_chart_optimize_stop::prefix_limit&&!root.r.prefix_transactions&&root.r.upper_bound==14&&root.r.lower_bound==12);frozen(full.r.initial,root.r.initial);
   q.prefixes=7;const auto last=run(carrier,inputs,1,q,identity,data,&d,limits);CHECK(last.r.stop==rs_chart_optimize_stop::prefix_limit&&last.r.prefix_transactions==7&&!last.r.witness_attempts&&last.r.upper_bound==14);frozen(full.r.initial,last.r.initial);
   q.prefixes=8;limits.kernel.tile_classes=3;const auto exact=run(carrier,inputs,1,q,identity,data,&d,limits);CHECK(exact.r.completed&&exact.r.upper_bound==13&&exact.r.selected_derivation==15);
  }
  CHECK(owners.current()==source_charge);f::exact(carrier,identity,data);f::exact(donor,b::display(swapped?0:15),data);
 }CHECK(!owners.current());
}
void nested(){
 stage="rawalias N6 originaldomain survives gain, nonbinary LEFT/RIGHT radices and coarseN2";const auto data=b::observations();memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(15),data);f::initialize(donor,owners,b::display(),data,storage_backend::chain,true);const rs_fold* inputs[]{&donor};
  constexpr bool orders[]{false,true};for(bool preorder:orders){auto d=p::six(preorder);d.swapped=true;unsigned zero[6]{};rs_scaffold_part parts[6]{};p::descriptors(carrier,d,0,zero,parts);request q{parts,6};const auto x=run(carrier,inputs,1,q,b::display(15),data,&d);
   CHECK(x.r.completed&&x.r.initial.bounds.derivations==256&&x.r.initial.bounds.count_available&&!x.r.initial.unique_whole_count_available&&x.r.upper_bound==13&&x.r.selected_derivation==(preorder?51u:15u)&&x.r.improvements==1&&x.proper&&x.after_gain);
   q.band=true;q.minimum=3;q.maximum=6;if(preorder){const auto same=run(carrier,inputs,1,q,b::display(15),data,&d);CHECK(same.r.completed&&same.r.selected_derivation==51&&same.r.prefix_transactions==22);}
  }
  const auto d=g::coarse(true);unsigned zero[6]{};rs_scaffold_part parts[2]{};p::descriptors(carrier,d,0,zero,parts);const auto x=run(carrier,inputs,1,{parts,2},b::display(15),data,&d);CHECK(x.r.completed&&x.r.initial.bounds.derivations==16&&x.r.selected_derivation==15&&x.r.upper_bound==13&&x.r.prefix_transactions==8&&x.proper);
 }CHECK(!owners.current());
}
void tiny(){
 stage="nested raw4 correlated carries root equality after strict wholeverified gain";const auto data=f::tiny_data();memory_budget owners{64*f::mib};{
  constexpr bool swaps[]{false,true};for(bool swapped:swaps){rs_fold carrier{},donor{};const auto identity=f::tiny(swapped,!swapped);f::initialize(carrier,owners,identity,data);f::initialize(donor,owners,f::tiny(!swapped,swapped),data);const rs_fold* inputs[]{&donor};
   constexpr bool orders[]{false,true};for(bool child_first:orders){const auto d=p::tiny(swapped,child_first);unsigned zero[6]{};rs_scaffold_part parts[2]{};p::descriptors(carrier,d,0,zero,parts);const auto x=run(carrier,inputs,1,{parts,2},identity,data,&d);CHECK(x.r.completed&&x.r.stop==rs_chart_optimize_stop::root_bound&&x.r.initial.bounds.derivations==4&&x.r.initial.bounds.lower_bound==3&&x.r.upper_bound==3&&x.r.verification.ua_score==0&&x.r.improvements==1&&x.r.whole_scores_completed==1);
    if(!swapped&&!child_first)CHECK(x.r.prefix_transactions==2&&x.r.identity_skipped==1&&x.r.selected_derivation==1);
   }
  }
 }CHECK(!owners.current());
}
void roots_and_overflow(){
 stage="root proof avoids optional calls, firstTOTAL preserves worseUA, N0/N1/depth3/N65";memory_budget owners{128*f::mib};{
  auto data=f::all_a(12);for(unsigned site=0;site<3;++site){data.reference[site]=1;data.masks[0][site]=data.masks[1][site]=2;}
  CHECK(f::oracle(b::comb(),data).total==6&&f::oracle(b::comb(),data).ua==3&&f::oracle(b::comb(1),data).total==6&&!f::oracle(b::comb(1),data).ua);
  rs_fold carrier{},donor{};f::initialize(carrier,owners,b::comb(),data);f::initialize(donor,owners,b::comb(1),data);const rs_fold* inputs[]{&donor};const auto x=run(carrier,inputs,1,{nullptr,4,true,3,3,0,0},b::comb(),data);CHECK(x.r.stop==rs_chart_optimize_stop::root_bound&&x.r.upper_bound==6&&x.r.verification.ua_score==3&&!x.r.prefix_transactions&&!x.r.witness_attempts&&!x.r.improved);
 }CHECK(!owners.current());
 {const auto data=f::tiny_data();rs_fold carrier{},donor{};f::initialize(carrier,owners,f::tiny(),data);f::initialize(donor,owners,f::tiny(true,false),data);const rs_fold* inputs[]{&donor};
  const auto zero=run(carrier,inputs,1,{nullptr,0,true,99,99,0,0},f::tiny(),data);CHECK(zero.r.completed&&zero.r.initial.bounds.part_count==0&&zero.r.initial.bounds.derivations==1&&!zero.r.prefix_transactions);
  auto d=p::tiny();d.count=1;d.logical[0]=1;rs_scaffold_part part{f::cut(carrier,0,3),0,0,0};const auto one=run(carrier,inputs,1,{&part,1},f::tiny(),data,&d);CHECK(one.r.completed&&one.r.upper_bound==3&&one.r.initial.bounds.part_count==1);
 }CHECK(!owners.current());
 {const auto data=f::all_a(9);rs_fold carrier{},donor{};f::initialize(carrier,owners,f::forest(),data);f::initialize(donor,owners,f::forest(true),data);const rs_fold* inputs[]{&donor};const auto x=run(carrier,inputs,1,{nullptr,4,true,3,5,0,0},f::forest(),data);CHECK(x.r.completed&&x.r.initial.max_depth==3&&x.r.initial.bounds.part_count==4&&!x.r.prefix_transactions&&!x.r.witness_attempts);
 }CHECK(!owners.current());
 {const auto data=f::all_a(68);rs_fold carrier{},donor{};f::initialize(carrier,owners,f::chain(),data);f::initialize(donor,owners,f::chain(true),data);const rs_fold* inputs[]{&donor};const auto x=run(carrier,inputs,1,{nullptr,65,true,3,67,0,0},f::chain(),data);CHECK(x.r.completed&&x.r.initial.bounds.part_count==65&&x.r.initial.max_depth==65&&!x.r.initial.bounds.count_available&&!x.r.prefix_transactions&&!x.r.witness_attempts&&(!x.r.selected_derivation_available||x.r.selected_derivation==0));
 }CHECK(!owners.current());
 {const auto data=b::observations(65);const auto identity=b::display(0,65,false,true);const auto alternative=b::display(0,65);CHECK(f::oracle(identity,data).total==197&&f::oracle(identity,data).ua==2&&f::oracle(alternative,data).total==196&&f::oracle(alternative,data).ua==1);
  rs_fold carrier{},donor{};f::initialize(carrier,owners,identity,data);f::initialize(donor,owners,alternative,data);const rs_fold* inputs[]{&donor};const auto x=run(carrier,inputs,1,{nullptr,65,true,3,3,1,0},identity,data);CHECK(x.outcome==rs_scaffold_outcome::retained_incomplete&&x.r.stop==rs_chart_optimize_stop::prefix_limit&&x.r.initial.bounds.part_count==65&&!x.r.initial.bounds.count_available&&x.r.initial.bounds.lower_bound==195&&x.r.lower_bound==195&&x.r.upper_bound==197&&x.r.prefix_transactions==1&&x.r.pruned_prefixes==1&&x.proper==1&&x.rows==1&&x.first_lower==197&&x.first_depth==1&&!x.r.identity_skipped&&!x.r.witness_attempts);
 }CHECK(!owners.current());
}
void guards_censors(){
 stage="geometry/observations/aliases, wholeoverlap and actual startedphase workcensors";const auto data=b::observations();const auto identity=b::display(15);const auto d=g::disjoint(true);memory_budget owners{64*f::mib};{
  rs_fold carrier{},donor{};f::initialize(carrier,owners,identity,data);f::initialize(donor,owners,b::display(),data);const rs_fold* inputs[]{&donor};rs_scaffold_part parts[4]{};unsigned zero[6]{};p::descriptors(carrier,d,0,zero,parts);request q{parts,4};rs_part_family_limits limits{};limits.kernel.tile_classes=1;
  const auto deny=[&](const rs_fold* const* sources,unsigned n,request bad){CHECK(run(carrier,sources,n,bad,identity,data,&d,limits).outcome==rs_scaffold_outcome::unavailable);};
  parts[0].partition=1;deny(inputs,1,q);parts[0].partition=0;parts[1].cut=parts[0].cut;deny(inputs,1,q);p::descriptors(carrier,d,0,zero,parts);parts[0].cut=carrier.root();deny(inputs,1,q);p::descriptors(carrier,d,0,zero,parts);deny(nullptr,1,q);
  request bad=q;bad.band=true;bad.minimum=0;deny(inputs,1,bad);bad.minimum=4;bad.maximum=3;deny(inputs,1,bad);
  for(unsigned which=0;which<3;++which){auto wrong=data;if(which==0)wrong.masks[0][0]=4;else if(which==1)wrong.reference[0]=1;else wrong.identity="foreign";rs_fold other{};f::initialize(other,owners,b::display(),wrong);const rs_fold* sources[]{&other};deny(sources,1,q);}
  memory_budget adomain{64*f::mib},aquery{64*f::mib},aoutput{32*f::mib};for(unsigned alias=0;alias<5;++alias){rs_fold result{};rs_chart_optimize_metrics r{};error e{};rs_chart_optimize_trace trace{adomain};CHECK(invoke(carrier,inputs,1,q,result,{.memory=alias==1?&adomain:alias==3?&owners:alias==4?&aquery:&aoutput},adomain,alias==0?adomain:aquery,{},r,e,alias==2?&trace:nullptr)==rs_scaffold_outcome::unavailable&&!result.usable()&&!adomain.current()&&!aquery.current()&&!aoutput.current());}
  for(unsigned which=0;which<4;++which){capacity c{};if(which==0)c.domain=0;else if(which==1)c.query=0;else if(which==2)c.output=0;else c.trace=0;CHECK(run(carrier,inputs,1,q,identity,data,&d,limits,c).outcome==rs_scaffold_outcome::unavailable);}
  auto cap=limits;cap.kernel.max_classes=1;CHECK(run(carrier,inputs,1,q,identity,data,&d,cap).outcome==rs_scaffold_outcome::unavailable);
  ogi::stop_source stop{};CHECK(stop.request_stop());cap=limits;cap.kernel.cancellation=stop.get_token();const auto stopped=run(carrier,inputs,1,q,identity,data,&d,cap);CHECK(stopped.outcome==rs_scaffold_outcome::unavailable&&stopped.r.cancelled);
  const auto full=run(carrier,inputs,1,q,identity,data,&d,limits);request seed=q;seed.prefixes=0;const auto seedonly=run(carrier,inputs,1,seed,identity,data,&d,limits);capacity overlap{};overlap.output=seedonly.output_peak;CHECK(full.output_peak>overlap.output);
  const auto held=run(carrier,inputs,1,q,identity,data,&d,limits,overlap);CHECK(held.outcome==rs_scaffold_outcome::retained_incomplete&&held.r.stop==rs_chart_optimize_stop::resource_limit&&held.r.upper_bound==14&&held.r.lower_bound==12&&!held.r.improvements);frozen(full.r.initial,held.r.initial);
  capacity tracecap{};tracecap.trace=seedonly.initial_trace_charge;const auto trace_case=run(carrier,inputs,1,q,identity,data,&d,limits,tracecap);CHECK(!trace_case.r.improved&&trace_case.outcome!=rs_scaffold_outcome::complete);
  for(unsigned boundary=0;boundary<3;++boundary){uint64_t low{},high=full.r.work;unsigned iterations{};const auto reached=[&](const observed& x){return boundary==0?x.r.prefix_transactions>0:boundary==1?x.r.bound_classes_completed>0:x.r.witness_attempts>0;};
   while(low+1<high){CHECK(++iterations<=64);const auto mid=low+(high-low)/2;cap=limits;cap.kernel.work.max_work=mid;const auto x=run(carrier,inputs,1,q,identity,data,&d,cap,{},storage_backend::chain,true);CHECK(x.outcome!=rs_scaffold_outcome::complete);if(reached(x))high=mid;else low=mid;}
   cap=limits;cap.kernel.work.max_work=high;const auto x=run(carrier,inputs,1,q,identity,data,&d,cap);CHECK(x.outcome==rs_scaffold_outcome::retained_incomplete&&x.r.stop==rs_chart_optimize_stop::resource_limit&&!x.r.improved);frozen(full.r.initial,x.r.initial);
   if(boundary==0)CHECK(x.r.prefix_transactions==1&&!x.r.dp_attempts&&!x.r.bounds_completed);
   else if(boundary==1)CHECK(x.r.bound_classes_completed==1&&!x.r.bounds_completed&&x.r.lower_bound_available&&x.r.lower_bound==12);
   else CHECK(x.r.provisional_gains==1&&x.r.witness_attempts==1&&!x.r.whole_scores_completed&&x.r.upper_bound==14);
  }
 }CHECK(!owners.current());
}
void retirement(){
 stage="owned gain and trace survive every sourcewrapper retirement";const auto data=b::observations();const auto d=g::disjoint(true);memory_budget owners{64*f::mib},domain{64*f::mib},query{64*f::mib},output{32*f::mib},metadata{8*f::mib};{
  rs_fold point{};rs_chart_optimize_trace trace{metadata};{rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(15),data);f::initialize(donor,owners,b::display(),data);const rs_fold* inputs[]{&donor};rs_scaffold_part parts[4]{};unsigned zero[6]{};p::descriptors(carrier,d,0,zero,parts);rs_chart_optimize_metrics r{};error e{};CHECK(invoke(carrier,inputs,1,{parts,4},point,{.memory=&output},domain,query,{},r,e,&trace)==rs_scaffold_outcome::complete&&r.upper_bound==13&&r.improvements==1);}
  // The live point pins original observations until its own destruction.
  CHECK(owners.current()>0&&trace.completed&&trace.selected.size()==4&&trace.prefixes.size()==8);g::verified(point,b::display(),data);trace.reset();
 }CHECK(!owners.current()&&!domain.current()&&!query.current()&&!output.current()&&!metadata.current());
}
}
int main(){disjoint(false,storage_backend::chain);disjoint(true,storage_backend::cdra);nested();tiny();roots_and_overflow();guards_censors();retirement();
 CHECK(fixed_calls==48&&controls==3&&calls==fixed_calls+probes&&calls==complete+retained+unavailable&&g::fresh_scores==complete+retained+controls&&proper_rows&&post_gain_rows);
 printf("PASS optimize native calls=%llu fixed=%llu C=%llu R=%llu U=%llu probes=%llu held_controls=%llu proper=%llu postgain=%llu external_scores=%llu\n",(unsigned long long)calls,(unsigned long long)fixed_calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)probes,(unsigned long long)controls,(unsigned long long)proper_rows,(unsigned long long)post_gain_rows,(unsigned long long)g::fresh_scores);
}
