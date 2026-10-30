#pragma once
#include <stdlib.h>
#include "rs_context_fixture.hpp"

// Existing numeric cut/graft and complete internal-state oracle, retained here
// for new batch cases without changing the independently frozen direct tests.
namespace rs_spr_batch_test {
using namespace ogi_phylo;namespace cf=rs_context_test;namespace uf=rs_union_test;namespace ft=rs_fold_test;
constexpr uint64_t none=__UINT64_MAX__;
[[noreturn]] inline void failed(const char* text,int line){fprintf(stderr,"SPR batch oracle:%d %s\n",line,text);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct numeric {
  struct node {int parent{-1},left{-1},right{-1},leaf{-1};bool live{true};} nodes[16]{};
  unsigned count{},leaves{};int root{-1};
};
inline numeric authored_tree(const char* shape){uf::parsed_tree parsed{};CHECK(cf::parse_shape(shape,parsed));numeric out{};for(unsigned i=0;i<parsed.count;++i)if(parsed.nodes[i].leaf>=0)++out.leaves;out.count=out.leaves;
  const auto emit=[&](auto&& self,int id)->int{const auto& source=parsed.nodes[unsigned(id)];if(source.leaf>=0){CHECK(unsigned(source.leaf)<out.leaves);out.nodes[unsigned(source.leaf)].leaf=source.leaf;return source.leaf;}const auto left=self(self,source.left),right=self(self,source.right);CHECK(out.count<16);const auto next=int(out.count++);out.nodes[unsigned(next)].left=left;out.nodes[unsigned(next)].right=right;out.nodes[unsigned(left)].parent=next;out.nodes[unsigned(right)].parent=next;return next;};
  out.root=emit(emit,parsed.root);CHECK(out.count==2*out.leaves-1);return out;
}
inline uint64_t members(const numeric& tree,int id){const auto& n=tree.nodes[unsigned(id)];return n.leaf>=0?uint64_t{1}<<unsigned(n.leaf):members(tree,n.left)|members(tree,n.right);}
inline void live_subtree(numeric& tree,int id,bool live){auto& n=tree.nodes[unsigned(id)];n.live=live;if(n.leaf<0){live_subtree(tree,n.left,live);live_subtree(tree,n.right,live);}}
inline numeric residual(const numeric& source,unsigned cut,int& bridge){numeric out=source;const auto parent=source.nodes[cut].parent;CHECK(parent>=0);const auto& p=source.nodes[unsigned(parent)];bridge=p.left==int(cut)?p.right:p.left;CHECK(bridge>=0);const auto grand=p.parent;
  live_subtree(out,int(cut),false);out.nodes[unsigned(parent)].live=false;out.nodes[unsigned(bridge)].parent=grand;if(grand<0)out.root=bridge;else{auto& g=out.nodes[unsigned(grand)];if(g.left==parent)g.left=bridge;else {CHECK(g.right==parent);g.right=bridge;}}return out;
}
inline numeric graft(const numeric& source,const numeric& remaining,unsigned cut,unsigned target){numeric out=remaining;const auto inserted=source.nodes[cut].parent,above=remaining.nodes[target].parent;CHECK(inserted>=0&&remaining.nodes[target].live);live_subtree(out,int(cut),true);auto& node=out.nodes[unsigned(inserted)];node={above,int(cut),int(target),-1,true};out.nodes[cut].parent=inserted;out.nodes[target].parent=inserted;
  if(above<0)out.root=inserted;else{auto& p=out.nodes[unsigned(above)];if(p.left==int(target))p.left=inserted;else {CHECK(p.right==int(target));p.right=inserted;}}return out;
}
inline cf::objective full_assignments(const numeric& tree,const cf::domain& data){cf::objective out{};
  for(uint64_t site=0;site<data.sites;++site){uint64_t best=none;uint8_t roots{};const auto assignments=uint64_t{1}<<(2*(tree.count-tree.leaves));
    for(uint64_t code=0;code<assignments;++code){uint8_t state[16]{};for(unsigned id=tree.leaves;id<tree.count;++id)state[id]=uint8_t((code>>(2*(id-tree.leaves)))&3);uint64_t inside{};
      for(unsigned id=0;id<tree.count;++id){const auto& node=tree.nodes[id];CHECK(node.live);if(node.leaf>=0){if(node.parent<0)continue;inside+=!(data.masks[unsigned(node.leaf)][site]&(1u<<state[unsigned(node.parent)]));}else if(node.parent>=0)inside+=state[id]!=state[unsigned(node.parent)];}
      if(tree.leaves==1){best=0;roots=data.masks[0][site];break;}const auto root=state[unsigned(tree.root)];if(inside<best){best=inside;roots=uint8_t(1u<<root);}else if(inside==best)roots|=uint8_t(1u<<root);
    }const auto ua=uint64_t(!(roots&(1u<<data.reference[site])));out.total+=best+ua;out.ua+=ua;
  }return out;
}
inline void same_topology(const rs_fold& actual,const numeric& expected,bool exact_ids=false){CHECK(actual.node_count()==expected.count&&actual.metrics().logical_leaves==expected.leaves);for(unsigned id=0;id<expected.count;++id){const auto bits=members(expected,int(id));bool found=false;for(uint64_t n=0;n<actual.node_count();++n)if(ft::members(actual,n)==bits){found=true;if(exact_ids)CHECK(n==id);break;}CHECK(found);}CHECK(ft::members(actual,actual.root())==members(expected,expected.root));if(exact_ids)CHECK(actual.root()==unsigned(expected.root));}
struct optimum {numeric tree{};uint64_t baseline{},baseline_ua{},score{},ua{},cuts{},eligible_cuts{},moves{},stem_moves{},ancestor_moves{},residual_cells{},cut{none},target{none},ordinal{};};
inline optimum independent(const numeric& source,const cf::domain& data){optimum out{};out.tree=source;const auto base=full_assignments(source,data);out.baseline=out.score=base.total;out.baseline_ua=out.ua=base.ua;uint64_t ordinal{};
  for(unsigned cut=0;cut<source.count;++cut){if(int(cut)==source.root)continue;++out.cuts;int bridge{};const auto rest=residual(source,cut,bridge);bool eligible=false;for(unsigned target=0;target<source.count;++target){if(!rest.nodes[target].live||int(target)==bridge)continue;eligible=true;++ordinal;++out.moves;if(int(target)==rest.root)++out.stem_moves;for(auto ancestor=source.nodes[cut].parent;ancestor>=0;ancestor=source.nodes[unsigned(ancestor)].parent)if(ancestor==int(target)){++out.ancestor_moves;break;}const auto moved=graft(source,rest,cut,target);const auto value=full_assignments(moved,data);if(value.total<out.score){out.score=value.total;out.ua=value.ua;out.tree=moved;out.cut=cut;out.target=target;out.ordinal=ordinal;}}
    if(eligible){++out.eligible_cuts;for(unsigned id=0;id<rest.count;++id)out.residual_cells+=rest.nodes[id].live;}
  }return out;
}
inline uint64_t population(uint64_t value){uint64_t n{};while(value){value&=value-1;++n;}return n;}
inline uint64_t clade_volume(const numeric& tree){uint64_t n=tree.leaves;for(unsigned id=0;id<tree.count;++id)if(int(id)!=tree.root)n+=population(members(tree,int(id)));return n;}
inline uint64_t topology_bytes(const numeric& tree){return tree.count*sizeof(rs_fold_node)+(tree.count-tree.leaves)*sizeof(rs_fold_partition)+(tree.count-1)*(sizeof(rs_fold_slot)+sizeof(uint64_t));}
inline uint64_t class_count(const cf::domain& data,unsigned leaves){uint64_t representatives[8]{},count{};for(uint64_t site=0;site<data.sites;++site){bool found=false;for(uint64_t c=0;c<count;++c){bool same=data.reference[site]==data.reference[representatives[c]];for(unsigned leaf=0;leaf<leaves;++leaf)same=same&&data.masks[leaf][site]==data.masks[leaf][representatives[c]];if(same){found=true;break;}}if(!found)representatives[count++]=site;}return count;}

#undef CHECK
} // namespace rs_spr_batch_test
