#include "rs_local_scaffold_internal.hpp"
#include "rs_locus_trajectory_internal.hpp"
#include "rs_local_contributor_ownership.hpp"

namespace ogi_phylo {
namespace {
namespace local=rs_local_scaffold_detail;
using rs_context_detail::cost_row;
using rs_context_detail::meter;
using rs_context_detail::sum_cost;
constexpr auto none=local::none;
bool add(uint64_t& value,uint64_t delta,error& err) noexcept {
  return checked_add(value,delta,value)||fail(err,errc::overflow,delta,"scaffold NNI counter overflows");
}
template<class T> bool put(buffer<T>& out,const T& value,memory_budget& memory,meter& work) noexcept {
  if(!work.take()||!out.push(value,work.err))return false;
  memory.note_copy(sizeof(T));return true;
}
bool attached(const cost_row& row,unsigned state,uint64_t& result,meter& work) noexcept {
  result=none;
  for(unsigned from=0;from<4;++from){uint64_t cost{};
    if(!work.take()||!sum_cost(row.cost[from],uint64_t(from!=state),cost,work.err))return false;
    if(cost<result)result=cost;
  }
  return true;
}
bool joined(const cost_row& a,const cost_row& b,cost_row& out,meter& work) noexcept {
  for(unsigned state=0;state<4;++state){uint64_t x{},y{};
    if(!attached(a,state,x,work)||!attached(b,state,y,work)||!sum_cost(x,y,out.cost[state],work.err))return false;
  }
  return true;
}
bool weighted(uint64_t fixed,uint64_t open,uint64_t baseline,uint64_t weight,local::score& out,meter& work) noexcept {
  if(fixed==none||open==none||open>fixed||fixed-open>1)
    return fail(work.err,errc::invalid_graph,0,"scaffold fixed/free closure differs");
  uint64_t total{},ua{},raw{};
  if(!work.take(2)||!checked_add(fixed,baseline,raw)||!checked_mul(raw,weight,total)||
     !checked_mul(fixed-open,weight,ua)||!checked_add(out.total,total,total)||!checked_add(out.ua,ua,ua))
    return work.err.code!=errc::none?false:fail(work.err,errc::overflow,0,"scaffold weighted objective overflows");
  out={total,ua};return true;
}
struct phase {
  uint64_t& total;uint64_t& bucket;uint64_t before;
  phase(uint64_t& a,uint64_t& b) noexcept:total{a},bucket{b},before{a}{}
  ~phase(){bucket+=total-before;}
};
}

struct rs_scaffold_nni::state {
  rs_scaffold_nni_budgets budgets;rs_scaffold_nni_limits limits;
  rs_scaffold_nni_metrics progress{};
  rs_fold source;
  rs_context context;
  rs_local_endpoint_detail::context_profile profile;
  buffer<local::node> current;
  buffer<uint64_t> atoms,atom_nodes,atom_minimum,atom_offsets,atom_words,members,required;
  buffer<local::atom_response> rows;
  rs_local_contributor_detail::endpoint retained[8];
  uint64_t count{},envelope{};bool ready{};
  state(rs_scaffold_nni_budgets b,rs_scaffold_nni_limits l) noexcept
    :budgets{b},limits{l},profile{*b.responses},current{*b.owner},atoms{*b.owner},atom_nodes{*b.owner},
     atom_minimum{*b.owner},atom_offsets{*b.owner},atom_words{*b.owner},members{*b.owner},required{*b.owner},
     rows{*b.responses},retained{rs_local_contributor_detail::endpoint{*b.owner},rs_local_contributor_detail::endpoint{*b.owner},
       rs_local_contributor_detail::endpoint{*b.owner},rs_local_contributor_detail::endpoint{*b.owner},
       rs_local_contributor_detail::endpoint{*b.owner},rs_local_contributor_detail::endpoint{*b.owner},
       rs_local_contributor_detail::endpoint{*b.owner},rs_local_contributor_detail::endpoint{*b.owner}}{}
  rs_context_limits remaining() const noexcept {
    auto out=limits.kernel;out.work.max_work=progress.work<=out.work.max_work?out.work.max_work-progress.work:0;return out;
  }
  bool absorb(uint64_t amount,error& err) noexcept {
    return (progress.work<=limits.kernel.work.max_work&&amount<=limits.kernel.work.max_work-progress.work&&
      add(progress.work,amount,err))||fail(err,errc::overflow,amount,"scaffold dependency exceeded admitted WORK");
  }
  bool order(const buffer<local::node>& tree,buffer<uint64_t>& post,buffer<uint64_t>& masks,
      buffer<uint64_t>& minimum,meter& work) noexcept;
  bool key(const buffer<local::node>& tree,buffer<uint64_t>& words,meter& work) noexcept;
  bool retain(const buffer<local::node>& tree,local::score value,meter& work) noexcept;
  bool prepare(rs_scaffold_nni_spec,error&) noexcept;
  bool evaluate(ogi::span<const local::edge>,buffer<local::score>&,local::score&,bool&,error&) noexcept;
  bool search(error&) noexcept;
};

bool rs_scaffold_nni::state::order(const buffer<local::node>& tree,buffer<uint64_t>& post,
    buffer<uint64_t>& masks,buffer<uint64_t>& minimum,meter& work) noexcept {
  const auto n=tree.size();post.clear();
  buffer<uint64_t> pending{*budgets.scratch,true};buffer<uint8_t> seen{*budgets.scratch,true};
  if(!n||n>127||!work.take()||!pending.reserve(n,work.err)||!post.reserve(n,work.err)||
     !seen.resize(n,work.err)||!masks.resize(n,work.err)||!minimum.resize(n,work.err)||
     !put(pending,uint64_t{0},*budgets.scratch,work))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();
    if(id>=n||seen[size_t(id)])return fail(work.err,errc::invalid_graph,id,"scaffold topology repeats or escapes its nodes");
    seen[size_t(id)]=1;const auto& row=tree[size_t(id)];
    if((!id&&row.parent!=none)||(id&&(row.parent>=n||row.parent==id)))
      return fail(work.err,errc::invalid_graph,id,"scaffold parent is invalid");
    if(!put(post,id,*budgets.scratch,work))return false;
    if(row.atom!=none){
      if(row.atom>=atoms.size()||row.left!=none||row.right!=none)
        return fail(work.err,errc::invalid_graph,id,"scaffold atom node is invalid");
      masks[size_t(id)]=uint64_t{1}<<row.atom;minimum[size_t(id)]=atom_minimum[size_t(row.atom)];
    }else{
      if(row.left>=n||row.right>=n||row.left==row.right||tree[size_t(row.left)].parent!=id||tree[size_t(row.right)].parent!=id)
        return fail(work.err,errc::invalid_graph,id,"scaffold binary ownership is invalid");
      if(!put(pending,row.left,*budgets.scratch,work)||!put(pending,row.right,*budgets.scratch,work))return false;
    }
  }
  if(post.size()!=n)return fail(work.err,errc::invalid_graph,n,"scaffold nodes are unreachable");
  for(size_t at=post.size();at-- >0;){
    if(!work.take())return false;
    const auto id=post[at];const auto& row=tree[size_t(id)];if(row.atom!=none)continue;
    const auto a=masks[size_t(row.left)],b=masks[size_t(row.right)];
    if(a&b)return fail(work.err,errc::invalid_graph,id,"scaffold atoms overlap");
    masks[size_t(id)]=a|b;
    const auto x=minimum[size_t(row.left)],y=minimum[size_t(row.right)];minimum[size_t(id)]=x<y?x:y;
  }
  const auto all=atoms.size()==64?none:(uint64_t{1}<<atoms.size())-1;
  if(masks[0]!=all)return fail(work.err,errc::invalid_graph,0,"scaffold atom cover differs");
  for(const auto wanted:required){bool found{};
    for(const auto actual:masks){if(!work.take())return false;if(actual==wanted){found=true;break;}}
    if(!found)return fail(work.err,errc::invalid_graph,wanted,"scaffold loses a required complete clade");
  }
  return work.take(0);
}

bool rs_scaffold_nni::state::key(const buffer<local::node>& tree,buffer<uint64_t>& words,meter& work) noexcept {
  buffer<uint64_t> post{*budgets.scratch,true},masks{*budgets.scratch,true},minimum{*budgets.scratch,true},pending{*budgets.scratch,true};
  if(!order(tree,post,masks,minimum,work))return false;
  uint64_t nodes{},extent{};
  if(!checked_mul(members.size(),2,nodes)||!nodes||!checked_mul(nodes-1,2,extent)||extent>__SIZE_MAX__)
    return fail(work.err,errc::overflow,0,"scaffold expanded key extent overflows");
  words.clear();if(!work.take()||!words.reserve(size_t(extent),work.err)||!put(pending,uint64_t{0},*budgets.scratch,work))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();const auto& row=tree[size_t(id)];
    if(row.atom!=none){
      const auto first=atom_offsets[size_t(row.atom)],end=atom_offsets[size_t(row.atom+1)];
      if(first>end||end>atom_words.size())return fail(work.err,errc::invalid_graph,row.atom,"scaffold atom key span is invalid");
      for(auto at=first;at<end;++at)if(!put(words,atom_words[size_t(at)],*budgets.scratch,work))return false;
    }else{
      if(!put(words,uint64_t{1},*budgets.scratch,work)||!put(words,uint64_t{0},*budgets.scratch,work))return false;
      auto left=row.left,right=row.right;if(minimum[size_t(right)]<minimum[size_t(left)]){const auto t=left;left=right;right=t;}
      if(!put(pending,right,*budgets.scratch,work)||!put(pending,left,*budgets.scratch,work))return false;
    }
  }
  return words.size()==extent||fail(work.err,errc::invalid_graph,words.size(),"scaffold expanded key does not cover the envelope");
}

bool rs_scaffold_nni::state::retain(const buffer<local::node>& tree,local::score value,meter& work) noexcept {
  const bool better=count&&value.total<retained[0].contextual_total;
  if(count==limits.retain&&!better)return true;
  buffer<uint64_t> words{*budgets.scratch,true};if(!key(tree,words,work))return false;
  for(uint64_t i=0;i<count;++i){bool same=words.size()==retained[i].words.size();
    for(size_t j=0;same&&j<words.size();++j){if(!work.take())return false;same=words[j]==retained[i].words[j];}
    if(same)return (retained[i].contextual_total==value.total&&retained[i].contextual_ua==value.ua)||
      fail(work.err,errc::invalid_graph,i,"scaffold exact key has inconsistent objective");
  }
  rs_local_contributor_detail::endpoint staged{*budgets.owner};
  if(!staged.assign({words.data(),words.size()},{members.data(),members.size()},value.total,value.ua,
      limits.kernel,progress.work,progress.cancelled,work.err))return false;
  const auto slot=count<limits.retain?count++:uint64_t{0};
  retained[slot].words=static_cast<buffer<uint64_t>&&>(staged.words);
  retained[slot].members=static_cast<buffer<uint64_t>&&>(staged.members);
  retained[slot].contextual_total=value.total;retained[slot].contextual_ua=value.ua;
  if(slot&&value.total<retained[0].contextual_total){
    auto w=static_cast<buffer<uint64_t>&&>(retained[0].words);retained[0].words=static_cast<buffer<uint64_t>&&>(retained[slot].words);retained[slot].words=static_cast<buffer<uint64_t>&&>(w);
    auto m=static_cast<buffer<uint64_t>&&>(retained[0].members);retained[0].members=static_cast<buffer<uint64_t>&&>(retained[slot].members);retained[slot].members=static_cast<buffer<uint64_t>&&>(m);
    const auto t=retained[0].contextual_total,u=retained[0].contextual_ua;
    retained[0].contextual_total=value.total;retained[0].contextual_ua=value.ua;
    retained[slot].contextual_total=t;retained[slot].contextual_ua=u;
  }
  progress.retained=count;progress.score=retained[0].contextual_total;progress.ua=retained[0].contextual_ua;return true;
}

bool rs_scaffold_nni::state::prepare(rs_scaffold_nni_spec spec,error& err) noexcept {
  phase measured{progress.work,progress.response_work};meter work{limits.kernel,progress.work,progress.cancelled,err};
  envelope=spec.envelope;
  if(!work.take(2)||!source.usable())return false;
  const auto* root=source.node(envelope);
  if(!root||envelope==source.root()||root->clade.count<2||root->clade.count>=source.observations().leaf_count())
    return fail(err,errc::invalid_graph,envelope,"scaffold needs a proper fixed envelope");
  rs_context_detail::fixed_tree full{*budgets.scratch};
  if(!rs_context_detail::prepare_tree(source,envelope,envelope,full,work))return false;
  for(const auto rank:full.members)if(!put(members,rank,*budgets.owner,work))return false;
  progress.atoms=spec.atom_count;progress.logical_leaves=members.size();progress.classes=source.observations().class_count();
  buffer<uint64_t> atom_at{*budgets.scratch,true},owner_at{*budgets.scratch,true},minimum{*budgets.scratch,true};
  if(!work.take()||!atom_at.resize(full.nodes.size(),err)||!owner_at.resize(full.nodes.size(),err)||!minimum.resize(full.nodes.size(),err))return false;
  for(size_t id=0;id<full.nodes.size();++id){if(!work.take(2))return false;atom_at[id]=owner_at[id]=none;}
  for(size_t a=0;a<spec.atom_count;++a){uint64_t found=none;
    for(size_t id=0;id<full.nodes.size();++id){if(!work.take())return false;if(full.nodes[id].source==spec.atoms[a]){found=id;break;}}
    if(found==none||atom_at[size_t(found)]!=none)return fail(err,errc::invalid_graph,a,"scaffold atom is repeated or outside the envelope");
    atom_at[size_t(found)]=a;
    if(!put(atoms,spec.atoms[a],*budgets.owner,work)||!put(atom_nodes,found,*budgets.owner,work))return false;
  }
  for(size_t id=0;id<full.nodes.size();++id){
    if(!work.take())return false;
    const auto parent=full.nodes[id].parent;const auto inherited=parent==none?none:owner_at[size_t(parent)];
    if(atom_at[id]!=none&&inherited!=none)return fail(err,errc::invalid_graph,id,"scaffold atom clades overlap");
    owner_at[id]=atom_at[id]!=none?atom_at[id]:inherited;
    if(full.nodes[id].logical_leaf!=none&&owner_at[id]==none)
      return fail(err,errc::invalid_graph,id,"scaffold atoms omit envelope leaves");
  }
  for(size_t id=full.nodes.size();id-- >0;){
    if(!work.take())return false;
    const auto& row=full.nodes[id];
    if(row.logical_leaf!=none)minimum[id]=row.logical_leaf;
    else{
      if(row.child_count!=2)return fail(err,errc::unsupported,id,"scaffold envelope must be fixed binary");
      const auto a=minimum[size_t(full.children[size_t(row.children_begin)])],b=minimum[size_t(full.children[size_t(row.children_begin+1)])];minimum[id]=a<b?a:b;
    }
  }
  for(size_t a=0;a<atoms.size();++a){
    if(!put(atom_minimum,minimum[size_t(atom_nodes[a])],*budgets.owner,work)||
       !put(atom_offsets,uint64_t(atom_words.size()),*budgets.owner,work))return false;
    buffer<uint64_t> pending{*budgets.scratch,true};if(!put(pending,atom_nodes[a],*budgets.scratch,work))return false;
    while(!pending.empty()){
      if(!work.take())return false;
      const auto id=pending[pending.size()-1];pending.pop();const auto& row=full.nodes[size_t(id)];
      if(row.logical_leaf!=none){
        if(!put(atom_words,uint64_t{0},*budgets.owner,work)||!put(atom_words,row.logical_leaf,*budgets.owner,work))return false;
      }else{
        if(!put(atom_words,uint64_t{1},*budgets.owner,work)||!put(atom_words,uint64_t{0},*budgets.owner,work))return false;
        auto l=full.children[size_t(row.children_begin)],r=full.children[size_t(row.children_begin+1)];
        if(minimum[size_t(r)]<minimum[size_t(l)]){const auto t=l;l=r;r=t;}
        if(!put(pending,r,*budgets.scratch,work)||!put(pending,l,*budgets.scratch,work))return false;
      }
    }
  }
  if(!put(atom_offsets,uint64_t(atom_words.size()),*budgets.owner,work))return false;
  buffer<uint64_t> full_of{*budgets.scratch,true};
  if(!put(current,local::node{},*budgets.owner,work)||!put(full_of,uint64_t{0},*budgets.scratch,work))return false;
  for(size_t id=0;id<current.size();++id){
    if(!work.take())return false;
    const auto original=full_of[id];const auto& row=full.nodes[size_t(original)];
    if(atom_at[size_t(original)]!=none){current[id].atom=atom_at[size_t(original)];continue;}
    if(row.child_count!=2)return fail(err,errc::invalid_graph,original,"scaffold contracted leaf is not an atom");
    const auto left=uint64_t(current.size()),right=left+1;current[id].left=left;current[id].right=right;
    if(!put(current,local::node{none,uint64_t(id)},*budgets.owner,work)||!put(current,local::node{none,uint64_t(id)},*budgets.owner,work)||
       !put(full_of,full.children[size_t(row.children_begin)],*budgets.scratch,work)||
       !put(full_of,full.children[size_t(row.children_begin+1)],*budgets.scratch,work))return false;
  }
  if(current.size()!=2*atoms.size()-1)return fail(err,errc::invalid_graph,current.size(),"scaffold contraction is not an exact binary cover");
  buffer<uint64_t> bits{*budgets.scratch,true};if(!work.take()||!bits.resize(full.nodes.size(),err))return false;
  for(size_t id=full.nodes.size();id-- >0;){
    if(!work.take())return false;
    const auto& row=full.nodes[id];
    if(atom_at[id]!=none)bits[id]=uint64_t{1}<<atom_at[id];
    else if(owner_at[id]!=none)bits[id]=0;
    else if(row.logical_leaf==none)bits[id]=bits[size_t(full.children[size_t(row.children_begin)])]|bits[size_t(full.children[size_t(row.children_begin+1)])];
  }
  for(size_t k=0;k<spec.required_count;++k){
    const auto* required_node=source.node(spec.required[k]);if(!required_node)return fail(err,errc::invalid_graph,spec.required[k],"scaffold required clade is unavailable");
    uint64_t found=none;
    for(size_t id=0;id<full.nodes.size();++id){if(!work.take())return false;if(full.nodes[id].source==spec.required[k]){found=id;break;}}
    if(found==none){
      // In a fixed tree an external required clade is disjoint from or contains
      // this envelope. Check the complete sorted set rather than assume it.
      auto cursor=source.begin_clade(spec.required[k]);uint64_t rank{},inside{},at{};
      while(source.next_clade(cursor,rank)){
        if(!work.take())return false;
        while(at<members.size()&&members[size_t(at)]<rank){if(!work.take())return false;++at;}
        if(at<members.size()&&members[size_t(at)]==rank)++inside;
      }
      if(inside&&inside!=members.size())return fail(err,errc::invalid_graph,k,"scaffold required clade crosses its envelope");
      continue;
    }
    if(owner_at[size_t(found)]!=none)continue;
    const auto mask=bits[size_t(found)];bool seen{};
    for(const auto previous:required){if(!work.take())return false;if(previous==mask){seen=true;break;}}
    if(!seen&&!put(required,mask,*budgets.owner,work))return false;
  }
  buffer<uint64_t> post{*budgets.scratch,true},masks{*budgets.scratch,true},mins{*budgets.scratch,true};
  if(!order(current,post,masks,mins,work))return false;
  rs_context_metrics contextual{};
  const bool context_ready=profile.initialize(context,source,envelope,*budgets.responses,*budgets.scratch,remaining(),contextual,err);
  progress.cancelled|=contextual.cancelled;
  // A completed objective remains actual J even if final context publication
  // or backing retention fails after the last weighted pattern was reduced.
  if(contextual.classes_completed==progress.classes){
    if(progress.candidates>=limits.max_candidates)
      return fail(err,errc::resource_limit,progress.candidates,"scaffold initial objective ceiling reached");
    ++progress.candidates;
  }
  if(!absorb(contextual.work,err)||!context_ready)return false;
  uint64_t row_count{};
  if(!checked_mul(atoms.size(),progress.classes,row_count)||row_count>__SIZE_MAX__||
     !checked_mul(row_count,sizeof(local::atom_response),progress.response_bytes))
    return fail(err,errc::overflow,row_count,"scaffold response geometry overflows");
  if(!work.take()||!rows.resize(size_t(row_count),err))return false;
  buffer<cost_row> plane{*budgets.scratch,true};if(!work.take()||!plane.resize(full.nodes.size(),err))return false;
  for(uint64_t cls=0;cls<progress.classes;++cls){
    if(!work.take())return false;
    const auto* info=source.observations().class_info(cls);
    if(!info)return fail(err,errc::invalid_graph,cls,"scaffold global pattern is unavailable");
    for(size_t id=full.nodes.size();id-- >0;){
      if(!work.take())return false;
      const auto& row=full.nodes[id];auto& out=plane[id];
      if(row.logical_leaf!=none){uint8_t mask{};
        if(!work.take()||!source.mask(row.logical_leaf,info->representative_site,mask,err))return false;
        if(!mask||mask>15)return fail(err,errc::invalid_graph,row.logical_leaf,"scaffold logical observation mask is invalid");
        for(unsigned a=0;a<4;++a){if(!work.take())return false;out.cost[a]=(mask&(1u<<a))?0:none;}
      }else if(!joined(plane[size_t(full.children[size_t(row.children_begin)])],
          plane[size_t(full.children[size_t(row.children_begin+1)])],out,work))return false;
      budgets.scratch->note_copy(sizeof(cost_row));
    }
    for(size_t atom=0;atom<atoms.size();++atom){
      const auto& in=plane[size_t(atom_nodes[atom])];auto baseline=in.cost[0];
      for(unsigned a=1;a<4;++a)if(in.cost[a]<baseline)baseline=in.cost[a];
      if(baseline==none)return fail(err,errc::invalid_graph,atom,"scaffold atom has no finite root state");
      local::atom_response out{};out.baseline=baseline;
      for(unsigned a=0;a<4;++a){
        if(!work.take())return false;
        if(in.cost[a]==none)out.cost[a]=255;
        else{const auto difference=in.cost[a]-baseline;
          if(difference>2)return fail(err,errc::invalid_graph,atom,"binary atom normalized state range exceeds two");
          out.cost[a]=uint8_t(difference);}
      }
      if(!work.take(5))return false;
      rows[atom*size_t(progress.classes)+size_t(cls)]=out;budgets.responses->note_copy(sizeof(out));
    }
  }
  if(!work.take(0)||!retain(current,{contextual.identity_total,contextual.baseline_ua},work))return false;
  progress.prepared=ready=true;return true;
}

bool rs_scaffold_nni::state::evaluate(ogi::span<const local::edge> edges,buffer<local::score>& totals,
    local::score& identity,bool& complete,error& err) noexcept {
  meter work{limits.kernel,progress.work,progress.cancelled,err};complete=false;identity={};totals.clear();
  if(progress.candidates>limits.max_candidates||edges.size()+1>limits.max_candidates-progress.candidates)
    return fail(err,errc::resource_limit,progress.candidates,"scaffold objective allowance is exhausted");
  buffer<uint64_t> post{*budgets.scratch,true},masks{*budgets.scratch,true},minimum{*budgets.scratch,true};
  if(!order(current,post,masks,minimum,work)||!work.take()||!totals.resize(edges.size(),err))return false;
  buffer<cost_row> inside{*budgets.scratch,true},fixed{*budgets.scratch,true},open{*budgets.scratch,true};
  if(!work.take()||!inside.resize(current.size(),err)||!fixed.resize(current.size(),err)||!open.resize(current.size(),err))return false;
  for(uint64_t cls=0;cls<progress.classes;++cls){
    if(!work.take())return false;
    const auto* bound=context.row(cls);const auto* free=profile.row(cls);const auto* info=source.observations().class_info(cls);
    if(!bound||!free||!info||bound->class_id!=cls||bound->weight!=info->weight||bound->reference!=info->reference)
      return fail(err,errc::invalid_graph,cls,"scaffold context pattern identity differs");
    uint64_t baseline{};
    for(size_t at=post.size();at-- >0;){
      if(!work.take())return false;
      const auto id=post[at];const auto& row=current[size_t(id)];auto& out=inside[size_t(id)];
      if(row.atom!=none){const auto& atom=rows[size_t(row.atom*progress.classes+cls)];
        if(!add(baseline,atom.baseline,err))return false;
        for(unsigned a=0;a<4;++a){if(!work.take())return false;out.cost[a]=atom.cost[a]==255?none:uint64_t(atom.cost[a]);}
      }else if(!joined(inside[size_t(row.left)],inside[size_t(row.right)],out,work))return false;
      budgets.scratch->note_copy(sizeof(cost_row));
    }
    for(unsigned a=0;a<4;++a){if(!work.take()||!attached(*free,a,open[0].cost[a],work))return false;fixed[0].cost[a]=bound->incoming[a];}
    budgets.scratch->note_copy(2*sizeof(cost_row));
    for(size_t at=0;at<post.size();++at){const auto id=post[at];const auto& row=current[size_t(id)];if(row.atom!=none)continue;
      const uint64_t children[]{row.left,row.right};
      for(unsigned side=0;side<2;++side){const auto child=children[side],sibling=children[1-side];
        for(unsigned child_state=0;child_state<4;++child_state){uint64_t best_fixed=none,best_open=none;
          for(unsigned parent_state=0;parent_state<4;++parent_state){uint64_t sibling_cost{},x{},y{};
            if(!attached(inside[size_t(sibling)],parent_state,sibling_cost,work)||!work.take(2)||
               !sum_cost(fixed[size_t(id)].cost[parent_state],sibling_cost,x,err)||
               !sum_cost(open[size_t(id)].cost[parent_state],sibling_cost,y,err)||
               !sum_cost(x,uint64_t(child_state!=parent_state),x,err)||!sum_cost(y,uint64_t(child_state!=parent_state),y,err))return false;
            if(x<best_fixed)best_fixed=x;
            if(y<best_open)best_open=y;
          }
          fixed[size_t(child)].cost[child_state]=best_fixed;open[size_t(child)].cost[child_state]=best_open;
          budgets.scratch->note_copy(2*sizeof(uint64_t));
        }
      }
    }
    uint64_t fixed_total=none,open_total=none;
    for(unsigned a=0;a<4;++a){uint64_t x{},y{};
      if(!work.take(2)||!sum_cost(inside[0].cost[a],fixed[0].cost[a],x,err)||!sum_cost(inside[0].cost[a],open[0].cost[a],y,err))return false;
      if(x<fixed_total)fixed_total=x;
      if(y<open_total)open_total=y;
    }
    if(!weighted(fixed_total,open_total,baseline,info->weight,identity,work))return false;
    budgets.scratch->note_copy(sizeof(local::score));
    if(cls+1==progress.classes)++progress.candidates;
    for(size_t e=0;e<edges.size();++e){
      if(!work.take())return false;
      const auto selected=edges[e];
      if(selected.child>=current.size()||selected.swap>1)return fail(err,errc::invalid_graph,e,"scaffold NNI candidate is invalid");
      const auto& lower=current[size_t(selected.child)];const auto parent=lower.parent;
      if(lower.atom!=none||parent>=current.size())return fail(err,errc::invalid_graph,e,"scaffold NNI central edge is invalid");
      const auto& upper=current[size_t(parent)];const auto sibling=upper.left==selected.child?upper.right:upper.left;
      const auto top=selected.swap?lower.right:lower.left,bottom=selected.swap?lower.left:lower.right;
      uint64_t top_cost[4]{},a_cost[4]{},b_cost[4]{};
      for(unsigned a=0;a<4;++a)
        if(!attached(inside[size_t(top)],a,top_cost[a],work)||!attached(inside[size_t(bottom)],a,a_cost[a],work)||
           !attached(inside[size_t(sibling)],a,b_cost[a],work))return false;
      uint64_t best_fixed=none,best_open=none;
      for(unsigned a=0;a<4;++a)for(unsigned b=0;b<4;++b){uint64_t local{},x{},y{};
        if(!work.take()||!sum_cost(top_cost[a],a_cost[b],local,err)||!sum_cost(local,b_cost[b],local,err)||
           !sum_cost(local,uint64_t(a!=b),local,err)||!sum_cost(local,fixed[size_t(parent)].cost[a],x,err)||
           !sum_cost(local,open[size_t(parent)].cost[a],y,err))return false;
        if(x<best_fixed)best_fixed=x;
        if(y<best_open)best_open=y;
      }
      if(!weighted(best_fixed,best_open,baseline,info->weight,totals[e],work))return false;
      budgets.scratch->note_copy(sizeof(local::score));
      if(cls+1==progress.classes)++progress.candidates;
    }
  }
  complete=true;return work.take(0);
}

namespace {
bool nni_swap(buffer<local::node>& tree,local::edge edge,memory_budget& memory,meter& work) noexcept {
  if(edge.child>=tree.size()||edge.swap>1)return fail(work.err,errc::invalid_graph,edge.child,"scaffold swap edge is invalid");
  auto& lower=tree[size_t(edge.child)];const auto parent=lower.parent;
  if(lower.atom!=none||parent>=tree.size())return fail(work.err,errc::invalid_graph,edge.child,"scaffold swap needs a proper binary edge");
  auto& upper=tree[size_t(parent)];const bool is_left=upper.left==edge.child;
  if(!is_left&&upper.right!=edge.child)return fail(work.err,errc::invalid_graph,parent,"scaffold swap parent disagrees");
  const auto sibling=is_left?upper.right:upper.left,selected=edge.swap?lower.right:lower.left;
  if(sibling>=tree.size()||selected>=tree.size())return fail(work.err,errc::invalid_graph,edge.child,"scaffold swap child is invalid");
  if(!work.take(4))return false;
  if(edge.swap)lower.right=sibling;else lower.left=sibling;
  if(is_left)upper.right=selected;else upper.left=selected;
  tree[size_t(sibling)].parent=edge.child;tree[size_t(selected)].parent=parent;memory.note_copy(4*sizeof(uint64_t));return true;
}
}
bool rs_scaffold_nni::state::search(error& err) noexcept {
  phase measured{progress.work,progress.search_work};meter work{limits.kernel,progress.work,progress.cancelled,err};
  for(uint64_t attempt=0;attempt<limits.max_neighborhoods;++attempt){
    buffer<uint64_t> post{*budgets.scratch,true},masks{*budgets.scratch,true},minimum{*budgets.scratch,true};
    if(!order(current,post,masks,minimum,work))return false;
    buffer<local::edge> all{*budgets.scratch,true};
    for(size_t id=1;id<current.size();++id){if(!work.take())return false;if(current[id].atom!=none)continue;
      bool protected_edge{};for(const auto mark:required){if(!work.take())return false;if(mark==masks[id]){protected_edge=true;break;}}
      if(protected_edge)continue;
      if(!put(all,local::edge{uint64_t(id),0},*budgets.scratch,work)||!put(all,local::edge{uint64_t(id),1},*budgets.scratch,work))return false;
    }
    if(all.empty()){progress.completed=progress.plateau=true;return true;}
    if(progress.candidates>=limits.max_candidates)return fail(err,errc::resource_limit,progress.candidates,"scaffold objective ceiling reached");
    const auto left=limits.max_candidates-progress.candidates;
    const auto admitted=left>1?(uint64_t(all.size())<left-1?uint64_t(all.size()):left-1):0;
    if(!admitted)return fail(err,errc::resource_limit,progress.candidates,"scaffold cannot admit an identity and NNI objective");
    ++progress.neighborhoods;
    buffer<local::score> totals{*budgets.scratch,true};local::score identity{};bool complete{};
    if(!evaluate({all.data(),size_t(admitted)},totals,identity,complete,err)||!complete)return false;
    // A full identity check may be a later repeat of an already scored key;
    // it remains real WORK and one actual objective in this operation's J.
    uint64_t current_total=none,current_ua{};
    // The current topology was freshly checked at each accepted boundary.
    // Before descent begins it is exactly the pinned carrier identity.
    rs_context_metrics bound{};if(!context.inspect(bound,err))return false;
    if(!progress.accepted){current_total=bound.identity_total;current_ua=bound.baseline_ua;}
    else{
      // Current can be absent from a bounded neutral subset only if it ceased
      // to be the strict best; descent never does that, so best is current.
      current_total=retained[0].contextual_total;current_ua=retained[0].contextual_ua;
    }
    if(identity.total!=current_total||identity.ua!=current_ua)return fail(err,errc::invalid_graph,attempt,"scaffold identity changed against its exact boundary");
    uint64_t best=identity.total,chosen=none;
    buffer<local::node> candidate{*budgets.scratch,true};
    for(uint64_t i=0;i<admitted;++i){
      if(totals[size_t(i)].total<best){best=totals[size_t(i)].total;chosen=i;}
      if(totals[size_t(i)].total>identity.total)continue;
      if(count==limits.retain&&totals[size_t(i)].total>=retained[0].contextual_total)continue;
      candidate.clear();if(!work.take()||!candidate.reserve(current.size(),err))return false;
      for(const auto& row:current)if(!put(candidate,row,*budgets.scratch,work))return false;
      if(!nni_swap(candidate,all[size_t(i)],*budgets.scratch,work)||!retain(candidate,totals[size_t(i)],work))return false;
    }
    if(admitted!=all.size())return fail(err,errc::resource_limit,progress.candidates,"scaffold NNI neighborhood was trial-truncated");
    if(chosen==none){progress.completed=progress.plateau=true;return true;}
    if(progress.candidates==limits.max_candidates)return fail(err,errc::resource_limit,progress.candidates,"scaffold accepted identity has no objective allowance");
    if(!nni_swap(current,all[size_t(chosen)],*budgets.owner,work))return false;
    buffer<local::score> unused{*budgets.scratch,true};local::score verified{};bool verified_complete{};
    if(!evaluate({},unused,verified,verified_complete,err)||!verified_complete)return false;
    if(verified.total!=best||verified.ua!=totals[size_t(chosen)].ua)
      return fail(err,errc::invalid_graph,chosen,"scaffold accepted identity differs from its exact NNI objective");
    ++progress.accepted;
  }
  return fail(err,errc::resource_limit,progress.neighborhoods,"scaffold configured neighborhood bound reached");
}

rs_scaffold_nni::~rs_scaffold_nni(){reset();}
void rs_scaffold_nni::reset() noexcept {
  if(data_){auto* old=data_;data_=nullptr;old->~state();memory_->deallocate(old);}
  memory_=nullptr;attempted_=false;
}
bool rs_scaffold_nni::initialize(const rs_fold& source,rs_scaffold_nni_spec spec,rs_scaffold_nni_budgets budgets,
    rs_scaffold_nni_limits limits,rs_scaffold_nni_metrics& report,error& err) noexcept {
  report={};err={};if(attempted_)return fail(err,errc::invalid_graph,0,"scaffold NNI owner initialized twice");attempted_=true;
  if(!source.usable()||source.root()==none||!spec.atoms||spec.atom_count<2||spec.atom_count>64||
     (spec.required_count&&!spec.required)||spec.required_count>source.node_count()||limits.max_atoms<2||limits.max_atoms>64||spec.atom_count>limits.max_atoms||
     !limits.max_neighborhoods||limits.max_neighborhoods>64||!limits.max_candidates||limits.max_candidates>1000000||
     !limits.retain||limits.retain>8||!limits.kernel.work.max_work||limits.kernel.work.max_work>600000000000ULL||!limits.kernel.max_classes||
     !limits.kernel.tile_classes||limits.kernel.tile_classes>64||!source.observations().class_count()||source.observations().class_count()>limits.kernel.max_classes)
    return fail(err,errc::invalid_graph,0,"scaffold NNI needs bounded explicit fixed inputs");
  memory_budget* providers[]{budgets.owner,budgets.responses,budgets.scratch};
  for(unsigned i=0;i<3;++i){if(!providers[i]||!providers[i]->limit())return fail(err,errc::invalid_graph,i,"scaffold needs three positive providers");
    for(unsigned j=0;j<i;++j)if(providers[i]==providers[j])return fail(err,errc::invalid_graph,i,"scaffold providers must be distinct");}
  uint64_t before[3]{};for(unsigned i=0;i<3;++i)before[i]=providers[i]->tracked_copy_bytes();
  memory_=budgets.owner;auto* raw=memory_->allocate(sizeof(state),err);if(!raw){memory_=nullptr;return false;}
  data_=::new(raw) state{budgets,limits};auto& s=*data_;
  meter work{limits.kernel,s.progress.work,s.progress.cancelled,err};
  bool done=[&]() noexcept {
    if(!work.take(2)||!s.source.share_from(source,err))return false;
    budgets.owner->note_copy(sizeof(void*));
    const rs_fold* roots[]{&s.source};buffer<rs_local_contributor_detail::backing_record> backing{*budgets.scratch,true};
    if(!rs_locus_trajectory_detail::access::observe_backings(roots,1,*budgets.scratch,backing,limits.kernel,s.progress.work,s.progress.cancelled,err))return false;
    for(const auto& row:backing)for(const auto* provider:providers){if(!work.take())return false;
      if(row.provider==provider)return fail(err,errc::invalid_graph,0,"scaffold provider aliases source backing");}
    if(!s.prepare(spec,err))return false;
    return s.search(err);
  }();
  // Even terminal/no-eligible-edge paths cross the invocation's final
  // cancellation boundary before any retained endpoint becomes public.
  if(!work.take(0))done=false;
  s.limits.kernel.cancellation={};
  bool usable=s.ready&&s.count&&!s.progress.cancelled&&(done||err.code==errc::resource_limit);
  s.progress.stop_error=err;
  if(s.progress.cancelled&&s.progress.stop_error.code==errc::none)
    s.progress.stop_error={errc::resource_limit,s.progress.work,"scaffold NNI cancelled"};
  s.progress.response_work=s.progress.work-s.progress.search_work;
  uint64_t copies{};
  for(unsigned i=0;i<3;++i){const auto now=providers[i]->tracked_copy_bytes();
    if(now<before[i]||!checked_add(copies,now-before[i],copies)){usable=false;fail(err,errc::overflow,i,"scaffold copy observation overflows");s.progress.stop_error=err;break;}}
  s.progress.copy_bytes=copies;report=s.progress;
  if(!usable){
    report.retained=report.score=report.ua=0;s.ready=false;
    auto* old=data_;data_=nullptr;old->~state();memory_->deallocate(old);memory_=nullptr;return false;
  }
  err={};return true;
}
bool rs_scaffold_nni::endpoint(uint64_t index,rs_scaffold_nni_endpoint& out,error& err) const noexcept {
  out={};if(!data_||!data_->ready||index>=data_->count)return fail(err,errc::invalid_graph,index,"scaffold endpoint is unavailable");
  const auto& value=data_->retained[size_t(index)];out={value.words.data(),value.words.size(),value.members.data(),value.members.size(),value.contextual_total,value.contextual_ua};return true;
}
bool rs_scaffold_nni::inspect(rs_scaffold_nni_metrics& out,error& err) const noexcept {
  out={};if(!data_||!data_->ready)return fail(err,errc::invalid_graph,0,"scaffold NNI owner is unavailable");out=data_->progress;return true;
}
} // namespace ogi_phylo
