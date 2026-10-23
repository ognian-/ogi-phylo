#pragma once
// Native IDs come from immutable literal weighted paths, NEVER snapshot IDs,
// occurrence counts or a production selection. Payload truth remains sd::science.
#include "subdags_final_context_fixture.hpp"
namespace selected_dag_prepared_test {
using namespace ogi_phylo;namespace sf=subdags_test;namespace sd=subdag_test;namespace fc=final_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
inline uint64_t mutations(const sd::model& m){uint64_t n{};for(uint64_t e=0;e<m.edges;++e)
  for(unsigned p=0;p<3;++p)n+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];return n;}
struct charge{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
inline charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
inline bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
struct identity{
  uint64_t seed[11]{};const merge_node* nodes[11]{};
  bool capture(const merge_dag& owner){if(owner.node_count()!=11||owner.edge_count()!=12)return false;const auto m=sd::base();
    for(auto& n:seed)n=none;
    for(uint64_t a=0;a<m.edges;++a){uint64_t found=none;for(uint64_t e=0;e<owner.edge_count();++e)
        if(fc::bits(owner.edge_at(e).weight)==fc::bits(m.arcs[a].weight)){if(found!=none)return false;found=e;}
      if(found==none)return false;const auto& e=owner.edge_at(found);const auto bind=[&](uint64_t r,uint64_t n){if(seed[r]!=none&&seed[r]!=n)return false;seed[r]=n;return true;};
      if(!bind(m.arcs[a].parent,e.parent)||!bind(m.arcs[a].child,e.child))return false;}
    for(unsigned n=0;n<11;++n){if(seed[n]>=11)return false;for(unsigned k=0;k<n;++k)if(seed[n]==seed[k])return false;nodes[n]=&owner.node_at(seed[n]);}return true;
  }
  bool counts(const merge_dag& owner,bool late,uint64_t a,uint64_t b,float attachment=-0.0f)const{
    const auto m=late?sf::expected():sd::expected(attachment);if(owner.node_count()!=m.nodes||owner.edge_count()!=m.edges)return false;
    uint64_t ids[15]{},mapping[15]{};bool used[15]{},seen[64]{};for(unsigned n=0;n<11;++n){ids[n]=seed[n];if(&owner.node_at(seed[n])!=nodes[n])return false;}
    const auto child=[&](uint64_t parent,float weight,uint64_t& target){uint64_t result=none;for(uint64_t e=0;e<owner.edge_count();++e){const auto& x=owner.edge_at(e);
        if(x.parent==parent&&fc::bits(x.weight)==fc::bits(weight)){if(result!=none)return false;result=x.child;}}
      if(result==none)return false;target=result;return true;};
    if(late){uint64_t root=none;for(uint64_t e=0;e<owner.edge_count();++e){const auto& x=owner.edge_at(e);
        if(x.parent==seed[3]&&x.child!=seed[4]&&x.child!=seed[9]){if(root!=none)return false;root=x.child;}}
      if(root==none)return false;ids[12]=root;if(!child(root,19,ids[11])||!child(root,20,ids[13])||!child(root,22,ids[14]))return false;
    }else{uint64_t root=none;for(uint64_t e=0;e<owner.edge_count();++e){const auto& x=owner.edge_at(e);
        if(x.parent==seed[1]&&x.child!=seed[3]&&x.child!=seed[10]){if(root!=none)return false;root=x.child;}}
      if(root==none)return false;ids[11]=root;if(!child(root,17,ids[12])||!child(root,18,ids[13]))return false;}
    for(uint64_t r=0;r<m.nodes;++r){if(ids[r]>=m.nodes||used[ids[r]])return false;used[ids[r]]=true;mapping[ids[r]]=r;
      uint64_t count=1;if(late){if(r==6||r==8)count+=a+b;else if(r==7)count+=b;else if(r==11)count=a;else if(r>=12)count=b;}
      else if(r>=5&&r<=9)count+=a;else if(r>=11)count=a;
      if(owner.node_at(ids[r]).source_count!=count)return false;}
    for(uint64_t e=0;e<m.edges;++e){const auto& x=owner.edge_at(e);if(x.parent>=m.nodes||x.child>=m.nodes)return false;uint64_t r{};
      while(r<m.edges&&(seen[r]||m.arcs[r].parent!=mapping[x.parent]||m.arcs[r].child!=mapping[x.child]))++r;
      if(r==m.edges||fc::bits(x.weight)!=fc::bits(m.arcs[r].weight))return false;seen[r]=true;
      const uint64_t count=late?(r<12?1:(r<14||r==22?a:b)):(r<10?1:r<12?1+a:a);
      if(x.source_count!=count)return false;}
    return true;
  }
};
} // namespace selected_dag_prepared_test
