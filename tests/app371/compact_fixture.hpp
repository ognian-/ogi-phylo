#pragma once
// Public-client original. Completed App369 supplies graph/tree transport and
// a separately authored four-state/coloring oracle, never compact responses.
#include "../app370/pruning_math.hpp"

namespace app371 {
namespace q=app369;
namespace v=app368;
using namespace ogi_phylo;
using tree=q::tree;using row=q::row;using word=q::word;using language=q::language;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* s,int line){fprintf(stderr,"App371:%d %s phase=%s\n",line,s,phase);abort();}
#define CHECK371(x) do{if(!(x))::app371::fail(#x,__LINE__);}while(false)
inline uint64_t plus(uint64_t a,uint64_t b){CHECK371(b<=q::none-a);return a+b;}
inline uint64_t times(uint64_t a,uint64_t b){CHECK371(!a||b<=q::none/a);return a*b;}
struct data {
  q::data raw{};unsigned shift{};
  explicit data(unsigned mode=0,unsigned reference_shift=0):raw{mode},shift{reference_shift}{CHECK371(shift<4);}
  uint64_t sites()const{return raw.sites();}
  unsigned pattern(uint64_t site)const{return raw.pattern(site);}
  uint8_t reference(unsigned p)const{return uint8_t((raw.reference(p)+shift)%4);}
  uint8_t mask(unsigned leaf,unsigned p)const{return raw.mask(leaf,p);}
  uint64_t weight(unsigned p)const{return raw.weights[p];}
};
inline q::objective score(const tree& t,const data& d){
  q::objective out{};
  for(unsigned p=0;p<6;++p){const auto r=q::states(t,d,p,t.root);const auto free=v::minimum(r);const auto fixed=app370::closed(r,d.reference(p));
    CHECK371(fixed==plus(free,r.state[d.reference(p)]!=free));
    out.total=plus(out.total,times(fixed,d.weight(p)));out.ua=plus(out.ua,times(r.state[d.reference(p)]!=free,d.weight(p)));}
  return out;
}
inline bool graph_for(graph& out,memory_budget& memory,const tree& t,const data& d,error& e){
  constexpr char identity[]="App371/public-independent/raw-six/fixed-reference/v1";
  const auto sites=d.sites();uint64_t strings=plus(sites,sizeof(identity)-1),alleles{};char names[32][40]{};
  for(unsigned l=0;l<t.leaves;++l){q::name(l,names[l]);strings=plus(strings,strlen(names[l]));for(unsigned p=0;p<6;++p)alleles=plus(alleles,times(v::population(d.mask(l,p)),d.weight(p)));}
  load_options options{.memory=&memory};
  if(!out.initialize({.nodes=t.count+1,.edges=t.count,.mutations=times(t.leaves,sites),.alleles=alleles,.strings=strings,.samples=t.leaves},options,e))return false;
  for(uint64_t s=0;s<sites;++s)out.strings[s]=uint8_t("ACGT"[d.reference(d.pattern(s))]);out.reference_sequence={0,sites};uint64_t at=sites;
  out.reference_id={at,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)out.strings[at++]=uint8_t(identity[i]);
  for(unsigned l=0;l<t.leaves;++l){out.samples[l]={at,strlen(names[l])};for(size_t i=0;i<strlen(names[l]);++i)out.strings[at++]=uint8_t(names[l][i]);auto& n=out.nodes[l+1];n.samples_begin=l;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=out.samples[l];}
  uint64_t edge{},mutation{},allele{};
  auto emit=[&](uint64_t parent,int child,unsigned side){auto& x=out.edges[edge];x={.source_id=int64_t(371000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=7};++edge;
    const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
    for(uint64_t s=0;s<sites;++s){const auto p=d.pattern(s);const auto mask=d.mask(unsigned(leaf),p);out.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(d.reference(p)),.reference=int32_t(d.reference(p)),.has_reference=true,.alleles_begin=allele,.allele_count=v::population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))out.alleles[allele++]=int32_t(state);++x.mutation_count;}};
  emit(0,t.root,0);for(unsigned n=t.leaves;n<t.count;++n){emit(n+1,t.nodes[n].left,0);emit(n+1,t.nodes[n].right,1);}
  CHECK371(at==strings&&edge==t.count&&mutation==times(t.leaves,sites)&&allele==alleles);return finalize_graph(out,options,e);
}
inline void initialize(rs_fold& f,memory_budget& backing,const tree& t,const data& d){memory_budget raw{64*q::mib};{graph g{};error e{};rs_fold_metrics m{};CHECK371(graph_for(g,raw,t,d,e)&&f.initialize(g,{.memory=&backing},rs_normalization::input_order_left_comb,{q::work},m,e));}CHECK371(!raw.current());}
inline void observations(const rs_fold& f,const tree& t,const data& d){
  const auto& obs=f.observations();CHECK371(t.leaves==32&&obs.leaf_count()==32&&obs.site_count()==d.sites());error e{};
  constexpr char identity[]="App371/public-independent/raw-six/fixed-reference/v1";const auto id=obs.reference_identity();CHECK371(id.size==sizeof(identity)-1&&!memcmp(id.data,identity,id.size));
  for(unsigned l=0;l<32;++l){char text[40]{};q::name(l,text);const auto n=f.name(l);CHECK371(n.size==strlen(text)&&!memcmp(n.data,text,n.size));for(uint64_t s=0;s<d.sites();++s){uint8_t mask{};CHECK371(f.mask(l,s+1,mask,e)&&mask==d.mask(l,d.pattern(s)));}}
  unsigned reps[6]{},group[6]{},classes{};uint64_t weights[6]{},position[6]{},at{};
  for(unsigned p=0;p<6;++p){position[p]=at;at=plus(at,d.weight(p));unsigned c{};for(;c<classes;++c){bool same=d.reference(p)==d.reference(reps[c]);for(unsigned l=0;l<32;++l)same=same&&d.mask(l,p)==d.mask(l,reps[c]);if(same)break;}if(c==classes)reps[classes++]=p;group[p]=c;weights[c]=plus(weights[c],d.weight(p));}
  CHECK371(obs.class_count()==classes);uint64_t ids[6]{};
  for(unsigned c=0;c<classes;++c){ids[c]=obs.site_class(position[reps[c]]+1);const auto* info=obs.class_info(ids[c]);CHECK371(info&&info->reference==d.reference(reps[c])&&info->weight==weights[c]);for(unsigned old=0;old<c;++old)CHECK371(ids[old]!=ids[c]);}
  for(unsigned p=0;p<6;++p)for(uint64_t i=0;i<d.weight(p);++i)CHECK371(obs.site_class(position[p]+i+1)==ids[group[p]]);
}
inline void verify(const rs_fold& f,const tree& expected,const data& d){const auto actual=v::old::read_tree(f);CHECK371(v::same_ordered(actual,actual.root,expected,expected.root));observations(f,expected,d);const auto truth=score(expected,d);memory_budget scratch{64*q::mib};rs_score_metrics m{};error e{};CHECK371(f.score({q::work},m,e,&scratch)&&m.completed&&m.score==truth.total&&m.ua_score==truth.ua&&!scratch.current());}

constexpr uint64_t sets[]{0xffff,0xff,0xf,0xf00};
constexpr uint64_t parents[]{q::none,0xffff,0xff,0xffff};
inline rs_conditional_port_role role(unsigned p){return p<2?rs_conditional_port_role::mandatory:rs_conditional_port_role::optional;}
inline uint64_t annotate(v::context_value& out,const language& grammar,const tree& t,int id,size_t parent){
  const auto members=v::members(t,id);
  for(const auto& p:grammar.ports)if(p.parent_members==grammar.ports[parent].members&&p.members==members){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::selected_reference,members,0,0});return at;}
  const auto& node=t.nodes[unsigned(id)];if(node.leaf>=0){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::logical_leaf,uint64_t(node.leaf),0,0});return at;}
  const auto left=annotate(out,grammar,t,node.left,parent),right=annotate(out,grammar,t,node.right,parent);const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::binary,0,left,right});return at;
}
inline void contribute(language& grammar,const tree& t){
  for(size_t p=0;p<grammar.ports.size();++p){auto& port=grammar.ports[p];const auto found=v::find(t,port.members);if(found<0)continue;const auto& node=t.nodes[unsigned(found)];CHECK371(node.leaf<0);const int children[]{node.left,node.right};v::partition_value part{};
    for(unsigned side=0;side<2;++side){part.members[side]=v::members(t,children[side]);v::context_value ctx{};annotate(ctx,grammar,t,children[side],p);ctx.members=part.members[side];CHECK371(v::valid_context(ctx));part.side[side].push_back(ctx);}
    size_t at{};while(at<port.partitions.size()&&(port.partitions[at].members[0]!=part.members[0]||port.partitions[at].members[1]!=part.members[1]))++at;
    if(at==port.partitions.size())port.partitions.push_back(part);
    else for(unsigned side=0;side<2;++side){auto& choices=port.partitions[at].side[side];bool seen{};for(const auto& ctx:choices)seen=seen||v::same_context(ctx,part.side[side][0]);if(!seen)choices.push_back(part.side[side][0]);}
  }
}
inline language literal_language(unsigned carrier_variant=0){language out{};for(unsigned p=0;p<4;++p){v::port_value port{};port.members=sets[p];port.parent_members=parents[p];port.role=role(p);out.ports.push_back(port);}contribute(out,v::make_tree(carrier_variant));const unsigned variants[]{carrier_variant==1?0u:1u,2u,3u};for(auto x:variants)contribute(out,v::make_tree(x));return out;}
inline rs_chart_session_limits limits(uint64_t work=q::work,uint64_t tile=1,uint64_t prefixes=100000){auto out=q::limits(work,prefixes,64);out.family.kernel.tile_classes=tile;return out;}
struct fixture {
  v::memory_roles roles{};memory_budget backing{128*q::mib},input_domain{64*q::mib},input_query{64*q::mib};
  data input{};tree literal{};rs_fold carrier{},donors[3]{};rs_conditional_chart_builder builder{};rs_local_domain owner{};
  void setup(unsigned mode=0,unsigned shift=0,unsigned carrier_variant=0){
    CHECK371(roles.empty()&&!backing.current());input=data{mode,shift};literal=v::make_tree(carrier_variant);initialize(carrier,backing,literal,input);
    const unsigned variants[]{carrier_variant==1?0u:1u,2u,3u};for(unsigned i=0;i<3;++i)initialize(donors[i],backing,v::make_tree(variants[i]),input);
    const rs_fold* sources[]{&donors[0],&donors[1],&donors[2]};rs_conditional_port_spec ports[4]{};for(unsigned p=0;p<4;++p)ports[p]={v::cut(carrier,sets[p]),role(p)};
    rs_conditional_chart_update_metrics update{};error e{};CHECK371(builder.initialize(carrier,sources,3,ports,4,{4,16},input_domain,input_query,v::family(),update,e)&&update.update.completed);
    const uint64_t protect[]{v::cut(carrier,0xffff),v::cut(carrier,0xff)};rs_local_domain_metrics m{};
    CHECK371(owner.initialize(builder,carrier,protect[0],protect,2,31337,v::policy(2,2),v::allowances(113,227),roles.budgets(),roles.output(),m,e)&&m.ready&&m.retained);
    CHECK371(v::same_language(values(),literal_language(carrier_variant)));
  }
  language values()const{error e{};const auto* x=owner.language_view(e);CHECK371(x);return v::capture(*x);}
  tree current()const{error e{};const auto* x=owner.carrier_view(e);CHECK371(x);return v::old::read_tree(*x);}
  void retire_inputs(){builder.reset();v::retire(carrier);for(auto& x:donors)v::retire(x);CHECK371(!input_domain.current()&&!input_query.current());}
  void drain(){error e{};const auto expected=current();rs_fold alias{};rs_local_domain_metrics m{};CHECK371(owner.finish(alias,m,e));owner.reset();verify(alias,expected,input);v::retire(alias);CHECK371(roles.empty()&&!backing.current()&&!input_domain.current()&&!input_query.current());}
};
inline rs_local_domain_metrics inspect(const rs_local_domain& owner){return q::inspect(owner);}
inline rs_local_query_summary summary(const rs_local_domain& owner){rs_local_query_summary x{};error e{};CHECK371(owner.inspect_query(x,e));return x;}
inline rs_local_query_basis basis(const rs_local_domain& owner){return q::basis(owner);}
struct before {rs_local_domain_metrics metrics{};rs_local_query_summary queries{};language values{};tree carrier{};};
inline before capture(const fixture& f){return {inspect(f.owner),summary(f.owner),f.values(),f.current()};}
inline void unchanged(const fixture& f,const before& b){const auto a=inspect(f.owner);const auto t=f.current();CHECK371(a.revision==b.metrics.revision&&a.score==b.metrics.score&&a.ua==b.metrics.ua&&v::same_language(f.values(),b.values)&&v::same_ordered(t,t.root,b.carrier,b.carrier.root));}
struct value {word choice{};uint64_t pattern[6]{},cost[6]{},total{},ua{};};
struct finite {
  v::value_sequence<value> words{};uint64_t classes{},weight[6]{},base[6]{},B{},best{q::none},seed{};unsigned pattern[6]{};
  finite(const fixture& f){
    const auto grammar=f.values();const auto all=v::words(grammar);CHECK371(all.size()==25);error e{};const auto* carrier=f.owner.carrier_view(e);CHECK371(carrier);const auto& obs=carrier->observations();classes=obs.class_count();CHECK371(classes&&classes<=6);
    uint64_t mapped[6]{},at{};unsigned references{};
    for(unsigned p=0;p<6;++p){mapped[p]=obs.site_class(at+1);CHECK371(mapped[p]<classes);const auto* info=obs.class_info(mapped[p]);CHECK371(info&&info->reference==f.input.reference(p));references|=1u<<f.input.reference(p);weight[mapped[p]]=plus(weight[mapped[p]],f.input.weight(p));pattern[mapped[p]]=p;at=plus(at,f.input.weight(p));}
    CHECK371(at==f.input.sites()&&references==15);
    for(unsigned c=0;c<classes;++c){base[c]=q::none;const auto* info=obs.class_info(c);CHECK371(weight[c]&&info&&info->weight==weight[c]);}
    for(const auto& w:all){value x{};x.choice=w;const auto tree=v::emit(grammar,f.literal,w);
      for(unsigned p=0;p<6;++p){const auto r=q::states(tree,f.input,p,tree.root);x.pattern[p]=app370::closed(r,f.input.reference(p));x.total=plus(x.total,times(x.pattern[p],f.input.weight(p)));x.ua=plus(x.ua,times(r.state[f.input.reference(p)]!=v::minimum(r),f.input.weight(p)));}
      for(unsigned c=0;c<classes;++c){x.cost[c]=times(x.pattern[pattern[c]],weight[c]);for(unsigned p=0;p<6;++p)if(mapped[p]==c)CHECK371(x.pattern[p]==x.pattern[pattern[c]]);if(x.cost[c]<base[c])base[c]=x.cost[c];}
      const auto full=score(tree,f.input);CHECK371(full.total==x.total&&full.ua==x.ua);if(x.total<best)best=x.total;words.push_back(x);}
    for(unsigned c=0;c<classes;++c)B=plus(B,base[c]);seed=score(f.literal,f.input).total;CHECK371(B<=best&&best<=seed);
    // The sparse PLAN changes transfer geometry, not its 25 coherent wholes.
    const auto original=q::expected_language();const auto full=v::words(original);CHECK371(full.size()==25);
    for(const auto& w:words){const auto a=v::emit(grammar,f.literal,w.choice);unsigned matches{};for(const auto& old:full){const auto b=v::emit(original,f.literal,old);matches+=v::same_ordered(a,a.root,b,b.root);}CHECK371(matches==1);}
    if(!f.input.raw.mode&&!f.input.shift)CHECK371(B==147&&best==189&&seed==233);
    if(f.input.raw.mode==1&&!f.input.shift){CHECK371(B==3&&best==3&&seed==3);for(const auto& x:words)CHECK371(x.total==3&&x.ua==3);}
  }
  uint64_t prefix(const word& w,size_t depth,uint64_t (&costs)[6])const{
    for(auto& x:costs)x=q::none;bool any{};
    for(const auto& x:words)if(app370::extends(x.choice,w,depth)){any=true;for(unsigned c=0;c<classes;++c)if(x.cost[c]<costs[c])costs[c]=x.cost[c];}
    CHECK371(any);auto total=B;for(unsigned c=0;c<classes;++c){CHECK371(costs[c]>=base[c]);total=plus(total,costs[c]-base[c]);}return total;
  }
  void public_controls(fixture& f)const{
    error e{};const auto* grammar=f.owner.language_view(e);CHECK371(grammar);memory_budget scratch{64*q::mib};auto calls=v::calls();calls.tile_classes=1;
    rs_conditional_chart_query_metrics root{};CHECK371(grammar->bound_prefix(nullptr,0,scratch,calls,root,e)&&root.completed&&root.prefix.bound_exact&&root.prefix.lower_bound==B&&!scratch.current());
    uint64_t proper{},leaves{},early{};
    for(const auto& x:words)for(size_t depth=1;depth<=x.choice.rows.size();++depth){uint64_t costs[6]{};const auto exact=prefix(x.choice,depth,costs);auto low=B;
      for(unsigned c=0;c<classes;++c){low=plus(low,costs[c]-base[c]);CHECK371(low<=exact);early+=low>=best&&c+1<classes;}CHECK371(low==exact);
      rs_conditional_chart_query_metrics m{};CHECK371(grammar->bound_prefix(x.choice.rows.data(),depth,scratch,calls,m,e)&&m.completed&&m.prefix.bound_exact&&m.prefix.lower_bound==exact&&!scratch.current());
      if(depth==x.choice.rows.size()){CHECK371(exact==x.total);++leaves;}else ++proper;}
    CHECK371(leaves==25&&proper);printf("App371 independent words=25 classes=%llu seed=%llu relaxation=%llu optimum=%llu proper_prefix_controls=%llu leaf_controls=%llu sufficient_opportunities=%llu\n",(unsigned long long)classes,(unsigned long long)seed,(unsigned long long)B,(unsigned long long)best,(unsigned long long)proper,(unsigned long long)leaves,(unsigned long long)early);
  }
};
} // namespace app371
