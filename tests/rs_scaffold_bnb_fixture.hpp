#pragma once
#include "rs_scaffold_fixture.hpp"

// Independent finite WHOLE-tree Fitch/class oracle. Prefix expectations come
// only from explicit completion sets of these16 whole trees; no production
// envelope, cached message, conditional DP or implementation layout is used.
namespace rs_scaffold_bnb_test {
using namespace ogi_phylo;namespace f=rs_scaffold_test;
constexpr uint64_t none=__UINT64_MAX__;
[[noreturn]]inline void failure(const char* text,int line){fprintf(stderr,"BnB whole oracle:%d %s\n",line,text);abort();}
#define BNB_WHOLE_CHECK(x) do{if(!(x))::rs_scaffold_bnb_test::failure(#x,__LINE__);}while(false)
struct whole{unsigned local[4]{},bits{};uint64_t cost[2]{},ua[2]{},total{},weighted_ua{};};
inline void site(const f::tree& tree,const f::data& data,unsigned column,uint64_t& total,uint64_t& ua){
  uint8_t masks[f::max_nodes]{};uint64_t changes{};
  for(unsigned id=0;id<tree.count;++id){const auto& node=tree.nodes[id];
    if(node.leaf>=0)masks[id]=data.masks[unsigned(node.leaf)][column];
    else{BNB_WHOLE_CHECK(node.left>=0&&node.right>=0&&unsigned(node.left)<id&&unsigned(node.right)<id);
      const auto both=uint8_t(masks[unsigned(node.left)]&masks[unsigned(node.right)]);
      masks[id]=both?both:uint8_t(masks[unsigned(node.left)]|masks[unsigned(node.right)]);changes+=!both;}
  }
  ua=uint64_t(!(masks[unsigned(tree.root)]&(1u<<data.reference[column])));total=changes+ua;
}
struct language {
  unsigned ports{4},radix{2};bool swapped{};whole rows[16]{};
  explicit language(bool reverse=false,bool coarse=false):ports{coarse?2u:4u},radix{coarse?4u:2u},swapped{reverse}{
    const auto data=f::observations();
    for(unsigned ordinal=0;ordinal<16;++ordinal){auto& row=rows[ordinal];unsigned rest=ordinal;
      for(unsigned i=ports;i;--i){row.local[i-1]=rest%radix;rest/=radix;}BNB_WHOLE_CHECK(!rest);
      for(unsigned p=0;p<ports;++p){if(coarse){row.bits|=(unsigned(swapped)^(row.local[p]/2))<<(2*p);
          row.bits|=(unsigned(swapped)^(row.local[p]%2))<<(2*p+1);}
        else row.bits|=(unsigned(swapped)^row.local[p])<<p;}
      const auto tree=f::display(row.bits);site(tree,data,0,row.cost[0],row.ua[0]);site(tree,data,2,row.cost[1],row.ua[1]);
      uint64_t repeated{},repeated_ua{};site(tree,data,1,repeated,repeated_ua);BNB_WHOLE_CHECK(repeated==row.cost[0]&&repeated_ua==row.ua[0]);
      row.total=2*row.cost[0]+row.cost[1];row.weighted_ua=2*row.ua[0]+row.ua[1];
      BNB_WHOLE_CHECK(row.total==(row.bits==0?13u:row.bits==15?14u:15u)&&row.weighted_ua==(row.bits==0?1u:row.bits==15?2u:3u));
    }
  }
};
inline unsigned population(unsigned bits){unsigned out{};for(unsigned i=0;i<16;++i)out+=bool(bits&(1u<<i));return out;}
inline unsigned first(unsigned bits){for(unsigned i=0;i<16;++i)if(bits&(1u<<i))return i;failure("nonempty whole-prefix completion set",__LINE__);}
struct event {
  uint64_t parent{none};unsigned depth{},part{},local{},partition{},left{},right{};
  unsigned descendants{},new_covered{},ordinal{},span{};
  uint64_t cost[2]{},lower{},upper{};bool leaf{},pruned{};
};
struct model {
  language domain;event events[32]{};unsigned count{},path[4]{},visited{1},covered{},root_covered{},selected{},fixed{},bounds{},pruned{},gains{},witnesses{};
  uint64_t upper{};bool completed{true},pending{};
  explicit model(bool reverse=false,bool coarse=false,uint64_t allowance=1):domain{reverse,coarse},upper{domain.rows[0].total}{
    for(unsigned choice=0;choice<domain.radix&&!pending;++choice){path[0]=choice;walk(1,none,allowance);}
    BNB_WHOLE_CHECK(completed==!pending&&!(visited&covered)&&population(visited|covered|root_covered)==16);
    if(!reverse)BNB_WHOLE_CHECK(!fixed&&!witnesses&&population(visited)==1&&population(covered)==15);
    else BNB_WHOLE_CHECK(fixed==(coarse?4u:2u)&&population(visited)==(coarse?5u:3u)&&population(covered)==(coarse?11u:13u)&&gains==1&&witnesses==unsigned(allowance!=0));
  }
  void walk(unsigned depth,uint64_t parent,uint64_t allowance){
    unsigned candidates{};for(unsigned i=0;i<16;++i){bool match=true;
      for(unsigned p=0;p<depth;++p)match=match&&domain.rows[i].local[p]==path[p];if(match)candidates|=1u<<i;}
    BNB_WHOLE_CHECK(candidates&&count<32);
    if(depth==domain.ports&&candidates==1)return; // Mandatory identity was executed once.
    const auto index=count++;auto& row=events[index];row.parent=parent;row.depth=depth;row.part=depth-1;row.local=path[depth-1];
    row.partition=domain.ports==4?row.local:0;row.left=domain.ports==2?row.local/2:0;row.right=domain.ports==2?row.local%2:0;
    row.descendants=candidates;row.ordinal=first(candidates);row.span=population(candidates);row.upper=upper;row.leaf=depth==domain.ports;
    row.cost[0]=row.cost[1]=none;for(unsigned i=0;i<16;++i)if(candidates&(1u<<i))for(unsigned c=0;c<2;++c)if(domain.rows[i].cost[c]<row.cost[c])row.cost[c]=domain.rows[i].cost[c];
    row.lower=2*row.cost[0]+row.cost[1];
    if(row.leaf){++fixed;visited|=candidates;
      if(row.lower<upper){++gains;if(witnesses==allowance){pending=true;completed=false;return;}
        ++witnesses;selected=row.ordinal;upper=row.lower;}
      return;
    }
    ++bounds;
    if(row.lower>=upper){row.pruned=true;++pruned;row.new_covered=candidates&~visited&~covered;
      BNB_WHOLE_CHECK(!(covered&candidates));covered|=row.new_covered;return;}
    for(unsigned choice=0;choice<domain.radix&&!pending;++choice){path[depth]=choice;walk(depth+1,index,allowance);}
  }
};
inline void parts(const rs_fold& carrier,rs_scaffold_part* out,bool coarse=false){
  const unsigned count=coarse?2:4;for(unsigned p=0;p<count;++p)out[p]={f::cut(carrier,(coarse?6:3)*p,coarse?6:3),0,0,0};
}
inline void trace(const rs_scaffold_trace& actual,const model& expected,bool complete=true){
  BNB_WHOLE_CHECK(actual.completed&&actual.parts.size()==expected.domain.ports&&actual.prefixes.size()<33);
  if(complete)BNB_WHOLE_CHECK(actual.prefixes.size()==expected.count);
  for(unsigned i=0;i<actual.prefixes.size();++i){const auto& row=actual.prefixes[i];BNB_WHOLE_CHECK(i<expected.count);const auto& want=expected.events[i];
    BNB_WHOLE_CHECK(row.parent==want.parent&&row.depth==want.depth&&row.part==want.part&&row.partition==want.partition&&row.left==want.left&&row.right==want.right&&
      row.upper_bound==want.upper&&row.leaf==want.leaf&&row.ordinal_available&&row.ordinal==want.ordinal&&row.derivations_available&&row.derivations==want.span);
    if(row.completed){BNB_WHOLE_CHECK(row.classes_completed==2&&row.lower_bound_available&&row.lower_bound==want.lower&&row.pruned==want.pruned);
      BNB_WHOLE_CHECK(row.covered_derivations==population(want.new_covered));if(row.pruned)BNB_WHOLE_CHECK(row.covered_count_available);}
    else BNB_WHOLE_CHECK(!row.lower_bound_available&&!row.pruned&&!row.covered_derivations);
  }
  for(unsigned p=0;p<expected.domain.ports;++p){const auto& row=actual.parts[p];const auto local=expected.domain.rows[expected.selected].local[p];
    BNB_WHOLE_CHECK(!row.requested.partition&&!row.requested.left&&!row.requested.right&&row.returned_partition==(expected.domain.ports==4?local:0)&&
      row.returned_left==(expected.domain.ports==2?local/2:0)&&row.returned_right==(expected.domain.ports==2?local%2:0));}
}
#undef BNB_WHOLE_CHECK
}
