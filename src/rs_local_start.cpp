#include "rs_local_start_internal.hpp"
#include "rs_spr_internal.hpp"

namespace ogi_phylo::rs_local_start_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
using rs_context_detail::meter;
struct node {uint64_t leaf{none},left{none},right{none},parent{none},minimum{none};};
template<class T> bool put(buffer<T>& b,const T& value,memory_budget& m,meter& work) noexcept {
  if(!work.take())return false;
  if(b.size()==b.capacity())return fail(work.err,errc::resource_limit,b.size(),"local start reserved bank exhausted");
  if(!b.push(value,work.err))return false;
  m.note_copy(sizeof(T));return true;
}
}
bool construct(const rs_context_detail::fixed_tree& basis,ogi::span<const uint8_t> marks,
    rs_local_refinement_seed_kind kind,uint64_t seed,uint64_t depth,rs_materialize_detail::tree& out,
    memory_budget& scratch,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};report.next_rng=seed;out.nodes.clear();out.children.clear();
  const auto before=scratch.tracked_copy_bytes();meter work{limits,report.work,report.cancelled,err};
  const bool done=[&]() noexcept {
    const auto n=basis.nodes.size();
    if(!work.take()||!n||n==__SIZE_MAX__||(marks.size()&&(marks.size()!=n||!marks.data))||
       (kind!=rs_local_refinement_seed_kind::independent&&kind!=rs_local_refinement_seed_kind::perturbed)||
       (kind==rs_local_refinement_seed_kind::independent?depth!=0:!depth||depth>64))
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local start kind/geometry/depth invalid");
    for(size_t id=0;id<n;++id){
      if(!work.take())return false;
      const auto& b=basis.nodes[id];
      if((id&&b.parent>=id)||(!id&&b.parent!=none)||
         (b.logical_leaf!=none?b.child_count!=0:(b.child_count!=2||b.children_begin>basis.children.size()||2>basis.children.size()-b.children_begin)))
        return fail(err,errc::invalid_graph,id,"local start basis is not parent-ordered binary");
      if(b.logical_leaf==none)for(unsigned side=0;side<2;++side){
        if(!work.take())return false;
        const auto child=basis.children[size_t(b.children_begin+side)];
        if(child<=id||child>=n||basis.nodes[size_t(child)].parent!=id)
          return fail(err,errc::invalid_graph,id,"local start basis child is unavailable");
      }
    }
    buffer<node> nodes{scratch,true};buffer<uint64_t> group{scratch,true},offsets{scratch,true},cursor{scratch,true};
    buffer<uint64_t> atoms{scratch,true},roots{scratch,true},pool{scratch,true},pending{scratch,true};
    const auto reserve=[&](auto& bank,size_t count) noexcept {return work.take()&&bank.reserve(count,err);};
    if(!reserve(nodes,n)||!reserve(group,n)||!reserve(offsets,n+1)||!reserve(cursor,n)||
       !reserve(atoms,n)||!reserve(roots,n)||!reserve(pool,n)||!reserve(pending,n)||
       !reserve(out.nodes,n)||!reserve(out.children,n-1))return false;
    const auto marked=[&](uint64_t id) noexcept {return id==0||(marks.size()&&marks[size_t(id)]&&basis.nodes[size_t(id)].logical_leaf==none);};
    const auto draw=[&](uint64_t count,uint64_t& ordinal) noexcept {
      uint64_t next=report.next_rng;const bool ok=rs_spr_detail::draw_ordinal(report.next_rng,count,ordinal,report.draws,next,work);
      report.next_rng=next;return ok;
    };
    uint64_t root{};
    if(kind==rs_local_refinement_seed_kind::independent){
      for(size_t id=0;id<n;++id){
        if(!work.take())return false;
        const auto& b=basis.nodes[id];
        const auto g=marked(id)?id:group[size_t(b.parent)];
        if(!put(group,g,scratch,work)||!put(offsets,uint64_t{0},scratch,work)||!put(cursor,uint64_t{0},scratch,work)||
           !put(roots,none,scratch,work))return false;
        if(marked(id))++report.required_groups;
      }
      if(!put(offsets,uint64_t{0},scratch,work))return false;
      for(size_t id=1;id<n;++id){
        if(!work.take())return false;
        if(basis.nodes[id].logical_leaf!=none||marked(id)){
          const auto g=group[size_t(basis.nodes[id].parent)];
          if(!work.take())return false;
          ++offsets[size_t(g+1)];scratch.note_copy(sizeof(uint64_t));
        }
      }
      // A one-leaf local root is a complete group too.
      if(basis.nodes[0].logical_leaf!=none){
        if(!put(nodes,node{basis.nodes[0].logical_leaf,none,none,none,basis.nodes[0].logical_leaf},scratch,work))return false;
      }else{
        for(size_t id=0;id<n;++id){
          if(!work.take(2)||!checked_add(offsets[id+1],offsets[id],offsets[id+1]))return err.code!=errc::none?false:
            fail(err,errc::overflow,id,"local independent atom offsets overflow");
          cursor[id]=offsets[id];scratch.note_copy(2*sizeof(uint64_t));
          if(!put(atoms,none,scratch,work))return false;
        }
        for(size_t id=1;id<n;++id)if(basis.nodes[id].logical_leaf!=none||marked(id)){
          if(!work.take(2))return false;
          const auto g=group[size_t(basis.nodes[id].parent)];
          atoms[size_t(cursor[size_t(g)]++)]=id;scratch.note_copy(2*sizeof(uint64_t));
        }
        for(size_t id=n;id-- >0;)if(marked(id)){
          pool.clear();
          for(uint64_t at=offsets[id];at<offsets[id+1];++at){
            if(!work.take())return false;
            const auto original=atoms[size_t(at)];uint64_t value{};
            if(basis.nodes[size_t(original)].logical_leaf!=none){
              value=nodes.size();const auto leaf=basis.nodes[size_t(original)].logical_leaf;
              if(!put(nodes,node{leaf,none,none,none,leaf},scratch,work))return false;
            }else{value=roots[size_t(original)];if(value==none)return fail(err,errc::invalid_graph,original,"local required group is not ready");}
            if(!put(pool,value,scratch,work))return false;
          }
          if(pool.empty())return fail(err,errc::invalid_graph,id,"local required group has no atoms");
          while(pool.size()>1){
            uint64_t a{},b{};if(!draw(pool.size(),a))return false;
            const auto left=pool[size_t(a)];
            if(!work.take())return false;
            pool[size_t(a)]=pool[pool.size()-1];pool.pop();scratch.note_copy(sizeof(uint64_t));
            if(!draw(pool.size(),b))return false;
            auto l=left,r=pool[size_t(b)];
            if(nodes[size_t(r)].minimum<nodes[size_t(l)].minimum){const auto swap=l;l=r;r=swap;}
            const auto value=nodes.size();
            if(!put(nodes,node{none,l,r,none,nodes[size_t(l)].minimum},scratch,work)||!work.take())return false;
            pool[size_t(b)]=value;scratch.note_copy(sizeof(uint64_t));
          }
          if(!work.take())return false;
          roots[id]=pool[0];scratch.note_copy(sizeof(uint64_t));
        }
        root=roots[0];
      }
    }else{
      for(size_t id=0;id<n;++id){
        if(!work.take())return false;
        const auto& b=basis.nodes[id];node value{};value.leaf=b.logical_leaf;value.parent=b.parent;
        if(b.logical_leaf==none){
          if(b.child_count!=2||b.children_begin>basis.children.size()||2>basis.children.size()-b.children_begin)
            return fail(err,errc::invalid_graph,id,"local perturbation basis is not binary");
          value.left=basis.children[size_t(b.children_begin)];value.right=basis.children[size_t(b.children_begin+1)];
          if(id&&!marked(id)&&!put(pool,uint64_t(id),scratch,work))return false;
        }
        if(marked(id))++report.required_groups;
        if(!put(nodes,value,scratch,work))return false;
      }
      for(uint64_t step=0;step<depth&&!pool.empty();++step){
        uint64_t edge{},side{};if(!draw(pool.size(),edge)||!draw(2,side))return false;
        const auto x=pool[size_t(edge)],p=nodes[size_t(x)].parent;
        if(p>=n)return fail(err,errc::invalid_graph,x,"local perturbation parent is unavailable");
        auto& parent=nodes[size_t(p)];auto& child=nodes[size_t(x)];
        const auto sibling=parent.left==x?parent.right:parent.left,selected=side?child.right:child.left;
        if(sibling>=n||selected>=n)return fail(err,errc::invalid_graph,x,"local perturbation children are unavailable");
        if(!work.take(4))return false;
        if(parent.left==x)parent.right=selected;else parent.left=selected;
        if(side)child.right=sibling;else child.left=sibling;
        nodes[size_t(selected)].parent=p;nodes[size_t(sibling)].parent=x;scratch.note_copy(4*sizeof(uint64_t));++report.edits;
      }
      // Canonical orientation is independent of previous left/right order.
      pending.clear();if(!put(pending,uint64_t{0},scratch,work))return false;
      for(size_t at=0;at<pending.size();++at){
        if(!work.take())return false;
        const auto id=pending[at];
        if(nodes[size_t(id)].leaf==none){if(!put(pending,nodes[size_t(id)].left,scratch,work)||!put(pending,nodes[size_t(id)].right,scratch,work))return false;}
      }
      for(size_t at=pending.size();at-- >0;){
        if(!work.take())return false;
        auto& value=nodes[size_t(pending[at])];
        if(value.leaf!=none){
          if(!work.take())return false;
          value.minimum=value.leaf;scratch.note_copy(sizeof(uint64_t));
        }else{
          if(nodes[size_t(value.right)].minimum<nodes[size_t(value.left)].minimum){
            if(!work.take(2))return false;
            const auto swap=value.left;value.left=value.right;value.right=swap;scratch.note_copy(2*sizeof(uint64_t));
          }
          if(!work.take())return false;
          value.minimum=nodes[size_t(value.left)].minimum;scratch.note_copy(sizeof(uint64_t));
        }
      }
    }
    if(nodes.size()!=n||root>=n)return fail(err,errc::invalid_graph,n,"local constructed node count differs");
    pending.clear();if(!put(pending,root,scratch,work))return false;
    for(size_t at=0;at<pending.size();++at){
      if(!work.take())return false;
      const auto& value=nodes[size_t(pending[at])];rs_materialize_detail::node emitted{};
      emitted.logical_leaf=value.leaf;emitted.children_begin=out.children.size();
      if(value.leaf==none){emitted.child_count=2;
        for(unsigned side=0;side<2;++side){const auto child=side?value.right:value.left;const auto index=pending.size();
          if(!put(pending,child,scratch,work)||!put(out.children,uint64_t(index),scratch,work))return false;}
      }
      if(!put(out.nodes,emitted,scratch,work))return false;
    }
    if(!work.take(0)||out.nodes.size()!=n||out.children.size()!=n-1)return err.code!=errc::none?false:
      fail(err,errc::invalid_graph,n,"local constructed binary extent differs");
    // Basis equality is unordered rooted topology equality, not left/right
    // serialization equality. Keep the historical basis word/key untouched.
    buffer<uint64_t> canonical{scratch,true};uint64_t words{};
    if(!checked_mul(n,2,words)||words>__SIZE_MAX__)return fail(err,errc::overflow,n,"local canonical key extent overflows");
    if(!work.take()||!canonical.reserve(size_t(words),err))return false;
    group.clear();for(size_t id=0;id<n;++id)if(!put(group,uint64_t{0},scratch,work))return false;
    for(size_t id=n;id-- >0;){
      if(!work.take())return false;
      const auto& b=basis.nodes[id];
      if(b.logical_leaf!=none)group[id]=b.logical_leaf;
      else{const auto l=group[size_t(basis.children[size_t(b.children_begin)])],r=group[size_t(basis.children[size_t(b.children_begin+1)])];group[id]=l<r?l:r;}
      scratch.note_copy(sizeof(uint64_t));
    }
    pending.clear();if(!put(pending,uint64_t{0},scratch,work))return false;
    while(!pending.empty()){
      if(!work.take())return false;
      const auto id=pending[pending.size()-1];pending.pop();const auto& b=basis.nodes[size_t(id)];
      if(!put(canonical,uint64_t(b.logical_leaf==none),scratch,work)||!put(canonical,b.logical_leaf==none?uint64_t{0}:b.logical_leaf,scratch,work))return false;
      if(b.logical_leaf==none){auto l=basis.children[size_t(b.children_begin)],r=basis.children[size_t(b.children_begin+1)];
        if(group[size_t(r)]<group[size_t(l)]){const auto swap=l;l=r;r=swap;}
        if(!put(pending,r,scratch,work)||!put(pending,l,scratch,work))return false;}
    }
    bool same=true;uint64_t position{};pending.clear();if(!put(pending,uint64_t{0},scratch,work))return false;
    while(!pending.empty()){
      if(!work.take(3))return false;
      const auto id=pending[pending.size()-1];pending.pop();const auto& b=out.nodes[size_t(id)];
      if(position>canonical.size()||canonical.size()-position<2)return fail(err,errc::invalid_graph,position,"local canonical comparison exceeds key");
      same&=canonical[size_t(position++)]==uint64_t(b.logical_leaf==none);
      same&=canonical[size_t(position++)]==(b.logical_leaf==none?uint64_t{0}:b.logical_leaf);
      if(b.logical_leaf==none&&(!put(pending,out.children[size_t(b.children_begin+1)],scratch,work)||
          !put(pending,out.children[size_t(b.children_begin)],scratch,work)))return false;
    }
    if(position!=canonical.size())return fail(err,errc::invalid_graph,position,"local canonical comparison is incomplete");
    report.duplicate_basis=same;
    return true;
  }();
  report.copy_bytes=scratch.tracked_copy_bytes()-before;report.completed=done;return done;
}
}
