#pragma once

// Original-owned HOST oracle.  This file uses public declarations only and
// deliberately computes tree sets and scores without a production RS kernel.
#include <ogi_phylo/rs_local_construction.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace original {

struct Node {
  ogi_phylo::node_kind kind{ogi_phylo::node_kind::inner};
  int64_t id{};
  std::vector<unsigned> children;
  std::vector<std::string> names;
  // A leaf's effective raw mask at every site.  All its logical names share
  // this observation row, but they remain independent terminal labels.
  std::vector<uint8_t> masks;
  // Encode a singleton name through the compatibility fallback, rather than
  // through the complete sample list.  This does not change its observations.
  bool fallback=false;
};

struct Tree {
  std::vector<Node> nodes;
  std::string reference;
  std::string reference_id;
  unsigned ua=0,root=1;
};

inline constexpr uint64_t no_parent=std::numeric_limits<uint64_t>::max();

struct Facts {
  std::vector<std::string> names;                // canonical full-name ranks
  std::vector<std::vector<uint8_t>> masks;       // one row per canonical rank
  std::vector<std::vector<uint64_t>> members;    // original child/name order
  std::vector<uint64_t> sets;                    // at most 63 logical names
  std::vector<uint64_t> parent;                  // original node indexes

  explicit Facts(const Tree&);
  uint64_t rank(const std::string&) const;
};

struct BNode {
  int rank=-1,left=-1,right=-1;
  uint64_t members{};
};

struct Binary {
  std::vector<BNode> nodes;
  int root=-1;
};

struct Score {
  uint64_t total{},ua{},assignments{};
};

namespace detail {

inline void require(bool condition,const char* message) {
  if(!condition) throw std::runtime_error(
      std::string("original tree oracle: ")+message);
}

inline bool byte_less(const std::string& a,const std::string& b) {
  return std::lexicographical_compare(a.begin(),a.end(),b.begin(),b.end(),
      [](char x,char y) {
        return static_cast<unsigned char>(x)<static_cast<unsigned char>(y);
      });
}

inline unsigned reference_state(char base) {
  switch(base) {
    case 'A':case 'a':return 0;
    case 'C':case 'c':return 1;
    case 'G':case 'g':return 2;
    case 'T':case 't':return 3;
    default:throw std::runtime_error("original tree oracle: non-ACGT reference");
  }
}

inline uint64_t cardinality(uint64_t bits) {
  uint64_t n=0;
  while(bits) {bits&=bits-1;++n;}
  return n;
}

inline std::vector<uint64_t> sorted_ranks(uint64_t bits) {
  std::vector<uint64_t> result;
  for(uint64_t rank=0;rank<63;++rank)
    if(bits&(uint64_t{1}<<rank)) result.push_back(rank);
  return result;
}

inline bool set_lex_less(uint64_t a,uint64_t b) {
  const auto left=sorted_ranks(a),right=sorted_ranks(b);
  return std::lexicographical_compare(
      left.begin(),left.end(),right.begin(),right.end());
}

inline bool ancestor(const Facts& facts,uint64_t above,uint64_t below) {
  for(uint64_t at=below;at!=no_parent;at=facts.parent[size_t(at)])
    if(at==above) return true;
  return false;
}

inline void check_shape(const Tree& tree,const Facts& facts) {
  require(tree.ua<tree.nodes.size()&&tree.root<tree.nodes.size(),
      "UA/root index outside fixture");
  require(facts.members.size()==tree.nodes.size()&&
      facts.sets.size()==tree.nodes.size()&&
      facts.parent.size()==tree.nodes.size(),"Facts/tree shape mismatch");
  require(!facts.names.empty()&&facts.names.size()<=63&&
      facts.masks.size()==facts.names.size(),"invalid canonical roster");
}

inline void add_checked(uint64_t& target,uint64_t value) {
  require(value<=std::numeric_limits<uint64_t>::max()-target,
      "host counter overflow");
  target+=value;
}

inline std::vector<uint8_t> pair_row(uint8_t a,uint8_t b,uint8_t c,uint8_t d) {
  return {a,a,b,b,c,c,d,d};
}

inline Tree fixture_base() {
  Tree tree;
  tree.reference="AACCGGTT";
  tree.reference_id=std::string("original\0rs",11);
  return tree;
}

} // namespace detail

inline uint64_t Facts::rank(const std::string& name) const {
  const auto found=std::lower_bound(
      names.begin(),names.end(),name,detail::byte_less);
  detail::require(found!=names.end()&&*found==name,
      "logical name is absent from canonical roster");
  return uint64_t(found-names.begin());
}

inline Facts::Facts(const Tree& tree) {
  using ogi_phylo::node_kind;
  detail::require(!tree.nodes.empty(),"empty fixture");
  detail::require(tree.ua<tree.nodes.size()&&tree.root<tree.nodes.size()&&
      tree.ua!=tree.root,"invalid UA/root indexes");
  detail::require(!tree.reference.empty(),"empty reference");
  for(char base:tree.reference) (void)detail::reference_state(base);
  detail::require(tree.nodes[tree.ua].kind==node_kind::ua,
      "designated UA has the wrong kind");
  detail::require(tree.nodes[tree.ua].children.size()==1&&
      tree.nodes[tree.ua].children[0]==tree.root,
      "UA does not have exactly the designated root child");

  const size_t count=tree.nodes.size();
  parent.assign(count,no_parent);
  members.resize(count);
  sets.assign(count,0);
  for(size_t index=0;index<count;++index) {
    const Node& node=tree.nodes[index];
    detail::require(node.kind==node_kind::ua||node.kind==node_kind::inner||
        node.kind==node_kind::leaf,"unknown original kind");
    detail::require(node.kind!=node_kind::ua||index==tree.ua,
        "multiple original UA nodes");
    if(node.kind==node_kind::leaf) {
      detail::require(node.children.empty(),"leaf has original children");
      detail::require(!node.names.empty(),"leaf has no effective logical name");
      detail::require(!node.fallback||node.names.size()==1,
          "compatibility fallback must denote one logical name");
      detail::require(node.masks.size()==tree.reference.size(),
          "leaf does not carry a complete effective mask row");
      for(uint8_t mask:node.masks)
        detail::require(mask>0&&mask<=15,"invalid terminal allele mask");
      for(const std::string& name:node.names) {
        detail::require(!name.empty(),"empty logical name");
        names.push_back(name);
      }
    } else {
      detail::require(!node.children.empty(),"nonterminal has no children");
      detail::require(node.names.empty(),"nonterminal has logical names");
    }
    for(unsigned child:node.children) {
      detail::require(child<count&&child!=tree.ua,
          "invalid child or incoming edge to UA");
      detail::require(parent[child]==no_parent,
          "original display is not a tree");
      parent[child]=uint64_t(index);
    }
  }
  detail::require(parent[tree.ua]==no_parent&&parent[tree.root]==tree.ua,
      "invalid original boundary ancestry");
  for(size_t index=0;index<count;++index)
    detail::require(index==tree.ua||parent[index]!=no_parent,
        "disconnected original node");

  std::sort(names.begin(),names.end(),detail::byte_less);
  detail::require(!names.empty()&&names.size()<=63,
      "fixture needs between one and 63 logical leaves");
  for(size_t i=1;i<names.size();++i)
    detail::require(names[i-1]!=names[i],"duplicate logical name");
  masks.resize(names.size());
  for(const Node& node:tree.nodes) if(node.kind==node_kind::leaf)
    for(const std::string& name:node.names) masks[size_t(rank(name))]=node.masks;

  std::vector<uint8_t> colour(count,0);
  std::function<void(unsigned)> visit=[&](unsigned index) {
    detail::require(colour[index]==0,"original cycle or shared descendant");
    colour[index]=1;
    const Node& node=tree.nodes[index];
    auto& ordered=members[index];
    if(node.kind==node_kind::leaf) {
      for(const std::string& name:node.names) ordered.push_back(rank(name));
    } else {
      for(unsigned child:node.children) {
        visit(child);
        ordered.insert(ordered.end(),members[child].begin(),members[child].end());
      }
    }
    uint64_t bits=0;
    for(uint64_t leaf:ordered) {
      const uint64_t bit=uint64_t{1}<<leaf;
      detail::require(!(bits&bit),"logical terminal occurs twice below a node");
      bits|=bit;
    }
    detail::require(bits!=0,"empty original descendant set");
    sets[index]=bits;
    colour[index]=2;
  };
  visit(tree.ua);
  for(uint8_t state:colour)
    detail::require(state==2,"original node is unreachable from UA");
  const uint64_t universe=(uint64_t{1}<<names.size())-1;
  detail::require(sets[tree.ua]==universe&&sets[tree.root]==universe,
      "original display does not cover the canonical universe");
}

// Set inclusion is the oracle here: no size-descending greedy carve is used.
// Every original node is considered, including condensed physical leaves.
inline std::vector<uint64_t> expected_parts(
    const Tree& tree,const Facts& facts,ogi_phylo::rs_chart_band band) {
  detail::check_shape(tree,facts);
  detail::require(band.min_leaves>0&&band.max_leaves>=band.min_leaves,
      "invalid authored size band");
  const uint64_t universe=facts.sets[tree.root];
  std::vector<uint64_t> eligible;
  for(size_t i=0;i<tree.nodes.size();++i) {
    const uint64_t set=facts.sets[i];
    const uint64_t size=detail::cardinality(set);
    if(i!=tree.ua&&set!=universe&&size>=band.min_leaves&&size<=band.max_leaves)
      eligible.push_back(uint64_t(i));
  }
  std::vector<uint64_t> selected;
  for(uint64_t node:eligible) {
    bool shadowed=false;
    const uint64_t set=facts.sets[size_t(node)];
    for(uint64_t other:eligible) if(other!=node) {
      const uint64_t larger=facts.sets[size_t(other)];
      if(set!=larger&&(set&larger)==set) {
        detail::require(detail::ancestor(facts,other,node),
            "strict containing clade is not an ancestor");
        shadowed=true;
      } else if(set==larger&&detail::ancestor(facts,other,node)) {
        shadowed=true; // the highest original equal-member unary wins
      }
    }
    if(!shadowed) selected.push_back(node);
  }
  std::sort(selected.begin(),selected.end(),[&](uint64_t a,uint64_t b) {
    const uint64_t left=facts.sets[size_t(a)],right=facts.sets[size_t(b)];
    const uint64_t nl=detail::cardinality(left),nr=detail::cardinality(right);
    return nl!=nr?nl>nr:detail::set_lex_less(left,right);
  });
  uint64_t covered=0;
  for(uint64_t node:selected) {
    detail::require(!(covered&facts.sets[size_t(node)]),
        "maximal original parts are not disjoint");
    covered|=facts.sets[size_t(node)];
  }
  return selected;
}

// Lexical normalization compares complete sorted logical-rank sets; input
// normalization keeps original child/name order.  The resulting binary nodes
// are independently authored, with no reliance on production form ordinals.
// The strict explicit_binary case models an already-binary display: it rejects
// original unaries, multifurcations and condensed leaves, and keeps its order.
inline Binary expected_binary(const Tree& tree,const Facts& facts,
    ogi_phylo::rs_normalization policy) {
  using ogi_phylo::node_kind;
  using ogi_phylo::rs_normalization;
  detail::check_shape(tree,facts);
  const bool lexical=policy==rs_normalization::lexical_left_comb;
  const bool strict=policy==rs_normalization::explicit_binary;
  detail::require(lexical||strict||policy==rs_normalization::input_order_left_comb,
      "unknown normalization policy");
  Binary result;
  auto terminal=[&](uint64_t rank) {
    detail::require(rank<facts.names.size(),"terminal rank out of range");
    const int index=int(result.nodes.size());
    result.nodes.push_back(BNode{int(rank),-1,-1,uint64_t{1}<<rank});
    return index;
  };
  auto join=[&](int left,int right) {
    const uint64_t a=result.nodes[size_t(left)].members;
    const uint64_t b=result.nodes[size_t(right)].members;
    detail::require(!(a&b),"normalized children overlap");
    const int index=int(result.nodes.size());
    result.nodes.push_back(BNode{-1,left,right,a|b});
    return index;
  };
  std::function<int(unsigned)> build=[&](unsigned index) {
    const Node& node=tree.nodes[index];
    std::vector<int> children;
    if(node.kind==node_kind::leaf) {
      detail::require(!strict||node.names.size()==1,
          "explicit_binary rejects condensed terminals");
      for(uint64_t rank:facts.members[index]) children.push_back(terminal(rank));
    } else {
      detail::require(node.kind==node_kind::inner,"UA entered free normalization");
      detail::require(!strict||node.children.size()==2,
          "explicit_binary rejects unary or multiway original nodes");
      for(unsigned child:node.children) children.push_back(build(child));
    }
    detail::require(!children.empty(),"empty normalized child list");
    if(lexical) std::sort(children.begin(),children.end(),[&](int a,int b) {
      return detail::set_lex_less(result.nodes[size_t(a)].members,
          result.nodes[size_t(b)].members);
    });
    // Returning the sole child contracts every free original unary, including
    // an original real display root.  UA never enters this recursion.
    int root=children[0];
    for(size_t i=1;i<children.size();++i) root=join(root,children[i]);
    detail::require(result.nodes[size_t(root)].members==facts.sets[index],
        "normalization changed an original exact member set");
    return root;
  };
  result.root=build(tree.root);
  detail::require(result.nodes[size_t(result.root)].members==facts.sets[tree.root],
      "normalized root lost logical members");
  return result;
}

// Enumerate every four-state assignment to the free binary inner nodes.
// Ambiguous terminal states are independent and have just one incident edge,
// so that edge is minimized analytically after fixing its parent state.  No
// Fitch reduction, Sankoff recurrence or production scoring API is called.
// assignments counts actual full inner assignments over all original sites.
inline Score exhaustive_score(
    const Binary& binary,const Tree& tree,const Facts& facts) {
  detail::check_shape(tree,facts);
  detail::require(binary.root>=0&&size_t(binary.root)<binary.nodes.size(),
      "invalid binary root");
  const size_t count=binary.nodes.size();
  std::vector<uint8_t> colour(count,0);
  std::vector<int> free_nodes;
  std::function<uint64_t(int)> check=[&](int index) -> uint64_t {
    detail::require(index>=0&&size_t(index)<count,"binary child out of range");
    detail::require(colour[size_t(index)]==0,"binary cycle or shared child");
    colour[size_t(index)]=1;
    const BNode& node=binary.nodes[size_t(index)];
    uint64_t expected=0;
    if(node.rank>=0) {
      detail::require(size_t(node.rank)<facts.names.size()&&
          node.left==-1&&node.right==-1,"invalid binary terminal");
      expected=uint64_t{1}<<unsigned(node.rank);
    } else {
      detail::require(node.rank==-1,"invalid free-node rank");
      free_nodes.push_back(index);
      const uint64_t left=check(node.left),right=check(node.right);
      detail::require(!(left&right),"binary terminal used more than once");
      expected=left|right;
    }
    detail::require(node.members==expected,"binary member annotation mismatch");
    colour[size_t(index)]=2;
    return expected;
  };
  const uint64_t universe=check(binary.root);
  detail::require(universe==facts.sets[tree.root],
      "binary score domain differs from original universe");
  for(uint8_t state:colour)
    detail::require(state==2,"unreachable binary record");
  detail::require(free_nodes.size()<=8,
      "exhaustive oracle is capped at eight free inner nodes");
  for(const auto& row:facts.masks) {
    detail::require(row.size()==tree.reference.size(),"canonical mask-row length");
    for(uint8_t mask:row)
      detail::require(mask>0&&mask<=15,"invalid canonical terminal mask");
  }

  const uint64_t variants=uint64_t{1}<<(2*free_nodes.size());
  std::vector<unsigned> state(count,0);
  Score result;
  for(size_t site=0;site<tree.reference.size();++site) {
    const unsigned reference=detail::reference_state(tree.reference[site]);
    uint64_t minimum=std::numeric_limits<uint64_t>::max();
    uint64_t minimum_whole=std::numeric_limits<uint64_t>::max();
    uint8_t root_argmin=0;
    const BNode& root=binary.nodes[size_t(binary.root)];
    if(root.rank>=0) {
      minimum=0;
      root_argmin=facts.masks[size_t(root.rank)][site];
      minimum_whole=(root_argmin&(uint8_t{1}<<reference))?0:1;
      detail::add_checked(result.assignments,1); // the empty inner assignment
    } else {
      for(uint64_t assignment=0;assignment<variants;++assignment) {
        uint64_t digits=assignment;
        for(int inner:free_nodes) {
          state[size_t(inner)]=unsigned(digits&3);
          digits>>=2;
        }
        uint64_t cost=0;
        for(int inner:free_nodes) {
          const BNode& node=binary.nodes[size_t(inner)];
          const unsigned parent_state=state[size_t(inner)];
          const int children[2]={node.left,node.right};
          for(int child:children) {
            const BNode& below=binary.nodes[size_t(child)];
            if(below.rank>=0) {
              const uint8_t mask=facts.masks[size_t(below.rank)][site];
              cost+=uint64_t((mask&(uint8_t{1}<<parent_state))==0);
            } else cost+=uint64_t(parent_state!=state[size_t(child)]);
          }
        }
        const uint64_t whole=cost+
            uint64_t(state[size_t(binary.root)]!=reference);
        if(whole<minimum_whole) minimum_whole=whole;
        const uint8_t root_bit=uint8_t(uint8_t{1}<<state[size_t(binary.root)]);
        if(cost<minimum) {minimum=cost;root_argmin=root_bit;}
        else if(cost==minimum) root_argmin=uint8_t(root_argmin|root_bit);
      }
      detail::add_checked(result.assignments,variants);
    }
    detail::require(root_argmin!=0,"inside enumeration produced no root state");
    const uint64_t ua=(root_argmin&(uint8_t{1}<<reference))?0:1;
    detail::require(minimum_whole==minimum+ua,
        "whole enumeration disagrees with inside/UA decomposition");
    detail::add_checked(result.ua,ua);
    detail::add_checked(result.total,minimum_whole);
  }
  return result;
}

// Nine logical leaves from seven physical leaves.  Original root children are
// B(4), frozen nu, A(3), frozen gamma.  A is a transparent unary above a
// three-way original clade.  B contains a three-name condensed source leaf.
// Child order, sample-list order, source IDs and table indexes are independent.
inline Tree alias_tree() {
  using ogi_phylo::node_kind;
  Tree tree=detail::fixture_base();
  tree.ua=5;tree.root=3;
  tree.nodes={
    {node_kind::leaf,4701,{}, {"nu"},detail::pair_row(15,1,8,3),true},
    {node_kind::leaf,82,{}, {"alpha"},detail::pair_row(1,3,4,8),false},
    {node_kind::inner,901,{9,1,10},{},{},false},
    {node_kind::inner,42007,{8,0,7,4},{},{},false},
    {node_kind::leaf,665,{}, {"gamma"},detail::pair_row(4,3,5,8),false},
    {node_kind::ua,99173,{3},{},{},false},
    {node_kind::leaf,21,{}, {"delta"},detail::pair_row(1,2,15,4),false},
    {node_kind::inner,300001,{2},{},{},false},
    {node_kind::inner,605,{11,6},{},{},false},
    {node_kind::leaf,2048,{}, {"rho"},detail::pair_row(2,2,5,8),false},
    {node_kind::leaf,133,{}, {"kite"},detail::pair_row(3,4,4,15),false},
    {node_kind::leaf,998,{}, {"theta","beta","omega"},
        detail::pair_row(8,5,2,1),false}
  };
  return tree;
}

// Six logical leaves.  For band [2,3], the maximal proper originals are
// P={amber,cedar,zulu} (node 3), Q={birch,delta} (node 6); moss stays frozen.
// The smaller original {amber,zulu} is eligible but not inclusion-maximal.
inline Tree small_tree() {
  using ogi_phylo::node_kind;
  Tree tree=detail::fixture_base();
  tree.ua=8;tree.root=2;
  tree.nodes={
    {node_kind::leaf,501,{}, {"zulu"},detail::pair_row(1,2,4,8),false},
    {node_kind::inner,7031,{0,7},{},{},false},
    {node_kind::inner,97,{6,4,3},{},{},false},
    {node_kind::inner,23001,{5,1},{},{},false},
    {node_kind::leaf,1019,{}, {"moss"},detail::pair_row(15,2,8,5),true},
    {node_kind::leaf,66,{}, {"cedar"},detail::pair_row(3,4,15,2),false},
    {node_kind::inner,4109,{9,10},{},{},false},
    {node_kind::leaf,905,{}, {"amber"},detail::pair_row(2,3,5,1),false},
    {node_kind::ua,81203,{2},{},{},false},
    {node_kind::leaf,740,{}, {"delta"},detail::pair_row(8,1,5,4),false},
    {node_kind::leaf,3007,{}, {"birch"},detail::pair_row(4,15,1,3),false}
  };
  return tree;
}

// A naturally binary five-terminal original: no condensed leaves or unaries.
inline Tree binary_tree() {
  using ogi_phylo::node_kind;
  Tree tree=detail::fixture_base();
  tree.ua=3;tree.root=6;
  tree.nodes={
    {node_kind::inner,4007,{8,2},{},{},false},
    {node_kind::leaf,31,{}, {"oak"},detail::pair_row(8,5,2,1),false},
    {node_kind::leaf,602,{}, {"ash"},detail::pair_row(1,3,4,8),false},
    {node_kind::ua,2107,{6},{},{},false},
    {node_kind::inner,8003,{7,5},{},{},false},
    {node_kind::inner,50021,{1,9},{},{},false},
    {node_kind::inner,991,{4,0},{},{},false},
    {node_kind::leaf,14,{}, {"elm"},detail::pair_row(3,4,15,2),false},
    {node_kind::leaf,7009,{}, {"kiwi"},detail::pair_row(2,2,5,8),false},
    {node_kind::leaf,123,{}, {"beech"},detail::pair_row(15,1,8,3),true}
  };
  return tree;
}

// The free real root contracts to its only terminal.  Neither original node
// is a proper member subset, even when a size band includes one logical leaf.
inline Tree singleton_tree() {
  using ogi_phylo::node_kind;
  Tree tree=detail::fixture_base();
  tree.ua=2;tree.root=0;
  tree.nodes={
    {node_kind::inner,617,{1},{},{},false},
    {node_kind::leaf,9919,{}, {"one"},detail::pair_row(3,5,15,8),true},
    {node_kind::ua,43001,{0},{},{},false}
  };
  return tree;
}

} // namespace original
