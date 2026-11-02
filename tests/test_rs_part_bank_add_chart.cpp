#include "rs_part_bank_chart_fixture.hpp"
using namespace ogi_phylo;
namespace {
namespace g=rs_part_bank_chart_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;
uint64_t calls{},admissible{},negative{},failed{},probes{},fixed{},bounds_controls{},opt_controls{};const char* stage="start";
[[noreturn]]void die(const char* x,int line){fprintf(stderr,"chart admission native:%d %s stage=%s calls=%llu A=%llu N=%llu F=%llu probes=%llu\n",line,x,stage,(unsigned long long)calls,(unsigned long long)admissible,(unsigned long long)negative,(unsigned long long)failed,(unsigned long long)probes);abort();}
#define CHECK(x) do{if(!(x))die(#x,__LINE__);}while(false)
struct answer{bool ok{};rs_chart_source_metrics r{};uint64_t peak{};};
bool invoke(const rs_fold& carrier,const rs_fold*const* old,unsigned n,const rs_fold& incoming,rs_chart_band band,memory_budget& query,rs_part_family_limits limits,rs_chart_source_metrics& r,error& e,bool probe=false){
 ++calls;if(probe)++probes;else ++fixed;fprintf(stderr,"chart_admission_start call=%llu probe=%u old=%u band=%llu:%llu\n",(unsigned long long)calls,unsigned(probe),n,(unsigned long long)band.min_leaves,(unsigned long long)band.max_leaves);fflush(stderr);
 const bool ok=rs_part_family::inspect_chart_source(carrier,old,n,incoming,band,query,limits,r,e);if(ok&&r.admissible)++admissible;else if(ok)++negative;else ++failed;
 fprintf(stderr,"chart_admission_attempt call=%llu ok=%u admissible=%u completed=%u compatible=%u selected=%u preserved=%u duplicate=%u work=%llu map=%llu preservation=%llu dedup=%llu\n",(unsigned long long)calls,unsigned(ok),unsigned(r.admissible),unsigned(r.completed),unsigned(r.observations_compatible),unsigned(r.selection_completed),unsigned(r.preservation_completed),unsigned(r.whole_duplicate),(unsigned long long)r.work,(unsigned long long)r.map_work,(unsigned long long)r.preservation_work,(unsigned long long)r.duplicate_work);return ok;
}
answer inspect(const rs_fold& carrier,const rs_fold*const* old,unsigned n,const rs_fold& incoming,rs_chart_band band={3,6},rs_part_family_limits limits={},uint64_t bytes=64*f::mib,bool probe=false){
 memory_budget query{bytes};answer a{};error e{};a.ok=invoke(carrier,old,n,incoming,band,query,limits,a.r,e,probe);a.peak=query.peak();const auto& r=a.r;
 CHECK(!query.current()&&!query.scratch_current()&&r.work==r.control_work+r.compatibility_work+r.map_work+r.selection_work+r.preservation_work+r.duplicate_work&&r.work<=limits.kernel.work.max_work);
 if(a.ok)CHECK(r.completed&&r.status==rs_status::complete);else CHECK(!r.admissible);
 if(r.admissible)CHECK(r.observations_compatible&&r.selection_completed&&r.preservation_completed&&r.common_ports==r.preserved_ports&&r.missing_cut==__UINT64_MAX__);
 if(r.whole_duplicate)CHECK(r.admissible&&r.duplicate_source<=n);return a;
}
void controls(const rs_fold& carrier,const rs_fold& first,const rs_fold& incoming){
 stage="independent whole language inclusion raw4 to256, physical2 to16, held fresh13 witness";const auto data=b::observations();const rs_fold* old[]{&first},*now[]{&first,&incoming};
 const auto before=g::enumerate(false),after=g::enumerate(true);CHECK(before.raw==4&&before.physical==2&&before.best==14&&before.best_ua==2&&before.lower==14&&after.raw==256&&after.physical==16&&after.best==13&&after.best_ua==1&&after.lower==12);
 for(unsigned bits=0;bits<16;++bits)CHECK(!before.present[bits]||after.present[bits]);CHECK(f::oracle(b::display(15),data).total==14&&f::oracle(b::display(14),data).total==15&&f::oracle(b::display(1),data).total==15);
 constexpr bool enriched[]{false,true};for(bool added:enriched){memory_budget domain{64*f::mib},query{64*f::mib},output{32*f::mib},metadata{8*f::mib};{
  rs_fold point{};rs_chart_trace trace{metadata};rs_chart_metrics r{};error e{};++bounds_controls;fprintf(stderr,"chart_admission_bounds_start=%llu\n",(unsigned long long)bounds_controls);fflush(stderr);
  CHECK(rs_part_family::chart_bounds(carrier,added?now:old,added?2:1,rs_chart_band{3,6},point,{.memory=&output},domain,query,{},r,e,&trace)==rs_scaffold_outcome::complete&&r.bounds.derivations==(added?256u:4u)&&r.bounds.lower_bound==(added?12u:14u)&&r.bounds.upper_bound==14&&trace.completed&&trace.domain.parts.size()==6&&!r.unique_whole_count_available);
  for(unsigned i=0;i<6;++i)CHECK(trace.domain.parts[i].derivations==g::radix(added,i));g::verified(point,b::display(15),data);trace.reset();
 }CHECK(!domain.current()&&!query.current()&&!output.current()&&!metadata.current());}
 for(bool added:enriched){memory_budget domain{64*f::mib},query{64*f::mib},output{32*f::mib};{
  rs_fold point{};rs_chart_optimize_metrics r{};error e{};++opt_controls;fprintf(stderr,"chart_admission_opt_start=%llu\n",(unsigned long long)opt_controls);fflush(stderr);
  CHECK(rs_part_family::chart_optimize(carrier,added?now:old,added?2:1,rs_chart_band{3,6},point,{.memory=&output},domain,query,{},1000,1,r,e)==rs_scaffold_outcome::complete&&r.completed&&r.upper_bound==(added?13u:14u)&&r.initial.bounds.lower_bound==(added?12u:14u)&&r.improvements==unsigned(added)&&r.whole_scores_completed==unsigned(added));
  CHECK(r.stop==(added?rs_chart_optimize_stop::exhausted:rs_chart_optimize_stop::root_bound));g::verified(point,b::display(added?0:15),data);
 }CHECK(!domain.current()&&!query.current()&&!output.current());}
}
void positives(storage_backend backend){
 stage="native completed positive/earliest exact whole dedup and construction provenance";const auto data=b::observations();memory_budget owners{64*f::mib};{
  rs_fold carrier{},first{},incoming{},copy{},carrier_copy{};f::initialize(carrier,owners,b::display(15),data,backend);f::initialize(first,owners,b::display(14),data,backend,true);f::initialize(incoming,owners,b::display(1),data,backend);f::initialize(copy,owners,b::display(14),data,backend,true,rs_normalization::lexical_left_comb);f::initialize(carrier_copy,owners,b::display(15),data,backend,true);const rs_fold* old[]{&first},*all[]{&first,&incoming};const auto charge=owners.current();CHECK(!first.shares_backing(copy)&&!carrier.shares_backing(carrier_copy));
  auto a=inspect(carrier,old,1,incoming);CHECK(a.ok&&a.r.admissible&&!a.r.whole_duplicate&&a.r.source_count==1&&a.r.compatibility_checks==2&&a.r.common_ports==6&&a.r.preserved_ports==6);
  a=inspect(carrier,old,1,copy);CHECK(a.ok&&a.r.whole_duplicate&&a.r.duplicate_source==1);a=inspect(carrier,old,1,carrier_copy);CHECK(a.ok&&a.r.whole_duplicate&&a.r.duplicate_source==0);
  a=inspect(carrier,all,2,incoming);CHECK(a.ok&&a.r.whole_duplicate&&a.r.duplicate_source==2&&a.r.compatibility_checks==3);
  a=inspect(carrier,nullptr,0,incoming);CHECK(a.ok&&a.r.admissible&&a.r.compatibility_checks==1&&a.r.common_ports==6);
  if(backend==storage_backend::chain)controls(carrier,first,incoming);
  CHECK(owners.current()==charge);f::exact(carrier,b::display(15),data);f::exact(first,b::display(14),data);f::exact(incoming,b::display(1),data);
 }CHECK(!owners.current());
}
void negatives_and_caps(){
 stage="declared band and completed negatives differ from incomplete work/query/cancel";const auto data=b::observations();memory_budget owners{64*f::mib};{
  rs_fold carrier{},first{},incoming{},outside{},missing{},unready{};f::initialize(carrier,owners,b::display(15),data);f::initialize(first,owners,b::display(14),data);f::initialize(incoming,owners,b::display(1),data);f::initialize(outside,owners,b::comb(1),data);f::initialize(missing,owners,g::crossing(),data);const rs_fold* old[]{&first};
  auto a=inspect(carrier,old,1,outside,{3,3});CHECK(a.ok&&a.r.admissible&&a.r.common_ports==4&&a.r.preserved_ports==4);
  a=inspect(carrier,old,1,outside,{3,6});CHECK(a.ok&&!a.r.admissible&&a.r.observations_compatible&&a.r.selection_completed&&!a.r.preservation_completed&&a.r.common_ports==6&&a.r.missing_cut==f::cut(carrier,0,6));
  a=inspect(carrier,old,1,missing,{3,3});CHECK(a.ok&&!a.r.admissible&&a.r.observations_compatible&&a.r.missing_cut==f::cut(carrier,0,3));
  a=inspect(carrier,old,1,missing,{100,100});CHECK(a.ok&&a.r.admissible&&!a.r.common_ports&&!a.r.preserved_ports);
  for(unsigned which=0;which<4;++which){auto wrong=data;if(which==0)wrong.masks[0][0]=4;else if(which==1)wrong.reference[0]=1;else if(which==2)wrong.identity="foreign";else wrong.wrong_name=true;rs_fold other{};f::initialize(other,owners,b::display(1),wrong);a=inspect(carrier,old,1,other);CHECK(a.ok&&!a.r.admissible&&!a.r.observations_compatible&&!a.r.selection_completed&&!a.r.preservation_completed&&a.r.incompatible_source==2);}
  auto wrong=data;wrong.masks[0][0]=4;rs_fold other{};f::initialize(other,owners,b::display(14),wrong);const rs_fold* badold[]{&other};a=inspect(carrier,badold,1,incoming);CHECK(a.ok&&!a.r.admissible&&a.r.incompatible_source==1&&a.r.compatibility_checks==1);
  CHECK(!inspect(carrier,old,1,incoming,{0,6}).ok&&!inspect(carrier,old,1,incoming,{7,6}).ok&&!inspect(carrier,nullptr,1,incoming).ok&&!inspect(carrier,old,1,unready).ok);
  CHECK(!inspect(carrier,old,1,incoming,{3,6},{},0).ok);rs_part_family_limits cap{};cap.kernel.max_classes=1;CHECK(!inspect(carrier,old,1,incoming,{3,6},cap).ok);
  ogi::stop_source stop{};CHECK(stop.request_stop());cap={};cap.kernel.cancellation=stop.get_token();a=inspect(carrier,old,1,incoming,{3,6},cap);CHECK(!a.ok&&a.r.cancelled);
  error e{};rs_chart_source_metrics r{};const auto charge=owners.current();CHECK(!invoke(carrier,old,1,incoming,{3,6},owners,{},r,e)&&!r.admissible&&owners.current()==charge);
  const auto full=inspect(carrier,old,1,incoming);CHECK(full.ok);cap={};cap.kernel.work.max_work=0;CHECK(!inspect(carrier,old,1,incoming,{3,6},cap).ok);
  for(unsigned phase=0;phase<3;++phase){uint64_t low{},high=full.r.work;unsigned count{};const auto reached=[&](const answer& x){return phase==0?x.r.map_work>0:phase==1?x.r.preservation_work>0:x.r.duplicate_work>0;};
   while(low+1<high){CHECK(++count<=64);const auto mid=low+(high-low)/2;cap={};cap.kernel.work.max_work=mid;const auto x=inspect(carrier,old,1,incoming,{3,6},cap,64*f::mib,true);CHECK(!x.ok&&!x.r.admissible);if(reached(x))high=mid;else low=mid;}
   cap={};cap.kernel.work.max_work=high;a=inspect(carrier,old,1,incoming,{3,6},cap);CHECK(!a.ok&&!a.r.admissible&&reached(a));
  }
 }CHECK(!owners.current());
}
void retirement(){
 stage="admitted source roster supplies true owned point after every source wrapper retires";const auto data=b::observations();memory_budget owners{64*f::mib},domain{64*f::mib},query{64*f::mib},output{32*f::mib};{
  rs_fold point{};{rs_fold carrier{},first{},incoming{};f::initialize(carrier,owners,b::display(15),data);f::initialize(first,owners,b::display(14),data);f::initialize(incoming,owners,b::display(1),data);const rs_fold* all[]{&first,&incoming};rs_chart_optimize_metrics r{};error e{};++opt_controls;fprintf(stderr,"chart_admission_opt_start=%llu\n",(unsigned long long)opt_controls);fflush(stderr);CHECK(rs_part_family::chart_optimize(carrier,all,2,rs_chart_band{3,6},point,{.memory=&output},domain,query,{},1000,1,r,e)==rs_scaffold_outcome::complete&&r.upper_bound==13&&r.improvements==1);}
  CHECK(owners.current()>0&&!domain.current()&&!query.current());g::verified(point,b::display(),data);
 }CHECK(!owners.current()&&!domain.current()&&!query.current()&&!output.current());
}
}
int main(){positives(storage_backend::chain);positives(storage_backend::cdra);negatives_and_caps();retirement();CHECK(fixed==32&&calls==fixed+probes&&calls==admissible+negative+failed&&bounds_controls==2&&opt_controls==3&&g::fresh_scores==5);
 printf("PASS chart admission native calls=%llu fixed=%llu A=%llu N=%llu F=%llu probes=%llu held_bounds=%llu held_optimize=%llu external_scores=%llu\n",(unsigned long long)calls,(unsigned long long)fixed,(unsigned long long)admissible,(unsigned long long)negative,(unsigned long long)failed,(unsigned long long)probes,(unsigned long long)bounds_controls,(unsigned long long)opt_controls,(unsigned long long)g::fresh_scores);
}
