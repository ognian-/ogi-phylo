#include "rs_local_scaffold_spr_internal.hpp"
#include "rs_spr_internal.hpp"

namespace ogi_phylo::rs_local_scaffold_detail {
namespace {
using rs_context_detail::meter;
template<class T> bool put(buffer<T>& out,const T& value,memory_budget& memory,meter& work) noexcept {
  if(!work.take()||!out.push(value,work.err))return false;
  memory.note_copy(sizeof(T));return true;
}
bool traversal(ogi::span<const node> tree,uint64_t atoms,uint64_t root,
    buffer<uint64_t>& order,buffer<uint64_t>& enter,buffer<uint64_t>& leave,
    buffer<uint64_t>& atom_leaf,buffer<uint64_t>& leaf_count,memory_budget& memory,meter& work) noexcept {
  uint64_t extent{};
  if(atoms<2||!checked_mul(atoms,2,extent)||!extent||extent-1!=tree.size()||
     !tree.data||root>=tree.size()||tree[root].parent!=none||atoms>__SIZE_MAX__)
    return fail(work.err,errc::invalid_graph,atoms,"scaffold SPR needs exact rooted binary atom geometry");
  order.clear();buffer<uint64_t> pending{memory,true};buffer<uint8_t> seen{memory,true};
  if(!work.take()||!order.reserve(tree.size(),work.err)||!pending.reserve(tree.size(),work.err)||
     !enter.resize(tree.size(),work.err)||!leave.resize(tree.size(),work.err)||
     !leaf_count.resize(tree.size(),work.err)||!atom_leaf.resize(size_t(atoms),work.err)||
     !seen.resize(tree.size(),work.err))return false;
  for(size_t at=0;at<tree.size();++at){
    if(!work.take())return false;
    seen[at]=0;memory.note_copy(sizeof(uint8_t));
  }
  for(size_t at=0;at<size_t(atoms);++at){
    if(!work.take())return false;
    atom_leaf[at]=none;memory.note_copy(sizeof(uint64_t));
  }
  if(!put(pending,root,memory,work))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();
    if(id>=tree.size()||seen[size_t(id)])return fail(work.err,errc::invalid_graph,id,"scaffold SPR repeats or escapes a node");
    if(!work.take(2))return false;
    seen[size_t(id)]=1;enter[size_t(id)]=order.size();memory.note_copy(sizeof(uint8_t)+sizeof(uint64_t));
    if(!put(order,id,memory,work))return false;
    const auto& row=tree[size_t(id)];
    if(row.atom!=none){
      if(row.atom>=atoms||row.left!=none||row.right!=none||atom_leaf[size_t(row.atom)]!=none)
        return fail(work.err,errc::invalid_graph,id,"scaffold SPR atom ownership is invalid");
      if(!work.take())return false;
      atom_leaf[size_t(row.atom)]=id;memory.note_copy(sizeof(uint64_t));
    }else{
      if(row.left>=tree.size()||row.right>=tree.size()||row.left==row.right||
         tree[size_t(row.left)].parent!=id||tree[size_t(row.right)].parent!=id)
        return fail(work.err,errc::invalid_graph,id,"scaffold SPR binary ownership is invalid");
      if(!put(pending,row.right,memory,work)||!put(pending,row.left,memory,work))return false;
    }
  }
  if(order.size()!=tree.size())return fail(work.err,errc::invalid_graph,order.size(),"scaffold SPR nodes are unreachable");
  for(size_t at=order.size();at-- >0;){
    if(!work.take(2))return false;
    const auto id=order[at];const auto& row=tree[size_t(id)];
    if(row.atom!=none){leave[size_t(id)]=enter[size_t(id)]+1;leaf_count[size_t(id)]=1;}
    else{
      const auto a=leave[size_t(row.left)],b=leave[size_t(row.right)];leave[size_t(id)]=a>b?a:b;
      if(!checked_add(leaf_count[size_t(row.left)],leaf_count[size_t(row.right)],leaf_count[size_t(id)]))
        return fail(work.err,errc::overflow,id,"scaffold SPR leaf count overflows");
    }
    memory.note_copy(2*sizeof(uint64_t));
  }
  for(const auto id:atom_leaf){
    if(!work.take())return false;
    if(id==none)return fail(work.err,errc::invalid_graph,0,"scaffold SPR omits an atom");
  }
  return work.take(0);
}
bool contains(const buffer<uint64_t>& enter,const buffer<uint64_t>& leave,uint64_t root,uint64_t id) noexcept {
  return enter[size_t(root)]<=enter[size_t(id)]&&enter[size_t(id)]<leave[size_t(root)];
}
}

bool spr_geometry::initialize(ogi::span<const node> tree,uint64_t atoms,ogi::span<const uint64_t> groups,
    uint64_t group_count,uint64_t group_words,meter& work) noexcept {
  tree_={};const auto words=atoms/64+uint64_t(atoms%64!=0);uint64_t cells{};
  if((group_words!=words&&(group_count||group_words))||group_count>tree.size()||
     !checked_mul(group_count,group_words,cells)||cells!=groups.size()||(cells&&!groups.data))
    return fail(work.err,errc::invalid_graph,group_count,"scaffold SPR protected group dimensions differ");
  if(!traversal(tree,atoms,0,order,enter,leave,atom_leaf,leaf_count,memory,work))return false;
  buffer<uint8_t> marked{memory,true};
  if(!work.take()||!marked.resize(tree.size(),work.err)||!protected_ancestor.resize(tree.size(),work.err))return false;
  for(size_t at=0;at<tree.size();++at){
    if(!work.take())return false;
    marked[at]=0;memory.note_copy(sizeof(uint8_t));
  }
  for(uint64_t group=0;group<group_count;++group){
    uint64_t count{},first=none,last{},anchor=none;
    for(uint64_t word=0;word<group_words;++word){
      if(!work.take())return false;
      const auto bits=groups[size_t(group*group_words+word)];
      if(word+1==group_words&&atoms%64&&(bits>>(atoms%64)))
        return fail(work.err,errc::invalid_graph,group,"scaffold SPR protected group has out-of-cover atoms");
      for(unsigned bit=0;bit<64;++bit){
        if(!work.take())return false;
        if(!(bits&(uint64_t{1}<<bit)))continue;
        const auto atom=word*64+bit;if(atom>=atoms)return fail(work.err,errc::invalid_graph,atom,"scaffold SPR group atom escapes cover");
        const auto leaf=atom_leaf[size_t(atom)],at=enter[size_t(leaf)];
        if(at<first){first=at;anchor=leaf;}
        if(at>last)last=at;
        ++count;
      }
    }
    if(!count)return fail(work.err,errc::invalid_graph,group,"scaffold SPR protected group is empty");
    while(anchor!=none&&leave[size_t(anchor)]<=last){
      if(!work.take())return false;
      anchor=tree[size_t(anchor)].parent;
    }
    // All listed atom leaves lie between FIRST and LAST. Their least enclosing
    // clade is exact iff it contains exactly COUNT leaves; no hash is authority.
    if(anchor==none||enter[size_t(anchor)]>first||leave[size_t(anchor)]<=last||leaf_count[size_t(anchor)]!=count)
      return fail(work.err,errc::invalid_graph,group,"scaffold SPR loses an exact protected atom group");
    if(!work.take())return false;
    marked[size_t(anchor)]=1;memory.note_copy(sizeof(uint8_t));
  }
  for(const auto id:order){
    if(!work.take())return false;
    const auto parent=tree[size_t(id)].parent;
    protected_ancestor[size_t(id)]=parent==none?none:(marked[size_t(parent)]?parent:protected_ancestor[size_t(parent)]);
    memory.note_copy(sizeof(uint64_t));
  }
  if(!work.take(0))return false;
  tree_=tree;return true;
}

bool spr_geometry::legal(uint64_t cut,uint64_t target) const noexcept {
  if(!tree_.data||!cut||cut>=tree_.size()||target>=tree_.size())return false;
  const auto parent=tree_[size_t(cut)].parent;if(parent>=tree_.size())return false;
  const auto& p=tree_[size_t(parent)];const auto sibling=p.left==cut?p.right:p.left;
  if(target==parent||target==sibling||contains(enter,leave,cut,target))return false;
  return rs_spr_detail::preserves_clades(protected_ancestor[size_t(cut)],protected_ancestor[size_t(target)],
      cut,target,enter.data(),leave.data());
}

bool capture_spr_groups(ogi::span<const node> tree,ogi::span<const uint8_t> tags,uint64_t atoms,
    buffer<uint64_t>& out,uint64_t& group_count,memory_budget& owner,memory_budget& scratch,meter& work) noexcept {
  group_count=0;if(!out.empty()||tags.size()!=tree.size()||(tags.size()&&!tags.data))
    return fail(work.err,errc::invalid_graph,0,"scaffold SPR group capture needs fresh exact tags");
  spr_geometry geometry{scratch};if(!geometry.initialize(tree,atoms,{},0,0,work))return false;
  const auto words=atoms/64+uint64_t(atoms%64!=0);buffer<uint64_t> bits{scratch,true};
  if(words>__SIZE_MAX__||!work.take()||!bits.resize(size_t(words),work.err))return false;
  for(size_t id=0;id<tree.size();++id){
    if(!work.take())return false;
    if(!tags[id])continue;
    for(size_t word=0;word<bits.size();++word){
      if(!work.take())return false;
      bits[word]=0;scratch.note_copy(sizeof(uint64_t));
    }
    for(auto at=geometry.enter[id];at<geometry.leave[id];++at){
      if(!work.take())return false;
      const auto& row=tree[size_t(geometry.order[size_t(at)])];if(row.atom==none)continue;
      if(!work.take())return false;
      bits[size_t(row.atom/64)]|=uint64_t{1}<<(row.atom%64);scratch.note_copy(sizeof(uint64_t));
    }
    for(const auto word:bits)if(!put(out,word,owner,work))return false;
    if(!work.take()||!checked_add(group_count,1,group_count))
      return work.err.code!=errc::none?false:fail(work.err,errc::overflow,id,"scaffold SPR group count overflows");
  }
  return work.take(0);
}

bool spr_candidate(ogi::span<const node> tree,spr_pair pair,ogi::span<const uint64_t> atom_minimum,
    buffer<node>& out,memory_budget& scratch,meter& work) noexcept {
  spr_geometry geometry{scratch};
  if(!geometry.initialize(tree,atom_minimum.size(),{},0,0,work))return false;
  const bool identity=pair.cut==none&&pair.target==none;
  if(!identity&&!geometry.legal(pair.cut,pair.target))return fail(work.err,errc::invalid_graph,pair.cut,"scaffold SPR pair is not a proper residual graft");
  if(!atom_minimum.data)return fail(work.err,errc::invalid_graph,0,"scaffold SPR real atom minima are unavailable");
  buffer<node> changed{scratch,true};buffer<uint64_t> queue{scratch,true},mapping{scratch,true},minimum{scratch,true};
  if(!work.take()||!changed.reserve(tree.size(),work.err))return false;
  for(const auto& row:tree)if(!put(changed,row,scratch,work))return false;
  uint64_t root{};
  if(!identity){
    const auto cut=pair.cut,target=pair.target,parent=changed[size_t(cut)].parent;
    auto& p=changed[size_t(parent)];const auto bridge=p.left==cut?p.right:p.left,grand=p.parent;
    if(!work.take(2))return false;
    if(grand==none){root=bridge;changed[size_t(bridge)].parent=none;}
    else{
      auto& g=changed[size_t(grand)];
      if(g.left==parent)g.left=bridge;
      else if(g.right==parent)g.right=bridge;
      else return fail(work.err,errc::invalid_graph,parent,"scaffold SPR suppressed parent is detached");
      changed[size_t(bridge)].parent=grand;
    }
    scratch.note_copy(2*sizeof(uint64_t));
    const auto target_parent=changed[size_t(target)].parent;
    if(!work.take(6))return false;
    if(target_parent==none)root=parent;
    else{
      auto& t=changed[size_t(target_parent)];
      if(t.left==target)t.left=parent;
      else if(t.right==target)t.right=parent;
      else return fail(work.err,errc::invalid_graph,target,"scaffold SPR target is detached");
    }
    p.parent=target_parent;p.left=cut;p.right=target;changed[size_t(cut)].parent=parent;changed[size_t(target)].parent=parent;
    scratch.note_copy(6*sizeof(uint64_t));
  }
  buffer<uint64_t> order{scratch,true},enter{scratch,true},leave{scratch,true},leaves{scratch,true},counts{scratch,true};
  if(!traversal({changed.data(),changed.size()},atom_minimum.size(),root,order,enter,leave,leaves,counts,scratch,work)||
     !work.take()||!minimum.resize(tree.size(),work.err)||!mapping.resize(tree.size(),work.err)||!queue.reserve(tree.size(),work.err))return false;
  for(size_t at=order.size();at-- >0;){
    if(!work.take())return false;
    const auto id=order[at];const auto& row=changed[size_t(id)];
    if(row.atom!=none){
      minimum[size_t(id)]=atom_minimum[size_t(row.atom)];
      if(minimum[size_t(id)]==none)return fail(work.err,errc::invalid_graph,row.atom,"scaffold SPR atom has no real minimum rank");
    }else{
      const auto a=minimum[size_t(row.left)],b=minimum[size_t(row.right)];
      if(a==b)return fail(work.err,errc::invalid_graph,id,"scaffold SPR atom minima overlap");
      minimum[size_t(id)]=a<b?a:b;
    }
    scratch.note_copy(sizeof(uint64_t));
  }
  if(!put(queue,root,scratch,work))return false;
  for(size_t at=0;at<queue.size();++at){
    if(!work.take())return false;
    const auto id=queue[at];auto& row=changed[size_t(id)];mapping[size_t(id)]=at;scratch.note_copy(sizeof(uint64_t));
    if(row.atom!=none)continue;
    if(minimum[size_t(row.right)]<minimum[size_t(row.left)]){
      if(!work.take(2))return false;
      const auto value=row.left;row.left=row.right;row.right=value;scratch.note_copy(2*sizeof(uint64_t));
    }
    if(!put(queue,row.left,scratch,work)||!put(queue,row.right,scratch,work))return false;
  }
  out.clear();if(!work.take()||!out.reserve(tree.size(),work.err))return false;
  for(const auto id:queue){
    if(!work.take())return false;
    auto row=changed[size_t(id)];
    row.parent=row.parent==none?none:mapping[size_t(row.parent)];
    if(row.atom==none){row.left=mapping[size_t(row.left)];row.right=mapping[size_t(row.right)];}
    if(!put(out,row,scratch,work))return false;
  }
  return work.take(0);
}
}
