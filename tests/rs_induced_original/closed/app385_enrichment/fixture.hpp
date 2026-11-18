#pragma once
// App385 Original: public SDK transport; the score authority is original_oracle.
#include "original_oracle.hpp"
#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
namespace app385 {
using namespace ogi_phylo;using namespace ogi_phylo::larch3;
using tree=app385_oracle::tree;using node=app385_oracle::node;using observations=app385_oracle::observations;using row=app385_oracle::row;using objective=app385_oracle::score;
constexpr uint64_t none=UINT64_MAX,mib=uint64_t{1}<<20,work=4000000000ULL;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* s,int line){::fprintf(stderr,"App385 Original:%d %s phase=%s\n",line,s,phase);::abort();}
#define A385(x) do{if(!(x))::app385::fail(#x,__LINE__);}while(false)
inline bool admitted(bool ok,const error& e,const char* where){if(!ok)::fprintf(stderr,"App385 public refusal %s error=%u offset=%llu message=%s\n",where,unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"");return ok;}
inline uint64_t add(uint64_t a,uint64_t b){uint64_t out{};A385(checked_add(a,b,out));return out;}
inline uint64_t mul(uint64_t a,uint64_t b){uint64_t out{};A385(checked_mul(a,b,out));return out;}
inline unsigned bits(uint64_t a){unsigned n{};for(;a;a>>=1)n+=unsigned(a&1);return n;}
inline int join(tree& t,int a,int b){A385(a>=0&&b>=0&&a!=b&&t.count<app385_oracle::max_nodes);const auto at=int(t.count++);t.nodes[at]={a,b,-1};return at;}
inline uint64_t members(const tree& t,int at){A385(at>=0&&unsigned(at)<t.count);const auto& n=t.nodes[at];return n.leaf>=0?(uint64_t{1}<<unsigned(n.leaf)):(members(t,n.left)|members(t,n.right));}
inline int find(const tree& t,uint64_t wanted){int result=-1;for(unsigned n=0;n<t.count;++n)if(members(t,int(n))==wanted){A385(result<0);result=int(n);}A385(result>=0);return result;}
struct literal {
 tree whole{};observations input{};int part_roots[2]{},protected_roots[2]{};bool neutral{};
 explicit literal(bool flat=false):neutral{flat}{
  input.leaves=whole.leaves=whole.count=12;input.patterns=6;
  constexpr uint64_t weights[]{3,5,2,7,11,13};constexpr uint8_t refs[]{0,1,2,3,0,3};
  for(unsigned p=0;p<6;++p){input.weights[p]=weights[p];input.reference[p]=refs[p];}
  for(unsigned l=0;l<12;++l){whole.nodes[l].leaf=int(l);for(unsigned p=0;p<6;++p)input.masks[l][p]=uint8_t(1u<<((refs[p]+unsigned(neutral))%4));}
  for(unsigned p=0;p<2;++p){const int a=int(1+5*p);protected_roots[p]=join(whole,a,a+1);part_roots[p]=join(whole,join(whole,protected_roots[p],a+2),join(whole,a+3,a+4));}
  whole.root=join(whole,join(whole,part_roots[0],part_roots[1]),join(whole,0,11));
  if(!neutral){
   for(unsigned l=0;l<12;++l){input.masks[l][0]=1;input.masks[l][1]=2;input.masks[l][3]=1;input.masks[l][4]=uint8_t(l==0||l==11?8:1);}
   input.masks[3][0]=input.masks[5][0]=2;input.masks[8][1]=input.masks[10][1]=4;
   // A genuine internal offset and all four state symbols occur in the input.
   input.masks[1][4]=input.masks[2][4]=4;input.masks[6][4]=input.masks[7][4]=2;
  }
  A385(whole.count==23&&app385_oracle::whole(whole,input).total!=none);
 }
};
inline uint64_t sites(const observations& o){uint64_t n{};for(unsigned p=0;p<o.patterns;++p)n=add(n,o.weights[p]);return n;}
inline unsigned pattern(const observations& o,uint64_t site){for(unsigned p=0;p<o.patterns;++p){if(site<o.weights[p])return p;site-=o.weights[p];}A385(false);return 0;}
inline void name(unsigned rank,char(&out)[48]){A385(::snprintf(out,sizeof out,"App385-original-full-name-rank-%03u",rank)>0);}
inline constexpr char reference_identity[]="App385/Original/six-weighted-concrete-classes";
inline void graph_for(graph& g,memory_budget& memory,const tree& topology,const observations& o){
 uint64_t strings=add(sites(o),sizeof(reference_identity)-1),alleles{};
 for(unsigned l=0;l<o.leaves;++l){char n[48]{};name(l,n);strings=add(strings,::strlen(n));for(unsigned p=0;p<o.patterns;++p)alleles=add(alleles,mul(bits(o.masks[l][p]),o.weights[p]));}
 load_options options{.memory=&memory};error e{};A385(g.initialize({.nodes=topology.count+1,.edges=topology.count,.mutations=mul(o.leaves,sites(o)),.alleles=alleles,.strings=strings,.samples=o.leaves},options,e));
 g.root=0;g.nodes[0].kind=node_kind::ua;for(unsigned l=0;l<o.leaves;++l)g.nodes[l+1].kind=node_kind::leaf;
 for(uint64_t s=0;s<sites(o);++s)g.strings[s]=uint8_t("ACGT"[o.reference[pattern(o,s)]]);g.reference_sequence={0,sites(o)};uint64_t at=sites(o);g.reference_id={at,sizeof(reference_identity)-1};for(unsigned n=0;n<sizeof(reference_identity)-1;++n)g.strings[at++]=uint8_t(reference_identity[n]);
 for(unsigned l=0;l<o.leaves;++l){char n[48]{};name(l,n);const auto size=::strlen(n);g.samples[l]={at,size};for(size_t k=0;k<size;++k)g.strings[at++]=uint8_t(n[k]);g.nodes[l+1].samples_begin=l;g.nodes[l+1].sample_count=1;g.nodes[l+1].compat_sample_present=true;g.nodes[l+1].compat_sample=g.samples[l];}
 uint64_t edge{},mutation{},allele{};
 const auto emit=[&](uint64_t parent,int child,unsigned side){auto& link=g.edges[edge];link={.source_id=int64_t(3850000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation};++edge;const int l=topology.nodes[child].leaf;if(l<0)return;for(uint64_t s=0;s<sites(o);++s){const auto p=pattern(o,s);const auto mask=o.masks[l][p];g.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(o.reference[p]),.reference=int32_t(o.reference[p]),.has_reference=true,.alleles_begin=allele,.allele_count=bits(mask)};for(unsigned q=0;q<4;++q)if(mask&(1u<<q))g.alleles[allele++]=int32_t(q);++link.mutation_count;}};
 emit(0,topology.root,0);for(unsigned n=topology.leaves;n<topology.count;++n){emit(n+1,topology.nodes[n].left,0);emit(n+1,topology.nodes[n].right,1);}A385(edge==topology.count&&at==strings&&allele==alleles&&finalize_graph(g,options,e));
}
inline void graph_for(graph& g,memory_budget& memory,const literal& f){graph_for(g,memory,f.whole,f.input);}
inline rs_context_limits calls(uint64_t cap=work,uint64_t tile=2){return {.work={cap},.max_classes=64,.tile_classes=tile};}
inline void retire(rs_fold& f){f.~rs_fold();::new(static_cast<void*>(&f))rs_fold{};}
struct fixture {literal source;memory_budget backing{64*mib};rs_fold carrier{};explicit fixture(bool neutral=false):source{neutral}{build();}explicit fixture(const literal& value):source{value}{build();}void build(){memory_budget raw{64*mib};{graph g{};graph_for(g,raw,source);rs_fold_metrics m{};error e{};A385(admitted(carrier.initialize(g,{.memory=&backing},rs_normalization::input_order_left_comb,{work},m,e),e,"fold")&&m.prepared);}A385(!raw.current());}~fixture(){retire(carrier);A385(!backing.current());}};
inline uint64_t members(const rs_fold& f,uint64_t at){uint64_t out{},rank{};auto cursor=f.begin_clade(at);while(f.next_clade(cursor,rank)){A385(rank<32);out|=uint64_t{1}<<rank;}return out;}
inline uint64_t cut(const rs_fold& f,uint64_t wanted){uint64_t out=none;for(uint64_t n=0;n<f.node_count();++n)if(members(f,n)==wanted){A385(out==none);out=n;}A385(out!=none);return out;}
inline tree snapshot(const rs_fold& f){tree out{};out.count=out.leaves=unsigned(f.observations().leaf_count());A385(out.leaves<=32);for(unsigned l=0;l<out.leaves;++l)out.nodes[l].leaf=int(l);const auto visit=[&](auto&& self,uint64_t at)->int{const auto* n=f.node(at);A385(n);if(n->logical_leaf!=none)return int(n->logical_leaf);A385(n->partition_count==1);const auto* p=f.partition(n->partitions_begin);A385(p&&p->slot_count==2);int children[2]{};for(unsigned side=0;side<2;++side){const auto* s=f.slot(p->slots_begin+side);A385(s&&s->alternative_count==1);children[side]=self(self,f.alternative(s->alternatives_begin));}return join(out,children[0],children[1]);};out.root=visit(visit,f.root());A385(out.count==2*out.leaves-1);return out;}
struct key {uint64_t words[126]{};size_t count{};};
inline unsigned smallest(const tree& t,int at){const auto& n=t.nodes[at];if(n.leaf>=0)return unsigned(n.leaf);const auto a=smallest(t,n.left),b=smallest(t,n.right);return a<b?a:b;}
inline key canonical(const tree& t,int at){key out{};const auto visit=[&](auto&& self,int n)->void{A385(out.count+2<=126);const auto& x=t.nodes[n];out.words[out.count++]=x.leaf>=0?0:1;out.words[out.count++]=x.leaf>=0?uint64_t(x.leaf):0;if(x.leaf<0){const bool swap=smallest(t,x.right)<smallest(t,x.left);self(self,swap?x.right:x.left);self(self,swap?x.left:x.right);}};visit(visit,at);return out;}
inline bool equal(const key& a,const key& b){return a.count==b.count&&!::memcmp(a.words,b.words,a.count*sizeof(uint64_t));}
inline bool same_pattern(const observations& input,unsigned a,unsigned b){
 if(input.reference[a]!=input.reference[b])return false;
 for(unsigned rank=0;rank<input.leaves;++rank)if(input.masks[rank][a]!=input.masks[rank][b])return false;
 return true;
}
inline void verify_classes(const rs_tree& actual,const observations& input){
 // Derive grouping/weights solely from the authored full named mask vectors
 // and reference states, then bind every expanded site to those exact groups.
 A385(input.patterns&&input.patterns<=app385_oracle::max_patterns);
 uint64_t weights[app385_oracle::max_patterns]{},ids[app385_oracle::max_patterns]{};
 unsigned leaders[app385_oracle::max_patterns]{},classes{};
 for(unsigned p=0;p<input.patterns;++p){
  A385(input.weights[p]);leaders[p]=p;ids[p]=none;
  for(unsigned q=0;q<input.patterns;++q)if(same_pattern(input,p,q))weights[p]=add(weights[p],input.weights[q]);
  for(unsigned q=0;q<p;++q)if(same_pattern(input,p,q)){leaders[p]=leaders[q];break;}
  if(leaders[p]==p)++classes;
 }
 A385(actual.class_count()==classes);
 for(uint64_t site=0;site<sites(input);++site){
  const unsigned p=pattern(input,site),leader=leaders[p];
  const auto id=actual.site_class(site+1);const auto* info=actual.class_info(id);
  A385(id<actual.class_count()&&info&&info->reference==input.reference[p]&&info->weight==weights[p]);
  A385(info->representative_site&&info->representative_site<=sites(input));
  A385(same_pattern(input,p,pattern(input,info->representative_site-1))&&actual.site_class(info->representative_site)==id);
  if(ids[leader]==none){
   for(unsigned q=0;q<input.patterns;++q)if(leaders[q]==q&&ids[q]!=none)A385(ids[q]!=id);
   ids[leader]=id;
  }else A385(ids[leader]==id);
 }
 for(unsigned p=0;p<input.patterns;++p)A385(ids[leaders[p]]!=none);
}
inline objective verify(const rs_fold& f,const literal& original){
 error e{};A385(f.observations().leaf_count()==original.input.leaves&&f.observations().site_count()==sites(original.input));
 const auto id=f.observations().reference_identity();A385(id.size==sizeof(reference_identity)-1&&!::memcmp(id.data,reference_identity,id.size));
 for(unsigned l=0;l<original.input.leaves;++l){
  char n[48]{};name(l,n);const auto got=f.name(l);A385(got.size==::strlen(n)&&!::memcmp(got.data,n,got.size));
  for(uint64_t s=0;s<sites(original.input);++s){uint8_t mask{};A385(f.mask(l,s+1,mask,e)&&mask==original.input.masks[l][pattern(original.input,s)]);}
 }
 verify_classes(f.observations(),original.input);
 const auto t=snapshot(f);
 for(unsigned p=0;p<2;++p){find(t,members(original.whole,original.part_roots[p]));const auto at=find(t,members(original.whole,original.protected_roots[p]));A385(equal(canonical(t,at),canonical(original.whole,original.protected_roots[p])));}
 const auto outside=find(t,(uint64_t{1}<<0)|(uint64_t{1}<<11));A385(equal(canonical(t,outside),canonical(original.whole,find(original.whole,(uint64_t{1}<<0)|(uint64_t{1}<<11)))));
 return app385_oracle::whole(t,original.input);
}
struct roles {
 memory_budget controller{64*mib},domain{64*mib},observations{64*mib},context{64*mib},local{64*mib},scratch{64*mib},primary{64*mib},alternate{64*mib};
 rs_local_domain_budgets budgets(){return {&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate};}
 load_options output(){return {.memory=&primary,.max_nodes=10000,.max_edges=40000};}
 bool empty()const{return !controller.current()&&!domain.current()&&!observations.current()&&!context.current()&&!local.current()&&!scratch.current()&&!primary.current()&&!alternate.current();}
};
// Existing continued-large caller limits; kept unchanged for its separate branch.
inline rs_local_domain_allowances allowances(){return {1200000000000ULL,17,1200000000000ULL,23};}
inline rs_local_domain_allowances moderate_allowances(){return {600000000000ULL,17,600000000000ULL,23};}
inline rs_locus_trajectory_limits policy(){rs_locus_trajectory_limits p{};error e{};A385(rs_moderate_locus_policy(1,calls(),p,e));p.search.local.max_trials=1000000;return p;}
inline rs_chart_session_limits query_limits(){rs_chart_session_limits out{};out.family.kernel=calls();return out;}
inline rs_local_enrichment_limits limits(uint64_t cap=1000,uint64_t neutral=8,uint64_t improving=8){rs_local_enrichment_limits out{};out.kernel=calls();out.ordinary.max_node_site_work=1000000;out.radius=100;out.pair_cap=cap;out.neutral=neutral;out.improving=improving;return out;}
inline rs_local_domain_metrics inspect(const rs_local_domain& owner){rs_local_domain_metrics m{};error e{};A385(owner.inspect(m,e));return m;}
inline rs_local_query_basis basis(const rs_local_domain& owner){rs_local_query_basis b{};error e{};A385(owner.query_basis(b,e));return b;}
inline rs_local_enrichment_summary summary(const rs_local_domain& owner){rs_local_enrichment_summary s{};error e{};A385(owner.inspect_enrichment(s,e));return s;}
inline bool initialize(rs_local_domain& owner,const fixture& source,roles& memory,rs_local_domain_metrics& m,error& e,bool continued=false){A385(!continued);rs_conditional_port_spec plan[2]{};uint64_t protected_cuts[2]{};for(unsigned p=0;p<2;++p){plan[p]={cut(source.carrier,members(source.source.whole,source.source.part_roots[p])),rs_conditional_port_role::mandatory};protected_cuts[p]=cut(source.carrier,members(source.source.whole,source.source.protected_roots[p]));}return owner.initialize_experiment(source.carrier,plan,2,{2,100},plan[0].carrier_cut,protected_cuts,2,385,policy(),moderate_allowances(),memory.budgets(),memory.output(),m,e);}
struct values {static constexpr size_t capacity=512;key keys[capacity]{};objective scores[capacity]{};size_t count{};uint64_t words{},minimum{none};};
inline values language(const rs_local_domain& owner,const literal& original){values out{};error e{};const auto* chart=owner.language_view(e);A385(chart);rs_conditional_chart_metrics m{};A385(chart->inspect(m,e)&&m.owner.ports==2&&m.mandatory_ports==2&&!m.optional_ports);rs_conditional_port_metrics ports[2]{};for(unsigned port=0;port<2;++port){A385(chart->inspect_port(port,ports[port],e));uint64_t mask{};for(uint64_t n=0;n<ports[port].leaves;++n){uint64_t rank{};A385(chart->inspect_member(port,n,rank,e));mask|=uint64_t{1}<<rank;}A385(mask==members(original.whole,original.part_roots[port]));}
 for(uint64_t p=0;p<ports[0].partitions;++p){rs_conditional_partition_metrics a{};A385(chart->inspect_partition(0,p,a,e));for(uint64_t q=0;q<ports[1].partitions;++q){rs_conditional_partition_metrics b{};A385(chart->inspect_partition(1,q,b,e));for(uint64_t l=0;l<a.slot_contexts[0];++l)for(uint64_t r=0;r<a.slot_contexts[1];++r)for(uint64_t u=0;u<b.slot_contexts[0];++u)for(uint64_t v=0;v<b.slot_contexts[1];++v){A385(out.words++<values::capacity);memory_budget output{64*mib},scratch{64*mib};{rs_fold displayed{};const rs_conditional_chart_choice choices[]{{0,p,l,r},{1,q,u,v}};rs_conditional_chart_query_metrics dm{};A385(chart->display(choices,2,displayed,{.memory=&output},scratch,calls(),dm,e)&&dm.completed&&dm.verified);const auto truth=verify(displayed,original);const auto t=snapshot(displayed);const auto k=canonical(t,t.root);bool duplicate=false;for(size_t n=0;n<out.count;++n)if(equal(k,out.keys[n])){A385(truth.total==out.scores[n].total&&truth.ua==out.scores[n].ua);duplicate=true;}if(!duplicate){A385(out.count<values::capacity);out.keys[out.count]=k;out.scores[out.count++]=truth;}if(truth.total<out.minimum)out.minimum=truth.total;}A385(!output.current()&&!scratch.current());}}}
 A385(m.active_words_available&&m.active_words==out.words);return out;}
inline void subset(const values& a,const values& b){for(size_t n=0;n<a.count;++n){unsigned matches{};for(size_t k=0;k<b.count;++k)matches+=equal(a.keys[n],b.keys[k])&&a.scores[n].total==b.scores[k].total&&a.scores[n].ua==b.scores[k].ua;A385(matches==1);}}
inline void same(const values& a,const values& b){A385(a.count==b.count&&a.words==b.words&&a.minimum==b.minimum);subset(a,b);}
inline void path(char(&out)[1024],const char* directory,const char* filename){const auto n=::snprintf(out,sizeof out,"%s/%s",directory,filename);A385(n>0&&size_t(n)<sizeof out);}
inline void write_native(const char* filename,const literal& source){memory_budget memory{64*mib};{graph g{};graph_for(g,memory,source);native_save_metrics m{};error e{};A385(save_native(g,filename,memory,e,m));}A385(!memory.current());}
inline rs_chart_persistence_limits persistence(){rs_chart_persistence_limits out{};out.work={work};return out;}
inline workspace_options options(){workspace_options out{};out.aggregate_bytes=16ULL<<30;out.controller_bytes=64*mib;out.seed_bytes=64*mib;out.working_bytes=64*mib;out.score_bytes=64*mib;out.merge_bytes=64*mib;out.output_bytes=64*mib;out.merge_preparation_bytes=64*mib;out.merge_donor_bytes=0;out.max_search_nodes=10000;out.max_nodes=10000;out.max_edges=40000;out.max_node_site_work=1000000;return out;}
}
