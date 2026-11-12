#pragma once
// C345/App377 ORIGINAL. Reuse notice: CLOSED App372 bounded tree/member lists,
// role holders and public fold decoding; CLOSED App376 byte/fault plumbing and
// four-tip key enumeration. New topology/masks/large-profile laws below are
// independently authored. No current producer/private implementation was read.
// Authoring is text-only: Root alone builds, executes and scores these fixtures.
#include "app376_prepared/fixture.hpp"
#include <ogi_phylo/rs_local_prepared_refinement.hpp>

namespace large377 {
using namespace ogi_phylo;
namespace b=app372_bootstrap;namespace old=original373;namespace closed=prep376;
using tree=b::tree;using members=b::member_list;using roles=b::roles;using io_roles=old::io_roles;
constexpr uint64_t none=UINT64_MAX,mib=uint64_t{1}<<20,work=4000000000ULL;
constexpr uint64_t old_ceiling=600000000000ULL,ceiling=2000000000000ULL;
constexpr uint64_t carried_w=600000000011ULL,carried_p=600000000029ULL;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* s,int line){::fprintf(stderr,"C345/App377 ORIGINAL:%d %s phase=%s\n",line,s,phase);::abort();}
#define L377(x) do{if(!(x))::large377::fail(#x,__LINE__);}while(false)
inline uint64_t add(uint64_t a,uint64_t c){L377(c<=none-a);return a+c;}
inline uint64_t mul(uint64_t a,uint64_t c){L377(!a||c<=none/a);return a*c;}
inline members interval(unsigned first,unsigned n){members out{};for(unsigned i=0;i<n;++i)out.push_back(first+i);return out;}
inline tree literal(const closed::key* quartet=nullptr){tree t{};t.leaves=303;t.nodes.resize(t.leaves);for(unsigned l=0;l<t.leaves;++l)t.nodes[l].leaf=int(l);
 int q{};if(quartet){size_t at{};const auto decode=[&](auto&& self)->int{L377(at+2<=quartet->count);const auto tag=quartet->words[at++],value=quartet->words[at++];if(!tag){L377(value<4);return int(value);}L377(tag==1&&!value);const auto left=self(self),right=self(self);return b::join(t,left,right);};q=decode(decode);L377(at==quartet->count);}
 else{const auto ac=b::join(t,0,2),acb=b::join(t,ac,1);q=b::join(t,acb,3);}
 const auto free_eight=b::join(t,q,b::balanced(t,4,4));const auto nested=b::join(t,free_eight,b::balanced(t,8,93));
 t.primary=b::join(t,nested,b::balanced(t,101,200));t.root=b::join(t,t.primary,b::balanced(t,301,2));L377(t.nodes.size()==605);return t;}
struct data {
 static constexpr unsigned patterns=3;uint64_t weights[3]{7,3,5};
 uint64_t sites()const{return 15;}
 unsigned pattern(uint64_t s)const{for(unsigned p=0;p<3;++p){if(s<weights[p])return p;s-=weights[p];}fail("literal site",__LINE__);}
 uint8_t reference(unsigned p)const{constexpr uint8_t r[]{1,0,3};L377(p<3);return r[p];}
 uint8_t mask(unsigned l,unsigned p)const{L377(l<303&&p<3);if(p==1)return 4;if(p==2)return 9;if(l<2)return 1;if(l<4||l>=301)return 2;return 15;}
};
inline void name(unsigned leaf,char (&out)[48]){L377(::snprintf(out,sizeof out,"App377-original-tip-%03u",leaf)>0);}
inline void graph_for(graph& g,memory_budget& memory,const tree& t,const data& d){constexpr char identity[]="App377/ORIGINAL-large-profile/masks-v1";uint64_t strings=add(d.sites(),sizeof(identity)-1),alleles{};
 for(unsigned l=0;l<t.leaves;++l){char text[48]{};name(l,text);strings=add(strings,::strlen(text));for(unsigned p=0;p<3;++p)alleles=add(alleles,mul(b::population(d.mask(l,p)),d.weights[p]));}
 load_options options{.memory=&memory,.max_nodes=100000,.max_edges=400000};error e{};L377(g.initialize({.nodes=t.nodes.size()+1,.edges=t.nodes.size(),.mutations=mul(t.leaves,d.sites()),.alleles=alleles,.strings=strings,.samples=t.leaves},options,e));
 for(uint64_t s=0;s<d.sites();++s)g.strings[s]=uint8_t("ACGT"[d.reference(d.pattern(s))]);g.reference_sequence={0,d.sites()};uint64_t at=d.sites();g.reference_id={at,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)g.strings[at++]=uint8_t(identity[i]);
 for(unsigned l=0;l<t.leaves;++l){char text[48]{};name(l,text);const auto n=::strlen(text);g.samples[l]={at,n};for(size_t i=0;i<n;++i)g.strings[at++]=uint8_t(text[i]);auto& node=g.nodes[l+1];node.samples_begin=l;node.sample_count=1;node.compat_sample_present=true;node.compat_sample=g.samples[l];}
 uint64_t edge{},mutation{},allele{};const auto emit=[&](uint64_t parent,int child,unsigned side){auto& link=g.edges[edge];link={.source_id=int64_t(3770000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation};++edge;const auto leaf=t.nodes[size_t(child)].leaf;if(leaf<0)return;
  for(uint64_t s=0;s<d.sites();++s){const auto p=d.pattern(s);const auto mask=d.mask(unsigned(leaf),p);g.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(d.reference(p)),.reference=int32_t(d.reference(p)),.has_reference=true,.alleles_begin=allele,.allele_count=b::population(mask)};for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);++link.mutation_count;}};
 emit(0,t.root,0);for(size_t n=t.leaves;n<t.nodes.size();++n){emit(n+1,t.nodes[n].left,0);emit(n+1,t.nodes[n].right,1);}L377(at==strings&&edge==t.nodes.size()&&mutation==mul(t.leaves,d.sites())&&allele==alleles&&finalize_graph(g,options,e));}
inline void initialize_carrier(rs_fold& f,memory_budget& memory,const tree& t,const data& d){memory_budget raw{64*mib};{graph g{};graph_for(g,raw,t,d);rs_fold_metrics m{};error e{};L377(f.initialize(g,{.memory=&memory,.max_nodes=100000,.max_edges=400000},rs_normalization::input_order_left_comb,{work},m,e)&&m.prepared);}L377(!raw.current());}
inline b::row states(const tree& t,const data& d,unsigned p,int id){const auto& n=t.nodes[size_t(id)];b::row out{};if(n.leaf>=0){for(unsigned s=0;s<4;++s)out[s]=(d.mask(unsigned(n.leaf),p)&(1u<<s))?0:b::infinity;return out;}const auto a=states(t,d,p,n.left),z=states(t,d,p,n.right);for(unsigned s=0;s<4;++s){uint64_t l=b::infinity,r=b::infinity;for(unsigned x=0;x<4;++x){l=b::minimum(l,a[x]+uint64_t(x!=s));r=b::minimum(r,z[x]+uint64_t(x!=s));}out[s]=add(l,r);}return out;}
using objective=b::objective;
inline objective score(const tree& t,const data& d){objective out{};for(unsigned p=0;p<3;++p){const auto row=states(t,d,p,t.root);auto free=row[0],attached=b::infinity;for(unsigned s=0;s<4;++s){free=b::minimum(free,row[s]);attached=b::minimum(attached,row[s]+uint64_t(s!=d.reference(p)));}const auto ua=uint64_t(row[d.reference(p)]!=free);L377(attached==free+ua);out.total=add(out.total,mul(attached,d.weights[p]));out.ua=add(out.ua,mul(ua,d.weights[p]));}return out;}
inline tree snapshot(const rs_fold& f){tree t{};t.leaves=unsigned(f.observations().leaf_count());L377(t.leaves==303);t.nodes.resize(t.leaves);for(unsigned l=0;l<t.leaves;++l)t.nodes[l].leaf=int(l);bool seen[303]{};
 const auto visit=[&](auto&& self,uint64_t id)->int{const auto* n=f.node(id);L377(n);if(n->logical_leaf!=none){L377(n->logical_leaf<303&&!seen[n->logical_leaf]);seen[n->logical_leaf]=true;return int(n->logical_leaf);}const auto pair=b::children(f,id);const auto left=self(self,pair[0]),right=self(self,pair[1]);return b::join(t,left,right);};t.root=visit(visit,f.root());L377(t.nodes.size()==605);for(bool s:seen)L377(s);return t;}
inline void observation_check(const rs_fold& f,const data& d){L377(f.usable()&&f.observations().leaf_count()==303&&f.observations().site_count()==15&&f.observations().class_count()==3);error e{};uint64_t start{};
 constexpr char identity[]="App377/ORIGINAL-large-profile/masks-v1";const auto actual=f.observations().reference_identity();L377(actual.size==sizeof(identity)-1&&!::memcmp(actual.data,identity,sizeof(identity)-1));
 for(unsigned l=0;l<303;++l){char text[48]{};name(l,text);const auto n=f.name(l);L377(n.size==::strlen(text)&&!::memcmp(n.data,text,n.size));for(uint64_t s=0;s<15;++s){uint8_t mask{};L377(f.mask(l,s+1,mask,e)&&mask==d.mask(l,d.pattern(s)));}}
 for(unsigned p=0;p<3;++p){const auto id=f.observations().site_class(start+1);const auto* c=f.observations().class_info(id);L377(c&&c->weight==d.weights[p]&&c->reference==d.reference(p));for(uint64_t n=0;n<d.weights[p];++n)L377(f.observations().site_class(start+n+1)==id);start+=d.weights[p];}}
inline rs_local_domain_metrics inspect(const rs_local_domain& d){return old::inspect(d);}
inline rs_local_query_basis basis(const rs_local_domain& d){return old::basis(d);}
inline rs_local_prepared_metrics prepared(const rs_local_domain& d){rs_local_prepared_metrics m{};error e{};L377(d.inspect_prepared_refinement(m,e));return m;}
inline rs_context_limits calls(uint64_t cap=work){return {.work={cap},.max_classes=64,.tile_classes=64};}
inline rs_local_prepared_limits limits(uint64_t n=3,uint64_t spr=0,uint64_t retain=16){return {calls(),n,spr,retain};}
inline rs_chart_persistence_limits persistence(uint64_t cap=work){return {.work={cap},.max_bytes=16*mib,.max_record_bytes=8*mib};}
inline uint64_t port(const rs_local_domain& d,const members& wanted){error e{};const auto* lang=d.language_view(e);L377(lang);rs_conditional_chart_metrics cm{};L377(lang->inspect(cm,e));uint64_t result=none;for(uint64_t p=0;p<cm.owner.ports;++p){rs_conditional_port_metrics pm{};L377(lang->inspect_port(p,pm,e));members actual{};for(uint64_t i=0;i<pm.leaves;++i){uint64_t leaf{};L377(lang->inspect_member(p,i,leaf,e));actual.push_back(leaf);}if(actual==wanted){L377(result==none);result=p;}}L377(result!=none);return result;}
inline bool initialize_new(rs_local_domain& d,const rs_fold& source,const tree& literal,roles& memory,uint64_t seed,rs_local_domain_allowances allowance,rs_local_domain_metrics& m,error& e){rs_locus_trajectory_limits policy{};L377(rs_large_locus_policy(1,calls(),policy,e));
 const auto primary=b::cut(source,interval(0,301)),nested=b::cut(source,interval(0,101));const rs_conditional_port_spec plan[]{{primary,rs_conditional_port_role::mandatory},{nested,rs_conditional_port_role::mandatory}};
 uint64_t required[128]{};size_t count{};for(size_t n=literal.leaves;n<literal.nodes.size();++n){const auto set=b::members(literal,int(n));const bool filler=set.size()>1&&set[0]>=8&&set[set.size()-1]<=100;
  const bool q=(set==interval(0,4)),free=(set==interval(0,8));if(filler||q||free){L377(count<128);required[count++]=b::cut(source,set);}}
 return d.initialize_experiment(source,plan,2,{101,1300},primary,required,count,seed,policy,allowance,memory.budgets(),memory.output(),m,e);}
struct fixture {roles memory{};memory_budget backing{128*mib};tree source{literal()};data observations{};members primary{interval(0,301)},part{interval(0,101)};rs_fold carrier{};rs_local_domain owner{};
 explicit fixture(uint64_t seed=41,uint64_t paid_w=carried_w,uint64_t paid_p=carried_p,uint64_t cap_w=1200000000000ULL,uint64_t cap_p=1300000000000ULL){initialize_carrier(carrier,backing,source,observations);rs_local_domain_metrics m{};error e{};L377(initialize_new(owner,carrier,source,memory,seed,{cap_w,paid_w,cap_p,paid_p},m,e)&&m.ready&&m.score==17&&m.ua==3);}
 ~fixture(){owner.reset();b::retire(carrier);L377(memory.empty()&&!backing.current());}
 void retire(){b::retire(carrier);}
};
inline objective verify_fold(const rs_fold& whole){const data input{};observation_check(whole,input);const auto truth=score(snapshot(whole),input);memory_budget query{64*mib};rs_score_metrics actual{};error e{};L377(whole.score({work},actual,e,&query)&&actual.completed&&actual.score==truth.total&&actual.ua_score==truth.ua&&!query.current());return truth;}
inline objective verify(const rs_local_domain& d){error e{};const auto* whole=d.carrier_view(e);L377(whole);const auto truth=verify_fold(*whole);const auto m=inspect(d);L377(m.score==truth.total&&m.ua==truth.ua);return truth;}
inline objective verify(fixture& f){return verify(f.owner);}
inline rs_local_prepared_metrics begin(fixture& f,const rs_local_prepared_start* starts,size_t count,rs_local_prepared_limits policy=limits()){rs_local_prepared_metrics m{};error e{};L377(f.owner.begin_prepared_refinement(basis(f.owner),port(f.owner,f.part),starts,count,policy,m,e)&&m.open&&!m.seed_evaluations&&!m.candidates_scored);return m;}
inline rs_local_prepared_metrics drive(fixture& f,rs_local_query_basis input,uint64_t quantum=1){auto m=prepared(f.owner);for(unsigned i=0;i<128&&!m.completed&&!closed::numerical_terminal(m);++i){error e{};L377(f.owner.advance_prepared_refinement(input,quantum,calls(),m,e)!=rs_local_refinement_outcome::unavailable&&m.open);}L377(m.open&&(m.completed||closed::numerical_terminal(m)));return m;}
inline rs_local_prepared_metrics publish(fixture& f,rs_local_query_basis input){rs_local_prepared_metrics m{};error e{};L377(f.owner.publish_prepared_refinement(input,calls(),m,e)!=rs_local_refinement_outcome::unavailable&&m.published&&!m.open);return m;}
inline rs_local_prepared_metrics discard(fixture& f){rs_local_prepared_metrics m{};error e{};L377(f.owner.discard_prepared_refinement(m,e)&&!m.open&&!m.published&&!m.adopted);return m;}
inline rs_local_prepared_metrics run_current(fixture& f){const rs_local_prepared_start current{};const auto before=inspect(f.owner);begin(f,&current,1);const auto input=basis(f.owner);const auto done=drive(f,input);L377(done.completed&&done.accepted_nni);const auto out=publish(f,input);const auto truth=verify(f);L377(out.adopted&&out.round.completed&&out.final.completed&&out.winner.completed&&before.score==17&&truth.total==10&&truth.ua==3);return out;}
inline void save377(rs_local_domain& d,const char* path,roles& memory,io_roles& io){rs_local_domain_persistence_metrics m{};error e{};L377(d.checkpoint(path,io.budgets(memory.scratch),io.io,persistence(),m,e)&&m.completed&&m.published&&io.empty());}
inline void save377(fixture& f,const char* path,io_roles& io){save377(f.owner,path,f.memory,io);}
struct local_key {uint64_t words[402]{};size_t count{};};
inline uint64_t minimum_leaf(const tree& t,int id){const auto& n=t.nodes[size_t(id)];if(n.leaf>=0)return uint64_t(n.leaf);return b::minimum(minimum_leaf(t,n.left),minimum_leaf(t,n.right));}
inline local_key key_for(const tree& t,int root){local_key out{};const auto emit=[&](auto&& self,int id)->void{L377(out.count+2<=402);const auto& n=t.nodes[size_t(id)];out.words[out.count++]=n.leaf>=0?0:1;out.words[out.count++]=n.leaf>=0?uint64_t(n.leaf):0;if(n.leaf<0){const bool swap=minimum_leaf(t,n.right)<minimum_leaf(t,n.left);self(self,swap?n.right:n.left);self(self,swap?n.left:n.right);}};emit(emit,root);L377(out.count==402);return out;}
inline bool equal(const local_key& a,const local_key& z){return a.count==z.count&&!::memcmp(a.words,z.words,a.count*sizeof(uint64_t));}
inline int node_for(const tree& t,const members& set){int result=-1;for(size_t n=0;n<t.nodes.size();++n)if(b::members(t,int(n))==set){L377(result<0);result=int(n);}L377(result>=0);return result;}
struct values {local_key key[17]{};objective score[17]{};size_t count{};};
inline void protected_clades(const tree& candidate){const auto source=literal();uint64_t first[128]{},last[128]{},size[128]{};bool found[128]{};unsigned count{};
 for(size_t n=source.leaves;n<source.nodes.size();++n){const auto set=b::members(source,int(n));const bool filler=set.size()>1&&set[0]>=8&&set[set.size()-1]<=100;
  if(filler||set==interval(0,4)||set==interval(0,8)){L377(count<128&&set[set.size()-1]-set[0]+1==set.size());first[count]=set[0];last[count]=set[set.size()-1];size[count++]=set.size();}}
 for(size_t n=candidate.leaves;n<candidate.nodes.size();++n){const auto set=b::members(candidate,int(n));for(unsigned i=0;i<count;++i)if(set.size()==size[i]&&set[0]==first[i]&&set[set.size()-1]==last[i])found[i]=true;}
 // Complete sorted unique members and a matching contiguous interval extent
 // establish exact equality, not just a score or a sample of marked clades.
 for(unsigned i=0;i<count;++i)L377(found[i]);}
inline values language(const rs_local_domain& d){error e{};const auto* lang=d.language_view(e);L377(lang);const auto primary=port(d,interval(0,301)),part=port(d,interval(0,101));rs_conditional_port_metrics parent{},local{};L377(lang->inspect_port(primary,parent,e)&&lang->inspect_port(part,local,e));
 // Required disjoint free8/filler93 clades cover the part, so its root split
 // is fixed. Filler is fully protected; only the free8 context varies.
 L377(parent.partitions==1&&local.partitions==1);rs_conditional_partition_metrics split{};L377(lang->inspect_partition(part,0,split,e)&&split.slot_leaves[0]==8&&split.slot_leaves[1]==93&&split.slot_contexts[1]==1&&split.slot_contexts[0]<=17);
 values out{};memory_budget output{64*mib},scratch{64*mib};for(uint64_t l=0;l<split.slot_contexts[0];++l){rs_fold candidate{};const rs_conditional_chart_choice word[]{{primary,0,0,0},{part,0,l,0}};rs_conditional_chart_query_metrics m{};
  L377(lang->display(word,2,candidate,{.memory=&output,.max_nodes=100000,.max_edges=400000},scratch,calls(),m,e)&&m.completed&&m.verified&&out.count<17);const auto t=snapshot(candidate);const auto truth=verify_fold(candidate);
  const auto local_root=node_for(t,interval(0,101));out.key[out.count]=key_for(t,local_root);out.score[out.count]=truth;L377(truth.total>=10&&truth.ua==3);protected_clades(t);
  for(size_t old=0;old<out.count;++old)L377(!equal(out.key[old],out.key[out.count]));++out.count;b::retire(candidate);L377(!output.current()&&!scratch.current());}
 L377(local.active_words_available&&local.active_words==out.count);return out;}
inline void same_values(const values& a,const values& z){L377(a.count==z.count);for(size_t i=0;i<a.count;++i){size_t n{};for(size_t j=0;j<z.count;++j)n+=equal(a.key[i],z.key[j])&&a.score[i].total==z.score[j].total&&a.score[i].ua==z.score[j].ua;L377(n==1);}}
// Separate 64-color oracle for the active four-tip subtree. All other p0
// leaves are missing or frozen C, giving exactly one unit-edge C boundary.
inline uint64_t quartet_colors(const closed::key& k){int left[7]{},right[7]{},leaf[7]{};for(auto& l:leaf)l=-1;unsigned nodes{},at{};
 const auto decode=[&](auto&& self)->int{L377(at+2<=k.count&&nodes<7);const auto id=int(nodes++);const auto tag=k.words[at++],value=k.words[at++];if(!tag){L377(value<4);leaf[id]=int(value);}else{L377(tag==1&&!value);left[id]=self(self);right[id]=self(self);}return id;};const auto root=decode(decode);L377(at==k.count&&nodes==7);int internal[3]{},index[7]{};for(auto& i:index)i=-1;unsigned n{};for(unsigned id=0;id<7;++id)if(leaf[id]<0){L377(n<3);internal[n]=int(id);index[id]=int(n++);}L377(n==3);uint64_t best=b::infinity;
 for(unsigned code=0;code<64;++code){unsigned colors[3]{},bits=code;for(auto& c:colors){c=bits&3;bits>>=2;}uint64_t cost=colors[unsigned(index[root])]!=1;for(unsigned i=0;i<3;++i)for(unsigned side=0;side<2;++side){const auto child=side?right[internal[i]]:left[internal[i]];cost+=leaf[child]>=0?uint64_t(colors[i]!=unsigned(leaf[child]<2?0:1)):uint64_t(colors[i]!=colors[unsigned(index[child])]);}best=b::minimum(best,cost);}return best;}
inline void literal_controls(){const data d{};L377(score(literal(),d).total==17&&score(literal(),d).ua==3);const auto keys=closed::closed::all_keys(15);L377(keys.count==15);uint64_t minimum=none;for(unsigned i=0;i<keys.count;++i){const auto t=literal(&keys.values[i]);const auto truth=score(t,d);const auto brute=quartet_colors(keys.values[i]);L377(truth.total==7*brute+3&&truth.ua==3);minimum=b::minimum(minimum,truth.total);}L377(minimum==10);}
} // namespace large377
