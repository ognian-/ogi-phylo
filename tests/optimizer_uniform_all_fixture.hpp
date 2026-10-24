#pragma once
// StarABCD is one cost0 physical tree; CAA ABC|D has three binary ABC
// completions of cost3 each. Full probabilities1/4 each; local1/2,1/6x3.
#include "uniform_minimum_fixture.hpp"
#include "weighted_radii_fixture.hpp"
namespace optimizer_uniform_all_test {
using namespace ogi_phylo;namespace fc=final_context_test;namespace mt=minimum_test;
enum class rule {minimum,local,uniform};
inline fc::model source(bool duplicate=false){fc::model m{};m.nodes=13;m.state[8][0]=1;for(unsigned i=0;i<4;++i)m.name[9+i]=uint8_t('a'+i);
  fc::add(m,0,2,0,-0.0f);fc::add(m,0,8,0,999);fc::add(m,1,9,0,-3.5f);fc::add(m,1,10,1,2);
  fc::add(m,2,9,0,3);fc::add(m,2,10,1,4);fc::add(m,2,11,2,5);fc::add(m,2,12,3,6);
  fc::add(m,3,9,0,7);fc::add(m,3,7,1,8);fc::add(m,4,9,0,9);fc::add(m,4,11,1,10);
  fc::add(m,5,1,0,11);fc::add(m,5,11,1,12);fc::add(m,6,4,0,17);fc::add(m,6,10,1,18);
  fc::add(m,7,10,0,19);fc::add(m,7,11,1,20);fc::add(m,8,3,0,13);fc::add(m,8,5,0,14);fc::add(m,8,6,0,15);fc::add(m,8,12,1,16);
  if(duplicate){m.nodes=14;fc::add(m,8,13,0,13);fc::add(m,13,9,0,7);fc::add(m,13,7,1,8);}return m;}
inline bool oracle(uint64_t id,rule mode,mt::tree& out,bool duplicate=false){const auto m=source(duplicate);out={};out.nodes[out.node_count++]=0;
  constexpr uint64_t prime=0x100000001b3ULL,step=0x9e3779b97f4a7c15ULL;uint64_t state=1979^mt::mix(id+step);out.signature=0xcbf29ce484222325ULL*prime;
  for(uint64_t at=0;at<out.node_count;++at){const auto n=out.nodes[at];for(unsigned clade=0;clade<4;++clade){uint64_t edges[4]{},weights[4]{},count{},examined{},total{};
    for(uint64_t e=0;e<m.edges;++e)if(m.arcs[e].parent==n&&m.arcs[e].clade==clade){++examined;if(mode==rule::minimum&&!n&&m.arcs[e].child!=2)continue;
      edges[count]=e;weights[count]=mode==rule::uniform&&m.arcs[e].child==8?(duplicate?4:3):1;total+=weights[count++];}
    if(!count)continue;++out.clades;out.examined+=examined;uint64_t pick{};if(count>1){++out.choice_groups;auto ticket=uniform_minimum_test::draw(state,total,out.draws);
      while(ticket>=weights[pick])ticket-=weights[pick++];}const auto edge=edges[pick];out.edges[out.edge_count++]=edge;out.nodes[out.node_count++]=m.arcs[edge].child;
    out.signature=(out.signature^edge)*prime;for(unsigned s=0;s<3;++s)out.cost+=m.state[n][s]!=m.state[m.arcs[edge].child][s];}}
  return out.node_count==(out.nodes[1]==2?6u:8u)&&out.edge_count+1==out.node_count;}
inline fc::model merged(rule mode){auto m=source();if(mode==rule::minimum)return m;m.nodes=14;
  // IDs3..6 uniform choose AC|b twice,a|BC,AC|b; local chooses
  // AC|b,star,star,AC|b. One new AAA ABC|D role shares descendants.
  fc::add(m,0,13,0,999);fc::add(m,13,6,0,15);fc::add(m,13,12,1,16);if(mode==rule::uniform)fc::add(m,13,3,0,13);return m;}
inline uint64_t form(const mt::tree& t){if(t.nodes[1]==2)return 0;for(uint64_t e=0;e<t.edge_count;++e){if(t.edges[e]>=18&&t.edges[e]<=20)return 1+t.edges[e]-18;if(t.edges[e]==22)return 4;}return mt::none;}
inline bool literals(){constexpr uint64_t ids[]{0,1,3,14},forms[]{1,0,3,2};for(unsigned i=0;i<4;++i){mt::tree t{};if(!oracle(ids[i],rule::uniform,t)||form(t)!=forms[i]||t.cost!=(i==1?0u:3u))return false;}
  mt::tree a{},b{},c{};return oracle(4,rule::uniform,a)&&oracle(4,rule::local,b)&&oracle(4,rule::minimum,c)&&form(a)==3&&!form(b)&&!form(c)&&a.draws==2&&b.draws==1&&!c.draws;}
} // namespace optimizer_uniform_all_test
