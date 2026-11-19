#include <ogi_phylo/rs_local_repartition.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_selected_contexts_internal.hpp"
#include "rs_local_expression_internal.hpp"

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
namespace context=rs_context_detail;
using control=rs_conditional_chart_detail::configuration_access;
constexpr uint64_t none=__UINT64_MAX__;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
bool add(uint64_t& out,uint64_t amount,error& err) noexcept {
  return checked_add(out,amount,out)||fail(err,errc::overflow,amount,"repartition accounting overflows");
}
template<class S> struct operation {
  S& state;rs_context_limits kernel;uint64_t entry,limit;bool& cancelled;error& err;
  operation(S& s,rs_context_limits k,const rs_context_limits& held,bool& c,error& e,uint64_t begin) noexcept
    :state{s},kernel{k},entry{begin},limit{k.work.max_work},cancelled{c},err{e}{
    // The private staged model is not populated yet; use the live captured
    // ceiling explicitly instead of reading that model's default limits.
    kernel.max_classes=minimum(kernel.max_classes,minimum(held.max_classes,s.cursor.policy.search.local.kernel.max_classes));
    kernel.tile_classes=minimum(kernel.tile_classes,minimum(held.tile_classes,s.cursor.policy.search.local.kernel.tile_classes));
    limit=minimum(limit,minimum(held.work.max_work,s.cursor.policy.search.local.kernel.work.max_work));
    if(s.cursor.session.initialized){const auto& session=s.cursor.session;
      const auto used=entry-session.work_entry;limit=minimum(limit,session.progress.work_limit-used);}
  }
  rs_context_limits remaining() const noexcept {
    auto out=kernel;const auto used=state.cursor.acquisition.spent-entry;
    out.work.max_work=state.cursor.remaining(local::work_role::acquisition,used<=limit?limit-used:0);return out;
  }
  bool absorb(uint64_t cost,uint64_t& phase,bool stopped=false) noexcept {
    cancelled|=stopped;
    if(cost>remaining().work.max_work)return fail(err,errc::overflow,cost,"repartition phase exceeds admitted WORK");
    return state.cursor.absorb(local::work_role::acquisition,cost,err)&&add(phase,cost,err);
  }
  bool take(uint64_t& phase,uint64_t count=1) noexcept {
    uint64_t cost{};bool stopped{};local::meter work{remaining(),cost,stopped,err};const bool okay=work.take(count);
    return absorb(cost,phase,stopped)&&okay;
  }
};
template<class T,class O> bool append(buffer<T>& bank,const T& value,memory_budget& memory,O& op,uint64_t& phase) noexcept {
  if(!op.take(phase)||!bank.push(value,op.err))return false;
  memory.note_copy(sizeof(T));return true;
}
template<class T,class O> bool copy_bank(buffer<T>& out,const buffer<T>& in,memory_budget& memory,O& op,uint64_t& phase) noexcept {
  if(!out.reserve(in.size(),op.err))return false;
  for(const auto& value:in)if(!append(out,value,memory,op,phase))return false;
  return true;
}
bool valid_kernel(rs_context_limits k) noexcept {
  return k.work.max_work&&k.max_classes&&k.tile_classes&&k.tile_classes<=64;
}
template<class O> bool children(const rs_fold& source,uint64_t cut,uint64_t (&out)[2],O& op,uint64_t& phase) noexcept {
  if(!op.take(phase))return false;
  const auto* node=source.node(cut);
  if(!node||node->logical_leaf!=none||node->partition_count!=1)
    return fail(op.err,errc::unsupported,cut,"repartition requires an exact fixed binary internal clade");
  const auto* part=source.partition(node->partitions_begin);
  if(!part||part->slot_count!=2)return fail(op.err,errc::unsupported,cut,"repartition needs two exact current children");
  for(unsigned side=0;side<2;++side){if(!op.take(phase))return false;
    const auto* slot=source.slot(part->slots_begin+side);
    if(!slot||slot->alternative_count!=1)return fail(op.err,errc::unsupported,cut,"repartition needs fixed current child slots");
    out[side]=source.alternative(slot->alternatives_begin);
    if(out[side]>=cut||!source.node(out[side]))return fail(op.err,errc::invalid_graph,cut,"repartition child order is invalid");
  }return true;
}
template<class O> bool clade_members(const rs_fold& source,uint64_t cut,local::values& out,local::range& range,O& op,uint64_t& phase) noexcept {
  const auto* node=source.node(cut);if(!node)return fail(op.err,errc::invalid_graph,cut,"repartition clade is absent");
  range={out.members.size(),node->clade.count};auto cursor=source.begin_clade(cut);uint64_t member{},previous=none;
  for(uint64_t i=0;i<range.count;++i){if(!op.take(phase))return false;
    if(!source.next_clade(cursor,member)||(i&&member<=previous)||member>=out.leaves)
      return fail(op.err,errc::invalid_graph,cut,"repartition clade membership is not exact and canonical");
    if(!append(out.members,member,out.memory,op,phase))return false;
    previous=member;
  }
  if(!op.take(phase))return false;
  return !source.next_clade(cursor,member)||fail(op.err,errc::invalid_graph,cut,"repartition clade membership exceeds its extent");
}
// Iterative postorder keeps stack use bounded independently of tree depth.
template<class O> bool fixed_context(const rs_fold& source,uint64_t cut,local::values& out,memory_budget& scratch,O& op,uint64_t& phase) noexcept {
  struct frame {uint64_t cut{},child[2]{},left{};uint8_t stage{};};
  buffer<frame> stack{scratch,true};local::context context{};context.nodes.first=out.nodes.size();
  context.first_origin=none;context.origin_preorder=cut;
  if(!append(stack,frame{cut},scratch,op,phase))return false;
  uint64_t result{};
  while(!stack.empty()){
    if(!op.take(phase))return false;
    auto& current=stack[stack.size()-1];const auto* node=source.node(current.cut);
    if(!node)return fail(op.err,errc::invalid_graph,current.cut,"repartition subtree node is absent");
    if(node->logical_leaf!=none){
      result=out.nodes.size()-context.nodes.first;
      if(!append(out.nodes,rs_conditional_annotation{rs_conditional_annotation_kind::logical_leaf,node->logical_leaf,0,0},out.memory,op,phase))return false;
      stack.pop();continue;
    }
    if(!current.stage){
      if(!children(source,current.cut,current.child,op,phase))return false;
      current.stage=1;scratch.note_copy(sizeof(uint8_t));const auto child=current.child[0];
      if(!append(stack,frame{child},scratch,op,phase))return false;
    }else if(current.stage==1){
      current.left=result;current.stage=2;scratch.note_copy(sizeof(uint64_t)+sizeof(uint8_t));const auto child=current.child[1];
      if(!append(stack,frame{child},scratch,op,phase))return false;
    }else{
      const rs_conditional_annotation binary{rs_conditional_annotation_kind::binary,0,current.left,result};
      result=out.nodes.size()-context.nodes.first;
      if(!append(out.nodes,binary,out.memory,op,phase))return false;
      stack.pop();
    }
  }
  context.nodes.count=out.nodes.size()-context.nodes.first;
  return append(out.contexts,context,out.memory,op,phase);
}
template<class O> bool old_partition(const local::values& old,const local::partition& part,local::values& out,O& op,uint64_t& phase) noexcept {
  auto copied=part;
  for(unsigned side=0;side<2;++side){copied.contexts[side]={out.contexts.size(),part.contexts[side].count};
    for(uint64_t i=0;i<part.contexts[side].count;++i){
      if(!op.take(phase))return false;
      auto context=old.contexts[size_t(part.contexts[side].first+i)];
      const auto input=context.nodes;context.nodes.first=out.nodes.size();
      for(uint64_t n=0;n<input.count;++n)
        if(!append(out.nodes,old.nodes[size_t(input.first+n)],out.memory,op,phase))return false;
      if(!append(out.contexts,context,out.memory,op,phase))return false;
    }
  }return append(out.partitions,copied,out.memory,op,phase);
}
template<class O> bool construct(const local::values& old,const rs_fold& carrier,uint64_t parent,
    const uint64_t (&cuts)[2],const rs_conditional_chart_builder& input,const rs_local_repartition_limits& policy,
    local::values& out,memory_budget& scratch,O& op,rs_local_repartition_metrics& report) noexcept {
  if(!op.take(report.staging_work))return false;
  out.band=old.band;out.limits=old.limits;out.limits.kernel.cancellation={};out.primary=old.primary;
  out.leaves=old.leaves;out.sites=old.sites;out.classes=old.classes;out.legacy_origins=old.legacy_origins;
  if(!checked_add(old.revision,1,out.revision))return fail(op.err,errc::overflow,old.revision,"repartition revision is exhausted");
  if(!old.expressions.nodes.empty()){
    local::expression_metrics copied{};uint64_t base{};
    const rs_induced_limits limits{op.remaining(),policy.rich_child.max_nodes,policy.rich_child.max_edges};
    const bool retained=local::append_expressions(old.expressions,out.expressions,limits,copied,base,op.err);
    if(!op.absorb(copied.work,report.staging_work,copied.cancelled)||!retained)return false;
    if(base)return fail(op.err,errc::invalid_graph,base,"repartition expression identity base differs");
  }
  if(!copy_bank(out.members,old.members,out.memory,op,report.staging_work)||
     !copy_bank(out.protected_members,old.protected_members,out.memory,op,report.staging_work)||
     !copy_bank(out.outside,old.outside,out.memory,op,report.staging_work))return false;
  local::range members[2]{};
  for(unsigned side=0;side<2;++side)
    if(!clade_members(carrier,cuts[side],out,members[side],op,report.staging_work))return false;
  for(size_t p=0;p<old.ports.size();++p){auto port=old.ports[p];port.partitions.first=out.partitions.size();
    if(p==parent){
      local::partition identity{};
      for(unsigned side=0;side<2;++side){identity.members[side]=members[side];identity.contexts[side]={out.contexts.size(),1};
        local::context context{{out.nodes.size(),1},none,cuts[side]};
        if(!append(out.nodes,rs_conditional_annotation{rs_conditional_annotation_kind::selected_reference,uint64_t(old.ports.size()+side),0,0},out.memory,op,report.staging_work)||
           !append(out.contexts,context,out.memory,op,report.staging_work))return false;
      }
      if(!append(out.partitions,identity,out.memory,op,report.staging_work))return false;
      ++port.partitions.count;port.family_revision=port.compiled_revision=out.revision;
    }
    const auto span=old.ports[p].partitions;
    for(uint64_t i=0;i<span.count;++i){
      if(!old_partition(old,old.partitions[size_t(span.first+i)],out,op,report.staging_work))return false;
      ++report.old_partitions_preserved;
    }
    if(!append(out.ports,port,out.memory,op,report.staging_work))return false;
  }
  for(unsigned side=0;side<2;++side){
    uint64_t grandchildren[2]{};if(!children(carrier,cuts[side],grandchildren,op,report.staging_work))return false;
    local::port port{};port.members=members[side];port.partitions={out.partitions.size(),1};port.parent=parent;
    port.depth=old.ports[size_t(parent)].depth+1;port.preorder=cuts[side];port.role=rs_conditional_port_role::optional;
    port.family_revision=port.compiled_revision=out.revision;local::partition partition{};
    if(policy.family==rs_local_repartition_family::rich_children){
      rs_induced_grammar restricted;auto kernel=op.remaining();
      kernel.work.max_work=minimum(kernel.work.max_work,report.rich_child_work<=policy.rich_child.kernel.work.max_work?
        policy.rich_child.kernel.work.max_work-report.rich_child_work:0);
      kernel.max_classes=minimum(kernel.max_classes,policy.rich_child.kernel.max_classes);
      kernel.tile_classes=minimum(kernel.tile_classes,policy.rich_child.kernel.tile_classes);
      if(!kernel.work.max_work)return fail(op.err,errc::resource_limit,side,"rich split exhausted shared child WORK");
      const rs_induced_limits limits{kernel,policy.rich_child.max_nodes,policy.rich_child.max_edges};
      const auto* exact=out.members.data()+size_t(members[side].first);
      // Both images read the SAME immutable pre-split INPUT, never the first
      // child's subsequently enlarged family or a selected witness alone.
      const bool built=restricted.initialize(input,exact,size_t(members[side].count),
        {op.state.budgets.context,op.state.budgets.scratch},limits,report.child_restriction[side],op.err);
      if(!op.absorb(report.child_restriction[side].work,report.staging_work,report.child_restriction[side].cancelled)||
         !add(report.rich_child_work,report.child_restriction[side].work,op.err)||!built)return false;
      auto importing=op.remaining();importing.work.max_work=minimum(importing.work.max_work,
        report.rich_child_work<=policy.rich_child.kernel.work.max_work?policy.rich_child.kernel.work.max_work-report.rich_child_work:0);
      if(!importing.work.max_work)return fail(op.err,errc::resource_limit,side,"rich split import exhausted shared child WORK");
      local::expression_metrics imported{};
      const rs_induced_limits import_limits{importing,policy.rich_child.max_nodes,policy.rich_child.max_edges};
      const bool captured=local::append_induced_expression(restricted,carrier,out.expressions,scratch,import_limits,
        imported,port.expression_root,op.err);
      report.child_import_nodes[side]=imported.nodes;report.child_import_edges[side]=imported.edges;
      report.child_import_work[side]=imported.work;report.child_import_copy_bytes[side]=imported.copy_bytes;
      report.child_import_completed[side]=captured&&imported.completed;report.child_import_cancelled[side]=imported.cancelled;
      if(!op.absorb(imported.work,report.staging_work,imported.cancelled)||
         !add(report.rich_child_work,imported.work,op.err)||!captured)return false;
    }
    for(unsigned branch=0;branch<2;++branch){
      if(!clade_members(carrier,grandchildren[branch],out,partition.members[branch],op,report.staging_work))return false;
      partition.contexts[branch]={out.contexts.size(),1};
      if(!fixed_context(carrier,grandchildren[branch],out,scratch,op,report.staging_work))return false;
    }
    if(!append(out.partitions,partition,out.memory,op,report.staging_work)||!append(out.ports,port,out.memory,op,report.staging_work))return false;
  }
  report.old_contexts_preserved=old.contexts.size();return true;
}
template<class S,class O> bool diagnose(S& s,uint64_t parent,uint64_t (&cuts)[2],O& op,rs_local_repartition_metrics& report) noexcept {
  auto& diagnostic=report.diagnostic;auto& row=diagnostic.part[0];
  diagnostic.input_generation=report.input_generation;diagnostic.input_revision=report.input_revision;
  diagnostic.ports=1;diagnostic.attempted=true;row.port=parent;row.cut=none;
  const auto wanted=s.model.ports[size_t(parent)].members;row.members=wanted.count;
  for(uint64_t id=0;id<s.carrier().node_count();++id){if(!op.take(report.diagnostic_work))return false;
    const auto* node=s.carrier().node(id);if(!node||node->clade.count!=wanted.count)continue;
    auto cursor=s.carrier().begin_clade(id);uint64_t leaf{};bool same=true;
    for(uint64_t i=0;i<wanted.count;++i){if(!op.take(report.diagnostic_work))return false;
      if(!s.carrier().next_clade(cursor,leaf)||leaf!=s.model.members[size_t(wanted.first+i)]){same=false;break;}}
    if(same){if(row.cut!=none)return fail(op.err,errc::invalid_graph,id,"repartition current member binding is ambiguous");row.cut=id;}
  }
  if(row.cut==none||row.cut==s.carrier().root())return fail(op.err,errc::unsupported,parent,"repartition parent is not a proper exact current clade");
  row.reached=true;report.parent_cut=row.cut;
  if(!children(s.carrier(),row.cut,cuts,op,report.diagnostic_work))return false;
  uint64_t selected[3]{row.cut,cuts[0],cuts[1]};
  buffer<rs_context_row> rows{*s.budgets.controller};buffer<context::cost_row> free_parent{*s.budgets.controller};
  buffer<uint16_t> palettes{*s.budgets.controller,true};context::selected_context_metrics measured{};
  const bool prepared=context::prepare_selected_contexts(s.carrier(),selected,3,*s.budgets.scratch,op.remaining(),rows,free_parent,palettes,measured,op.err);
  s.budgets.controller->note_copy(measured.copy_bytes);
  if(!op.absorb(measured.work,report.diagnostic_work,measured.cancelled)||!prepared||!measured.prepared)return false;
  diagnostic.preparation_work=measured.work;diagnostic.selected_cuts=3;diagnostic.rows=measured.rows_completed;
  diagnostic.tiles=measured.tiles;diagnostic.node_class_cells=measured.node_class_cells;diagnostic.edge_class_cells=measured.edge_class_cells;
  for(unsigned index=0;index<3;++index){uint64_t inside{},floor{};
    for(uint64_t c=0;c<s.model.classes;++c){if(!op.take(report.diagnostic_work))return false;
      const auto at=size_t(index*s.model.classes+c);const auto& response=rows[at];const auto palette=palettes[at];
      if(!palette||(palette&uint16_t(0x8000)))return fail(op.err,errc::invalid_graph,c,"repartition observed mask palette is invalid");
      uint64_t raw=rs_envelope_infinity;
      for(unsigned a=0;a<4;++a){if(!op.take(report.diagnostic_work))return false;if(response.identity_inside[a]<raw)raw=response.identity_inside[a];}
      unsigned required=5;
      for(unsigned hit=1;hit<16;++hit){if(!op.take(report.diagnostic_work))return false;unsigned count{};bool covers=true;
        for(unsigned a=0;a<4;++a){if(!op.take(report.diagnostic_work))return false;count+=bool(hit&(1u<<a));}
        for(unsigned mask=1;mask<16;++mask){if(!op.take(report.diagnostic_work))return false;
          if((palette&(1u<<(mask-1)))&&!(mask&hit))covers=false;}
        if(covers&&count<required)required=count;
      }
      if(required>4||raw==rs_envelope_infinity||raw<required-1)
        return fail(op.err,errc::invalid_graph,c,"repartition inside response falls below its mask hitting-set floor");
      uint64_t a{},b{};
      if(!checked_mul(raw,response.weight,a)||!checked_mul(required-1,response.weight,b)||!add(inside,a,op.err)||!add(floor,b,op.err))return false;
    }
    if(!index){row.inside=inside;row.floor=floor;row.residual=inside-floor;}
    else{const auto side=index-1;row.child_cut[side]=selected[index];row.child_members[side]=s.carrier().node(selected[index])->clade.count;
      row.child_inside[side]=inside;row.child_floor[side]=floor;row.child_residual[side]=inside-floor;}
  }
  row.completed=true;diagnostic.parts_completed=1;diagnostic.completed=true;
  diagnostic.work=report.diagnostic_work;diagnostic.diagnostic_work=diagnostic.work-diagnostic.preparation_work;return true;
}
// New sibling scopes stay laminar with all retained descendants. Existing
// exact A/B definitions are typed unsupported, never duplicate PLAN rows.
template<class O> bool nested_children(const local::values& model,const rs_fold& carrier,uint64_t parent,
    const uint64_t (&cuts)[2],O& op,uint64_t& phase,bool& nested) noexcept {
  nested=false;
  for(size_t p=0;p<model.ports.size();++p){
    if(!op.take(phase))return false;
    if(p==parent)continue;
    auto ancestor=model.ports[p].parent;bool descendant{};
    while(ancestor!=none){if(!op.take(phase))return false;
      if(ancestor==parent){descendant=true;break;}
      if(ancestor>=p)return fail(op.err,errc::invalid_graph,p,"nested split input ancestry is invalid");
      ancestor=model.ports[size_t(ancestor)].parent;}
    if(!descendant)continue;
    nested=true;const auto set=model.ports[p].members;bool within[2]{};
    for(unsigned side=0;side<2;++side){if(!op.take(phase))return false;
      const auto* node=carrier.node(cuts[side]);
      if(!node)return fail(op.err,errc::invalid_graph,cuts[side],"nested split current child is absent");
      if(set.count>node->clade.count)continue;
      auto cursor=carrier.begin_clade(cuts[side]);uint64_t at{},rank{};
      for(uint64_t i=0;i<node->clade.count&&at<set.count;++i){if(!op.take(phase))return false;
        if(!carrier.next_clade(cursor,rank))return fail(op.err,errc::invalid_graph,cuts[side],"nested split child member extent differs");
        const auto wanted=model.members[size_t(set.first+at)];
        if(rank==wanted)++at;else if(rank>wanted)break;
      }
      within[side]=at==set.count;
      if(within[side]&&set.count==node->clade.count)
        return fail(op.err,errc::unsupported,p,"rich repartition child already has an exact selected definition");
    }
    if(!within[0]&&!within[1])return fail(op.err,errc::unsupported,p,"rich repartition child boundary crosses a selected descendant");
  }
  return true;
}
template<class S,class O> bool clone_history(S& out,const S& old,O& op,uint64_t& phase) noexcept {
  if(!op.take(phase,31))return false;
  out.queries=old.queries;out.progress=old.progress;out.verification=old.verification;out.active=old.active;
  for(unsigned i=0;i<16;++i)out.details[i]=old.details[i];
  for(unsigned i=0;i<5;++i)out.persistence_ceilings[i]=old.persistence_ceilings[i];
  out.persistence_max_bytes=old.persistence_max_bytes;out.persistence_max_record_bytes=old.persistence_max_record_bytes;
  out.persistence_work_limit=old.persistence_work_limit;out.persistence_bound=old.persistence_bound;
  out.imported_archive_bytes=old.imported_archive_bytes;out.imported_archive_checksum=old.imported_archive_checksum;
  out.budgets.controller->note_copy(sizeof(out.queries)+sizeof(out.progress)+sizeof(out.verification)+sizeof(out.active)+
    sizeof(out.details)+sizeof(out.persistence_ceilings)+sizeof(out.persistence_max_bytes)+sizeof(out.persistence_max_record_bytes)+
    sizeof(out.persistence_work_limit)+sizeof(out.persistence_bound)+sizeof(out.imported_archive_bytes)+sizeof(out.imported_archive_checksum));
  auto& a=out.refinement;const auto& b=old.refinement;
  if(!op.take(phase,11))return false;
  a.trials_known=b.trials_known;a.fork_present=b.fork_present;a.bound=b.bound;a.acquisition_trials=b.acquisition_trials;
  a.legacy_attempts=b.legacy_attempts;a.fork=b.fork;a.policy=b.policy;a.summary=b.summary;a.prepared=b.prepared;
  a.continuation=b.continuation;a.enrichment=b.enrichment;
  out.budgets.controller->note_copy(sizeof(a.trials_known)+sizeof(a.fork_present)+sizeof(a.bound)+sizeof(a.acquisition_trials)+
    sizeof(a.legacy_attempts)+sizeof(a.fork)+sizeof(a.policy)+sizeof(a.summary)+sizeof(a.prepared)+sizeof(a.continuation)+sizeof(a.enrichment));
  if(!copy_bank(a.members,b.members,*out.budgets.controller,op,phase)||
     !copy_bank(a.seed_key,b.seed_key,*out.budgets.controller,op,phase)||
     !copy_bank(a.endpoint_key,b.endpoint_key,*out.budgets.controller,op,phase)||
     !copy_bank(a.seed_word,b.seed_word,*out.budgets.controller,op,phase)||
     !copy_bank(a.endpoint_word,b.endpoint_word,*out.budgets.controller,op,phase))return false;
  const auto& bank=b.terminals;auto& target=a.terminals;
  if(!op.take(phase,6))return false;
  target.attempt=bank.attempt;target.input_revision=bank.input_revision;target.result_revision=bank.result_revision;
  target.part=bank.part;target.count=bank.count;target.spr_policy=bank.spr_policy;
  out.budgets.controller->note_copy(sizeof(target.attempt)+sizeof(target.input_revision)+sizeof(target.result_revision)+
    sizeof(target.part)+sizeof(target.count)+sizeof(target.spr_policy));
  for(unsigned i=0;i<8;++i){if(!op.take(phase,2))return false;
    if(!target.entries[i].value.try_share_from(bank.entries[i].value))return fail(op.err,errc::overflow,i,"repartition terminal owner reference is exhausted");
    out.budgets.controller->note_copy(sizeof(target.entries[i].value));
    target.entries[i].provenance=bank.entries[i].provenance;
    out.budgets.controller->note_copy(sizeof(target.entries[i].provenance));
  }
  return true;
}
template<class O> bool append_epoch_keys(local::epoch& epoch,const local::values& model,O& op,
    uint64_t& phase,rs_local_repartition_metrics& report) noexcept {
  for(unsigned side=0;side<2;++side){const auto p=report.child[side].port;
    if(p>=model.ports.size())return fail(op.err,errc::invalid_graph,p,"repartition child PLAN binding is absent");
    const auto& port=model.ports[size_t(p)];uint64_t found=none;
    for(size_t k=0;k<epoch.part_keys.size();++k){if(!op.take(phase))return false;
      const auto key=epoch.part_keys[k];if(key.count!=port.members.count||epoch.part_roles[k]!=uint8_t(port.role))continue;
      bool same=true;for(uint64_t i=0;i<key.count;++i){if(!op.take(phase))return false;
        if(epoch.part_members[size_t(key.first+i)]!=model.members[size_t(port.members.first+i)]){same=false;break;}}
      if(same){if(found!=none)return fail(op.err,errc::invalid_graph,k,"repartition epoch member identity is ambiguous");found=k;}}
    if(found==none){found=epoch.part_keys.size();const local::range key{epoch.part_members.size(),port.members.count};
      for(uint64_t i=0;i<key.count;++i)
        if(!append(epoch.part_members,model.members[size_t(port.members.first+i)],epoch.memory,op,phase))return false;
      if(!append(epoch.part_keys,key,epoch.memory,op,phase)||
         !append(epoch.part_roles,uint8_t(port.role),epoch.memory,op,phase))return false;
    }
    report.child[side].epoch_key=found;
  }
  uint64_t change_capacity{};
  if(!checked_mul(epoch.policy.max_loci,epoch.part_keys.size(),change_capacity)||change_capacity>__SIZE_MAX__)
    return fail(op.err,errc::overflow,epoch.part_keys.size(),"repartition epoch history geometry overflows");
  return op.take(phase)&&epoch.changed_parts.reserve(size_t(change_capacity),op.err);
}
template<class S,class O> bool bind_child_port(S& s,rs_local_repartition_child& child,O& op,uint64_t& phase) noexcept {
  if(child.epoch_key>=s.cursor.part_keys.size())return fail(op.err,errc::invalid_graph,child.epoch_key,"rich child epoch key is absent");
  const auto wanted=s.cursor.part_keys[size_t(child.epoch_key)];uint64_t rebound=none;
  for(size_t p=0;p<s.model.ports.size();++p){if(!op.take(phase))return false;
    const auto& row=s.model.ports[p];if(row.role!=rs_conditional_port_role::optional||row.members.count!=wanted.count)continue;
    bool same=true;for(uint64_t i=0;i<wanted.count;++i){if(!op.take(phase))return false;
      if(s.model.members[size_t(row.members.first+i)]!=s.cursor.part_members[size_t(wanted.first+i)]){same=false;break;}}
    if(same){if(rebound!=none)return fail(op.err,errc::invalid_graph,child.epoch_key,"rich child identity is ambiguous");rebound=p;}}
  if(rebound==none)return fail(op.err,errc::unsupported,child.epoch_key,"rich child retired before its closure query");
  child.port=rebound;return true;
}
struct copy_observer {
  memory_budget* roles[8]{};uint64_t before[8]{};
  explicit copy_observer(rs_local_domain_budgets b) noexcept {
    memory_budget* selected[]{b.controller,b.domain,b.observations,b.context,b.local_owner,b.scratch,b.primary,b.alternate};
    for(unsigned i=0;i<8;++i){roles[i]=selected[i];before[i]=roles[i]->tracked_copy_bytes();}
  }
  bool finish(uint64_t& total,error& err) const noexcept {
    for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
      if(now<before[i]||!add(total,now-before[i],err))return false;}return true;
  }
};
} // namespace
bool rs_local_domain::repartition_part(rs_local_query_basis expected,uint64_t parent,rs_local_repartition_limits requested,
    rs_local_repartition_metrics& report,error& err,ogi::stop_token caller) noexcept {
  return repartition_part_selected(expected,parent,requested,report,err,caller,false);
}
bool rs_local_domain::repartition_part_selected(rs_local_query_basis expected,uint64_t parent,rs_local_repartition_limits requested,
    rs_local_repartition_metrics& report,error& err,ogi::stop_token caller,bool controller_owned) noexcept {
  report=rs_local_repartition_metrics{};report.family=requested.family;err={};
  if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"repartition requires a current owner");
  auto& live=*data_;rs_local_domain_access::refresh(live);report.domain=live.progress;report.retained=live.verification.completed;
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=live.model.revision){report.stale=true;
    return fail(err,errc::invalid_graph,expected.revision,"repartition basis is stale");}
  report.input_generation=generation_;report.input_revision=report.result_revision=live.model.revision;report.parent=parent;
  report.before_ports=live.model.ports.size();report.after_ports=report.before_ports;
  report.before_contexts=live.model.contexts.size();report.after_contexts=report.before_contexts;
  report.before_total=report.score=live.verification.score;report.before_ua=report.ua=live.verification.ua_score;
  report.before_rng=report.after_rng=live.cursor.next_rng;
  if(live.prepared||live.ordinary||!live.verification.completed||!live.refinement.trials_known||
     live.budgets.context->current()||live.budgets.local_owner->current()||parent>=live.model.ports.size()||
     !valid_kernel(requested.kernel)||!valid_kernel(requested.enrichment.kernel)||
     uint8_t(requested.family)>uint8_t(rs_local_repartition_family::rich_children)||
     (requested.family==rs_local_repartition_family::rich_children&&(!valid_kernel(requested.rich_child.kernel)||
       requested.rich_child.kernel.work.max_work==none||requested.rich_child.kernel.max_classes==none||
       !requested.rich_child.max_nodes||requested.rich_child.max_nodes==none||!requested.rich_child.max_edges||requested.rich_child.max_edges==none||
       !requested.rich_child.max_prefixes||requested.rich_child.max_prefixes==none||!requested.rich_child.max_objectives||requested.rich_child.max_objectives==none))||
     !requested.max_enrichment_rounds||requested.max_enrichment_rounds>64||!requested.starts||requested.starts>8||
     (requested.starts>1?(!requested.perturbation_depth||requested.perturbation_depth>64):bool(requested.perturbation_depth))||
     !requested.max_quanta||requested.max_quanta>4096||!requested.spr_cuts||requested.spr_cuts>100000||
     !requested.enrichment.max_neighborhoods||requested.enrichment.max_neighborhoods>512||requested.enrichment.max_spr_escapes>128||
     !requested.enrichment.retain||requested.enrichment.retain>16)
    return fail(err,errc::invalid_graph,parent,"repartition requires a closed owner and finite child enrichment limits");
  if(live.model.ports[size_t(parent)].role!=rs_conditional_port_role::mandatory){report.stop=rs_local_repartition_stop::unsupported;
    return fail(err,errc::unsupported,parent,"repartition needs one mandatory PLAN port");}
  bool existing_children{};
  for(const auto& port:live.model.ports)if(port.parent==parent){existing_children=true;
    if(requested.family==rs_local_repartition_family::current_tree){report.stop=rs_local_repartition_stop::unsupported;
      return fail(err,errc::unsupported,parent,"current-tree repartition parent already has selected descendants");}}
  rs_local_trial_accounting prior_trials{};if(!inspect_trials(prior_trials,err))return false;
  const auto& retained=live.cursor.session;
  if(retained.initialized&&(live.cursor.acquisition.spent<retained.work_entry||prior_trials.joint_trials<retained.trial_entry))
    return fail(err,errc::invalid_graph,0,"repartition session paid ledger moved backwards");
  if(retained.initialized&&(live.cursor.acquisition.spent-retained.work_entry>retained.progress.work_limit||
      prior_trials.joint_trials-retained.trial_entry>retained.progress.trial_limit))
    return fail(err,errc::resource_limit,0,"repartition has no credit within its retained session ceiling");
  if(controller_owned&&(!retained.initialized||!retained.progress.active||retained.progress.stale||
      retained.progress.phase!=rs_local_session_phase::repartition||retained.progress.revision!=live.model.revision))
    return fail(err,errc::invalid_graph,0,"automatic repartition needs its owned split boundary");
  ogi::stop_source linked;const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback a{caller,stop},b{requested.kernel.cancellation,stop},c{requested.enrichment.kernel.cancellation,stop},d{requested.rich_child.kernel.cancellation,stop};
  requested.kernel.cancellation=linked.get_token();requested.enrichment.kernel.cancellation=linked.get_token();requested.rich_child.kernel.cancellation=linked.get_token();
  const auto entry=live.cursor.acquisition.spent;copy_observer copies{live.budgets};report.attempted=true;
  uint64_t operation_trials=prior_trials.joint_trials<=prior_trials.joint_ceiling?prior_trials.joint_ceiling-prior_trials.joint_trials:0;
  if(requested.max_trials)operation_trials=minimum(operation_trials,requested.max_trials);
  if(retained.initialized)operation_trials=minimum(operation_trials,retained.progress.trial_limit-(prior_trials.joint_trials-retained.trial_entry));
  rs_local_domain staged;bool initialized{},okay{};uint64_t nested_copy_bytes{},rich_child_prefixes{};const uint64_t initial_trials=live.refinement.acquisition_trials;
  operation live_op{live,requested.kernel,live.model.limits.kernel,report.cancelled,err,entry};
  okay=[&]() noexcept {
    uint64_t cuts[2]{};bool nested{};
    if(!diagnose(live,parent,cuts,live_op,report))return false;
    const auto& diagnostic=report.diagnostic.part[0];
    if(diagnostic.child_residual[0]<requested.minimum_child_residual&&diagnostic.child_residual[1]<requested.minimum_child_residual){
      report.stop=rs_local_repartition_stop::no_candidate;report.completed=true;return true;}
    for(unsigned side=0;side<2;++side){const auto members=diagnostic.child_members[side];
      if(members<2||members<live.model.band.min_leaves||members>live.model.band.max_leaves){report.stop=rs_local_repartition_stop::unsupported;
        return fail(err,errc::unsupported,cuts[side],"repartition child is outside the held PLAN band");}
      report.child[side].cut=cuts[side];report.child[side].members=members;
      report.child[side].port=live.model.ports.size()+side;report.child[side].epoch_key=live.cursor.part_keys.size()+side;
    }
    if(requested.family==rs_local_repartition_family::rich_children&&existing_children&&
       !nested_children(live.model,live.carrier(),parent,cuts,live_op,report.diagnostic_work,nested))return false;
    if(!live_op.take(report.control_work))return false;
    void* raw=live.budgets.controller->allocate(sizeof(state),err);if(!raw)return false;
    staged.memory_=live.budgets.controller;staged.data_=::new(raw) state{live.budgets,live.output};auto& next=*staged.data_;
    local::metrics copied{};const bool copied_epoch=local::copy_epoch(next.cursor,live.cursor,live_op.remaining(),copied,err);
    if(!live_op.absorb(copied.work,report.staging_work,copied.cancelled)||!copied_epoch)return false;
    next.cursor.acquisition.spent=live.cursor.acquisition.spent;
    next.refinement.acquisition_trials=live.refinement.acquisition_trials;initialized=true;
    operation op{next,requested.kernel,live.model.limits.kernel,report.cancelled,err,entry};
    const auto trial_quota=[&](uint64_t& remaining) noexcept {
      remaining=0;
      if(next.refinement.acquisition_trials<initial_trials)
        return fail(err,errc::overflow,0,"repartition actual trial history regressed");
      const auto used=next.refinement.acquisition_trials-initial_trials;
      if(used>operation_trials)
        return fail(err,errc::overflow,used,"repartition actual trials exceed its operation allowance");
      if(used>=operation_trials){report.stop=rs_local_repartition_stop::trial_limit;return false;}
      remaining=operation_trials-used;return true;
    };
    if(!clone_history(next,live,op,report.staging_work)||!op.take(report.control_work)||
       !next.carrier().share_from(live.carrier(),err))return false;
    next.budgets.controller->note_copy(sizeof(rs_fold));
    if(!construct(live.model,live.carrier(),parent,cuts,live.language,requested,next.model,*next.budgets.scratch,op,report))return false;
    if(requested.family==rs_local_repartition_family::rich_children&&nested){
      auto kernel=op.remaining();kernel.work.max_work=minimum(kernel.work.max_work,
        report.rich_child_work<=requested.rich_child.kernel.work.max_work?requested.rich_child.kernel.work.max_work-report.rich_child_work:0);
      kernel.max_classes=minimum(kernel.max_classes,requested.rich_child.kernel.max_classes);
      kernel.tile_classes=minimum(kernel.tile_classes,requested.rich_child.kernel.tile_classes);
      if(!kernel.work.max_work)return fail(err,errc::resource_limit,parent,"nested PLAN normalization exhausted shared child WORK");
      buffer<uint64_t> remap{*next.budgets.scratch,true};local::metrics normalized{};
      const bool ordered=local::normalize_nested_plan(live.model,next.model,live.model.ports.size(),*next.budgets.scratch,
        {kernel,requested.rich_child.max_nodes,requested.rich_child.max_edges},normalized,remap,err);
      if(!op.absorb(normalized.work,report.staging_work,normalized.cancelled)||
         !add(report.rich_child_work,normalized.work,err)||!ordered)return false;
      if(remap.size()!=next.model.ports.size())return fail(err,errc::invalid_graph,remap.size(),"nested PLAN map extent differs");
      for(unsigned side=0;side<2;++side){const auto old=live.model.ports.size()+side;
        if(remap[size_t(old)]>=next.model.ports.size())return fail(err,errc::invalid_graph,old,"nested child PLAN map is absent");
        report.child[side].port=remap[size_t(old)];}
    }
    if(!append_epoch_keys(next.cursor,next.model,op,report.staging_work,report))return false;
    local::metrics checked{};
    const bool valid=local::validate(next.model,*next.budgets.scratch,op.remaining(),checked,err);
    if(!op.absorb(checked.work,report.staging_work,checked.cancelled)||!valid)return false;
    const bool epoch_valid=local::validate_epoch(next.cursor,next.model.leaves,op.remaining(),checked,err);
    if(!op.absorb(checked.work,report.staging_work,checked.cancelled)||!epoch_valid)return false;
    const bool bound=local::validate_epoch_model(next.model,next.cursor,op.remaining(),checked,err);
    if(!op.absorb(checked.work,report.staging_work,checked.cancelled)||!bound)return false;
    rs_conditional_chart_update_metrics compiled{};
    const bool built=control::initialize_local(next.language,next.carrier(),next.model,*next.budgets.domain,*next.budgets.scratch,op.remaining(),compiled,err,nullptr);
    if(!op.absorb(compiled.update.work,report.compile_work,compiled.update.cancelled)||!built)return false;
    const bool source_scored=next.carrier().score({op.remaining().work.max_work},report.source,err,next.budgets.scratch);
    if(!op.absorb(report.source.work,report.verification_work)||!source_scored)return false;
    if(report.source.score!=report.before_total||report.source.ua_score!=report.before_ua)
      return fail(err,errc::invalid_graph,0,"repartition current whole identity score changed");
    next.verification=report.source;
    for(unsigned side=0;side<2;++side){auto& child=report.child[side];
      if(requested.family==rs_local_repartition_family::rich_children){
        for(uint64_t round=0;round<requested.max_enrichment_rounds;++round){
          uint64_t available_trials{};if(!trial_quota(available_trials))return false;
          // Ordinals may change after either child's earlier publication.
          if(!bind_child_port(next,child,op,report.control_work))return false;
          const auto rebound=child.port;auto limits=requested.rich_child;limits.kernel=op.remaining();
          limits.kernel.work.max_work=minimum(limits.kernel.work.max_work,report.rich_child_work<=requested.rich_child.kernel.work.max_work?
            requested.rich_child.kernel.work.max_work-report.rich_child_work:0);
          limits.kernel.max_classes=minimum(limits.kernel.max_classes,requested.rich_child.kernel.max_classes);
          limits.kernel.tile_classes=minimum(limits.kernel.tile_classes,requested.rich_child.kernel.tile_classes);
          limits.max_prefixes=rich_child_prefixes<=requested.rich_child.max_prefixes?
            requested.rich_child.max_prefixes-rich_child_prefixes:0;
          if(!limits.max_prefixes){report.stop=rs_local_repartition_stop::enrichment_limit;return false;}
          limits.max_objectives=report.rich_child_objectives<=requested.rich_child.max_objectives?
            requested.rich_child.max_objectives-report.rich_child_objectives:0;
          limits.max_objectives=minimum(limits.max_objectives,available_trials);
          if(!limits.max_objectives){report.stop=rs_local_repartition_stop::trial_limit;return false;}
          if(!limits.kernel.work.max_work)return fail(err,errc::resource_limit,side,"rich child closure exhausted shared WORK");
          const auto revision=next.model.revision;++child.rounds;rs_local_induced_optimize_metrics result{};
          const bool owned=controller_owned;
          const bool finished=staged.optimize_induced_part_selected({&staged,staged.generation_,revision},rebound,limits,result,err,linked.get_token(),owned);
          if(!add(rich_child_prefixes,result.search.prefixes,err)||!add(nested_copy_bytes,result.copy_bytes,err)||
             !add(child.work,result.work,err)||!add(report.enrichment_work,result.work,err)||
             !add(report.rich_child_work,result.work,err)||!add(report.rich_child_objectives,result.actual_objectives,err)||
             !add(child.candidates_scored,result.actual_objectives,err)||!add(child.added_contexts,result.new_contexts,err))return false;
          if(!finished||!result.completed){if(err.code==errc::none)report.stop=rs_local_repartition_stop::enrichment_limit;return false;}
          ++child.completed_chains;
          if(!result.published&&next.model.revision==revision){
            child.enriched=child.zero_addition=true;child.terminating_input_revision=revision;
            child.terminating_result_revision=next.model.revision;break;}
        }
        if(!child.enriched){report.stop=rs_local_repartition_stop::enrichment_limit;return false;}
        continue;
      }
      for(uint64_t round=0;round<requested.max_enrichment_rounds;++round){
        uint64_t available_trials{};if(!trial_quota(available_trials))return false;
        ++child.rounds;const auto before=next.cursor.acquisition.spent;const auto contexts_before=next.model.contexts.size();
        rs_local_prepared_start starts[8]{};uint64_t attempt{};
        if(!checked_add(next.refinement.prepared.attempts,1,attempt))return fail(err,errc::overflow,0,"repartition enrichment attempt is exhausted");
        for(uint64_t i=1;i<requested.starts;++i){starts[i].kind=rs_local_refinement_seed_kind::perturbed;
          starts[i].generator_depth=requested.perturbation_depth;
          starts[i].generator_seed=report.before_rng+attempt*uint64_t{0x9e3779b97f4a7c15ULL}+i*uint64_t{0xd1b54a32d192ed03ULL};}
        auto limits=requested.enrichment;const auto remaining=op.remaining();
        limits.kernel.work.max_work=minimum(limits.kernel.work.max_work,remaining.work.max_work);
        limits.kernel.max_classes=minimum(limits.kernel.max_classes,remaining.max_classes);
        limits.kernel.tile_classes=minimum(limits.kernel.tile_classes,remaining.tile_classes);
        bool began=staged.begin_prepared_refinement({&staged,staged.generation_,next.model.revision},child.port,starts,size_t(requested.starts),limits,child.last,err,linked.get_token());
        if(began){
          for(uint64_t q=0;q<requested.max_quanta&&!child.last.completed&&child.last.open;++q){
            if(!trial_quota(available_trials))break;
            const auto result=staged.advance_prepared_refinement({&staged,staged.generation_,next.model.revision},
              rs_local_prepared_quantum{1,requested.spr_cuts,available_trials},op.remaining(),child.last,err,linked.get_token());
            if(result==rs_local_refinement_outcome::unavailable)break;
            const auto active=child.last.active_start;
            if(active<8){const auto stop=child.last.start[active].stop;
              if(stop==rs_local_refinement_stop::trial_limit){report.stop=rs_local_repartition_stop::trial_limit;break;}
              if(stop==rs_local_refinement_stop::work_limit||stop==rs_local_refinement_stop::key_limit)break;}
          }
          const bool quota_open=trial_quota(available_trials);
          bool chain_complete=child.last.completed;
          for(uint64_t i=0;i<requested.starts;++i){const auto& start=child.last.start[i];
            if(start.stop==rs_local_refinement_stop::trial_limit)report.stop=rs_local_repartition_stop::trial_limit;
            if(!start.duplicate_starts&&(!start.finished||start.outcome!=rs_local_refinement_outcome::complete))chain_complete=false;}
          if(child.last.open&&chain_complete&&quota_open){
            const auto published=staged.publish_prepared_refinement({&staged,staged.generation_,next.model.revision},op.remaining(),child.last,err,linked.get_token());
            began=published!=rs_local_refinement_outcome::unavailable&&child.last.published;
          }else{if(report.stop!=rs_local_repartition_stop::trial_limit)report.stop=rs_local_repartition_stop::quantum_limit;began=false;}
        }
        if(next.prepared){const auto original=err;error cleanup{};rs_local_prepared_metrics retired{};
          if(!staged.discard_prepared_refinement(retired,cleanup)){err=cleanup;return false;}
          child.last=retired;err=original;began=false;}
        const auto cost=next.cursor.acquisition.spent-before;
        if(!add(child.work,cost,err)||!add(report.enrichment_work,cost,err)||
           !add(child.candidates_scored,child.last.candidates_scored,err)||!add(child.seed_evaluations,child.last.seed_evaluations,err))return false;
        if(!began||!child.last.completed)return false;
        ++child.completed_chains;
        if(next.model.contexts.size()<contexts_before)return fail(err,errc::invalid_graph,side,"repartition enrichment removed an accumulated context");
        const auto added=next.model.contexts.size()-contexts_before;if(!add(child.added_contexts,added,err))return false;
        if(!added){child.enriched=child.zero_addition=true;child.terminating_attempt=child.last.summary.last.ordinal;
          child.terminating_input_revision=child.last.summary.last.input_revision;child.terminating_result_revision=child.last.summary.last.result_revision;break;}
      }
      if(!child.enriched){report.stop=rs_local_repartition_stop::enrichment_limit;return false;}
    }
    if(requested.family==rs_local_repartition_family::rich_children&&nested)
      for(auto& child:report.child)if(!bind_child_port(next,child,op,report.control_work))return false;
    uint64_t available_trials{};
    if(requested.family==rs_local_repartition_family::current_tree&&!trial_quota(available_trials))return false;
    const bool final_scored=next.carrier().score({op.remaining().work.max_work},report.final,err,next.budgets.scratch);
    if(!op.absorb(report.final.work,report.verification_work)||!final_scored)return false;
    if(report.final.score!=next.verification.score||report.final.ua_score!=next.verification.ua_score||report.final.score>report.before_total)
      return fail(err,errc::invalid_graph,0,"repartition final whole verification differs");
    next.verification=report.final;
    const bool final_model=local::validate(next.model,*next.budgets.scratch,op.remaining(),checked,err);
    if(!op.absorb(checked.work,report.staging_work,checked.cancelled)||!final_model)return false;
    const bool final_epoch=local::validate_epoch(next.cursor,next.model.leaves,op.remaining(),checked,err);
    if(!op.absorb(checked.work,report.staging_work,checked.cancelled)||!final_epoch)return false;
    const bool final_binding=local::validate_epoch_model(next.model,next.cursor,op.remaining(),checked,err);
    if(!op.absorb(checked.work,report.staging_work,checked.cancelled)||!final_binding)return false;
    const bool final_query=local::validate_query(next.queries,next.model,next.cursor,next.verification.score,next.verification.ua_score,op.remaining(),checked,err);
    if(!op.absorb(checked.work,report.staging_work,checked.cancelled)||!final_query)return false;
    const bool final_history=local::validate_refinement(next.refinement,next.model,next.cursor,next.queries,next.verification.score,next.verification.ua_score,
      *next.budgets.scratch,op.remaining(),checked,err);
    if(!op.absorb(checked.work,report.staging_work,checked.cancelled)||!final_history)return false;
    if(!op.take(report.control_work,8)||linked.stop_requested())return false;
    report.result_revision=next.model.revision;report.after_ports=next.model.ports.size();report.after_contexts=next.model.contexts.size();
    report.score=next.verification.score;report.ua=next.verification.ua_score;report.after_rng=next.cursor.next_rng;
    return true;
  }();
  if(initialized){auto& next=*staged.data_;
    report.actual_trials=next.refinement.acquisition_trials>=initial_trials?next.refinement.acquisition_trials-initial_trials:0;
    // Failed new-domain prepared summaries remain call-local. Their actual
    // work and trials still persist in the original cumulative W/J counters.
    live.cursor.acquisition.spent=next.cursor.acquisition.spent;live.refinement.acquisition_trials=next.refinement.acquisition_trials;
  }
  report.cancelled|=linked.stop_requested();
  if(!copies.finish(report.copy_bytes,err))okay=false;
  if(report.cancelled||!okay)report.completed=false;
  if(requested.family==rs_local_repartition_family::rich_children){
    // Check both the rollback owner and the possible published owner before
    // the nonfallible swap. Failed diagnostic arithmetic cannot publish science.
    const bool candidate=okay&&!report.cancelled&&initialized;
    const auto included=candidate?nested_copy_bytes:uint64_t{0};
    if(included>report.copy_bytes||report.copy_bytes>none-live.progress.copy_bytes||
        (candidate&&report.copy_bytes-included>none-staged.data_->progress.copy_bytes)||
        (!controller_owned&&live.cursor.session.initialized&&report.copy_bytes>none-live.cursor.session.progress.copy_bytes)||
        (!controller_owned&&candidate&&staged.data_->cursor.session.initialized&&
          report.copy_bytes-included>none-staged.data_->cursor.session.progress.copy_bytes)){
      okay=false;report.completed=false;fail(err,errc::overflow,0,"repartition final copy accounting overflows");
    }
  }
  if(okay&&!report.cancelled&&initialized){
    auto* old=data_;data_=staged.data_;staged.data_=old;report.published=true;report.completed=true;report.stop=rs_local_repartition_stop::complete;
    data_->progress.published=true;
  }else if(!report.completed){
    if(report.cancelled)report.stop=rs_local_repartition_stop::cancelled;
    else if(err.code==errc::unsupported)report.stop=rs_local_repartition_stop::unsupported;
    else if(err.code==errc::resource_limit){
      rs_local_trial_accounting trials{};error inspected{};
      report.stop=report.stop==rs_local_repartition_stop::trial_limit||
        (inspect_trials(trials,inspected)&&trials.joint_trials>=trials.joint_ceiling)?rs_local_repartition_stop::trial_limit:
        !live_op.remaining().work.max_work?rs_local_repartition_stop::work_limit:rs_local_repartition_stop::resource_limit;
    }else if(err.code!=errc::none||(report.stop!=rs_local_repartition_stop::enrichment_limit&&report.stop!=rs_local_repartition_stop::quantum_limit&&
        report.stop!=rs_local_repartition_stop::trial_limit))
      report.stop=rs_local_repartition_stop::invalid;
    if(err.code==errc::none&&report.stop==rs_local_repartition_stop::invalid)
      fail(err,errc::invalid_graph,0,"repartition private construction did not complete");
  }
  // Child transactions account their own domain/session copies. A successful
  // candidate retains those increments; rollback retains no private diagnostic.
  if(requested.family==rs_local_repartition_family::rich_children){
    const auto included=report.published?nested_copy_bytes:uint64_t{0};
    if(included<=report.copy_bytes&&report.copy_bytes-included<=none-data_->progress.copy_bytes)
      data_->progress.copy_bytes+=report.copy_bytes-included;
    if(!controller_owned&&data_->cursor.session.initialized&&included<=report.copy_bytes&&
        report.copy_bytes-included<=none-data_->cursor.session.progress.copy_bytes)
      data_->cursor.session.progress.copy_bytes+=report.copy_bytes-included;
  }
  auto& session=data_->cursor.session;
  if(session.initialized){
    session.progress.work=data_->cursor.acquisition.spent-session.work_entry;
    session.progress.trials=prior_trials.joint_trials+report.actual_trials-session.trial_entry;
    if(!controller_owned&&report.published){session.progress.stale=true;session.progress.completed=false;
      session.progress.completion=rs_local_session_completion::none;
      session.progress.grammar.lower_available=session.progress.grammar.upper_verified=
        session.progress.pool.lower_available=session.progress.pool.upper_verified=false;session.progress.identity_verified=false;}
  }
  // Retire the failed candidate or displaced old owner before observing the
  // public current-byte boundary. Peak metrics still include their overlap.
  staged.reset();
  report.work=data_->cursor.acquisition.spent-entry;rs_local_domain_access::refresh(*data_);report.domain=data_->progress;
  report.completed=report.completed&&okay&&!report.cancelled;
  report.retained=data_->verification.completed;report.diagnostic.domain=report.domain;return report.completed;
}
} // namespace ogi_phylo
