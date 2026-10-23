#pragma once
// Literal completions, not production DP/count-table output: root branches
// have1 and3 optimal edge-occurrence trees. Each full probability is1/4;
// old local probabilities are1/2,1/6,1/6,1/6.
#include "minimum_sampling_fixture.hpp"
namespace uniform_minimum_test {
using namespace ogi_phylo;namespace mt=minimum_test;
enum class variant{four,duplicate,records};
inline mt::model model(variant kind){if(kind==variant::records)return mt::trap();mt::model m{};m.nodes=9;m.name[6]='a';m.name[7]='b';m.name[8]='c';
  mt::add(m,0,1,0,-0.0f);mt::add(m,0,2,0,999);mt::add(m,1,6,0,1);mt::add(m,1,7,1,2);mt::add(m,1,8,2,3);
  mt::add(m,2,3,0,4);mt::add(m,2,4,0,5);mt::add(m,2,8,1,6);mt::add(m,3,6,0,7);mt::add(m,3,7,1,8);
  mt::add(m,4,6,0,9);mt::add(m,4,7,1,10);mt::add(m,2,5,0,-3.5f);mt::add(m,5,6,0,-0.0f);mt::add(m,5,7,1,11);
  if(kind==variant::duplicate){constexpr unsigned incoming[]{5,6,12},left[]{8,10,13},right[]{9,11,14};
    for(auto n:incoming)m.arcs[n].weight=-0.0f;for(auto n:left)m.arcs[n].weight=-3.5f;for(auto n:right)m.arcs[n].weight=2;}return m;}
inline bool emit(variant kind,graph& g,const load_options& options,error& e){if(!mt::emit(model(kind),g,options,e,kind==variant::records))return false;
  if(kind==variant::duplicate){constexpr unsigned nodes[]{3,4,5};for(auto n:nodes){g.strings[g.nodes[n].label.offset]='U';g.nodes[n].annotations_begin=0;}}return true;}
inline uint64_t completions(variant kind,uint64_t node){if(kind!=variant::records)return node==0?4:node==2?3:1;
  return node==2?0:node<2?2:1;}
inline uint64_t draw(uint64_t& state,uint64_t bound,uint64_t& draws){if(bound==1)return 0;
  constexpr uint64_t step=0x9e3779b97f4a7c15ULL;for(;;){state+=step;++draws;const auto raw=mt::mix(state);if(raw>=(uint64_t{0}-bound)%bound)return raw%bound;}}
inline bool oracle(const graph& source,const mt::worlds& worlds,variant kind,uint64_t id,bool full,mt::tree& out){
  constexpr uint64_t step=0x9e3779b97f4a7c15ULL,prime=0x100000001b3ULL;out={};out.nodes[out.node_count++]=source.root;
  out.signature=(0xcbf29ce484222325ULL^source.root)*prime;uint64_t state=1979^mt::mix(id+step);
  for(uint64_t head=0;head<out.node_count;++head){const auto& parent=source.nodes[out.nodes[head]];
    for(uint64_t begin=0;begin<parent.outgoing_count;){auto end=begin+1;const auto clade=source.edges[source.outgoing[parent.outgoing_begin+begin]].clade;
      while(end<parent.outgoing_count&&source.edges[source.outgoing[parent.outgoing_begin+end]].clade==clade)++end;
      uint64_t eligible[mt::edge_cap]{},weights[mt::edge_cap]{},count{},total{};
      for(auto at=begin;at<end;++at){const auto edge=source.outgoing[parent.outgoing_begin+at];if(!worlds.eligible(edge))continue;
        eligible[count]=edge;weights[count]=full?completions(kind,source.edges[edge].child):1;if(!weights[count])return false;total+=weights[count++];}
      if(!count)return false;++out.clades;out.examined+=end-begin;uint64_t pick{};
      // A sole eligible edge consumes0 draws even if its child has2/3 trees.
      if(count>1){++out.choice_groups;auto ticket=draw(state,total,out.draws);while(ticket>=weights[pick])ticket-=weights[pick++];}
      const auto edge=eligible[pick];out.edges[out.edge_count++]=edge;out.nodes[out.node_count++]=source.edges[edge].child;
      out.cost+=source.edges[edge].mutation_count;out.signature=(out.signature^edge)*prime;begin=end;}}
  return out.node_count<=mt::node_cap&&out.edge_count<=mt::edge_cap;}
inline uint64_t form(const mt::tree& tree){if(tree.edges[0]==0)return 0;
  for(uint64_t e=0;e<tree.edge_count;++e){if(tree.edges[e]==5)return 1;if(tree.edges[e]==6)return 2;if(tree.edges[e]==12)return 3;}return mt::none;}
inline bool literals(){constexpr uint64_t ids[]{0,1,3,14},full[]{1,0,3,2},local[]{1,0,3,0};
  for(unsigned i=0;i<4;++i){uint64_t state=1979^mt::mix(ids[i]+0x9e3779b97f4a7c15ULL),draws{};const auto first=draw(state,4,draws);
    const auto got=first?1+draw(state,3,draws):0;if(got!=full[i]||draws!=(got?2u:1u))return false;
    state=1979^mt::mix(ids[i]+0x9e3779b97f4a7c15ULL);draws=0;const auto old=draw(state,2,draws)?1+draw(state,3,draws):0;if(old!=local[i])return false;}
  return true;}
} // namespace uniform_minimum_test
