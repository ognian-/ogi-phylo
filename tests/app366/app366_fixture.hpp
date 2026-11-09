#pragma once
// App366 independent originals: acquired after the all-four source-first seal.
// Only closed 10d641c test models and the curated public contract are used.
#include "app362/app362_fixture.hpp"
#include <ogi_phylo/rs_locus_round.hpp>
namespace app366 {
using namespace ogi_phylo;
namespace old=local357;namespace b=descent358;namespace p=protected360;
namespace prior=app362;namespace l=ogi_phylo::larch3;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
[[noreturn]] inline void fail(const char* text,int line){fprintf(stderr,"app366:%d %s\n",line,text);abort();}
#define REQUIRE366(x) do{if(!(x))::app366::fail(#x,__LINE__);}while(false)
inline uint64_t population(uint64_t bits){uint64_t n{};for(;bits;bits&=bits-1)++n;return n;}
inline uint64_t members(const rs_fold& f,uint64_t cut){uint64_t bits{},leaf{};auto c=f.begin_clade(cut);while(f.next_clade(c,leaf)){REQUIRE366(leaf<32);bits|=uint64_t{1}<<leaf;}return bits;}
inline uint64_t cut(const rs_fold& f,uint64_t bits){uint64_t found=none;for(uint64_t id=0;id<f.node_count();++id)if(members(f,id)==bits){REQUIRE366(found==none);found=id;}REQUIRE366(found!=none);return found;}
inline int node(const b::tree& t,uint64_t bits){for(unsigned id=0;id<t.count;++id)if(t.nodes[id].live&&old::members(t,int(id))==bits)return int(id);return -1;}
inline b::tree triples(){b::tree t{};t.leaves=t.count=32;for(unsigned i=0;i<32;++i)t.nodes[i].leaf=int(i);int groups[8]{};
 for(unsigned i=0;i<8;++i)groups[i]=old::join(t,int(3*i),old::join(t,int(3*i+1),int(3*i+2)));
 int all=groups[0];for(unsigned i=1;i<8;++i)all=old::join(t,all,groups[i]);
 const int outside=old::join(t,old::join(t,old::join(t,24,25),old::join(t,26,27)),old::join(t,old::join(t,28,29),old::join(t,30,31)));t.root=old::join(t,all,outside);t.part=groups[0];t.anchor=all;REQUIRE366(t.count==63);return t;}
struct row{uint64_t bits{},left{},right{};int id{};};
struct roster{row rows[64]{};unsigned count{};};
inline roster universe(const b::tree& t,uint64_t lo,uint64_t hi,uint64_t leaf_cap=none,uint64_t node_cap=none){roster out{};
 const auto visit=[&](auto&& self,int id)->uint64_t{const auto& n=t.nodes[unsigned(id)];if(n.leaf>=0)return 1;const auto a=self(self,n.left),z=self(self,n.right),size=a+z;
  if(id!=t.root&&size>=3&&size>=lo&&size<=hi&&size<=leaf_cap&&size<=node_cap/2+node_cap%2){REQUIRE366(out.count<64);out.rows[out.count++]={old::members(t,id),a,z,id};}return size;};
 REQUIRE366(visit(visit,t.root)==t.leaves);return out;}
struct history{uint64_t words[16][32]{};rs_locus_member_view views[16]{};uint64_t masks[16]{};unsigned count{};
 void add(uint64_t bits){REQUIRE366(count<16&&bits);auto& v=views[count];v.members=words[count];for(unsigned i=0;i<32;++i)if(bits&(uint64_t{1}<<i))words[count][v.count++]=i;masks[count++]=bits;}
 bool contains(uint64_t bits)const{for(unsigned i=0;i<count;++i)if(masks[i]==bits)return true;return false;}
};
struct draw{unsigned ordinal{64},remaining{},excluded{};uint64_t next{},draws{},bits{};};
inline draw choose(const roster& rows,const history& used,uint64_t seed){draw out{};unsigned admitted[64]{};
 for(unsigned i=0;i<rows.count;++i)if(!used.contains(rows.rows[i].bits))admitted[out.remaining++]=i;else ++out.excluded;
 b::random random{seed};if(out.remaining){out.ordinal=admitted[random.ordinal(out.remaining)];out.bits=rows.rows[out.ordinal].bits;}out.next=random.state;out.draws=random.draws;return out;}
inline rs_locus_trajectory_limits limits(uint64_t loci=8,uint64_t starts=10,uint64_t lo=3,uint64_t hi=3){auto x=prior::limits(loci,starts);x.domain=rs_locus_search_domain::whole_locus;x.whole.min_leaves=lo;x.whole.max_leaves=hi;x.whole.retain_per_locus=2;x.search.max_donors=16;x.search.local.kernel.work.max_work=1000000000;return x;}
inline void verify(const rs_fold& f,const b::tree& expected,const b::data& d){const auto got=old::read_tree(f);REQUIRE366(b::same_ordered(got,got.root,expected,expected.root));b::observations(f,expected,d);const auto truth=b::score(expected,d);memory_budget scratch{64*mib};error e{};rs_score_metrics r{};REQUIRE366(f.score({},r,e,&scratch)&&r.completed&&r.score==truth.total&&r.ua_score==truth.ua&&!scratch.current());}
}
