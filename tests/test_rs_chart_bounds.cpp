#include "rs_chart_fixture.hpp"

using namespace ogi_phylo;
namespace {
namespace f=rs_chart_test;namespace b=rs_scaffold_test;
uint64_t calls{},completed{},retained{},unavailable{},probes{};const char* stage="start";
[[noreturn]]void fail(const char* text,int line){
  fprintf(stderr,"chart native:%d %s stage=%s calls=%llu complete=%llu retained=%llu unavailable=%llu probes=%llu\n",line,text,stage,
    (unsigned long long)calls,(unsigned long long)completed,(unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)probes);abort();
}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
struct allowance{uint64_t domain{64*f::mib},query{64*f::mib},output{32*f::mib},trace{8*f::mib};};
struct request{const rs_scaffold_part* parts{};unsigned count{};bool band{};uint64_t minimum{},maximum{};};
struct observation{rs_chart_metrics report{};rs_scaffold_outcome outcome{};uint64_t output_peak{};errc error_code{};};
rs_scaffold_outcome invoke(const rs_fold& carrier,const rs_fold* const* donors,uint64_t count,request q,rs_fold& out,
    const load_options& output,memory_budget& domain,memory_budget& query,rs_part_family_limits limits,rs_chart_metrics& report,error& e,rs_chart_trace* trace){
  ++calls;const auto status=q.band?
    rs_part_family::chart_bounds(carrier,donors,count,rs_chart_band{q.minimum,q.maximum},out,output,domain,query,limits,report,e,trace):
    rs_part_family::chart_bounds(carrier,donors,count,q.parts,q.count,out,output,domain,query,limits,report,e,trace);
  if(status==rs_scaffold_outcome::complete)++completed;else if(status==rs_scaffold_outcome::retained_incomplete)++retained;else ++unavailable;
  const auto& r=report.bounds;
  fprintf(stderr,"chart_prefix call=%llu outcome=%u parts=%llu seed=%u lb=%u fixed=%u selected=%u requested_identity=%u returned_identity=%u work=%llu\n",
    (unsigned long long)calls,unsigned(status),(unsigned long long)r.part_count,unsigned(r.seed_verification.completed),unsigned(r.lower_bound_available),
    unsigned(r.fixed_complete),unsigned(r.selected_verification.completed),unsigned(r.requested_identity),unsigned(r.returned_identity),(unsigned long long)report.work);
  return status;
}
void accounting(const rs_chart_metrics& chart,rs_part_family_limits limits){
  const auto& r=chart.bounds;
  CHECK(chart.work==chart.selection_work+r.work&&chart.work<=limits.kernel.work.max_work);
  CHECK(r.work==r.binding_work+r.compile_work+r.seed_work+r.envelope_work+r.fixed_work+r.selected_work+r.control_work);
  CHECK(chart.selection_compatibility_work<=chart.selection_work&&chart.hierarchy_work<=r.compile_work&&chart.source_map_work<=r.compile_work);
  CHECK(r.verification_work<=r.seed_work+r.selected_work&&chart.source_copy_bytes==chart.selection_copy_bytes+r.source_copy_bytes);
  CHECK(!chart.unique_whole_count_available&&!chart.unique_whole_count);
  if(!r.lower_bound_available)CHECK(!r.lower_bound);if(!r.fixed_complete)CHECK(!r.fixed_total);
  if(!r.witness_verified)CHECK(!r.upper_bound&&!r.verification.completed);
  if(r.lower_bound_available&&r.witness_verified)CHECK(r.lower_bound<=r.upper_bound);
}
void trace_accounting(const rs_chart_metrics& r,const rs_chart_trace& t,const memory_budget& memory){
  CHECK(r.trace_copy_bytes==t.copy_bytes&&r.trace_capacity_bytes==t.capacity_bytes&&r.trace_charge_bytes==t.charge_bytes);
  CHECK(t.copy_bytes==t.domain.copy_bytes+t.hierarchy_copy_bytes&&t.charge_bytes==memory.current());
  CHECK(r.bounds.trace_copy_bytes==t.domain.copy_bytes&&r.bounds.trace_capacity_bytes==t.domain.capacity_bytes&&r.bounds.trace_charge_bytes==t.domain.charge_bytes);
}
void hierarchy(const rs_chart_trace& t,const uint64_t* parents,const uint64_t* depths,unsigned count,uint64_t nodes){
  CHECK(t.completed&&t.domain.completed&&t.hierarchy.size()==count&&t.domain.parts.size()==count);
  for(unsigned p=0;p<count;++p){const auto& h=t.hierarchy[p];CHECK(h.ordinal==p&&h.parent==parents[p]&&h.depth==depths[p]&&h.compiled_node<nodes);
    CHECK(t.domain.parts[p].ordinal==p);for(unsigned j=0;j<p;++j)CHECK(h.compiled_node!=t.hierarchy[j].compiled_node);}
}
void value_rows(const rs_fold& carrier,request q,const rs_chart_metrics& c,const rs_chart_trace& t){
  const auto count=t.domain.parts.size();CHECK(count<=65&&count==c.bounds.part_count&&t.hierarchy.size()==count);if(!q.band)CHECK(count==q.count);
  bool member[65][b::max_leaves]{};uint64_t sizes[65]{},parents[65]{},depths[65]{};
  for(unsigned p=0;p<count;++p){const auto& row=t.domain.parts[p];const auto& wanted=q.band?row.requested:q.parts[p];
    CHECK(row.ordinal==p&&row.requested.cut==wanted.cut&&row.requested.partition==wanted.partition&&row.requested.left==wanted.left&&row.requested.right==wanted.right);
    if(q.band)CHECK(!wanted.partition&&!wanted.left&&!wanted.right);
    if(c.bounds.witness_verified)CHECK(row.returned_partition==(c.bounds.returned_identity?0:wanted.partition)&&
      row.returned_left==(c.bounds.returned_identity?0:wanted.left)&&row.returned_right==(c.bounds.returned_identity?0:wanted.right));
    auto cursor=carrier.begin_clade(wanted.cut);uint64_t leaf{};
    while(carrier.next_clade(cursor,leaf)){CHECK(leaf<b::max_leaves&&!member[p][leaf]);member[p][leaf]=true;++sizes[p];}
    CHECK(sizes[p]==row.part_leaves);
  }
  for(unsigned p=0;p<count;++p){parents[p]=f::none;uint64_t best=__UINT64_MAX__;
    for(unsigned other=0;other<count;++other)if(sizes[other]>sizes[p]){bool contains=true;
      for(unsigned leaf=0;leaf<carrier.observations().leaf_count();++leaf)if(member[p][leaf]&&!member[other][leaf])contains=false;
      if(contains&&sizes[other]<best){parents[p]=other;best=sizes[other];}}
  }
  for(unsigned p=0;p<count;++p){depths[p]=1;auto parent=parents[p];
    while(parent!=f::none){CHECK(depths[p]<=count);++depths[p];parent=parents[parent];}}
  hierarchy(t,parents,depths,unsigned(count),c.bounds.compiled_nodes);
}
observation run(const rs_fold& carrier,const rs_fold* const* donors,uint64_t source_count,request q,
    const f::tree& selected,const f::data& data,uint64_t lower,rs_part_family_limits limits={},allowance bytes={},
    bool require_complete=true,storage_backend backend=storage_backend::chain,bool metadata=true){
  memory_budget domain{bytes.domain},query{bytes.query},output{bytes.output},trace_memory{bytes.trace};observation answer{};
  const auto carrier_root=carrier.root(),carrier_nodes=carrier.node_count();
  {rs_fold result{};rs_chart_trace trace{trace_memory};error e{};
    answer.outcome=invoke(carrier,donors,source_count,q,result,{.memory=&output,.storage=backend},domain,query,limits,answer.report,e,metadata?&trace:nullptr);
    answer.output_peak=output.peak();answer.error_code=e.code;const auto& c=answer.report;const auto& r=c.bounds;accounting(c,limits);
    CHECK(carrier.root()==carrier_root&&carrier.node_count()==carrier_nodes&&!domain.current()&&!query.current()&&!domain.scratch_current()&&!query.scratch_current());
    if(require_complete){const auto expected=f::oracle(selected,data);
      CHECK(answer.outcome==rs_scaffold_outcome::complete&&e.code==errc::none&&r.status==rs_status::complete&&r.outcome==answer.outcome&&
        r.completed&&r.domain_complete&&r.witness_verified&&r.lower_bound_available&&r.lower_bound==lower&&r.fixed_complete&&r.fixed_total==expected.total&&
        r.upper_bound==expected.total&&r.requested_complete&&r.verification.completed&&r.verification.score==expected.total&&r.verification.ua_score==expected.ua&&
        r.seed_verification.completed&&r.envelope_classes_completed==r.classes&&r.fixed_classes_completed==r.classes&&r.sites==3&&r.logical_leaves==selected.leaves);
      CHECK(r.max_tile_classes<=limits.kernel.tile_classes&&r.equal_bounds==(lower==expected.total)&&c.selected_by_band==q.band);
      if(q.band)CHECK(c.selection_completed&&c.min_leaves==q.minimum&&c.max_leaves==q.maximum);
      if(r.requested_identity)CHECK(r.returned_identity&&!r.selected_verification.completed&&!r.selected_work&&r.seed_verification.score==expected.total&&r.seed_verification.ua_score==expected.ua);
      else CHECK(!r.returned_identity&&r.selected_verification.completed&&r.selected_verification.score==expected.total&&r.selected_verification.ua_score==expected.ua);
      f::verified(result,selected,data);
    }else if(answer.outcome==rs_scaffold_outcome::unavailable){CHECK(!r.completed&&!r.witness_verified&&!result.usable()&&!output.current());}
    else if(answer.outcome==rs_scaffold_outcome::retained_incomplete){
      CHECK(!r.completed&&r.witness_verified&&result.usable()&&r.verification.completed);
      // Every censored call below supplies the literal carrier as selected.
      // If a later boundary retains a fully verified request, that request is
      // the independently specified P0C0 whole, never an intermediate point.
      const auto wanted=r.returned_identity?selected:f::tiny(false,false);f::exact(result,wanted,data);
      const auto expected=f::oracle(wanted,data);
      CHECK(r.upper_bound==expected.total&&r.verification.score==expected.total&&r.verification.ua_score==expected.ua);
      if(r.returned_identity)CHECK(!r.selected_verification.completed);else CHECK(r.selected_verification.completed);
      // The query output budget may deliberately have exactly seed capacity.
      // Fresh verification owns separate bounded scratch; it cannot consume
      // headroom from that output allowance or replace the whole-score check.
      const auto held_output=output.current(),held_peak=output.peak();memory_budget fresh_scratch{8*f::mib};
      error fresh_error{};rs_score_metrics fresh{};++f::fresh_scores;
      CHECK(result.score({},fresh,fresh_error,&fresh_scratch)&&fresh.completed&&fresh.score==expected.total&&fresh.ua_score==expected.ua);
      CHECK(!fresh_scratch.current()&&!fresh_scratch.scratch_current()&&output.current()==held_output&&output.peak()==held_peak);
    }else CHECK(false);
    if(metadata){trace_accounting(c,trace,trace_memory);if(trace.completed&&r.domain_complete)value_rows(carrier,q,c,trace);}
    trace.reset();CHECK(!trace_memory.current());
  }CHECK(!domain.current()&&!query.current()&&!output.current()&&!trace_memory.current());return answer;
}
void tiny_language(storage_backend backend,bool swapped){
  stage="seven-leaf full raw language, four physical wholes, arbitrary input order";
  const auto data=f::tiny_data();const auto original=f::tiny(swapped,!swapped);const auto other=f::tiny(!swapped,swapped);
  memory_budget owners{64*f::mib};{
    rs_fold carrier{},donor{};f::initialize(carrier,owners,original,data,backend);f::initialize(donor,owners,other,data,backend,true);
    const rs_fold* sources[]{&donor};rs_scaffold_part p[2]{};f::tiny_parts(carrier,p,swapped);const unsigned parent=swapped?1:0,child=1-parent;
    rs_part_family_limits limits{};limits.kernel.tile_classes=swapped?3:1;
    unsigned raw{};bool physical[2][2]{};
    for(unsigned part=0;part<2;++part){const bool parent1=bool(part)^swapped;
      for(unsigned left=0;left<1;++left)for(unsigned cp=0;cp<2;++cp){
        p[parent].partition=part;p[parent].left=left;p[child].partition=cp;const bool child1=cp==unsigned(swapped);
        const auto want=f::tiny(parent1,child1);const auto expect=f::oracle(want,data);
        CHECK(expect.total==(parent1?(child1?6u:4u):(child1?5u:3u))&&!expect.ua);
        const auto answer=run(carrier,sources,1,{p,2},want,data,3,limits,{},true,backend);
        CHECK(answer.report.bounds.derivations==4&&answer.report.bounds.count_available&&answer.report.maximal_ports==1&&answer.report.nested_ports==1&&
          answer.report.max_depth==2&&answer.report.covered_leaves==5&&answer.report.outside_leaves==2);++raw;physical[parent1][child1]=true;
        CHECK(answer.report.bounds.seed_verification.score==f::oracle(original,data).total&&!answer.report.bounds.seed_verification.ua_score);
      }
    }CHECK(raw==4&&physical[0][0]&&physical[0][1]&&physical[1][0]&&physical[1][1]);
    stage="common-band descends below parent and excludes noncommon four-leaf clade";
    const auto selected=run(carrier,sources,1,{nullptr,0,true,3,5},original,data,3,limits,{},true,backend);
    CHECK(selected.report.bounds.part_count==2&&selected.report.common_ports==2&&selected.report.candidates==(swapped?2u:3u)&&selected.report.excluded_ports==(swapped?0u:1u)&&selected.report.max_depth==2);
    memory_budget domain{64*f::mib},query{64*f::mib},output{32*f::mib},metadata{8*f::mib};{
      rs_chart_trace trace{metadata};rs_fold result{};rs_chart_metrics r{};error e{};f::tiny_parts(carrier,p,swapped);
      CHECK(invoke(carrier,sources,1,{p,2},result,{.memory=&output,.storage=backend},domain,query,limits,r,e,&trace)==rs_scaffold_outcome::complete);
      const uint64_t parents[]{swapped?uint64_t(parent):f::none,swapped?f::none:uint64_t(parent)};
      const uint64_t depths[]{swapped?2u:1u,swapped?1u:2u};hierarchy(trace,parents,depths,2,r.bounds.compiled_nodes);trace_accounting(r,trace,metadata);
      f::verified(result,original,data);trace.reset();
    }CHECK(!domain.current()&&!query.current()&&!output.current()&&!metadata.current());
    f::exact(carrier,original,data);f::exact(donor,other,data);
  }CHECK(!owners.current());
}
void six_language(){
  stage="six laminar ports, all256 raw aliases and sixteen physical whole vectors";
  const auto d=b::observations();memory_budget owners{64*f::mib};{
    rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(),d);f::initialize(donor,owners,b::display(15,4,true),d,storage_backend::chain,true);
    const rs_fold* sources[]{&donor};rs_part_family_limits limits{};limits.kernel.tile_classes=1;rs_scaffold_part p[6]{};unsigned fibres[16]{};
    for(unsigned parents=0;parents<16;++parents)for(unsigned bits=0;bits<16;++bits){
      f::six_parts(carrier,p,parents,bits);const auto expected=f::oracle(b::display(bits),d);
      CHECK(expected.total==(bits==0?13u:bits==15?14u:15u)&&expected.ua==(bits==0?1u:bits==15?2u:3u));
      const auto answer=run(carrier,sources,1,{p,6},b::display(bits),d,12,limits);
      CHECK(answer.report.bounds.derivations==256&&answer.report.bounds.count_available&&answer.report.maximal_ports==2&&answer.report.nested_ports==4&&
        answer.report.max_depth==2&&answer.report.covered_leaves==12&&!answer.report.outside_leaves);
      CHECK(answer.report.bounds.seed_verification.score==13&&answer.report.bounds.seed_verification.ua_score==1);
      CHECK(answer.report.bounds.requested_identity==(!parents&&!bits));++fibres[bits];
    }for(unsigned n:fibres)CHECK(n==16);
    f::six_parts(carrier,p);const auto singleton=run(carrier,nullptr,0,{p,6},b::display(),d,13,limits);CHECK(singleton.report.bounds.derivations==1);
    const auto band=run(carrier,sources,1,{nullptr,0,true,3,6},b::display(),d,12,limits);CHECK(band.report.bounds.part_count==6&&band.report.bounds.derivations==256);
  }CHECK(!owners.current());
  stage="reversed contributor order, CDRA, parent aliases and absolute slot choices";
  {rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(15),d,storage_backend::cdra);f::initialize(donor,owners,b::display(),d,storage_backend::cdra,true);
    const rs_fold* sources[]{&donor};rs_scaffold_part p[6]{};f::six_parts(carrier,p,15,15);rs_part_family_limits limits{};limits.kernel.tile_classes=3;
    const auto r=run(carrier,sources,1,{p,6},b::display(),d,12,limits,{},true,storage_backend::cdra);CHECK(!r.report.bounds.returned_identity&&r.report.bounds.selected_verification.completed&&
      r.report.bounds.seed_verification.score==14&&r.report.bounds.seed_verification.ua_score==2);
  }CHECK(!owners.current());
}
void geometry_and_overflow(){
  stage="general depth3/N4 forest, union geometry and caller-order independence";
  memory_budget owners{128*f::mib};{
    const auto d=f::all_a(9);rs_fold carrier{},donor{};f::initialize(carrier,owners,f::forest(),d);f::initialize(donor,owners,f::forest(true),d,storage_backend::chain,true);
    const rs_fold* sources[]{&donor};rs_scaffold_part p[]{{f::cut(carrier,0,3),1,0,0},{f::cut(carrier,0,5),0,1,0},
      {f::cut(carrier,5,3),1,0,0},{f::cut(carrier,0,4),0,1,0}};
    const auto r=run(carrier,sources,1,{p,4},f::forest(true),d,0);CHECK(r.report.maximal_ports==2&&r.report.nested_ports==2&&r.report.max_depth==3&&r.report.covered_leaves==8&&r.report.outside_leaves==1);
    const auto band=run(carrier,sources,1,{nullptr,0,true,3,5},f::forest(),d,0);CHECK(band.report.bounds.part_count==4&&band.report.max_depth==3);
  }CHECK(!owners.current());
  stage="actualN65 nested chain, raw2^65 overflow and two physical wholes";
  {const auto d=f::all_a(68);rs_fold carrier{},donor{};f::initialize(carrier,owners,f::chain(),d);f::initialize(donor,owners,f::chain(true),d,storage_backend::chain,true);
    const rs_fold* sources[]{&donor};rs_scaffold_part p[65]{};for(unsigned i=0;i<65;++i)p[i]={f::cut(carrier,0,67-i),0,0,0};
    const auto r=run(carrier,sources,1,{p,65},f::chain(),d,0);CHECK(!r.report.bounds.count_available&&r.report.bounds.part_count==65&&
      r.report.maximal_ports==1&&r.report.nested_ports==64&&r.report.max_depth==65&&r.report.covered_leaves==67&&r.report.outside_leaves==1);
    const auto band=run(carrier,sources,1,{nullptr,0,true,3,67},f::chain(),d,0);CHECK(band.report.bounds.part_count==65&&!band.report.bounds.count_available);
    p[0].left=1;const auto alias=run(carrier,sources,1,{p,65},f::chain(),d,0);CHECK(!alias.report.bounds.requested_identity&&!alias.report.bounds.returned_identity&&alias.report.bounds.selected_verification.completed);
  }CHECK(!owners.current());
}
void reductions(){
  stage="zero, one and held-disjoint physics reductions";memory_budget owners{64*f::mib};{
    const auto d=f::tiny_data();rs_fold carrier{},donor{};f::initialize(carrier,owners,f::tiny(),d);f::initialize(donor,owners,f::tiny(true,false),d);
    const rs_fold* sources[]{&donor};const auto zero=run(carrier,sources,1,{nullptr,0,true,100,100},f::tiny(),d,5);
    CHECK(!zero.report.bounds.part_count&&!zero.report.max_depth&&!zero.report.covered_leaves&&zero.report.outside_leaves==7&&zero.report.bounds.derivations==1);
    const auto child=run(carrier,sources,1,{nullptr,0,true,3,3},f::tiny(),d,3);CHECK(child.report.bounds.part_count==1);
    const auto parent=run(carrier,sources,1,{nullptr,0,true,5,5},f::tiny(),d,3);CHECK(parent.report.bounds.part_count==1);
  }CHECK(!owners.current());
  {const auto d=b::observations();rs_fold carrier{},donor{};f::initialize(carrier,owners,b::display(),d);f::initialize(donor,owners,b::display(15),d);
    const rs_fold* sources[]{&donor};const auto r=run(carrier,sources,1,{nullptr,0,true,3,3},b::display(),d,12);CHECK(r.report.bounds.part_count==4&&!r.report.nested_ports&&r.report.max_depth==1);
  }CHECK(!owners.current());
}
void invalid_and_aliases(){
  stage="invalid explicit geometry, tuple, complete compatibility before common exclusion and budget aliases";
  const auto d=f::tiny_data();memory_budget owners{64*f::mib};{
    rs_fold carrier{},donor{};f::initialize(carrier,owners,f::tiny(),d);f::initialize(donor,owners,f::tiny(true,false),d);
    const rs_fold* sources[]{&donor};rs_scaffold_part p[2]{};f::tiny_parts(carrier,p);
    const auto denied=[&](const rs_fold* const* inputs,uint64_t n,request q){
      const auto r=run(carrier,inputs,n,q,f::tiny(),d,3,{}, {},false);CHECK(r.outcome==rs_scaffold_outcome::unavailable&&!r.report.bounds.seed_verification.completed);};
    const auto saved=p[0];p[0].cut=carrier.root();denied(sources,1,{p,2});p[0]=saved;
    p[0].cut=f::cut(carrier,0,1);denied(sources,1,{p,2});p[0]=saved;
    p[0].cut=carrier.node_count();denied(sources,1,{p,2});p[0]=saved;
    p[1]=p[0];denied(sources,1,{p,2});f::tiny_parts(carrier,p);
    p[0].partition=2;denied(sources,1,{p,2});p[0]=saved;
    p[0].left=1;denied(sources,1,{p,2});p[0]=saved;
    p[0].right=1;denied(sources,1,{p,2});p[0]=saved;
    denied(nullptr,1,{p,2});denied(sources,1,{nullptr,2});
    denied(sources,1,{nullptr,0,true,0,5});denied(sources,1,{nullptr,0,true,5,3});
    // Carrier abcd exists but donor P1 lacks it. Explicit selection rejects;
    // automatic selection excludes it only after full compatibility.
    p[0].cut=f::cut(carrier,0,4);denied(sources,1,{p,1});f::tiny_parts(carrier,p);
    for(unsigned which=0;which<4;++which){auto wrong=d;
      if(which==0)wrong.masks[0][0]=4;else if(which==1)wrong.reference[0]=1;else if(which==2)wrong.identity="other-reference";else wrong.wrong_name=true;
      rs_fold bad{};f::initialize(bad,owners,f::tiny(true,false),wrong);const rs_fold* inputs[]{&bad};denied(inputs,1,{nullptr,0,true,4,4});
    }
    // Construction provenance may differ while the actual objective matches.
    rs_fold normalized{};f::initialize(normalized,owners,f::tiny(true,false),d,storage_backend::chain,false,rs_normalization::lexical_left_comb);
    const rs_fold* different[]{&normalized};run(carrier,different,1,{p,2},f::tiny(),d,3);
    memory_budget domain{64*f::mib},query{64*f::mib},output{32*f::mib};
    for(unsigned alias=0;alias<6;++alias){rs_fold result{};rs_chart_metrics r{};error e{};rs_chart_trace t{alias==2?domain:output};const auto before=owners.current();
      CHECK(invoke(carrier,sources,1,{p,2},result,{.memory=alias==1?&domain:alias==3?&owners:alias==4?&query:&output},domain,alias==0?domain:query,{},r,e,(alias==2||alias==5)?&t:nullptr)==rs_scaffold_outcome::unavailable);
      CHECK(!result.usable()&&!r.bounds.witness_verified&&!r.bounds.seed_verification.completed&&owners.current()==before&&!domain.current()&&!query.current()&&!output.current());
    }
    {rs_chart_metrics r{};error e{};CHECK(invoke(carrier,sources,1,{p,2},carrier,{.memory=&output},domain,query,{},r,e,nullptr)==rs_scaffold_outcome::unavailable);
      f::exact(carrier,f::tiny(),d);CHECK(!domain.current()&&!query.current()&&!output.current());}
    rs_fold alias{};error e{};CHECK(alias.share_from(donor,e));const rs_fold* repeated[]{&donor,&alias};
    const auto shared=run(carrier,repeated,2,{p,2},f::tiny(),d,3);CHECK(shared.report.bounds.derivations==4);
  }CHECK(!owners.current());
}
void censors(){
  stage="partial classes, one-output overlap, actual verified identity retention and bounded work prefixes";
  const auto d=f::tiny_data();memory_budget owners{64*f::mib};{
    rs_fold carrier{},donor{};f::initialize(carrier,owners,f::tiny(),d);f::initialize(donor,owners,f::tiny(true,false),d);const rs_fold* sources[]{&donor};
    rs_scaffold_part p[2]{};f::tiny_parts(carrier,p);p[1].partition=1;const auto want=f::tiny(false,false);
    rs_part_family_limits limits{};limits.kernel.tile_classes=1;
    const auto full=run(carrier,sources,1,{p,2},want,d,3,limits);rs_scaffold_part identity[2]{};f::tiny_parts(carrier,identity);
    const auto seed=run(carrier,sources,1,{identity,2},f::tiny(),d,3,limits);CHECK(full.output_peak>seed.output_peak&&seed.output_peak);
    allowance overlap{};overlap.output=seed.output_peak;
    const auto retained_point=run(carrier,sources,1,{p,2},f::tiny(),d,3,limits,overlap,false);
    CHECK(retained_point.outcome==rs_scaffold_outcome::retained_incomplete&&retained_point.report.bounds.returned_identity&&
      !retained_point.report.bounds.requested_complete&&retained_point.report.bounds.upper_bound==5&&retained_point.report.bounds.verification.ua_score==0);
    for(unsigned field=0;field<4;++field){allowance bytes{};if(field==0)bytes.domain=0;else if(field==1)bytes.query=0;else if(field==2)bytes.output=0;else bytes.trace=0;
      const auto r=run(carrier,sources,1,{p,2},f::tiny(),d,3,limits,bytes,false);CHECK(r.outcome==rs_scaffold_outcome::unavailable&&!r.report.bounds.seed_verification.completed);}
    auto capped=limits;capped.kernel.max_classes=1;CHECK(run(carrier,sources,1,{p,2},f::tiny(),d,3,capped,{},false).outcome==rs_scaffold_outcome::unavailable);
    capped=limits;capped.kernel.work.max_work=0;CHECK(run(carrier,sources,1,{p,2},f::tiny(),d,3,capped,{},false).outcome==rs_scaffold_outcome::unavailable);
    ogi::stop_source stop{};CHECK(stop.request_stop());capped=limits;capped.kernel.cancellation=stop.get_token();
    const auto cancelled=run(carrier,sources,1,{p,2},f::tiny(),d,3,capped,{},false);CHECK(cancelled.outcome==rs_scaffold_outcome::unavailable&&cancelled.report.cancelled);
    // Two bounded searches find actual operation boundaries, never scientific
    // values or a favourable result. Each censor call is logged separately.
    uint64_t low{},high=full.report.work;unsigned iterations{};
    while(low+1<high){CHECK(++iterations<=64);++probes;const auto mid=low+(high-low)/2;capped=limits;capped.kernel.work.max_work=mid;
      const auto r=run(carrier,sources,1,{p,2},f::tiny(),d,3,capped,{},false);CHECK(r.outcome!=rs_scaffold_outcome::complete);
      if(r.report.bounds.witness_verified)high=mid;else low=mid;}
    capped=limits;capped.kernel.work.max_work=high;const auto first=run(carrier,sources,1,{p,2},f::tiny(),d,3,capped,{},false);
    CHECK(first.outcome==rs_scaffold_outcome::retained_incomplete&&first.report.bounds.returned_identity&&first.report.bounds.upper_bound==5&&!first.report.bounds.lower_bound_available);
    low=high;high=full.report.work;iterations=0;
    while(low+1<high){CHECK(++iterations<=64);++probes;const auto mid=low+(high-low)/2;capped=limits;capped.kernel.work.max_work=mid;
      const auto r=run(carrier,sources,1,{p,2},f::tiny(),d,3,capped,{},false);CHECK(r.outcome!=rs_scaffold_outcome::complete);
      if(r.report.bounds.envelope_classes_completed)high=mid;else low=mid;}
    capped=limits;capped.kernel.work.max_work=high;const auto partial=run(carrier,sources,1,{p,2},f::tiny(),d,3,capped,{},false);
    CHECK(partial.outcome==rs_scaffold_outcome::retained_incomplete&&partial.report.bounds.envelope_classes_completed==1&&
      !partial.report.bounds.lower_bound_available&&!partial.report.bounds.lower_bound&&partial.report.bounds.returned_identity);
  }CHECK(!owners.current());
}
void retirement(){
  stage="map and source owners retire before owned selected witness";
  memory_budget source{64*f::mib},domain{64*f::mib},query{64*f::mib},output{32*f::mib},metadata{8*f::mib};const auto d=f::tiny_data();
  {rs_fold result{};rs_chart_trace trace{metadata};{
      rs_fold carrier{},donor{};f::initialize(carrier,source,f::tiny(),d);f::initialize(donor,source,f::tiny(true,false),d,storage_backend::chain,true);
      const rs_fold* sources[]{&donor};rs_scaffold_part p[2]{};f::tiny_parts(carrier,p,true);p[0].partition=1;rs_chart_metrics r{};error e{};
      CHECK(invoke(carrier,sources,1,{p,2},result,{.memory=&output},domain,query,{},r,e,&trace)==rs_scaffold_outcome::complete&&r.bounds.upper_bound==3);
      CHECK(!domain.current()&&!query.current());
    }CHECK(trace.completed&&trace.hierarchy.size()==2&&trace.hierarchy[0].parent==1&&trace.hierarchy[1].parent==f::none);
    f::verified(result,f::tiny(false,false),d);trace.reset();CHECK(!metadata.current());
  }CHECK(!source.current()&&!domain.current()&&!query.current()&&!output.current()&&!metadata.current());
}
}
int main(){
  tiny_language(storage_backend::chain,false);tiny_language(storage_backend::cdra,true);six_language();geometry_and_overflow();reductions();invalid_and_aliases();censors();retirement();
  CHECK(calls==318+probes&&completed==285&&calls==completed+retained+unavailable&&f::fresh_scores==completed+retained);
  printf("PASS: chart native actual_calls=%llu complete=%llu retained_incomplete=%llu unavailable=%llu bounded_probes=%llu external_owned_scores=%llu; nested sevenleaf5/4/3/6, raw256/physical16, actualN65, full-class bounds and source-independent ownership\n",
    (unsigned long long)calls,(unsigned long long)completed,(unsigned long long)retained,(unsigned long long)unavailable,(unsigned long long)probes,(unsigned long long)f::fresh_scores);
}
