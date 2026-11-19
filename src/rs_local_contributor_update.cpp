#include "rs_local_endpoint_stage_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||fail(err,errc::overflow,value,"local value update accounting overflows");
}
struct observer {
  values& out;memory_budget& query;metrics& report;uint64_t output_begin,query_begin;
  observer(values& v,memory_budget& q,metrics& r) noexcept
    :out{v},query{q},report{r},output_begin{v.memory.tracked_copy_bytes()},query_begin{q.tracked_copy_bytes()}{ }
  ~observer(){
    const auto a=out.memory.tracked_copy_bytes()-output_begin;
    const auto b=&out.memory==&query?0:query.tracked_copy_bytes()-query_begin;
    report.copy_bytes=b>none-a?none:a+b;
    report.ports=out.ports.size();report.partitions=out.partitions.size();report.contexts=out.contexts.size();
    report.nodes=out.nodes.size();report.members=out.members.size();
  }
};
struct borrowed_context {uint64_t source{},ordinal{},next{none};};
struct staged_partition {
  uint64_t source{},ordinal{},first[2]{none,none},last[2]{none,none},count[2]{};
};
struct update {
  const values* sources[2];values& out;memory_budget& query;metrics& report;
  // The meter borrows its limits through every merge/rebase step, after this
  // constructor returns. Keep that snapshot in the helper itself.
  rs_context_limits limits;meter work;
  buffer<uint64_t> mapping[2];
  uint64_t expression_base[2]{none,none};
  buffer<staged_partition> parts;buffer<borrowed_context> contexts;
  buffer<borrowed_context> candidates[2];
  update(const values& a,const values& b,values& result,memory_budget& scratch,const rs_context_limits& requested,metrics& r,error& err) noexcept
    :sources{&a,&b},out{result},query{scratch},report{r},limits{requested},work{limits,r.work,r.cancelled,err},
     mapping{buffer<uint64_t>{scratch,true},buffer<uint64_t>{scratch,true}},parts{scratch,true},contexts{scratch,true},
     candidates{buffer<borrowed_context>{scratch,true},buffer<borrowed_context>{scratch,true}}{}
  bool take(uint64_t& phase,uint64_t count=1) noexcept {
    const auto before=report.work;const bool ok=work.take(count);
    return add(phase,report.work-before,work.err)&&ok;
  }
  bool absorb(const metrics& nested) noexcept {
    report.cancelled=report.cancelled||nested.cancelled;
    return add(report.work,nested.work,work.err)&&add(report.member_work,nested.member_work,work.err)&&
      add(report.annotation_work,nested.annotation_work,work.err)&&add(report.comparison_work,nested.comparison_work,work.err);
  }
  rs_context_limits remaining() const noexcept {
    auto limits=work.limits;
    limits.work.max_work=report.work<=limits.work.max_work?limits.work.max_work-report.work:0;
    return limits;
  }
  bool validate_source(const values& v) noexcept {
    metrics checked{};const bool valid=validate(v,query,remaining(),checked,work.err);
    return absorb(checked)&&valid;
  }
  bool compact(values& value) noexcept {
    if(value.expressions.nodes.empty())return work.take(0);
    metrics compacted{};const bool done=compact_expressions(value,query,remaining(),compacted,work.err);
    return absorb(compacted)&&done;
  }
  bool absorb_expression(const expression_metrics& nested,uint64_t& phase) noexcept {
    report.cancelled|=nested.cancelled;
    return add(report.work,nested.work,work.err)&&add(phase,nested.work,work.err);
  }
  bool expression_limit(rs_induced_limits& result,uint64_t nodes,uint64_t edges,
      const expression_bank& target) noexcept {
    result={};result.kernel=remaining();
    if(!checked_add(target.nodes.size(),nodes,result.max_nodes)||
       !checked_add(target.edges.size(),edges,result.max_edges))
      return fail(work.err,errc::overflow,nodes,"local expression transport structure extent overflows");
    if(!result.max_nodes)result.max_nodes=1;
    if(!result.max_edges)result.max_edges=1;
    return true;
  }
  bool copy_expressions(uint64_t source,expression_bank& target,uint64_t& base) noexcept {
    const auto& input=sources[source]->expressions;
    if(input.nodes.empty()&&input.edges.empty()){base=target.nodes.size();return work.take(0);}
    rs_induced_limits bound{};
    if(!expression_limit(bound,input.nodes.size(),input.edges.size(),target))return false;
    expression_metrics copied{};
    const bool done=append_expressions(input,target,bound,copied,base,work.err);
    return absorb_expression(copied,report.annotation_work)&&done;
  }
  bool copy_incoming_expressions() noexcept {
    const auto& old=sources[0]->expressions;const auto& incoming=sources[1]->expressions;
    const bool incoming_contains=old.nodes.size()<=incoming.nodes.size()&&old.edges.size()<=incoming.edges.size();
    const bool old_contains=incoming.nodes.size()<=old.nodes.size()&&incoming.edges.size()<=old.edges.size();
    bool prefix=incoming_contains||old_contains;
    if(prefix){
      const auto n=incoming_contains?old.nodes.size():incoming.nodes.size();
      const auto e=incoming_contains?old.edges.size():incoming.edges.size();
      for(size_t i=0;i<n&&prefix;++i){
        if(!take(report.comparison_work))return false;
        const auto& a=old.nodes[i];const auto& b=incoming.nodes[i];
        prefix=a.kind==b.kind&&a.logical_leaf==b.logical_leaf&&a.children_begin==b.children_begin&&
          a.child_count==b.child_count&&a.members==b.members&&a.minimum_rank==b.minimum_rank;
      }
      for(size_t i=0;i<e&&prefix;++i){
        if(!take(report.comparison_work))return false;
        prefix=old.edges[i]==incoming.edges[i];
      }
    }
    if(!prefix)return copy_expressions(1,out.expressions,expression_base[1]);
    // Complete ordered records prove an exact shared numeric prefix. Reuse its
    // IDs rather than allocate a second old bank before reachability compaction.
    expression_base[1]=0;
    if(!incoming_contains||(incoming.nodes.size()==old.nodes.size()&&incoming.edges.size()==old.edges.size()))return work.take(0);
    if(!work.take()||!out.expressions.nodes.reserve(incoming.nodes.size(),work.err)||
       !out.expressions.edges.reserve(incoming.edges.size(),work.err))return false;
    for(size_t i=old.edges.size();i<incoming.edges.size();++i){
      if(!take(report.annotation_work)||!out.expressions.edges.push(incoming.edges[i],work.err))return false;
      out.memory.note_copy(sizeof(uint64_t));
    }
    for(size_t i=old.nodes.size();i<incoming.nodes.size();++i){
      if(!take(report.annotation_work)||!out.expressions.nodes.push(incoming.nodes[i],work.err))return false;
      out.memory.note_copy(sizeof(rs_induced_node));
    }
    return work.take(0);
  }
  bool same_expression(const values& a,uint64_t ar,const values& b,uint64_t br,bool& same) noexcept {
    same=ar==none&&br==none;
    if(ar==none||br==none)return true;
    if(&a.expressions==&b.expressions&&ar==br){same=true;return work.take(0);}
    expression_metrics checked{};
    const bool done=expression_equal(a.expressions,ar,b.expressions,br,query,remaining(),checked,same,work.err);
    return absorb_expression(checked,report.comparison_work)&&done;
  }
  bool family_expression(uint64_t old_port,uint64_t new_port,uint64_t& root,bool& changed) noexcept {
    const auto a=old_port==none?none:sources[0]->ports[size_t(old_port)].expression_root;
    const auto b=new_port==none?none:sources[1]->ports[size_t(new_port)].expression_root;
    root=remap_expression(a,expression_base[0]);changed=false;
    if(b==none)return true;
    bool same{};
    if(!same_expression(*sources[0],a,*sources[1],b,same))return false;
    if(same)return true;
    const auto second=remap_expression(b,expression_base[1]);changed=true;
    if(root==none){root=second;return true;}
    const uint64_t roots[]{root,second};rs_induced_limits bound{};
    if(!expression_limit(bound,1,2,out.expressions))return false;
    expression_metrics joined{};
    const bool done=append_expression_choice(out.expressions,roots,2,query,bound,joined,root,work.err);
    return absorb_expression(joined,report.annotation_work)&&done;
  }
  bool same_members(const values& a,range ar,const values& b,range br,bool& same) noexcept {
    same=false;if(!take(report.comparison_work))return false;
    if(!valid_range(ar,a.members.size())||!valid_range(br,b.members.size()))
      return fail(work.err,errc::invalid_graph,0,"local value update member comparison span is invalid");
    if(ar.count!=br.count)return true;
    for(uint64_t i=0;i<ar.count;++i){
      if(!take(report.comparison_work))return false;
      if(a.members[size_t(ar.first+i)]!=b.members[size_t(br.first+i)])return true;
    }
    same=true;return true;
  }
  bool bindings() noexcept {
    const auto& old=*sources[0];const auto& next=*sources[1];
    if(old.leaves!=next.leaves||old.sites!=next.sites||old.classes!=next.classes||
       old.band.min_leaves!=next.band.min_leaves||old.band.max_leaves!=next.band.max_leaves||
       old.revision!=next.revision||old.legacy_origins!=next.legacy_origins||
       old.protected_members.size()!=next.protected_members.size())
      return fail(work.err,errc::invalid_graph,0,"local value update current domain binding differs");
    bool same{};
    if(!same_members(old,old.primary,next,next.primary,same))return false;
    if(!same)return fail(work.err,errc::invalid_graph,0,"local value update primary membership differs");
    for(size_t i=0;i<old.protected_members.size();++i){
      if(!same_members(old,old.protected_members[i],next,next.protected_members[i],same))return false;
      if(!same)return fail(work.err,errc::invalid_graph,i,"local value update protection membership differs");
    }
    return true;
  }
  // Exact member maps are call-owned. They are never donor/source indexes in
  // the resulting language and no pointer into either input is retained.
  bool map_ports(bool rebasing,uint64_t& retired) noexcept {
    const auto& old=*sources[0];const auto& next=*sources[1];
    if(!work.take()||!mapping[0].resize(old.ports.size(),work.err)||!mapping[1].resize(next.ports.size(),work.err))return false;
    for(auto& x:mapping[0]){if(!work.take())return false;x=none;query.note_copy(sizeof(uint64_t));}
    for(auto& x:mapping[1]){if(!work.take())return false;x=none;query.note_copy(sizeof(uint64_t));}
    uint64_t previous=none;
    for(size_t p=0;p<next.ports.size();++p){
      uint64_t found=none;
      for(size_t q=0;q<old.ports.size();++q){
        bool same{};if(!same_members(next,next.ports[p].members,old,old.ports[q].members,same))return false;
        if(!same)continue;
        if(found!=none)return fail(work.err,errc::invalid_graph,p,"local value update repeats a PLAN membership");
        found=q;
      }
      if(found==none)return fail(work.err,errc::unsupported,p,"local value update introduces an undeclared PLAN clade");
      if((previous!=none&&found<=previous)||old.ports[size_t(found)].role!=next.ports[p].role||
         old.ports[size_t(found)].preorder!=next.ports[p].preorder)
        return fail(work.err,errc::invalid_graph,p,"local value update PLAN order or role differs");
      previous=found;
      mapping[1][p]=rebasing?p:found;mapping[0][size_t(found)]=rebasing?p:found;
      query.note_copy(2*sizeof(uint64_t));
    }
    for(size_t p=0;p<old.ports.size();++p){
      if(!work.take())return false;
      if(mapping[0][p]==none){
        if(old.ports[p].role!=rs_conditional_port_role::optional)
          return fail(work.err,errc::unsupported,p,"local value update removes a mandatory PLAN clade");
        if(rebasing&&!add(retired,1,work.err))return false;
      }
      if(!rebasing){mapping[0][p]=p;query.note_copy(sizeof(uint64_t));}
    }
    for(size_t p=0;p<next.ports.size();++p){
      if(!work.take())return false;
      const auto target=mapping[1][p];uint64_t old_port=target;
      if(rebasing){
        old_port=none;
        for(size_t q=0;q<mapping[0].size();++q){
          if(!work.take())return false;
          if(mapping[0][q]==target){old_port=q;break;}
        }
      }
      if(old_port==none)return fail(work.err,errc::invalid_graph,p,"local value update lost its PLAN correspondence");
      auto parent=old.ports[size_t(old_port)].parent;size_t steps{};
      while(parent!=none){
        if(!work.take()||parent>=old.ports.size()||++steps>old.ports.size())
          return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,p,"local value update PLAN ancestry is invalid");
        // During merge the incoming PLAN may omit an optional port. Compare
        // against the nearest member of that incoming PLAN, not OLD's map.
        bool present=false;
        for(size_t q=0;q<next.ports.size();++q){
          if(!work.take())return false;
          if((rebasing&&mapping[0][size_t(parent)]==q)||(!rebasing&&mapping[1][q]==parent)){present=true;break;}
        }
        if(present)break;
        parent=old.ports[size_t(parent)].parent;
      }
      uint64_t expected_parent=none;
      if(parent!=none){
        if(rebasing)expected_parent=mapping[0][size_t(parent)];
        else for(size_t q=0;q<next.ports.size();++q){
          if(!work.take())return false;
          if(mapping[1][q]==parent){expected_parent=q;break;}
        }
      }
      if(next.ports[p].parent!=expected_parent)
        return fail(work.err,errc::invalid_graph,p,"local value update immediate PLAN parent differs");
    }
    return true;
  }
  bool copy_members(const values& source,range input,range& result) noexcept {
    if(!valid_range(input,source.members.size()))return fail(work.err,errc::invalid_graph,input.first,"local value update copy member span is invalid");
    result={out.members.size(),input.count};
    for(uint64_t i=0;i<input.count;++i){
      if(!take(report.member_work)||!out.members.push(source.members[size_t(input.first+i)],work.err))return false;
      out.memory.note_copy(sizeof(uint64_t));
    }
    return true;
  }
  bool initialize_output(bool rebasing) noexcept {
    const auto& old=*sources[0];const auto& base=*sources[rebasing?1:0];
    uint64_t revision{};if(!checked_add(old.revision,1,revision))return fail(work.err,errc::overflow,old.revision,"local language revision exhausted");
    if(!work.take())return false;
    out.band=base.band;out.limits=old.limits;out.revision=revision;
    out.leaves=base.leaves;out.sites=base.sites;out.classes=base.classes;out.legacy_origins=old.legacy_origins;
    const auto& ceiling=sources[1]->limits;
    const auto narrow=[](uint64_t& a,uint64_t b) noexcept {if(a>b)a=b;};
    narrow(out.limits.max_sources,ceiling.max_sources);narrow(out.limits.max_options,ceiling.max_options);
    narrow(out.limits.max_derivations,ceiling.max_derivations);
    narrow(out.limits.kernel.work.max_work,ceiling.kernel.work.max_work);
    narrow(out.limits.kernel.max_classes,ceiling.kernel.max_classes);narrow(out.limits.kernel.tile_classes,ceiling.kernel.tile_classes);
    out.limits.kernel.cancellation={};
    if(!copy_members(base,base.primary,out.primary))return false;
    for(const auto input:base.protected_members){range result{};
      if(!copy_members(base,input,result)||!take(report.member_work)||!out.protected_members.push(result,work.err))return false;
      out.memory.note_copy(sizeof(result));
    }
    return copy_expressions(0,out.expressions,expression_base[0])&&copy_incoming_expressions();
  }
  bool mapped_node(uint64_t source,const rs_conditional_annotation& input,rs_conditional_annotation& result,bool& present) noexcept {
    result=input;present=true;
    if(input.kind==rs_conditional_annotation_kind::rich_reference){
      if(source>1||input.value>=sources[source]->expressions.nodes.size()||expression_base[source]==none)
        return fail(work.err,errc::invalid_graph,input.value,"local value update rich root is outside its expression bank");
      result.value=remap_expression(input.value,expression_base[source]);return true;
    }
    if(input.kind!=rs_conditional_annotation_kind::selected_reference)return true;
    if(source>1||input.value>=mapping[source].size())
      return fail(work.err,errc::invalid_graph,input.value,"local value update reference is outside its PLAN");
    result.value=mapping[source][size_t(input.value)];present=result.value!=none;
    return true;
  }
  bool context_present(uint64_t source,uint64_t ordinal,bool& present) noexcept {
    present=true;
    if(source>1||ordinal>=sources[source]->contexts.size())
      return fail(work.err,errc::invalid_graph,ordinal,"local value update context is unavailable");
    const auto& owner=*sources[source];ogi::span<const rs_conditional_annotation> nodes{};
    if(!node_view(owner,owner.contexts[size_t(ordinal)].nodes,nodes,work.err))return false;
    for(const auto& node:nodes){
      if(!take(report.annotation_work))return false;
      rs_conditional_annotation mapped{};bool valid{};
      if(!mapped_node(source,node,mapped,valid))return false;
      if(!valid)present=false;
    }
    return true;
  }
  bool same_annotations(uint64_t a_source,ogi::span<const rs_conditional_annotation> a,
      uint64_t b_source,ogi::span<const rs_conditional_annotation> b,bool& same,
      const values* a_owner=nullptr,const values* b_owner=nullptr) noexcept {
    same=false;if(!take(report.comparison_work))return false;
    if(a.size()!=b.size())return true;
    for(size_t i=0;i<a.size();++i){
      if(!take(report.comparison_work))return false;
      if(a[i].kind==rs_conditional_annotation_kind::rich_reference||b[i].kind==rs_conditional_annotation_kind::rich_reference){
        if(a[i].kind!=b[i].kind||a[i].left!=b[i].left||a[i].right!=b[i].right)return true;
        bool equal{};
        if(!same_expression(a_owner?*a_owner:*sources[a_source],a[i].value,
          b_owner?*b_owner:*sources[b_source],b[i].value,equal))return false;
        if(!equal)return true;
        continue;
      }
      rs_conditional_annotation x{},y{};bool xp{},yp{};
      if(!mapped_node(a_source,a[i],x,xp)||!mapped_node(b_source,b[i],y,yp))return false;
      if(!xp||!yp)return fail(work.err,errc::invalid_graph,i,"local value update compared a retired reference");
      if(x.kind!=y.kind||x.value!=y.value||x.left!=y.left||x.right!=y.right)return true;
    }
    same=true;return true;
  }
  bool same_context(const borrowed_context& a,const borrowed_context& b,bool& same) noexcept {
    if(a.source>1||b.source>1||a.ordinal>=sources[a.source]->contexts.size()||b.ordinal>=sources[b.source]->contexts.size())
      return fail(work.err,errc::invalid_graph,0,"local value update staged context is unavailable");
    ogi::span<const rs_conditional_annotation> x{},y{};
    if(!node_view(*sources[a.source],sources[a.source]->contexts[size_t(a.ordinal)].nodes,x,work.err)||
       !node_view(*sources[b.source],sources[b.source]->contexts[size_t(b.ordinal)].nodes,y,work.err))return false;
    return same_annotations(a.source,x,b.source,y,same);
  }
  bool same_partition(const staged_partition& a,uint64_t source,uint64_t ordinal,bool& same) noexcept {
    same=true;
    if(a.source>1||source>1||a.ordinal>=sources[a.source]->partitions.size()||ordinal>=sources[source]->partitions.size())
      return fail(work.err,errc::invalid_graph,ordinal,"local value update staged partition is unavailable");
    for(unsigned side=0;side<2;++side){bool equal{};
      if(!same_members(*sources[a.source],sources[a.source]->partitions[size_t(a.ordinal)].members[side],
          *sources[source],sources[source]->partitions[size_t(ordinal)].members[side],equal))return false;
      if(!equal){same=false;return true;}
    }
    return true;
  }
  bool append_context(uint64_t part,unsigned side,borrowed_context input,bool deduplicate,bool& changed) noexcept {
    if(part>=parts.size()||side>1)return fail(work.err,errc::invalid_graph,part,"local value update side is unavailable");
    auto& row=parts[size_t(part)];
    if(deduplicate){
      uint64_t at=row.first[side],seen{};
      while(at!=none){
        if(!work.take()||at>=contexts.size()||++seen>row.count[side])
          return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,at,"local value update context chain is invalid");
        bool same{};if(!same_context(contexts[size_t(at)],input,same))return false;
        if(same)return true;
        at=contexts[size_t(at)].next;
      }
      if(seen!=row.count[side])return fail(work.err,errc::invalid_graph,part,"local value update context chain is incomplete");
    }
    if(row.count[side]>=out.limits.max_options)
      return fail(work.err,errc::resource_limit,part,"local value update side option limit reached");
    const auto next=uint64_t(contexts.size());input.next=none;
    if(!take(report.annotation_work)||!contexts.push(input,work.err))return false;
    query.note_copy(sizeof(input));
    if(row.last[side]!=none){contexts[size_t(row.last[side])].next=next;query.note_copy(sizeof(uint64_t));}
    else{row.first[side]=next;query.note_copy(sizeof(uint64_t));}
    row.last[side]=next;++row.count[side];query.note_copy(2*sizeof(uint64_t));changed=true;
    return true;
  }
  bool stage_partition(uint64_t source,uint64_t ordinal,bool preserve,bool retire_missing,
      uint64_t& retired,bool& changed,bool keep_row=false) noexcept {
    if(source>1||ordinal>=sources[source]->partitions.size())
      return fail(work.err,errc::invalid_graph,ordinal,"local value update input partition is unavailable");
    const auto& input=sources[source]->partitions[size_t(ordinal)];
    candidates[0].clear();candidates[1].clear();uint64_t missing{};
    for(unsigned side=0;side<2;++side)for(uint64_t i=0;i<input.contexts[side].count;++i){
      const auto at=input.contexts[side].first+i;bool present{};
      if(!context_present(source,at,present))return false;
      if(!present){
        if(!retire_missing)return fail(work.err,errc::unsupported,at,"local merge references a missing PLAN clade");
        if(!add(missing,1,work.err))return false;
      }else{
        if(!take(report.annotation_work)||!candidates[side].push({source,at,none},work.err))return false;
        query.note_copy(sizeof(borrowed_context));
      }
    }
    if(candidates[0].empty()||candidates[1].empty()){
      uint64_t count{};
      if(!checked_add(input.contexts[0].count,input.contexts[1].count,count)||!add(retired,count,work.err))
        return fail(work.err,errc::overflow,ordinal,"local value update retirement count overflows");
      return true;
    }
    if(!add(retired,missing,work.err))return false;
    uint64_t selected=none;
    // Rebase preserves complete product rows. Equal side member sets alone
    // do not authorize mixing their left and right alternatives.
    if(!preserve&&!keep_row)for(size_t p=0;p<parts.size();++p){bool same{};
      if(!same_partition(parts[p],source,ordinal,same))return false;
      if(same){selected=p;break;}
    }
    if(!preserve&&keep_row&&source==1){
      for(size_t p=0;p<parts.size();++p){bool same{};
        if(!same_partition(parts[p],source,ordinal,same))return false;
        if(!same)continue;
        bool contained=true;
        for(unsigned side=0;side<2&&contained;++side)for(const auto& candidate:candidates[side]){
          bool found{};auto at=parts[p].first[side];uint64_t seen{};
          while(at!=none){
            if(!work.take())return false;
            if(at>=contexts.size()||++seen>parts[p].count[side])
              return fail(work.err,errc::invalid_graph,at,"local value update row containment chain is invalid");
            if(!same_context(contexts[size_t(at)],candidate,found))return false;
            if(found)break;
            at=contexts[size_t(at)].next;
          }
          if(!found){contained=false;break;}
        }
        if(contained)return true;
      }
    }
    const bool fresh=selected==none;
    if(fresh){
      selected=parts.size();
      if(!work.take()||!parts.push({source,ordinal},work.err))return false;
      query.note_copy(sizeof(staged_partition));changed=true;
    }
    for(unsigned side=0;side<2;++side)for(const auto& candidate:candidates[side])
      if(!append_context(selected,side,candidate,!preserve,changed))return false;
    return true;
  }
  bool stage_port(uint64_t source,uint64_t ordinal,bool preserve,bool retire_missing,uint64_t& retired,bool& changed,
      bool keep_rows=false) noexcept {
    if(source>1||ordinal>=sources[source]->ports.size())
      return fail(work.err,errc::invalid_graph,ordinal,"local value update input port is unavailable");
    const auto span=sources[source]->ports[size_t(ordinal)].partitions;
    for(uint64_t i=0;i<span.count;++i)
      if(!stage_partition(source,span.first+i,preserve,retire_missing,retired,changed,keep_rows))return false;
    return true;
  }
  bool copy_annotations(uint64_t source,ogi::span<const rs_conditional_annotation> input,
      buffer<rs_conditional_annotation>& target) noexcept {
    for(const auto& node:input){
      if(!take(report.annotation_work))return false;
      rs_conditional_annotation result{};bool present{};
      if(!mapped_node(source,node,result,present))return false;
      if(!present)return fail(work.err,errc::unsupported,node.value,"local value update copied a retired reference");
      if(!target.push(result,work.err))return false;
      out.memory.note_copy(sizeof(result));
      if(result.kind==rs_conditional_annotation_kind::selected_reference&&!add(report.references,1,work.err))return false;
    }
    return true;
  }
  bool emit_port(uint64_t template_source,uint64_t template_port,bool changed,bool rebasing) noexcept {
    if(template_source>1||template_port>=sources[template_source]->ports.size()||parts.empty())
      return fail(work.err,errc::invalid_graph,template_port,"local value update has an empty port language");
    uint64_t products{};
    for(const auto& part:parts){
      if(!work.take())return false;
      uint64_t product{};
      if(!part.count[0]||!part.count[1]||part.count[0]>out.limits.max_options||part.count[1]>out.limits.max_options||
         !checked_mul(part.count[0],part.count[1],product)||!add(products,product,work.err))
        return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,template_port,"local value update partition extent is invalid");
    }
    if(products>out.limits.max_derivations)
      return fail(work.err,errc::resource_limit,template_port,"local value update per-port derivation limit reached");
    auto row=sources[template_source]->ports[size_t(template_port)];
    if(!copy_members(*sources[template_source],row.members,row.members))return false;
    row.partitions={out.partitions.size(),parts.size()};
    if(changed||rebasing)row.family_revision=out.revision;
    if(rebasing)row.compiled_revision=out.revision;
    for(const auto& staged:parts){
      partition result{};const auto& source=*sources[staged.source];const auto& input=source.partitions[size_t(staged.ordinal)];
      for(unsigned side=0;side<2;++side){
        if(!copy_members(source,input.members[side],result.members[side]))return false;
        result.contexts[side]={out.contexts.size(),staged.count[side]};
        uint64_t at=staged.first[side],seen{};
        while(at!=none){
          if(!work.take()||at>=contexts.size()||++seen>staged.count[side])
            return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,at,"local value update emitted context chain is invalid");
          const auto& borrowed=contexts[size_t(at)];
          auto value=sources[borrowed.source]->contexts[size_t(borrowed.ordinal)];
          ogi::span<const rs_conditional_annotation> nodes{};
          if(!node_view(*sources[borrowed.source],value.nodes,nodes,work.err))return false;
          value.nodes={out.nodes.size(),nodes.size()};
          if(!copy_annotations(borrowed.source,nodes,out.nodes)||!take(report.annotation_work)||!out.contexts.push(value,work.err))return false;
          out.memory.note_copy(sizeof(value));at=borrowed.next;
        }
        if(seen!=staged.count[side])return fail(work.err,errc::invalid_graph,template_port,"local value update emitted context chain is incomplete");
      }
      if(!take(report.member_work)||!out.partitions.push(result,work.err))return false;
      out.memory.note_copy(sizeof(result));
    }
    if(!take(report.member_work)||!out.ports.push(row,work.err))return false;
    out.memory.note_copy(sizeof(row));return true;
  }
  bool count_retired_port(uint64_t port,uint64_t& retired) noexcept {
    const auto& source=*sources[0];const auto span=source.ports[size_t(port)].partitions;
    for(uint64_t p=0;p<span.count;++p){
      if(!work.take())return false;
      const auto& part=source.partitions[size_t(span.first+p)];
      if(!add(retired,part.contexts[0].count,work.err)||!add(retired,part.contexts[1].count,work.err))return false;
    }
    return true;
  }
  // Retire a definition by closing its COMPLETE child language into one owned
  // expression. No display odometer or best-tree substitution occurs here.
  bool reify_retired_rich(values& retained,uint64_t source) noexcept {
    const auto& old=*sources[source];const auto& map=mapping[source];retained.clear();
    if(!work.take())return false;
    retained.band=old.band;retained.limits=old.limits;retained.revision=old.revision;
    retained.leaves=old.leaves;retained.sites=old.sites;retained.classes=old.classes;
    retained.legacy_origins=old.legacy_origins;
    uint64_t base{};if(!copy_expressions(source,retained.expressions,base))return false;
    buffer<uint64_t> frozen{query,true};
    if(!work.take()||!frozen.resize(old.ports.size(),work.err))return false;
    for(auto& root:frozen){if(!work.take())return false;root=none;query.note_copy(sizeof(uint64_t));}
    const auto copy_set=[&](range input,range& result) noexcept {
      if(!valid_range(input,old.members.size()))return fail(work.err,errc::invalid_graph,input.first,"local reification member span is invalid");
      result={retained.members.size(),input.count};
      for(uint64_t n=0;n<input.count;++n){
        if(!take(report.member_work)||!retained.members.push(old.members[size_t(input.first+n)],work.err))return false;
        retained.memory.note_copy(sizeof(uint64_t));
      }
      return true;
    };
    const auto freeze=[&](uint64_t port,uint64_t& root) noexcept {
      if(port>=old.ports.size()||old.ports[size_t(port)].role!=rs_conditional_port_role::optional)
        return fail(work.err,errc::invalid_graph,port,"local reification cannot retire a required definition");
      root=frozen[size_t(port)];if(root!=none)return true;
      // The translator visits stored annotations and complete product rows.
      // These are structure ceilings rather than a display-count bound.
      uint64_t nodes=old.nodes.size(),edges{};
      if(!checked_mul(old.nodes.size(),2,edges)||!add(nodes,old.contexts.size(),work.err)||
         !add(nodes,old.ports.size(),work.err)||!add(edges,old.contexts.size(),work.err))return false;
      for(unsigned i=0;i<3;++i)if(!add(nodes,old.partitions.size(),work.err)||!add(edges,old.partitions.size(),work.err))return false;
      if(!add(edges,old.ports.size(),work.err)||!add(nodes,1,work.err)||!add(edges,1,work.err))return false;
      rs_induced_limits bound{};
      if(!expression_limit(bound,nodes,edges,retained.expressions))return false;
      expression_metrics closed{};
      const bool done=append_value_expression(old,port,retained.expressions,query,bound,closed,root,work.err,base);
      if(!absorb_expression(closed,report.annotation_work)||!done)return false;
      frozen[size_t(port)]=root;query.note_copy(sizeof(uint64_t));return true;
    };
    const auto copy_annotation=[&](ogi::span<const rs_conditional_annotation> input,
        buffer<rs_conditional_annotation>& target) noexcept {
      for(auto node:input){
        if(!take(report.annotation_work))return false;
        if(node.kind==rs_conditional_annotation_kind::selected_reference){
          if(node.value>=map.size())return fail(work.err,errc::invalid_graph,node.value,"local reification reference is invalid");
          const auto mapped=map[size_t(node.value)];
          if(mapped==none){
            uint64_t root{};if(!freeze(node.value,root))return false;
            node={rs_conditional_annotation_kind::rich_reference,root,0,0};
          }else node.value=mapped;
        }else if(node.kind==rs_conditional_annotation_kind::rich_reference)node.value=remap_expression(node.value,base);
        if(!target.push(node,work.err))return false;
        retained.memory.note_copy(sizeof(node));
      }
      return true;
    };
    if(!copy_set(old.primary,retained.primary))return false;
    for(const auto input:old.protected_members){range result{};
      if(!copy_set(input,result)||!take(report.member_work)||!retained.protected_members.push(result,work.err))return false;
      retained.memory.note_copy(sizeof(result));
    }
    for(size_t p=0;p<old.ports.size();++p){
      if(!work.take())return false;
      const auto mapped=map[p];if(mapped==none)continue;
      if(mapped!=retained.ports.size())return fail(work.err,errc::invalid_graph,p,"local reification surviving PLAN order differs");
      auto row=old.ports[p];auto parent=row.parent;
      while(parent!=none&&map[size_t(parent)]==none){if(!work.take())return false;parent=old.ports[size_t(parent)].parent;}
      row.parent=parent==none?none:map[size_t(parent)];
      row.depth=row.parent==none?1:retained.ports[size_t(row.parent)].depth+1;
      row.expression_root=remap_expression(row.expression_root,base);
      if(!copy_set(row.members,row.members))return false;
      const auto partitions=old.ports[p].partitions;row.partitions={retained.partitions.size(),partitions.count};
      for(uint64_t q=0;q<partitions.count;++q){
        if(!work.take())return false;
        const auto& input=old.partitions[size_t(partitions.first+q)];partition result{};
        for(unsigned side=0;side<2;++side){
          if(!copy_set(input.members[side],result.members[side]))return false;
          result.contexts[side]={retained.contexts.size(),input.contexts[side].count};
          for(uint64_t c=0;c<input.contexts[side].count;++c){
            auto value=old.contexts[size_t(input.contexts[side].first+c)];ogi::span<const rs_conditional_annotation> nodes{};
            if(!node_view(old,value.nodes,nodes,work.err))return false;
            value.nodes={retained.nodes.size(),nodes.size()};
            if(!copy_annotation(nodes,retained.nodes)||!take(report.annotation_work)||!retained.contexts.push(value,work.err))return false;
            retained.memory.note_copy(sizeof(value));
          }
        }
        if(!take(report.member_work)||!retained.partitions.push(result,work.err))return false;
        retained.memory.note_copy(sizeof(result));
      }
      if(!take(report.member_work)||!retained.ports.push(row,work.err))return false;
      retained.memory.note_copy(sizeof(row));
    }
    if(!copy_annotation({old.outside.data(),old.outside.size()},retained.outside))return false;
    return compact(retained)&&validate_source(retained)&&work.take(0);
  }

  // Active bank-empty compatibility path. Legacy selector words require the
  // historical finite side alternatives; surviving descendants stay symbolic.
  bool reify_retired_legacy(values& retained,uint64_t source) noexcept {
    const auto& old=*sources[source];const auto& map=mapping[source];
    retained.clear();
    if(!work.take())return false;
    retained.band=old.band;retained.limits=old.limits;retained.revision=old.revision;
    retained.leaves=old.leaves;retained.sites=old.sites;retained.classes=old.classes;
    retained.legacy_origins=old.legacy_origins;
    const auto copy_set=[&](range input,range& result) noexcept {
      if(!valid_range(input,old.members.size()))return fail(work.err,errc::invalid_graph,input.first,"local reification member span is invalid");
      result={retained.members.size(),input.count};
      for(uint64_t n=0;n<input.count;++n){
        if(!take(report.member_work)||!retained.members.push(old.members[size_t(input.first+n)],work.err))return false;
        retained.memory.note_copy(sizeof(uint64_t));
      }
      return true;
    };
    if(!copy_set(old.primary,retained.primary))return false;
    for(const auto input:old.protected_members){range result{};
      if(!copy_set(input,result)||!take(report.member_work)||!retained.protected_members.push(result,work.err))return false;
      retained.memory.note_copy(sizeof(result));
    }
    struct reference_choice {uint64_t port{},partition{},left{},right{};};
    struct frame {range nodes{};uint64_t node{},phase{},ready[2]{none,none},choice{none};};
    buffer<reference_choice> choices{query,true};
    buffer<frame> stack{query,true};
    buffer<rs_conditional_annotation> expanded{query,true};
    const auto emit=[&](rs_conditional_annotation node) noexcept {
      if(!take(report.annotation_work)||!expanded.push(node,work.err))return false;
      query.note_copy(sizeof(node));return true;
    };
    const auto push=[&](range nodes,uint64_t node) noexcept {
      if(!valid_range(nodes,old.nodes.size())||!nodes.count||node>=nodes.count||stack.size()>=old.nodes.size())
        return fail(work.err,errc::invalid_graph,node,"local reification traversal range or depth is invalid");
      if(!take(report.annotation_work)||!stack.push({nodes,node},work.err))return false;
      query.note_copy(sizeof(frame));return true;
    };
    const auto finish=[&](uint64_t root) noexcept {
      stack.pop();
      if(!stack.empty()){
        auto& parent=stack[stack.size()-1];
        if(!parent.phase||parent.phase>2)return fail(work.err,errc::invalid_graph,root,"local reification return edge is invalid");
        if(!take(report.annotation_work))return false;
        parent.ready[parent.phase-1]=root;query.note_copy(sizeof(uint64_t));
      }
      return true;
    };
    const auto expand=[&](range input,size_t& used) noexcept {
      expanded.clear();stack.clear();used=0;
      if(!input.count)return fail(work.err,errc::invalid_graph,input.first,"local reification context is empty");
      if(!push(input,input.count-1))return false;
      while(!stack.empty()){
        if(!work.take())return false;
        auto& current=stack[stack.size()-1];const auto node=old.nodes[size_t(current.nodes.first+current.node)];
        if(node.kind==rs_conditional_annotation_kind::logical_leaf){
          if(!emit(node)||!finish(expanded.size()-1))return false;
          continue;
        }
        if(node.kind==rs_conditional_annotation_kind::selected_reference){
          if(node.value>=map.size())return fail(work.err,errc::invalid_graph,node.value,"local reification reference is invalid");
          const auto mapped=map[size_t(node.value)];
          if(mapped!=none){
            auto rebound=node;rebound.value=mapped;
            if(!emit(rebound)||!finish(expanded.size()-1))return false;
            continue;
          }
          if(!current.phase){
            const auto& lost=old.ports[size_t(node.value)];
            if(lost.role!=rs_conditional_port_role::optional||!lost.partitions.count)
              return fail(work.err,errc::invalid_graph,node.value,"local reification cannot retire a required port");
            // A different ancestor row may reach a different descendant.
            // Retain only the currently reached prefix of the odometer.
            if(used<choices.size()&&choices[used].port!=node.value){
              while(choices.size()>used){
                if(!work.take())return false;
                choices.pop();
              }
            }
            if(used==choices.size()){
              if(!take(report.annotation_work)||!choices.push({node.value,lost.partitions.first,0,0},work.err))return false;
              query.note_copy(sizeof(reference_choice));
            }
            current.choice=used++;query.note_copy(sizeof(uint64_t));
          }
        }else if(node.kind!=rs_conditional_annotation_kind::binary)
          return fail(work.err,errc::invalid_graph,current.node,"local reification annotation kind is invalid");
        if(current.phase<2){
          const auto side=current.phase++;query.note_copy(sizeof(uint64_t));
          range child=current.nodes;uint64_t at=side?node.right:node.left;
          if(node.kind==rs_conditional_annotation_kind::selected_reference){
            if(current.choice>=choices.size())return fail(work.err,errc::invalid_graph,current.choice,"local reification choice is missing");
            const auto choice=choices[size_t(current.choice)];const auto& part=old.partitions[size_t(choice.partition)];
            const auto ordinal=side?choice.right:choice.left;
            child=old.contexts[size_t(part.contexts[side].first+ordinal)].nodes;
            if(!child.count)return fail(work.err,errc::invalid_graph,ordinal,"local reification side is empty");
            at=child.count-1;
          }
          if(!push(child,at))return false;
        }else{
          const auto left=current.ready[0],right=current.ready[1];
          if(left==none||right==none)return fail(work.err,errc::invalid_graph,current.node,"local reification child is missing");
          if(!emit({rs_conditional_annotation_kind::binary,0,left,right})||!finish(expanded.size()-1))return false;
        }
      }
      while(choices.size()>used){
        if(!work.take())return false;
        choices.pop();
      }
      return work.take(0);
    };
    for(size_t p=0;p<old.ports.size();++p){
      if(!work.take())return false;
      const auto mapped=map[p];if(mapped==none)continue;
      if(mapped!=retained.ports.size())
        return fail(work.err,errc::invalid_graph,p,"local reification surviving PLAN order differs");
      auto row=old.ports[p];auto parent=row.parent;size_t steps{};
      while(parent!=none&&map[size_t(parent)]==none){
        if(!work.take()||++steps>old.ports.size())return false;
        parent=old.ports[size_t(parent)].parent;
      }
      row.parent=parent==none?none:map[size_t(parent)];
      row.depth=row.parent==none?1:retained.ports[size_t(row.parent)].depth+1;
      if(!copy_set(row.members,row.members))return false;
      const auto partitions=old.ports[p].partitions;
      row.partitions={retained.partitions.size(),partitions.count};uint64_t products{};
      for(uint64_t q=0;q<partitions.count;++q){
        const auto& input=old.partitions[size_t(partitions.first+q)];partition result{};
        for(unsigned side=0;side<2;++side){
          if(!copy_set(input.members[side],result.members[side]))return false;
          result.contexts[side]={retained.contexts.size(),0};
          for(uint64_t c=0;c<input.contexts[side].count;++c){
            const auto& context=old.contexts[size_t(input.contexts[side].first+c)];
            choices.clear();bool finished{};
            while(!finished){
              size_t used{};if(!expand(context.nodes,used))return false;
              bool duplicate{};
              for(uint64_t i=0;i<result.contexts[side].count&&!duplicate;++i){
                const auto span=retained.contexts[size_t(result.contexts[side].first+i)].nodes;
                if(!take(report.comparison_work))return false;
                if(span.count!=expanded.size())continue;
                duplicate=true;
                for(size_t n=0;n<expanded.size();++n){
                  if(!take(report.comparison_work))return false;
                  const auto& a=retained.nodes[size_t(span.first+n)];const auto& b=expanded[n];
                  if(a.kind!=b.kind||a.value!=b.value||a.left!=b.left||a.right!=b.right){duplicate=false;break;}
                }
              }
              if(!duplicate){
                if(result.contexts[side].count>=retained.limits.max_options)
                  return fail(work.err,errc::resource_limit,p,"local reification side option limit reached");
                auto value=context;value.nodes={retained.nodes.size(),expanded.size()};
                for(const auto node:expanded){
                  if(!take(report.annotation_work)||!retained.nodes.push(node,work.err))return false;
                  retained.memory.note_copy(sizeof(node));
                }
                if(!take(report.annotation_work)||!retained.contexts.push(value,work.err))return false;
                retained.memory.note_copy(sizeof(value));++result.contexts[side].count;
              }
              finished=true;
              for(size_t i=choices.size();i;--i){
                if(!work.take())return false;
                auto& choice=choices[i-1];const auto& part=old.partitions[size_t(choice.partition)];
                const auto span=old.ports[size_t(choice.port)].partitions;
                ++choice.right;
                if(choice.right<part.contexts[1].count)finished=false;
                else{choice.right=0;++choice.left;
                  if(choice.left<part.contexts[0].count)finished=false;
                  else{choice.left=0;++choice.partition;
                    if(choice.partition<span.first+span.count)finished=false;
                    else choice.partition=span.first;}}
                query.note_copy(sizeof(choice));if(!finished)break;
              }
            }
          }
        }
        uint64_t product{};
        if(!checked_mul(result.contexts[0].count,result.contexts[1].count,product)||!add(products,product,work.err))
          return work.err.code!=errc::none?false:fail(work.err,errc::overflow,p,"local reification products overflow");
        if(products>retained.limits.max_derivations)
          return fail(work.err,errc::resource_limit,p,"local reification derivation limit reached");
        if(!take(report.member_work)||!retained.partitions.push(result,work.err))return false;
        retained.memory.note_copy(sizeof(result));
      }
      if(!take(report.member_work)||!retained.ports.push(row,work.err))return false;
      retained.memory.note_copy(sizeof(row));
    }
    for(auto node:old.outside){
      if(node.kind==rs_conditional_annotation_kind::selected_reference){
        const auto next=map[size_t(node.value)];
        if(next==none)return fail(work.err,errc::invalid_graph,node.value,"local reification outside references a retired port");
        node.value=next;
      }
      if(!take(report.annotation_work)||!retained.outside.push(node,work.err))return false;
      retained.memory.note_copy(sizeof(node));
    }
    return validate_source(retained)&&work.take(0);
  }
  bool reify_retired(values& retained,uint64_t source=0) noexcept {
    return sources[source]->expressions.nodes.empty()?reify_retired_legacy(retained,source):
      reify_retired_rich(retained,source);
  }

};
bool preflight(const values& old,const values& next,values& out,memory_budget& query,error& err) noexcept {
  if(&out==&old||&out==&next)return fail(err,errc::invalid_graph,0,"local value update needs a separate destination");
  if(&query==&old.memory||&query==&next.memory||&query==&out.memory)
    return fail(err,errc::invalid_graph,0,"local value update needs distinct query storage");
  return true;
}
}

static bool merge_aligned(const values& previous,const values& incoming,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,buffer<uint64_t>& changed_ports,bool& outside_changed,error& err) noexcept {
  report={};changed_ports.clear();outside_changed=false;
  if(!preflight(previous,incoming,out,query,err))return false;
  out.clear();observer observation{out,query,report};update call{previous,incoming,out,query,limits,report,err};
  uint64_t unused{};
  if(!call.work.take(0)||!call.validate_source(previous)||!call.validate_source(incoming)||!call.bindings()||
     !call.map_ports(false,unused)||!call.initialize_output(false))return false;
  bool outside_same{};
  if(!call.same_annotations(0,{previous.outside.data(),previous.outside.size()},
      1,{incoming.outside.data(),incoming.outside.size()},outside_same))return false;
  buffer<uint8_t> changed{query,true},closure{query,true};buffer<uint64_t> incoming_port{query,true};
  if(!call.work.take()||!changed.resize(previous.ports.size(),err)||!closure.resize(previous.ports.size(),err)||
     !incoming_port.resize(previous.ports.size(),err))return false;
  for(auto& port:incoming_port){if(!call.work.take())return false;port=none;query.note_copy(sizeof(uint64_t));}
  for(size_t p=0;p<incoming.ports.size();++p){
    if(!call.work.take())return false;
    incoming_port[size_t(call.mapping[1][p])]=p;query.note_copy(sizeof(uint64_t));
  }
  for(size_t p=0;p<previous.ports.size();++p){
    call.parts.clear();call.contexts.clear();bool baseline{},added{};
    if(!call.stage_port(0,p,true,false,unused,baseline))return false;
    if(incoming_port[p]!=none&&!call.stage_port(1,incoming_port[p],false,false,unused,added,true))return false;
    uint64_t expression{};bool expression_added{};
    if(!call.family_expression(p,incoming_port[p],expression,expression_added))return false;
    added|=expression_added;
    if(!call.emit_port(0,p,added,false))return false;
    out.ports[p].expression_root=expression;out.memory.note_copy(sizeof(uint64_t));
    if(added){
      changed[p]=1;query.note_copy(sizeof(uint8_t));auto ancestor=uint64_t(p);size_t steps{};
      while(ancestor!=none){
        if(!call.work.take()||ancestor>=previous.ports.size()||++steps>previous.ports.size())
          return err.code!=errc::none?false:fail(err,errc::invalid_graph,p,"local value merge ancestor closure is invalid");
        closure[size_t(ancestor)]=1;query.note_copy(sizeof(uint8_t));ancestor=previous.ports[size_t(ancestor)].parent;
      }
    }
  }
  for(size_t p=0;p<closure.size();++p){
    if(!call.work.take())return false;
    if(closure[p]){out.ports[p].compiled_revision=out.revision;out.memory.note_copy(sizeof(uint64_t));}
  }
  if(!call.copy_annotations(0,{previous.outside.data(),previous.outside.size()},out.outside)||
     !call.compact(out)||!call.validate_source(out))return false;
  // Only a completed ordered output publishes coverage. QUERY owns this small
  // caller result bank, so its writes and any growth share the same accounting.
  for(size_t p=0;p<changed.size();++p)if(changed[p]){
    if(!call.work.take()||!changed_ports.push(p,err)){changed_ports.clear();return false;}
    query.note_copy(sizeof(uint64_t));
  }
  if(!call.work.take(0)){changed_ports.clear();return false;}
  outside_changed=!outside_same;report.completed=true;return true;
}

bool identity_word(const values&,uint64_t,buffer<rs_conditional_chart_choice>&,
    memory_budget&,memory_budget&,rs_context_limits,metrics&,error&,const rs_conditional_chart_choice*) noexcept;
bool merge_endpoint_values(const values& previous,const values& incoming,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,buffer<uint64_t>& changed_ports,bool& outside_changed,
    uint64_t& new_contexts,uint64_t& retired_ports,uint64_t& retired_contexts,error& err,
    endpoint_stage_selection selection) noexcept {
  report={};changed_ports.clear();outside_changed=false;new_contexts=retired_ports=retired_contexts=0;
  if(!preflight(previous,incoming,out,query,err))return false;
  out.clear();observer observation{out,query,report};update call{previous,incoming,out,query,limits,report,err};
  if(!call.work.take(0)||!call.validate_source(previous)||!call.validate_source(incoming)||!call.bindings())return false;
  buffer<uint8_t> retire{query,true};
  if(!call.work.take()||!call.mapping[0].resize(previous.ports.size(),err)||
     !call.mapping[1].resize(incoming.ports.size(),err)||!retire.resize(previous.ports.size(),err))return false;
  for(auto& p:call.mapping[0]){if(!call.work.take())return false;p=none;query.note_copy(sizeof(p));}
  for(auto& p:call.mapping[1]){if(!call.work.take())return false;p=none;query.note_copy(sizeof(p));}
  uint64_t last=none,extra{};
  for(size_t p=0;p<incoming.ports.size();++p){
    uint64_t found=none;
    for(size_t q=0;q<previous.ports.size();++q){bool same{};
      if(!call.same_members(incoming,incoming.ports[p].members,previous,previous.ports[q].members,same))return false;
      if(same){if(found!=none)return fail(err,errc::invalid_graph,p,"endpoint PLAN repeats a membership");found=q;}
    }
    if(found==none){
      if(incoming.ports[p].role!=rs_conditional_port_role::optional)
        return fail(err,errc::unsupported,p,"endpoint introduces a missing mandatory definition");
      if(!add(extra,1,err))return false;
      continue;
    }
    if((last!=none&&found<=last)||previous.ports[size_t(found)].role!=incoming.ports[p].role||
       previous.ports[size_t(found)].preorder!=incoming.ports[p].preorder)
      return fail(err,errc::invalid_graph,p,"endpoint PLAN order or role differs");
    last=found;call.mapping[0][size_t(found)]=p;call.mapping[1][p]=found;query.note_copy(2*sizeof(uint64_t));
  }
  for(size_t p=0;p<previous.ports.size();++p){
    if(!call.work.take())return false;
    if(call.mapping[0][p]==none&&previous.ports[p].role!=rs_conditional_port_role::optional)
      return fail(err,errc::unsupported,p,"endpoint removes a mandatory definition");
  }
  // Missing childless optionals remain inactive choices. Only a surviving
  // reference bypassing an absent ancestor needs that ancestor inlined.
  const auto mark=[&](ogi::span<const rs_conditional_annotation> nodes) noexcept {
    for(const auto& node:nodes){
      if(!call.take(report.annotation_work))return false;
      if(node.kind!=rs_conditional_annotation_kind::selected_reference)continue;
      auto target=call.mapping[1][size_t(node.value)];
      if(target==none)continue;
      auto parent=previous.ports[size_t(target)].parent;size_t steps{};
      while(parent!=none&&call.mapping[0][size_t(parent)]==none){
        if(!call.work.take()||++steps>previous.ports.size())return false;
        if(previous.ports[size_t(parent)].role!=rs_conditional_port_role::optional)
          return fail(err,errc::unsupported,parent,"endpoint bypasses a mandatory definition");
        retire[size_t(parent)]=1;query.note_copy(1);parent=previous.ports[size_t(parent)].parent;
      }
    }
    return true;
  };
  if(!mark({incoming.nodes.data(),incoming.nodes.size()})||!mark({incoming.outside.data(),incoming.outside.size()}))return false;
  uint64_t ports{},contexts{},next{};
  for(size_t p=0;p<previous.ports.size();++p){
    if(!call.work.take())return false;
    if(retire[p]){
      call.mapping[0][p]=none;
      if(!add(ports,1,err)||!call.count_retired_port(p,contexts))return false;
    }else call.mapping[0][p]=next++;
    query.note_copy(sizeof(uint64_t));
  }
  next=0;
  for(auto& p:call.mapping[1]){
    if(!call.work.take())return false;
    if(p!=none)p=next++;
    query.note_copy(sizeof(uint64_t));
  }
  values old_normal{out.memory},incoming_normal{out.memory};
  if(ports&&!call.reify_retired(old_normal))return false;
  if(extra&&!call.reify_retired(incoming_normal,1))return false;
  const auto& base=ports?old_normal:previous;
  const auto& proposal=extra?incoming_normal:incoming;
  metrics merged{};buffer<uint64_t> changed{query,true};bool outside{};
  const bool done=merge_aligned(base,proposal,out,query,call.remaining(),merged,changed,outside,err);
  if(!call.absorb(merged)||!done)return false;
  if(out.contexts.size()<base.contexts.size())return fail(err,errc::invalid_graph,0,"endpoint merge lost a normalized context");
  const auto added=out.contexts.size()-base.contexts.size();
  for(size_t p=0;p<previous.ports.size();++p){
    if(!call.work.take())return false;
    bool affected=retire[p]||(previous.ports[p].parent!=none&&retire[size_t(previous.ports[p].parent)]);
    if(ports&&!affected){
      const auto rows=previous.ports[p].partitions;
      for(uint64_t q=0;q<rows.count&&!affected;++q){const auto& row=previous.partitions[size_t(rows.first+q)];
        for(unsigned n=0;n<2&&!affected;++n)for(uint64_t c=0;c<row.contexts[n].count&&!affected;++c){
          const auto span=previous.contexts[size_t(row.contexts[n].first+c)].nodes;
          for(uint64_t a=0;a<span.count;++a){
            if(!call.take(report.annotation_work))return false;
            const auto node=previous.nodes[size_t(span.first+a)];
            if(node.kind==rs_conditional_annotation_kind::selected_reference&&retire[size_t(node.value)]){affected=true;break;}
          }
        }
      }
    }
    if(!affected)for(const auto q:changed){
      if(!call.work.take())return false;
      if(call.mapping[0][p]==q){affected=true;break;}
    }
    if(affected){if(!changed_ports.push(p,err))return false;query.note_copy(sizeof(uint64_t));}
  }
  if(ports)for(auto& row:out.ports){
    if(!call.work.take())return false;
    row.family_revision=row.compiled_revision=out.revision;out.memory.note_copy(2*sizeof(uint64_t));
  }
  if(selection.root!=none){
    if(selection.root>=previous.ports.size()||!selection.word||!selection.owner)
      return fail(err,errc::invalid_graph,selection.root,"endpoint selection root or storage is unavailable");
    uint64_t root=none;
    for(size_t p=0;p<incoming.ports.size();++p){bool same{};
      if(!call.same_members(previous,previous.ports[size_t(selection.root)].members,incoming,incoming.ports[p].members,same))return false;
      if(same){root=p;break;}
    }
    if(root==none)return fail(err,errc::unsupported,selection.root,"endpoint selection root disappeared");
    buffer<rs_conditional_chart_choice> word{query,true};metrics selected{};
    const bool keyed=identity_word(incoming,root,word,query,query,call.remaining(),selected,err,nullptr);
    if(!call.absorb(selected)||!keyed)return false;
    metrics rebound{};
    const bool kept=rebind_selected_word(incoming,root,{word.data(),word.size()},out,*selection.word,
      *selection.owner,query,call.remaining(),rebound,err);
    if(!call.absorb(rebound)||!kept)return false;
  }
  if(!call.work.take(0))return false;
  new_contexts=added;retired_ports=ports;retired_contexts=contexts;outside_changed=outside;report.completed=true;return true;
}

bool merge(const values& previous,const values& incoming,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,buffer<uint64_t>& changed_ports,bool& outside_changed,error& err) noexcept {
  uint64_t added{},ports{},contexts{};
  return merge_endpoint_values(previous,incoming,out,query,limits,report,changed_ports,outside_changed,
    added,ports,contexts,err);
}

namespace {
bool selected_word(const values& model,uint64_t root,const buffer<rs_conditional_chart_choice>* selections,
    buffer<rs_conditional_chart_choice>& out,memory_budget& word_owner,memory_budget& scratch,rs_context_limits limits,metrics& report,error& err,
    const rs_conditional_chart_choice* root_choice=nullptr) noexcept {
  struct action {range nodes{};uint64_t id{};bool port{};};
  meter work{limits,report.work,report.cancelled,err};buffer<action> stack{scratch,true};buffer<uint8_t> seen{scratch,true};
  out.clear();
  if(root>=model.ports.size()||!seen.reserve(model.ports.size(),err)||!stack.reserve(model.nodes.size()+model.ports.size()+1,err))
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,root,"local selected word root is unavailable");
  for(size_t p=0;p<model.ports.size();++p){if(!work.take()||!seen.push(0,err))return false;scratch.note_copy(1);}
  const auto push=[&](action a) noexcept {if(!work.take()||!stack.push(a,err))return false;scratch.note_copy(sizeof(a));return true;};
  if(!push({{},root,true}))return false;
  while(!stack.empty()){
    if(!work.take())return false;
    const auto a=stack[stack.size()-1];stack.pop();
    if(a.port){
      if(a.id>=model.ports.size()||seen[size_t(a.id)])return fail(err,errc::invalid_graph,a.id,"local selected word repeats a port");
      auto choice=selections?(*selections)[size_t(a.id)]:rs_conditional_chart_choice{a.id,0,0,0};
      if(root_choice&&a.id==root)choice=*root_choice;
      const auto& p=model.ports[size_t(a.id)];
      if(choice.partition>=p.partitions.count)return fail(err,errc::invalid_graph,a.id,"local selected word has no retained partition");
      const auto& part=model.partitions[size_t(p.partitions.first+choice.partition)];
      if(choice.left>=part.contexts[0].count||choice.right>=part.contexts[1].count)
        return fail(err,errc::invalid_graph,a.id,"local selected word has no retained side");
      if(!work.take()||!out.push(choice,err))return false;
      word_owner.note_copy(sizeof(choice));
      seen[size_t(a.id)]=1;scratch.note_copy(1);
      const auto l=model.contexts[size_t(part.contexts[0].first+choice.left)].nodes;
      const auto r=model.contexts[size_t(part.contexts[1].first+choice.right)].nodes;
      if(!l.count||!r.count)return fail(err,errc::invalid_graph,a.id,"local selected word has an empty context");
      if(!push({r,r.count-1,false})||!push({l,l.count-1,false}))return false;
    }else{
      if(!valid_range(a.nodes,model.nodes.size())||a.id>=a.nodes.count)return fail(err,errc::invalid_graph,a.id,"local selected word annotation is unavailable");
      const auto& node=model.nodes[size_t(a.nodes.first+a.id)];
      if(node.kind==rs_conditional_annotation_kind::selected_reference){if(!push({{},node.value,true}))return false;}
      else if(node.kind==rs_conditional_annotation_kind::binary){if(!push({a.nodes,node.right,false})||!push({a.nodes,node.left,false}))return false;}
      else if(node.kind==rs_conditional_annotation_kind::rich_reference)
        return fail(err,errc::unsupported,a.id,"legacy selected words cannot select a closed rich expression");
      else if(node.kind!=rs_conditional_annotation_kind::logical_leaf)return fail(err,errc::invalid_graph,a.id,"local selected word annotation kind is invalid");
    }
  }
  return work.take(0);
}
}
bool identity_word(const values& model,uint64_t root,buffer<rs_conditional_chart_choice>& out,
    memory_budget& word_owner,memory_budget& scratch,rs_context_limits limits,metrics& report,error& err,
    const rs_conditional_chart_choice* root_choice) noexcept {
  report={};const auto before=out.size();(void)before;
  const bool done=selected_word(model,root,nullptr,out,word_owner,scratch,limits,report,err,root_choice);report.completed=done;return done;
}
bool rebind_selected_word(const values& previous,uint64_t root,ogi::span<const rs_conditional_chart_choice> word,
    const values& next,buffer<rs_conditional_chart_choice>& out,memory_budget& word_owner,memory_budget& query,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};values unused{word_owner};observer observation{unused,query,report};
  update call{previous,next,unused,query,limits,report,err};
  if(!call.validate_source(previous)||!call.validate_source(next))return false;
  if(previous.leaves!=next.leaves||previous.sites!=next.sites||previous.classes!=next.classes||
     (root!=none&&root>=previous.ports.size()))
    return fail(err,errc::invalid_graph,root,"selected tree domain or root differs");
  buffer<uint64_t> pick{query,true};buffer<uint8_t> seen{query,true};
  if(!call.work.take()||!pick.resize(previous.ports.size(),err)||!seen.resize(previous.ports.size(),err))return false;
  for(auto& p:pick){if(!call.work.take())return false;p=none;query.note_copy(sizeof(p));}
  for(size_t i=0;i<word.size();++i){
    if(!call.work.take())return false;
    const auto c=word[i];
    if(c.port>=previous.ports.size()||pick[size_t(c.port)]!=none)
      return fail(err,errc::invalid_graph,c.port,"selected tree repeats or escapes its PLAN");
    const auto& row=previous.ports[size_t(c.port)];
    if(c.partition>=row.partitions.count)return fail(err,errc::invalid_graph,c.port,"selected tree partition is invalid");
    const auto& part=previous.partitions[size_t(row.partitions.first+c.partition)];
    if(c.left>=part.contexts[0].count||c.right>=part.contexts[1].count)
      return fail(err,errc::invalid_graph,c.port,"selected tree context is invalid");
    pick[size_t(c.port)]=i;query.note_copy(sizeof(uint64_t));
  }
  struct frame {range nodes{};uint64_t node{},phase{},child[2]{none,none};bool outside{},port{};};
  buffer<frame> stack{query,true};buffer<rs_conditional_annotation> tree{query,true};
  const auto push=[&](frame f) noexcept {if(!call.take(report.annotation_work)||!stack.push(f,err))return false;query.note_copy(sizeof(f));return true;};
  if(root==none){if(previous.outside.empty()||!push({{0,previous.outside.size()},previous.outside.size()-1,0,{none,none},true,false}))return false;}
  else if(!push({{},root,0,{none,none},false,true}))return false;
  while(!stack.empty()){
    if(!call.work.take())return false;
    auto& f=stack[stack.size()-1];
    const auto node=f.port?rs_conditional_annotation{rs_conditional_annotation_kind::selected_reference,f.node,0,0}:
      (f.outside?previous.outside[size_t(f.node)]:previous.nodes[size_t(f.nodes.first+f.node)]);
    if(node.kind==rs_conditional_annotation_kind::rich_reference)
      return fail(err,errc::unsupported,node.value,"legacy selected tree cannot select a closed rich expression");
    if(node.kind==rs_conditional_annotation_kind::selected_reference&&!f.phase){
      if(node.value>=pick.size()||pick[size_t(node.value)]==none||seen[size_t(node.value)])
        return fail(err,errc::invalid_graph,node.value,"selected tree is missing or repeats a reached choice");
      seen[size_t(node.value)]=1;query.note_copy(1);
    }
    if(node.kind!=rs_conditional_annotation_kind::logical_leaf&&f.phase<2){
      const auto n=f.phase++;query.note_copy(sizeof(uint64_t));
      auto span=f.nodes;auto child=n?node.right:node.left;bool exterior=f.outside;
      if(node.kind==rs_conditional_annotation_kind::selected_reference){
        const auto c=word[size_t(pick[size_t(node.value)])];const auto& row=previous.ports[size_t(node.value)];
        const auto& part=previous.partitions[size_t(row.partitions.first+c.partition)];
        span=previous.contexts[size_t(part.contexts[n].first+(n?c.right:c.left))].nodes;child=span.count-1;exterior=false;
      }
      if(!push({span,child,0,{none,none},exterior,false}))return false;
      continue;
    }
    const auto emitted=node.kind==rs_conditional_annotation_kind::logical_leaf?node:
      rs_conditional_annotation{rs_conditional_annotation_kind::binary,0,f.child[0],f.child[1]};
    if(!call.take(report.annotation_work)||!tree.push(emitted,err))return false;
    query.note_copy(sizeof(emitted));const auto at=tree.size()-1;stack.pop();
    if(!stack.empty()){auto& parent=stack[stack.size()-1];parent.child[parent.phase-1]=at;query.note_copy(sizeof(uint64_t));}
  }
  for(size_t p=0;p<pick.size();++p){if(!call.work.take())return false;
    if(pick[p]!=none&&!seen[p])return fail(err,errc::invalid_graph,p,"selected tree contains an unreached choice");}
  struct stats {uint64_t count{},minimum{};};buffer<stats> sizes{query,true};
  for(const auto node:tree){
    if(!call.work.take())return false;
    stats value{1,node.value};
    if(node.kind==rs_conditional_annotation_kind::binary){
      if(node.left>=sizes.size()||node.right>=sizes.size()||
         !checked_add(sizes[size_t(node.left)].count,sizes[size_t(node.right)].count,value.count))
        return fail(err,errc::overflow,0,"selected tree clade extent overflows");
      value.minimum=sizes[size_t(node.left)].minimum<sizes[size_t(node.right)].minimum?
        sizes[size_t(node.left)].minimum:sizes[size_t(node.right)].minimum;
    }
    if(!sizes.push(value,err))return false;
    query.note_copy(sizeof(value));
  }
  buffer<uint64_t> bound{query,true},nodes{query,true};buffer<rs_conditional_chart_choice> chosen{query,true};
  if(!call.work.take()||!bound.resize(next.ports.size(),err)||!chosen.resize(next.ports.size(),err))return false;
  for(size_t p=0;p<next.ports.size();++p){if(!call.work.take())return false;
    bound[p]=none;chosen[p]={p,none,none,none};query.note_copy(sizeof(uint64_t)+sizeof(rs_conditional_chart_choice));}
  struct pair {uint64_t concrete{},annotation{};};buffer<pair> compare{query,true};
  const auto match=[&](uint64_t concrete,range span,bool exterior,bool& same) noexcept {
    same=false;compare.clear();if(!span.count)return fail(err,errc::invalid_graph,0,"selected target context is empty");
    const auto put=[&](pair p) noexcept {if(!call.take(report.comparison_work)||!compare.push(p,err))return false;query.note_copy(sizeof(p));return true;};
    if(!put({concrete,span.count-1}))return false;
    while(!compare.empty()){
      if(!call.take(report.comparison_work))return false;
      const auto p=compare[compare.size()-1];compare.pop();
      const auto a=tree[size_t(p.concrete)];const auto b=exterior?next.outside[size_t(p.annotation)]:next.nodes[size_t(span.first+p.annotation)];
      if(b.kind==rs_conditional_annotation_kind::selected_reference){
        if(bound[size_t(b.value)]!=p.concrete||chosen[size_t(b.value)].partition==none)return true;
      }else if(a.kind!=b.kind||(b.kind==rs_conditional_annotation_kind::logical_leaf&&a.value!=b.value))return true;
      else if(b.kind==rs_conditional_annotation_kind::binary&&
        (!put({a.right,b.right})||!put({a.left,b.left})))return false;
    }
    same=true;return true;
  };
  uint64_t target_root=none;
  for(size_t ordinal=next.ports.size();ordinal;--ordinal){
    const auto p=ordinal-1;const auto& row=next.ports[p];
    for(size_t n=0;n<tree.size();++n){
      if(!call.take(report.comparison_work))return false;
      if(sizes[n].count!=row.members.count||!row.members.count||sizes[n].minimum!=next.members[size_t(row.members.first)])continue;
      nodes.clear();if(!nodes.push(n,err))return false;query.note_copy(sizeof(uint64_t));bool same=true;
      while(!nodes.empty()&&same){
        if(!call.take(report.comparison_work))return false;
        const auto id=nodes[nodes.size()-1];nodes.pop();const auto node=tree[size_t(id)];
        if(node.kind==rs_conditional_annotation_kind::logical_leaf){
          uint64_t lo{},hi=row.members.count;
          while(lo<hi){if(!call.take(report.comparison_work))return false;const auto middle=lo+(hi-lo)/2;
            if(next.members[size_t(row.members.first+middle)]<node.value)lo=middle+1;else hi=middle;}
          same=lo<row.members.count&&next.members[size_t(row.members.first+lo)]==node.value;
        }else {if(!nodes.push(node.right,err)||!nodes.push(node.left,err))return false;query.note_copy(2*sizeof(uint64_t));}
      }
      if(same){bound[p]=n;query.note_copy(sizeof(uint64_t));break;}
    }
    if(bound[p]==none||tree[size_t(bound[p])].kind!=rs_conditional_annotation_kind::binary)continue;
    const auto split=tree[size_t(bound[p])];
    for(uint64_t q=0;q<row.partitions.count&&chosen[p].partition==none;++q){
      if(!call.work.take())return false;
      const auto& part=next.partitions[size_t(row.partitions.first+q)];uint64_t options[2]{none,none};
      for(unsigned side=0;side<2;++side)for(uint64_t c=0;c<part.contexts[side].count;++c){bool same{};
        if(!match(side?split.right:split.left,next.contexts[size_t(part.contexts[side].first+c)].nodes,false,same))return false;
        if(same){options[side]=c;break;}
      }
      if(options[0]!=none&&options[1]!=none){chosen[p]={p,q,options[0],options[1]};query.note_copy(sizeof(rs_conditional_chart_choice));}
    }
    if(root!=none){bool same{};
      if(!call.same_members(previous,previous.ports[size_t(root)].members,next,row.members,same))return false;
      if(same){
        if(previous.ports[size_t(root)].role!=row.role)return fail(err,errc::invalid_graph,p,"selected target root role differs");
        target_root=p;
      }
    }
  }
  if(root==none){bool same{};if(!match(tree.size()-1,{0,next.outside.size()},true,same))return false;
    if(!same)return fail(err,errc::unsupported,0,"selected whole tree is absent from target grammar");}
  else if(target_root==none||bound[size_t(target_root)]!=tree.size()-1||chosen[size_t(target_root)].partition==none)
    return fail(err,errc::unsupported,root,"selected subtree is absent from target grammar");
  buffer<uint8_t> used{query,true};if(!call.work.take()||!used.resize(next.ports.size(),err))return false;
  struct action {range nodes{};uint64_t node{};bool port{},outside{};};buffer<action> pending{query,true};
  const auto put=[&](action a) noexcept {if(!call.take(report.annotation_work)||!pending.push(a,err))return false;query.note_copy(sizeof(a));return true;};
  if(root==none){if(!put({{0,next.outside.size()},next.outside.size()-1,false,true}))return false;}
  else if(!put({{},target_root,true,false}))return false;
  while(!pending.empty()){
    if(!call.work.take())return false;
    const auto a=pending[pending.size()-1];pending.pop();
    if(a.port){
      if(used[size_t(a.node)]||chosen[size_t(a.node)].partition==none)return fail(err,errc::invalid_graph,a.node,"selected target word is incoherent");
      used[size_t(a.node)]=1;query.note_copy(1);const auto c=chosen[size_t(a.node)];
      const auto& row=next.ports[size_t(a.node)];const auto& part=next.partitions[size_t(row.partitions.first+c.partition)];
      const auto l=next.contexts[size_t(part.contexts[0].first+c.left)].nodes,r=next.contexts[size_t(part.contexts[1].first+c.right)].nodes;
      if(!put({r,r.count-1,false,false})||!put({l,l.count-1,false,false}))return false;
    }else {const auto node=a.outside?next.outside[size_t(a.node)]:next.nodes[size_t(a.nodes.first+a.node)];
      if(node.kind==rs_conditional_annotation_kind::selected_reference){if(!put({{},node.value,true,false}))return false;}
      else if(node.kind==rs_conditional_annotation_kind::binary&&(!put({a.nodes,node.right,false,a.outside})||!put({a.nodes,node.left,false,a.outside})))return false;}
  }
  buffer<rs_conditional_chart_choice> staged{word_owner,true};
  for(size_t p=0;p<used.size();++p){if(!call.work.take())return false;if(used[p]){
    if(!staged.push(chosen[p],err))return false;
    word_owner.note_copy(sizeof(rs_conditional_chart_choice));}}
  if(!call.work.take(0))return false;
  out=static_cast<buffer<rs_conditional_chart_choice>&&>(staged);report.completed=true;return true;
}

bool merge_with_selection(const values& previous,const values& incoming,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,buffer<uint64_t>& changed,bool& outside,uint64_t root,
    buffer<rs_conditional_chart_choice>& word,memory_budget& word_owner,error& err) noexcept {
  uint64_t added{},ports{},contexts{};
  return merge_endpoint_values(previous,incoming,out,query,limits,report,changed,outside,
    added,ports,contexts,err,{root,&word,&word_owner});
}

bool rebase(const values& previous,const values& identity,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,uint64_t& retired_ports,uint64_t& retired_contexts,error& err) noexcept {
  report={};retired_ports=retired_contexts=0;
  if(!preflight(previous,identity,out,query,err))return false;
  out.clear();observer observation{out,query,report};update call{previous,identity,out,query,limits,report,err};
  uint64_t ports_retired{},contexts_retired{};
  if(!call.work.take(0)||!call.validate_source(previous)||!call.validate_source(identity)||!call.bindings()||
     !call.map_ports(true,ports_retired))return false;
  if(ports_retired){
    values retained{out.memory};
    for(size_t p=0;p<previous.ports.size();++p){
      if(!call.work.take())return false;
      if(call.mapping[0][p]==none&&!call.count_retired_port(p,contexts_retired))return false;
    }
    if(!call.reify_retired(retained))return false;
    bool same_outside{};
    if(!call.same_annotations(1,{retained.outside.data(),retained.outside.size()},
        1,{identity.outside.data(),identity.outside.size()},same_outside,&retained,&identity))return false;
    if(!same_outside)return fail(err,errc::unsupported,0,"local reification would change its frozen outside language");
    metrics merged{};uint64_t unexpected_ports{},unexpected_contexts{};
    const bool done=rebase(retained,identity,out,query,call.remaining(),merged,unexpected_ports,unexpected_contexts,err);
    if(!call.absorb(merged)||!done)return false;
    if(unexpected_ports||unexpected_contexts)
      return fail(err,errc::invalid_graph,0,"local reification lost a retained definition");
    retired_ports=ports_retired;retired_contexts=contexts_retired;report.completed=true;return true;
  }
  if(!call.initialize_output(true))return false;
  for(size_t p=0;p<identity.ports.size();++p){
    if(!call.work.take())return false;
    const auto span=identity.ports[p].partitions;
    if(span.count!=1)return fail(err,errc::invalid_graph,p,"local rebase needs one current identity partition per port");
    const auto& part=identity.partitions[size_t(span.first)];
    if(part.contexts[0].count!=1||part.contexts[1].count!=1)
      return fail(err,errc::invalid_graph,p,"local rebase needs one current identity context per side");
  }
  buffer<uint64_t> old_port{query,true};
  if(!call.work.take()||!old_port.resize(identity.ports.size(),err))return false;
  for(auto& p:old_port){if(!call.work.take())return false;p=none;query.note_copy(sizeof(uint64_t));}
  for(size_t p=0;p<previous.ports.size();++p){
    if(!call.work.take())return false;
    if(call.mapping[0][p]==none){if(!call.count_retired_port(p,contexts_retired))return false;}
    else{old_port[size_t(call.mapping[0][p])]=p;query.note_copy(sizeof(uint64_t));}
  }
  for(size_t p=0;p<identity.ports.size();++p){
    if(old_port[p]==none)return fail(err,errc::invalid_graph,p,"local rebase lost a surviving PLAN port");
    call.parts.clear();call.contexts.clear();bool seeded{},survived{};uint64_t identity_retirements{};
    if(!call.stage_port(1,p,true,false,identity_retirements,seeded))return false;
    if(identity_retirements)return fail(err,errc::invalid_graph,p,"local rebase retired part of its current identity");
    uint64_t expression{};bool expression_added{};
    if(!call.family_expression(old_port[p],p,expression,expression_added)||
       !call.stage_port(0,old_port[p],false,true,contexts_retired,survived,true)||!call.emit_port(1,p,true,true))return false;
    out.ports[p].expression_root=expression;out.memory.note_copy(sizeof(uint64_t));
  }
  if(!call.copy_annotations(1,{identity.outside.data(),identity.outside.size()},out.outside)||
     !call.compact(out)||!call.validate_source(out)||!call.work.take(0))return false;
  retired_ports=ports_retired;retired_contexts=contexts_retired;report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
