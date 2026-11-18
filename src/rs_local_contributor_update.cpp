#include "rs_local_contributor_internal.hpp"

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
  buffer<staged_partition> parts;buffer<borrowed_context> contexts;
  buffer<borrowed_context> candidates[2];
  rs_conditional_chart_choice* capture{};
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
    return true;
  }
  bool mapped_node(uint64_t source,const rs_conditional_annotation& input,rs_conditional_annotation& result,bool& present) noexcept {
    result=input;present=true;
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
      uint64_t b_source,ogi::span<const rs_conditional_annotation> b,bool& same) noexcept {
    same=false;if(!take(report.comparison_work))return false;
    if(a.size()!=b.size())return true;
    for(size_t i=0;i<a.size();++i){
      if(!take(report.comparison_work))return false;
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
        if(same){if(capture&&input.source==1){
            if(!work.take())return false;
            if(side)capture->right=seen-1;else capture->left=seen-1;
            query.note_copy(sizeof(uint64_t));
          }return true;}
        at=contexts[size_t(at)].next;
      }
      if(seen!=row.count[side])return fail(work.err,errc::invalid_graph,part,"local value update context chain is incomplete");
    }
    if(row.count[side]>=out.limits.max_options)
      return fail(work.err,errc::resource_limit,part,"local value update side option limit reached");
    const auto next=uint64_t(contexts.size());input.next=none;
    if(capture&&input.source==1){
      if(!work.take())return false;
      if(side)capture->right=row.count[side];else capture->left=row.count[side];
      query.note_copy(sizeof(uint64_t));
    }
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
    const bool fresh=selected==none;
    if(fresh){
      selected=parts.size();
      if(!work.take()||!parts.push({source,ordinal},work.err))return false;
      query.note_copy(sizeof(staged_partition));changed=true;
    }
    if(capture&&source==1){if(!work.take())return false;capture->partition=selected;query.note_copy(sizeof(uint64_t));}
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
  // Substitute disappearing definitions as correlated tree values. Surviving
  // descendants remain symbolic refs under their nearest surviving ancestor.
  bool reify_retired(values& retained) noexcept {
    const auto& old=*sources[0];const auto& identity=*sources[1];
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
          if(node.value>=mapping[0].size())return fail(work.err,errc::invalid_graph,node.value,"local reification reference is invalid");
          const auto mapped=mapping[0][size_t(node.value)];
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
      const auto mapped=mapping[0][p];if(mapped==none)continue;
      if(mapped!=retained.ports.size()||mapped>=identity.ports.size())
        return fail(work.err,errc::invalid_graph,p,"local reification surviving PLAN order differs");
      auto row=old.ports[p];row.parent=identity.ports[size_t(mapped)].parent;
      row.depth=identity.ports[size_t(mapped)].depth;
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
        const auto next=mapping[0][size_t(node.value)];
        if(next==none)return fail(work.err,errc::invalid_graph,node.value,"local reification outside references a retired port");
        node.value=next;
      }
      if(!take(report.annotation_work)||!retained.outside.push(node,work.err))return false;
      retained.memory.note_copy(sizeof(node));
    }
    return validate_source(retained)&&work.take(0);
  }
};
bool preflight(const values& old,const values& next,values& out,memory_budget& query,error& err) noexcept {
  if(&out==&old||&out==&next)return fail(err,errc::invalid_graph,0,"local value update needs a separate destination");
  if(&query==&old.memory||&query==&next.memory||&query==&out.memory)
    return fail(err,errc::invalid_graph,0,"local value update needs distinct query storage");
  return true;
}
}

static bool merge_selected(const values& previous,const values& incoming,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,buffer<uint64_t>& changed_ports,bool& outside_changed,error& err,
    buffer<rs_conditional_chart_choice>* selected=nullptr) noexcept {
  report={};changed_ports.clear();outside_changed=false;
  if(!preflight(previous,incoming,out,query,err))return false;
  out.clear();observer observation{out,query,report};update call{previous,incoming,out,query,limits,report,err};
  uint64_t unused{};
  if(!call.work.take(0)||!call.validate_source(previous)||!call.validate_source(incoming)||!call.bindings()||
     !call.map_ports(false,unused)||!call.initialize_output(false))return false;
  if(selected){selected->clear();if(!selected->reserve(previous.ports.size(),err))return false;
    for(size_t p=0;p<previous.ports.size();++p){if(!call.work.take()||!selected->push({p,none,none,none},err))return false;
      query.note_copy(sizeof(rs_conditional_chart_choice));}}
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
    if(selected)call.capture=&(*selected)[p];
    if(incoming_port[p]!=none&&!call.stage_port(1,incoming_port[p],false,false,unused,added))return false;
    call.capture=nullptr;
    if(!call.emit_port(0,p,added,false))return false;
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
  if(!call.copy_annotations(0,{previous.outside.data(),previous.outside.size()},out.outside)||!call.validate_source(out))return false;
  // Only a completed ordered output publishes coverage. QUERY owns this small
  // caller result bank, so its writes and any growth share the same accounting.
  for(size_t p=0;p<changed.size();++p)if(changed[p]){
    if(!call.work.take()||!changed_ports.push(p,err)){changed_ports.clear();return false;}
    query.note_copy(sizeof(uint64_t));
  }
  if(!call.work.take(0)){changed_ports.clear();return false;}
  outside_changed=!outside_same;report.completed=true;return true;
}

bool merge(const values& previous,const values& incoming,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,buffer<uint64_t>& changed_ports,bool& outside_changed,error& err) noexcept {
  return merge_selected(previous,incoming,out,query,limits,report,changed_ports,outside_changed,err);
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
bool merge_with_selection(const values& previous,const values& incoming,values& out,memory_budget& query,
    rs_context_limits limits,metrics& report,buffer<uint64_t>& changed,bool& outside,uint64_t root,
    buffer<rs_conditional_chart_choice>& word,memory_budget& word_owner,error& err) noexcept {
  buffer<rs_conditional_chart_choice> selected{query,true};
  if(!merge_selected(previous,incoming,out,query,limits,report,changed,outside,err,&selected))return false;
  auto remaining=limits;remaining.work.max_work=report.work<=limits.work.max_work?limits.work.max_work-report.work:0;
  metrics expanded{};const bool done=selected_word(out,root,&selected,word,word_owner,query,remaining,expanded,err);
  report.cancelled|=expanded.cancelled;
  report.completed=done;
  return add(report.work,expanded.work,err)&&done;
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
        1,{identity.outside.data(),identity.outside.size()},same_outside))return false;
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
    if(!call.stage_port(0,old_port[p],false,true,contexts_retired,survived,true)||!call.emit_port(1,p,true,true))return false;
  }
  if(!call.copy_annotations(1,{identity.outside.data(),identity.outside.size()},out.outside)||
     !call.validate_source(out)||!call.work.take(0))return false;
  retired_ports=ports_retired;retired_contexts=contexts_retired;report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
