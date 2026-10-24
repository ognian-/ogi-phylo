#pragma once
// Literal worlds AB|CD:0 records and AC|BD:3 records (only AC is CAA).
// Fresh Fitch is AAA throughout both trees. Canonical AB|CD precedes AC|BD.
#include "weighted_refresh_fixture.hpp"
namespace optimizer_source_test {
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;
inline fc::model source(){fc::model m{};m.nodes=11;m.state[5][0]=1;
  m.name[7]='a';m.name[8]='b';m.name[9]='c';m.name[10]='d';
  fc::add(m,0,1,0,-0.0f);fc::add(m,0,2,0,2);
  fc::add(m,1,3,0,3);fc::add(m,1,4,1,4);fc::add(m,2,5,0,-3.5f);fc::add(m,2,6,1,6);
  fc::add(m,3,7,0,7);fc::add(m,3,8,1,8);fc::add(m,4,9,0,9);fc::add(m,4,10,1,10);
  fc::add(m,5,7,0,11);fc::add(m,5,9,1,0.0f);fc::add(m,6,8,0,13);fc::add(m,6,10,1,14);return m;}
inline fc::model enriched(){auto m=source();m.nodes=12;
  fc::add(m,2,11,0,-3.5f);fc::add(m,11,7,0,11);fc::add(m,11,9,1,0.0f);return m;}
inline fc::model tree(bool crossed,bool fitch=false){fc::model m{};m.nodes=8;
  m.name[4]='a';m.name[5]=crossed?'c':'b';m.name[6]=crossed?'b':'c';m.name[7]='d';
  if(crossed&&!fitch)m.state[2][0]=1;
  fc::add(m,0,1,0,crossed?2:-0.0f);fc::add(m,1,2,0,crossed?-3.5f:3);fc::add(m,1,3,1,crossed?6:4);
  fc::add(m,2,4,0,crossed?11:7);fc::add(m,2,5,1,crossed?0.0f:8);fc::add(m,3,6,0,crossed?13:9);fc::add(m,3,7,1,crossed?14:10);return m;}
inline uint64_t mix(uint64_t x){x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
inline uint64_t first_raw(uint64_t id){constexpr uint64_t step=0x9e3779b97f4a7c15ULL;return mix((1979^mix(id+step))+step);}
inline bool literals(){return source().nodes==11&&source().edges==14&&enriched().nodes==12&&enriched().edges==17&&
  first_raw(0)==16443824047552897747ULL&&first_raw(1)==15071871524804306724ULL&&first_raw(0)%2==1&&first_raw(1)%2==0;}
} // namespace optimizer_source_test
