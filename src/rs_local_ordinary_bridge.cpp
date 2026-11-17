#include "rs_local_ordinary_bridge_internal.hpp"
#include "rs_local_endpoint_decode_internal.hpp"
#include "rs_local_scaffold_response_internal.hpp"
#include "rs_spr_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
namespace response=rs_local_scaffold_detail;
using rs_context_detail::cost_row;
bool inside(const buffer<uint64_t>& enter,const buffer<uint64_t>& leave,uint64_t root,uint64_t id) noexcept {
  return enter[size_t(root)]<=enter[size_t(id)]&&enter[size_t(id)]<leave[size_t(root)];
}
template<class T> bool put(buffer<T>& out,const T& value,memory_budget& memory,meter& work) noexcept {
  if(!work.take()||!out.push(value,work.err))return false;
  memory.note_copy(sizeof(T));return true;
}
bool compare(byte_view a,byte_view b,int& result,meter& work) noexcept {
  const auto count=a.size<b.size?a.size:b.size;
  if((a.size&&!a.data)||(b.size&&!b.data))return fail(work.err,errc::invalid_graph,0,"ordinary bridge name/reference view is unavailable");
  for(size_t i=0;i<count;++i){
    if(!work.take())return false;
    if(a.data[i]!=b.data[i]){result=a.data[i]<b.data[i]?-1:1;return true;}
  }
  result=a.size<b.size?-1:a.size>b.size?1:0;return true;
}
bool rank_for(const rs_fold& carrier,byte_view name,uint64_t& rank,meter& work) noexcept {
  if(!name.size)return fail(work.err,errc::invalid_graph,0,"ordinary bridge needs complete nonempty leaf names");
  uint64_t first{},end=carrier.observations().leaf_count();
  while(first<end){const auto middle=first+(end-first)/2;int order{};
    if(!compare(carrier.name(middle),name,order,work))return false;
    if(order<0)first=middle+1;else end=middle;
  }
  if(first>=carrier.observations().leaf_count())return fail(work.err,errc::invalid_graph,0,"ordinary bridge full leaf name differs");
  int order{};if(!compare(carrier.name(first),name,order,work))return false;
  if(order)return fail(work.err,errc::invalid_graph,0,"ordinary bridge full leaf name differs");
  rank=first;return true;
}
bool children(const working_tree& tree,uint64_t id,uint64_t& a,uint64_t& b,meter& work) noexcept {
  if(id>=tree.node_slots()||!tree.node_at(id).active)return fail(work.err,errc::invalid_graph,id,"ordinary bridge node is unavailable");
  const auto& row=tree.node_at(id);a=b=none;uint64_t count{};
  for(auto edge=row.first_child;edge!=none;edge=tree.edge_at(edge).next){
    if(!work.take())return false;
    if(edge>=tree.edge_slots()||++count>2||!tree.edge_at(edge).active||tree.edge_at(edge).parent!=id)
      return fail(work.err,errc::unsupported,id,"ordinary bridge requires exact binary adjacency");
    const auto child=tree.edge_at(edge).child;
    if(child>=tree.node_slots()||!tree.node_at(child).active||tree.node_at(child).parent_edge!=edge)
      return fail(work.err,errc::invalid_graph,id,"ordinary bridge child ownership differs");
    if(count==1)a=child;else b=child;
  }
  if(count!=row.child_count||(row.kind==node_kind::leaf&&count)||
     (row.kind==node_kind::inner&&count!=2)||(row.kind==node_kind::ua&&count!=1))
    return fail(work.err,errc::unsupported,id,"ordinary bridge rejects polytomy/unary normalization changes");
  return true;
}
bool finish_copies(ordinary_bridge_metrics& report,memory_budget& owner,memory_budget& context,memory_budget& scratch,
    const uint64_t (&before)[3],error& err,bool done) noexcept {
  const memory_budget* providers[]{&owner,&context,&scratch};
  for(unsigned i=0;i<3;++i){const auto now=providers[i]->tracked_copy_bytes();
    if(now<before[i]||!checked_add(report.copy_bytes,now-before[i],report.copy_bytes))
      return fail(err,errc::overflow,i,"ordinary bridge copy accounting overflows");
  }
  report.completed=done;return done;
}
}

struct ordinary_bridge::cached_context {
  rs_context context;
  rs_local_endpoint_detail::context_profile profile;
  explicit cached_context(memory_budget& memory) noexcept:profile{memory}{}
};
ordinary_bridge::~ordinary_bridge(){
  for(auto* value:contexts_)if(value){value->~cached_context();context_owner_.deallocate(value);}
}
uint64_t ordinary_bridge::prepared_contexts() const noexcept {
  uint64_t count{};for(const auto* value:contexts_)count+=uint64_t(value!=nullptr);return count;
}
bool ordinary_bridge::select_part(const rs_fold& carrier,const values& model,uint64_t selected,
    rs_context_limits limits,ordinary_bridge_metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};
  struct copy_observation {
    ordinary_bridge_metrics& report;memory_budget* roles[3];uint64_t before[3]{};
    copy_observation(ordinary_bridge_metrics& r,memory_budget& a,memory_budget& b,memory_budget& c) noexcept
      :report{r},roles{&a,&b,&c}{for(unsigned i=0;i<3;++i)before[i]=roles[i]->tracked_copy_bytes();}
    ~copy_observation(){for(unsigned i=0;i<3;++i){const auto now=roles[i]->tracked_copy_bytes();
      if(now<before[i]||!checked_add(report.copy_bytes,now-before[i],report.copy_bytes))report.copy_bytes=__UINT64_MAX__;}}
  } copies{report,owner_,context_owner_,scratch_};
  const auto matches=[&](range requested,uint64_t cut) noexcept {
    ogi::span<const uint64_t> members{};if(!member_view(model,requested,members,err))return false;
    const auto* node=carrier.node(cut);if(!node||node->clade.count!=members.size())return false;
    auto cursor=carrier.begin_clade(cut);
    for(const auto expected:members){uint64_t actual{};if(!work.take()||!carrier.next_clade(cursor,actual)||expected!=actual)return false;}
    return true;
  };
  if(!ready_||!carrier_||!carrier.shares_backing(*carrier_)||selected>=ports_.size()||model.ports.size()!=ports_.size()||
     model.protected_members.size()+1!=protected_cuts_.size())
    return fail(err,errc::invalid_graph,selected,"ordinary preparation current carrier or PLAN support changed");
  if(!matches(model.primary,protected_cuts_[0]))return err.code!=errc::none?false:fail(err,errc::invalid_graph,selected,"ordinary primary support changed");
  for(size_t i=0;i<model.protected_members.size();++i)
    if(!matches(model.protected_members[i],protected_cuts_[i+1]))return err.code!=errc::none?false:fail(err,errc::invalid_graph,i,"ordinary protection support changed");
  for(size_t i=0;i<ports_.size();++i){const auto& old=ports_[i];const auto& current=model.ports[i];
    ogi::span<const uint64_t> members{};if(!member_view(model,current.members,members,err))return false;
    if(old.members.count!=members.size())return fail(err,errc::invalid_graph,i,"ordinary PLAN member support changed");
    for(size_t at=0;at<members.size();++at){if(!work.take())return false;
      if(support_members_[size_t(old.members.first)+at]!=members[at])return fail(err,errc::invalid_graph,i,"ordinary PLAN exact members changed");}
    if(!work.take()||old.role!=current.role||old.parent!=current.parent||old.depth!=current.depth||old.preorder!=current.preorder||
       (old.cut!=none&&!matches(current.members,old.cut)))
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,i,"ordinary PLAN member or ancestry support changed");
  }
  const auto& part=ports_[size_t(selected)];
  if(part.cut==none)return fail(err,errc::unsupported,selected,"ordinary selected optional part is absent");
  members_.clear();ogi::span<const uint64_t> members{};
  if(!member_view(model,model.ports[size_t(selected)].members,members,err))return false;
  for(const auto member:members)if(!put(members_,member,owner_,work))return false;
  part_=part.native;cut_=part.cut;active_context_=nullptr;
  if(contexts_[size_t(selected)]){active_context_=contexts_[size_t(selected)];report.context_reused=true;report.completed=work.take(0);return report.completed;}
  auto* allocation=context_owner_.allocate(sizeof(cached_context),err);if(!allocation)return false;
  auto* staged=::new(allocation) cached_context{context_owner_};
  auto remaining=limits;remaining.work.max_work-=report.work;rs_context_metrics prepared{};
  const bool ready=staged->profile.initialize(staged->context,carrier,cut_,context_owner_,scratch_,remaining,prepared,err);
  report.context_work=prepared.work;report.context_identity_objectives=uint64_t(prepared.classes_completed==carrier.observations().class_count());report.cancelled|=prepared.cancelled;
  if(!checked_add(report.work,prepared.work,report.work)||!ready||!work.take(0)){
    staged->~cached_context();context_owner_.deallocate(staged);return false;
  }
  contexts_[size_t(selected)]=active_context_=staged;owner_.note_copy(sizeof(cached_context*));
  report.completed=true;return true;
}

bool ordinary_bridge::initialize(const rs_fold& carrier,const values& model,uint64_t port,const graph& source,
    const working_tree& tree,rs_context_limits limits,ordinary_bridge_metrics& report,error& err,bool prepare_context) noexcept {
  report={};
  const uint64_t before[]{owner_.tracked_copy_bytes(),context_owner_.tracked_copy_bytes(),scratch_.tracked_copy_bytes()};
  meter work{limits,report.work,report.cancelled,err};
  const auto remaining=[&]() noexcept {auto result=limits;result.work.max_work=report.work<=limits.work.max_work?limits.work.max_work-report.work:0;return result;};
  const auto absorb=[&](uint64_t cost) noexcept {
    if(report.work>limits.work.max_work||cost>limits.work.max_work-report.work)
      return fail(err,errc::overflow,cost,"ordinary bridge dependency exceeded WORK");
    report.work+=cost;return true;
  };
  const bool done=[&]() noexcept {
    if(carrier_||ready_||!carrier.usable()||carrier.root()==none||!source.finalized||!source.memory||
       !tree.usable()||tree.trial_pending()||tree.source()!=&source||tree.anchor_provenance()||
       tree.node_slots()<source.nodes.size()||tree.edge_slots()<source.edges.size()||tree.root()!=source.root||
       tree.live_node_count()!=source.nodes.size()||tree.live_edge_count()!=source.edges.size()||
       model.ports.empty()||port>=model.ports.size()||model.leaves!=carrier.observations().leaf_count()||
       carrier.observations().physical_leaf_count()!=carrier.observations().leaf_count()||
       &owner_==&context_owner_||&owner_==&scratch_||&context_owner_==&scratch_||
       &owner_==source.memory||&context_owner_==source.memory||&scratch_==source.memory||
       &owner_==tree.memory()||&context_owner_==tree.memory()||&scratch_==tree.memory())
      return fail(err,errc::unsupported,port,"ordinary bridge needs a fresh binary noncondensed exact whole-carrier binding");
    carrier_=&carrier;source_=&source;
    for(size_t side=0;side<model.ports.size();++side){
      ogi::span<const uint64_t> members{};
      if(!member_view(model,model.ports[side].members,members,err)||members.size()<2||members.size()>=model.leaves)
        return fail(err,errc::invalid_graph,side,"ordinary enrichment needs proper complete-clade PLAN ports");
    }
    rs_tree incoming;load_options options{};options.memory=&owner_;rs_score_metrics observed{};
    if(!work.take())return false;
    const bool prepared=incoming.initialize(source,options,{remaining().work.max_work},observed,err);
    report.observation_work=observed.work;if(!absorb(observed.work)||!prepared||!work.take(0))return false;
    const auto leaves=carrier.observations().leaf_count(),sites=carrier.observations().site_count();
    if(sites>uint64_t(__INT32_MAX__))return fail(err,errc::unsupported,sites,"ordinary bridge coordinates exceed native genome positions");
    if(incoming.leaf_count()!=leaves||incoming.physical_leaf_count()!=leaves||incoming.site_count()!=sites)
      return fail(err,errc::unsupported,0,"ordinary bridge observation dimensions or condensed names differ");
    int identity{};
    if(!compare(incoming.reference_identity(),carrier.observations().reference_identity(),identity,work))return false;
    if(identity)return fail(err,errc::invalid_graph,0,"ordinary bridge reference identity differs");
    buffer<uint64_t> incoming_ranks{scratch_,true};buffer<uint8_t> seen_rank{scratch_,true};
    if(leaves>__SIZE_MAX__||!work.take()||!incoming_ranks.resize(size_t(leaves),err)||!seen_rank.resize(size_t(leaves),err))return false;
    for(uint64_t leaf=0;leaf<leaves;++leaf){uint64_t rank{};
      if(!rank_for(carrier,incoming.name(leaf),rank,work))return false;
      if(seen_rank[size_t(rank)])return fail(err,errc::invalid_graph,rank,"ordinary bridge repeats a logical name");
      if(!work.take(2))return false;
      seen_rank[size_t(rank)]=1;incoming_ranks[size_t(leaf)]=rank;scratch_.note_copy(sizeof(uint8_t)+sizeof(uint64_t));
    }
    buffer<uint64_t> incoming_by_rank{scratch_,true};
    if(!incoming_by_rank.resize(size_t(leaves),err))return false;
    for(uint64_t leaf=0;leaf<leaves;++leaf){if(!work.take())return false;
      incoming_by_rank[size_t(incoming_ranks[size_t(leaf)])]=leaf;}
    rs_compat_metrics compatible{};
    const bool compared=carrier.compatible_observations(incoming,scratch_,remaining().work,compatible,err,true);
    if(!checked_add(report.observation_work,compatible.work,report.observation_work)||!absorb(compatible.work)||!compared)return false;
    if(!compatible.compatible){
      switch(compatible.reason){
        case rs_compatibility::reference_states:
          return fail(err,errc::invalid_graph,compatible.reference_sites,"ordinary bridge reference states differ");
        case rs_compatibility::masks:
          // Sparse equality reports the category, not a raw mask coordinate.
          return fail(err,errc::unsupported,0,"ordinary bridge rejects ambiguous or changed original masks");
        case rs_compatibility::reference_identity:
          return fail(err,errc::invalid_graph,0,"ordinary bridge reference identity differs");
        case rs_compatibility::leaf_names:
          return fail(err,errc::invalid_graph,0,"ordinary bridge full leaf name differs");
        case rs_compatibility::policy:
          return fail(err,errc::unsupported,0,"ordinary bridge observation policy differs");
        case rs_compatibility::unknown:
          return fail(err,errc::invalid_graph,0,"ordinary bridge observation compatibility is unavailable");
        case rs_compatibility::compatible:
          return fail(err,errc::invalid_graph,0,"ordinary bridge observation comparison is inconsistent");
      }
    }
    const auto n=tree.node_slots();if(n>__SIZE_MAX__||!work.take()||!ranks_.resize(size_t(n),err)||
       !enter_.resize(size_t(n),err)||!leave_.resize(size_t(n),err)||!minimum_.resize(size_t(n),err)||
       !ancestor_.resize(size_t(n),err)||!parents_.resize(size_t(n),err)||!siblings_.resize(size_t(n),err)||!order_.reserve(size_t(n),err))return false;
    for(uint64_t id=0;id<n;++id){
      if(!work.take(2))return false;
      ranks_[size_t(id)]=enter_[size_t(id)]=none;owner_.note_copy(2*sizeof(uint64_t));
      const auto& node=tree.node_at(id);
      if(id>=source.nodes.size()){
        if(node.active)return fail(err,errc::invalid_graph,id,"ordinary bridge WORK has a changed active carrier");
        continue;
      }
      const auto& original=source.nodes[id];
      if(!node.active||node.source_node!=id||node.kind!=original.kind||node.child_count!=original.outgoing_count||
         node.genome.id!=original.genome.id||node.genome.count!=original.genome.count)
        return fail(err,errc::invalid_graph,id,"ordinary bridge WORK is not the supplied restored carrier");
      if(node.kind==node_kind::leaf){
        text_ref name{};
        if(original.sample_count==1)name=source.samples[original.samples_begin];
        else if(!original.sample_count&&original.compat_sample_present)name=original.compat_sample;
        else return fail(err,errc::unsupported,id,"ordinary bridge rejects condensed or unnamed terminals");
        uint64_t end{};if(!checked_add(name.offset,name.size,end)||end>source.strings.size())return fail(err,errc::invalid_graph,id,"ordinary bridge name range escapes source");
        if(original.sample_count==1&&original.compat_sample_present){
          const auto alias=original.compat_sample;uint64_t alias_end{};
          if(alias.size!=name.size||!checked_add(alias.offset,alias.size,alias_end)||alias_end>source.strings.size())
            return fail(err,errc::invalid_graph,id,"ordinary bridge compatibility name differs from full sample name");
          for(uint64_t at=0;at<name.size;++at){
            if(!work.take())return false;
            if(source.strings[name.offset+at]!=source.strings[alias.offset+at])
              return fail(err,errc::invalid_graph,id,"ordinary bridge compatibility name differs from full sample name");
          }
        }
        // Graph text tables can be segmented; compare through one bounded copy.
        buffer<uint8_t> text{scratch_,true};for(uint64_t at=0;at<name.size;++at)
          if(!put(text,source.strings[name.offset+at],scratch_,work))return false;
        if(!rank_for(carrier,{text.data(),text.size()},ranks_[size_t(id)],work))return false;
        owner_.note_copy(sizeof(uint64_t));
        uint64_t matched{};bool equal{};
        const bool projected=incoming.matches_genome(incoming_by_rank[size_t(ranks_[size_t(id)])],source.genome_storage,
            node.genome,remaining().work,matched,equal,err);
        if(!checked_add(report.observation_work,matched,report.observation_work)||!absorb(matched)||!projected)return false;
        if(!equal)return fail(err,errc::invalid_graph,id,"ordinary bridge sparse leaf genome differs from original masks");
      }
    }
    const auto boundary=tree.boundary();const auto& ua=source.nodes[source.root];
    if(boundary.storage!=&source.genome_storage||boundary.genome.id!=ua.genome.id||boundary.genome.count!=ua.genome.count||
       tree.node_at(tree.root()).kind!=node_kind::ua)
      return fail(err,errc::invalid_graph,0,"ordinary bridge fixed UA differs");
    for(uint64_t id=0;id<tree.edge_slots();++id){
      if(!work.take())return false;
      const auto& edge=tree.edge_at(id);
      if(id>=source.edges.size()){
        if(edge.active)return fail(err,errc::invalid_graph,id,"ordinary bridge WORK has changed active edges");
        continue;
      }
      const auto& original=source.edges[id];
      if(!edge.active||edge.parent!=original.parent||edge.child!=original.child)
        return fail(err,errc::invalid_graph,id,"ordinary bridge source/WORK edges differ");
    }
    buffer<uint64_t> pending{scratch_,true};if(!put(pending,tree.root(),scratch_,work))return false;
    while(!pending.empty()){
      if(!work.take())return false;
      const auto id=pending[pending.size()-1];pending.pop();
      if(id>=n||enter_[size_t(id)]!=none)return fail(err,errc::invalid_graph,id,"ordinary bridge traversal repeats a node");
      enter_[size_t(id)]=order_.size();owner_.note_copy(sizeof(uint64_t));if(!put(order_,id,owner_,work))return false;
      uint64_t left{},right{};if(!children(tree,id,left,right,work))return false;
      if(right!=none&&!put(pending,right,scratch_,work))return false;
      if(left!=none&&!put(pending,left,scratch_,work))return false;
    }
    if(order_.size()!=source.nodes.size())return fail(err,errc::invalid_graph,n,"ordinary bridge source has unreachable nodes");
    for(size_t at=order_.size();at-- >0;){
      if(!work.take(2))return false;
      const auto id=order_[at];uint64_t left{},right{};
      if(!children(tree,id,left,right,work))return false;
      minimum_[size_t(id)]=ranks_[size_t(id)];leave_[size_t(id)]=enter_[size_t(id)]+1;
      if(left!=none){minimum_[size_t(id)]=minimum_[size_t(left)];leave_[size_t(id)]=leave_[size_t(left)];}
      if(right!=none){if(minimum_[size_t(right)]<minimum_[size_t(id)])minimum_[size_t(id)]=minimum_[size_t(right)];if(leave_[size_t(right)]>leave_[size_t(id)])leave_[size_t(id)]=leave_[size_t(right)];}
      owner_.note_copy(2*sizeof(uint64_t));
    }
    rs_context_detail::fixed_tree fixed{scratch_};
    if(!rs_context_detail::prepare_tree(carrier,carrier.root(),carrier.root(),fixed,work))return false;
    buffer<uint64_t> fold_min{scratch_,true},native{scratch_,true};
    if(!work.take()||!fold_min.resize(fixed.nodes.size(),err)||!native.resize(fixed.nodes.size(),err))return false;
    for(size_t at=fixed.nodes.size();at-- >0;){const auto& row=fixed.nodes[at];
      if(!work.take())return false;
      if(row.logical_leaf!=none)fold_min[at]=row.logical_leaf;
      else{if(row.child_count!=2)return fail(err,errc::unsupported,at,"ordinary bridge current fold is not binary");
        const auto a=fold_min[size_t(fixed.children[size_t(row.children_begin)])],b=fold_min[size_t(fixed.children[size_t(row.children_begin+1)])];fold_min[at]=a<b?a:b;}
      scratch_.note_copy(sizeof(uint64_t));
    }
    uint64_t first{},unused{};if(!children(tree,tree.root(),first,unused,work))return false;
    native[0]=first;scratch_.note_copy(sizeof(uint64_t));
    for(size_t at=0;at<fixed.nodes.size();++at){
      if(!work.take())return false;
      const auto id=native[at];const auto& row=fixed.nodes[at];
      if(row.logical_leaf!=none){if(ranks_[size_t(id)]!=row.logical_leaf)return fail(err,errc::invalid_graph,id,"ordinary bridge carrier topology differs");}
      else{uint64_t a{},b{};if(!children(tree,id,a,b,work)||a==none||b==none)return fail(err,errc::invalid_graph,id,"ordinary bridge carrier topology is not binary");
        const auto left=fixed.children[size_t(row.children_begin)],right=fixed.children[size_t(row.children_begin+1)];
        if(minimum_[size_t(a)]!=fold_min[size_t(left)]){const auto swap=a;a=b;b=swap;}
        if(minimum_[size_t(a)]!=fold_min[size_t(left)]||minimum_[size_t(b)]!=fold_min[size_t(right)])return fail(err,errc::invalid_graph,id,"ordinary bridge clade topology differs");
        native[size_t(left)]=a;native[size_t(right)]=b;scratch_.note_copy(2*sizeof(uint64_t));}
    }
    buffer<uint8_t> protected_nodes{scratch_,true};if(!work.take()||!protected_nodes.resize(size_t(n),err))return false;
    const auto bind=[&](range members,bool required,uint64_t& found,uint64_t& native_part) noexcept {
      found=native_part=none;ogi::span<const uint64_t> wanted{};
      if(!member_view(model,members,wanted,err))return false;
      if(wanted.empty())return fail(err,errc::invalid_graph,0,"ordinary bridge required member set is empty");
      for(size_t at=0;at<fixed.nodes.size();++at){
        if(!work.take())return false;
        const auto form=fixed.nodes[at].source;const auto* node=carrier.node(form);
        if(!node||node->clade.count!=wanted.size())continue;
        auto cursor=carrier.begin_clade(form);bool same=true;
        for(size_t member=0;member<wanted.size();++member){uint64_t rank{};if(!work.take())return false;
          if(!carrier.next_clade(cursor,rank)||rank!=wanted[member]){same=false;break;}}
        if(!same)continue;
        found=form;native_part=native[at];
        if(required){protected_nodes[size_t(native_part)]=1;scratch_.note_copy(sizeof(uint8_t));}
        return true;
      }
      return !required||fail(err,errc::invalid_graph,0,"ordinary bridge required members lack a complete-clade seam");
    };
    if(!ports_.reserve(model.ports.size(),err)||!contexts_.resize(model.ports.size(),err))return false;
    for(const auto& row:model.ports){port_binding bound{};bound.parent=row.parent;bound.role=row.role;
      bound.depth=row.depth;bound.preorder=row.preorder;bound.members={support_members_.size(),row.members.count};
      ogi::span<const uint64_t> members{};if(!member_view(model,row.members,members,err))return false;
      for(const auto member:members)if(!put(support_members_,member,owner_,work))return false;
      if(!bind(row.members,row.role==rs_conditional_port_role::mandatory,bound.cut,bound.native)||
         !put(ports_,bound,owner_,work))return false;
    }
    uint64_t required{},native_required{};
    if(!bind(model.primary,true,required,native_required)||!put(protected_cuts_,required,owner_,work))return false;
    for(const auto protection:model.protected_members)
      if(!bind(protection,true,required,native_required)||!put(protected_cuts_,required,owner_,work))return false;
    part_=ports_[size_t(port)].native;cut_=ports_[size_t(port)].cut;
    if(part_==none)return fail(err,errc::unsupported,port,"ordinary enrichment selected optional part is absent from current carrier");
    for(const auto id:order_){
      if(!work.take())return false;
      const auto edge=tree.node_at(id).parent_edge;
      const auto parent=edge==none?none:tree.edge_at(edge).parent;
      ancestor_[size_t(id)]=parent==none?none:(protected_nodes[size_t(parent)]?parent:ancestor_[size_t(parent)]);
      parents_[size_t(id)]=parent;siblings_[size_t(id)]=none;
      if(parent!=none&&tree.node_at(parent).child_count==2){uint64_t a{},b{};
        if(!children(tree,parent,a,b,work))return false;
        siblings_[size_t(id)]=a==id?b:a;
      }
      owner_.note_copy(3*sizeof(uint64_t));
    }
    ready_=true;
    if(prepare_context){ordinary_bridge_metrics selected{};
      const bool chosen=select_part(carrier,model,port,remaining(),selected,err);
      report.context_work=selected.context_work;report.context_identity_objectives=selected.context_identity_objectives;
      report.cancelled|=selected.cancelled;
      if(!absorb(selected.work)||!chosen)return false;
    }
    return true;
  }();
  const bool published=finish_copies(report,owner_,context_owner_,scratch_,before,err,done);
  if(!published)ready_=false;
  return published;
}

bool ordinary_bridge::source_eligible(uint64_t src) const noexcept {
  return ready_&&src<ranks_.size()&&src!=part_&&inside(enter_,leave_,part_,src);
}
bool ordinary_bridge::context_baseline(uint64_t& total,uint64_t& ua,error& err) const noexcept {
  rs_context_metrics context{};
  if(!ready_||!active_context_||!active_context_->context.inspect(context,err)||!context.prepared)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"ordinary bridge context is unavailable");
  total=context.identity_total;ua=context.baseline_ua;return true;
}
bool ordinary_bridge::legal(uint64_t src,uint64_t dst) const noexcept {
  if(!ready_||src>=ranks_.size()||dst>=ranks_.size()||src==part_||!inside(enter_,leave_,part_,src)||
     !inside(enter_,leave_,part_,dst)||inside(enter_,leave_,src,dst))return false;
  const auto parent=parents_[size_t(src)];if(parent==none)return false;
  if(dst==parent)return false;
  if(dst==siblings_[size_t(src)])return false;
  return rs_spr_detail::preserves_clades(ancestor_[size_t(src)],ancestor_[size_t(dst)],src,dst,enter_.data(),leave_.data());
}

bool ordinary_bridge::capture(const working_tree& pending,const spr_result& move,endpoint& endpoint,
    rs_context_limits limits,ordinary_bridge_metrics& report,error& err) const noexcept {
  report={};const uint64_t before[]{owner_.tracked_copy_bytes(),context_owner_.tracked_copy_bytes(),scratch_.tracked_copy_bytes()};
  meter work{limits,report.work,report.cancelled,err};
  const bool done=[&]() noexcept {
    if(!ready_||&endpoint.memory!=&owner_||pending.source()!=source_||!pending.trial_pending()||pending.root()!=source_->root||!legal(move.src,move.dst))
      return fail(err,errc::invalid_graph,0,"ordinary bridge capture needs its legal current pending trial");
    const auto root=move.dst==part_?move.new_parent:(move.suppressed&&move.old_parent==part_?move.bridge_child:part_);
    uint64_t count{};if(!checked_mul(members_.size(),2,count)||!count||count-1>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"ordinary bridge compact part extent overflows");
    --count;rs_materialize_detail::tree local{scratch_};buffer<uint64_t> native{scratch_,true},minimum{scratch_,true},todo{scratch_,true},words{scratch_,true};
    buffer<uint8_t> seen{scratch_,true};if(!work.take()||!seen.resize(members_.size(),err)||!native.reserve(size_t(count),err)||
       !local.nodes.reserve(size_t(count),err)||!minimum.resize(size_t(count),err)||!put(native,root,scratch_,work))return false;
    for(size_t at=0;at<native.size();++at){
      if(!work.take())return false;
      const auto id=native[at];uint64_t a{},b{};if(!children(pending,id,a,b,work))return false;
      rs_materialize_detail::node row{};
      if(pending.node_at(id).kind==node_kind::leaf){
        if(id>=ranks_.size()||ranks_[size_t(id)]==none)return fail(err,errc::invalid_graph,id,"ordinary bridge trial introduced a terminal");
        const auto rank=ranks_[size_t(id)];size_t first{},end=members_.size();
        while(first<end){
          if(!work.take())return false;
          const auto mid=first+(end-first)/2;if(members_[mid]<rank)first=mid+1;else end=mid;
        }
        if(first==members_.size()||members_[first]!=rank||seen[first])return fail(err,errc::invalid_graph,rank,"ordinary bridge trial part membership differs");
        seen[first]=1;scratch_.note_copy(sizeof(uint8_t));row.logical_leaf=rank;
      }else{
        if(pending.node_at(id).kind!=node_kind::inner||a==none||b==none||native.size()>count-2)
          return fail(err,errc::invalid_graph,id,"ordinary bridge trial part is not an exact binary tree");
        row.children_begin=local.children.size();row.child_count=2;
        if(!put(local.children,uint64_t(native.size()),scratch_,work)||!put(local.children,uint64_t(native.size()+1),scratch_,work)||
           !put(native,a,scratch_,work)||!put(native,b,scratch_,work))return false;
      }
      if(!put(local.nodes,row,scratch_,work))return false;
      ++report.captured_nodes;
    }
    if(local.nodes.size()!=count)return fail(err,errc::invalid_graph,local.nodes.size(),"ordinary bridge captured part extent differs");
    for(const auto present:seen){
      if(!work.take())return false;
      if(!present)return fail(err,errc::invalid_graph,0,"ordinary bridge trial omitted a logical name");
    }
    for(size_t at=local.nodes.size();at-- >0;){
      if(!work.take())return false;
      const auto& row=local.nodes[at];
      if(row.logical_leaf!=none)minimum[at]=row.logical_leaf;
      else{const auto a=minimum[size_t(local.children[size_t(row.children_begin)])],b=minimum[size_t(local.children[size_t(row.children_begin+1)])];minimum[at]=a<b?a:b;}
      scratch_.note_copy(sizeof(uint64_t));}
    if(!put(todo,uint64_t{0},scratch_,work))return false;
    while(!todo.empty()){
      if(!work.take())return false;
      const auto id=todo[todo.size()-1];todo.pop();const auto& row=local.nodes[size_t(id)];
      if(row.logical_leaf!=none){if(!put(words,uint64_t{0},scratch_,work)||!put(words,row.logical_leaf,scratch_,work))return false;}
      else{auto a=local.children[size_t(row.children_begin)],b=local.children[size_t(row.children_begin+1)];if(minimum[size_t(b)]<minimum[size_t(a)]){const auto value=a;a=b;b=value;}
        if(!put(words,uint64_t{1},scratch_,work)||!put(words,uint64_t{0},scratch_,work)||!put(todo,b,scratch_,work)||!put(todo,a,scratch_,work))return false;}
    }
    return endpoint.assign({words.data(),words.size()},{members_.data(),members_.size()},0,0,limits,report.work,report.cancelled,err)&&work.take(0);
  }();
  return finish_copies(report,owner_,context_owner_,scratch_,before,err,done);
}

bool ordinary_bridge::score(endpoint& endpoint,rs_context_limits limits,ordinary_bridge_metrics& report,error& err) const noexcept {
  report={};const uint64_t before[]{owner_.tracked_copy_bytes(),context_owner_.tracked_copy_bytes(),scratch_.tracked_copy_bytes()};
  meter work{limits,report.work,report.cancelled,err};
  const bool done=[&]() noexcept {
    if(!ready_||&endpoint.memory!=&owner_||endpoint.members.size()!=members_.size())return fail(err,errc::invalid_graph,0,"ordinary bridge score has a different part");
    for(size_t at=0;at<members_.size();++at){
      if(!work.take())return false;
      if(endpoint.members[at]!=members_[at])return fail(err,errc::invalid_graph,at,"ordinary bridge endpoint members differ");
    }
    rs_materialize_detail::tree local{scratch_};
    if(!rs_local_endpoint_detail::decode_key({endpoint.words.data(),endpoint.words.size()},{endpoint.members.data(),endpoint.members.size()},
        local,scratch_,limits,report.work,report.cancelled,err))return false;
    buffer<cost_row> rows{scratch_,true};if(!work.take()||!rows.resize(local.nodes.size(),err))return false;
    response::score total{};const auto classes=carrier_->observations().class_count();
    for(uint64_t cls=0;cls<classes;++cls){
      if(!work.take())return false;
      const auto* bound=active_context_?active_context_->context.row(cls):nullptr;const auto* free=active_context_?active_context_->profile.row(cls):nullptr;const auto* info=carrier_->observations().class_info(cls);
      if(!bound||!free||!info||bound->class_id!=cls||bound->weight!=info->weight||bound->reference!=info->reference)
        return fail(err,errc::invalid_graph,cls,"ordinary bridge exact context class differs");
      for(size_t at=local.nodes.size();at-- >0;){
        if(!work.take())return false;
        const auto& row=local.nodes[at];
        if(row.logical_leaf!=none){uint8_t mask{};if(!work.take()||!carrier_->mask(row.logical_leaf,info->representative_site,mask,err))return false;
          if(!mask||mask>15)return fail(err,errc::invalid_graph,row.logical_leaf,"ordinary bridge endpoint mask is invalid");
          for(unsigned base=0;base<4;++base){
            if(!work.take())return false;
            rows[at].cost[base]=(mask&(1U<<base))?0:none;
          }
        }
        else{
          if(row.child_count!=2)return fail(err,errc::invalid_graph,at,"ordinary bridge endpoint is not binary");
          if(!response::joined(rows[size_t(local.children[size_t(row.children_begin)])],rows[size_t(local.children[size_t(row.children_begin+1)])],rows[at],work))return false;
        }
        scratch_.note_copy(sizeof(cost_row));
      }
      uint64_t fixed=none,open=none;
      for(unsigned base=0;base<4;++base){uint64_t g{},f{},o{};
        if(!response::attached(*free,base,g,work)||!work.take(2)||!rs_context_detail::sum_cost(rows[0].cost[base],bound->incoming[base],f,err)||
           !rs_context_detail::sum_cost(rows[0].cost[base],g,o,err))return false;
        if(f<fixed)fixed=f;
        if(o<open)open=o;
      }
      if(!response::weighted(fixed,open,0,info->weight,total,work))return false;
    }
    report.conditional_objectives=1;
    if(!work.take(2))return false;
    endpoint.contextual_total=total.total;endpoint.contextual_ua=total.ua;endpoint.memory.note_copy(2*sizeof(uint64_t));return true;
  }();
  return finish_copies(report,owner_,context_owner_,scratch_,before,err,done);
}
}
