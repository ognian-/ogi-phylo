#include "rs_scaffold_fixture.hpp"

using namespace ogi_phylo;
namespace {
namespace f=rs_scaffold_test;
uint64_t calls{},complete{},retained{},unavailable{};const char* stage="start";
[[noreturn]] void failed(const char* text,int line){
  fprintf(stderr,"scaffold native:%d %s stage=%s calls=%llu complete=%llu retained=%llu unavailable=%llu\n",line,text,stage,
    (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct allowance{uint64_t domain{32*f::mib},query{32*f::mib},output{32*f::mib},trace{8*f::mib};};
struct observed{rs_scaffold_outcome outcome{};rs_scaffold_metrics report{};uint64_t output_peak{},output_current{};};
rs_scaffold_outcome call(const rs_fold& source,const rs_fold* const* donors,uint64_t source_count,const rs_scaffold_part* parts,uint64_t count,
    rs_fold& result,const load_options& output,memory_budget& domain,memory_budget& query,rs_part_family_limits limits,
    rs_scaffold_metrics& report,error& e,rs_scaffold_trace* trace){
  ++calls;const auto value=rs_part_family::scaffold_bounds(source,donors,source_count,parts,count,result,output,domain,query,limits,report,e,trace);
  if(value==rs_scaffold_outcome::complete)++complete;else if(value==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
  fprintf(stderr,"scaffold_prefix call=%llu outcome=%u work=%llu domain=%u seed=%u lb=%u envelope_classes=%llu fixed_classes=%llu selected=%u returned_identity=%u\n",
    (unsigned long long)calls,unsigned(value),(unsigned long long)report.work,unsigned(report.domain_complete),unsigned(report.seed_verification.completed),
    unsigned(report.lower_bound_available),(unsigned long long)report.envelope_classes_completed,(unsigned long long)report.fixed_classes_completed,
    unsigned(report.selected_verification.completed),unsigned(report.returned_identity));return value;
}
void accounting(const rs_scaffold_metrics& r,rs_part_family_limits limits){
  CHECK(r.work<=limits.kernel.work.max_work&&r.work==r.binding_work+r.compile_work+r.seed_work+r.envelope_work+r.fixed_work+r.selected_work+r.control_work);
  CHECK(r.verification_work<=r.seed_work+r.selected_work);
  if(!r.lower_bound_available)CHECK(!r.lower_bound);
  if(!r.fixed_complete)CHECK(!r.fixed_total);
  if(!r.witness_verified)CHECK(!r.upper_bound&&!r.verification.completed);
  if(r.lower_bound_available&&r.witness_verified)CHECK(r.lower_bound<=r.upper_bound);
}
void trace_rows(const rs_scaffold_trace& trace,unsigned count,bool swapped,uint64_t mask,bool identity_returned){
  CHECK(trace.completed&&trace.parts.size()==count&&trace.partitions.size()==2*count);
  for(unsigned p=0;p<count;++p){const auto& row=trace.parts[p];
    const auto request=uint64_t(bool(mask&(uint64_t{1}<<p)))^uint64_t(swapped);
    CHECK(row.ordinal==p&&row.part_leaves==3&&row.partition_begin==2*p&&row.partition_count==2&&row.derivations==2&&
      row.requested.partition==request&&!row.requested.left&&!row.requested.right&&row.returned_partition==(identity_returned?0:request)&&!row.returned_left&&!row.returned_right);
    for(unsigned part=0;part<2;++part){const auto& x=trace.partitions[2*p+part];const auto donor=bool(part)^swapped;
      CHECK(x.part==p&&x.partition==part&&x.slot_leaves[0]==(donor?1u:2u)&&x.slot_leaves[1]==(donor?2u:1u)&&
        x.slot_options[0]==1&&x.slot_options[1]==1&&x.derivation_offset==part&&x.derivations==1);}
  }
}
observed run(const rs_fold& carrier,const rs_fold* const* donors,uint64_t source_count,const rs_scaffold_part* ports,unsigned count,
    const f::data& data,const f::tree& selected,uint64_t total,uint64_t ua,rs_part_family_limits limits={},allowance bytes={},
    bool require_complete=true,bool swapped=false,uint64_t mask=0,storage_backend backend=storage_backend::chain,bool inspect_trace=true){
  memory_budget domain{bytes.domain},query{bytes.query},output{bytes.output},metadata{bytes.trace};observed out{};
  {rs_scaffold_trace trace{metadata};error e{};rs_fold result{};
    out.outcome=call(carrier,donors,source_count,ports,count,result,{.memory=&output,.storage=backend},domain,query,limits,out.report,e,inspect_trace?&trace:nullptr);
    const auto& r=out.report;accounting(r,limits);CHECK(!domain.current()&&!query.current()&&!domain.scratch_current()&&!query.scratch_current());
    out.output_peak=output.peak();out.output_current=output.current();
    if(require_complete){CHECK(out.outcome==rs_scaffold_outcome::complete&&e.code==errc::none&&r.outcome==out.outcome&&r.status==rs_status::complete&&
        r.completed&&r.domain_complete&&r.witness_verified&&r.lower_bound_available&&r.fixed_complete&&r.requested_complete&&
        r.part_count==count&&r.parts_completed==count&&r.upper_bound==total&&r.fixed_total==total&&r.verification.completed&&
        r.verification.score==total&&r.verification.ua_score==ua&&r.seed_verification.completed&&r.classes==carrier.observations().class_count()&&
        r.sites==3&&r.logical_leaves==selected.leaves&&r.envelope_classes_completed==r.classes&&r.fixed_classes_completed==r.classes);
      CHECK(r.max_tile_classes<=limits.kernel.tile_classes&&r.equal_bounds==(r.lower_bound==r.upper_bound));
      f::verified(result,selected,data,total,ua);
      if(count==4&&source_count&&r.classes==2){CHECK(r.count_available&&r.derivations==16&&r.partitions==8&&r.lower_bound==12&&!r.equal_bounds);
        if(inspect_trace)trace_rows(trace,count,swapped,mask,r.returned_identity);}
      if(r.requested_identity)CHECK(r.returned_identity&&!r.selected_verification.completed);
      else CHECK(!r.returned_identity&&r.selected_verification.completed&&r.selected_verification.score==total&&r.selected_verification.ua_score==ua);
    }else if(out.outcome==rs_scaffold_outcome::unavailable){CHECK(!r.completed&&!r.witness_verified&&!result.usable()&&!output.current());}
    else {CHECK(out.outcome==rs_scaffold_outcome::retained_incomplete&&!r.completed&&r.witness_verified&&result.usable()&&r.verification.completed);
      const auto bits=r.returned_identity?(swapped?15u:0u):unsigned(mask);const auto expected_total=bits==0?13u:bits==15?14u:15u;
      const auto expected_ua=bits==0?1u:bits==15?2u:3u;
      CHECK(r.upper_bound==expected_total&&r.verification.score==expected_total&&r.verification.ua_score==expected_ua);
      if(r.returned_identity){CHECK(!r.selected_verification.completed);f::verified(result,f::display(swapped?15:0),data,expected_total,expected_ua);}
      else {CHECK(r.selected_verification.completed);f::verified(result,selected,data,total,ua);}
    }
    if(inspect_trace){CHECK(r.trace_copy_bytes==trace.copy_bytes&&r.trace_capacity_bytes==trace.capacity_bytes&&r.trace_charge_bytes==trace.charge_bytes&&trace.charge_bytes==metadata.current());}
    trace.reset();CHECK(!metadata.current());
  }CHECK(!domain.current()&&!query.current()&&!output.current()&&!metadata.current());return out;
}
void finite_language(storage_backend backend,unsigned tile){
  stage="all16 correlated whole tuples, exact root-UA and strict relaxation gap";
  memory_budget memory{64*f::mib};{
    rs_fold carrier{},donor{};const auto data=f::observations();f::initialize(carrier,memory,f::display(),data,backend);
    // Reverse construction and physical wire numbering force source/node
    // identity to differ from scaffold replacement identity.
    f::initialize(donor,memory,f::display(15,4,true),data,backend,true);const rs_fold* sources[]{&donor};
    rs_part_family_limits limits{};limits.kernel.tile_classes=tile;
    if(backend==storage_backend::chain){
      stage="held four-port geometry, adding a complete donor lowers LB13 to LB12";
      rs_scaffold_part identity[4]{};f::parts(carrier,identity,4);
      const auto without=run(carrier,nullptr,0,identity,4,data,f::display(),13,1,limits);
      CHECK(without.report.lower_bound==13&&without.report.equal_bounds&&without.report.derivations==1);
      // The following sixteen calls hold this geometry and add exactly the
      // complete donor, each asserting LB12 and the full sixteen-tuple domain.
    }
    for(unsigned mask=0;mask<16;++mask){rs_scaffold_part ports[4]{};f::parts(carrier,ports,4,mask);
      const auto total=mask==0?13u:mask==15?14u:15u,ua=mask==0?1u:mask==15?2u:3u;
      run(carrier,sources,1,ports,4,data,f::display(mask),total,ua,limits,{},true,false,mask,backend);}
    // A duplicate contributor is checked but does not duplicate the language.
    const rs_fold* duplicate[]{&donor,&donor};rs_scaffold_part ports[4]{};f::parts(carrier,ports,4);
    run(carrier,duplicate,2,ports,4,data,f::display(),13,1,limits,{},true,false,0,backend);
    // Reversing carrier/contributor order changes U, not the finite domain LB.
    f::parts(donor,ports,4,15,true);const rs_fold* swapped[]{&carrier};
    run(donor,swapped,1,ports,4,data,f::display(15),14,2,limits,{},true,true,15,backend);
    if(backend==storage_backend::chain){
      stage="different donor outside is ignored, original carrier scaffold retained";
      rs_fold outside{};f::initialize(outside,memory,f::comb(15),data,backend,true);const rs_fold* comb[]{&outside};
      f::parts(carrier,ports,4,15);
      run(carrier,comb,1,ports,4,data,f::display(15),14,2,limits,{},true,false,15,backend);
    }
    stage="no-port and one-port exact domain reductions";
    const auto empty=run(carrier,sources,1,nullptr,0,data,f::display(),13,1,limits,{},true,false,0,backend);
    CHECK(empty.report.lower_bound==13&&empty.report.equal_bounds&&empty.report.count_available&&empty.report.derivations==1);
    f::parts(carrier,ports,1);const auto one=run(carrier,sources,1,ports,1,data,f::display(),13,1,limits,{},true,false,0,backend);
    CHECK(one.report.lower_bound==13&&one.report.derivations==2&&one.report.equal_bounds);
    ports[0].partition=1;const auto changed=run(carrier,sources,1,ports,1,data,f::display(1),15,3,limits,{},true,false,1,backend);
    CHECK(changed.report.lower_bound==13&&!changed.report.equal_bounds);
  }CHECK(!memory.current());
}
void dynamic_count_and_overflow(){
  stage="dynamic N5 and N65 product overflow is diagnostic, full language retained";
  constexpr unsigned counts[]{5,65};for(const unsigned count:counts){memory_budget source{64*f::mib},descriptors{f::mib};{
    rs_fold carrier{},donor{};const auto d=f::observations(count,true);
    f::initialize(carrier,source,f::display(0,count),d);f::initialize(donor,source,f::display(0,count,true,true),d);
    const rs_fold* donors[]{&donor};buffer<rs_scaffold_part> ports{descriptors};error e{};CHECK(ports.resize(count,e));
    for(unsigned p=0;p<count;++p)ports[p]={f::cut(carrier,3*p),0,0,0};
    rs_part_family_limits limits{};limits.kernel.tile_classes=2;
    const auto out=run(carrier,donors,1,ports.data(),count,d,f::display(0,count),0,0,limits,{},true,false,0,storage_backend::chain,false);
    CHECK(out.report.lower_bound==0&&out.report.equal_bounds&&out.report.part_count==count&&out.report.partitions==2*count);
    if(count==5)CHECK(out.report.count_available&&out.report.derivations==32);else CHECK(!out.report.count_available);
  }CHECK(!source.current()&&!descriptors.current());}
}
void equal_total_different_ua(){
  stage="equal TOTAL does not optimize away the explicitly chosen identity UA";
  auto d=f::observations(4,true);for(unsigned site=0;site<3;++site){d.reference[site]=1;d.masks[0][site]=d.masks[1][site]=2;}
  // Whole root rows are [1,2,3,3] for carrier and [2,2,3,3]
  // for donor at every site. ReferenceC therefore gives2/UA1 versus2/UA0.
  memory_budget memory{64*f::mib};{
    rs_fold carrier{},donor{};f::initialize(carrier,memory,f::comb(),d);f::initialize(donor,memory,f::comb(1),d);
    const rs_fold* sources[]{&donor};rs_scaffold_part ports[4]{};f::parts(carrier,ports,4);
    const auto identity=run(carrier,sources,1,ports,4,d,f::comb(),6,3);
    CHECK(identity.report.lower_bound==6&&identity.report.equal_bounds&&identity.report.returned_identity&&identity.report.verification.ua_score==3);
    ports[0].partition=1;const auto selected=run(carrier,sources,1,ports,4,d,f::comb(1),6,0,{}, {},true,false,1);
    CHECK(selected.report.lower_bound==6&&selected.report.equal_bounds&&!selected.report.returned_identity&&selected.report.verification.ua_score==0);
  }CHECK(!memory.current());
}
void denied_inputs(){
  stage="invalid tuple/properness/disjointness and full observation guards before authority";
  memory_budget memory{64*f::mib};{
    const auto d=f::observations();rs_fold carrier{},donor{};f::initialize(carrier,memory,f::display(),d);f::initialize(donor,memory,f::display(15),d);
    const rs_fold* donors[]{&donor};rs_scaffold_part p[4]{};f::parts(carrier,p,4);
    const auto rejected=[&](const rs_fold* const* inputs,uint64_t n,const rs_scaffold_part* cuts,unsigned count){
      const auto x=run(carrier,inputs,n,cuts,count,d,f::display(),13,1,{}, {},false);CHECK(x.outcome==rs_scaffold_outcome::unavailable&&!x.report.seed_verification.completed&&!x.report.lower_bound_available);};
    auto saved=p[0];p[0].cut=carrier.root();rejected(donors,1,p,4);p[0]=saved;
    p[1]=p[0];rejected(donors,1,p,4);f::parts(carrier,p,4);
    p[1].cut=f::cut(carrier,0,2);rejected(donors,1,p,4);f::parts(carrier,p,4);
    p[0].cut=f::cut(carrier,0,1);rejected(donors,1,p,4);p[0]=saved;
    p[0].partition=2;rejected(donors,1,p,4);p[0]=saved;
    p[0].left=1;rejected(donors,1,p,4);p[0]=saved;
    rejected(nullptr,1,p,4);rejected(donors,1,nullptr,4);
    for(unsigned which=0;which<4;++which){auto wrong=d;
      if(which==0)wrong.masks[0][0]=4;else if(which==1)wrong.reference[0]=1;else if(which==2)wrong.identity="changed-reference-identity";else wrong.wrong_name=true;
      rs_fold bad{};f::initialize(bad,memory,f::display(15),wrong);const rs_fold* input[]{&bad};rejected(input,1,p,4);}
    // Every selected clade must exist in every donor, even when its local
    // observations are otherwise compatible. Exchange leaves across ports.
    auto missing=f::display(15);for(unsigned id=missing.leaves;id<missing.count;++id){auto& n=missing.nodes[id];
      if(n.left==0)n.left=3;else if(n.left==3)n.left=0;if(n.right==0)n.right=3;else if(n.right==3)n.right=0;}
    rs_fold bad{};f::initialize(bad,memory,missing,d);const rs_fold* absent[]{&bad};rejected(absent,1,p,4);
    // Construction provenance is not scientific objective policy. Exact
    // resolved binary donors with another normalization remain compatible.
    rs_fold normalized{};f::initialize(normalized,memory,f::display(15),d,storage_backend::chain,false,rs_normalization::lexical_left_comb);
    const rs_fold* different[]{&normalized};run(carrier,different,1,p,4,d,f::display(),13,1);
    stage="distinct domain/query/output/trace/source budget alias fences";
    memory_budget domain{32*f::mib},query{32*f::mib},output{32*f::mib};
    for(unsigned alias=0;alias<4;++alias){rs_fold result{};rs_scaffold_metrics report{};error e{};rs_scaffold_trace trace{alias==2?domain:output};
      const auto baseline=memory.current();
      const auto status=call(carrier,donors,1,p,4,result,{.memory=alias==1?&domain:alias==3?&memory:&output},
        domain,alias==0?domain:query,{},report,e,alias==2?&trace:nullptr);
      CHECK(status==rs_scaffold_outcome::unavailable&&!result.usable()&&!report.witness_verified&&!report.seed_verification.completed&&
        memory.current()==baseline&&!domain.current()&&!query.current()&&!output.current());
    }
  }CHECK(!memory.current());
}
void censors(){
  stage="work/domain/query/output/trace/class/cancel prefixes and one output overlap budget";
  memory_budget memory{64*f::mib};{
    const auto d=f::observations();rs_fold carrier{},donor{};f::initialize(carrier,memory,f::display(),d);f::initialize(donor,memory,f::display(15),d);
    const rs_fold* inputs[]{&donor};rs_scaffold_part ports[4]{};f::parts(carrier,ports,4,1);rs_part_family_limits limits{};limits.kernel.tile_classes=1;
    const auto full=run(carrier,inputs,1,ports,4,d,f::display(1),15,3,limits,{},true,false,1);
    rs_scaffold_part identity[4]{};f::parts(carrier,identity,4);
    const auto seed=run(carrier,inputs,1,identity,4,d,f::display(),13,1,limits);
    CHECK(full.output_peak>seed.output_peak&&seed.output_peak>0);
    allowance overlap{};overlap.output=seed.output_peak;
    const auto held=run(carrier,inputs,1,ports,4,d,f::display(1),15,3,limits,overlap,false,false,1);
    CHECK(held.outcome==rs_scaffold_outcome::retained_incomplete&&held.report.returned_identity&&!held.report.requested_complete&&
      held.report.seed_verification.completed&&!held.report.selected_verification.completed&&held.report.upper_bound==13);
    for(unsigned field=0;field<4;++field){allowance b{};if(field==0)b.domain=0;else if(field==1)b.query=0;else if(field==2)b.output=0;else b.trace=0;
      const auto r=run(carrier,inputs,1,ports,4,d,f::display(1),15,3,limits,b,false,false,1);
      CHECK(r.outcome==rs_scaffold_outcome::unavailable&&!r.report.seed_verification.completed);}
    auto classes=limits;classes.kernel.max_classes=1;
    CHECK(run(carrier,inputs,1,ports,4,d,f::display(1),15,3,classes,{},false,false,1).outcome==rs_scaffold_outcome::unavailable);
    ogi::stop_source stop{};CHECK(stop.request_stop());auto cancelled=limits;cancelled.kernel.cancellation=stop.get_token();
    const auto cancelled_result=run(carrier,inputs,1,ports,4,d,f::display(1),15,3,cancelled,{},false,false,1);
    CHECK(cancelled_result.outcome==rs_scaffold_outcome::unavailable&&cancelled_result.report.cancelled);
    // Locate the first admitted verified identity with a bounded logarithmic
    // capacity search. These are separate recorded censor cases, not retries
    // used to turn a failed call into a completed scientific result. No work
    // threshold supplies an expected score, UA, bound or topology.
    uint64_t low{},high=full.report.work;unsigned probes{};
    while(low+1<high){CHECK(++probes<=64);const auto middle=low+(high-low)/2;
      auto cap=limits;cap.kernel.work.max_work=middle;
      const auto r=run(carrier,inputs,1,ports,4,d,f::display(1),15,3,cap,{},false,false,1);
      CHECK(r.outcome!=rs_scaffold_outcome::complete);
      if(r.report.witness_verified)high=middle;else low=middle;
    }
    auto first=limits;first.kernel.work.max_work=high;
    const auto point=run(carrier,inputs,1,ports,4,d,f::display(1),15,3,first,{},false,false,1);
    CHECK(point.outcome==rs_scaffold_outcome::retained_incomplete&&point.report.returned_identity&&point.report.upper_bound==13&&
      !point.report.lower_bound_available&&!point.report.fixed_complete&&!point.report.requested_complete);
    // A second precise boundary demonstrates that a positive completed class
    // prefix is still not an available full-class lower bound.
    low=high;high=full.report.work;probes=0;
    while(low+1<high){CHECK(++probes<=64);const auto middle=low+(high-low)/2;
      auto cap=limits;cap.kernel.work.max_work=middle;
      const auto r=run(carrier,inputs,1,ports,4,d,f::display(1),15,3,cap,{},false,false,1);
      CHECK(r.outcome!=rs_scaffold_outcome::complete);
      if(r.report.envelope_classes_completed)high=middle;else low=middle;
    }
    first.kernel.work.max_work=high;
    const auto prefix=run(carrier,inputs,1,ports,4,d,f::display(1),15,3,first,{},false,false,1);
    CHECK(prefix.outcome==rs_scaffold_outcome::retained_incomplete&&prefix.report.envelope_classes_completed==1&&
      !prefix.report.lower_bound_available&&!prefix.report.lower_bound&&prefix.report.returned_identity);
  }CHECK(!memory.current());
}
void owner_retirement(){
  stage="all temporary source wrappers retire before independent owned verification";
  memory_budget source{64*f::mib},domain{32*f::mib},query{32*f::mib},output{32*f::mib},metadata{f::mib};
  {rs_fold result{};const auto d=f::observations();{
      rs_fold carrier{},donor{};f::initialize(carrier,source,f::display(),d);f::initialize(donor,source,f::display(15,4,true),d,storage_backend::chain,true);
      const rs_fold* inputs[]{&donor};rs_scaffold_part ports[4]{};f::parts(carrier,ports,4,10);rs_scaffold_trace trace{metadata};rs_scaffold_metrics r{};error e{};
      CHECK(call(carrier,inputs,1,ports,4,result,{.memory=&output},domain,query,{},r,e,&trace)==rs_scaffold_outcome::complete&&r.upper_bound==15);
      trace.reset();CHECK(!metadata.current()&&!domain.current()&&!query.current());
    }f::verified(result,f::display(10),d,15,3);
  }CHECK(!source.current()&&!domain.current()&&!query.current()&&!output.current()&&!metadata.current());
}
}
int main(){
  finite_language(storage_backend::chain,1);finite_language(storage_backend::cdra,3);
  dynamic_count_and_overflow();equal_total_different_ua();denied_inputs();censors();owner_retirement();
  printf("PASS: scaffold native actual_calls=%llu complete=%llu retained_incomplete=%llu unavailable=%llu; literal16 whole tuples x2backends, LB12<13/UA1, identity14/UA2, correlated partitions, dynamicN65 diagnostic overflow, bounded truthful prefixes and owned retirement\n",
    (unsigned long long)calls,(unsigned long long)complete,(unsigned long long)retained,(unsigned long long)unavailable);
}
