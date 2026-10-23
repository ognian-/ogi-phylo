#pragma once
// Canonical CURRENT truth: four all-A trees, not raw duplicate nodes that
// disappear in MERGE. Star ABCD has1 completion; ABC|D has3 distinct ABC splits.
// All genomes are AAA. Snapshot ordering compares child-partition sequences:
// AB, starABCD, a|BC, AC, AB|c, ABC|d, AC|b, BC, then leaves a/b/c/d.
// These are literal canonical IDs1..12; edges below are parent/clade/child sorted,
// rather than an assumption that MERGE preserves raw insertion IDs.
#include "uniform_minimum_fixture.hpp"
#include "weighted_refresh_fixture.hpp"
namespace optimizer_sampling_test {
using namespace ogi_phylo;namespace fc=final_context_test;namespace mt=minimum_test;
inline fc::model model(){fc::model m{};m.nodes=13;for(unsigned i=0;i<4;++i)m.name[9+i]=uint8_t('a'+i);
  fc::add(m,0,2,0,-0.0f);fc::add(m,0,6,0,999);fc::add(m,1,9,0,-3.5f);fc::add(m,1,10,1,2);
  fc::add(m,2,9,0,3);fc::add(m,2,10,1,4);fc::add(m,2,11,2,5);fc::add(m,2,12,3,6);
  fc::add(m,3,9,0,7);fc::add(m,3,8,1,8);fc::add(m,4,9,0,9);fc::add(m,4,11,1,10);
  fc::add(m,5,1,0,11);fc::add(m,5,11,1,12);fc::add(m,6,3,0,13);fc::add(m,6,5,0,14);fc::add(m,6,7,0,15);fc::add(m,6,12,1,16);
  fc::add(m,7,4,0,17);fc::add(m,7,10,1,18);fc::add(m,8,10,0,19);fc::add(m,8,11,1,20);return m;}
inline bool oracle(uint64_t id,bool full,mt::tree& out){const auto m=model();out={};out.nodes[out.node_count++]=0;
  constexpr uint64_t prime=0x100000001b3ULL,step=0x9e3779b97f4a7c15ULL;uint64_t state=1979^mt::mix(id+step);out.signature=(0xcbf29ce484222325ULL^0)*prime;
  for(uint64_t at=0;at<out.node_count;++at){const auto n=out.nodes[at];for(unsigned clade=0;clade<4;++clade){uint64_t edges[4]{},weights[4]{},count{},total{};
    for(uint64_t e=0;e<m.edges;++e)if(m.arcs[e].parent==n&&m.arcs[e].clade==clade){edges[count]=e;weights[count]=full&&m.arcs[e].child==6?3:1;total+=weights[count++];}
    if(!count)continue;++out.clades;out.examined+=count;uint64_t pick{};if(count>1){++out.choice_groups;auto ticket=uniform_minimum_test::draw(state,total,out.draws);
      while(ticket>=weights[pick])ticket-=weights[pick++];}const auto edge=edges[pick];out.edges[out.edge_count++]=edge;out.nodes[out.node_count++]=m.arcs[edge].child;out.signature=(out.signature^edge)*prime;}}
  return out.node_count==(out.nodes[1]==2?6u:8u)&&out.edge_count+1==out.node_count;}
inline bool literals(){mt::tree a{},b{},c{},d{};return oracle(3,true,a)&&oracle(4,true,b)&&oracle(4,false,c)&&oracle(9,true,d)&&
  a.nodes[1]==6&&b.nodes[1]==6&&c.nodes[1]==2&&d.nodes[1]==6&&a.draws==2&&b.draws==2&&c.draws==1&&d.draws==2;}
} // namespace optimizer_sampling_test
