#pragma once
#include <ogi_phylo/rs_part_family.hpp>
#include "../rs_part_family_fixture.hpp"
#include "../rs_part_partitions_fixture.hpp"
#include "u333_fault.hpp"
#include <stdio.h>
#include <stdlib.h>
namespace u333 {
using namespace ogi_phylo;
namespace f=rs_part_family_test;
namespace p=rs_part_partitions_test;
constexpr uint64_t mib=uint64_t{1}<<20,cap=64*mib,none=__UINT64_MAX__;
inline constexpr bool flags[]{false,true};
inline constexpr fault::kind fault_kinds[]{fault::kind::allocation,fault::kind::share};
inline const char* stage="setup";
[[noreturn]]inline void die(const char* s,int line){fprintf(stderr,"U333:%d %s stage=%s\n",line,s,stage);abort();}
#define U333_CHECK(x) do{if(!(x))::u333::die(#x,__LINE__);}while(false)
inline rs_part_family_limits limits(){rs_part_family_limits l{};l.kernel.work.max_work=1000000000;l.kernel.tile_classes=2;return l;}
inline rs_part_joint_limits search(){rs_part_joint_limits l{};l.kernel=limits().kernel;l.bnb=l.cache_right=true;return l;}
template<class T>inline void retire(T& v){v.~T();::new(static_cast<void*>(&v))T{};}
inline uint64_t members(const rs_fold& v,uint64_t n){auto it=v.begin_clade(n);uint64_t bits{},leaf{};while(v.next_clade(it,leaf)){U333_CHECK(leaf<64);bits|=uint64_t{1}<<leaf;}return bits;}
inline uint64_t cut(const rs_fold& v,uint64_t bits){uint64_t found=none;for(uint64_t n=0;n<v.node_count();++n)if(members(v,n)==bits){U333_CHECK(found==none);found=n;}U333_CHECK(found!=none);return found;}
inline void build(rs_fold& v,memory_budget& memory,const f::tree& t,const f::data& d,bool wire=false){memory_budget raw{cap};graph g{};error e{};rs_fold_metrics m{};U333_CHECK(f::fixture(g,{.memory=&raw},e,t,d,wire)&&v.initialize(g,{.memory=&memory,.force_hash_collisions=true},rs_normalization::input_order_left_comb,{},m,e));}
struct value {uint64_t total{},ua{};};
// Independently enumerate ALL 4^7 internal-state assignments of the complete
// eight-leaf tree. Leaf ambiguity is a set admission; the single reference
// edge is applied after finding every minimum root state. No native score,
// response, option order, context, or helper oracle enters this calculation.
inline value oracle(const f::tree& t,const f::data& d){value out{};for(unsigned s=0;s<d.sites;++s){uint64_t best=none;unsigned roots{};for(unsigned word=0;word<16384;++word){unsigned state[15]{};for(unsigned n=8;n<15;++n)state[n]=(word>>(2*(n-8)))&3;uint64_t cost{};for(unsigned n=0;n<15;++n){const auto& x=t.nodes[n];if(x.leaf>=0)cost+=!(d.masks[unsigned(x.leaf)][s]&(1u<<state[unsigned(x.parent)]));else if(x.parent>=0)cost+=state[n]!=state[unsigned(x.parent)];}const unsigned r=state[unsigned(t.root)];if(cost<best){best=cost;roots=1u<<r;}else if(cost==best)roots|=1u<<r;}const auto ua=uint64_t(!(roots&(1u<<d.reference[s])));out.total+=best+ua;out.ua+=ua;}return out;}
inline void topology(const rs_fold& v,uint64_t n,const f::tree& t,int wanted){const auto* actual=v.node(n);const auto& x=t.nodes[unsigned(wanted)];U333_CHECK(actual&&members(v,n)==f::members(t,wanted));if(x.leaf>=0){U333_CHECK(actual->logical_leaf==unsigned(x.leaf)&&!actual->partition_count);return;}U333_CHECK(actual->partition_count==1);const auto* part=v.partition(actual->partitions_begin);U333_CHECK(part&&part->slot_count==2);for(unsigned s=0;s<2;++s){const auto* slot=v.slot(part->slots_begin+s);U333_CHECK(slot&&slot->alternative_count==1);topology(v,v.alternative(slot->alternatives_begin),t,s?x.right:x.left);}}
inline void observations(const rs_fold& v,const f::data& d){error e{};U333_CHECK(v.observations().site_count()==d.sites&&v.observations().leaf_count()==8);const auto id=v.observations().reference_identity();U333_CHECK(id.size==strlen(d.identity)&&!memcmp(id.data,d.identity,id.size));const auto classes=p::weighted_classes(d);U333_CHECK(v.observations().class_count()==classes.count);for(unsigned leaf=0;leaf<8;++leaf)for(unsigned site=0;site<d.sites;++site){uint8_t mask{};U333_CHECK(v.mask(leaf,site+1,mask,e)&&mask==d.masks[leaf][site]&&v.observations().site_class(site+1)==classes.site_class[site]);}for(unsigned c=0;c<classes.count;++c){const auto* row=v.observations().class_info(c);U333_CHECK(row&&row->representative_site==classes.representative[c]+1&&row->weight==classes.weight[c]&&row->reference==d.reference[classes.representative[c]]);}}
inline void verify(const rs_fold& v,const f::tree& t,const f::data& d,value expected){topology(v,v.root(),t,t.root);observations(v,d);memory_budget q{cap};rs_score_metrics m{};error e{};U333_CHECK(v.score({},m,e,&q)&&m.completed&&m.score==expected.total&&m.ua_score==expected.ua&&!q.current());}
inline bool initialize(rs_part_family& family,const rs_fold& a,const rs_fold* const* sources,size_t n,bool part,memory_budget& m,memory_budget& q,rs_part_family_metrics& report,error& e,rs_part_family_limits l=limits()){return part?family.initialize_partitioned(a,cut(a,63),sources,n,m,q,l,report,e):family.initialize(a,cut(a,63),sources,n,m,q,l,report,e);}
inline rs_part_option_view option(const rs_part_family& family,unsigned p,unsigned s,unsigned c){rs_part_option_view v{};error e{};U333_CHECK(family.inspect_option(p,s,c,v,e)&&v.source);return v;}
inline void same_option(rs_part_option_view a,rs_part_option_view b){U333_CHECK(a.source==b.source&&a.node==b.node);}
inline uint64_t bank_request(uint64_t capacity){return capacity*sizeof(rs_fold)+alignof(rs_fold)-1+16;}
inline unsigned matching_requests(uint64_t bytes){unsigned count{};for(uint64_t n=1;n<=fault::calls();++n)count+=fault::request(n)==bytes;return count;}
inline void same(const rs_part_joint_selection& a,const rs_part_joint_selection& b){U333_CHECK(a.partition==b.partition&&a.choices[0]==b.choices[0]&&a.choices[1]==b.choices[1]&&a.partition_derivation==b.partition_derivation&&a.derivation==b.derivation&&a.score==b.score&&a.ua_score==b.ua_score&&a.completed==b.completed&&a.verified==b.verified);}
inline rs_part_joint_selection marker(){return {71,{73,79},83,89,97,101,false,true};}
}
