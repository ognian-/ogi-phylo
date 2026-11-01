#include <ogi_phylo/rs_part_family.hpp>
#include "rs_part_bank_triple_bnb_fixture.hpp"
using namespace ogi_phylo;
namespace {
namespace k=rs_part_bank_triple_bnb_test;
namespace f=k::f;
namespace h=k::h;
namespace l=larch3;
constexpr uint64_t mib=f::mib,none=f::none;
const char* phase="setup";
[[noreturn]] void owner_failure(const char* text,int line){fprintf(stderr,"owned global:%d %s phase=%s\n",line,text,phase);abort();}
#define CHECK(x) do{if(!(x))::owner_failure(#x,__LINE__);}while(false)
struct expected {uint64_t total{},ua{},ordinal{};unsigned a{},b{},c{};};
expected literal_minimum(const k::scene& s){
  expected result{none};const auto data=f::observations(s.tie);
  for(unsigned a=0;a<k::da(s);++a)for(unsigned b=0;b<k::db(s);++b)for(unsigned c=0;c<k::dc(s);++c){
    const auto score=f::full_score(k::raw(s,a,b,c),data);
    if(score.total<result.total)result={score.total,score.ua,(uint64_t(a)*k::db(s)+b)*k::dc(s)+c,a,b,c};
  }
  return result;
}
uint64_t output_cap(const k::scene& s){return s.storage==storage_backend::cdra?2*mib:mib;}
load_options load(memory_budget& memory,const k::scene& s){return {.memory=&memory,.storage=s.storage,.max_nodes=27,.max_edges=26};}
l::workspace_options workspace_options(const k::scene& s){auto out=f::options(s.storage);out.output_bytes=output_cap(s);return out;}
rs_part_family_limits limits(){rs_part_family_limits out{};out.kernel.tile_classes=4;return out;}
struct result {rs_part_family_metrics b{},c{};rs_part_triple_metrics q{};rs_part_triple_global_metrics g{};};
uint64_t work(const result& r){return r.b.work+r.c.work+r.q.work;}
void no_preparation_whole(const result& r){const rs_part_family_metrics* parts[]{&r.b,&r.c};for(const auto* p:parts)CHECK(!p->seed_verified&&!p->seed_verification.completed&&!p->seed_verification.work);}
void verified(const result& r,const k::scene& s){
  const auto wanted=literal_minimum(s);const uint64_t whole=119*(s.tie?1u:7u),D=uint64_t(k::da(s))*k::db(s)*k::dc(s);
  no_preparation_whole(r);CHECK(r.b.prepared&&r.c.prepared&&r.b.context.prepared&&r.c.context.prepared&&r.b.context.classes_completed==r.b.context.classes&&r.b.context.classes==r.q.classes&&r.c.context.classes_completed==r.c.context.classes&&r.c.context.classes==r.q.classes);
  CHECK(r.q.prepared&&r.q.completed&&r.q.optimal&&r.q.verified&&r.q.score==wanted.total&&r.q.ua_score==wanted.ua&&r.q.selected_derivation==wanted.ordinal&&r.q.derivations==D&&r.q.candidates_scored+r.g.covered_derivations==D);
  CHECK(r.q.identity_verifications==1&&r.q.identity_verification.completed&&r.q.identity_work==whole&&r.q.identity_verification.work==whole&&r.q.verification.completed&&r.q.verification.work==whole&&!r.g.c_preparation_seed_verifications);
  const rs_part_pair_choice wanted_choices[]{k::choice(s,0,wanted.a),k::choice(s,1,wanted.b),k::choice(s,2,wanted.c)};
  for(unsigned i=0;i<3;++i){const auto got=r.q.selected[i],want=wanted_choices[i];CHECK(got.partition==want.partition&&got.left==want.left&&got.right==want.right&&got.derivation==want.derivation);}
  CHECK(r.q.work==r.q.identity_work+r.g.control_work+r.g.ab_work+r.g.c_selector_work+r.g.c_preparation_work+r.g.c_correspondence_work+r.g.bound_work+r.g.candidate_score_work+r.g.incumbent_work+r.q.final_work);
}
void withdrawn(const rs_fold& out,const result& r){no_preparation_whole(r);CHECK(!out.usable()&&!r.q.completed&&!r.q.verified&&!r.q.score&&!r.q.ua_score&&r.q.selected_derivation==none&&!r.q.verification.completed&&!r.q.identity_verification.completed);}
void canary(const void* p){for(unsigned i=0;i<23;++i)CHECK(static_cast<const uint8_t*>(p)[i]==0x5a);}
void prepare(rs_part_family& out,const rs_fold& carrier,unsigned side,const rs_fold*const* donors,size_t count,const k::scene& s,memory_budget& family,memory_budget& query){
  error e{};rs_part_family_metrics r{};CHECK(s.partitioned?out.initialize_partitioned(carrier,f::cut(carrier,side),donors,count,family,query,limits(),r,e):out.initialize(carrier,f::cut(carrier,side),donors,count,family,query,limits(),r,e));
  CHECK(r.prepared&&r.seed_verified&&r.seed_verification.completed&&r.seed_verification.work==119*(s.tie?1u:7u)&&!query.current());
}
bool invoke(const rs_part_family& a,const rs_fold& original,const rs_fold*const* donors,size_t count,const k::scene& s,rs_fold& out,memory_budget& output,memory_budget& working,memory_budget& family,memory_budget& query,rs_part_family_limits policy,result& r,error& e){
  const auto selector=f::selector(2);return a.prepare_and_optimize_disjoint_global_bnb(f::cut(original,1),f::cut(original,2),donors,count,selector.leaves,selector.descendant,s.partitioned,out,load(output,s),load(working,s),family,query,policy,r.b,r.c,r.q,r.g,e);
}
result capped(const rs_part_family& a,const rs_fold& original,const rs_fold*const* donors,size_t count,const k::scene& s,uint64_t cap){
  memory_budget output{output_cap(s)},working{8*mib},family{64*mib},query{8*mib};error e{};result r{};
  {rs_fold out{};auto policy=limits();policy.kernel.work.max_work=cap;CHECK(!invoke(a,original,donors,count,s,out,output,working,family,query,policy,r,e)&&e.code==errc::resource_limit&&work(r)<=cap);withdrawn(out,r);}
  CHECK(!output.current()&&!working.current()&&!family.current()&&!query.current());return r;
}
void resources(const rs_part_family& a,const rs_fold& original,const rs_fold*const* donors,size_t count,const k::scene& s,const result& full,const uint64_t (&peaks)[4]){
  phase="same operation exact and one-less private/output/working/query/work budgets";
  for(unsigned kind=0;kind<10;++kind){error e{};memory_budget output{kind<2?peaks[0]-uint64_t(!(kind&1)):output_cap(s)},working{kind>=2&&kind<4?peaks[1]-uint64_t(!(kind&1)):8*mib},family{kind>=4&&kind<6?peaks[2]-uint64_t(!(kind&1)):64*mib},query{kind>=6&&kind<8?peaks[3]-uint64_t(!(kind&1)):8*mib};
    auto* om=output.allocate(23,e);auto* wm=working.allocate(23,e);CHECK(om&&wm);memset(om,0x5a,23);memset(wm,0x5a,23);const auto ob=output.current(),wb=working.current();
    {rs_fold out{};result r{};auto policy=limits();if(kind>=8)policy.kernel.work.max_work=work(full)-uint64_t(!(kind&1));const bool ok=invoke(a,original,donors,count,s,out,output,working,family,query,policy,r,e);
      if(kind&1){CHECK(ok&&work(r)==work(full));verified(r,s);}else{CHECK(!ok&&e.code==errc::resource_limit);withdrawn(out,r);}
    }
    CHECK(output.current()==ob&&working.current()==wb&&!family.current()&&!query.current());canary(om);canary(wm);output.deallocate(om);working.deallocate(wm);
  }
  phase="private preparation failure before global authority";
  {const auto r=capped(a,original,donors,count,s,full.b.work-1);CHECK(r.c.work>0&&r.c.context_work==r.c.work&&!r.b.prepared&&!r.c.prepared&&r.b.context.prepared==r.c.context.prepared&&!r.c.context.node_class_cells&&!r.q.work&&!r.q.identity_verifications&&!r.g.bounds);}
  {const auto r=capped(a,original,donors,count,s,full.b.work+full.c.work-1);CHECK(r.b.prepared&&!r.c.prepared&&r.b.context.prepared&&r.c.context.prepared&&r.b.context.classes_completed==full.b.context.classes&&r.c.context.classes_completed==full.c.context.classes&&r.b.context.node_class_cells==27*full.b.context.classes&&!r.c.context.node_class_cells&&!r.q.work&&!r.q.identity_verifications&&!r.g.bounds);}
  phase="first actual whole-query seed progress has no upper bound or rectangle";
  uint64_t low{},high=work(full)-1;unsigned probes{};
  while(low<high){CHECK(++probes<=64);const auto middle=low+(high-low)/2;const auto r=capped(a,original,donors,count,s,middle);if(r.q.identity_work)high=middle;else low=middle+1;}
  const auto first=capped(a,original,donors,count,s,low);CHECK(first.b.prepared&&first.c.prepared&&first.q.identity_work>0&&!first.q.identity_verifications&&!first.g.prefixes_started&&!first.g.bounds&&!first.g.covered_derivations);
  phase="nonfinal progress cannot publish an owned winner";
  const auto last=capped(a,original,donors,count,s,work(full)-1);CHECK(last.q.identity_verifications==1&&last.g.prefixes_completed==uint64_t(k::da(s))*k::db(s)&&last.q.final_work>0);
  phase="cancel/classes/product and donor admission preserve private-owner cleanup";
  for(unsigned kind=0;kind<5;++kind){memory_budget output{output_cap(s)},working{8*mib},family{64*mib},query{8*mib};error e{};ogi::stop_source stop{};auto policy=limits();
    if(!kind){CHECK(stop.request_stop());policy.kernel.cancellation=stop.get_token();}if(kind==1)policy.kernel.max_classes=6;if(kind==2)policy.max_derivations=7;if(kind==3)policy.max_sources=count-1;if(kind==4)policy.max_options=1;
    {rs_fold out{};result r{};CHECK(!invoke(a,original,donors,count,s,out,output,working,family,query,policy,r,e)&&e.code==errc::resource_limit);withdrawn(out,r);CHECK(!r.q.identity_verifications&&!r.g.bounds);if(!kind)CHECK(r.q.cancelled);}
    CHECK(!output.current()&&!working.current()&&!family.current()&&!query.current());
  }
}
void guards(const rs_part_family& a,const rs_fold& original,const rs_fold*const* donors,size_t count,const k::scene& s){
  phase="bad pending-source inputs, overlap, original identity and numerical withdrawal";const auto selector=f::selector(2);
  const auto reject=[&](uint64_t bcut,uint64_t ccut,const rs_fold*const* sources,size_t n,byte_view name,errc code,bool alias=false){memory_budget output{output_cap(s)},working{8*mib},family{64*mib},query{8*mib};error e{};
    {rs_fold out{};result r{};CHECK(!a.prepare_and_optimize_disjoint_global_bnb(bcut,ccut,sources,n,selector.leaves,name,s.partitioned,out,load(alias?query:output,s),load(working,s),family,query,limits(),r.b,r.c,r.q,r.g,e)&&e.code==code);withdrawn(out,r);}
    CHECK(!output.current()&&!working.current()&&!family.current()&&!query.current());
  };
  const auto B=f::cut(original,1),C=f::cut(original,2);
  reject(B,B,donors,count,selector.descendant,errc::unsupported);reject(f::cut(original,0),C,donors,count,selector.descendant,errc::unsupported);
  const rs_fold* nulls[]{nullptr};reject(B,C,nulls,1,selector.descendant,errc::invalid_graph);
  rs_fold unready{};const rs_fold* defaults[]{&unready};reject(B,C,defaults,1,selector.descendant,errc::unsupported);
  reject(B,C,donors,__SIZE_MAX__,selector.descendant,errc::resource_limit);
  reject(B,C,donors,count,f::text("missing_original_C_complete_name"),errc::unsupported);
  reject(B,C,donors,count,selector.descendant,errc::invalid_graph,true);
  {memory_budget output{output_cap(s)},working{8*mib},family{64*mib},query{8*mib};error e{};rs_fold out{};CHECK(out.share_from(original,e));result r{};
    CHECK(!invoke(a,original,donors,count,s,out,output,working,family,query,limits(),r,e)&&e.code==errc::invalid_graph&&out.usable()&&!work(r));
  }
}
void run(const char*const* paths,const k::scene& s){
  phase="literal original, C-only and AB donors";const auto data=f::observations(s.tie);const auto wanted=literal_minimum(s);
  f::write(paths[0],k::source_tree(s,0,0,0),data);f::write(paths[1],k::source_tree(s,0,0,1,true),data,true);f::write(paths[2],k::source_tree(s,1,1,0,true),data);if(s.twelve)f::write(paths[3],k::source_tree(s,0,2,0,true),data,true);
  memory_budget outer{64*mib},detached_output{output_cap(s)};
  {l::workspace w{outer,workspace_options(s)};rs_fold detached{};{
    error e{};rs_fold pins[4]{};unsigned indexes[4]{0},count=1;
    if(!s.identity_c)indexes[count++]=1;if(!s.only_c){if(s.twelve&&s.storage==storage_backend::cdra)indexes[count++]=3;indexes[count++]=2;if(s.twelve&&s.storage==storage_backend::chain)indexes[count++]=3;}
    for(unsigned i=0;i<count;++i){const auto source=h::load(w,i?"donor":"carrier",paths[indexes[i]]);CHECK(pins[i].share_from(*w.rs_fold_view(source,e),e)&&w.drop_rs_fold(source,e));}
    const rs_fold* donors[3]{};for(unsigned i=1;i<count;++i)donors[i-1]=&pins[i];memory_budget resident{64*mib},scratch{8*mib};rs_part_family a{},b{},c{};
    prepare(a,pins[0],0,donors,count-1,s,resident,scratch);prepare(b,pins[0],1,donors,count-1,s,resident,scratch);prepare(c,pins[0],2,donors,count-1,s,resident,scratch);const auto resident_baseline=resident.current();
    phase="public ready-original and exhaustive whole authority remain controls";rs_part_triple_metrics ready{};rs_part_triple_global_metrics global{};
    {memory_budget output{output_cap(s)},working{8*mib},family{64*mib},query{8*mib};rs_fold out{};const auto C=f::selector(2);
      CHECK(a.optimize_disjoint_global_bnb(b,c,donors,count-1,C.leaves,C.descendant,s.partitioned,out,load(output,s),load(working,s),family,query,limits(),ready,global,e));
      CHECK(ready.identity_verifications==1&&ready.score==wanted.total&&ready.ua_score==wanted.ua&&ready.selected_derivation==wanted.ordinal);
      f::verified(out,k::raw(s,wanted.a,wanted.b,wanted.c),data,{wanted.total,wanted.ua});
    }
    {memory_budget output{output_cap(s)},query{8*mib};rs_fold out{};rs_part_triple_metrics off{};
      CHECK(a.optimize_disjoint(b,c,out,load(output,s),query,limits().kernel,100000,off,e)&&off.score==wanted.total&&off.ua_score==wanted.ua&&off.selected_derivation==wanted.ordinal);
      f::verified(out,k::raw(s,wanted.a,wanted.b,wanted.c),data,{wanted.total,wanted.ua});
    }
    phase="one owning operation, zero separate B/C wholes and one fresh global whole";
    memory_budget output{output_cap(s)},working{8*mib},family{64*mib},query{8*mib};auto* om=output.allocate(23,e);auto* wm=working.allocate(23,e);CHECK(om&&wm);memset(om,0x5a,23);memset(wm,0x5a,23);const auto ob=output.current(),wb=working.current();result full{};uint64_t peaks[4]{};
    {rs_fold out{};CHECK(invoke(a,pins[0],donors,count-1,s,out,output,working,family,query,limits(),full,e));verified(full,s);
      CHECK(full.q.candidates_scored==ready.candidates_scored&&full.g.covered_derivations==global.covered_derivations&&full.g.bounds==global.bounds&&full.q.incumbents_verified==ready.incumbents_verified&&full.q.materialized_nodes==ready.materialized_nodes&&full.q.materialized_clade_members==ready.materialized_clade_members&&full.q.topology_copy_bytes==ready.topology_copy_bytes);
      CHECK(full.q.output_baseline_bytes==ob&&working.current()==wb&&!family.current()&&!query.current()&&resident.current()==resident_baseline);
      peaks[0]=output.peak();peaks[1]=working.peak();peaks[2]=family.peak();peaks[3]=query.peak();
      f::verified(out,k::raw(s,wanted.a,wanted.b,wanted.c),data,{wanted.total,wanted.ua});
    }
    CHECK(output.current()==ob&&working.current()==wb&&!family.current()&&!query.current());canary(om);canary(wm);output.deallocate(om);working.deallocate(wm);
    if(s.storage==storage_backend::chain&&!s.partitioned&&!s.twelve&&!s.tie&&!s.reverse&&!s.only_c&&!s.identity_c){resources(a,pins[0],donors,count-1,s,full,peaks);guards(a,pins[0],donors,count-1,s);}
    result final{};CHECK(invoke(a,pins[0],donors,count-1,s,detached,detached_output,working,family,query,limits(),final,e));verified(final,s);
    CHECK(!working.current()&&!family.current()&&!query.current()&&resident.current()==resident_baseline);
  }
  CHECK(!w.object_count());
  phase="named slots, families and source wrappers retired; workspace provider alive for owned verification";
  f::verified(detached,k::raw(s,wanted.a,wanted.b,wanted.c),data,{wanted.total,wanted.ua});}
  CHECK(!outer.current()&&!detached_output.current());
  for(unsigned i=0;i<4;++i)if(i!=3||s.twelve)CHECK(!unlink(paths[i]));
}
} // namespace
int main(){
  char directory[]{"/tmp/ogi-owned-global-XXXXXX"};CHECK(mkdtemp(directory));char names[4][512]{};const char* paths[4]{};
  for(unsigned i=0;i<4;++i){snprintf(names[i],sizeof names[i],"%s/source%u.pb",directory,i);paths[i]=names[i];}
  k::scene s{};run(paths,s);s.storage=storage_backend::cdra;s.twelve=true;run(paths,s);s.storage=storage_backend::chain;s.partitioned=true;run(paths,s);s.storage=storage_backend::cdra;s.twelve=false;run(paths,s);
  s={};s.tie=true;run(paths,s);s={};s.reverse=true;s.storage=storage_backend::cdra;run(paths,s);s.reverse=false;s.identity_c=true;s.partitioned=true;run(paths,s);s.identity_c=false;s.only_c=true;s.storage=storage_backend::chain;run(paths,s);s.identity_c=true;s.partitioned=false;s.storage=storage_backend::cdra;run(paths,s);
  CHECK(!rmdir(directory));puts("private original B/C construction, fresh global whole authority, public controls and retired owners");
}
