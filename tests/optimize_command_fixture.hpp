#pragma once
// Independent command expectations reuse literal topology/genotype oracles,
// never optimizer/trim outputs. Fixed positive pc1 and strict ceiling-1.
#include "optimizer_uniform_all_fixture.hpp"
#include "weighted_refresh_fixture.hpp"
namespace optimize_command_test {
using namespace ogi_phylo;namespace fc=final_context_test;namespace ac=all_collect_test;
namespace uf=optimizer_uniform_all_test;
constexpr const char* modes[]{"minimum","minimum_uniform","all_local","all_uniform"};
inline uf::rule rule(unsigned mode){return mode<2?uf::rule::minimum:mode==2?uf::rule::local:uf::rule::uniform;}
inline fc::model retain(const fc::model& original,const bool* keep){fc::model out{};uint64_t map[fc::node_cap]{};
  for(uint64_t n=0;n<original.nodes;++n)if(keep[n]){map[n]=out.nodes;out.name[out.nodes]=original.name[n];
    for(unsigned s=0;s<3;++s)out.state[out.nodes][s]=original.state[n][s];++out.nodes;}
  for(uint64_t e=0;e<original.edges;++e){const auto& a=original.arcs[e];if(keep[a.parent]&&keep[a.child])fc::add(out,map[a.parent],map[a.child],a.clade,a.weight);}return out;}
inline fc::model family(unsigned mode,bool trimmed){auto source=uf::merged(rule(mode));if(!trimmed)return source;
  bool keep[fc::node_cap]{};constexpr unsigned star[]{0,2,9,10,11,12};for(auto n:star)keep[n]=true;
  if(mode>=2){constexpr unsigned local[]{4,6,13};for(auto n:local)keep[n]=true;}
  if(mode==3){keep[3]=keep[7]=true;}return retain(source,keep);}
inline fc::model positive(bool trimmed){const auto p=weighted_refresh_test::complete();fc::model original{};original.nodes=25;
  for(uint64_t n=0;n<25;++n){original.name[n]=ac::roles[n].name;for(unsigned s=0;s<3;++s)original.state[n][s]=ac::roles[n].states[s];}
  for(uint64_t e=0;e<p.count;++e){const auto& a=p.edges[e];uint64_t clade{};for(auto part:ac::roles[a.parent].parts)if(part&&ac::less(part,ac::mask(a.child)))++clade;
    fc::add(original,a.parent,a.child,clade,a.weight);}
  bool keep[fc::node_cap]{};if(trimmed){constexpr unsigned best[]{0,1,2,5,7,8,9,14,15,16};for(auto n:best)keep[n]=true;}
  else for(unsigned n=0;n<25;++n)keep[n]=p.present[n];return retain(original,keep);}
inline bool literals(){return family(0,true).nodes==6&&family(0,true).edges==5&&family(2,true).nodes==9&&family(2,true).edges==12&&
  family(3,true).nodes==11&&family(3,true).edges==17&&positive(false).nodes==19&&positive(false).edges==31&&positive(true).nodes==10&&positive(true).edges==9;}
} // namespace optimize_command_test
