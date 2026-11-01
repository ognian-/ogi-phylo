#include <ogi_phylo/rs_part_family.hpp>
#include "rs_part_bank_triple_bnb_fixture.hpp"
#include "../src/rs_context_internal.hpp"
using namespace ogi_phylo;
namespace {
namespace k=rs_part_bank_triple_bnb_test;
namespace f=k::f;
namespace h=k::h;
namespace l=larch3;
namespace d=rs_context_detail;
constexpr uint64_t mib=f::mib,none=f::none;
const char* phase="setup";
[[noreturn]] void failure(const char* text,int line){fprintf(stderr,"auxiliary inside:%d %s phase=%s\n",line,text,phase);abort();}
#define CHECK(x) do{if(!(x))failure(#x,__LINE__);}while(false)
uint64_t raw_cost(const f::tree& tree,int id,const f::data& data,unsigned site,unsigned state){
  const auto& node=tree.nodes[unsigned(id)];
  if(node.leaf>=0)return data.mask[unsigned(node.leaf)][site]&(1u<<state)?0:1000;
  uint64_t result{};
  const int children[]{node.left,node.right};for(const auto child:children){uint64_t best=none;for(unsigned s=0;s<4;++s){const auto v=raw_cost(tree,child,data,site,s)+uint64_t(s!=state);if(v<best)best=v;}result+=best;}
  return result;
}
uint64_t reduce(const d::fixed_tree& full,d::fixed_tree& out,buffer<uint64_t>& originals,uint64_t auxiliary,memory_budget& memory,error& e){
  buffer<uint64_t> map{memory,true};CHECK(map.resize(full.nodes.size(),e));for(auto& n:map)n=none;
  CHECK(originals.push(0,e));map[0]=0;uint64_t other=none;
  for(size_t id=0;id<originals.size();++id){const auto old=originals[id];auto node=full.nodes[old];node.parent=node.parent==none?none:map[node.parent];node.children_begin=out.children.size();node.child_count=0;node.selected=old==full.cut;
    if(old==full.cut)out.cut=id;else if(old==auxiliary)other=id;
    else for(uint64_t c=0;c<full.nodes[old].child_count;++c){const auto child=full.children[full.nodes[old].children_begin+c];CHECK(map[child]==none);map[child]=originals.size();CHECK(originals.push(child,e)&&out.children.push(map[child],e));++node.child_count;}
    CHECK(out.nodes.push(node,e));
  }
  for(auto member:full.members)CHECK(out.members.push(member,e));return other;
}
void kernel(const rs_fold& current,const rs_fold& independent,const rs_context& primary,const rs_context& auxiliary,const k::scene& scene){
  phase="two raw unweighted boundaries, primary C-only publication, current root closure";
  memory_budget storage{mib};error e{};
  {
    d::fixed_tree full{storage},reduced{storage};buffer<uint64_t> originals{storage,true};
    rs_context_limits limits{};limits.tile_classes=4;uint64_t work{};bool cancelled{};d::meter preparation{limits,work,cancelled,e};
    CHECK(d::prepare_tree(current,current.root(),f::cut(current,2),full,preparation));
    uint64_t auxiliary_full=none;for(size_t id=0;id<full.nodes.size();++id)if(full.nodes[id].source==f::cut(current,1))auxiliary_full=id;
    CHECK(auxiliary_full!=none);const auto auxiliary_id=reduce(full,reduced,originals,auxiliary_full,storage,e);
    CHECK(full.nodes.size()==27&&reduced.nodes.size()==15&&reduced.members.size()==4&&auxiliary_id!=none&&auxiliary_id!=reduced.cut);
    const auto data=f::observations(scene.tie);const auto literal=k::raw(scene,1,0,0);const auto expected=f::full_score(literal,data);const auto classes=current.observations().class_count();
    bool different_roles{};
    const unsigned widths[]{1,4};for(unsigned width:widths){
      buffer<d::message> ordinary{storage,true},injected{storage,true};buffer<d::cost_row> full_raw{storage,true},selected{storage,true};
      CHECK(ordinary.resize(27*width,e)&&injected.resize(15*width,e)&&full_raw.resize(width,e)&&selected.resize(width,e));
      uint64_t used{},full_work{},cells{},full_cells{},reused{},total{},ua{};bool stopped{},full_stopped{};d::meter actual{limits,used,stopped,e},reference{limits,full_work,full_stopped,e};
      for(uint64_t first=0;first<classes;first+=width){const auto count=classes-first<width?classes-first:width;
        CHECK(d::inside_tile(current,current.observations(),full,first,count,width,ordinary,full_raw,reference,full_cells));
        CHECK(d::inside_two_boundary_tile(current,current.observations(),reduced,primary,auxiliary_id,auxiliary,first,count,width,injected,selected,actual,cells,reused));
        for(size_t id=0;id<reduced.nodes.size();++id)for(uint64_t c=0;c<count;++c){const auto a=injected[id*width+c],b=ordinary[originals[id]*width+c];CHECK(a.minimum==b.minimum&&a.states==b.states);}
        for(uint64_t c=0;c<count;++c){const auto* cls=current.observations().class_info(first+c);const auto* C=primary.row(first+c);const auto* B=auxiliary.row(first+c);CHECK(cls&&C&&B&&cls->weight>0&&cls->representative_site>0);
          for(unsigned state=0;state<4;++state){const auto ci=raw_cost(literal,literal.anchor[2],data,unsigned(cls->representative_site-1),state),bi=raw_cost(literal,literal.anchor[1],data,unsigned(cls->representative_site-1),state);
            CHECK(C->identity_inside[state]==ci&&B->identity_inside[state]==bi&&selected[c].cost[state]==ci&&full_raw[c].cost[state]==ci);different_roles=different_roles||ci!=bi;}
          const auto root=injected[c];const auto closure=uint64_t(!(root.states&(1u<<cls->reference)));total+=(root.minimum+closure)*cls->weight;ua+=closure*cls->weight;
        }
      }
      CHECK(cells==15*classes&&full_cells==27*classes&&reused==2*classes&&total==expected.total&&ua==expected.ua);
      if(width==1){
        phase="same-operation work cap and honest partial boundary counters";
        for(unsigned enough=0;enough<2;++enough){auto cap=limits;cap.work.max_work=used-uint64_t(!enough);uint64_t done{},n{},rows{};bool stop{};d::meter measured{cap,done,stop,e};bool ok=true;
          for(uint64_t c=0;c<classes&&ok;++c)ok=d::inside_two_boundary_tile(current,current.observations(),reduced,primary,auxiliary_id,auxiliary,c,1,1,injected,selected,measured,n,rows);
          CHECK(ok==bool(enough)&&done<=cap.work.max_work);if(enough)CHECK(rows==2*classes&&n==15*classes);else CHECK(e.code==errc::resource_limit&&rows<=2*classes);
        }
        phase="typed kernel input failures leave destination sentinel before injection";
        for(unsigned kind=0;kind<6;++kind){for(auto& row:selected)for(auto& value:row.cost)value=0x12345678;uint64_t done{},n{},rows{};bool stop{};auto cap=limits;ogi::stop_source cancellation{};if(kind==5){CHECK(cancellation.request_stop());cap.cancellation=cancellation.get_token();}d::meter meter{cap,done,stop,e};rs_context unready{};
          const auto at=kind==1?reduced.cut:kind==2?0:auxiliary_id;
          CHECK(!d::inside_two_boundary_tile(current,kind==0?independent.observations():current.observations(),reduced,primary,at,kind==3?unready:auxiliary,kind==4?classes:0,1,1,injected,selected,meter,n,rows));
          CHECK(!n&&!rows);for(const auto& row:selected)for(auto value:row.cost)CHECK(value==0x12345678);if(kind==5)CHECK(stop&&e.code==errc::resource_limit);
        }
      }
    }
    if(!scene.tie)CHECK(different_roles);
  }
  CHECK(!storage.current());
}
l::workspace_options options(const k::scene& s){auto out=f::options(s.storage);out.output_bytes=s.storage==storage_backend::cdra?2*mib:mib;return out;}
void run(const char*const* paths,const k::scene& s){
  const auto data=f::observations(s.tie);f::write(paths[0],k::source_tree(s,0,0,0),data);f::write(paths[1],k::source_tree(s,0,0,1,true),data,true);f::write(paths[2],k::source_tree(s,1,1,0,true),data);if(s.twelve)f::write(paths[3],k::source_tree(s,0,2,0,true),data,true);
  memory_budget memory{64*mib};
  {
    l::workspace w{memory,options(s)};
    if(!s.reverse&&!s.partitioned&&!s.twelve){
      phase="genuine ready B/C public contexts and emitted A1/B0 current carrier";error e{};rs_fold pins[3]{};
      for(unsigned i=0;i<3;++i){const auto hnd=h::load(w,i?"donor":"carrier",paths[i]);CHECK(pins[i].share_from(*w.rs_fold_view(hnd,e),e)&&w.drop_rs_fold(hnd,e));}
      memory_budget resident{64*mib},query{8*mib},working{8*mib};
      {const rs_fold* donors[]{&pins[1],&pins[2]};rs_part_family a{};rs_part_family_limits policy{};policy.kernel.tile_classes=4;rs_part_family_metrics prepared{};CHECK(a.initialize(pins[0],f::cut(pins[0],0),donors,2,resident,query,policy,prepared,e));
        rs_context B{},C{},now{};rs_context_metrics br{},cr{},nr{};CHECK(B.initialize(pins[0],f::cut(pins[0],1),resident,query,policy.kernel,br,e)&&C.initialize(pins[0],f::cut(pins[0],2),resident,query,policy.kernel,cr,e));
        rs_fold current{};rs_part_display_metrics emitted{};CHECK(a.materialize_display(0,1,0,current,{.memory=&working,.storage=s.storage},query,policy.kernel,emitted,e)&&emitted.verified);
        CHECK(now.initialize(current,f::cut(current,2),resident,query,policy.kernel,nr,e));kernel(current,pins[1],C,B,s);
        if(s.tie)CHECK(cr.baseline_ua==1&&!nr.baseline_ua&&cr.baseline_total==nr.baseline_total);
      }
      CHECK(!resident.current()&&!query.current()&&!working.current());
    }
    phase="owning dispatch exact B original ordinal; full literal science and final ownership";
    const auto bank=k::begin(w,paths[0],s);k::fill(w,bank,paths,s);const auto before=h::stats(w,bank);const auto truth=k::oracle(s);error e{};l::rs_fold_handle out{};l::resident_rs_part_bank_triple_global_report report{};rs_context_limits policy{};policy.tile_classes=4;
    CHECK(w.create_rs_part_bank_triple_global_bnb("winner",bank,f::selector(1),f::selector(2),policy,out,report,e));
    const auto& q=report.base.optimization;const auto& g=report.global;const uint64_t prefixes=uint64_t(k::da(s))*k::db(s),extra=(k::da(s)-1)+(k::db(s)-1)+(k::da(s)-1)*(k::db(s)-1),classes=s.tie?1:7,whole=119*classes;
    CHECK(report.base.published&&q.completed&&q.verified&&q.optimal&&q.score==truth.total&&q.ua_score==truth.ua&&q.selected_derivation==truth.ordinal&&q.candidates_scored+g.covered_derivations==prefixes*k::dc(s));
    CHECK(g.c_context_inside_reuses==prefixes-1&&g.c_context_reused_forms==7*(prefixes-1+extra)&&g.c_context_evaluated_forms==21*(prefixes-1)-6*extra&&g.c_context_reused_classes==classes*(prefixes-1+extra));
    CHECK(g.original_ab_reuses==1&&g.c_rebuilds==prefixes-1&&q.identity_verifications==1&&q.identity_work==whole&&q.verification.completed&&q.verification.work==whole&&!g.c_preparation_seed_verifications&&!report.base.query.current_bytes&&!report.working.current_bytes);
    h::stable(before,h::stats(w,bank));
    if(!s.tie&&!s.reverse)CHECK(truth.total==17&&truth.ua==2&&truth.ordinal==(s.twelve?9u:7u));else CHECK(truth.ordinal==0);
    phase="retire sources/bank before final ORIGINAL whole verification and fresh reload";
    CHECK(w.retire_rs_part_bank(bank,e));f::verified(*w.rs_fold_view(out,e),k::raw(s,truth.selected[0],truth.selected[1],truth.selected[2]),data,{truth.total,truth.ua});l::resident_rs_checkpoint_report checkpoint{};
    CHECK(w.rs_checkpoint(out,paths[4],{},checkpoint,e)&&checkpoint.checkpoint.verified&&w.drop_rs_fold(out,e));w.clear();h::empty(w);
  }
  CHECK(!memory.current());memory_budget fresh{64*mib};
  {l::workspace w{fresh,options(s)};const auto out=h::load(w,"fresh_owned",paths[4]);error e{};const auto truth=k::oracle(s);f::verified(*w.rs_fold_view(out,e),k::raw(s,truth.selected[0],truth.selected[1],truth.selected[2]),data,{truth.total,truth.ua});CHECK(w.drop_rs_fold(out,e));h::empty(w);}
  CHECK(!fresh.current());for(unsigned i=0;i<5;++i)if(i!=3||s.twelve)CHECK(!unlink(paths[i]));
}
}
int main(){
  char directory[]{"/tmp/ogi-auxiliary-inside-XXXXXX"};CHECK(mkdtemp(directory));char names[5][512]{};const char* paths[5]{};for(unsigned i=0;i<5;++i){snprintf(names[i],sizeof names[i],"%s/source%u.pb",directory,i);paths[i]=names[i];}
  k::scene s{};run(paths,s);s.storage=storage_backend::cdra;s.twelve=true;s.partitioned=true;run(paths,s);s={};s.tie=true;run(paths,s);s={};s.reverse=true;s.storage=storage_backend::cdra;run(paths,s);CHECK(!rmdir(directory));
  puts("raw B/C boundary roles, exact original-B dispatch, current closure and owned final whole");
}
