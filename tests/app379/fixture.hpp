#pragma once
// App379 ORIGINAL, public contracts only. CLOSED App378/App377 provide the
// bounded tree/member holders, provider roles and existing wire reader.
// New 304-tip balanced/deep graph, five-pattern masks and controls are ours.
#include "app378/fixture.hpp"
#include "app378/wire.hpp"
namespace app379 {
using namespace ogi_phylo;namespace old=app378;namespace base=large377;namespace b=app372_bootstrap;
using tree=base::tree;using members=base::members;using roles=base::roles;using io_roles=base::io_roles;using key=base::local_key;using objective=base::objective;
constexpr uint64_t none=UINT64_MAX,mib=uint64_t{1}<<20,work=4000000000ULL;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* s,int line){::fprintf(stderr,"App379 ORIGINAL:%d %s phase=%s\n",line,s,phase);::abort();}
#define A379(x) do{if(!(x))::app379::fail(#x,__LINE__);}while(false)
inline uint64_t add(uint64_t a,uint64_t z){A379(z<=none-a);return a+z;}
inline uint64_t mul(uint64_t a,uint64_t z){A379(!a||z<=none/a);return a*z;}
inline rs_context_limits calls(uint64_t cap=work,uint64_t tile=2){return {.work={cap},.max_classes=64,.tile_classes=tile};}
inline rs_local_prepared_limits limits(uint64_t tile=2,uint64_t retain=16,rs_local_prepared_spr_policy p=rs_local_prepared_spr_policy::first_improving_cut){return {calls(work,tile),3,1,retain,p};}
inline members part_set(unsigned g,unsigned first=0,unsigned count=101){members m{};for(unsigned i=first;i<first+count;++i)m.push_back(g+3*i);return m;}
inline members primary_set(){return base::interval(0,303);}
inline int balanced(tree& t,const members& m,size_t first,size_t count){A379(count);if(count==1)return int(m[first]);const auto n=count/2;return b::join(t,balanced(t,m,first,n),balanced(t,m,first+n,count-n));}
inline tree literal(bool deep=false){tree t{};t.leaves=304;t.nodes.resize(t.leaves);for(unsigned l=0;l<t.leaves;++l)t.nodes[l].leaf=int(l);int roots[3]{};
 for(unsigned g=0;g<3;++g){const auto free=part_set(g,0,8),filler=part_set(g,8,93);const auto root=balanced(t,free,0,8);if(deep){roots[g]=root;for(unsigned i=8;i<101;++i)roots[g]=b::join(t,roots[g],int(g+3*i));}else roots[g]=b::join(t,root,balanced(t,filler,0,93));}
 t.primary=b::join(t,roots[0],b::join(t,roots[1],roots[2]));t.root=b::join(t,t.primary,303);
 A379(t.nodes.size()==2*t.leaves-1);return t;
}
struct data {
 bool invariant{},neutral{},deep{};uint64_t weights[5]{3,5,7,11,13};static constexpr unsigned patterns=5;
 uint64_t sites()const{return 39;}
 unsigned pattern(uint64_t site)const{for(unsigned p=0;p<5;++p){if(site<weights[p])return p;site-=weights[p];}fail("site",__LINE__);}
 static bool active(unsigned g,unsigned p){constexpr bool yes[3][5]{{true,true,true,false,false},{true,false,false,true,true},{false,true,false,true,true}};A379(g<3&&p<5);return yes[g][p];}
 uint8_t reference(unsigned)const{return invariant?0:1;}
 uint8_t mask(unsigned leaf,unsigned p)const{A379(p<5);
  if(invariant){if(leaf==303){constexpr uint8_t v[]{2,3,6,10,7};return v[p];}return 2;}
  if(leaf>=303||!active(leaf%3,p))return 2;
  const auto local=leaf/3;constexpr uint8_t marked[]{1,4,8,1,4};const auto a=marked[p];
  return local==0||(!neutral&&local==7)?a:local==6?uint8_t(a|2):2;
 }
 uint64_t gain(unsigned g)const{uint64_t n{};for(unsigned p=0;p<5;++p)if(active(g,p))n+=weights[p];return n;}
};
inline void name(unsigned l,char(&out)[48]){A379(::snprintf(out,sizeof out,"App379-original-tip-%03u",l)>0);}
inline void graph_for(graph& g,memory_budget& memory,const tree& t,const data& d){constexpr char identity[]="App379/ORIGINAL-H/five-weighted-patterns";uint64_t strings=add(d.sites(),sizeof(identity)-1),alleles{};
 for(unsigned l=0;l<t.leaves;++l){char text[48]{};name(l,text);strings=add(strings,::strlen(text));for(unsigned p=0;p<5;++p)alleles=add(alleles,mul(b::population(d.mask(l,p)),d.weights[p]));}
 load_options o{.memory=&memory,.max_nodes=100000,.max_edges=400000};error e{};A379(g.initialize({.nodes=t.nodes.size()+1,.edges=t.nodes.size(),.mutations=mul(t.leaves,d.sites()),.alleles=alleles,.strings=strings,.samples=t.leaves},o,e));
 for(uint64_t s=0;s<d.sites();++s)g.strings[s]=uint8_t("ACGT"[d.reference(d.pattern(s))]);g.reference_sequence={0,d.sites()};uint64_t at=d.sites();g.reference_id={at,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)g.strings[at++]=uint8_t(identity[i]);
 for(unsigned l=0;l<t.leaves;++l){char text[48]{};name(l,text);const auto n=::strlen(text);g.samples[l]={at,n};for(size_t i=0;i<n;++i)g.strings[at++]=uint8_t(text[i]);auto& x=g.nodes[l+1];x.samples_begin=l;x.sample_count=1;x.compat_sample_present=true;x.compat_sample=g.samples[l];}
 uint64_t edge{},mutation{},allele{};const auto emit=[&](uint64_t parent,int child,unsigned side){auto& x=g.edges[edge];x={.source_id=int64_t(3790000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation};++edge;const auto leaf=t.nodes[size_t(child)].leaf;if(leaf<0)return;
  for(uint64_t site=0;site<d.sites();++site){const auto p=d.pattern(site);const auto mask=d.mask(unsigned(leaf),p);g.mutations[mutation++]={.position=int32_t(site+1),.parent=int32_t(d.reference(p)),.reference=int32_t(d.reference(p)),.has_reference=true,.alleles_begin=allele,.allele_count=b::population(mask)};for(unsigned a=0;a<4;++a)if(mask&(1u<<a))g.alleles[allele++]=int32_t(a);++x.mutation_count;}};
 emit(0,t.root,0);for(size_t n=t.leaves;n<t.nodes.size();++n){emit(n+1,t.nodes[n].left,0);emit(n+1,t.nodes[n].right,1);}A379(at==strings&&edge==t.nodes.size()&&mutation==mul(t.leaves,d.sites())&&allele==alleles&&finalize_graph(g,o,e));
}
inline void initialize_carrier(rs_fold& out,memory_budget& backing,const tree& t,const data& d){memory_budget raw{64*mib};{graph g{};graph_for(g,raw,t,d);rs_fold_metrics m{};error e{};A379(out.initialize(g,{.memory=&backing,.max_nodes=100000,.max_edges=400000},rs_normalization::input_order_left_comb,{work},m,e)&&m.prepared);}A379(!raw.current());}
inline b::row states(const tree& t,const data& d,unsigned p,int id){const auto& n=t.nodes[size_t(id)];b::row out{};if(n.leaf>=0){for(unsigned a=0;a<4;++a)out[a]=(d.mask(unsigned(n.leaf),p)&(1u<<a))?0:b::infinity;return out;}const auto l=states(t,d,p,n.left),r=states(t,d,p,n.right);
 for(unsigned a=0;a<4;++a){uint64_t x=b::infinity,y=b::infinity;for(unsigned z=0;z<4;++z){x=b::minimum(x,l[z]+uint64_t(z!=a));y=b::minimum(y,r[z]+uint64_t(z!=a));}out[a]=add(x,y);}return out;
}
struct fitch_row {unsigned mask{};uint64_t changes{};};
inline fitch_row fitch(const tree& t,const data& d,unsigned p,int id){const auto& n=t.nodes[size_t(id)];if(n.leaf>=0)return {d.mask(unsigned(n.leaf),p),0};const auto l=fitch(t,d,p,n.left),r=fitch(t,d,p,n.right);const auto both=l.mask&r.mask;return {both?both:l.mask|r.mask,l.changes+r.changes+uint64_t(!both)};}
inline objective pattern_score(const tree& t,const data& d,unsigned p){const auto row=states(t,d,p,t.root);uint64_t free=row[0],attached=b::infinity;for(unsigned a=0;a<4;++a){free=b::minimum(free,row[a]);attached=b::minimum(attached,row[a]+uint64_t(a!=d.reference(p)));}const auto ua=uint64_t(row[d.reference(p)]!=free);const auto f=fitch(t,d,p,t.root);A379(attached==free+ua&&f.changes+uint64_t(!(f.mask&(1u<<d.reference(p))))==attached);return {mul(attached,d.weights[p]),mul(ua,d.weights[p])};}
inline objective score(const tree& t,const data& d){objective out{};for(unsigned p=0;p<5;++p){const auto v=pattern_score(t,d,p);out.total=add(out.total,v.total);out.ua=add(out.ua,v.ua);}return out;}
inline tree snapshot(const rs_fold& f){tree t{};t.leaves=unsigned(f.observations().leaf_count());A379(t.leaves==304);t.nodes.resize(t.leaves);for(unsigned l=0;l<t.leaves;++l)t.nodes[l].leaf=int(l);bool seen[304]{};
 const auto visit=[&](auto&& self,uint64_t id)->int{const auto* n=f.node(id);A379(n);if(n->logical_leaf!=none){A379(n->logical_leaf<t.leaves&&!seen[n->logical_leaf]);seen[n->logical_leaf]=true;return int(n->logical_leaf);}const auto children=b::children(f,id);const auto l=self(self,children[0]),r=self(self,children[1]);return b::join(t,l,r);};t.root=visit(visit,f.root());A379(t.nodes.size()==2*t.leaves-1);for(unsigned l=0;l<t.leaves;++l)A379(seen[l]);return t;
}
inline bool required(const members& m){if(m.size()<2)return false;for(unsigned g=0;g<3;++g){if(m==part_set(g,0,8))return true;bool filler=true;for(auto l:m)filler&=l<303&&l%3==g&&l/3>=8;if(filler)return true;if(m.size()>=9&&m.size()<=100&&m==part_set(g,0,unsigned(m.size())))return true;}return false;}
inline size_t required_cuts(const rs_fold& f,const tree& t,uint64_t(&cuts)[512]){size_t n{};for(size_t i=t.leaves;i<t.nodes.size();++i){const auto m=b::members(t,int(i));if(required(m)){A379(n<512);cuts[n++]=b::cut(f,m);}}A379(n==279);return n;}
inline void protected_clades(const tree& t,bool deep){const auto original=literal(deep);for(size_t i=original.leaves;i<original.nodes.size();++i){const auto set=b::members(original,int(i));if(!required(set))continue;bool found{};for(size_t j=t.leaves;j<t.nodes.size();++j)found|=b::members(t,int(j))==set;A379(found);}}
inline void observations(const rs_fold& f,const data& d){A379(f.observations().site_count()==39&&f.observations().class_count()==5);uint64_t start{},ids[5]{};error e{};
 for(unsigned p=0;p<5;++p){ids[p]=f.observations().site_class(start+1);const auto* c=f.observations().class_info(ids[p]);A379(c&&c->weight==d.weights[p]&&c->reference==d.reference(p));for(unsigned q=0;q<p;++q)A379(ids[p]!=ids[q]);for(uint64_t s=0;s<d.weights[p];++s){A379(f.observations().site_class(start+s+1)==ids[p]);for(unsigned l=0;l<f.observations().leaf_count();++l){uint8_t mask{};A379(f.mask(l,start+s+1,mask,e)&&mask==d.mask(l,p));}}start+=d.weights[p];}}
inline objective verify_fold(const rs_fold& f,const data& d){observations(f,d);const auto t=snapshot(f);protected_clades(t,d.deep);const auto truth=score(t,d);memory_budget scratch{64*mib};rs_score_metrics m{};error e{};A379(f.score({work},m,e,&scratch)&&m.completed&&m.score==truth.total&&m.ua_score==truth.ua&&!scratch.current());return truth;}
inline rs_local_domain_metrics inspect(const rs_local_domain& d){return base::inspect(d);}
inline rs_local_query_basis basis(const rs_local_domain& d){return base::basis(d);}
inline rs_local_prepared_metrics prepared(const rs_local_domain& d){return base::prepared(d);}
inline unsigned bound_group(const rs_local_domain& d){error e{};const auto* chart=d.language_view(e);A379(chart);rs_conditional_chart_metrics cm{};A379(chart->inspect(cm,e));unsigned result=3;for(uint64_t port=0;port<cm.owner.ports;++port){rs_conditional_port_metrics pm{};A379(chart->inspect_port(port,pm,e));if(pm.leaves!=101)continue;members m{};for(uint64_t i=0;i<101;++i){uint64_t leaf{};A379(chart->inspect_member(port,i,leaf,e));m.push_back(leaf);}for(unsigned g=0;g<3;++g)if(m==part_set(g)){A379(result==3);result=g;}}A379(result<3);return result;}
inline unsigned choose_group(const rs_fold& f){uint64_t ids[5]{},at{};for(unsigned p=0;p<5;++p){ids[p]=f.observations().site_class(at+1);at+=data{}.weights[p];}
 // Sets {0,1,2},{0,3,4},{1,3,4} have pair intersections 1,1,2.
 // The three length-three windows in five positions have 1,2,2: at least
 // one of these active sets has a gap, under EVERY ordering of class IDs.
 for(unsigned g=0;g<3;++g){uint64_t a[3]{};unsigned n{};for(unsigned p=0;p<5;++p)if(data::active(g,p))a[n++]=ids[p];for(unsigned i=0;i<3;++i)for(unsigned j=i+1;j<3;++j)if(a[j]<a[i]){const auto v=a[i];a[i]=a[j];a[j]=v;}if(a[2]-a[0]!=2)return g;}fail("noncontiguous active class proof",__LINE__);
}
struct fixture {
 roles memory{};memory_budget backing{128*mib};tree source;data input{};unsigned group{};members part{};rs_fold carrier{};rs_local_domain owner{};
 explicit fixture(bool invariant=false,bool deep=false,uint64_t target=50689280,bool neutral=false):source{literal(deep)},input{invariant,neutral,deep}{
  initialize_carrier(carrier,backing,source,input);observations(carrier,input);group=invariant?0:choose_group(carrier);part=part_set(group);const auto truth=score(source,input);A379(truth.total==(invariant?39:neutral?71:142)&&truth.ua==(invariant?39:0));
  uint64_t cuts[512]{};const auto n=required_cuts(carrier,source,cuts);rs_locus_trajectory_limits p{};error e{};A379(rs_large_locus_policy(1,calls(),p,e));p.search.local.max_trials=0;
  const rs_conditional_port_spec plan[]{{b::cut(carrier,primary_set()),rs_conditional_port_role::mandatory},{b::cut(carrier,part),rs_conditional_port_role::mandatory}};rs_local_domain_metrics m{};
  A379(owner.initialize_experiment(carrier,plan,2,{101,1300},plan[0].carrier_cut,cuts,n,73,p,{1200000000000ULL,base::carried_w,1300000000000ULL,base::carried_p},memory.budgets(),memory.output(),m,e)&&m.score==truth.total&&m.ua==truth.ua);
  rs_local_query_metrics q{};rs_chart_session_limits query{};query.family.kernel=calls();A379(owner.query_and_adopt(basis(owner),query,q,e)!=rs_scaffold_outcome::unavailable&&q.finished&&q.summary.last.verified&&!q.adopted);const auto before=inspect(owner);rs_local_continuation_metrics admitted{};A379(owner.admit_prepared_continuation(basis(owner),q.summary.last.ordinal,0,0,target,work,admitted,e)&&admitted.published&&admitted.work==13&&inspect(owner).allowances.work_spent==before.allowances.work_spent+13);
 }
 ~fixture(){owner.reset();b::retire(carrier);A379(memory.empty()&&!backing.current());}
 void retire(){b::retire(carrier);}
};
inline objective verify(const fixture& f){error e{};const auto* whole=f.owner.carrier_view(e);A379(whole);const auto v=verify_fold(*whole,f.input);const auto m=inspect(f.owner);A379(v.total==m.score&&v.ua==m.ua);return v;}
inline rs_local_prepared_metrics begin(fixture& f,uint64_t tile=2,uint64_t retain=16,rs_local_prepared_spr_policy p=rs_local_prepared_spr_policy::first_improving_cut){const rs_local_prepared_start current{};rs_local_prepared_metrics m{};error e{};A379(f.owner.begin_prepared_refinement(basis(f.owner),base::port(f.owner,f.part),&current,1,limits(tile,retain,p),m,e)&&m.open&&!m.seed_evaluations&&!m.candidates_scored);return m;}
inline rs_local_prepared_metrics step(fixture& f,uint64_t quantum=1,uint64_t cap=work,uint64_t tile=2){rs_local_prepared_metrics m{};error e{};A379(f.owner.advance_prepared_refinement(basis(f.owner),quantum,calls(cap,tile),m,e)!=rs_local_refinement_outcome::unavailable&&m.open);return m;}
inline rs_local_prepared_metrics drive(fixture& f,uint64_t quantum=1,uint64_t tile=2){auto m=prepared(f.owner);for(unsigned i=0;i<12&&!m.completed&&!base::closed::numerical_terminal(m);++i)m=step(f,quantum,work,tile);A379(m.open&&(m.completed||base::closed::numerical_terminal(m)));return m;}
inline rs_local_prepared_metrics publish(fixture& f,uint64_t tile=2){rs_local_prepared_metrics m{};error e{};A379(f.owner.publish_prepared_refinement(basis(f.owner),calls(work,tile),m,e)!=rs_local_refinement_outcome::unavailable&&m.published&&!m.open);return m;}
inline rs_local_prepared_metrics discard(fixture& f){rs_local_prepared_metrics m{};error e{};A379(f.owner.discard_prepared_refinement(m,e)&&!m.open&&!m.published&&!m.adopted);return m;}
inline void subset(const rs_local_prepared_metrics& m){A379(m.spr.work<=m.search_work&&m.spr.candidates_scored<=m.candidates_scored&&m.spr.batch.copy_bytes<=m.copy_bytes);A379(add(add(add(add(m.preparation_work,m.search_work),m.staging_work),m.verification_work),m.control_work)<=m.work);A379(m.spr.batch.batches_completed<=m.spr.batch.batches_started);A379(m.spr.scratch_entry_bytes<=m.spr.scratch_peak_bytes&&m.spr.scratch_return_bytes<=m.spr.scratch_peak_bytes);}
inline void spr_equal(const rs_local_prepared_spr_metrics& a,const rs_local_prepared_spr_metrics& z){A379(a.attempted==z.attempted&&a.work==z.work&&a.candidates_scored==z.candidates_scored&&a.cuts_completed==z.cuts_completed&&a.tiles==z.tiles&&a.frozen_cells==z.frozen_cells&&a.patched_cells==z.patched_cells&&a.reused_rows==z.reused_rows&&a.scratch_entry_bytes==z.scratch_entry_bytes&&a.scratch_return_bytes==z.scratch_return_bytes&&a.scratch_peak_bytes==z.scratch_peak_bytes);
 const uint64_t x[]{a.batch.requested,a.batch.max_cuts_used,a.batch.batches_started,a.batch.batches_completed,a.batch.freezes,a.batch.cut_replays,a.batch.target_rows,a.batch.copy_bytes,a.batch.metadata_capacity_bytes,a.batch.subtotal_capacity_bytes,a.batch.outside_capacity_bytes};
 const uint64_t y[]{z.batch.requested,z.batch.max_cuts_used,z.batch.batches_started,z.batch.batches_completed,z.batch.freezes,z.batch.cut_replays,z.batch.target_rows,z.batch.copy_bytes,z.batch.metadata_capacity_bytes,z.batch.subtotal_capacity_bytes,z.batch.outside_capacity_bytes};for(unsigned i=0;i<11;++i)A379(x[i]==y[i]);}
inline void report(const char* label,const rs_local_prepared_metrics& m){subset(m);::printf("App379 %s W=%llu J_candidates=%llu J_seeds=%llu SPR_W_subset=%llu SPR_candidates=%llu cuts=%llu tiles=%llu H_capacity=%llu entry=%llu return=%llu lifetime_peak=%llu target_class_leases=%llu retained=%llu prefix=%llu\n",label,(unsigned long long)m.work,(unsigned long long)m.candidates_scored,(unsigned long long)m.seed_evaluations,(unsigned long long)m.spr.work,(unsigned long long)m.spr.candidates_scored,(unsigned long long)m.spr.cuts_completed,(unsigned long long)m.spr.tiles,(unsigned long long)m.spr.batch.outside_capacity_bytes,(unsigned long long)m.spr.scratch_entry_bytes,(unsigned long long)m.spr.scratch_return_bytes,(unsigned long long)m.spr.scratch_peak_bytes,(unsigned long long)m.spr.batch.target_rows,(unsigned long long)m.retained,(unsigned long long)m.spr_improving_prefixes);}
inline key local_key(const tree& t,unsigned group){return base::key_for(t,base::node_for(t,part_set(group)));}
inline void replace(tree& t,int parent,int from,int to){A379(parent>=0);auto& p=t.nodes[size_t(parent)];if(p.left==from)p.left=to;else{A379(p.right==from);p.right=to;}}
inline bool in_free(const tree& t,int node,unsigned group){const auto set=b::members(t,node);if(!set.size())return false;for(auto l:set)if(l>=303||l%3!=group||l/3>=8)return false;return true;}
inline void parents(const tree& t,int(&out)[700]){for(auto& p:out)p=-1;for(size_t n=t.leaves;n<t.nodes.size();++n){out[t.nodes[n].left]=int(n);out[t.nodes[n].right]=int(n);}}
struct move {uint64_t cut{},target{},total{},ua{};key endpoint{};};
struct oracle {move moves[256]{};size_t count{};key minima[64]{};size_t minimum_count{};uint64_t minimum{none},seed{},nni{};};
inline oracle enumerate(const fixture& f,const rs_fold& source){oracle o{};o.seed=score(f.source,f.input).total;int parent[700]{};parents(f.source,parent);const auto free=base::node_for(f.source,part_set(f.group,0,8));
 for(size_t q=f.source.leaves;q<f.source.nodes.size();++q){const auto p=parent[q];if(p<0||!in_free(f.source,p,f.group))continue;const auto sibling=f.source.nodes[size_t(p)].left==int(q)?f.source.nodes[size_t(p)].right:f.source.nodes[size_t(p)].left;for(unsigned side=0;side<2;++side){auto v=f.source;auto& n=v.nodes[q];const auto child=side?n.right:n.left;if(side)n.right=sibling;else n.left=sibling;replace(v,p,sibling,child);A379(score(v,f.input).total>=o.seed);++o.nni;}}
 for(size_t cut=0;cut<f.source.nodes.size();++cut){if(int(cut)==free||!in_free(f.source,int(cut),f.group))continue;const auto p=parent[cut],s=f.source.nodes[size_t(p)].left==int(cut)?f.source.nodes[size_t(p)].right:f.source.nodes[size_t(p)].left;const auto c=b::members(f.source,int(cut));
  for(size_t target=0;target<f.source.nodes.size();++target){if(int(target)==p||int(target)==s||!in_free(f.source,int(target),f.group))continue;const auto z=b::members(f.source,int(target));bool inside=true;for(auto l:z){bool found{};for(auto a:c)found|=a==l;inside&=found;}if(inside)continue;
   auto v=f.source;replace(v,parent[p],p,s);int current[700]{};for(auto& x:current)x=-1;const auto walk=[&](auto&& self,int id)->void{const auto& n=v.nodes[size_t(id)];if(n.leaf>=0)return;current[n.left]=id;current[n.right]=id;self(self,n.left);self(self,n.right);};walk(walk,v.root);A379(current[target]>=0);replace(v,current[target],int(target),p);v.nodes[size_t(p)].left=int(cut);v.nodes[size_t(p)].right=int(target);
   const auto truth=score(v,f.input);A379(o.count<256);auto& row=o.moves[o.count++];row={b::cut(source,c),b::cut(source,z),truth.total,truth.ua,local_key(v,f.group)};
   if(truth.total<o.minimum){o.minimum=truth.total;o.minimum_count=0;}if(truth.total==o.minimum&&!f.input.invariant&&!f.input.neutral){bool found{};for(size_t i=0;i<o.minimum_count;++i)found|=base::equal(o.minima[i],row.endpoint);if(!found){A379(o.minimum_count<64);o.minima[o.minimum_count++]=row.endpoint;}}
  }}
 A379(o.count>1&&o.nni&&o.minimum==(f.input.invariant?39:f.input.neutral?71:142-f.input.gain(f.group)));return o;
}
inline bool optimum(const oracle& o,const key& k){for(size_t i=0;i<o.minimum_count;++i)if(base::equal(o.minima[i],k))return true;return false;}
inline void path(char(&out)[1024],const char* directory,const char* leaf){const auto n=::snprintf(out,sizeof out,"%s/%s",directory,leaf);A379(n>0&&size_t(n)<sizeof out&&::access(out,F_OK)!=0);}
inline void save(fixture& f,const char* file){io_roles io{};rs_local_domain_persistence_metrics m{};error e{};A379(f.owner.checkpoint(file,io.budgets(f.memory.scratch),io.io,base::persistence(),m,e)&&m.published&&io.empty());}
inline void joint_once(const char* file,const rs_local_prepared_metrics& m){namespace w=continued378_wire;w::bytes bytes{};A379(w::old::read(file,bytes));const auto l=w::parse(bytes,2);A379(l.valid&&w::matches(l,m)&&w::v(l,2)==add(m.summary.candidates_scored,m.summary.seed_evaluations)&&!w::v(l,35)&&!w::v(l,90));w::old::release(bytes);}
} // namespace app379
