#pragma once
// SOURCE-BLIND C330 original. Only completed 04a4047 test models are reused.
#include "rs_local_protected_original_model.hpp"
#include "rs_preparation_reuse_fixture.hpp"
#include <ogi_phylo/rs_locus_trajectory.hpp>
#include <ogi_phylo/larch3.hpp>
#include <unistd.h>
namespace app362 {
using namespace ogi_phylo;
namespace b=descent358;namespace r=round359;namespace old=local357;
namespace prot=protected360;namespace l=ogi_phylo::larch3;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
constexpr uint64_t A=63,AA=511,B=uint64_t{15}<<10,BA=uint64_t{127}<<9,PRIMARY=uint64_t{3}<<22;
inline const char* phase="setup";
[[noreturn]] inline void failed(const char* text,int line){fprintf(stderr,"app362:%d %s phase=%s\n",line,text,phase);abort();}
#define REQUIRE362(x) do{if(!(x))::app362::failed(#x,__LINE__);}while(false)
inline uint64_t population(uint64_t v){uint64_t n{};for(;v;v&=v-1)++n;return n;}
inline b::tree literal(){
 b::tree t{};t.leaves=t.count=32;for(unsigned i=0;i<32;++i)t.nodes[i].leaf=int(i);
 const auto j=[&](int a,int c){return old::join(t,a,c);};
 const int a=j(0,1),c=j(2,3),d=j(4,5);t.part=j(j(a,c),d);
 const int a_sibling=j(6,j(7,8));t.anchor=j(t.part,a_sibling);
 const int bp=j(j(10,11),j(12,13)),bs=j(9,j(14,15)),ba=j(bp,bs);
 int roots[8]{};for(unsigned i=0;i<8;++i)roots[i]=j(int(16+2*i),int(17+2*i));
 // Each outside merge has a two-leaf child. In particular the eight-leaf
 // proper outside clade is6+2, so it cannot add a both-children>=3 anchor.
 int outside=roots[0];for(unsigned i=1;i<8;++i)outside=j(outside,roots[i]);
 t.root=j(j(t.anchor,ba),outside);REQUIRE362(t.count==63&&old::members(t,t.anchor)==AA&&old::members(t,bp)==B&&old::members(t,ba)==BA);return t;
}
inline b::tree outside_donor(){auto t=literal();const auto a=t.nodes[25].parent,c=t.nodes[26].parent;
 REQUIRE362(a>=0&&c>=0&&a!=c&&t.nodes[unsigned(a)].right==25&&t.nodes[unsigned(c)].left==26);
 t.nodes[unsigned(a)].right=26;t.nodes[unsigned(c)].left=25;t.nodes[25].parent=c;t.nodes[26].parent=a;return t;}
inline prot::binding marks(){prot::binding out{};out.add(AA);out.add(A);out.add(BA);out.add(PRIMARY);return out;}
inline b::tree selected(b::tree t,uint64_t anchor,unsigned slot){t.anchor=r::node_for(t,anchor);const auto& n=t.nodes[unsigned(t.anchor)];t.part=slot?n.right:n.left;return t;}
struct anchor {int id{};uint64_t set{},children[2]{};bool admitted[2]{};};
struct domain {anchor rows[64]{};unsigned count{};uint64_t raw{},excluded{},slots{},excluded_slots{};};
inline domain enumerate(const b::tree& t,uint64_t low=7,uint64_t high=9,uint64_t leaves=none,uint64_t nodes=none){domain out{};
 const auto walk=[&](auto&& self,int id)->uint64_t{const auto& n=t.nodes[unsigned(id)];if(n.leaf>=0)return 1;
  const auto a=self(self,n.left),c=self(self,n.right),size=a+c;
  if(id!=t.root&&size>=low&&size<=high&&a>=3&&c>=3){++out.raw;const bool x=a<=leaves&&2*a-1<=nodes,y=c<=leaves&&2*c-1<=nodes;
   out.slots+=x+y;out.excluded_slots+=2-x-y;if(x||y){REQUIRE362(out.count<64);auto& row=out.rows[out.count++];row={id,old::members(t,id),{a,c},{x,y}};}else ++out.excluded;}
  return size;};REQUIRE362(walk(walk,t.root)==t.leaves);return out;}
struct choice {b::tree selected{};uint64_t ordinal{},slot{},initial{},next{},draws{};domain universe{};};
inline choice choose(const b::tree& t,uint64_t seed,uint64_t leaves=none,uint64_t nodes=none){choice out{};out.universe=enumerate(t,7,9,leaves,nodes);REQUIRE362(out.universe.count);
 b::random random{seed};out.initial=seed;out.ordinal=random.ordinal(out.universe.count);const auto& row=out.universe.rows[out.ordinal];
 const auto count=uint64_t(row.admitted[0])+row.admitted[1];const auto rank=random.ordinal(count);out.slot=row.admitted[0]?(rank?1u:0u):1u;
 out.selected=selected(t,row.set,unsigned(out.slot));out.next=random.state;out.draws=random.draws;return out;}
struct prediction {choice select{};b::model local{};};
inline prediction predict(const b::tree& t,const b::data& d,uint64_t seed,unsigned starts=1){prediction out{};out.select=choose(t,seed);out.local=prot::predict(out.select.selected,d,marks(),out.select.next,{starts,3,1});return out;}
inline uint64_t members(const rs_fold& fold,uint64_t id){uint64_t bits{},leaf{};auto c=fold.begin_clade(id);while(fold.next_clade(c,leaf)){REQUIRE362(leaf<32);bits|=uint64_t{1}<<leaf;}return bits;}
inline uint64_t cut(const rs_fold& fold,uint64_t bits){uint64_t found=none;for(uint64_t id=0;id<fold.node_count();++id)if(members(fold,id)==bits){REQUIRE362(found==none);found=id;}REQUIRE362(found!=none);return found;}
inline b::tree read(const rs_fold& fold){auto t=old::read_tree(fold);t.part=r::node_for(t,A);t.anchor=r::node_for(t,AA);return t;}
inline void verify(const rs_fold& fold,const b::tree& expected,const b::data& d){const auto got=read(fold);REQUIRE362(b::same_ordered(got,got.root,expected,expected.root));b::observations(fold,expected,d);
 const auto truth=b::score(expected,d);memory_budget q{64*mib};error e{};rs_score_metrics r{};REQUIRE362(fold.score({},r,e,&q)&&r.completed&&r.score==truth.total&&r.ua_score==truth.ua&&!q.current());}
inline l::workspace_options options(storage_backend storage=storage_backend::chain){auto out=preparation356::options(storage);out.aggregate_bytes=512*mib;
 out.controller_bytes=out.seed_bytes=out.working_bytes=out.score_bytes=out.merge_bytes=out.output_bytes=16*mib;out.tile_sites=3;return out;}
inline rs_locus_trajectory_limits limits(uint64_t loci=2,uint64_t starts=1){rs_locus_trajectory_limits out{};out.max_loci=loci;out.search.starts=starts;out.search.max_sweeps=3;
 out.search.perturbations=1;out.search.max_keys=128;out.search.max_donors=8;out.search.local.kernel.work.max_work=1000000000;return out;}
struct files {char source[2][768]{},outside[2][768]{},useful[768]{},bank[768]{},builder[768]{},history[768]{},point[768]{},before[768]{},after[768]{};
 explicit files(const char* dir){for(unsigned i=0;i<2;++i){REQUIRE362(snprintf(source[i],sizeof source[i],"%s/source-%u.pb",dir,i)>0);REQUIRE362(snprintf(outside[i],sizeof outside[i],"%s/outside-%u.pb",dir,i)>0);}
 REQUIRE362(snprintf(useful,sizeof useful,"%s/useful.pb",dir)>0&&snprintf(bank,sizeof bank,"%s/state.bank",dir)>0&&snprintf(builder,sizeof builder,"%s/state.builder",dir)>0&&snprintf(history,sizeof history,"%s/old.session",dir)>0&&snprintf(point,sizeof point,"%s/point.pb",dir)>0&&snprintf(before,sizeof before,"%s/before.bank",dir)>0&&snprintf(after,sizeof after,"%s/after.bank",dir)>0);}
};
inline void emit(const files& q){for(unsigned i=0;i<2;++i){b::data d{};d.flat=i;b::write(q.source[i],literal(),d);b::write(q.outside[i],outside_donor(),d);}b::data d{};b::write(q.useful,predict(literal(),d,2).local.best,d);}
inline void same_file(const char* a,const char* c){FILE* x=fopen(a,"rb"),*y=fopen(c,"rb");REQUIRE362(x&&y);uint8_t p[4096]{},q[4096]{};
 for(;;){const auto n=fread(p,1,sizeof p,x),m=fread(q,1,sizeof q,y);REQUIRE362(n==m&&!memcmp(p,q,n));if(!n)break;}REQUIRE362(!ferror(x)&&!ferror(y)&&!fclose(x)&&!fclose(y));}
inline l::rs_part_bank_stats bank_stats(l::workspace& w,l::rs_part_bank_handle bank){l::rs_part_bank_stats r{};error e{};REQUIRE362(w.inspect_rs_part_bank(bank,r,e));return r;}
inline void same_bank(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& c){REQUIRE362(a.version==c.version&&a.donor_count==c.donor_count&&a.anchor_cut==c.anchor_cut&&a.family.seed_score==c.family.seed_score&&a.family.seed_ua_score==c.family.seed_ua_score&&a.family.derivations==c.family.derivations&&a.cursor_available==c.cursor_available&&a.next_rng_state==c.next_rng_state&&a.lineage_rounds==c.lineage_rounds);}
struct setup {l::rs_fold_handle original{},alias{};l::rs_part_bank_handle bank{};l::rs_conditional_chart_builder_handle builder{};l::rs_conditional_chart_session_handle old{};
 l::resident_rs_conditional_session_report history{};l::rs_conditional_accumulation_info stream{};b::data data{};};
inline void plan(const rs_fold& fold,rs_conditional_port_spec (&ports)[3]){ports[0]={cut(fold,AA),rs_conditional_port_role::mandatory};ports[1]={cut(fold,A),rs_conditional_port_role::mandatory};ports[2]={cut(fold,BA),rs_conditional_port_role::mandatory};}
inline setup begin(l::workspace& w,const files& q,bool flat=false,uint64_t source_cap=64,bool useful=false){setup s{};s.data.flat=flat;error e{};s.original=preparation356::load(w,"source",q.source[flat]);
 const auto donor=preparation356::load(w,"outside",q.outside[flat]);rs_part_family_limits p{};p.max_sources=source_cap;p.kernel.work.max_work=1000000000;
 l::resident_rs_part_bank_report started{};REQUIRE362(w.begin_rs_part_bank("bank",s.original,{preparation356::text("descent358-leaf-022"),2},p,l::rs_part_bank_mode::partitioned,s.bank,started,e));
 l::resident_rs_part_bank_chart_add_report added{};REQUIRE362(w.add_rs_part_bank_chart(s.bank,donor,32,32,{},added,e)&&added.source_added&&w.drop_rs_fold(donor,e));
 if(useful){REQUIRE362(!flat);const auto improved=preparation356::load(w,"useful",q.useful);REQUIRE362(w.add_rs_part_bank_chart(s.bank,improved,32,32,{},added,e)&&added.source_added&&w.drop_rs_fold(improved,e));}
 const auto* source=w.rs_fold_view(s.original,e);REQUIRE362(source);rs_conditional_port_spec ports[3]{};plan(*source,ports);l::resident_rs_conditional_builder_report built{};
 REQUIRE362(w.begin_rs_conditional_chart_builder("builder",s.bank,ports,3,{7,9},p,s.builder,built,e));
 l::resident_rs_bank_carrier_report alias{};REQUIRE362(w.share_rs_part_bank_carrier("old_alias",s.bank,s.alias,alias,e)&&alias.shared&&alias.published&&alias.backing_references>=2&&alias.bank_version==started.after.version+1+uint64_t(useful));
 const auto* named=w.rs_fold_view(s.alias,e);REQUIRE362(named&&named->shares_backing(*source));
 REQUIRE362(w.begin_rs_conditional_chart_search("old",s.builder,{},s.old,s.history,e));
 l::resident_rs_conditional_accumulation_report stream{};REQUIRE362(w.begin_rs_conditional_chart_accumulation(s.builder,123,1,{7,9},{},stream,e)&&w.inspect_rs_conditional_chart_accumulation(s.builder,s.stream,e));return s;}
inline void verify_plan(l::workspace& w,const setup& s,const rs_fold& current){const uint64_t sets[]{AA,A,BA};error e{};rs_conditional_chart_metrics owner{};
 REQUIRE362(w.inspect_rs_conditional_chart_builder(s.builder,owner,e)&&owner.owner.ports==3);for(unsigned i=0;i<3;++i){rs_conditional_port_metrics p{};REQUIRE362(w.inspect_rs_conditional_chart_builder_port(s.builder,i,p,e)&&p.ordinal==i&&p.role==rs_conditional_port_role::mandatory&&members(current,p.carrier_cut)==sets[i]&&p.parent==(i==1?0:none)&&p.depth==(i==1?2u:1u));}}
inline void old_unchanged(l::workspace& w,const setup& s){error e{};l::resident_rs_conditional_session_report r{};l::rs_conditional_accumulation_info stream{};
 REQUIRE362(w.inspect_rs_conditional_chart_session(s.old,r,e)&&r.progress.phase==s.history.progress.phase&&r.progress.version==s.history.progress.version&&r.progress.work==s.history.progress.work&&r.progress.prefixes_completed==s.history.progress.prefixes_completed&&r.progress.search.upper_bound==s.history.progress.search.upper_bound);
 REQUIRE362(w.inspect_rs_conditional_chart_accumulation(s.builder,stream,e)&&stream.stream.next_rng_state==s.stream.stream.next_rng_state&&stream.stream.work==s.stream.stream.work&&stream.stream.batches_committed==s.stream.stream.batches_committed&&stream.stream.sources_committed==s.stream.stream.sources_committed);}
inline void checkpoint(l::workspace& w,const setup& s,const files& q){error e{};l::resident_rs_part_bank_checkpoint_report b{};l::resident_rs_conditional_persistence_report c{};
 REQUIRE362(w.checkpoint_rs_part_bank(s.bank,q.bank,{},b,e)&&b.completed&&b.published&&w.checkpoint_rs_conditional_chart_builder(s.builder,q.builder,{},c,e)&&c.persistence.published);}
inline void empty(l::workspace& w){error e{};l::workspace_snapshot snapshot{};REQUIRE362(w.list_objects(snapshot,e)&&!w.object_count()&&!snapshot.has_part_bank&&!snapshot.private_owned_bytes&&!snapshot.private_reserved_bytes);}
}
