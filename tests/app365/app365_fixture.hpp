#pragma once
#include <ogi_phylo/rs_local_spr_session.hpp>
#include <ogi_phylo/rs_local_spr_search.hpp>
#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/rs_spr.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#include <initializer_list>

// Independently authored literal eight-leaf model. Graph construction below is
// transport. Every expected TOTAL, UA, leaf mask, ordered key and trajectory is
// derived from these literal observations and elementary suppression/graft.
namespace app365 {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,inf=uint64_t{1}<<48;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* what,int line){fprintf(stderr,"App365:%d %s phase=%s\n",line,what,phase);fflush(stderr);abort();}
#define REQUIRE365(x) do{if(!(x))::app365::fail(#x,__LINE__);}while(false)
struct node {int parent{-1},left{-1},right{-1},leaf{-1};};
struct tree {node n[32]{};unsigned count{8};int root{-1},part{-1},anchor{-1};};
inline int join(tree& t,int a,int b){REQUIRE365(t.count<32&&a>=0&&b>=0&&a!=b);const int id=int(t.count++);t.n[id]={-1,a,b,-1};t.n[a].parent=t.n[b].parent=id;return id;}
inline tree literal(){tree t{};for(int i=0;i<8;++i)t.n[i].leaf=i;const int a=join(t,0,1),b=join(t,2,3);t.part=join(t,a,b);t.anchor=join(t,t.part,4);const int c=join(t,6,7),d=join(t,5,c);t.root=join(t,t.anchor,d);REQUIRE365(t.count==15);return t;}
inline uint64_t members(const tree& t,int id){const auto& n=t.n[id];return n.leaf>=0?uint64_t{1}<<n.leaf:members(t,n.left)|members(t,n.right);}
inline bool contains(const tree& t,uint64_t set){for(unsigned i=0;i<t.count;++i)if(members(t,int(i))==set)return true;return false;}
inline tree outside(){auto t=literal();const int a=t.n[5].parent,b=t.n[6].parent;REQUIRE365(a!=b);if(t.n[a].left==5)t.n[a].left=6;else t.n[a].right=6;if(t.n[b].left==6)t.n[b].left=5;else t.n[b].right=5;t.n[5].parent=b;t.n[6].parent=a;return t;}
// Whole-distinct donor for the conditional builder: preserve its primary
// {6,7}, mandatory local {0,1,2,3} and anchor {0,1,2,3,4}; change only cherries
// below the four-leaf port, outside the declared 4..5 protection band.
inline tree builder_donor(){auto t=literal();const int a=t.n[1].parent,b=t.n[2].parent;REQUIRE365(a!=b&&t.n[a].right==1&&t.n[b].left==2);t.n[a].right=2;t.n[b].left=1;t.n[1].parent=b;t.n[2].parent=a;REQUIRE365(members(t,t.part)==15&&members(t,t.anchor)==31&&contains(t,192));return t;}
struct data {
 uint64_t weights[8]{3,3,5,7,2,1,5,17};bool flat{},all_active{},renamed{},changed_mask{},reordered{};const char* identity{"App365-original-eight-leaf-domain-v1"};
 uint64_t sites()const{uint64_t out{};for(auto w:weights){REQUIRE365(w&&w<100000);out+=w;}return out;}
 unsigned pattern(uint64_t site)const{REQUIRE365(site<sites());for(unsigned p=0;p<8;++p){if(site<weights[p])return reordered&&p<2?1-p:p;site-=weights[p];}fail("site",__LINE__);}
 uint8_t reference(unsigned p)const{const uint8_t r[]{0,1,3,0,0,0,0,3};return r[p];}
 uint8_t mask(unsigned leaf,unsigned p)const{
  if(changed_mask&&leaf==7&&p==2)return 7;
  if(all_active&&leaf<4)return uint8_t(leaf%2?2:1);
  if(p==0)return flat&&leaf<4?1:uint8_t(leaf%2?2:1);
  if(p==1)return flat&&leaf<4?1:uint8_t(leaf%2?1:2);
  if(p==2){const uint8_t a[]{3,1,12,2,3,5,10,15};return flat&&leaf<4?1:a[leaf];}
  if(p==3)return 1;if(p==4)return leaf<4?1:2;if(p==5)return leaf<4?1:uint8_t(leaf%2?1:4);if(p==6)return leaf<4?2:8;REQUIRE365(p==7);return 8;
 }
 void name(unsigned leaf,char (&out)[40])const{REQUIRE365(snprintf(out,sizeof out,"App365-leaf-%02u%s",leaf,renamed&&leaf==7?"x":"")>0);}
};
struct row {uint64_t v[4]{};};
inline uint64_t minimum(row a){uint64_t x=a.v[0];for(unsigned s=1;s<4;++s)if(a.v[s]<x)x=a.v[s];return x;}
inline row costs(const tree& t,const data& d,unsigned p,int id,int boundary=-1,int fixed=-1){row out{};if(id==boundary){for(unsigned s=0;s<4;++s)out.v[s]=int(s)==fixed?0:inf;return out;}
 const auto& n=t.n[id];if(n.leaf>=0){for(unsigned s=0;s<4;++s)out.v[s]=d.mask(unsigned(n.leaf),p)&(1u<<s)?0:inf;return out;}
 const auto a=costs(t,d,p,n.left,boundary,fixed),b=costs(t,d,p,n.right,boundary,fixed);for(unsigned s=0;s<4;++s){uint64_t x=inf,y=inf;for(unsigned q=0;q<4;++q){const auto u=a.v[q]+uint64_t(q!=s),v=b.v[q]+uint64_t(q!=s);if(u<x)x=u;if(v<y)y=v;}out.v[s]=x+y;}return out;}
struct objective {uint64_t total{},ua{};};
inline objective score(const tree& t,const data& d){objective o{};for(unsigned p=0;p<8;++p){const auto r=costs(t,d,p,t.root);uint64_t closed=inf;for(unsigned s=0;s<4;++s){const auto c=r.v[s]+uint64_t(s!=d.reference(p));if(c<closed)closed=c;}const auto ua=uint64_t(r.v[d.reference(p)]!=minimum(r));REQUIRE365(closed==minimum(r)+ua);o.total+=closed*d.weights[p];o.ua+=ua*d.weights[p];}return o;}
inline row attached(const tree& t,const data& d,unsigned p){const auto raw=costs(t,d,p,t.part);row out{};for(unsigned s=0;s<4;++s){out.v[s]=inf;for(unsigned q=0;q<4;++q){const auto c=raw.v[q]+uint64_t(s!=q);if(c<out.v[s])out.v[s]=c;}}return out;}
inline row outside_row(const tree& t,const data& d,unsigned p){row out{};const int parent=t.n[t.part].parent;REQUIRE365(parent>=0);const int sibling=t.n[parent].left==t.part?t.n[parent].right:t.n[parent].left;const auto other=costs(t,d,p,sibling);for(unsigned s=0;s<4;++s){const auto raw=costs(t,d,p,t.root,parent,int(s));out.v[s]=inf;for(unsigned q=0;q<4;++q){const auto c=raw.v[q]+uint64_t(q!=d.reference(p));if(c<out.v[s])out.v[s]=c;}uint64_t branch=inf;for(unsigned q=0;q<4;++q){const auto c=other.v[q]+uint64_t(q!=s);if(c<branch)branch=c;}out.v[s]+=branch;}return out;}
struct key {char text[160]{};unsigned size{};};
inline void byte(key& k,char c){REQUIRE365(k.size+1<sizeof k.text);k.text[k.size++]=c;k.text[k.size]=0;}
inline void emit(key& k,const tree& t,int id){const auto& n=t.n[id];if(n.leaf>=0){byte(k,char('a'+n.leaf));return;}byte(k,'(');emit(k,t,n.left);byte(k,',');emit(k,t,n.right);byte(k,')');}
inline key topology(const tree& t,bool whole=false){key k{};emit(k,t,whole?t.root:t.part);return k;}
inline bool equal(key a,key b){return a.size==b.size&&!memcmp(a.text,b.text,a.size);}
inline tree normalized(const tree& in){tree out{};for(int i=0;i<8;++i)out.n[i].leaf=i;const auto visit=[&](auto&& self,int id)->int{const auto& n=in.n[id];if(n.leaf>=0)return n.leaf;const auto a=self(self,n.left),b=self(self,n.right),made=join(out,a,b);if(id==in.part)out.part=made;if(id==in.anchor)out.anchor=made;return made;};out.root=visit(visit,in.root);REQUIRE365(out.count==15);return out;}
inline bool descendant(const tree& t,int id,int ancestor){for(int p=id;p>=0;p=t.n[p].parent)if(p==ancestor)return true;return false;}
inline tree graft(const tree& source,int cut,int target){auto t=source;const int bridge=t.n[cut].parent,grand=t.n[bridge].parent,sibling=t.n[bridge].left==cut?t.n[bridge].right:t.n[bridge].left;
 REQUIRE365(bridge>=0&&target!=sibling&&!descendant(t,target,cut)&&target!=bridge);
 if(grand>=0){if(t.n[grand].left==bridge)t.n[grand].left=sibling;else t.n[grand].right=sibling;}else t.root=sibling;t.n[sibling].parent=grand;if(t.part==bridge)t.part=sibling;
 const int parent=t.n[target].parent;if(parent>=0){if(t.n[parent].left==target)t.n[parent].left=bridge;else t.n[parent].right=bridge;}else t.root=bridge;
 t.n[bridge]={parent,target,cut,-1};t.n[target].parent=t.n[cut].parent=bridge;if(t.part==target)t.part=bridge;return normalized(t);
}
struct pair {int cut{},target{};unsigned a{},b{};};
struct domain {pair rows[128]{};unsigned count{};};
inline domain pairs(const tree& t,bool protect=false){domain out{};unsigned ids[32]{};unsigned next{};for(int leaf=0;leaf<4;++leaf)ids[leaf]=next++;
 const auto visit=[&](auto&& self,int id)->void{if(t.n[id].leaf>=0)return;self(self,t.n[id].left);self(self,t.n[id].right);ids[id]=next++;};visit(visit,t.part);
 for(unsigned cut=0;cut<t.count;++cut){if(int(cut)==t.part||!descendant(t,int(cut),t.part))continue;const int parent=t.n[cut].parent,sibling=t.n[parent].left==int(cut)?t.n[parent].right:t.n[parent].left;
  for(unsigned target=0;target<t.count;++target){if(int(target)==parent||int(target)==sibling||!descendant(t,int(target),t.part)||descendant(t,int(target),int(cut)))continue;
   if(protect&&!contains(graft(t,int(cut),int(target)),3))continue;REQUIRE365(out.count<128);out.rows[out.count++]={int(cut),int(target),ids[cut],ids[target]};}}
 for(unsigned i=0;i<out.count;++i)for(unsigned j=i+1;j<out.count;++j)if(out.rows[j].a<out.rows[i].a||(out.rows[j].a==out.rows[i].a&&out.rows[j].b<out.rows[i].b)){const auto tmp=out.rows[i];out.rows[i]=out.rows[j];out.rows[j]=tmp;}return out;
}
struct random {uint64_t state{},draws{};uint64_t choose(uint64_t bound){REQUIRE365(bound);if(bound==1)return 0;const auto threshold=(uint64_t{}-bound)%bound;for(;;){state+=0x9e3779b97f4a7c15ULL;auto z=state;z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;z=(z^(z>>27))*0x94d049bb133111ebULL;z^=z>>31;++draws;if(z>=threshold)return z%bound;}}};
struct expected_start {tree initial{},endpoint{},working{};objective value{};uint64_t duplicate{none},donor{none},initial_rng{},next_rng{},draws{},perturbations{},sweeps{},moves{},steps{};bool completed{},plateau{},start_duplicate{},endpoint_duplicate{};};
struct expectation {expected_start start[16]{};tree donors[16]{},best{};key keys[256]{};uint64_t key_count{},donor_count{},best_donor{none},rng{},draws{},moves{},sweeps{},steps{},plateaus{},start_duplicates{},endpoint_duplicates{};bool complete{true};};
inline expectation predict(const tree& seed,const data& d,uint64_t initial,rs_local_spr_search_limits l,bool protect=false){expectation out{};out.best=seed;auto best=score(seed,d);random rng{initial};
 const auto remember=[&](const tree& t)->uint64_t{const auto k=topology(t);for(uint64_t i=0;i<out.key_count;++i)if(equal(k,out.keys[i]))return i;REQUIRE365(out.key_count<256);out.keys[out.key_count]=k;return out.key_count++;};uint64_t initial_keys[16]{};
 for(unsigned ordinal=0;ordinal<l.starts;++ordinal){auto& r=out.start[ordinal];tree current=seed;r.initial_rng=rng.state;const auto before=rng.draws;
  if(ordinal)for(uint64_t p=0;p<l.perturbations;++p){const auto legal=pairs(current,protect);if(!legal.count)break;const auto selected=legal.rows[rng.choose(legal.count)];current=graft(current,selected.cut,selected.target);++r.perturbations;}
  r.initial=current;r.draws=rng.draws-before;initial_keys[ordinal]=remember(current);for(unsigned prev=0;prev<ordinal;++prev)if(initial_keys[prev]==initial_keys[ordinal]){r.duplicate=prev;break;}
  if(r.duplicate!=none){const auto& prior=out.start[r.duplicate];r.endpoint=prior.endpoint;r.value=prior.value;r.donor=prior.donor;r.completed=prior.completed;r.plateau=prior.plateau;r.start_duplicate=r.endpoint_duplicate=true;++out.start_duplicates;++out.endpoint_duplicates;}
  else{for(uint64_t sweep=0;sweep<l.max_sweeps;++sweep){const auto legal=pairs(current,protect);auto minimum=score(current,d);auto next_tree=current;for(unsigned i=0;i<legal.count;++i){const auto p=legal.rows[i];const auto candidate=graft(current,p.cut,p.target);const auto v=score(candidate,d);if(v.total<minimum.total){minimum=v;next_tree=candidate;}}
    ++r.sweeps;++out.sweeps;r.moves+=legal.count;out.moves+=legal.count;if(equal(topology(current),topology(next_tree))){r.completed=r.plateau=true;++out.plateaus;break;}current=next_tree;++r.steps;++out.steps;remember(current);}
   r.endpoint=current;r.value=score(current,d);if(equal(topology(current),topology(seed)))r.endpoint_duplicate=true;else for(uint64_t i=0;i<out.donor_count;++i)if(equal(topology(current),topology(out.donors[i]))){r.endpoint_duplicate=true;r.donor=i;break;}
   if(r.endpoint_duplicate)++out.endpoint_duplicates;else{r.donor=out.donor_count;out.donors[out.donor_count++]=current;}}
  r.working=current;r.next_rng=rng.state;if(!r.completed)out.complete=false;if(r.value.total<best.total){best=r.value;out.best=r.endpoint;out.best_donor=r.donor;}}
 out.rng=rng.state;out.draws=rng.draws;return out;
}
inline unsigned population(uint8_t m){unsigned n{};for(unsigned s=0;s<4;++s)n+=bool(m&(1u<<s));return n;}
// Independent binary-tree edge count: a proper k-node cut leaves N-k-1
// residual nodes/edge targets, then exactly one identity bridge is excluded.
inline unsigned expected_pairs(const tree& t){const auto local=members(t,t.part);REQUIRE365(local==15);const auto nodes=2*population(uint8_t(local))-1;unsigned count{};for(unsigned id=0;id<t.count;++id){const auto set=members(t,int(id));if(set==local||(set&local)!=set)continue;const auto cut_nodes=2*population(uint8_t(set))-1;REQUIRE365(nodes>=cut_nodes+2);count+=nodes-cut_nodes-2;}const bool balanced=population(uint8_t(members(t,t.n[t.part].left)))==2;REQUIRE365(count==(balanced?20u:18u));return count;}
inline bool graph_for(graph& g,memory_budget& owner,const tree& t,const data& d,error& e){const auto sites=d.sites();uint64_t strings=sites+strlen(d.identity),alleles{};char names[8][40]{};
 for(unsigned leaf=0;leaf<8;++leaf){d.name(leaf,names[leaf]);strings+=strlen(names[leaf]);for(uint64_t site=0;site<sites;++site)alleles+=population(d.mask(leaf,d.pattern(site)));}
 const load_options o{.memory=&owner};if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=8*sites,.alleles=alleles,.strings=strings,.samples=8},o,e))return false;
 for(uint64_t site=0;site<sites;++site)g.strings[site]=uint8_t("ACGT"[d.reference(d.pattern(site))]);g.reference_sequence={0,sites};uint64_t text=sites;g.reference_id={text,strlen(d.identity)};for(size_t i=0;i<strlen(d.identity);++i)g.strings[text++]=uint8_t(d.identity[i]);
 for(unsigned leaf=0;leaf<8;++leaf){g.samples[leaf]={text,strlen(names[leaf])};for(size_t i=0;i<strlen(names[leaf]);++i)g.strings[text++]=uint8_t(names[leaf][i]);auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
 uint64_t edge{},mutation{},allele{};const auto add=[&](uint64_t parent,int child,unsigned side){auto& r=g.edges[edge];r={.source_id=int64_t(edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=1};++edge;const auto leaf=t.n[child].leaf;if(leaf<0)return;
  for(uint64_t site=0;site<sites;++site){const auto p=d.pattern(site);const auto mask=d.mask(unsigned(leaf),p),ref=d.reference(p);g.mutations[mutation++]={.position=int32_t(site+1),.parent=int32_t(ref),.reference=int32_t(ref),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};for(unsigned s=0;s<4;++s)if(mask&(1u<<s))g.alleles[allele++]=int32_t(s);++r.mutation_count;}};
 add(0,t.root,0);for(unsigned id=8;id<t.count;++id){add(id+1,t.n[id].left,0);add(id+1,t.n[id].right,1);}return text==strings&&edge==t.count&&mutation==8*sites&&allele==alleles&&finalize_graph(g,o,e);
}
inline void initialize(rs_fold& f,memory_budget& owner,const tree& t,const data& d){memory_budget raw{64*mib};{graph g{};error e{};rs_fold_metrics r{};rs_limits l{};l.max_work=1000000000;REQUIRE365(graph_for(g,raw,t,d,e)&&f.initialize(g,{.memory=&owner},rs_normalization::input_order_left_comb,l,r,e));}REQUIRE365(!raw.current()&&f.node_count()==15&&f.root()==14);
 for(uint64_t id=0;id<15;++id){const auto* n=f.node(id);REQUIRE365(n);if(n->logical_leaf!=none){REQUIRE365(id<8&&n->logical_leaf==id);}else{const auto* p=f.partition(n->partitions_begin);REQUIRE365(p&&p->slot_count==2);for(unsigned side=0;side<2;++side){const auto* slot=f.slot(p->slots_begin+side);REQUIRE365(slot&&slot->alternative_count==1&&f.alternative(slot->alternatives_begin)<id);}}}
}
inline uint64_t fold_members(const rs_fold& f,uint64_t id){auto cursor=f.begin_clade(id);uint64_t leaf{},mask{};while(f.next_clade(cursor,leaf)){REQUIRE365(leaf<8);mask|=uint64_t{1}<<leaf;}return mask;}
inline uint64_t cut_for(const rs_fold& f,uint64_t set){for(uint64_t i=0;i<f.node_count();++i)if(fold_members(f,i)==set)return i;fail("missing source cut",__LINE__);}
inline tree read(const rs_fold& f){tree out{};out.count=8;for(int i=0;i<8;++i)out.n[i].leaf=i;const auto visit=[&](auto&& self,uint64_t id)->int{const auto* n=f.node(id);REQUIRE365(n);if(n->logical_leaf!=none){REQUIRE365(n->logical_leaf<8);return int(n->logical_leaf);}REQUIRE365(n->partition_count==1);const auto* p=f.partition(n->partitions_begin);REQUIRE365(p&&p->slot_count==2);const auto* a=f.slot(p->slots_begin);const auto* b=f.slot(p->slots_begin+1);REQUIRE365(a&&b&&a->alternative_count==1&&b->alternative_count==1);const int left=self(self,f.alternative(a->alternatives_begin)),right=self(self,f.alternative(b->alternatives_begin));const auto made=join(out,left,right);const auto set=members(out,made);if(set==15)out.part=made;if(set==31)out.anchor=made;return made;};out.root=visit(visit,f.root());REQUIRE365(out.count==15&&out.part>=0&&out.anchor>=0);return out;}
inline void observations(const rs_fold& f,const data& d){const auto& o=f.observations();REQUIRE365(o.leaf_count()==8&&o.site_count()==d.sites());const auto identity=o.reference_identity();REQUIRE365(identity.size==strlen(d.identity)&&!memcmp(identity.data,d.identity,identity.size));error e{};
 uint64_t class_ids[8]{};for(unsigned p=0;p<8;++p)class_ids[p]=none;uint64_t weights[8]{},representative[8]{};
 for(unsigned leaf=0;leaf<8;++leaf){char name[40]{};d.name(leaf,name);const auto actual=f.name(leaf);REQUIRE365(actual.size==strlen(name)&&!memcmp(actual.data,name,actual.size));for(uint64_t site=0;site<d.sites();++site){uint8_t m{};REQUIRE365(f.mask(leaf,site+1,m,e)&&m==d.mask(leaf,d.pattern(site)));}}
 for(uint64_t site=0;site<d.sites();++site){const auto p=d.pattern(site);const auto id=o.site_class(site+1);REQUIRE365(id<8);if(class_ids[p]==none){class_ids[p]=id;representative[p]=site+1;}REQUIRE365(class_ids[p]==id);++weights[p];}
 REQUIRE365(o.class_count()==8);for(unsigned p=0;p<8;++p){const auto* c=o.class_info(class_ids[p]);REQUIRE365(c&&c->weight==weights[p]&&c->reference==d.reference(p)&&c->representative_site==representative[p]);for(unsigned q=0;q<p;++q)REQUIRE365(class_ids[q]!=class_ids[p]);}
}
inline uint64_t verify(const rs_fold& f,const tree& t,const data& d){REQUIRE365(f.usable()&&equal(topology(read(f),true),topology(t,true)));observations(f,d);const auto truth=score(t,d);memory_budget q{16*mib};rs_score_metrics r{};error e{};REQUIRE365(f.score({},r,e,&q)&&r.completed&&r.score==truth.total&&r.ua_score==truth.ua&&!q.current()&&!q.scratch_current());return r.work;}
inline rs_local_spr_search_limits limits(unsigned starts=6,unsigned sweeps=3,unsigned perturbations=1,unsigned workers=1,bool factor=true){rs_local_spr_search_limits l{};l.starts=starts;l.max_sweeps=sweeps;l.perturbations=perturbations;l.max_keys=128;l.max_donors=16;l.local.workers=workers;l.local.factor_invariant_patterns=factor;l.local.kernel.tile_classes=3;l.local.kernel.work.max_work=1000000000;return l;}
struct prepared {memory_budget observations{64*mib},context_owner{32*mib},query{16*mib},owner{32*mib},scratch{16*mib};rs_fold source{};rs_context context{};rs_local_spr problem{};rs_local_spr_preparation_metrics prep{};uint64_t part{};
 prepared(const data& d={},bool protect=false,bool factor=true,bool root=false,bool leaf=false,const tree& t=literal()){initialize(source,observations,t,d);part=leaf?cut_for(source,1):root?source.root():cut_for(source,15);error e{};rs_context_metrics c{};rs_context_limits cl{};cl.tile_classes=3;cl.work.max_work=1000000000;REQUIRE365(context.initialize(source,part,context_owner,query,cl,c,e));auto l=limits().local;l.factor_invariant_patterns=factor;if(protect){uint64_t mark=cut_for(source,3);REQUIRE365(problem.initialize_protected(context,&mark,1,owner,scratch,l,prep,e));}else REQUIRE365(problem.initialize(context,owner,scratch,l,prep,e));REQUIRE365(prep.prepared);}
};
struct roles {memory_budget observations,context,owner,scratch,control,output;
 explicit roles(uint64_t cap=64*mib):observations{cap},context{cap},owner{cap},scratch{cap},control{cap},output{cap}{}
 rs_local_spr_session_budgets bundle(){return {&observations,&context,&owner,&scratch,&control};}
 load_options out(){return {.memory=&output};}
 memory_budget* at(unsigned i){memory_budget* p[]{&observations,&context,&owner,&scratch,&control,&output};REQUIRE365(i<6);return p[i];}
 void empty(){for(unsigned i=0;i<6;++i)REQUIRE365(!at(i)->current()&&!at(i)->scratch_current());}
 uint64_t current(){uint64_t x{};for(unsigned i=0;i<6;++i)x+=at(i)->current();return x;}
 uint64_t allocations(){uint64_t x{};for(unsigned i=0;i<6;++i)x+=at(i)->allocation_count();return x;}
};
inline void begin_detached(rs_local_spr_session& s,roles& r,const data& d,uint64_t seed,rs_local_spr_search_limits l,bool protect=false,bool root=false,bool leaf=false){
 // The entire original provider family is nested and dies here. Successful
 // later numerical work therefore exercises provider, wrapper and backing
 // retirement, rather than only dropping a source wrapper.
 {prepared p{d,protect,l.local.factor_invariant_patterns,root,leaf};rs_local_spr_session_metrics m{};error e{};REQUIRE365(s.begin(p.problem,seed,r.bundle(),r.out(),l,m,e)&&m.phase==rs_local_spr_session_phase::paused&&m.setup_work&&m.clone_work&&m.copy_bytes&&m.search.seed_verification.completed);}
}
inline void compare_start(const rs_local_spr_start_metrics& a,const expected_start& b,unsigned ordinal){REQUIRE365(a.ordinal==ordinal&&a.attempted&&a.verified&&a.completed==b.completed&&a.plateau==b.plateau&&a.start_duplicate==b.start_duplicate&&a.endpoint_duplicate==b.endpoint_duplicate&&a.duplicate_of==b.duplicate&&a.donor==b.donor);REQUIRE365(a.initial_rng_state==b.initial_rng&&a.attempted_rng_state==b.next_rng&&a.next_rng_state==b.next_rng&&a.rng_draws==b.draws&&a.perturbations==b.perturbations&&a.sweeps==b.sweeps&&a.moves_scored==b.moves&&a.strict_steps==b.steps&&a.contextual_total==b.value.total&&a.score==b.value.total&&a.ua_score==b.value.ua);REQUIRE365(a.stop==(b.completed?rs_local_spr_search_stop::none:rs_local_spr_search_stop::sweep_limit));}
inline void verify_history(const rs_local_spr_search_metrics& r,const expectation& t,unsigned starts,uint64_t seed){REQUIRE365(r.prepared&&r.retained&&r.starts_attempted==starts&&r.starts_finished==starts&&r.initial_rng_state==seed&&r.next_rng_state==t.rng&&r.attempted_rng_state==t.rng&&r.rng_draws==t.draws&&r.keys==t.key_count&&r.donors==t.donor_count&&r.best_donor==t.best_donor);REQUIRE365(r.start_duplicates==t.start_duplicates&&r.endpoint_duplicates==t.endpoint_duplicates&&r.moves_scored==t.moves&&r.sweeps_completed==t.sweeps&&r.sweeps_attempted==t.sweeps&&r.strict_steps==t.steps&&r.plateaus==t.plateaus&&r.completed==t.complete);for(unsigned i=0;i<starts;++i)compare_start(r.start[i],t.start[i],i);}
inline uint64_t verify_collection(const rs_local_spr_collection& c,const rs_local_spr_search_metrics& r,const expectation& t,const data& d){error e{};const auto seed=score(literal(),d);REQUIRE365(r.seed_verification.completed&&r.seed_verification.score==seed.total&&r.seed_verification.ua_score==seed.ua);uint64_t fresh_whole_work=r.seed_verification.work;REQUIRE365(c.usable()&&c.donor_count()==t.donor_count&&r.donors==t.donor_count);for(uint64_t i=0;i<t.donor_count;++i){const auto* f=c.donor_at(i,e);REQUIRE365(f);fresh_whole_work+=verify(*f,t.donors[i],d);}REQUIRE365(!c.donor_at(t.donor_count,e));const auto* best=c.best_view(e);REQUIRE365(best);verify(*best,t.best,d);const auto objective=score(t.best,d);REQUIRE365(r.score==objective.total&&r.ua_score==objective.ua&&r.best_donor==t.best_donor&&r.retained_is_seed==(t.best_donor==none));return fresh_whole_work;}
inline void same_history(const rs_local_spr_search_metrics& a,const rs_local_spr_search_metrics& b,bool costs=true){REQUIRE365(a.outcome==b.outcome&&a.stop==b.stop&&a.score==b.score&&a.ua_score==b.ua_score&&a.initial_rng_state==b.initial_rng_state&&a.attempted_rng_state==b.attempted_rng_state&&a.next_rng_state==b.next_rng_state&&a.rng_draws==b.rng_draws&&a.starts_attempted==b.starts_attempted&&a.starts_finished==b.starts_finished&&a.start_duplicates==b.start_duplicates&&a.endpoint_duplicates==b.endpoint_duplicates&&a.keys==b.keys&&a.key_bytes==b.key_bytes&&a.donors==b.donors&&a.best_donor==b.best_donor&&a.moves_scored==b.moves_scored&&a.strict_steps==b.strict_steps&&a.sweeps_completed==b.sweeps_completed&&a.completed==b.completed);for(unsigned i=0;i<a.starts_attempted&&i<16;++i){const auto& x=a.start[i];const auto& y=b.start[i];REQUIRE365(x.ordinal==y.ordinal&&x.duplicate_of==y.duplicate_of&&x.initial_rng_state==y.initial_rng_state&&x.attempted_rng_state==y.attempted_rng_state&&x.next_rng_state==y.next_rng_state&&x.rng_draws==y.rng_draws&&x.perturbations==y.perturbations&&x.sweeps==y.sweeps&&x.moves_scored==y.moves_scored&&x.strict_steps==y.strict_steps&&x.score==y.score&&x.ua_score==y.ua_score&&x.donor==y.donor&&x.stop==y.stop&&x.completed==y.completed&&x.verified==y.verified&&x.start_duplicate==y.start_duplicate&&x.endpoint_duplicate==y.endpoint_duplicate&&x.plateau==y.plateau);}if(costs)REQUIRE365(a.work==b.work&&a.seed_work==b.seed_work&&a.start_work==b.start_work&&a.sweep_work==b.sweep_work&&a.key_work==b.key_work&&a.publication_work==b.publication_work&&a.copy_bytes==b.copy_bytes&&a.topology_work==b.topology_work&&a.topology_rebuilds==b.topology_rebuilds&&a.tiles==b.tiles&&a.frozen_cells==b.frozen_cells&&a.patched_cells==b.patched_cells&&a.reused_rows==b.reused_rows);}
inline void observe(rs_local_spr_session& s,roles& r,const rs_local_spr_session_metrics& before){const auto bytes=r.current(),allocs=r.allocations();error e{};rs_local_spr_session_metrics a{},b{};REQUIRE365(s.inspect(a,e)&&s.advance(0,b,e));same_history(before.search,a.search);same_history(before.search,b.search);REQUIRE365(a.phase==before.phase&&b.phase==before.phase&&a.setup_work==before.setup_work&&b.setup_work==before.setup_work&&a.clone_work==before.clone_work&&a.copy_bytes==before.copy_bytes&&a.advances==before.advances&&b.advances==before.advances&&r.current()==bytes&&r.allocations()==allocs);}
inline void path(char (&out)[512],const char* dir,const char* name){REQUIRE365(snprintf(out,sizeof out,"%s/%s",dir,name)>0);}
inline void write_pb(const char* path,const tree& t,const data& d){memory_budget m{64*mib};{graph g{};error e{};REQUIRE365(graph_for(g,m,t,d,e)&&save_native(g,path,m,e));}REQUIRE365(!m.current());}
inline void emit_inputs(const char* dir){char p[512]{};const data d{};path(p,dir,"source.pb");write_pb(p,literal(),d);path(p,dir,"basis-other-topology.pb");write_pb(p,outside(),d);path(p,dir,"builder-donor.pb");write_pb(p,builder_donor(),d);auto wrong=d;wrong.identity="App365-wrong-identity-same-score";path(p,dir,"wrong-identity.pb");write_pb(p,literal(),wrong);wrong=d;wrong.renamed=true;path(p,dir,"wrong-name.pb");write_pb(p,literal(),wrong);wrong=d;wrong.reordered=true;path(p,dir,"wrong-site-map.pb");write_pb(p,literal(),wrong);auto flat=d;flat.flat=true;path(p,dir,"flat.pb");write_pb(p,literal(),flat);const auto truth=predict(literal(),d,7,limits());path(p,dir,"expected.txt");FILE* f=fopen(p,"w");REQUIRE365(f);const auto score_best=score(truth.best,d);fprintf(f,"%llu %llu %llu %llu %llu\n",(unsigned long long)score_best.total,(unsigned long long)score_best.ua,(unsigned long long)truth.rng,(unsigned long long)truth.donor_count,(unsigned long long)truth.key_count);REQUIRE365(!fclose(f));}
}
