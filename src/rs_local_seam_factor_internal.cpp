#include "rs_local_seam_factor_internal.hpp"
#include <ogi/fallible_sort_u64.hpp>
namespace ogi_phylo::rs_local_contributor_detail {
bool has_whole_envelope(const values& model) noexcept {
  if(!model.leaves||model.band.max_leaves!=model.leaves||model.ports.empty()||model.outside.size()!=1)return false;
  const auto& root=model.ports[0];const auto& outside=model.outside[0];
  return root.members.count==model.leaves&&root.parent==none&&root.depth==1&&
    root.role==rs_conditional_port_role::mandatory&&outside.kind==rs_conditional_annotation_kind::selected_reference&&
    outside.value==0&&!outside.left&&!outside.right;
}
namespace {
bool add(uint64_t& total,uint64_t value,error& err) noexcept {return checked_add(total,value,total)||fail(err,errc::overflow,0,"whole seam factor counter overflows");}
template<class T> bool put(buffer<T>& out,const T& value,memory_budget& memory,meter& work) noexcept {
  if(!work.take()||!out.push(value,work.err))return false;
  memory.note_copy(sizeof(T));return true;
}
bool shift(rs_conditional_annotation& node,meter& work) noexcept {
  if(node.kind==rs_conditional_annotation_kind::selected_reference){if(!work.take()||node.value==none)return false;++node.value;}return true;
}
}
bool factor_whole_envelope(const values& source,const rs_fold& carrier,values& out,memory_budget& scratch,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};
  if(&source==&out||&out.memory==&scratch||!out.ports.empty()||!out.nodes.empty()||!out.members.empty()||
     !out.partitions.empty()||!out.contexts.empty()||!out.protected_members.empty()||!out.outside.empty()||
     !carrier.usable()||carrier.observations().leaf_count()!=source.leaves)
    return fail(err,errc::invalid_graph,0,"whole seam factor needs a fresh private output and exact carrier");
  const auto remaining=[&]() noexcept {auto next=limits;next.work.max_work=report.work<=limits.work.max_work?limits.work.max_work-report.work:0;return next;};
  const auto absorb=[&](const metrics& nested) noexcept {report.cancelled|=nested.cancelled;return add(report.work,nested.work,err);};
  metrics checked{};const bool valid=validate(source,scratch,remaining(),checked,err);if(!absorb(checked)||!valid)return false;
  if(has_whole_envelope(source)){metrics copied{};const bool okay=copy(out,source,remaining(),copied,err);if(!absorb(copied)||!okay)return false;report.completed=true;return true;}
  if(source.outside.empty()||source.revision==none)return fail(err,errc::invalid_graph,0,"whole seam factor outside or revision is invalid");
  const auto root=source.outside.size()-1;const auto& top=source.outside[root];
  if(top.kind!=rs_conditional_annotation_kind::binary||top.left>=root||top.right>=root||top.left==top.right)
    return fail(err,errc::invalid_graph,root,"whole seam factor outside has no binary root");
  const auto before=out.memory.tracked_copy_bytes();
  out.band=source.band;out.band.max_leaves=source.leaves;out.limits=source.limits;out.revision=source.revision+1;
  out.leaves=source.leaves;out.sites=source.sites;out.classes=source.classes;out.legacy_origins=source.legacy_origins;out.primary=source.primary;
  for(const auto member:source.members)if(!put(out.members,member,out.memory,work))return false;
  for(const auto members:source.protected_members)if(!put(out.protected_members,members,out.memory,work))return false;
  range all{out.members.size(),source.leaves};
  for(uint64_t leaf=0;leaf<source.leaves;++leaf)if(!put(out.members,leaf,out.memory,work))return false;
  partition root_partition{};root_partition.contexts[0]={0,1};root_partition.contexts[1]={1,1};
  buffer<uint8_t> reached{scratch,true};buffer<uint64_t> pending{scratch,true},mapped{scratch,true},members{scratch,true};
  if(!reached.resize(source.outside.size(),err)||!mapped.resize(source.outside.size(),err))return false;
  for(unsigned side=0;side<2;++side){
    for(auto& entry:reached){if(!work.take())return false;entry=0;scratch.note_copy(1);}pending.clear();members.clear();
    if(!put(pending,side?top.right:top.left,scratch,work))return false;
    while(!pending.empty()){
      if(!work.take())return false;
      const auto id=pending[pending.size()-1];pending.pop();
      if(id>=root||reached[size_t(id)])return fail(err,errc::invalid_graph,id,"whole seam factor outside repeats an annotation");
      reached[size_t(id)]=1;scratch.note_copy(1);const auto& node=source.outside[size_t(id)];
      if(node.kind==rs_conditional_annotation_kind::binary){if(node.left>=id||node.right>=id||node.left==node.right)return fail(err,errc::invalid_graph,id,"whole seam factor outside dependencies differ");
        if(!put(pending,node.right,scratch,work)||!put(pending,node.left,scratch,work))return false;}
      else if(node.kind==rs_conditional_annotation_kind::logical_leaf){if(!put(members,node.value,scratch,work))return false;}
      else if(node.kind==rs_conditional_annotation_kind::selected_reference){
        if(node.value>=source.ports.size())return fail(err,errc::invalid_graph,node.value,"whole seam factor outside port is invalid");
        const auto set=source.ports[size_t(node.value)].members;if(!valid_range(set,source.members.size()))return fail(err,errc::invalid_graph,node.value,"whole seam factor member span is invalid");
        for(uint64_t m=0;m<set.count;++m)if(!put(members,source.members[size_t(set.first+m)],scratch,work))return false;
      }else return fail(err,errc::invalid_graph,id,"whole seam factor annotation kind is invalid");
    }
    struct ordering {meter& work;};ordering ordered{work};
    const auto compare=[](void* state,uint64_t a,uint64_t b,int& result) noexcept {auto& input=*static_cast<ordering*>(state);if(!input.work.take())return false;result=a<b?-1:a>b?1:0;return true;};
    if(!ogi::fallible_sort_u64(members.data(),members.size(),compare,&ordered))return false;
    root_partition.members[side]={out.members.size(),members.size()};
    for(size_t m=0;m<members.size();++m){if((m&&members[m-1]>=members[m])||!put(out.members,members[m],out.memory,work))return err.code!=errc::none?false:fail(err,errc::invalid_graph,m,"whole seam factor side members repeat");}
    context next{};next.nodes.first=out.nodes.size();
    for(uint64_t id=0;id<root;++id){if(!work.take())return false;if(!reached[size_t(id)])continue;
      auto node=source.outside[size_t(id)];if(!shift(node,work))return false;
      if(node.kind==rs_conditional_annotation_kind::binary){node.left=mapped[size_t(node.left)];node.right=mapped[size_t(node.right)];}
      mapped[size_t(id)]=out.nodes.size()-next.nodes.first;scratch.note_copy(sizeof(uint64_t));
      if(!put(out.nodes,node,out.memory,work))return false;
    }
    next.nodes.count=out.nodes.size()-next.nodes.first;
    if(!next.nodes.count||!put(out.contexts,next,out.memory,work))return false;
  }
  if(!put(out.partitions,root_partition,out.memory,work))return false;
  port new_root{all,{0,1},none,1,0,out.revision,out.revision,rs_conditional_port_role::mandatory};
  if(!put(out.ports,new_root,out.memory,work))return false;
  const auto node_offset=out.nodes.size();
  for(auto node:source.nodes){if(!shift(node,work)||!put(out.nodes,node,out.memory,work))return false;}
  for(auto context:source.contexts){if(!checked_add(context.nodes.first,node_offset,context.nodes.first))return fail(err,errc::overflow,0,"whole seam factor node offset overflows");if(!put(out.contexts,context,out.memory,work))return false;}
  for(auto part:source.partitions){for(auto& contexts:part.contexts)if(!checked_add(contexts.first,2,contexts.first))return fail(err,errc::overflow,0,"whole seam factor context offset overflows");if(!put(out.partitions,part,out.memory,work))return false;}
  for(auto row:source.ports){if(row.parent==none)row.parent=0;else if(!checked_add(row.parent,1,row.parent))return fail(err,errc::overflow,0,"whole seam factor parent offset overflows");
    if(!checked_add(row.depth,1,row.depth)||!checked_add(row.partitions.first,1,row.partitions.first))return fail(err,errc::overflow,0,"whole seam factor port coordinate overflows");
    row.compiled_revision=out.revision;if(!put(out.ports,row,out.memory,work))return false;}
  if(!put(out.outside,rs_conditional_annotation{rs_conditional_annotation_kind::selected_reference,0,0,0},out.memory,work))return false;
  checked={};const bool final=validate(out,scratch,remaining(),checked,err);if(!absorb(checked)||!final||!work.take(0))return false;
  report.copy_bytes=out.memory.tracked_copy_bytes()-before;report.ports=out.ports.size();report.partitions=out.partitions.size();report.contexts=out.contexts.size();report.nodes=out.nodes.size();report.members=out.members.size();report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
