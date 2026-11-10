#pragma once
// Independent App368 client. Old fixtures provide topology transport only.
// All observations, value assertions and language construction are authored here.
#include "../rs_local_spr_original_fixture.hpp"
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/rs_locus_trajectory.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi/new.hpp>
#include <unistd.h>

namespace app368 {
using namespace ogi_phylo;
namespace old=local357;
using tree=old::tree;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
constexpr uint64_t work=uint64_t{4000000000},inf=uint64_t{1}<<48;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* s,int line){fprintf(stderr,"app368:%d %s phase=%s\n",line,s,phase);abort();}
#define CHECK368(x) do{if(!(x))::app368::fail(#x,__LINE__);}while(false)
inline uint64_t add(uint64_t a,uint64_t b){CHECK368(b<=none-a);return a+b;}
inline uint64_t multiply(uint64_t a,uint64_t b){CHECK368(!a||b<=none/a);return a*b;}
inline unsigned population(uint64_t n){unsigned out{};while(n){out+=unsigned(n&1);n>>=1;}return out;}
inline uint64_t range(unsigned first,unsigned count){CHECK368(count&&first+count<=32);return ((uint64_t{1}<<count)-1)<<first;}
inline void name(unsigned leaf,char (&out)[40]){CHECK368(snprintf(out,sizeof out,"app368-leaf-%03u",leaf)>0);}
struct data {
 static constexpr unsigned patterns=12;
 unsigned mode{};
 uint64_t weights[patterns]{13,2,5,7,3,11,17,19,23,29,31,37};
 explicit data(unsigned m=0):mode{m}{CHECK368(m<=3);}
 uint64_t sites()const{uint64_t n{};for(auto w:weights)n=add(n,w);return n;}
 unsigned pattern(uint64_t site)const{for(unsigned p=0;p<patterns;++p){if(site<weights[p])return p;site-=weights[p];}fail("site outside authored data",__LINE__);}
 uint8_t reference(unsigned p)const{return uint8_t(p%4);}
 uint8_t mask(unsigned leaf,unsigned p)const{
  const unsigned ref=p%4,g=p/4;const auto a=uint8_t(1u<<ref),b=uint8_t(1u<<((ref+1)%4)),c=uint8_t(1u<<((ref+2)%4));
  if(mode==3)return leaf==16||leaf==17?b:leaf==18?a:15;
  if(mode==1)return uint8_t(b|((leaf&1)?c:0));
  if(mode==2){const unsigned in=leaf%16;if(in>=4)return 15;return in==0||in==2?a:b;}
  if(g==0){const unsigned in=leaf%4;return in==0||in==2?a:b;}
  if(g==1)return leaf<16?uint8_t(b|((leaf%3)?c:0)):uint8_t(c|((leaf&1)?a:0));
  CHECK368(g==2);return leaf<16?uint8_t(a|b):uint8_t(b|c);
 }
};
inline int group4(tree& t,unsigned first,unsigned variant){
 if(variant==1)return old::join(t,old::join(t,int(first),int(first+2)),old::join(t,int(first+1),int(first+3)));
 if(variant==2)return old::join(t,int(first+3),old::join(t,int(first+2),old::join(t,int(first+1),int(first))));
 return old::join(t,old::join(t,int(first),int(first+1)),old::join(t,int(first+2),int(first+3)));
}
inline int group8(tree& t,unsigned first,unsigned variant,bool absent){
 if(absent)return old::join(t,old::join(t,old::join(t,int(first),int(first+4)),old::join(t,int(first+1),int(first+5))),old::join(t,old::join(t,int(first+2),int(first+6)),old::join(t,int(first+3),int(first+7))));
 return old::join(t,group4(t,first,variant),group4(t,first+4,variant));
}
// All variants share all names and masks. The left sixteen names are the
// represented region. The right sixteen provide a genuinely unrepresented
// whole-locus alternative, within the public inclusive13--100 acquisition band.
inline tree make_tree(unsigned variant=0,unsigned leaves=32){
 CHECK368(leaves==32&&variant<=6);tree t{};t.count=t.leaves=leaves;
 for(unsigned l=0;l<leaves;++l)t.nodes[l].leaf=int(l);
 const unsigned inside=variant==1?1:variant==6?2:0;
 const int left=old::join(t,group8(t,0,inside,variant==2),group8(t,8,inside,variant==3));
 const int right=old::join(t,group8(t,16,variant==4||variant==6?1:0,false),group8(t,24,variant==4||variant==6?1:0,false));
 t.part=t.anchor=left;t.root=old::join(t,left,right);
 if(variant==5){auto& n=t.nodes[unsigned(t.root)];const auto temp=n.left;n.left=n.right;n.right=temp;}
 CHECK368(t.count==63);return t;
}
inline tree small_tree(unsigned variant=0){tree t{};t.count=t.leaves=6;for(unsigned l=0;l<6;++l)t.nodes[l].leaf=int(l);t.part=t.anchor=group4(t,0,variant);t.root=old::join(t,t.part,old::join(t,4,5));return t;}
inline bool same_ordered(const tree& a,int ai,const tree& b,int bi){const auto& x=a.nodes[unsigned(ai)];const auto& y=b.nodes[unsigned(bi)];if(x.leaf>=0||y.leaf>=0)return x.leaf==y.leaf;return same_ordered(a,x.left,b,y.left)&&same_ordered(a,x.right,b,y.right);}
inline uint64_t members(const tree& t,int node){return old::members(t,node);}
inline int find(const tree& t,uint64_t set){int found=-1;for(unsigned n=0;n<t.count;++n)if(t.nodes[n].live&&members(t,int(n))==set){CHECK368(found<0);found=int(n);}return found;}
inline uint64_t members(const rs_fold& f,uint64_t node){uint64_t set{},leaf{};auto it=f.begin_clade(node);while(f.next_clade(it,leaf)){CHECK368(leaf<32&&!(set&(uint64_t{1}<<leaf)));set|=uint64_t{1}<<leaf;}return set;}
inline uint64_t cut(const rs_fold& f,uint64_t set){uint64_t found=none;for(uint64_t n=0;n<f.node_count();++n)if(members(f,n)==set){CHECK368(found==none);found=n;}CHECK368(found!=none);return found;}
inline uint64_t preorder(const rs_fold& f,uint64_t wanted){uint64_t ordinal{},result=none;auto walk=[&](auto&& self,uint64_t id)->void{if(id==wanted)result=ordinal;++ordinal;const auto* n=f.node(id);CHECK368(n);if(n->logical_leaf!=none)return;CHECK368(n->partition_count==1);const auto* p=f.partition(n->partitions_begin);CHECK368(p&&p->slot_count==2);for(unsigned side=0;side<2;++side){const auto* s=f.slot(p->slots_begin+side);CHECK368(s&&s->alternative_count==1);self(self,f.alternative(s->alternatives_begin));}};walk(walk,f.root());CHECK368(result!=none);return result;}
inline uint64_t depth(const rs_fold& f,uint64_t wanted){uint64_t result=none;auto walk=[&](auto&& self,uint64_t id,uint64_t d)->void{if(id==wanted)result=d;const auto* n=f.node(id);CHECK368(n);if(n->logical_leaf!=none)return;const auto* p=f.partition(n->partitions_begin);CHECK368(p&&p->slot_count==2);for(unsigned side=0;side<2;++side){const auto* s=f.slot(p->slots_begin+side);CHECK368(s&&s->alternative_count==1);self(self,f.alternative(s->alternatives_begin),d+1);}};walk(walk,f.root(),0);CHECK368(result!=none);return result;}
inline void retire(rs_fold& f){f.~rs_fold();::new(static_cast<void*>(&f))rs_fold{};CHECK368(!f.usable());}
inline bool graph_for(graph& out,memory_budget& memory,const tree& t,const data& d,error& e){
 constexpr char identity[]="App368/independent-raw12/complete-masks/v1";
 const auto sites=d.sites();uint64_t strings=sites+sizeof(identity)-1,alleles{};char names[32][40]{};
 for(unsigned l=0;l<t.leaves;++l){name(l,names[l]);strings+=strlen(names[l]);for(unsigned p=0;p<data::patterns;++p)alleles+=population(d.mask(l,p))*d.weights[p];}
 load_options options{.memory=&memory};
 if(!out.initialize({.nodes=t.count+1,.edges=t.count,.mutations=t.leaves*sites,.alleles=alleles,.strings=strings,.samples=t.leaves},options,e))return false;
 for(uint64_t s=0;s<sites;++s)out.strings[s]=uint8_t("ACGT"[d.reference(d.pattern(s))]);out.reference_sequence={0,sites};uint64_t at=sites;
 out.reference_id={at,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)out.strings[at++]=uint8_t(identity[i]);
 for(unsigned l=0;l<t.leaves;++l){out.samples[l]={at,strlen(names[l])};for(size_t i=0;i<strlen(names[l]);++i)out.strings[at++]=uint8_t(names[l][i]);auto& n=out.nodes[l+1];n.samples_begin=l;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=out.samples[l];}
 uint64_t edge{},mutation{},allele{};auto emit=[&](uint64_t parent,int child,unsigned side){auto& x=out.edges[edge];x={.source_id=int64_t(368000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=7};++edge;const int leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;for(uint64_t s=0;s<sites;++s){const auto p=d.pattern(s);const auto mask=d.mask(unsigned(leaf),p);out.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(d.reference(p)),.reference=int32_t(d.reference(p)),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};for(unsigned state=0;state<4;++state)if(mask&(1u<<state))out.alleles[allele++]=int32_t(state);++x.mutation_count;}};
 emit(0,t.root,0);for(unsigned n=t.leaves;n<t.count;++n){emit(n+1,t.nodes[n].left,0);emit(n+1,t.nodes[n].right,1);}
 CHECK368(at==strings&&edge==t.count&&mutation==t.leaves*sites&&allele==alleles);return finalize_graph(out,options,e);
}
inline void initialize(rs_fold& f,memory_budget& owner,const tree& t,const data& d){memory_budget raw{64*mib};{graph g{};error e{};rs_fold_metrics m{};CHECK368(graph_for(g,raw,t,d,e)&&f.initialize(g,{.memory=&owner},rs_normalization::input_order_left_comb,{work},m,e));}CHECK368(!raw.current());}
inline void write(const char* file,const tree& t,const data& d){memory_budget raw{64*mib};{graph g{};error e{};CHECK368(graph_for(g,raw,t,d,e)&&save_native(g,file,raw,e));}CHECK368(!raw.current());}
inline void observations(const rs_fold& f,const tree& t,const data& d){CHECK368(f.observations().leaf_count()==t.leaves&&f.observations().site_count()==d.sites());constexpr char identity[]="App368/independent-raw12/complete-masks/v1";const auto id=f.observations().reference_identity();CHECK368(id.size==sizeof(identity)-1&&!memcmp(id.data,identity,id.size));error e{};for(unsigned l=0;l<t.leaves;++l){char text[40]{};name(l,text);const auto n=f.name(l);CHECK368(n.size==strlen(text)&&!memcmp(n.data,text,n.size));for(uint64_t s=0;s<d.sites();++s){uint8_t mask{};CHECK368(f.mask(l,s+1,mask,e)&&mask==d.mask(l,d.pattern(s)));}}
 unsigned reps[data::patterns]{},which[data::patterns]{},classes{};uint64_t weights[data::patterns]{},positions[data::patterns]{},at{};
 for(unsigned p=0;p<data::patterns;++p){positions[p]=at;at+=d.weights[p];unsigned c{};for(;c<classes;++c){bool equal=d.reference(p)==d.reference(reps[c]);for(unsigned l=0;l<t.leaves;++l)equal=equal&&d.mask(l,p)==d.mask(l,reps[c]);if(equal)break;}if(c==classes)reps[classes++]=p;which[p]=c;weights[c]+=d.weights[p];}
 CHECK368(f.observations().class_count()==classes);uint64_t ids[data::patterns]{};for(unsigned c=0;c<classes;++c){ids[c]=f.observations().site_class(positions[reps[c]]+1);const auto* r=f.observations().class_info(ids[c]);CHECK368(r&&r->reference==d.reference(reps[c])&&r->weight==weights[c]);for(unsigned before=0;before<c;++before)CHECK368(ids[c]!=ids[before]);}for(unsigned p=0;p<data::patterns;++p)for(uint64_t i=0;i<d.weights[p];++i)CHECK368(f.observations().site_class(positions[p]+i+1)==ids[which[p]]);
}
inline rs_part_family_limits family(){rs_part_family_limits x{};x.max_sources=64;x.max_options=64;x.max_derivations=100000;x.kernel.work.max_work=work;x.kernel.max_classes=64;x.kernel.tile_classes=4;return x;}
inline rs_context_limits calls(){return family().kernel;}
inline rs_locus_trajectory_limits policy(unsigned loci=4,unsigned starts=3){rs_locus_trajectory_limits x{};x.domain=rs_locus_search_domain::whole_locus;x.endpoint_storage=rs_locus_endpoint_storage::owned_local;x.max_loci=loci;x.whole={13,100,2};x.search.starts=starts;x.search.max_sweeps=3;x.search.perturbations=1;x.search.max_keys=128;x.search.max_donors=16;x.search.local.max_nodes=199;x.search.local.max_moves=39601;x.search.local.max_trials=12672320;x.search.local.workers=1;x.search.local.kernel=calls();return x;}
constexpr uint64_t plan_members[]{0xffff,0xff,0xf,0xf0,0xff00,0xf00,0xf000};
constexpr uint64_t plan_parents[]{none,0xffff,0xff,0xff,0xffff,0xff00,0xff00};
inline rs_conditional_port_role role(unsigned p){return p==0||p==1||p==4?rs_conditional_port_role::mandatory:rs_conditional_port_role::optional;}
inline unsigned plan(const rs_fold& carrier,rs_conditional_port_spec (&out)[7]){for(unsigned p=0;p<7;++p)out[p]={cut(carrier,plan_members[p]),role(p)};return 7;}
using native_domain_metrics=rs_local_domain_metrics;
using native_persistence_metrics=rs_local_domain_persistence_metrics;
inline rs_local_domain_allowances allowances(uint64_t w_spent=0,uint64_t p_spent=0){return {work,w_spent,work,p_spent};}
struct memory_roles {
 memory_budget controller,domain,observations,context,local_owner,scratch,primary,alternate;
 explicit memory_roles(uint64_t bytes=64*mib):controller{bytes},domain{bytes},observations{bytes},context{bytes},local_owner{bytes},scratch{bytes},primary{bytes},alternate{bytes}{}
 explicit memory_roles(const uint64_t (&bytes)[8]):controller{bytes[0]},domain{bytes[1]},observations{bytes[2]},context{bytes[3]},local_owner{bytes[4]},scratch{bytes[5]},primary{bytes[6]},alternate{bytes[7]}{}
 rs_local_domain_budgets budgets(){return {&controller,&domain,&observations,&context,&local_owner,&scratch,&primary,&alternate};}
 load_options output(){return {.memory=&primary,.storage=storage_backend::chain,.force_hash_collisions=true};}
 bool empty()const{return !controller.current()&&!domain.current()&&!observations.current()&&!context.current()&&!local_owner.current()&&!scratch.current()&&!primary.current()&&!alternate.current();}
};
inline native_domain_metrics inspect(const rs_local_domain& domain){native_domain_metrics m{};error e{};CHECK368(domain.inspect(m,e));return m;}
struct fixture {
 memory_roles roles{};
 memory_budget legacy_backing{128*mib},legacy_domain{64*mib},legacy_query{64*mib};
 tree literal{};data input{};unsigned donor_count{};
 rs_fold carrier{},donors[3]{};
 rs_conditional_chart_builder builder{};
 rs_local_domain domain{};
 void setup(const data& d=data{},unsigned count=3,unsigned loci=4,unsigned starts=3,
     rs_local_domain_allowances allowed=allowances(),uint64_t seed=19,unsigned carrier_variant=0){
  CHECK368(count<=3&&carrier_variant<=1);input=d;donor_count=count;literal=make_tree(carrier_variant);initialize(carrier,legacy_backing,literal,input);
  for(unsigned n=0;n<count;++n)initialize(donors[n],legacy_backing,make_tree(n+1),input);
  const rs_fold* sources[]{&donors[0],&donors[1],&donors[2]};rs_conditional_port_spec ports[7]{};plan(carrier,ports);rs_conditional_chart_update_metrics cm{};error e{};
  CHECK368(builder.initialize(carrier,count?sources:nullptr,count,ports,7,{4,16},legacy_domain,legacy_query,family(),cm,e)&&cm.update.completed);
  const uint64_t protected_cuts[]{cut(carrier,0xffff),cut(carrier,0xff),cut(carrier,0xff00)};native_domain_metrics m{};
  CHECK368(domain.initialize(builder,carrier,cut(carrier,0xffff),protected_cuts,3,seed,policy(loci,starts),allowed,roles.budgets(),roles.output(),m,e)&&m.ready&&m.retained&&m.legacy_donors==0&&m.carrier_handles==1);
 }
 void retire_legacy(){builder.reset();retire(carrier);for(auto& donor:donors)retire(donor);CHECK368(!legacy_domain.current()&&!legacy_query.current());}
};
}
