#pragma once
// App369 original author: only completed independent fixtures supply transport.
// The mask language below is newly authored; no production row supplies truth.
#include "../app368/app368_oracle.hpp"

namespace app369 {
using namespace ogi_phylo;
namespace old=app368;
using tree=old::tree;
using language=old::language_value;
using word=old::word;
using objective=old::objective;
using row=old::four_row;
constexpr uint64_t none=old::none,mib=old::mib,work=old::work,inf=old::inf;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* text,int line){fprintf(stderr,"App369:%d %s phase=%s\n",line,text,phase);abort();}
#define CHECK369(x) do{if(!(x))::app369::fail(#x,__LINE__);}while(false)
inline uint64_t add(uint64_t a,uint64_t b){CHECK369(b<=none-a);return a+b;}
inline uint64_t mul(uint64_t a,uint64_t b){CHECK369(!a||b<=none/a);return a*b;}
struct data {
 static constexpr unsigned patterns=6;
 unsigned mode{};
 uint64_t weights[patterns]{13,5,7,11,3,2};
 explicit data(unsigned m=0):mode{m}{CHECK369(m<=3);}
 uint64_t sites()const{uint64_t n{};for(auto w:weights)n=add(n,w);return n;}
 unsigned pattern(uint64_t site)const{for(unsigned p=0;p<patterns;++p){if(site<weights[p])return p;site-=weights[p];}fail("site outside new authored data",__LINE__);}
 uint8_t reference(unsigned p)const{return uint8_t((p+2)%4);}
 uint8_t mask(unsigned leaf,unsigned p)const{
  CHECK369(leaf<32&&p<patterns);
  const unsigned a=reference(p),b=(a+1)%4,c=(a+2)%4;
  if(mode==1)return p==4?uint8_t(1u<<b):uint8_t((1u<<a)|(1u<<b)|((leaf%3==0)?1u<<c:0));
  if(p==4)return uint8_t(1u<<b); // A reference-root attachment, so UA is nonzero.
  if(p==5)return 15;              // A truly neutral character.
  if(mode==3){
   if(p<3)return leaf<16?uint8_t(1u<<((a+leaf%4)%4)):15;
   return leaf<16?uint8_t((1u<<a)|(1u<<c)):15;
  }
  if(p==3)return leaf<16?uint8_t(1u<<(leaf%8<4?a:b)):uint8_t(1u<<b);
  if(leaf>=16)return uint8_t(1u<<b);
  // Two weighted characters favor 02|13; the third favors 01|23.
  // Their optima conflict, giving useful intermediate strict incumbents.
  const bool second=p==2?(leaf%4>=2):(leaf%2!=0);
  return uint8_t(1u<<(second?b:a));
 }
};
inline void name(unsigned leaf,char (&out)[40]){CHECK369(snprintf(out,sizeof out,"App369-query-leaf-%02u",leaf)>0);}
inline bool graph_for(graph& out,memory_budget& memory,const tree& t,const data& d,error& e){
 constexpr char identity[]="App369/independent-query/raw-six/v1";
 const auto sites=d.sites();uint64_t strings=sites+sizeof(identity)-1,alleles{};char names[32][40]{};
 for(unsigned leaf=0;leaf<t.leaves;++leaf){name(leaf,names[leaf]);strings=add(strings,strlen(names[leaf]));for(unsigned p=0;p<data::patterns;++p)alleles=add(alleles,mul(old::population(d.mask(leaf,p)),d.weights[p]));}
 load_options options{.memory=&memory};
 if(!out.initialize({.nodes=t.count+1,.edges=t.count,.mutations=mul(t.leaves,sites),.alleles=alleles,.strings=strings,.samples=t.leaves},options,e))return false;
 for(uint64_t s=0;s<sites;++s)out.strings[s]=uint8_t("ACGT"[d.reference(d.pattern(s))]);out.reference_sequence={0,sites};uint64_t at=sites;
 out.reference_id={at,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)out.strings[at++]=uint8_t(identity[i]);
 for(unsigned leaf=0;leaf<t.leaves;++leaf){out.samples[leaf]={at,strlen(names[leaf])};for(size_t i=0;i<strlen(names[leaf]);++i)out.strings[at++]=uint8_t(names[leaf][i]);auto& n=out.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=out.samples[leaf];}
 uint64_t edge{},mutation{},allele{};
 auto emit=[&](uint64_t parent,int child,unsigned side){auto& x=out.edges[edge];x={.source_id=int64_t(369700+11*edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=5};++edge;const int leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;for(uint64_t s=0;s<sites;++s){const auto p=d.pattern(s);const auto mask=d.mask(unsigned(leaf),p);out.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(d.reference(p)),.reference=int32_t(d.reference(p)),.has_reference=true,.alleles_begin=allele,.allele_count=old::population(mask)};for(unsigned state=0;state<4;++state)if(mask&(1u<<state))out.alleles[allele++]=int32_t(state);++x.mutation_count;}};
 emit(0,t.root,0);for(unsigned n=t.leaves;n<t.count;++n){emit(n+1,t.nodes[n].left,0);emit(n+1,t.nodes[n].right,1);}
 CHECK369(at==strings&&edge==t.count&&mutation==mul(t.leaves,sites)&&allele==alleles);return finalize_graph(out,options,e);
}
inline void initialize(rs_fold& f,memory_budget& backing,const tree& t,const data& d){memory_budget raw{64*mib};{graph g{};error e{};rs_fold_metrics m{};CHECK369(graph_for(g,raw,t,d,e)&&f.initialize(g,{.memory=&backing},rs_normalization::input_order_left_comb,{work},m,e));}CHECK369(!raw.current());}
inline void write_native(const char* path,const tree& t,const data& d){memory_budget raw{64*mib};{graph g{};error e{};CHECK369(graph_for(g,raw,t,d,e)&&save_native(g,path,raw,e));}CHECK369(!raw.current());}
inline void observations(const rs_fold& f,const tree& t,const data& d){
 CHECK369(f.observations().leaf_count()==t.leaves&&f.observations().site_count()==d.sites());
 constexpr char identity[]="App369/independent-query/raw-six/v1";const auto id=f.observations().reference_identity();CHECK369(id.size==sizeof(identity)-1&&!memcmp(id.data,identity,id.size));error e{};
 for(unsigned leaf=0;leaf<t.leaves;++leaf){char text[40]{};name(leaf,text);const auto actual=f.name(leaf);CHECK369(actual.size==strlen(text)&&!memcmp(actual.data,text,actual.size));for(uint64_t s=0;s<d.sites();++s){uint8_t mask{};CHECK369(f.mask(leaf,s+1,mask,e)&&mask==d.mask(leaf,d.pattern(s)));}}
}
template<class Masks> inline row states(const tree& t,const Masks& d,unsigned p,int id){
 const auto& n=t.nodes[unsigned(id)];CHECK369(n.live);row out{};
 if(n.leaf>=0){for(unsigned s=0;s<4;++s)out.state[s]=(d.mask(unsigned(n.leaf),p)&(1u<<s))?0:inf;return out;}
 const auto a=states(t,d,p,n.left),b=states(t,d,p,n.right);
 for(unsigned parent=0;parent<4;++parent){uint64_t left=inf,right=inf;for(unsigned child=0;child<4;++child){const auto x=a.state[child]+uint64_t(parent!=child),y=b.state[child]+uint64_t(parent!=child);if(x<left)left=x;if(y<right)right=y;}out.state[parent]=left+right;}return out;
}
inline objective score(const tree& t,const data& d){objective out{};for(unsigned p=0;p<data::patterns;++p){const auto r=states(t,d,p,t.root);const auto minimum=old::minimum(r);uint64_t closed=inf;for(unsigned s=0;s<4;++s){const auto value=r.state[s]+uint64_t(s!=d.reference(p));if(value<closed)closed=value;}const auto ua=uint64_t(r.state[d.reference(p)]!=minimum);CHECK369(closed==minimum+ua);out.total=add(out.total,mul(closed,d.weights[p]));out.ua=add(out.ua,mul(ua,d.weights[p]));}return out;}
// This oracle enumerates internal colors; terminal costs are raw mask membership.
// It neither recurses using Sankoff nor calls any scoring API.
template<class Masks> inline row brute(const tree& t,const Masks& d,unsigned p){
 CHECK369(t.leaves>=2&&t.leaves<=6);int ids[5]{},index[64]{};for(auto& x:index)x=-1;unsigned count{};
 for(unsigned n=0;n<t.count;++n)if(t.nodes[n].live&&t.nodes[n].leaf<0){CHECK369(count<5);ids[count]=int(n);index[n]=int(count++);}CHECK369(count==t.leaves-1);
 row out{};for(auto& x:out.state)x=inf;
 const unsigned assignments=1u<<(2*count);
 for(unsigned assignment=0;assignment<assignments;++assignment){unsigned colors[5]{},bits=assignment;for(unsigned n=0;n<count;++n){colors[n]=bits&3;bits>>=2;}uint64_t cost{};for(unsigned n=0;n<count;++n){const auto& node=t.nodes[unsigned(ids[n])];const int children[]{node.left,node.right};for(const auto child:children){const auto& x=t.nodes[unsigned(child)];if(x.leaf>=0)cost+=!(d.mask(unsigned(x.leaf),p)&(1u<<colors[n]));else{CHECK369(index[unsigned(child)]>=0);cost+=colors[n]!=colors[unsigned(index[unsigned(child)])];}}}const auto root=colors[unsigned(index[unsigned(t.root)])];if(cost<out.state[root])out.state[root]=cost;}
 return out;
}
inline void verify(const rs_fold& f,const tree& expected,const data& d){const auto actual=old::old::read_tree(f);CHECK369(old::same_ordered(actual,actual.root,expected,expected.root));observations(f,expected,d);const auto answer=score(expected,d);memory_budget scratch{64*mib};rs_score_metrics m{};error e{};CHECK369(f.score({work},m,e,&scratch)&&m.completed&&m.score==answer.total&&m.ua_score==answer.ua&&!scratch.current());}
inline rs_chart_session_limits limits(uint64_t max_work=work,uint64_t prefixes=100000,uint64_t witnesses=64){rs_chart_session_limits out{};out.family=old::family();out.family.kernel.work.max_work=max_work;out.max_prefixes=prefixes;out.max_extra_witnesses=witnesses;return out;}
inline rs_local_domain_metrics inspect(const rs_local_domain& domain){rs_local_domain_metrics m{};error e{};CHECK369(domain.inspect(m,e));return m;}
inline rs_local_query_basis basis(const rs_local_domain& domain){rs_local_query_basis b{};error e{};CHECK369(domain.query_basis(b,e));return b;}
struct fixture {
 old::memory_roles roles{};
 memory_budget input_backing{128*mib},input_domain{64*mib},input_query{64*mib};
 data input{};tree literal{};rs_fold carrier{},donors[3]{};rs_conditional_chart_builder builder{};rs_local_domain domain{};
 fixture()=default;
 explicit fixture(const uint64_t (&caps)[8]):roles{caps}{}
 void setup(unsigned mode=0,unsigned carrier_variant=0,rs_local_domain_allowances allowance=old::allowances(113,227),bool protect_optional=false){
  CHECK369(roles.empty()&&!input_backing.current()&&!input_domain.current()&&!input_query.current());
  input=data{mode};literal=old::make_tree(carrier_variant);initialize(carrier,input_backing,literal,input);
  // Source values seed the initial owned language only. Every actual owner
  // query runs after these wrappers and the builder have been destroyed.
  const unsigned variants[]{carrier_variant==1?0u:1u,2u,3u};for(unsigned i=0;i<3;++i)initialize(donors[i],input_backing,old::make_tree(variants[i]),input);
  const rs_fold* source[]{&donors[0],&donors[1],&donors[2]};rs_conditional_port_spec ports[7]{};old::plan(carrier,ports);rs_conditional_chart_update_metrics cm{};error e{};
  CHECK369(builder.initialize(carrier,source,3,ports,7,{4,16},input_domain,input_query,old::family(),cm,e)&&cm.update.completed);
  const uint64_t protected_cuts[]{old::cut(carrier,0xffff),old::cut(carrier,0xff),old::cut(carrier,0xff00),old::cut(carrier,0xf),old::cut(carrier,0xf0),old::cut(carrier,0xf00),old::cut(carrier,0xf000)};rs_local_domain_metrics m{};
  CHECK369(domain.initialize(builder,carrier,old::cut(carrier,0xffff),protected_cuts,protect_optional?7:3,31337,old::policy(2,2),allowance,roles.budgets(),roles.output(),m,e)&&m.ready&&m.retained&&m.legacy_donors==0);
 }
 void retire_inputs(){
  builder.reset();old::retire(carrier);for(auto& donor:donors)old::retire(donor);
  CHECK369(!carrier.usable());for(const auto& donor:donors)CHECK369(!donor.usable());
  CHECK369(!input_domain.current()&&!input_query.current());
  // The owner may retain an owned alias of the original carrier, including its
  // observation backing. That charged backing survives the retired wrappers;
  // it must drain after the owner and the final external alias retire.
  const auto current=inspect(domain);CHECK369(current.ready&&current.retained&&current.legacy_donors==0);
 }
 void check_retired()const{CHECK369(roles.empty()&&!input_backing.current()&&!input_domain.current()&&!input_query.current());}
 language values()const{error e{};const auto* v=domain.language_view(e);CHECK369(v);return old::capture(*v);}
 tree current()const{error e{};const auto* f=domain.carrier_view(e);CHECK369(f);return old::old::read_tree(*f);}
};
inline language expected_language(unsigned carrier_variant=0){language out{};for(unsigned p=0;p<7;++p){old::port_value v{};v.members=old::plan_members[p];v.parent_members=old::plan_parents[p];v.role=old::role(p);out.ports.push_back(v);}old::append_literal(out,old::make_tree(carrier_variant));const unsigned variants[]{carrier_variant==1?0u:1u,2u,3u};for(auto v:variants)old::append_literal(out,old::make_tree(v));return out;}
struct finite_result{objective best{};uint64_t words{},strict{},neutral{},worse{},inactive{},nested{};};
inline finite_result enumerate(const language& v,const tree& carrier,const data& d){
 const auto all=old::words(v);CHECK369(!all.empty()&&all.size()<=4096);const auto seed=score(carrier,d);finite_result out{};out.best=seed;
 for(const auto& w:all){const auto t=old::emit(v,carrier,w);const auto x=score(t,d);++out.words;out.strict+=x.total<seed.total;out.neutral+=x.total==seed.total;out.worse+=x.total>seed.total;out.inactive+=w.rows.size()<v.ports.size();for(const auto& c:w.rows)out.nested+=v.ports[size_t(c.port)].parent_members!=none;if(x.total<out.best.total)out.best=x;}
 return out;
}
}
