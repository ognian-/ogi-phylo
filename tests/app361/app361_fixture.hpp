// Independent App361 original. Public C329 packet and completed b3fdf79 APIs only.
#pragma once
#include <ogi_phylo/rs_conditional_chart.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi/new.hpp>
#include <vector>
#include <string>
#include <algorithm>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace app361 {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,cap=64*mib,work=1000000000,none=__UINT64_MAX__;
[[noreturn]] inline void bad(const char* x,int line){fprintf(stderr,"App361 original:%d %s\n",line,x);abort();}
#define REQUIRE(x) do{if(!(x))::app361::bad(#x,__LINE__);}while(false)
using bytes=std::vector<uint8_t>;
inline void word(bytes& b,uint64_t v){for(unsigned i=0;i<8;++i)b.push_back(uint8_t(v>>(8*i)));}
inline uint64_t get(const bytes& b,size_t p){REQUIRE(p<=b.size()&&b.size()-p>=8);uint64_t v{};for(unsigned i=0;i<8;++i)v|=uint64_t(b[p+i])<<(8*i);return v;}
inline void put(bytes& b,size_t p,uint64_t v){REQUIRE(p<=b.size()&&b.size()-p>=8);for(unsigned i=0;i<8;++i)b[p+i]=uint8_t(v>>(8*i));}
inline void text(bytes& b,const std::string& s){word(b,s.size());b.insert(b.end(),s.begin(),s.end());}
inline uint64_t fnv(const bytes& b,size_t n){REQUIRE(n<=b.size());uint64_t h=14695981039346656037ULL;for(size_t i=0;i<n;++i){h^=b[i];h*=1099511628211ULL;}return h;}
inline bytes read(const char* p){FILE* f=fopen(p,"rb");REQUIRE(f&&!fseek(f,0,SEEK_END));long n=ftell(f);REQUIRE(n>=0&&uint64_t(n)<cap&&!fseek(f,0,SEEK_SET));bytes b(size_t(n),uint8_t{});REQUIRE(fread(b.data(),1,b.size(),f)==b.size()&&!fclose(f));return b;}
inline void write(const char* p,const bytes& b){FILE* f=fopen(p,"wb");REQUIRE(f&&fwrite(b.data(),1,b.size(),f)==b.size()&&!fclose(f));}
inline void drained(const memory_budget& b){REQUIRE(!b.current()&&!b.scratch_current());}
inline load_options output(memory_budget& b){return {.memory=&b,.force_hash_collisions=true};}
inline void retire(rs_fold& f){f.~rs_fold();::new(static_cast<void*>(&f))rs_fold{};}
struct node{int leaf{-1},left{-1},right{-1};};
struct tree{std::vector<node> nodes;unsigned leaves{};int root{},cut{};};
inline tree literal(unsigned n,bool donor=false){REQUIRE(n>=4&&n<=129);tree t{};t.leaves=n;for(unsigned i=0;i<n;++i)t.nodes.push_back({int(i),-1,-1});auto join=[&](int a,int b){int id=int(t.nodes.size());t.nodes.push_back({-1,a,b});return id;};int r=donor?join(0,join(1,2)):join(join(0,1),2);for(unsigned i=3;i<n-1;++i)r=join(r,int(i));t.cut=r;t.root=join(r,int(n-1));return t;}
struct datum{unsigned leaves{};std::string identity{"App361-full-identity-reference-v2"};std::vector<std::string> names;std::vector<uint8_t> reference;std::vector<std::vector<uint8_t>> masks;};
inline datum observations(unsigned n){datum d{};d.leaves=n;d.masks.resize(n);for(unsigned l=0;l<n;++l){char name[80]{};REQUIRE(snprintf(name,sizeof name,"app361-common-prefix-complete-leaf-%04u",l)>0);d.names.emplace_back(name);}auto add=[&](unsigned ref,unsigned copies,auto mask){for(unsigned z=0;z<copies;++z){d.reference.push_back(uint8_t(ref));for(unsigned l=0;l<n;++l)d.masks[l].push_back(uint8_t(mask(l)));}};
  for(unsigned r=0;r<4;++r)add(r,r+1,[=](unsigned){return 1u<<r;});
  add(0,3,[](unsigned l){return l==0?3u:1u;});
  add(2,2,[=](unsigned l){return l==n-1?15u:4u;});
  // Width63 has an exact sparse/dense tie at k31; width64 has k31 sparse,
  // k32 dense. n65/129 also exercise one-byte final windows.
  add(1,2,[](unsigned l){return l%64<31?6u:2u;});
  add(3,1,[](unsigned l){return l%64<32?9u:8u;});
  add(0,4,[](unsigned l){return 1u+(l%15);});
  for(unsigned r=0;r<4;++r)add(r,1,[=](unsigned l){return 1u+((l*7+r*3)%15);});
  return d;
}
struct classes{std::vector<unsigned> rep,weight,mapping;};
inline classes classify(const datum& d){classes c{};for(unsigned s=0;s<d.reference.size();++s){unsigned k{};for(;k<c.rep.size();++k){unsigned old=c.rep[k];bool same=d.reference[s]==d.reference[old];for(unsigned l=0;l<d.leaves;++l)same= same&&d.masks[l][s]==d.masks[l][old];if(same)break;}if(k==c.rep.size()){c.rep.push_back(s);c.weight.push_back(0);}++c.weight[k];c.mapping.push_back(k);}return c;}
inline unsigned population(unsigned m){unsigned n{};for(unsigned i=0;i<4;++i)n+=bool(m&(1u<<i));return n;}
inline void build(rs_fold& f,memory_budget& owned,const tree& t,const datum& d){memory_budget raw{cap};graph g{};error e{};uint64_t strings=d.reference.size()+d.identity.size(),alleles{};for(auto& s:d.names)strings+=s.size();for(auto& l:d.masks)for(auto m:l)alleles+=population(m);const auto sites=d.reference.size();REQUIRE(g.initialize({.nodes=t.nodes.size()+1,.edges=t.nodes.size(),.mutations=d.leaves*sites,.alleles=alleles,.strings=strings,.samples=d.leaves},output(raw),e));
  for(unsigned s=0;s<sites;++s)g.strings[s]=uint8_t("ACGT"[d.reference[s]]);g.reference_sequence={0,sites};uint64_t at=sites;g.reference_id={at,d.identity.size()};for(auto c:d.identity)g.strings[at++]=uint8_t(c);for(unsigned l=0;l<d.leaves;++l){g.samples[l]={at,d.names[l].size()};for(auto c:d.names[l])g.strings[at++]=uint8_t(c);auto& n=g.nodes[l+1];n.samples_begin=l;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[l];}uint64_t edges{},mutations{},values{};auto edge=[&](unsigned p,int c,unsigned side){auto& out=g.edges[edges++];out={.source_id=int64_t(29001+edges*31),.parent=p,.child=uint64_t(c)+1,.clade=side,.mutation_begin=mutations,.weight=7};const int leaf=t.nodes[unsigned(c)].leaf;if(leaf<0)return;for(unsigned s=0;s<sites;++s){auto mask=d.masks[unsigned(leaf)][s];g.mutations[mutations++]={.position=int32_t(s+1),.parent=int32_t(d.reference[s]),.reference=int32_t(d.reference[s]),.has_reference=true,.alleles_begin=values,.allele_count=population(mask)};for(unsigned k=0;k<4;++k)if(mask&(1u<<k))g.alleles[values++]=int32_t(k);++out.mutation_count;}};edge(0,t.root,0);for(unsigned i=t.leaves;i<t.nodes.size();++i){edge(i+1,t.nodes[i].left,0);edge(i+1,t.nodes[i].right,1);}REQUIRE(at==strings&&alleles==values&&mutations==d.leaves*sites&&edges==t.nodes.size());rs_fold_metrics m{};REQUIRE(finalize_graph(g,output(raw),e)&&f.initialize(g,output(owned),rs_normalization::input_order_left_comb,{},m,e));}
inline void topology(const rs_fold& f,uint64_t actual,const tree& t,int expected){const auto* n=f.node(actual);REQUIRE(n);auto& x=t.nodes[unsigned(expected)];if(x.leaf>=0){REQUIRE(n->logical_leaf==unsigned(x.leaf)&&!n->partition_count);return;}REQUIRE(n->logical_leaf==none&&n->partition_count==1);auto* p=f.partition(n->partitions_begin);REQUIRE(p&&p->slot_count==2);for(unsigned side=0;side<2;++side){auto* s=f.slot(p->slots_begin+side);REQUIRE(s&&s->alternative_count==1);topology(f,f.alternative(s->alternatives_begin),t,side?x.right:x.left);}}
inline uint64_t cut(const rs_fold& f,unsigned count){uint64_t answer=none;for(uint64_t i=0;i<f.node_count();++i){auto cur=f.begin_clade(i);uint64_t leaf{},seen{};bool same=true;while(f.next_clade(cur,leaf)){++seen;same=same&&leaf<count;}if(same&&seen==count){REQUIRE(answer==none);answer=i;}}REQUIRE(answer!=none);return answer;}
struct value{uint64_t total{},ua{};std::vector<uint64_t> class_total,class_ua;};
inline value sankoff(const tree& t,const datum& d){constexpr uint64_t inf=uint64_t{1}<<40;value v{};const auto c=classify(d);for(unsigned cl=0;cl<c.rep.size();++cl){unsigned s=c.rep[cl];std::vector<std::vector<uint64_t>> cost(t.nodes.size(),std::vector<uint64_t>(4));for(unsigned i=0;i<t.nodes.size();++i)for(unsigned p=0;p<4;++p){auto& n=t.nodes[i];if(n.leaf>=0){cost[i][p]=(d.masks[unsigned(n.leaf)][s]&(1u<<p))?0:inf;continue;}uint64_t a=inf,b=inf;for(unsigned z=0;z<4;++z){a=std::min(a,cost[unsigned(n.left)][z]+uint64_t(z!=p));b=std::min(b,cost[unsigned(n.right)][z]+uint64_t(z!=p));}cost[i][p]=a+b;}uint64_t inside=inf,closed=inf;for(unsigned z=0;z<4;++z){inside=std::min(inside,cost[unsigned(t.root)][z]);closed=std::min(closed,cost[unsigned(t.root)][z]+uint64_t(z!=d.reference[s]));}uint64_t ua=cost[unsigned(t.root)][d.reference[s]]!=inside;v.class_total.push_back(closed);v.class_ua.push_back(ua);v.total+=c.weight[cl]*closed;v.ua+=c.weight[cl]*ua;}return v;}
inline void verify(const rs_fold& f,const tree& t,const datum& d){REQUIRE(f.usable()&&f.node_count()==t.nodes.size());topology(f,f.root(),t,t.root);const auto c=classify(d);auto& o=f.observations();REQUIRE(o.leaf_count()==d.leaves&&o.site_count()==d.reference.size()&&o.class_count()==c.rep.size());auto identity=o.reference_identity();REQUIRE(identity.size==d.identity.size()&&!memcmp(identity.data,d.identity.data(),identity.size));error e{};for(unsigned l=0;l<d.leaves;++l){auto n=f.name(l);REQUIRE(n.size==d.names[l].size()&&!memcmp(n.data,d.names[l].data(),n.size));for(unsigned s=0;s<d.reference.size();++s){uint8_t m{};REQUIRE(f.mask(l,s+1,m,e)&&m==d.masks[l][s]);}}for(unsigned cl=0;cl<c.rep.size();++cl){auto* i=o.class_info(cl);REQUIRE(i&&i->representative_site==c.rep[cl]+1&&i->weight==c.weight[cl]&&i->reference==d.reference[c.rep[cl]]);}for(unsigned s=0;s<d.reference.size();++s)REQUIRE(o.site_class(s+1)==c.mapping[s]);auto expected=sankoff(t,d);memory_budget q{cap};rs_score_metrics actual{};REQUIRE(f.score({work},actual,e,&q)&&actual.completed&&actual.score==expected.total&&actual.ua_score==expected.ua);drained(q);}
struct block{size_t at{},size{};unsigned cl{},first{},width{},mode{},k{};};
inline bytes identity(const datum& d,const rs_fold* const* source,unsigned count,bool compact,std::vector<block>* locations=nullptr){bytes b{};word(b,count);for(unsigned i=0;i<count;++i)word(b,i);auto c=classify(d);word(b,d.leaves);word(b,d.reference.size());word(b,c.rep.size());text(b,d.identity);for(auto& n:d.names)text(b,n);b.insert(b.end(),d.reference.begin(),d.reference.end());for(auto k:c.mapping)word(b,k);
  for(unsigned cl=0;cl<c.rep.size();++cl){unsigned site=c.rep[cl];word(b,site+1);word(b,c.weight[cl]);word(b,d.reference[site]);if(!compact){for(unsigned l=0;l<d.leaves;++l)b.push_back(d.masks[l][site]);continue;}for(unsigned first=0;first<d.leaves;first+=64){unsigned width=std::min(64u,d.leaves-first),k{};const uint8_t ref=uint8_t(1u<<d.reference[site]);for(unsigned l=0;l<width;++l)k+=d.masks[first+l][site]!=ref;unsigned mode=k==0?0:2+2*k<1+width?1:2;size_t at=b.size();b.push_back(uint8_t(mode));if(mode==1){b.push_back(uint8_t(k));for(unsigned l=0;l<width;++l)if(d.masks[first+l][site]!=ref){b.push_back(uint8_t(l));b.push_back(d.masks[first+l][site]);}}else if(mode==2)for(unsigned l=0;l<width;++l)b.push_back(d.masks[first+l][site]);if(locations)locations->push_back({at,b.size()-at,cl,first,width,mode,k});}}
  // Node IDs are an explicitly checked public remapping: verify() has already
  // checked the complete independent literal topology and every observation.
  // This uses no archive bytes or implementation body to choose expectations.
  for(unsigned i=0;i<count;++i){auto& f=*source[i];word(b,f.node_count());word(b,f.root());for(uint64_t id=0;id<f.node_count();++id){auto* n=f.node(id);REQUIRE(n);word(b,n->logical_leaf);word(b,n->partition_count?2:0);if(n->partition_count){auto* p=f.partition(n->partitions_begin);REQUIRE(p&&p->slot_count==2);for(unsigned side=0;side<2;++side){auto* s=f.slot(p->slots_begin+side);REQUIRE(s&&s->alternative_count==1);word(b,f.alternative(s->alternatives_begin));}}}}return b;
}
struct envelope{std::vector<bytes> sections;};
inline envelope parse(const bytes& b,const char* magic="L3CCBL2",unsigned version=2,const char* ending="L3CCBE2",unsigned count=4){REQUIRE(b.size()>=56&&!memcmp(b.data(),magic,7)&&!b[7]&&get(b,8)==version&&get(b,16)==1&&get(b,24)==count&&get(b,b.size()-24)==b.size()-24&&get(b,b.size()-16)==fnv(b,b.size()-24)&&!memcmp(b.data()+b.size()-8,ending,7)&&!b.back());envelope e{};size_t at=32;for(unsigned i=0;i<count;++i){REQUIRE(at+16<=b.size()-24&&get(b,at)==i+1);uint64_t n=get(b,at+8);at+=16;REQUIRE(n<=b.size()-24-at);e.sections.emplace_back(b.begin()+at,b.begin()+at+size_t(n));at+=size_t(n);}REQUIRE(at==b.size()-24);return e;}
inline bytes frame(const envelope& e,bool compact=true){bytes b{};const char* magic=compact?"L3CCBL2":"L3CCBL1";b.insert(b.end(),magic,magic+7);b.push_back(0);word(b,compact?2:1);word(b,1);word(b,e.sections.size());for(unsigned i=0;i<e.sections.size();++i){word(b,i+1);word(b,e.sections[i].size());b.insert(b.end(),e.sections[i].begin(),e.sections[i].end());}size_t size=b.size();uint64_t hash=fnv(b,size);word(b,size);word(b,hash);const char* tail=compact?"L3CCBE2":"L3CCBE1";b.insert(b.end(),tail,tail+7);b.push_back(0);return b;}
inline void seal(bytes& b){REQUIRE(b.size()>=24);put(b,b.size()-24,b.size()-24);put(b,b.size()-16,fnv(b,b.size()-24));}
inline rs_part_family_limits family(){rs_part_family_limits f{};f.kernel.work={work};f.kernel.tile_classes=4;return f;}
inline rs_conditional_port_spec plan(const rs_fold& f,unsigned n){return {cut(f,n-1),rs_conditional_port_role::mandatory};}
inline void start(rs_conditional_chart_builder& b,const rs_fold& a,const rs_fold& z,unsigned n,memory_budget& d,memory_budget& q){auto p=plan(a,n);const rs_fold* donors[]{&z};rs_conditional_chart_update_metrics m{};error e{};REQUIRE(b.initialize(a,donors,1,&p,1,{3,n-1},d,q,family(),m,e)&&m.update.completed);drained(q);}
inline void accounting(const rs_conditional_chart_persistence_metrics& p,const bytes& b,bool restore){REQUIRE(p.completed&&p.published&&p.bytes==b.size()&&p.io_work==b.size()&&p.work==p.io_work+p.identity_work+p.structure_work+p.rebuild_work+p.verification_work&&p.restored==restore);if(restore)REQUIRE(p.integrity_checked&&p.snapshot_matched&&p.mapped_bytes==b.size()&&p.io_peak_bytes==b.size());}
}
