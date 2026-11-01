#include <ogi_phylo/rs_part_family.hpp>
#include "rs_part_bank_triple_bnb_fixture.hpp"
using namespace ogi_phylo;
namespace {
namespace k=rs_part_bank_triple_bnb_test;namespace f=k::f;namespace h=k::h;namespace l=larch3;
constexpr uint64_t mib=f::mib,none=f::none;
const char* phase="setup";
[[noreturn]]void failure(const char* text,int line){fprintf(stderr,"first B profile:%d %s phase=%s\n",line,text,phase);abort();}
#define CHECK(x) do{if(!(x))failure(#x,__LINE__);}while(false)
enum class mode{d8,b3,a3,b_row,only_a,only_b,tie,reverse};
struct scene{mode kind{mode::d8};storage_backend storage{storage_backend::chain};};
bool partitioned(scene s){return s.kind==mode::a3||s.kind==mode::b3||s.kind==mode::b_row;}
unsigned da(scene s){return s.kind==mode::only_b?1:s.kind==mode::a3?3:2;}
unsigned db(scene s){return s.kind==mode::only_a?1:s.kind==mode::b3?3:2;}
unsigned sources(scene s){return s.kind==mode::a3||s.kind==mode::b3?4:3;}
uint64_t classes(scene s){return s.kind==mode::tie?1:7;}
f::tree raw(scene s,unsigned a,unsigned b,unsigned c,bool donor=false){
  if(s.kind==mode::reverse)return f::display(1-a,1-b,1-c,donor);
  auto out=f::display(a?1:0,s.kind==mode::b_row&&b?2:b,c,donor,partitioned(s));
  // A1 is the changed left option in original partition0; A2 is the
  // distinct nonzero partition(0,0), with the same scalar inside costs.
  if(s.kind==mode::a3&&a==1){auto& node=out.nodes[unsigned(out.anchor[0])];const auto left=node.left;node.left=node.right;node.right=left;}
  return out;
}
struct truth{uint64_t total{none},ua{},ordinal{},gains{};unsigned a{},b{},c{};};
truth oracle(scene s){truth out{};const auto data=f::observations(s.kind==mode::tie);for(unsigned a=0;a<da(s);++a)for(unsigned b=0;b<db(s);++b)for(unsigned c=0;c<2;++c){const auto v=f::full_score(raw(s,a,b,c),data);if(v.total<out.total){const auto gains=out.gains+uint64_t(out.total!=none);out={v.total,v.ua,(uint64_t(a)*db(s)+b)*2+c,gains,a,b,c};}}
  if(s.kind==mode::tie)CHECK(out.total==2&&out.ua==1&&!out.ordinal);
  else if(s.kind==mode::reverse)CHECK(out.total==17&&out.ua==2&&!out.ordinal);
  else if(s.kind==mode::only_a||s.kind==mode::only_b)CHECK(out.total==20&&out.ua==2&&out.ordinal==1);
  else CHECK(out.total==17&&out.ua==2&&out.ordinal==(s.kind==mode::b3?9u:7u));return out;
}
rs_part_pair_choice choice(scene s,unsigned axis,uint64_t n){
  if(!partitioned(s))return {0,axis==2?0:n,axis==2?n:0,n};
  if(axis==0){if(s.kind==mode::a3)return n==2?rs_part_pair_choice{1,0,0,n}:rs_part_pair_choice{0,n,0,n};return {n,0,0,n};}
  if(axis==1&&s.kind==mode::b_row)return {n,0,0,n};
  if(axis==1)return n==2?rs_part_pair_choice{1,0,0,n}:rs_part_pair_choice{0,n,0,n};
  return {n,0,0,n};
}
rs_part_family_limits policy(uint64_t width){rs_part_family_limits out{};out.kernel.tile_classes=width;return out;}
load_options load(memory_budget& memory,scene s){return {.memory=&memory,.storage=s.storage,.max_nodes=27,.max_edges=26};}
uint64_t output_cap(scene s){return s.storage==storage_backend::cdra?2*mib:mib;}
struct result{rs_part_family_metrics b{},c{};rs_part_triple_metrics q{};rs_part_triple_global_metrics g{};};
uint64_t work(const result& r){return r.b.work+r.c.work+r.q.work;}
void phases(const result& r){const auto& q=r.q;const auto& g=r.g;CHECK(q.work==q.identity_work+g.control_work+g.ab_work+g.c_selector_work+g.c_preparation_work+g.c_correspondence_work+g.bound_work+g.candidate_score_work+g.incumbent_work+q.final_work&&q.candidate_work==g.candidate_score_work&&g.a_profile_work<=g.c_context_work+g.control_work&&g.b_profile_work<=g.c_context_work+g.control_work);}
void zero_profile(const rs_part_triple_global_metrics& g){CHECK(!g.a_profile_fills&&!g.a_profile_hits&&!g.a_profile_capture_classes&&!g.a_profile_replay_classes&&!g.a_profile_work&&!g.a_profile_peak_payload_bytes&&!g.a_profile_peak_charge_bytes&&!g.a_profile_retirements&&!g.b_profile_fills&&!g.b_profile_hits&&!g.b_profile_capture_classes&&!g.b_profile_replay_classes&&!g.b_profile_work&&!g.b_profile_peak_payload_bytes&&!g.b_profile_peak_charge_bytes&&!g.b_profile_retirements);}
void withdrawn(const rs_fold& out,const result& r){CHECK(!out.usable()&&!r.q.completed&&!r.q.optimal&&!r.q.verified&&!r.q.score&&!r.q.ua_score&&r.q.selected_derivation==none&&!r.q.identity_verification.completed&&!r.q.verification.completed);phases(r);}
void complete(const result& r,scene s,bool owning){
  const auto want=oracle(s);const auto& q=r.q;const auto& g=r.g;const uint64_t C=classes(s),S=uint64_t(da(s))*db(s),whole=119*C;
  phases(r);CHECK(q.prepared&&q.completed&&q.verified&&q.optimal&&q.score==want.total&&q.ua_score==want.ua&&q.selected_derivation==want.ordinal&&q.derivations==S*2&&q.side_derivations[0]==da(s)&&q.side_derivations[1]==db(s)&&q.side_derivations[2]==2&&q.candidates_scored+g.covered_derivations==q.derivations);
  CHECK(q.identity_verifications==1&&q.identity_verification.completed&&q.identity_work==whole&&q.verification.completed&&q.verification.work==whole&&q.incumbents_verified==want.gains&&g.provisional_gains==want.gains&&q.materialized_nodes==27*(S+want.gains));
  CHECK(g.prefixes_started==S&&g.prefixes_completed==S&&g.original_ab_reuses==1&&g.c_rebuilds==S-1&&!g.c_preparation_seed_verifications&&!g.ab_verification_work);
  const unsigned at[]{want.a,want.b,want.c};for(unsigned i=0;i<3;++i){const auto expected=choice(s,i,at[i]);CHECK(q.selected[i].partition==expected.partition&&q.selected[i].left==expected.left&&q.selected[i].right==expected.right&&q.selected[i].derivation==expected.derivation);}
  if(!owning){zero_profile(g);CHECK(g.c_context_reused_forms==7*(S-1)&&g.c_context_evaluated_forms==21*(S-1));return;}
  const uint64_t groups=db(s)>1?da(s)-1:0,hits=groups*(db(s)>1?db(s)-2:0),bfills=groups?1:0,bhits=groups;
  CHECK(g.a_profile_fills==groups&&g.a_profile_hits==hits&&g.a_profile_capture_classes==groups*C&&g.a_profile_replay_classes==hits*C&&g.a_profile_retirements==groups&&g.a_profile_peak_payload_bytes==(groups?32*C:0)&&g.a_profile_work>0);
  CHECK(g.c_context_inside_reuses==S-1&&g.c_context_reused_forms==14*(S-1)&&g.c_context_evaluated_forms==15*(S-1)&&g.c_context_reused_classes==2*C*(S-1));
  if(groups)CHECK(g.a_profile_peak_charge_bytes>g.a_profile_peak_payload_bytes);else CHECK(!g.a_profile_peak_charge_bytes);
  CHECK(g.b_profile_fills==bfills&&g.b_profile_hits==bhits&&g.b_profile_capture_classes==bfills*C&&g.b_profile_replay_classes==bhits*C&&g.b_profile_retirements==bfills&&g.b_profile_peak_payload_bytes==(bfills?32*C:0)&&g.b_profile_work>0);
  if(bfills)CHECK(g.b_profile_peak_charge_bytes>g.b_profile_peak_payload_bytes);else CHECK(!g.b_profile_peak_charge_bytes);
  CHECK(r.b.prepared&&r.c.prepared&&!r.b.seed_verified&&!r.c.seed_verified&&!r.b.seed_verification.work&&!r.c.seed_verification.work&&r.b.context.node_class_cells==27*C&&!r.c.context.node_class_cells);
}
void prepare(rs_part_family& out,const rs_fold& original,unsigned side,const rs_fold*const* donors,size_t count,scene s,memory_budget& memory,memory_budget& query){error e{};rs_part_family_metrics r{};CHECK(partitioned(s)?out.initialize_partitioned(original,f::cut(original,side),donors,count,memory,query,policy(4),r,e):out.initialize(original,f::cut(original,side),donors,count,memory,query,policy(4),r,e));CHECK(r.prepared&&r.seed_verified&&r.seed_verification.completed&&r.seed_verification.work==119*classes(s)&&!query.current());}
bool invoke(const rs_part_family& a,const rs_fold& original,const rs_fold*const* donors,size_t count,scene s,rs_fold& out,memory_budget& output,memory_budget& working,memory_budget& family,memory_budget& query,rs_part_family_limits limits,result& r,error& e){const auto C=f::selector(2);return a.prepare_and_optimize_disjoint_global_bnb(f::cut(original,1),f::cut(original,2),donors,count,C.leaves,C.descendant,partitioned(s),out,load(output,s),load(working,s),family,query,limits,r.b,r.c,r.q,r.g,e);}
void bytes(const void* p){for(unsigned i=0;i<23;++i)CHECK(static_cast<const uint8_t*>(p)[i]==0x5a);}
struct observation{result report{};bool ok{};errc code{};uint64_t peaks[4]{},baselines[4]{};};
observation probe(const rs_part_family& a,const rs_fold& original,const rs_fold*const* donors,size_t count,scene s,uint64_t width,uint64_t cap=none,const uint64_t* capacities=nullptr){
  memory_budget working{capacities?capacities[0]:8*mib},family{capacities?capacities[1]:64*mib},query{capacities?capacities[2]:8*mib},output{capacities?capacities[3]:output_cap(s)};memory_budget* budgets[]{&working,&family,&query,&output};void* kept[4]{};error e{};observation observed{};
  for(unsigned i=0;i<4;++i){kept[i]=budgets[i]->allocate(23,e);CHECK(kept[i]);memset(kept[i],0x5a,23);observed.baselines[i]=budgets[i]->current();}
  {rs_fold out{};auto limits=policy(width);limits.kernel.work.max_work=cap;observed.ok=invoke(a,original,donors,count,s,out,output,working,family,query,limits,observed.report,e);observed.code=e.code;CHECK(work(observed.report)<=cap);
    for(unsigned i=0;i<4;++i)observed.peaks[i]=budgets[i]->peak();
    if(observed.ok){complete(observed.report,s,true);CHECK(observed.report.q.output_baseline_bytes==observed.baselines[3]&&observed.report.g.a_profile_peak_charge_bytes<=observed.peaks[2]-observed.baselines[2]&&observed.report.g.b_profile_peak_charge_bytes<=observed.peaks[2]-observed.baselines[2]);const auto want=oracle(s);f::verified(out,raw(s,want.a,want.b,want.c),f::observations(s.kind==mode::tie),{want.total,want.ua});}
    else{CHECK(e.code==errc::resource_limit);withdrawn(out,observed.report);}
  }
  for(unsigned i=0;i<4;++i){CHECK(budgets[i]->current()==observed.baselines[i]);bytes(kept[i]);budgets[i]->deallocate(kept[i]);CHECK(!budgets[i]->current());}return observed;
}
uint64_t milestone(const observation& r,unsigned stage){return stage<2?r.report.g.b_profile_capture_classes:stage==2?r.report.g.b_profile_replay_classes:r.report.g.b_profile_hits;}
void limits_and_partial(const rs_part_family& a,const rs_fold& original,const rs_fold*const* donors,size_t count,scene s,const observation& full){
  phase="same owning operation four charged budget planes and cumulative exact/one-less";
  for(unsigned kind=0;kind<5;++kind)for(unsigned exact=0;exact<2;++exact){uint64_t capacities[]{8*mib,64*mib,8*mib,output_cap(s)};uint64_t cap=none;if(kind<4)capacities[kind]=full.peaks[kind]-uint64_t(!exact);else cap=work(full.report)-uint64_t(!exact);const auto r=probe(a,original,donors,count,s,1,cap,capacities);CHECK(r.ok==bool(exact));if(kind==4&&!exact){CHECK(r.report.g.a_profile_fills==1&&!r.report.g.a_profile_hits&&!r.report.g.a_profile_replay_classes&&r.report.g.a_profile_retirements==1&&r.report.g.b_profile_fills==1&&r.report.g.b_profile_hits==1&&r.report.g.b_profile_capture_classes==7&&r.report.g.b_profile_replay_classes==7&&r.report.g.b_profile_retirements==1&&r.report.q.final_work>0);}}
  phase="finite same-operation prefix caps distinguish partial rows from committed profile";
  uint64_t previous{};for(unsigned stage=0;stage<4;++stage){const uint64_t required=stage==1?7:1;uint64_t lo{},hi=work(full.report);while(lo<hi){const auto mid=lo+(hi-lo)/2;const auto r=probe(a,original,donors,count,s,1,mid);if(milestone(r,stage)>=required)hi=mid;else lo=mid+1;}
    const auto r=probe(a,original,donors,count,s,1,lo);CHECK(lo>previous&&lo<work(full.report)&&!r.ok&&r.report.g.b_profile_retirements==1&&r.report.g.b_profile_peak_payload_bytes==224&&r.report.g.b_profile_peak_charge_bytes>224);previous=lo;
    if(stage==0)CHECK(r.report.g.b_profile_capture_classes==1&&!r.report.g.b_profile_fills&&!r.report.g.b_profile_replay_classes&&!r.report.g.b_profile_hits&&!r.report.g.a_profile_fills&&!r.report.g.a_profile_retirements&&r.report.g.prefixes_completed==1);
    if(stage==1)CHECK(r.report.g.b_profile_capture_classes==7&&!r.report.g.b_profile_fills&&!r.report.g.b_profile_replay_classes&&!r.report.g.b_profile_hits&&!r.report.g.a_profile_fills&&!r.report.g.a_profile_retirements&&r.report.g.prefixes_completed==1);
    if(stage==2)CHECK(r.report.g.b_profile_capture_classes==7&&r.report.g.b_profile_fills==1&&r.report.g.b_profile_replay_classes==1&&!r.report.g.b_profile_hits&&r.report.g.a_profile_fills==1&&!r.report.g.a_profile_hits&&!r.report.g.a_profile_replay_classes&&r.report.g.a_profile_retirements==1&&r.report.g.prefixes_completed==3);
    if(stage==3)CHECK(r.report.g.b_profile_capture_classes==7&&r.report.g.b_profile_fills==1&&r.report.g.b_profile_replay_classes==7&&r.report.g.b_profile_hits==1&&r.report.g.a_profile_fills==1&&!r.report.g.a_profile_hits&&!r.report.g.a_profile_replay_classes&&r.report.g.a_profile_retirements==1&&r.report.g.prefixes_completed==3);
  }
  phase="pre-profile cancellation/class/cut/alias failures publish no owner or scalar authority";
  for(unsigned kind=0;kind<4;++kind){memory_budget output{mib},working{8*mib},family{64*mib},query{8*mib};error e{};ogi::stop_source stop{};auto limits=policy(1);if(!kind){CHECK(stop.request_stop());limits.kernel.cancellation=stop.get_token();}if(kind==1)limits.kernel.max_classes=6;
    {rs_fold out{};result r{};const auto C=f::selector(2);CHECK(!a.prepare_and_optimize_disjoint_global_bnb(f::cut(original,kind==2?0:1),f::cut(original,2),donors,count,C.leaves,C.descendant,false,out,load(output,s),load(working,s),kind==3?query:family,query,limits,r.b,r.c,r.q,r.g,e));CHECK(e.code==(kind==2?errc::unsupported:kind==3?errc::invalid_graph:errc::resource_limit));withdrawn(out,r);zero_profile(r.g);if(!kind)CHECK(r.q.cancelled);}
    CHECK(!output.current()&&!working.current()&&!family.current()&&!query.current());
  }
}
void controls(const rs_part_family& a,const rs_part_family& b,const rs_part_family& c,const rs_fold*const* donors,size_t count,scene s){phase="held public verified-family global and exhaustive whole controls";memory_budget output{output_cap(s)},working{8*mib},family{64*mib},query{8*mib};error e{};const auto C=f::selector(2);const auto want=oracle(s);
  {rs_fold out{};result r{};CHECK(a.optimize_disjoint_global_bnb(b,c,donors,count,C.leaves,C.descendant,partitioned(s),out,load(output,s),load(working,s),family,query,policy(4),r.q,r.g,e));complete(r,s,false);f::verified(out,raw(s,want.a,want.b,want.c),f::observations(s.kind==mode::tie),{want.total,want.ua});}
  {rs_fold out{};rs_part_triple_metrics r{};CHECK(a.optimize_disjoint(b,c,out,load(output,s),query,policy(4).kernel,100000,r,e)&&r.score==want.total&&r.ua_score==want.ua&&r.selected_derivation==want.ordinal);}
  CHECK(!output.current()&&!working.current()&&!family.current()&&!query.current());
}
void run(const char*const* paths,scene s){
  const auto data=f::observations(s.kind==mode::tie);const auto want=oracle(s);f::write(paths[0],raw(s,0,0,0),data);f::write(paths[1],raw(s,0,0,1,true),data,true);f::write(paths[2],raw(s,da(s)>1?1:0,db(s)>1?1:0,0,true),data);if(sources(s)==4)f::write(paths[3],raw(s,s.kind==mode::a3?2:0,s.kind==mode::a3?1:2,0,true),data,true);
  memory_budget source_memory{64*mib},final_memory{output_cap(s)};
  {auto options=f::options(s.storage);options.output_bytes=output_cap(s);l::workspace w{source_memory,options};rs_fold detached{};
    {error e{};rs_fold pins[4]{};unsigned indexes[]{0,1,2,3};if(s.kind==mode::b3&&s.storage==storage_backend::cdra){indexes[2]=3;indexes[3]=2;}const auto count=sources(s);for(unsigned i=0;i<count;++i){const auto object=h::load(w,i?"donor":"carrier",paths[indexes[i]]);CHECK(pins[i].share_from(*w.rs_fold_view(object,e),e)&&w.drop_rs_fold(object,e));}CHECK(!w.object_count()&&pins[0].observations().class_count()==classes(s));
      const rs_fold* donors[3]{};for(unsigned i=1;i<count;++i)donors[i-1]=&pins[i];memory_budget resident{64*mib},scratch{8*mib};rs_part_family a{},b{},c{};prepare(a,pins[0],0,donors,count-1,s,resident,scratch);prepare(b,pins[0],1,donors,count-1,s,resident,scratch);prepare(c,pins[0],2,donors,count-1,s,resident,scratch);const auto baseline=resident.current();
      phase="one retained first-B lane across A groups, literal first TOTAL/current UA, all classes once";
      const unsigned widths[]{1,4};for(auto width:widths){const auto full=probe(a,pins[0],donors,count-1,s,width);CHECK(full.ok&&resident.current()==baseline);if(width==1&&s.kind==mode::d8&&s.storage==storage_backend::chain)limits_and_partial(a,pins[0],donors,count-1,s,full);}
      controls(a,b,c,donors,count-1,s);
      {memory_budget working{8*mib},family{64*mib},query{8*mib};result r{};CHECK(invoke(a,pins[0],donors,count-1,s,detached,final_memory,working,family,query,policy(4),r,e));complete(r,s,true);CHECK(!working.current()&&!family.current()&&!query.current()&&resident.current()==baseline);}
    }
    phase="all source wrappers and families retired before owned final verification";CHECK(!w.object_count());f::verified(detached,raw(s,want.a,want.b,want.c),data,{want.total,want.ua});
  }CHECK(!source_memory.current()&&!final_memory.current());for(unsigned i=0;i<sources(s);++i)CHECK(!unlink(paths[i]));
}
}
int main(){char directory[]{"/tmp/ogi-first-B-profile-XXXXXX"};CHECK(mkdtemp(directory));char names[4][512]{};const char* paths[4]{};for(unsigned i=0;i<4;++i){snprintf(names[i],sizeof names[i],"%s/source%u.pb",directory,i);paths[i]=names[i];}run(paths,{});run(paths,{mode::b3,storage_backend::cdra});run(paths,{mode::a3,storage_backend::chain});run(paths,{mode::b_row,storage_backend::chain});run(paths,{mode::only_a,storage_backend::cdra});run(paths,{mode::only_b,storage_backend::chain});run(paths,{mode::tie,storage_backend::chain});run(paths,{mode::reverse,storage_backend::cdra});CHECK(!rmdir(directory));puts("one first-selected B profile across A groups, partial raw rows, current closure and owned whole authority");}
