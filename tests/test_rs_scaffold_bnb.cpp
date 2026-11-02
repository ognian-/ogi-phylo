#include "rs_scaffold_bnb_fixture.hpp"

using namespace ogi_phylo;
namespace {
namespace b=rs_scaffold_bnb_test;namespace f=rs_scaffold_test;
uint64_t calls{},complete{},retained{},unavailable{};const char* stage="start";
[[noreturn]]void failed(const char* text,int line){fprintf(stderr,"scaffold BnB:%d %s stage=%s calls=%llu complete=%llu retained=%llu unavailable=%llu\n",line,text,stage,
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct bytes{uint64_t domain{32*f::mib},query{32*f::mib},output{32*f::mib},trace{8*f::mib};};
struct observed{rs_scaffold_outcome outcome{};rs_scaffold_optimize_metrics r{};uint64_t query_peak{},output_peak{};};
rs_scaffold_outcome invoke(const rs_fold& carrier,const rs_fold* const* donors,uint64_t sources,const rs_scaffold_part* parts,unsigned count,
 rs_fold& result,const load_options& output,memory_budget& domain,memory_budget& query,rs_part_family_limits limits,uint64_t extra,
 rs_scaffold_search_mode mode,rs_scaffold_optimize_metrics& r,error& e,rs_scaffold_trace* trace=nullptr,bool legacy=false){
 ++calls;fprintf(stderr,"bnb_attempt call=%llu\n",(unsigned long long)calls);
 const auto status=legacy?rs_part_family::scaffold_optimize(carrier,donors,sources,parts,count,result,output,domain,query,limits,extra,r,e,trace):
 rs_part_family::scaffold_optimize(carrier,donors,sources,parts,count,result,output,domain,query,limits,extra,mode,r,e,trace);
 if(status==rs_scaffold_outcome::complete)++complete;else if(status==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
 fprintf(stderr,"bnb_prefix call=%llu outcome=%u stop=%u work=%llu profile_ready=%u messages=%llu bounds=%llu bound_classes=%llu leaves=%llu leaf_classes=%llu visited=%llu covered=%llu tx=%llu scores=%llu\n",
 (unsigned long long)calls,unsigned(status),unsigned(r.stop),(unsigned long long)r.work,unsigned(r.profile_ready),(unsigned long long)r.profile_messages_written,
 (unsigned long long)r.bounds_completed,(unsigned long long)r.bound_classes_completed,(unsigned long long)r.fixed_completed,(unsigned long long)r.fixed_classes_completed,
 (unsigned long long)r.visited_derivations,(unsigned long long)r.prefix_pruned_derivations,(unsigned long long)r.witness_attempts,(unsigned long long)r.whole_score_attempts);return status;
}
void accounting(const rs_scaffold_optimize_metrics& r,rs_part_family_limits limits,uint64_t extra){
 CHECK(r.work<=limits.kernel.work.max_work&&r.work==r.initial.work+r.setup_work+r.control_work+r.fixed_work+r.witness_work+r.profile_work+r.bound_work);
 CHECK(r.verification_work<=r.initial.seed_work+r.initial.selected_work+r.witness_work&&r.max_extra_witnesses==extra&&r.witness_attempts<=extra);
 CHECK(r.whole_scores_completed<=r.whole_score_attempts&&r.whole_score_attempts<=r.emissions_completed&&r.emissions_completed<=r.emission_attempts&&r.emission_attempts<=r.witness_attempts&&r.improvements<=r.whole_scores_completed);
 CHECK(r.fixed_completed<=r.fixed_attempts&&r.bounds_completed<=r.bounds_attempted);
 if(!r.lower_bound_available)CHECK(!r.lower_bound);
 if(r.witness_verified)CHECK(r.verification.completed&&r.verification.score==r.upper_bound&&r.seed_scores_completed==1);else CHECK(!r.verification.completed&&!r.upper_bound);
 if(r.completed)CHECK(r.initial.completed&&r.optimal&&r.lower_bound_available&&r.witness_verified&&r.lower_bound==r.upper_bound);
 else CHECK(!r.optimal);
 if(r.profile_ready)CHECK(r.profile_rows==r.profile_options*r.initial.classes&&r.profile_messages_written==r.profile_rows&&r.profile_classes_completed==r.initial.classes&&
   r.profile_payload_bytes&&r.profile_capacity_bytes>=r.profile_payload_bytes&&r.profile_charge_bytes>=r.profile_capacity_bytes&&r.profile_work&&r.profile_node_class_cells&&r.profile_copy_bytes);
}
void no_cache(const rs_scaffold_optimize_metrics& r){
 CHECK(!r.profile_ready&&!r.profile_options&&!r.profile_rows&&!r.profile_payload_bytes&&!r.profile_capacity_bytes&&!r.profile_charge_bytes&&!r.profile_work&&!r.profile_tiles&&
 !r.profile_classes_completed&&!r.profile_node_class_cells&&!r.profile_messages_written&&!r.profile_reads&&!r.profile_copy_bytes&&!r.bound_work&&!r.bounds_attempted&&!r.bounds_completed&&
 !r.pruned_prefixes&&!r.prefix_pruned_derivations&&!r.prefix_trace_rows&&!r.prefix_trace_copy_bytes);
}
observed run(const rs_fold& carrier,const rs_fold* const* donors,uint64_t sources,const b::model& truth,uint64_t extra,
 rs_scaffold_search_mode mode=rs_scaffold_search_mode::prefix_bnb,rs_part_family_limits limits={},bytes allowance={},bool endpoint=true,
 storage_backend backend=storage_backend::chain,bool tracing=true,bool legacy=false){
 memory_budget domain{allowance.domain},query{allowance.query},output{allowance.output},metadata{allowance.trace};observed out{};
 {rs_fold result{};rs_scaffold_trace trace{metadata};rs_scaffold_part ports[4]{};b::parts(carrier,ports,truth.domain.ports==2);error e{};
  out.outcome=invoke(carrier,donors,sources,ports,truth.domain.ports,result,{.memory=&output,.storage=backend},domain,query,limits,extra,mode,out.r,e,tracing?&trace:nullptr,legacy);
  const auto& r=out.r;accounting(r,limits,extra);out.query_peak=query.peak();out.output_peak=output.peak();CHECK(!domain.current()&&!query.current());
  if(r.witness_verified){CHECK(r.selected_derivation_available&&r.selected_derivation<16);const auto& selected=truth.domain.rows[r.selected_derivation];
   f::verified(result,f::display(selected.bits),f::observations(),selected.total,selected.weighted_ua);CHECK(r.upper_bound==selected.total&&r.verification.ua_score==selected.weighted_ua);
  }else CHECK(out.outcome==rs_scaffold_outcome::unavailable&&!result.usable()&&!output.current());
  if(endpoint){const bool prefix=mode==rs_scaffold_search_mode::prefix_bnb&&!legacy;
   CHECK(r.mode==(prefix?rs_scaffold_search_mode::prefix_bnb:rs_scaffold_search_mode::exhaustive)&&r.prefix_requested==prefix&&r.initial.completed&&r.initial.lower_bound==12&&
    r.initial.upper_bound==truth.domain.rows[0].total&&r.initial.fixed_total==truth.domain.rows[0].total&&r.initial.derivations==16&&r.initial.classes==2&&r.initial.sites==3&&r.initial.logical_leaves==12&&
    r.seed_emission_attempts==1&&r.seed_emissions_completed==1&&r.seed_score_attempts==1&&r.seed_scores_completed==1);
   CHECK(out.outcome==(truth.completed?rs_scaffold_outcome::complete:rs_scaffold_outcome::retained_incomplete)&&r.completed==truth.completed&&r.optimal==truth.completed&&
    r.stop==(truth.pending?rs_scaffold_optimize_stop::witness_limit:rs_scaffold_optimize_stop::exhausted)&&r.upper_bound==truth.upper&&r.lower_bound==(truth.completed?truth.upper:12)&&
    r.selected_derivation==truth.selected&&r.returned_identity==(truth.selected==0)&&r.provisional_gains==truth.gains&&r.witness_attempts==truth.witnesses&&
    r.emission_attempts==truth.witnesses&&r.emissions_completed==truth.witnesses&&r.whole_score_attempts==truth.witnesses&&r.whole_scores_completed==truth.witnesses&&r.improvements==truth.witnesses);
   if(prefix){const auto tiles=(2+limits.kernel.tile_classes-1)/limits.kernel.tile_classes;
    CHECK(r.profile_ready&&r.profile_options==(truth.domain.ports==4?16u:8u)&&r.profile_tiles==tiles&&r.profile_reads&&r.bounds_attempted==truth.bounds&&r.bounds_completed==truth.bounds&&
     r.bound_tiles==truth.bounds*tiles&&r.bound_classes_completed==truth.bounds*2&&r.fixed_attempts==truth.fixed&&r.fixed_completed==truth.fixed&&r.fixed_classes_completed==truth.fixed*2&&
     r.fixed_tiles==truth.fixed*tiles&&r.pruned_prefixes==truth.pruned&&r.prefix_pruned_count_available&&r.prefix_pruned_derivations==b::population(truth.covered)&&
     r.visited_count_available&&r.visited_derivations==b::population(truth.visited)&&!r.root_pruned_derivations);
    CHECK(r.visited_derivations+r.prefix_pruned_derivations+r.root_pruned_derivations==16);
    if(tracing){b::trace(trace,truth);CHECK(r.prefix_trace_rows==trace.prefixes.size());unsigned depth{};for(const auto& row:trace.prefixes)if(row.depth>depth)depth=unsigned(row.depth);CHECK(r.max_prefix_depth==depth);}
    else CHECK(!r.prefix_trace_rows);
   }else{no_cache(r);CHECK(r.fixed_attempts==15&&r.fixed_completed==15&&r.visited_derivations==16&&trace.prefixes.empty());}
  }else if(tracing&&r.witness_verified&&r.returned_identity){b::trace(trace,truth,false);}
  if(tracing){CHECK(r.trace_charge_bytes==trace.charge_bytes&&r.trace_capacity_bytes==trace.capacity_bytes);trace.reset();}CHECK(!metadata.current());
 }CHECK(!domain.current()&&!query.current()&&!output.current()&&!metadata.current());return out;
}
void main_cases(storage_backend backend,unsigned tile){
 stage="full16 whole-prefix vectors, genuine proper pruning, first TOTAL and exhaustive controls";
 memory_budget source{64*f::mib};{rs_fold low{},high{};const auto d=f::observations();f::initialize(low,source,f::display(),d,backend);f::initialize(high,source,f::display(15,4,true),d,backend,true);
  const rs_fold* to_low[]{&low},*to_high[]{&high};const b::model gain{true,false,1},pending{true,false,0},first{false,false,0};rs_part_family_limits limits{};limits.kernel.tile_classes=tile;
  const auto better=run(high,to_low,1,gain,1,rs_scaffold_search_mode::prefix_bnb,limits,{},true,backend);
  run(high,to_low,1,pending,0,rs_scaffold_search_mode::prefix_bnb,limits,{},true,backend);const auto pruned=run(low,to_high,1,first,0,rs_scaffold_search_mode::prefix_bnb,limits,{},true,backend);
  const auto exhaustive=run(high,to_low,1,gain,1,rs_scaffold_search_mode::exhaustive,limits,{},true,backend);
  const auto held=run(high,to_low,1,gain,1,rs_scaffold_search_mode::exhaustive,limits,{},true,backend,true,true);
  CHECK(held.r.work==exhaustive.r.work&&held.r.initial.work==exhaustive.r.initial.work&&better.r.fixed_completed<exhaustive.r.fixed_completed&&pruned.r.fixed_completed<15);
  if(backend==storage_backend::chain){const rs_fold* duplicate[]{&low,&low};run(high,duplicate,2,gain,1,rs_scaffold_search_mode::prefix_bnb,limits);
   run(high,to_low,1,gain,1,rs_scaffold_search_mode::prefix_bnb,limits,{},true,backend,false);
   const b::model coarse_gain{true,true,1},coarse_pending{true,true,0},coarse_first{false,true,0};
   run(high,to_low,1,coarse_gain,1,rs_scaffold_search_mode::prefix_bnb,limits);run(high,to_low,1,coarse_pending,0,rs_scaffold_search_mode::prefix_bnb,limits);run(low,to_high,1,coarse_first,0,rs_scaffold_search_mode::prefix_bnb,limits);}
 }CHECK(!source.current());
}
void root_cases(){
 stage="N0/N1/N5/N65 root proof skips profile/prefix allocations and overflowing product authority";
 constexpr unsigned counts[]{0,1,5,65};
 for(const auto count:counts){const auto physical=count<4?4:count;const auto d=f::observations(physical,true);const auto tree=f::display(0,physical);
  memory_budget source{64*f::mib},domain{32*f::mib},query{32*f::mib},output{32*f::mib},descriptors{f::mib},metadata{f::mib};{
   rs_fold carrier{},donor{},result{};f::initialize(carrier,source,tree,d);f::initialize(donor,source,f::display(0,physical,true,true),d);const rs_fold* inputs[]{&donor};
   buffer<rs_scaffold_part> ports{descriptors};error e{};CHECK(ports.resize(count,e));for(unsigned i=0;i<count;++i)ports[i]={f::cut(carrier,3*i),0,0,0};
   rs_scaffold_optimize_metrics r{};rs_scaffold_trace trace{metadata};CHECK(invoke(carrier,inputs,1,ports.data(),count,result,{.memory=&output},domain,query,{},0,rs_scaffold_search_mode::prefix_bnb,r,e,&trace)==rs_scaffold_outcome::complete);
   accounting(r,{},0);no_cache(r);f::verified(result,tree,d,0,0);CHECK(r.prefix_requested&&r.stop==rs_scaffold_optimize_stop::root_bound&&r.completed&&r.optimal&&r.returned_identity&&
    r.initial.completed&&!r.fixed_attempts&&!r.witness_attempts&&!r.whole_score_attempts&&r.seed_scores_completed==1&&r.visited_derivations==1&&r.selected_derivation_available&&!r.selected_derivation&&trace.prefixes.empty());
   if(count==65)CHECK(!r.initial.count_available&&!r.root_pruned_count_available&&!r.root_pruned_derivations);else CHECK(r.initial.count_available&&r.root_pruned_count_available&&r.root_pruned_derivations==r.initial.derivations-1);
   trace.reset();CHECK(!domain.current()&&!query.current()&&!metadata.current());
  }CHECK(!source.current()&&!domain.current()&&!query.current()&&!output.current()&&!descriptors.current()&&!metadata.current());}
}
void guards(){
 stage="unknown mode, malformed selectors/geometry/observations and source-domain-query-output-trace aliases";
 memory_budget source{64*f::mib};{const auto d=f::observations();rs_fold carrier{},donor{};f::initialize(carrier,source,f::display(15),d);f::initialize(donor,source,f::display(),d);const rs_fold* inputs[]{&donor};
  rs_scaffold_part parts[4]{};b::parts(carrier,parts);
  const auto reject=[&](rs_scaffold_search_mode mode,const rs_fold* const* sources,const rs_scaffold_part* selected){memory_budget domain{32*f::mib},query{32*f::mib},output{32*f::mib};{
   rs_fold result{};rs_scaffold_optimize_metrics r{};error e{};CHECK(invoke(carrier,sources,1,selected,4,result,{.memory=&output},domain,query,{},1,mode,r,e)==rs_scaffold_outcome::unavailable&&!result.usable()&&!r.witness_verified&&!r.seed_score_attempts);
  }CHECK(!domain.current()&&!query.current()&&!output.current());};
  reject(static_cast<rs_scaffold_search_mode>(255),inputs,parts);parts[0].partition=1;reject(rs_scaffold_search_mode::prefix_bnb,inputs,parts);parts[0].partition=0;
  const auto saved=parts[0];parts[0].cut=carrier.root();reject(rs_scaffold_search_mode::prefix_bnb,inputs,parts);parts[0]=saved;parts[1]=parts[0];reject(rs_scaffold_search_mode::prefix_bnb,inputs,parts);b::parts(carrier,parts);
  parts[1].cut=f::cut(carrier,1,2);reject(rs_scaffold_search_mode::prefix_bnb,inputs,parts);b::parts(carrier,parts);reject(rs_scaffold_search_mode::prefix_bnb,nullptr,parts);
  for(unsigned kind=0;kind<2;++kind){auto bad=d;if(kind)bad.reference[0]=1;else bad.masks[0][0]=4;rs_fold other{};f::initialize(other,source,f::display(),bad);const rs_fold* changed[]{&other};reject(rs_scaffold_search_mode::prefix_bnb,changed,parts);}
  for(unsigned alias=0;alias<3;++alias){memory_budget domain{32*f::mib},query{32*f::mib},output{32*f::mib};{
   rs_fold result{};rs_scaffold_trace trace{domain};rs_scaffold_optimize_metrics r{};error e{};const auto before=source.current();
   CHECK(invoke(carrier,inputs,1,parts,4,result,{.memory=alias==2?&source:&output},domain,alias==0?domain:query,{},1,rs_scaffold_search_mode::prefix_bnb,r,e,alias==1?&trace:nullptr)==rs_scaffold_outcome::unavailable&&
    !result.usable()&&!r.witness_verified&&source.current()==before);trace.reset();
  }CHECK(!domain.current()&&!query.current()&&!output.current());}
 }CHECK(!source.current());
}
void censors(){
 stage="one cumulative cap: partial cache/proper bound/exact leaf, trace capacity and one output overlap";
 memory_budget source{64*f::mib};{const auto d=f::observations();rs_fold carrier{},donor{};f::initialize(carrier,source,f::display(15),d);f::initialize(donor,source,f::display(),d);const rs_fold* inputs[]{&donor};
  const b::model full_truth{true,false,1},prior{true,false,0};rs_part_family_limits limits{};limits.kernel.tile_classes=1;
  const auto full=run(carrier,inputs,1,full_truth,1,rs_scaffold_search_mode::prefix_bnb,limits),seed=run(carrier,inputs,1,prior,0,rs_scaffold_search_mode::prefix_bnb,limits);
  CHECK(full.output_peak>seed.output_peak);bytes overlap{};overlap.output=seed.output_peak;const auto held=run(carrier,inputs,1,prior,1,rs_scaffold_search_mode::prefix_bnb,limits,overlap,false);
  CHECK(held.outcome==rs_scaffold_outcome::retained_incomplete&&held.r.returned_identity&&held.r.upper_bound==14&&held.r.stop==rs_scaffold_optimize_stop::resource_limit&&
   held.r.provisional_gains==1&&held.r.witness_attempts==1&&!held.r.improvements&&!held.r.whole_scores_completed);
  bytes trace_cap{};trace_cap.trace=full.r.initial.trace_charge_bytes;const auto trace_stop=run(carrier,inputs,1,prior,1,rs_scaffold_search_mode::prefix_bnb,limits,trace_cap,false);
  CHECK(trace_stop.outcome==rs_scaffold_outcome::retained_incomplete&&trace_stop.r.initial.completed&&trace_stop.r.profile_ready&&!trace_stop.r.bounds_attempted&&!trace_stop.r.fixed_attempts&&trace_stop.r.upper_bound==14);
  for(unsigned field=0;field<4;++field){bytes cap{};if(field==0)cap.domain=0;else if(field==1)cap.query=0;else if(field==2)cap.output=0;else cap.trace=0;
   CHECK(run(carrier,inputs,1,prior,1,rs_scaffold_search_mode::prefix_bnb,limits,cap,false).outcome==rs_scaffold_outcome::unavailable);}
  auto classes=limits;classes.kernel.max_classes=1;CHECK(run(carrier,inputs,1,prior,1,rs_scaffold_search_mode::prefix_bnb,classes,{},false).outcome==rs_scaffold_outcome::unavailable);
  ogi::stop_source stop{};CHECK(stop.request_stop());auto cancelled=limits;cancelled.kernel.cancellation=stop.get_token();const auto cancel=run(carrier,inputs,1,prior,1,rs_scaffold_search_mode::prefix_bnb,cancelled,{},false);CHECK(cancel.outcome==rs_scaffold_outcome::unavailable&&cancel.r.cancelled);
  for(unsigned phase=0;phase<3;++phase){uint64_t low{},high=full.r.work;unsigned probes{};
   while(low+1<high){CHECK(++probes<=64);const auto middle=low+(high-low)/2;auto cap=limits;cap.kernel.work.max_work=middle;
    const auto observed=run(carrier,inputs,1,prior,1,rs_scaffold_search_mode::prefix_bnb,cap,{},false);
    const auto progress=phase==0?observed.r.profile_messages_written:phase==1?observed.r.bound_classes_completed:observed.r.fixed_classes_completed;
    if(progress)high=middle;else low=middle;}
   auto cap=limits;cap.kernel.work.max_work=high;const auto partial=run(carrier,inputs,1,prior,1,rs_scaffold_search_mode::prefix_bnb,cap,{},false);const auto& r=partial.r;
   CHECK(partial.outcome==rs_scaffold_outcome::retained_incomplete&&r.initial.completed&&r.returned_identity&&r.upper_bound==14&&!r.witness_attempts&&!r.provisional_gains);
   if(phase==0)CHECK(r.profile_messages_written>0&&r.profile_messages_written<r.profile_rows&&!r.profile_ready&&!r.profile_reads&&!r.bounds_attempted&&!r.fixed_attempts);
   else if(phase==1)CHECK(r.profile_ready&&r.bounds_attempted==1&&!r.bounds_completed&&r.bound_classes_completed==1&&!r.pruned_prefixes&&!r.prefix_pruned_derivations&&!r.fixed_attempts);
   else CHECK(r.profile_ready&&r.fixed_attempts==1&&!r.fixed_completed&&r.fixed_classes_completed==1&&r.visited_derivations==1&&r.prefix_pruned_derivations==13);
  }
 }CHECK(!source.current());
}
void owned_retirement(){
 stage="source wrappers retire before final owned first-TOTAL witness verification";
 memory_budget source{64*f::mib},domain{32*f::mib},query{32*f::mib},output{32*f::mib};{rs_fold result{};const auto d=f::observations();{
  rs_fold carrier{},donor{};f::initialize(carrier,source,f::display(15),d);f::initialize(donor,source,f::display(),d);const rs_fold* inputs[]{&donor};rs_scaffold_part parts[4]{};b::parts(carrier,parts);rs_scaffold_optimize_metrics r{};error e{};
  CHECK(invoke(carrier,inputs,1,parts,4,result,{.memory=&output},domain,query,{},1,rs_scaffold_search_mode::prefix_bnb,r,e)==rs_scaffold_outcome::complete&&r.improvements==1&&r.prefix_pruned_derivations==13);
 }CHECK(!domain.current()&&!query.current());f::verified(result,f::display(),d,13,1);}CHECK(!source.current()&&!domain.current()&&!query.current()&&!output.current());
}
void initial_priority_and_tie(){
 stage="incomplete initial equality never starts cache or promotes; TOTAL tie keeps first UA";
 memory_budget source{64*f::mib};{const auto d=f::observations(4,true);rs_fold carrier{},donor{};f::initialize(carrier,source,f::display(),d);f::initialize(donor,source,f::display(15),d);const rs_fold* inputs[]{&donor};rs_scaffold_part parts[4]{};b::parts(carrier,parts);
  const auto execute=[&](uint64_t cap){memory_budget domain{32*f::mib},query{32*f::mib},output{32*f::mib};observed out{};{
   rs_fold result{};rs_part_family_limits limits{};limits.kernel.tile_classes=1;limits.kernel.work.max_work=cap;error e{};
   out.outcome=invoke(carrier,inputs,1,parts,4,result,{.memory=&output},domain,query,limits,0,rs_scaffold_search_mode::prefix_bnb,out.r,e);accounting(out.r,limits,0);no_cache(out.r);
   if(out.r.witness_verified)f::verified(result,f::display(),d,0,0);else CHECK(!result.usable());
  }CHECK(!domain.current()&&!query.current()&&!output.current());return out;};
  const auto full=execute(100000000);CHECK(full.outcome==rs_scaffold_outcome::complete);uint64_t low{},high=full.r.work;unsigned probes{};
  while(low+1<high){CHECK(++probes<=64);const auto middle=low+(high-low)/2;const auto value=execute(middle);if(value.r.initial.lower_bound_available)high=middle;else low=middle;}
  const auto partial=execute(high);CHECK(partial.outcome==rs_scaffold_outcome::retained_incomplete&&partial.r.initial.lower_bound_available&&!partial.r.initial.completed&&
   !partial.r.completed&&!partial.r.optimal&&partial.r.witness_verified&&partial.r.stop==rs_scaffold_optimize_stop::resource_limit);
 }CHECK(!source.current());
 auto d=f::observations(4,true);for(unsigned site=0;site<3;++site){d.reference[site]=1;d.masks[0][site]=d.masks[1][site]=2;}
 memory_budget domain{32*f::mib},query{32*f::mib},output{32*f::mib};{
  rs_fold carrier{},donor{},result{};f::initialize(carrier,source,f::comb(),d);f::initialize(donor,source,f::comb(1),d);const rs_fold* inputs[]{&donor};rs_scaffold_part parts[4]{};b::parts(carrier,parts);rs_scaffold_optimize_metrics r{};error e{};
  CHECK(invoke(carrier,inputs,1,parts,4,result,{.memory=&output},domain,query,{},0,rs_scaffold_search_mode::prefix_bnb,r,e)==rs_scaffold_outcome::complete);
  f::verified(result,f::comb(),d,6,3);no_cache(r);CHECK(r.stop==rs_scaffold_optimize_stop::root_bound&&!r.improved&&!r.fixed_attempts&&!r.witness_attempts&&!r.whole_score_attempts&&r.returned_identity);
 }CHECK(!source.current()&&!domain.current()&&!query.current()&&!output.current());
}
}
int main(){main_cases(storage_backend::chain,1);main_cases(storage_backend::cdra,3);root_cases();guards();censors();initial_priority_and_tie();owned_retirement();
 printf("PASS: scaffold prefix BnB actual_calls=%llu complete=%llu retained_incomplete=%llu unavailable=%llu; complete16whole conditional vectors, genuineproperprunes/identitysubtraction/disjointcoverage, profile reuse, firstTOTAL, pendinggain and truthful censors\n",
 (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);}
