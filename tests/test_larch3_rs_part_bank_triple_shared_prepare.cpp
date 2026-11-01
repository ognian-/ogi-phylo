#include <ogi_phylo/rs_part_family.hpp>
#include "rs_part_bank_triple_bnb_fixture.hpp"
using namespace ogi_phylo;
namespace {
namespace k=rs_part_bank_triple_bnb_test;namespace f=k::f;namespace h=k::h;namespace l=larch3;
constexpr uint64_t mib=f::mib,none=f::none;
const char* phase="setup";
[[noreturn]]void failure(const char* text,int line){fprintf(stderr,"shared original preparation:%d %s phase=%s\n",line,text,phase);abort();}
#define CHECK(x) do{if(!(x))failure(#x,__LINE__);}while(false)
struct answer{uint64_t total{none},ua{},ordinal{};unsigned a{},b{},c{};};
answer minimum(const k::scene& s){answer out{};const auto data=f::observations(s.tie);for(unsigned a=0;a<k::da(s);++a)for(unsigned b=0;b<k::db(s);++b)for(unsigned c=0;c<k::dc(s);++c){const auto v=f::full_score(k::raw(s,a,b,c),data);if(v.total<out.total)out={v.total,v.ua,(uint64_t(a)*k::db(s)+b)*k::dc(s)+c,a,b,c};}return out;}
struct result{rs_part_family_metrics b{},c{};rs_part_triple_metrics q{};rs_part_triple_global_metrics g{};};
uint64_t work(const result& r){return r.b.work+r.c.work+r.q.work;}
uint64_t output_cap(const k::scene& s){return s.storage==storage_backend::cdra?2*mib:mib;}
load_options load(memory_budget& memory,const k::scene& s){return {.memory=&memory,.storage=s.storage,.max_nodes=27,.max_edges=26};}
rs_part_family_limits policy(uint64_t width){rs_part_family_limits out{};out.kernel.tile_classes=width;return out;}
void prepare(rs_part_family& out,const rs_fold& original,unsigned side,const rs_fold*const* donors,size_t count,const k::scene& s,memory_budget& memory,memory_budget& query,uint64_t width){error e{};rs_part_family_metrics r{};const auto limits=policy(width);CHECK(s.partitioned?out.initialize_partitioned(original,f::cut(original,side),donors,count,memory,query,limits,r,e):out.initialize(original,f::cut(original,side),donors,count,memory,query,limits,r,e));CHECK(r.prepared&&r.seed_verified&&r.seed_verification.completed&&r.seed_verification.work==119*(s.tie?1u:7u)&&!query.current());}
bool invoke(const rs_part_family& a,const rs_fold& original,const rs_fold*const* donors,size_t count,const k::scene& s,rs_fold& out,memory_budget& output,memory_budget& working,memory_budget& families,memory_budget& query,rs_part_family_limits limits,result& r,error& e){const auto C=f::selector(2);return a.prepare_and_optimize_disjoint_global_bnb(f::cut(original,1),f::cut(original,2),donors,count,C.leaves,C.descendant,s.partitioned,out,load(output,s),load(working,s),families,query,limits,r.b,r.c,r.q,r.g,e);}
void no_seed_wholes(const result& r){const rs_part_family_metrics* parts[]{&r.b,&r.c};for(const auto* p:parts)CHECK(!p->seed_verified&&!p->seed_verification.completed&&!p->seed_verification.work);}
void withdrawn(const rs_fold& out,const result& r){no_seed_wholes(r);CHECK(!out.usable()&&!r.q.completed&&!r.q.verified&&!r.q.score&&!r.q.ua_score&&r.q.selected_derivation==none&&!r.q.identity_verification.completed&&!r.q.verification.completed);}
void complete(const result& r,const rs_fold& original,const rs_context_metrics& B,const rs_context_metrics& C,const k::scene& s,uint64_t width){
  const auto want=minimum(s);const uint64_t classes=s.tie?1:7,whole=119*classes,tiles=(classes+width-1)/width;no_seed_wholes(r);
  CHECK(r.b.prepared&&r.c.prepared&&r.b.context.prepared&&r.c.context.prepared&&r.b.context.cut==f::cut(original,1)&&r.c.context.cut==f::cut(original,2)&&r.b.context.cut!=r.c.context.cut);
  const rs_context_metrics* got[]{&r.b.context,&r.c.context};const rs_context_metrics* controls[]{&B,&C};
  for(unsigned side=0;side<2;++side){const auto& a=*got[side];const auto& b=*controls[side];CHECK(a.carrier_forms==27&&a.part_leaves==4&&a.classes==classes&&a.classes_completed==classes&&a.tiles==tiles&&a.max_tile_classes==(classes<width?classes:width)&&a.cut==b.cut&&a.parent==b.parent&&a.part_leaves==b.part_leaves&&a.outside_steps==b.outside_steps&&a.baseline_total==b.baseline_total&&a.baseline_ua==b.baseline_ua&&a.identity_total==b.identity_total);}
  CHECK(B.node_class_cells==27*classes&&C.node_class_cells==27*classes&&r.b.context.node_class_cells==27*classes&&!r.c.context.node_class_cells&&r.b.context_work==r.b.context.work&&r.c.context_work==r.c.context.work&&r.b.context_work<=r.b.work&&r.c.context_work<=r.c.work);
  CHECK(r.q.prepared&&r.q.completed&&r.q.optimal&&r.q.verified&&r.q.score==want.total&&r.q.ua_score==want.ua&&r.q.selected_derivation==want.ordinal&&r.q.derivations==uint64_t(k::da(s))*k::db(s)*k::dc(s)&&r.q.candidates_scored+r.g.covered_derivations==r.q.derivations);
  CHECK(r.q.identity_verifications==1&&r.q.identity_verification.completed&&r.q.identity_work==whole&&r.q.identity_verification.score==B.baseline_total&&r.q.identity_verification.ua_score==C.baseline_ua&&r.q.verification.completed&&r.q.verification.work==whole&&!r.g.c_preparation_seed_verifications);
  CHECK(r.q.work==r.q.identity_work+r.g.control_work+r.g.ab_work+r.g.c_selector_work+r.g.c_preparation_work+r.g.c_correspondence_work+r.g.bound_work+r.g.candidate_score_work+r.g.incumbent_work+r.q.final_work);
  const rs_part_pair_choice choices[]{k::choice(s,0,want.a),k::choice(s,1,want.b),k::choice(s,2,want.c)};for(unsigned i=0;i<3;++i)CHECK(r.q.selected[i].partition==choices[i].partition&&r.q.selected[i].left==choices[i].left&&r.q.selected[i].right==choices[i].right&&r.q.selected[i].derivation==choices[i].derivation);
}
void canary(const void* p){for(unsigned i=0;i<23;++i)CHECK(static_cast<const uint8_t*>(p)[i]==0x5a);}
void resources(const rs_part_family& a,const rs_fold& original,const rs_fold*const* donors,size_t count,const k::scene& s,const result& full,const uint64_t (&peaks)[2],const rs_context_metrics& B,const rs_context_metrics& C){
  phase="same owning shared operation exact and one-less work/family/query with charged canaries";
  for(unsigned kind=0;kind<6;++kind){memory_budget output{output_cap(s)},working{8*mib},families{kind<2?peaks[0]-uint64_t(!(kind&1)):64*mib},query{kind>=2&&kind<4?peaks[1]-uint64_t(!(kind&1)):8*mib};error e{};auto* keep=output.allocate(23,e);CHECK(keep);memset(keep,0x5a,23);const auto baseline=output.current();
    {rs_fold out{};result r{};auto limits=policy(4);if(kind>=4)limits.kernel.work.max_work=work(full)-uint64_t(!(kind&1));const bool ok=invoke(a,original,donors,count,s,out,output,working,families,query,limits,r,e);
      if(kind&1){CHECK(ok&&work(r)==work(full));complete(r,original,B,C,s,4);}else{CHECK(!ok&&e.code==errc::resource_limit);withdrawn(out,r);}CHECK(work(r)<=limits.kernel.work.max_work);
    }CHECK(output.current()==baseline&&!working.current()&&!families.current()&&!query.current());canary(keep);output.deallocate(keep);
  }
  phase="actual pair failures publish neither context/family or whole authority";
  const auto selector=f::selector(2);
  for(unsigned kind=0;kind<4;++kind){memory_budget output{output_cap(s)},working{8*mib},families{64*mib},query{8*mib};error e{};ogi::stop_source stop{};auto limits=policy(4);if(kind==1){CHECK(stop.request_stop());limits.kernel.cancellation=stop.get_token();}if(kind==2)limits.kernel.max_classes=6;
    {rs_fold out{};result r{};const auto b=f::cut(original,1),c=kind==0?b:f::cut(original,2);CHECK(!a.prepare_and_optimize_disjoint_global_bnb(b,c,donors,count,selector.leaves,selector.descendant,false,out,load(output,s),load(working,s),kind==3?query:families,query,limits,r.b,r.c,r.q,r.g,e));withdrawn(out,r);CHECK(!r.b.prepared&&!r.c.prepared&&!r.b.context.prepared&&!r.c.context.prepared&&!r.q.work&&!r.q.identity_verifications&&!r.g.bounds);CHECK(e.code==(kind==0?errc::unsupported:kind==3?errc::invalid_graph:errc::resource_limit));if(kind==1)CHECK(r.q.cancelled);}
    CHECK(!output.current()&&!working.current()&&!families.current()&&!query.current());
  }
  phase="later B-domain failure retains both prepared contexts without prepared families";
  {memory_budget output{output_cap(s)},working{8*mib},families{64*mib},query{8*mib};error e{};auto limits=policy(4);limits.max_sources=count-1;
    {rs_fold out{};result r{};CHECK(!invoke(a,original,donors,count,s,out,output,working,families,query,limits,r,e)&&e.code==errc::resource_limit);withdrawn(out,r);CHECK(r.b.context.prepared&&r.c.context.prepared&&r.c.work>0&&r.c.work==r.c.context_work&&!r.b.prepared&&!r.c.prepared&&!r.q.work&&!r.q.identity_verifications&&!r.g.bounds&&r.b.context.node_class_cells==27*7&&!r.c.context.node_class_cells);}
    CHECK(!output.current()&&!working.current()&&!families.current()&&!query.current());
  }
}
void run(const char*const* paths,const k::scene& s){
  const auto data=f::observations(s.tie);const auto want=minimum(s);f::write(paths[0],k::source_tree(s,0,0,0),data);f::write(paths[1],k::source_tree(s,0,0,1,true),data,true);f::write(paths[2],k::source_tree(s,1,1,0,true),data);if(s.twelve)f::write(paths[3],k::source_tree(s,0,2,0,true),data,true);
  memory_budget outer{64*mib},final_output{output_cap(s)};
  {auto options=f::options(s.storage);options.output_bytes=output_cap(s);l::workspace w{outer,options};rs_fold detached{};
    {error e{};rs_fold pins[4]{};unsigned indexes[]{0,1,2,3};if(s.twelve&&s.storage==storage_backend::cdra){indexes[2]=3;indexes[3]=2;}const unsigned count=s.twelve?4:3;for(unsigned i=0;i<count;++i){const auto handle=h::load(w,i?"donor":"carrier",paths[indexes[i]]);CHECK(pins[i].share_from(*w.rs_fold_view(handle,e),e)&&w.drop_rs_fold(handle,e));}
      const rs_fold* donors[3]{};for(unsigned i=1;i<count;++i)donors[i-1]=&pins[i];memory_budget resident{64*mib},scratch{8*mib};rs_part_family a{},b{},c{};prepare(a,pins[0],0,donors,count-1,s,resident,scratch,4);prepare(b,pins[0],1,donors,count-1,s,resident,scratch,4);prepare(c,pins[0],2,donors,count-1,s,resident,scratch,4);
      phase="standalone public ready contexts and full literal whole remain independent controls";
      const unsigned widths[]{1,4};for(auto width:widths){memory_budget contexts{8*mib},query_control{8*mib};rs_context B{},C{};rs_context_metrics br{},cr{};const auto limits=policy(width);CHECK(B.initialize(pins[0],f::cut(pins[0],1),contexts,query_control,limits.kernel,br,e)&&C.initialize(pins[0],f::cut(pins[0],2),contexts,query_control,limits.kernel,cr,e));const auto original=f::full_score(k::raw(s,0,0,0),data);CHECK(br.baseline_total==original.total&&br.baseline_ua==original.ua&&cr.baseline_total==original.total&&cr.baseline_ua==original.ua);
        memory_budget output{output_cap(s)},working{8*mib},families{64*mib},query{8*mib};auto* keep=output.allocate(23,e);CHECK(keep);memset(keep,0x5a,23);const auto baseline=output.current();result full{};uint64_t peaks[2]{};
        phase="owning paired B/C construction with one physical full inside traversal";
        {rs_fold out{};CHECK(invoke(a,pins[0],donors,count-1,s,out,output,working,families,query,limits,full,e));complete(full,pins[0],br,cr,s,width);CHECK(full.q.output_baseline_bytes==baseline&&!working.current()&&!families.current()&&!query.current());peaks[0]=families.peak();peaks[1]=query.peak();f::verified(out,k::raw(s,want.a,want.b,want.c),data,{want.total,want.ua});}
        CHECK(output.current()==baseline);canary(keep);output.deallocate(keep);
        if(width==4&&!s.partitioned&&!s.twelve&&!s.tie&&!s.reverse&&s.storage==storage_backend::chain)resources(a,pins[0],donors,count-1,s,full,peaks,br,cr);
        if(width==4){phase="unchanged verified-family global and exhaustive authorities";{rs_fold public_out{};rs_part_triple_metrics r{};rs_part_triple_global_metrics g{};const auto select=f::selector(2);CHECK(a.optimize_disjoint_global_bnb(b,c,donors,count-1,select.leaves,select.descendant,s.partitioned,public_out,load(output,s),load(working,s),families,query,limits,r,g,e)&&r.score==want.total&&r.ua_score==want.ua&&r.selected_derivation==want.ordinal);}{rs_fold off{};rs_part_triple_metrics r{};CHECK(a.optimize_disjoint(b,c,off,load(output,s),query,limits.kernel,100000,r,e)&&r.score==want.total&&r.ua_score==want.ua&&r.selected_derivation==want.ordinal);}}
      }
      memory_budget working{8*mib},families{64*mib},query{8*mib};result last{};CHECK(invoke(a,pins[0],donors,count-1,s,detached,final_output,working,families,query,policy(4),last,e)&&last.q.verified&&!working.current()&&!families.current()&&!query.current());
    }
    phase="source wrappers and every public/private family retired, provider still alive";CHECK(!w.object_count());f::verified(detached,k::raw(s,want.a,want.b,want.c),data,{want.total,want.ua});
  }CHECK(!outer.current()&&!final_output.current());for(unsigned i=0;i<4;++i)if(i!=3||s.twelve)CHECK(!unlink(paths[i]));
}
}
int main(){char directory[]{"/tmp/ogi-shared-original-contexts-XXXXXX"};CHECK(mkdtemp(directory));char names[4][512]{};const char* paths[4]{};for(unsigned i=0;i<4;++i){snprintf(names[i],sizeof names[i],"%s/source%u.pb",directory,i);paths[i]=names[i];}k::scene s{};run(paths,s);s.storage=storage_backend::cdra;s.partitioned=true;s.twelve=true;run(paths,s);s={};s.tie=true;run(paths,s);s={};s.reverse=true;s.storage=storage_backend::cdra;run(paths,s);CHECK(!rmdir(directory));puts("one original inside traversal, distinct complete B/C contexts and fresh whole authority");}
