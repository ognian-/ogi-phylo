#include <ogi_phylo/rs_part_family.hpp>
#include "rs_part_bank_triple_bnb_fixture.hpp"
#include "../src/rs_context_internal.hpp"
using namespace ogi_phylo;
namespace {
namespace k=rs_part_bank_triple_bnb_test;namespace f=k::f;namespace h=k::h;
namespace l=larch3;namespace d=rs_context_detail;
constexpr uint64_t mib=f::mib,none=f::none;
const char* phase="setup";
[[noreturn]]void failure(const char* text,int line){fprintf(stderr,"original A inside:%d %s phase=%s\n",line,text,phase);abort();}
#define CHECK(x) do{if(!(x))failure(#x,__LINE__);}while(false)
struct scene {k::scene base{};bool only_b{},tie_b{};};
f::data observations(const scene& s){
  auto data=f::observations(s.tie_b);
  if(s.tie_b)for(unsigned leaf=0;leaf<14;++leaf)data.mask[leaf][0]=leaf>=4&&leaf<6?2:leaf>=6&&leaf<8?1:15;
  return data;
}
unsigned da(const scene& s){return s.only_b?1:2;}
unsigned db(const scene& s){return s.base.twelve?3:2;}
f::tree raw(const scene& s,unsigned a,unsigned b,unsigned c){return k::raw(s.base,a,b,c);}
struct answer {uint64_t total{none},ua{},ordinal{};unsigned a{},b{},c{};};
answer minimum(const scene& s){answer out{};const auto data=observations(s);for(unsigned a=0;a<da(s);++a)for(unsigned b=0;b<db(s);++b)for(unsigned c=0;c<2;++c){const auto value=f::full_score(raw(s,a,b,c),data);if(value.total<out.total)out={value.total,value.ua,(uint64_t(a)*db(s)+b)*2+c,a,b,c};}return out;}
uint64_t conditional(const f::tree& tree,int id,const f::data& data,unsigned site,unsigned state){
  const auto& node=tree.nodes[unsigned(id)];if(node.leaf>=0)return data.mask[unsigned(node.leaf)][site]&(1u<<state)?0:1000;
  const int children[]{node.left,node.right};uint64_t value{};
  for(auto child:children){uint64_t best=none;for(unsigned below=0;below<4;++below){const auto cost=conditional(tree,child,data,site,below)+uint64_t(state!=below);if(cost<best)best=cost;}value+=best;}return value;
}
uint64_t skeleton(const d::fixed_tree& full,d::fixed_tree& out,buffer<uint64_t>& originals,uint64_t auxiliary,memory_budget& memory,error& e){
  buffer<uint64_t> map{memory,true};CHECK(map.resize(full.nodes.size(),e));for(auto& n:map)n=none;CHECK(originals.push(0,e));map[0]=0;uint64_t other=none;
  for(size_t id=0;id<originals.size();++id){const auto source=originals[id];auto node=full.nodes[source];node.parent=node.parent==none?none:map[node.parent];node.children_begin=out.children.size();node.child_count=0;node.selected=source==full.cut;
    if(source==full.cut)out.cut=id;else if(source==auxiliary)other=id;
    else for(uint64_t c=0;c<full.nodes[source].child_count;++c){const auto child=full.children[full.nodes[source].children_begin+c];CHECK(map[child]==none);map[child]=originals.size();CHECK(originals.push(child,e)&&out.children.push(map[child],e));++node.child_count;}
    CHECK(out.nodes.push(node,e));
  }
  for(auto member:full.members)CHECK(out.members.push(member,e));return other;
}
void boundaries(const rs_fold& current,const rs_fold& independent,const rs_context& C,const rs_context& A,const scene& s){
  phase="raw original A/C rows versus full independent conditional recurrences";const auto data=observations(s);const auto tree=raw(s,0,1,0);const auto expected=f::full_score(tree,data);memory_budget memory{mib};error e{};
  {
    d::fixed_tree full{memory},reduced{memory};buffer<uint64_t> originals{memory,true};rs_context_limits limits{};limits.tile_classes=4;uint64_t preparation{};bool stopped{};d::meter compile{limits,preparation,stopped,e};CHECK(d::prepare_tree(current,current.root(),f::cut(current,2),full,compile));
    uint64_t a_full=none;for(size_t id=0;id<full.nodes.size();++id)if(full.nodes[id].source==f::cut(current,0))a_full=id;CHECK(a_full!=none);const auto a=skeleton(full,reduced,originals,a_full,memory,e);
    CHECK(full.nodes.size()==27&&reduced.nodes.size()==15&&a!=none&&a!=reduced.cut&&reduced.members.size()==4);bool remapped{},roles_differ{};for(size_t id=0;id<reduced.nodes.size();++id)remapped=remapped||reduced.nodes[id].source!=id;CHECK(remapped);
    const auto classes=current.observations().class_count();CHECK(classes==(s.tie_b?1u:7u));const unsigned widths[]{1,4};
    for(auto width:widths){
      buffer<d::message> ordinary{memory,true},reused{memory,true};buffer<d::cost_row> ordinary_C{memory,true},selected_C{memory,true};CHECK(ordinary.resize(27*width,e)&&reused.resize(15*width,e)&&ordinary_C.resize(width,e)&&selected_C.resize(width,e));
      uint64_t work{},full_work{},cells{},full_cells{},injections{},total{},ua{};bool cancel{},full_cancel{};d::meter meter{limits,work,cancel,e},reference{limits,full_work,full_cancel,e};
      for(uint64_t first=0;first<classes;first+=width){const auto count=classes-first<width?classes-first:width;CHECK(d::inside_tile(current,current.observations(),full,first,count,width,ordinary,ordinary_C,reference,full_cells)&&d::inside_two_boundary_tile(current,current.observations(),reduced,C,a,A,first,count,width,reused,selected_C,meter,cells,injections));
        for(size_t id=0;id<reduced.nodes.size();++id)for(uint64_t c=0;c<count;++c){const auto got=reused[id*width+c],want=ordinary[originals[id]*width+c];CHECK(got.minimum==want.minimum&&got.states==want.states);}
        for(uint64_t c=0;c<count;++c){const auto* cls=current.observations().class_info(first+c);const auto* cr=C.row(first+c);const auto* ar=A.row(first+c);CHECK(cls&&cr&&ar);
          for(unsigned state=0;state<4;++state){const auto ci=conditional(tree,tree.anchor[2],data,unsigned(cls->representative_site-1),state),ai=conditional(tree,tree.anchor[0],data,unsigned(cls->representative_site-1),state);CHECK(cr->identity_inside[state]==ci&&ar->identity_inside[state]==ai&&selected_C[c].cost[state]==ci&&ordinary_C[c].cost[state]==ci);roles_differ=roles_differ||ai!=ci;}
          const auto root=reused[c];const auto closure=uint64_t(!(root.states&(1u<<cls->reference)));total+=(root.minimum+closure)*cls->weight;ua+=closure*cls->weight;
        }
      }
      CHECK(cells==15*classes&&full_cells==27*classes&&injections==2*classes&&total==expected.total&&ua==expected.ua);if(s.tie_b)CHECK(C.row_count()==1&&total==2&&!ua);
      if(width==1){
        phase="same typed operation exact work and one-less publication censor";
        for(unsigned enough=0;enough<2;++enough){auto cap=limits;cap.work.max_work=work-uint64_t(!enough);uint64_t used{},n{},rows{};bool stop{};d::meter measured{cap,used,stop,e};bool ok=true;for(uint64_t c=0;c<classes&&ok;++c)ok=d::inside_two_boundary_tile(current,current.observations(),reduced,C,a,A,c,1,1,reused,selected_C,measured,n,rows);CHECK(ok==bool(enough)&&used<=cap.work.max_work&&rows<=2*classes);if(enough)CHECK(n==15*classes&&rows==2*classes);else CHECK(e.code==errc::resource_limit);}
        phase="actual owner/cut/unready/cancel preconditions preserve numeric row sentinel";
        for(unsigned kind=0;kind<4;++kind){for(auto& r:selected_C)for(auto& cost:r.cost)cost=1234567;rs_context unready{};uint64_t used{},n{},rows{};bool stop{};auto cap=limits;ogi::stop_source cancelled{};if(kind==3){CHECK(cancelled.request_stop());cap.cancellation=cancelled.get_token();}d::meter measured{cap,used,stop,e};CHECK(!d::inside_two_boundary_tile(current,kind==0?independent.observations():current.observations(),reduced,C,kind==1?reduced.cut:a,kind==2?unready:A,0,1,1,reused,selected_C,measured,n,rows));CHECK(!n&&!rows);for(const auto& r:selected_C)for(auto cost:r.cost)CHECK(cost==1234567);if(kind==3)CHECK(stop&&e.code==errc::resource_limit);}
      }
    }
    if(!s.tie_b)CHECK(roles_differ);
  }
  CHECK(!memory.current());
}
l::workspace_options options(const scene& s){auto out=f::options(s.base.storage);out.output_bytes=s.base.storage==storage_backend::cdra?2*mib:mib;return out;}
void run(const char*const* paths,const scene& s){
  const auto data=observations(s);f::write(paths[0],k::source_tree(s.base,0,0,0),data);f::write(paths[1],k::source_tree(s.base,0,0,1,true),data,true);f::write(paths[2],k::source_tree(s.base,s.only_b?0:1,1,0,true),data);if(s.base.twelve)f::write(paths[3],k::source_tree(s.base,0,2,0,true),data,true);
  memory_budget memory{64*mib};
  {
    l::workspace w{memory,options(s)};
    if(s.base.storage==storage_backend::chain&&!s.base.partitioned&&!s.base.reverse){
      phase="public B emission supplies current original A/C with a distinct form namespace";error e{};rs_fold pins[3]{};for(unsigned i=0;i<3;++i){const auto source=h::load(w,i?"donor":"carrier",paths[i]);CHECK(pins[i].share_from(*w.rs_fold_view(source,e),e)&&w.drop_rs_fold(source,e));}
      memory_budget resident{64*mib},query{8*mib},working{8*mib};
      {const rs_fold* donors[]{&pins[1],&pins[2]};rs_part_family B{};rs_part_family_limits limits{};limits.kernel.tile_classes=4;rs_part_family_metrics br{};CHECK(B.initialize(pins[0],f::cut(pins[0],1),donors,2,resident,query,limits,br,e));
        rs_context A{},C{};rs_context_metrics ar{},cr{};CHECK(A.initialize(pins[0],f::cut(pins[0],0),resident,query,limits.kernel,ar,e)&&C.initialize(pins[0],f::cut(pins[0],2),resident,query,limits.kernel,cr,e));
        rs_fold current{};rs_part_display_metrics emitted{};CHECK(B.materialize_display(0,1,0,current,{.memory=&working,.storage=s.base.storage},query,limits.kernel,emitted,e)&&emitted.verified);boundaries(current,pins[1],C,A,s);if(s.tie_b)CHECK(cr.baseline_total==2&&cr.baseline_ua==1);
      }CHECK(!resident.current()&&!query.current()&&!working.current());
    }
    phase="owning exact A0/Bnonoriginal, original AB0, existing B0 and neither-original";
    const auto bank=k::begin(w,paths[0],s.base);k::add(w,bank,paths[1],2);if(s.base.twelve&&s.base.storage==storage_backend::cdra)k::add(w,bank,paths[3],1);k::add(w,bank,paths[2],s.only_b?1:0);if(s.base.twelve&&s.base.storage==storage_backend::chain)k::add(w,bank,paths[3],1);
    const auto before=h::stats(w,bank);error e{};l::rs_fold_handle out{};l::resident_rs_part_bank_triple_global_report report{};rs_context_limits limits{};limits.tile_classes=4;CHECK(w.create_rs_part_bank_triple_global_bnb("winner",bank,f::selector(1),f::selector(2),limits,out,report,e));
    const auto want=minimum(s);const auto& q=report.base.optimization;const auto& g=report.global;const uint64_t prefixes=uint64_t(da(s))*db(s),extra=da(s)-1+db(s)-1+(da(s)-1)*(db(s)-1),classes=s.tie_b?1:7;
    CHECK(q.prepared&&q.completed&&q.optimal&&q.verified&&report.base.published&&q.score==want.total&&q.ua_score==want.ua&&q.selected_derivation==want.ordinal&&q.derivations==prefixes*2&&q.candidates_scored+g.covered_derivations==prefixes*2);
    CHECK(g.original_ab_reuses==1&&g.c_rebuilds==prefixes-1&&g.c_context_inside_reuses==prefixes-1&&g.c_context_reused_forms==7*(prefixes-1+extra)&&g.c_context_evaluated_forms==21*(prefixes-1)-6*extra&&g.c_context_reused_classes==classes*(prefixes-1+extra));
    CHECK(q.identity_verifications==1&&q.identity_verification.completed&&q.identity_work==119*classes&&q.verification.completed&&q.verification.work==119*classes&&!g.c_preparation_seed_verifications&&!report.base.query.current_bytes&&!report.working.current_bytes);h::stable(before,h::stats(w,bank));
    if(s.tie_b)CHECK(want.total==2&&want.ua==1&&!want.ordinal);else if(s.only_b)CHECK(want.total==20&&want.ua==2&&want.ordinal==1);else if(s.base.reverse)CHECK(want.total==17&&want.ua==2&&!want.ordinal);else CHECK(want.total==17&&want.ua==2&&want.ordinal==9);
    phase="pre-requested cancel leaves output handle and bank staged";
    {const auto snapshot=h::snapshot(w);ogi::stop_source stop{};CHECK(stop.request_stop());auto policy=limits;policy.cancellation=stop.get_token();l::rs_fold_handle marker{71,73,nullptr};l::resident_rs_part_bank_triple_global_report denied{};CHECK(!w.create_rs_part_bank_triple_global_bnb("cancelled",bank,f::selector(1),f::selector(2),policy,marker,denied,e)&&e.code==errc::resource_limit&&!denied.base.published&&marker.slot==71&&marker.generation==73&&!marker.owner);h::stable(before,h::stats(w,bank));h::same_snapshot(snapshot,h::snapshot(w));}
    phase="owned ORIGINAL output verified after all source/bank retirement then fresh reload";
    CHECK(w.retire_rs_part_bank(bank,e));f::verified(*w.rs_fold_view(out,e),raw(s,want.a,want.b,want.c),data,{want.total,want.ua});l::resident_rs_checkpoint_report saved{};CHECK(w.rs_checkpoint(out,paths[4],{},saved,e)&&saved.checkpoint.verified&&w.drop_rs_fold(out,e));w.clear();h::empty(w);
  }CHECK(!memory.current());memory_budget fresh{64*mib};{l::workspace w{fresh,options(s)};const auto out=h::load(w,"fresh_owned",paths[4]);error e{};const auto want=minimum(s);f::verified(*w.rs_fold_view(out,e),raw(s,want.a,want.b,want.c),data,{want.total,want.ua});CHECK(w.drop_rs_fold(out,e));h::empty(w);}CHECK(!fresh.current());for(unsigned i=0;i<5;++i)if(i!=3||s.base.twelve)CHECK(!unlink(paths[i]));
}
}
int main(){char directory[]{"/tmp/ogi-original-A-inside-XXXXXX"};CHECK(mkdtemp(directory));char names[5][512]{};const char* paths[5]{};for(unsigned i=0;i<5;++i){snprintf(names[i],sizeof names[i],"%s/source%u.pb",directory,i);paths[i]=names[i];}
  scene s{};s.only_b=true;run(paths,s);s={};s.base.storage=storage_backend::cdra;s.base.partitioned=true;s.base.twelve=true;run(paths,s);s={};s.tie_b=true;run(paths,s);s={};s.base.reverse=true;s.base.storage=storage_backend::cdra;run(paths,s);CHECK(!rmdir(directory));puts("original A raw boundary, complementary dispatch, current UA and first TOTAL owned witness");}
