#include "rs_scaffold_fixture.hpp"

using namespace ogi_phylo;
namespace {
namespace f=rs_scaffold_test;
uint64_t calls{},complete{},retained{},unavailable{};const char* stage="start";
[[noreturn]]void failed(const char* text,int line){fprintf(stderr,"scaffold optimize original:%d %s stage=%s calls=%llu complete=%llu retained=%llu unavailable=%llu\n",line,text,stage,
  (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct bytes{uint64_t domain{32*f::mib},query{32*f::mib},output{32*f::mib},trace{8*f::mib};};
struct observed{rs_scaffold_outcome outcome{};rs_scaffold_optimize_metrics r{};uint64_t output_peak{};};
rs_scaffold_outcome invoke(const rs_fold& carrier,const rs_fold* const* donors,uint64_t sources,const rs_scaffold_part* parts,unsigned count,
    rs_fold& result,const load_options& output,memory_budget& domain,memory_budget& query,rs_part_family_limits limits,uint64_t extra,
    rs_scaffold_optimize_metrics& r,error& e,rs_scaffold_trace* trace=nullptr){
  ++calls;fprintf(stderr,"optimize_attempt call=%llu\n",(unsigned long long)calls);
  const auto status=rs_part_family::scaffold_optimize(carrier,donors,sources,parts,count,result,output,domain,query,limits,extra,r,e,trace);
  if(status==rs_scaffold_outcome::complete)++complete;else if(status==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
  fprintf(stderr,"optimize_prefix call=%llu outcome=%u stop=%u work=%llu initial_complete=%u fixed_attempts=%llu fixed_completed=%llu fixed_classes=%llu transactions=%llu score_calls=%llu score_complete=%llu improved=%u\n",
    (unsigned long long)calls,unsigned(status),unsigned(r.stop),(unsigned long long)r.work,unsigned(r.initial.completed),
    (unsigned long long)r.fixed_attempts,(unsigned long long)r.fixed_completed,(unsigned long long)r.fixed_classes_completed,
    (unsigned long long)r.witness_attempts,(unsigned long long)r.whole_score_attempts,(unsigned long long)r.whole_scores_completed,unsigned(r.improved));return status;
}
void accounting(const rs_scaffold_optimize_metrics& r,rs_part_family_limits limits,uint64_t extra){
  CHECK(r.work<=limits.kernel.work.max_work&&r.work==r.initial.work+r.setup_work+r.control_work+r.fixed_work+r.witness_work);
  CHECK(r.verification_work<=r.initial.seed_work+r.initial.selected_work+r.witness_work&&r.max_extra_witnesses==extra);
  CHECK(r.witness_attempts<=extra&&r.whole_scores_completed<=r.whole_score_attempts&&r.whole_score_attempts<=r.emissions_completed&&
    r.emissions_completed<=r.emission_attempts&&r.emission_attempts<=r.witness_attempts&&r.improvements<=r.whole_scores_completed);
  CHECK(r.fixed_completed<=r.fixed_attempts&&r.seed_scores_completed<=r.seed_score_attempts&&r.seed_score_attempts<=r.seed_emissions_completed&&
    r.seed_emissions_completed<=r.seed_emission_attempts&&r.seed_emission_attempts<=1);
  if(r.witness_verified)CHECK(r.verification.completed&&r.verification.score==r.upper_bound&&r.seed_scores_completed==1);
  else CHECK(!r.verification.completed&&!r.upper_bound);
  if(!r.lower_bound_available)CHECK(!r.lower_bound);
  if(r.lower_bound_available&&r.witness_verified)CHECK(r.lower_bound<=r.upper_bound);
  if(r.completed)CHECK(r.initial.completed&&r.optimal&&r.lower_bound_available&&r.witness_verified&&r.lower_bound==r.upper_bound&&
    (r.stop==rs_scaffold_optimize_stop::exhausted||r.stop==rs_scaffold_optimize_stop::root_bound));
  else CHECK(!r.optimal);
}
observed main_run(const rs_fold& carrier,const rs_fold* const* donors,uint64_t sources,bool swapped,uint64_t extra,
    rs_part_family_limits limits={},bytes allowance={},bool require_full=true,storage_backend backend=storage_backend::chain){
  memory_budget domain{allowance.domain},query{allowance.query},output{allowance.output},metadata{allowance.trace};observed out{};
  {rs_fold result{};rs_scaffold_trace trace{metadata};rs_scaffold_part ports[4]{};f::parts(carrier,ports,4);error e{};
    out.outcome=invoke(carrier,donors,sources,ports,4,result,{.memory=&output,.storage=backend},domain,query,limits,extra,out.r,e,&trace);
    const auto& r=out.r;accounting(r,limits,extra);out.output_peak=output.peak();CHECK(!domain.current()&&!query.current());
    if(r.witness_verified){const auto mask=r.returned_identity?(swapped?15u:0u):0u;
      f::verified(result,f::display(mask),f::observations(),mask?14:13,mask?2:1);
      CHECK(r.upper_bound==(mask?14u:13u)&&r.verification.ua_score==(mask?2u:1u));
      CHECK(trace.parts.size()==4&&trace.partitions.size()==8&&trace.completed);
      for(unsigned p=0;p<4;++p){const auto& row=trace.parts[p];CHECK(row.ordinal==p&&row.part_leaves==3&&row.partition_count==2&&row.derivations==2&&
        !row.requested.partition&&!row.requested.left&&!row.requested.right&&row.returned_partition==(r.returned_identity?0u:1u)&&!row.returned_left&&!row.returned_right);}
    }else CHECK(out.outcome==rs_scaffold_outcome::unavailable&&!result.usable()&&!output.current());
    if(require_full){const bool pending=swapped&&!extra;
      CHECK(r.initial.completed&&r.initial.lower_bound_available&&r.initial.lower_bound==12&&r.initial.upper_bound==(swapped?14u:13u)&&
        r.initial.seed_verification.score==(swapped?14u:13u)&&r.initial.seed_verification.ua_score==(swapped?2u:1u)&&
        !r.initial.selected_verification.completed&&r.initial.classes==2&&r.initial.sites==3&&r.initial.logical_leaves==12&&
        r.initial.count_available&&r.initial.derivations==16&&r.fixed_attempts==15&&r.fixed_completed==15&&r.fixed_classes_completed==30&&
        r.visited_count_available&&r.visited_derivations==16&&r.selected_derivation_available&&r.selected_derivation==(swapped&&extra?15u:0u)&&
        r.seed_emission_attempts==1&&r.seed_emissions_completed==1&&r.seed_score_attempts==1&&r.seed_scores_completed==1);
      CHECK(r.provisional_gains==uint64_t(swapped)&&r.witness_attempts==uint64_t(swapped&&extra)&&r.emission_attempts==r.witness_attempts&&
        r.emissions_completed==r.witness_attempts&&r.whole_score_attempts==r.witness_attempts&&r.whole_scores_completed==r.witness_attempts&&
        r.improvements==r.witness_attempts&&r.improved==bool(swapped&&extra)&&r.returned_identity==!bool(swapped&&extra));
      CHECK(out.outcome==(pending?rs_scaffold_outcome::retained_incomplete:rs_scaffold_outcome::complete)&&
        r.stop==(pending?rs_scaffold_optimize_stop::witness_limit:rs_scaffold_optimize_stop::exhausted)&&
        r.completed==!pending&&r.optimal==!pending&&r.lower_bound_available&&r.lower_bound==(pending?12u:13u)&&r.upper_bound==(pending?14u:13u));
      const auto tiles=(2+limits.kernel.tile_classes-1)/limits.kernel.tile_classes;
      CHECK(r.fixed_tiles==15*tiles&&!r.root_pruned_derivations);
    }
    CHECK(r.trace_charge_bytes==trace.charge_bytes&&r.trace_capacity_bytes==trace.capacity_bytes);trace.reset();CHECK(!metadata.current());
  }CHECK(!domain.current()&&!query.current()&&!output.current()&&!metadata.current());return out;
}
void literal_search(storage_backend backend,unsigned tile){
  stage="all16 whole tuples, last strict gain, first TOTAL, original absolute selected-row reset";
  memory_budget source{64*f::mib};{rs_fold a{},b{};const auto d=f::observations();f::initialize(a,source,f::display(),d,backend);
    f::initialize(b,source,f::display(15,4,true),d,backend,true);const rs_fold* to_a[]{&a},*to_b[]{&b};rs_part_family_limits limits{};limits.kernel.tile_classes=tile;
    main_run(b,to_a,1,true,1,limits,{},true,backend);main_run(b,to_a,1,true,0,limits,{},true,backend);main_run(a,to_b,1,false,0,limits,{},true,backend);
    if(backend==storage_backend::chain){const rs_fold* duplicates[]{&a,&a};main_run(b,duplicates,2,true,1,limits);
      rs_fold outside{};f::initialize(outside,source,f::comb(),d,backend,true);const rs_fold* comb[]{&outside};main_run(b,comb,1,true,1,limits);}
  }CHECK(!source.current());
}
void root_cases(){
  stage="root equality, no ports, actualN5/N65 and unavailable product count need no candidate execution";
  constexpr unsigned counts[]{0,4,5,65};
  for(const auto count:counts){const unsigned leaves_ports=count?count:4;const auto d=f::observations(leaves_ports,count!=0);
    const auto tree=f::display(0,leaves_ports);memory_budget source{64*f::mib},descriptors{f::mib},domain{32*f::mib},query{32*f::mib},output{32*f::mib};
    {rs_fold carrier{},donor{},result{};f::initialize(carrier,source,tree,d);f::initialize(donor,source,f::display(0,leaves_ports,true,true),d);
      buffer<rs_scaffold_part> ports{descriptors};error e{};CHECK(ports.resize(count,e));for(unsigned p=0;p<count;++p)ports[p]={f::cut(carrier,3*p),0,0,0};
      const rs_fold* inputs[]{&donor};rs_scaffold_optimize_metrics r{};CHECK(invoke(carrier,inputs,1,ports.data(),count,result,{.memory=&output},domain,query,{},0,r,e)==rs_scaffold_outcome::complete);
      accounting(r,{},0);const auto total=count?0u:13u,ua=count?0u:1u;f::verified(result,tree,d,total,ua);
      CHECK(r.stop==rs_scaffold_optimize_stop::root_bound&&r.completed&&r.optimal&&r.returned_identity&&!r.improved&&r.lower_bound==total&&r.upper_bound==total&&
        r.initial.completed&&r.initial.lower_bound==total&&r.visited_count_available&&r.visited_derivations==1&&r.selected_derivation_available&&!r.selected_derivation&&
        !r.fixed_attempts&&!r.fixed_completed&&!r.fixed_work&&!r.provisional_gains&&!r.witness_attempts&&!r.emission_attempts&&!r.whole_score_attempts&&
        r.seed_score_attempts==1&&r.seed_scores_completed==1);
      if(count==65)CHECK(!r.initial.count_available&&!r.root_pruned_count_available&&!r.root_pruned_derivations);
      else CHECK(r.initial.count_available&&r.root_pruned_count_available&&r.root_pruned_derivations==r.initial.derivations-1);
      CHECK(!domain.current()&&!query.current());
    }CHECK(!source.current()&&!descriptors.current()&&!domain.current()&&!query.current()&&!output.current());}
  stage="TOTAL6 tie keeps identityUA3 although a later whole hasUA0";
  auto d=f::observations(4,true);for(unsigned s=0;s<3;++s){d.reference[s]=1;d.masks[0][s]=d.masks[1][s]=2;}
  memory_budget source{64*f::mib},domain{32*f::mib},query{32*f::mib},output{32*f::mib};{
    rs_fold carrier{},donor{},result{};f::initialize(carrier,source,f::comb(),d);f::initialize(donor,source,f::comb(1),d);const rs_fold* inputs[]{&donor};
    rs_scaffold_part ports[4]{};f::parts(carrier,ports,4);rs_scaffold_optimize_metrics r{};error e{};
    CHECK(invoke(carrier,inputs,1,ports,4,result,{.memory=&output},domain,query,{},0,r,e)==rs_scaffold_outcome::complete);
    f::verified(result,f::comb(),d,6,3);CHECK(r.stop==rs_scaffold_optimize_stop::root_bound&&r.upper_bound==6&&r.verification.ua_score==3&&
      r.returned_identity&&!r.improved&&!r.fixed_attempts&&!r.witness_attempts&&!r.whole_score_attempts);
  }CHECK(!source.current()&&!domain.current()&&!query.current()&&!output.current());
}
void coarse_slot_reset(){
  stage="coarse two-port grammar resets absolute LEFT/RIGHT alternative extents on every tuple";
  memory_budget source{64*f::mib},domain{32*f::mib},query{32*f::mib},output{32*f::mib},metadata{f::mib};{
    const auto d=f::observations();rs_fold carrier{},donor{},result{};f::initialize(carrier,source,f::display(15),d);f::initialize(donor,source,f::display(),d);
    const rs_fold* inputs[]{&donor};rs_scaffold_part ports[2]{{f::cut(carrier,0,6),0,0,0},{f::cut(carrier,6,6),0,0,0}};
    rs_scaffold_trace trace{metadata};rs_scaffold_optimize_metrics r{};error e{};
    CHECK(invoke(carrier,inputs,1,ports,2,result,{.memory=&output},domain,query,{},1,r,e,&trace)==rs_scaffold_outcome::complete);
    accounting(r,{},1);f::verified(result,f::display(),d,13,1);
    CHECK(r.initial.lower_bound==12&&r.lower_bound==13&&r.selected_derivation==15&&r.fixed_completed==15&&r.whole_scores_completed==1&&trace.parts.size()==2&&trace.partitions.size()==2);
    for(unsigned p=0;p<2;++p)CHECK(trace.parts[p].partition_count==1&&trace.parts[p].derivations==4&&!trace.parts[p].returned_partition&&
      trace.parts[p].returned_left==1&&trace.parts[p].returned_right==1&&trace.partitions[p].slot_options[0]==2&&trace.partitions[p].slot_options[1]==2);
    trace.reset();CHECK(!metadata.current());
  }CHECK(!source.current()&&!domain.current()&&!query.current()&&!output.current()&&!metadata.current());
}
void guards_and_censors(){
  stage="selector and compatibility rejection; distinct budgets, truthful partial work and one output overlap";
  memory_budget source{64*f::mib};{rs_fold carrier{},donor{};const auto d=f::observations();f::initialize(carrier,source,f::display(15),d);f::initialize(donor,source,f::display(),d);
    const rs_fold* inputs[]{&donor};rs_scaffold_part p[4]{};f::parts(carrier,p,4);
    const auto reject=[&](const rs_fold* const* donors,const rs_scaffold_part* ports){memory_budget domain{32*f::mib},query{32*f::mib},output{32*f::mib};{
      rs_fold result{};rs_scaffold_optimize_metrics r{};error e{};CHECK(invoke(carrier,donors,1,ports,4,result,{.memory=&output},domain,query,{},1,r,e)==rs_scaffold_outcome::unavailable&&
        !result.usable()&&!r.witness_verified&&!r.seed_score_attempts);}CHECK(!domain.current()&&!query.current()&&!output.current());};
    p[0].partition=1;reject(inputs,p);p[0].partition=0;p[0].left=1;reject(inputs,p);p[0].left=0;p[0].right=1;reject(inputs,p);p[0].right=0;
    const auto original=p[0];p[0].cut=carrier.root();reject(inputs,p);p[0]=original;p[1]=p[0];reject(inputs,p);f::parts(carrier,p,4);
    p[1].cut=f::cut(carrier,1,2);reject(inputs,p);f::parts(carrier,p,4);reject(nullptr,p);
    for(unsigned kind=0;kind<2;++kind){auto bad=d;if(kind)bad.reference[0]=1;else bad.masks[0][0]=4;rs_fold wrong{};f::initialize(wrong,source,f::display(),bad);const rs_fold* changed[]{&wrong};reject(changed,p);}
    auto missing=f::display();for(unsigned id=missing.leaves;id<missing.count;++id){auto& n=missing.nodes[id];
      if(n.left==0)n.left=3;else if(n.left==3)n.left=0;if(n.right==0)n.right=3;else if(n.right==3)n.right=0;}
    rs_fold absent{};f::initialize(absent,source,missing,d);const rs_fold* missing_port[]{&absent};reject(missing_port,p);
    stage="new optimizer entry preserves source owners at domain/query/output/trace alias fences";
    for(unsigned alias=0;alias<3;++alias){memory_budget domain{32*f::mib},query{32*f::mib},output{32*f::mib};{
      rs_fold result{};rs_scaffold_optimize_metrics r{};error e{};rs_scaffold_trace trace{domain};const auto baseline=source.current();
      CHECK(invoke(carrier,inputs,1,p,4,result,{.memory=alias==2?&source:&output},domain,alias==0?domain:query,{},1,r,e,alias==1?&trace:nullptr)==rs_scaffold_outcome::unavailable&&
        !result.usable()&&!r.witness_verified&&!r.seed_score_attempts&&source.current()==baseline);trace.reset();
    }CHECK(!domain.current()&&!query.current()&&!output.current());}
    f::verified(carrier,f::display(15),d,14,2);
    const auto full=main_run(carrier,inputs,1,true,1);const auto seed=main_run(carrier,inputs,1,true,0);
    CHECK(full.output_peak>seed.output_peak);bytes overlap{};overlap.output=seed.output_peak;
    const auto held=main_run(carrier,inputs,1,true,1,{},overlap,false);
    CHECK(held.outcome==rs_scaffold_outcome::retained_incomplete&&held.r.stop==rs_scaffold_optimize_stop::resource_limit&&held.r.returned_identity&&
      held.r.upper_bound==14&&held.r.provisional_gains==1&&held.r.witness_attempts==1&&held.r.emission_attempts==1&&!held.r.improvements&&!held.r.whole_scores_completed);
    for(unsigned field=0;field<4;++field){bytes cap{};if(field==0)cap.domain=0;else if(field==1)cap.query=0;else if(field==2)cap.output=0;else cap.trace=0;
      const auto r=main_run(carrier,inputs,1,true,1,{},cap,false);CHECK(r.outcome==rs_scaffold_outcome::unavailable&&!r.r.witness_verified);}
    auto limits=rs_part_family_limits{};limits.kernel.max_classes=1;CHECK(main_run(carrier,inputs,1,true,1,limits,{},false).outcome==rs_scaffold_outcome::unavailable);
    ogi::stop_source stop{};CHECK(stop.request_stop());limits={};limits.kernel.cancellation=stop.get_token();const auto cancelled=main_run(carrier,inputs,1,true,1,limits,{},false);
    CHECK(cancelled.outcome==rs_scaffold_outcome::unavailable&&cancelled.r.cancelled);
    // Locate first positive EXTRA fixed class. The initial full packet is not
    // another candidate, and the partial candidate is never a gain or score.
    uint64_t low{},high=full.r.work;unsigned probes{};
    while(low+1<high){CHECK(++probes<=64);const auto middle=low+(high-low)/2;limits={};limits.kernel.tile_classes=1;limits.kernel.work.max_work=middle;
      const auto r=main_run(carrier,inputs,1,true,1,limits,{},false);if(r.r.fixed_classes_completed)high=middle;else low=middle;}
    limits={};limits.kernel.tile_classes=1;limits.kernel.work.max_work=high;const auto partial=main_run(carrier,inputs,1,true,1,limits,{},false);
    CHECK(partial.outcome==rs_scaffold_outcome::retained_incomplete&&partial.r.initial.completed&&partial.r.fixed_attempts==1&&!partial.r.fixed_completed&&
      partial.r.fixed_classes_completed==1&&!partial.r.provisional_gains&&!partial.r.witness_attempts&&partial.r.visited_derivations==1&&partial.r.upper_bound==14&&partial.r.lower_bound==12);
  }CHECK(!source.current());
}
void no_post_censor_root_promotion(){
  stage="LB=U does not promote an incomplete mandatory initial packet";
  memory_budget source{64*f::mib};{rs_fold carrier{},donor{};const auto d=f::observations(4,true);f::initialize(carrier,source,f::display(),d);f::initialize(donor,source,f::display(15),d);
    const rs_fold* inputs[]{&donor};rs_scaffold_part ports[4]{};f::parts(carrier,ports,4);
    const auto execute=[&](uint64_t cap){memory_budget domain{32*f::mib},query{32*f::mib},output{32*f::mib};observed out{};{
      rs_fold result{};error e{};rs_part_family_limits limits{};limits.kernel.tile_classes=1;limits.kernel.work.max_work=cap;
      out.outcome=invoke(carrier,inputs,1,ports,4,result,{.memory=&output},domain,query,limits,0,out.r,e);accounting(out.r,limits,0);
      if(out.r.witness_verified)f::verified(result,f::display(),d,0,0);else CHECK(!result.usable());
      CHECK(!out.r.fixed_attempts&&!out.r.witness_attempts&&!out.r.whole_score_attempts);
    }CHECK(!domain.current()&&!query.current()&&!output.current());return out;};
    const auto full=execute(100000000);CHECK(full.outcome==rs_scaffold_outcome::complete);uint64_t low{},high=full.r.work;unsigned probes{};
    while(low+1<high){CHECK(++probes<=64);const auto middle=low+(high-low)/2;const auto r=execute(middle);if(r.r.initial.lower_bound_available)high=middle;else low=middle;}
    const auto partial=execute(high);CHECK(partial.outcome==rs_scaffold_outcome::retained_incomplete&&partial.r.initial.lower_bound_available&&
      !partial.r.initial.completed&&!partial.r.completed&&!partial.r.optimal&&partial.r.upper_bound==0&&partial.r.witness_verified&&partial.r.stop==rs_scaffold_optimize_stop::resource_limit);
  }CHECK(!source.current());
}
void owned_retirement(){
  stage="source wrappers retire before owned optimized whole is independently checked";
  memory_budget source{64*f::mib},domain{32*f::mib},query{32*f::mib},output{32*f::mib};{
    rs_fold result{};const auto d=f::observations();{
      rs_fold carrier{},donor{};f::initialize(carrier,source,f::display(15),d);f::initialize(donor,source,f::display(),d);const rs_fold* inputs[]{&donor};
      rs_scaffold_part ports[4]{};f::parts(carrier,ports,4);rs_scaffold_optimize_metrics r{};error e{};
      CHECK(invoke(carrier,inputs,1,ports,4,result,{.memory=&output},domain,query,{},1,r,e)==rs_scaffold_outcome::complete&&r.improvements==1);
    }CHECK(!domain.current()&&!query.current());f::verified(result,f::display(),d,13,1);
  }CHECK(!source.current()&&!domain.current()&&!query.current()&&!output.current());
}
}
int main(){
  literal_search(storage_backend::chain,1);literal_search(storage_backend::cdra,3);root_cases();coarse_slot_reset();guards_and_censors();no_post_censor_root_promotion();owned_retirement();
  printf("PASS: scaffold optimizer actual_calls=%llu complete=%llu retained_incomplete=%llu unavailable=%llu; independent16, seed14->13/UA1, pending0budget, certifiedLB13 vs initial12, firstTOTAL, noCount4, truthful transactions/scores and owned retirement\n",
    (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);
}
