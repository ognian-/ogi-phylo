#include "rs_local_contributor_staging.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_local_contributor_epoch.hpp"
#include "rs_local_endpoint_decode_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_locus_trajectory_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||fail(err,errc::overflow,0,"local staging WORK bound overflows");
}
bool mul(uint64_t a,uint64_t b,uint64_t& result,error& err) noexcept {
  return checked_mul(a,b,result)||fail(err,errc::overflow,0,"local staging WORK product overflows");
}
bool term(uint64_t& value,uint64_t a,uint64_t b,error& err) noexcept {
  uint64_t product{};return mul(a,b,product,err)&&add(value,product,err);
}
uint64_t logarithm(uint64_t value) noexcept {
  uint64_t result{};value=value<2?1:value-1;
  while(value){value>>=1;++result;}return result;
}
struct port_extent {
  uint64_t members{},partitions{},contexts{},annotations{},expanded{},depth{},children{},identity_nodes{};
};
struct shape {
  uint64_t ports{},protected_count{},core_members{},port_members{},partitions{},contexts{},annotations{},outside{},side_members{};
};
struct source_extent {
  uint64_t nodes{},leaves{},members{},local_members{},local_nodes{},local_volume{},whole_volume{},protected_cuts{},word_count{},compatibility{};
  bool cardinality_tree{};
};
bool spans(const values& model,range value,meter& work) noexcept {
  return valid_range(value,model.members.size())||
    fail(work.err,errc::invalid_graph,value.first,"local staging member extent is invalid");
}
bool port_shape(const port_extent& base,unsigned increment,bool identity,port_extent& out,error& err) noexcept {
  out=base;
  if(identity){out.partitions=1;out.contexts=2;out.annotations=base.identity_nodes;out.expanded=base.members;return true;}
  return add(out.partitions,increment,err)&&term(out.contexts,increment,2,err)&&
    term(out.annotations,increment,base.identity_nodes,err)&&term(out.expanded,increment,base.members,err);
}
bool describe_shape(const shape& base,const buffer<port_extent>& ports,unsigned increment,bool identity,
    uint64_t nodes,shape& out,meter& work) noexcept {
  out=base;out.partitions=out.contexts=out.annotations=out.side_members=0;
  if(identity||increment>=3)out.outside=nodes>base.outside?nodes:base.outside;
  for(const auto& old:ports){
    if(!work.take())return false;
    port_extent current{};
    if(!port_shape(old,increment,identity,current,work.err)||!add(out.partitions,current.partitions,work.err)||
       !add(out.contexts,current.contexts,work.err)||!add(out.annotations,current.annotations,work.err)||
       !term(out.side_members,current.partitions,current.members,work.err))return false;
  }
  return true;
}
bool validation_cost(const shape& s,const buffer<port_extent>& ports,unsigned increment,bool identity,
    const source_extent& source,uint64_t& result,meter& work) noexcept {
  if(!work.take())return false;
  result=1;
  if(!add(result,s.core_members,work.err)||!term(result,s.ports,s.port_members,work.err)||
     !term(result,s.ports,s.port_members,work.err)||!add(result,s.ports,work.err)||
     !add(result,s.partitions,work.err)||!term(result,2,s.side_members,work.err)||!add(result,s.contexts,work.err)||
     !term(result,2,s.annotations,work.err)||!term(result,2,s.outside,work.err)||
     !term(result,2,source.leaves,work.err))return false;
  uint64_t outside_sort{};
  if(!mul(source.leaves,logarithm(source.leaves),outside_sort,work.err)||!term(result,3,outside_sort,work.err))return false;
  uint64_t context_scans=s.contexts;
  if(!add(context_scans,1,work.err)||!term(result,s.ports,context_scans,work.err))return false;
  for(const auto& old:ports){
    if(!work.take())return false;
    port_extent p{};uint64_t sorted{};
    if(!port_shape(old,increment,identity,p,work.err)||!term(result,2,p.expanded,work.err)||
       !mul(p.expanded,logarithm(p.members),sorted,work.err)||!term(result,3,sorted,work.err)||
       !term(result,p.contexts,p.members,work.err)||!term(result,p.children,p.expanded,work.err))return false;
  }
  return true;
}
bool gather(const rs_fold& carrier,const values& model,buffer<port_extent>& ports,shape& base,
    source_extent& source,meter& work,memory_budget& scratch) noexcept {
  if(!work.take())return false;
  source.nodes=carrier.node_count();source.leaves=carrier.observations().leaf_count();
  base.ports=model.ports.size();base.protected_count=model.protected_members.size();base.outside=model.outside.size();
  if(!source.nodes||!source.leaves||model.leaves!=source.leaves||!spans(model,model.primary,work)||
     !ports.reserve(model.ports.size(),work.err))return work.err.code!=errc::none?false:
       fail(work.err,errc::invalid_graph,0,"local staging needs the current source and language");
  base.core_members=model.primary.count;
  for(const auto protected_set:model.protected_members){
    if(!work.take()||!spans(model,protected_set,work)||!add(base.core_members,protected_set.count,work.err))return false;
  }
  for(const auto& row:model.ports){
    if(!work.take()||!spans(model,row.members,work)||!valid_range(row.partitions,model.partitions.size()))
      return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,0,"local staging partition extent is invalid");
    port_extent p{};p.members=row.members.count;p.partitions=row.partitions.count;p.depth=row.depth;
    if(p.members<2||!mul(p.members,2,p.identity_nodes,work.err))return work.err.code!=errc::none?false:
      fail(work.err,errc::invalid_graph,0,"local staging PLAN member geometry is invalid");
    p.identity_nodes-=2;
    for(uint64_t q=0;q<row.partitions.count;++q){
      if(!work.take())return false;
      const auto& part=model.partitions[size_t(row.partitions.first+q)];
      for(unsigned side=0;side<2;++side){
        if(!work.take()||!spans(model,part.members[side],work)||
           !valid_range(part.contexts[side],model.contexts.size()))return work.err.code!=errc::none?false:
             fail(work.err,errc::invalid_graph,0,"local staging context extent is invalid");
        for(uint64_t c=0;c<part.contexts[side].count;++c){
          if(!work.take())return false;
          const auto& context=model.contexts[size_t(part.contexts[side].first+c)];
          if(!valid_range(context.nodes,model.nodes.size()))
            return fail(work.err,errc::invalid_graph,0,"local staging annotation extent is invalid");
          if(!add(p.contexts,1,work.err)||!add(p.annotations,context.nodes.count,work.err)||
             !add(p.expanded,part.members[side].count,work.err))return false;
        }
      }
    }
    if(!work.take()||!add(base.port_members,p.members,work.err)||!ports.push(p,work.err))return false;
    scratch.note_copy(sizeof(p));
  }
  for(size_t p=0;p<model.ports.size();++p){
    if(!work.take())return false;
    const auto parent=model.ports[p].parent;
    if(parent==none)continue;
    if(parent>=p||!add(ports[size_t(parent)].children,1,work.err))return work.err.code!=errc::none?false:
      fail(work.err,errc::invalid_graph,p,"local staging PLAN ancestry is invalid");
    scratch.note_copy(sizeof(uint64_t));
  }
  for(uint64_t id=0;id<source.nodes;++id){
    if(!work.take())return false;
    const auto* node=carrier.node(id);
    if(!node)return fail(work.err,errc::invalid_graph,id,"local staging source form is unavailable");
    if(!add(source.members,node->clade.count,work.err))return false;
  }
  uint64_t names{};
  for(uint64_t rank=0;rank<source.leaves;++rank){
    if(!work.take()||!add(names,carrier.name(rank).size,work.err))return false;
  }
  const auto& observation=carrier.observations();
  const auto d=observation.payload_count()<source.leaves?observation.payload_count():source.leaves;
  uint64_t lookups=d;
  source.compatibility=1;
  return add(lookups,1,work.err)&&add(source.compatibility,observation.reference_identity().size,work.err)&&
    add(source.compatibility,observation.site_count(),work.err)&&add(source.compatibility,names,work.err)&&
    add(source.compatibility,source.leaves,work.err)&&term(source.compatibility,source.leaves,lookups,work.err)&&
    term(source.compatibility,d,d,work.err)&&term(source.compatibility,6,d,work.err)&&
    add(source.compatibility,carrier.metrics().observations.observation_entries,work.err);
}
bool projection_cost(const shape& s,uint64_t input_validation,uint64_t identity_validation,
    const source_extent& source,uint64_t& result,meter& work) noexcept {
  if(!work.take())return false;
  result=input_validation;
  // Equal-cardinality clades in a complete binary tree are disjoint: member
  // comparisons across all matching clades total at most the leaf universe.
  // Keep the general volume bound unless the whole-tree check certified this.
  uint64_t locate=source.cardinality_tree?source.leaves:source.whole_volume,queries=s.ports;
  return add(result,source.local_nodes,work.err)&&term(result,2,source.local_volume,work.err)&&
    add(result,source.local_members,work.err)&&add(result,3,work.err)&&
    term(result,10,source.nodes,work.err)&&add(result,s.core_members,work.err)&&
    term(result,2,s.port_members,work.err)&&term(result,3,s.ports,work.err)&&term(result,s.ports,s.ports,work.err)&&
    term(locate,2,source.nodes,work.err)&&add(queries,s.protected_count,work.err)&&add(queries,1,work.err)&&
    term(result,queries,locate,work.err)&&add(result,identity_validation,work.err);
}
bool update_cost(const shape& s,const buffer<port_extent>& ports,unsigned increment,bool rebasing,
    uint64_t input_validation,uint64_t identity_validation,uint64_t output_validation,
    uint64_t identity_outside,uint64_t& result,meter& work) noexcept {
  if(!work.take())return false;
  result=input_validation;
  uint64_t squared{},cube{},binding=1;
  if(!add(result,identity_validation,work.err)||!add(result,output_validation,work.err)||
     !mul(s.ports,s.ports,squared,work.err)||!mul(squared,s.ports,cube,work.err)||
     !add(result,3,work.err)||!term(result,8,s.ports,work.err)||!term(result,5,squared,work.err)||
     !add(result,cube,work.err)||!term(result,s.ports,s.port_members,work.err)||
     !add(binding,s.protected_count,work.err)||!add(binding,s.core_members,work.err)||!term(result,2,binding,work.err))return false;
  for(const auto& old:ports){
    if(!work.take())return false;
    port_extent p{};if(!port_shape(old,increment,false,p,work.err))return false;
    uint64_t part_members=p.members,part_count=p.partitions;
    if(!rebasing){
      if(!term(result,3,p.annotations,work.err)||!term(result,6,p.contexts,work.err)||
         !term(result,2,p.identity_nodes,work.err))return false;
      // q*(2k+5), followed by the independent 2k+12 tail.
      part_members=p.members;
      if(!add(part_members,p.members,work.err)||!add(part_members,5,work.err)||
         !term(result,p.partitions,part_members,work.err)||!term(result,2,p.members,work.err)||!add(result,12,work.err))return false;
    }else{
      uint64_t candidates=p.contexts,comparisons=p.annotations,partition_pairs{};
      if(!term(result,2,p.annotations,work.err)||!term(result,4,p.contexts,work.err)||
         !term(result,2,p.identity_nodes,work.err)||!term(result,3,p.partitions,work.err)||
         !add(part_count,2,work.err)||!term(result,part_count,p.members,work.err))return false;
      part_count=p.partitions;
      if(!add(part_count,1,work.err)||!mul(p.partitions,part_count,partition_pairs,work.err)||
         !add(part_members,2,work.err)||!term(result,partition_pairs,part_members,work.err)||
         !add(candidates,2,work.err)||!term(comparisons,2,p.contexts,work.err)||
         !term(result,candidates,comparisons,work.err)||!add(result,12,work.err))return false;
    }
  }
  if(rebasing)return add(result,1,work.err)&&term(result,4,s.ports,work.err)&&
    add(result,s.partitions,work.err)&&add(result,identity_outside,work.err);
  return add(result,2,work.err)&&term(result,4,s.ports,work.err)&&add(result,squared,work.err)&&term(result,2,s.outside,work.err);
}
bool materialization_cost(const source_extent& s,uint64_t decode,uint64_t fixed_tree,
    uint64_t& result,meter& work) noexcept {
  if(!work.take())return false;
  result=s.local_members;
  uint64_t search=logarithm(s.local_members),internal=s.local_nodes-s.local_members,protected_nodes{};
  return add(result,decode,work.err)&&add(result,s.local_nodes,work.err)&&add(search,1,work.err)&&
    term(result,s.local_members,search,work.err)&&mul(internal,2,internal,work.err)&&
    term(result,internal,s.word_count,work.err)&&mul(s.protected_cuts,s.local_nodes,protected_nodes,work.err)&&
    term(result,protected_nodes,s.word_count,work.err)&&add(result,fixed_tree,work.err)&&
    term(result,9,s.nodes,work.err)&&term(result,2,s.leaves,work.err)&&add(result,s.whole_volume,work.err);
}
bool compile_cost(const shape& s,const shape& previous,uint64_t validation,const source_extent& source,
    uint64_t& result,meter& work) noexcept {
  if(!work.take())return false;
  result=validation;
  uint64_t queries=s.ports,locate=source.nodes,depths=s.ports,annotations=s.annotations;
  if(!add(result,source.compatibility,work.err)||!add(result,previous.ports,work.err)||!add(result,previous.partitions,work.err)||
     !add(queries,1,work.err)||!add(queries,s.protected_count,work.err)||
     !add(locate,source.cardinality_tree?source.leaves:source.whole_volume,work.err)||
     !term(result,queries,locate,work.err)||!term(result,7,source.nodes,work.err)||!term(result,17,s.ports,work.err)||
     !term(result,10,s.partitions,work.err)||!term(result,6,s.contexts,work.err)||!term(result,3,s.port_members,work.err)||
     !term(result,2,s.side_members,work.err)||!term(result,20,s.annotations,work.err)||!term(result,17,s.outside,work.err)||
     !add(depths,1,work.err)||!mul(s.ports,depths,depths,work.err)||!add(result,depths/2,work.err)||
     !add(annotations,s.outside,work.err))return false;
  queries=s.ports;
  return add(queries,1,work.err)&&term(result,annotations,queries,work.err)&&add(result,8,work.err);
}
bool epoch_cost(const epoch& cursor,const buffer<port_extent>& ports,uint64_t selected,
    uint64_t& result,meter& work) noexcept {
  if(!work.take())return false;
  result=0;const auto keys=uint64_t(cursor.part_keys.size()),rows=uint64_t(cursor.rows.size());
  if(!term(result,2,keys,work.err)||!term(result,2,rows,work.err))return false;
  for(size_t i=0;i<cursor.part_keys.size();++i){
    if(!work.take())return false;
    const auto current=cursor.part_keys[i];
    if(!valid_range(current,cursor.part_members.size()))return fail(work.err,errc::invalid_graph,i,"local staging initial key extent is invalid");
    if(!add(result,current.count,work.err))return false;
    for(size_t j=0;j<i;++j){
      if(!work.take())return false;
      const auto prior=cursor.part_keys[j];
      if(!add(result,2,work.err)||!add(result,current.count,work.err)||!add(result,prior.count,work.err)||
         (current.count==prior.count&&!add(result,current.count,work.err)))return false;
    }
  }
  for(size_t i=0;i<cursor.rows.size();++i){
    if(!work.take())return false;
    const auto& row=cursor.rows[i];
    if(!valid_range(row.members,cursor.history_members.size())||!valid_range(row.changed_parts,cursor.changed_parts.size()))
      return fail(work.err,errc::invalid_graph,i,"local staging history extent is invalid");
    if(!add(result,row.members.count,work.err)||!add(result,row.changed_parts.count,work.err))return false;
    for(size_t j=0;j<i;++j){
      if(!work.take()||!add(result,1,work.err)||
         (row.members.count==cursor.rows[j].members.count&&!add(result,row.members.count,work.err)))return false;
    }
  }
  if(!add(result,cursor.rows.size(),work.err)||!add(result,cursor.history_members.size(),work.err)||
     !add(result,cursor.part_members.size(),work.err)||!add(result,cursor.changed_parts.size(),work.err)||
     !add(result,cursor.part_keys.size(),work.err)||!add(result,cursor.part_roles.size(),work.err)||
     !term(result,2,selected,work.err)||!add(result,2,work.err))return false;
  for(const auto& row:cursor.rows){
    if(!work.take()||!add(result,2,work.err)||
       (row.members.count==selected&&!add(result,selected,work.err)))return false;
  }
  for(const auto& p:ports){
    if(!work.take()||!add(result,p.members,work.err)||!add(result,keys,work.err)||
       !term(result,2,ports.size(),work.err)||!add(result,2,work.err))return false;
    for(const auto key:cursor.part_keys){
      if(!work.take()||(key.count==p.members&&!add(result,p.members,work.err)))return false;
    }
  }
  return true;
}
struct copy_observer {
  memory_budget& memory;metrics& report;uint64_t begin;
  ~copy_observer(){report.copy_bytes=memory.tracked_copy_bytes()-begin;}
};
} // namespace

bool staging_headroom(const rs_fold& carrier,const values& model,const epoch& cursor,
    uint64_t selected_members,uint64_t protected_cuts,memory_budget& scratch,
    rs_context_limits limits,uint64_t& reserve,metrics& report,error& err,uint64_t endpoint_count) noexcept {
  report={};reserve=0;
  copy_observer copies{scratch,report,scratch.tracked_copy_bytes()};meter work{limits,report.work,report.cancelled,err};
  if(!work.take(0))return false;
  if(!endpoint_count||endpoint_count>16||(cursor.policy.experiment!=rs_locus_experiment_kind::legacy&&
      !experiment_profile(cursor.policy.experiment).modern)||selected_members<2||
     selected_members>cursor.policy.whole.max_leaves||&scratch==&model.memory||&scratch==&cursor.memory)
    return fail(err,errc::invalid_graph,0,"local staging admission needs a bounded current owner and private scratch");
  // This planner supports legacy selector words. Exact rich DAG comparison can
  // visit a Cartesian set of node pairs; the new normal rich transaction uses
  // its actual metered path rather than this historical scalar reservation.
  if(!model.expressions.nodes.empty())
    return fail(err,errc::unsupported,0,"legacy staging cannot reserve closed rich-expression work");
  buffer<port_extent> ports{scratch,true};shape base{};source_extent source{};
  source.local_members=selected_members;source.protected_cuts=protected_cuts;
  uint64_t twice{},triple{},decode{},splice{};
  if(!mul(selected_members,2,twice,err)||!mul(selected_members,3,triple,err)||
     !mul(selected_members,selected_members,source.local_volume,err)||!add(source.local_volume,triple,err))return false;
  source.local_nodes=twice-1;source.local_volume=(source.local_volume-2)/2;
  uint64_t rounded=selected_members;
  if(!add(rounded,63,err))return false;
  source.word_count=rounded/64;
  if(!gather(carrier,model,ports,base,source,work,scratch))return false;
  source.whole_volume=source.members;
  if(!add(source.whole_volume,source.local_volume,err)||
     !rs_local_endpoint_detail::decode_work_bound(source.local_nodes,selected_members,decode,err))return false;
  splice=selected_members;
  if(!add(splice,2,err)||!add(splice,decode,err)||!term(splice,3,source.local_nodes,err)||!add(splice,source.local_volume,err))return false;
  shape shapes[18]{},identity{};uint64_t validations[18]{},identity_validation{};
  for(unsigned i=0;i<endpoint_count+2;++i)if(!describe_shape(base,ports,i,false,source.nodes,shapes[i],work)||
      !validation_cost(shapes[i],ports,i,false,source,validations[i],work))return false;
  if(!describe_shape(base,ports,0,true,source.nodes,identity,work)||
     !validation_cost(identity,ports,0,true,source,identity_validation,work))return false;
  uint64_t fixed_tree{};
  {
    rs_context_detail::fixed_tree temporary{scratch};const auto before=report.work;
    if(!rs_context_detail::prepare_tree(carrier,carrier.root(),carrier.root(),temporary,work))return false;
    fixed_tree=report.work-before;
    // prepare_tree rejects shared incoming edges and repeated logical leaves.
    // Also require complete binary coverage and exact clade cardinalities;
    // unary, incomplete or otherwise different geometry keeps the old bound.
    source.cardinality_tree=temporary.nodes.size()==source.nodes&&temporary.members.size()==source.leaves;
    buffer<uint64_t> counts{scratch,true};if(!counts.resize(temporary.nodes.size(),err))return false;
    for(size_t id=temporary.nodes.size();id-- >0;){
      if(!work.take())return false;
      const auto& node=temporary.nodes[id];uint64_t count=node.logical_leaf==none?0:1;
      if(node.logical_leaf==none?node.child_count!=2:node.child_count!=0)source.cardinality_tree=false;
      for(uint64_t c=0;c<node.child_count;++c){
        if(!work.take()||!add(count,counts[size_t(temporary.children[size_t(node.children_begin+c)])],err))return false;
      }
      if(!work.take())return false;
      counts[id]=count;scratch.note_copy(sizeof(uint64_t));
      const auto* original=carrier.node(node.source);
      if(!original||original->clade.count!=count)source.cardinality_tree=false;
    }
  }
  uint64_t inventory{};
  {
    const rs_fold* roots[]{&carrier};buffer<backing_record> backings{scratch,true};const auto before=report.work;
    if(!rs_locus_trajectory_detail::access::observe_backings(roots,1,scratch,backings,limits,report.work,report.cancelled,err))return false;
    inventory=report.work-before;
  }
  uint64_t bound=1;
  if(!add(bound,model.protected_members.size(),err)||!add(bound,model.ports.size(),err)||
     !add(bound,model.partitions.size(),err)||!add(bound,model.contexts.size(),err)||
     !add(bound,model.nodes.size(),err)||!add(bound,model.outside.size(),err)||!add(bound,model.members.size(),err))return false;
  for(unsigned i=0;i<endpoint_count;++i){
    uint64_t projected{},merged{};
    if(!projection_cost(shapes[i],validations[i],identity_validation,source,projected,work)||
       !update_cost(shapes[i],ports,i,false,validations[i],identity_validation,validations[i+1],identity.outside,merged,work)||
       !add(bound,splice,err)||!add(bound,projected,err)||!add(bound,merged,err))return false;
  }
  uint64_t materialized{},projected{},rebased{},compiled{},epoch_work{},control=base.ports;
  if(!materialization_cost(source,decode,fixed_tree,materialized,work)||
     !projection_cost(shapes[endpoint_count],validations[endpoint_count],identity_validation,source,projected,work)||
     !update_cost(shapes[endpoint_count],ports,unsigned(endpoint_count),true,validations[endpoint_count],identity_validation,validations[endpoint_count+1],identity.outside,rebased,work)||
     !compile_cost(shapes[endpoint_count+1],shapes[0],validations[endpoint_count+1],source,compiled,work)||
     !epoch_cost(cursor,ports,selected_members,epoch_work,work)||!add(control,1,err)||
     !mul(control,base.ports,control,err)||!mul(control,2,control,err)||!add(control,base.ports,err)||!add(control,2,err)||
     !add(bound,materialized,err)||!add(bound,splice,err)||!add(bound,projected,err)||!add(bound,rebased,err)||
     !add(bound,compiled,err)||!add(bound,epoch_work,err)||!add(bound,control,err)||
     !add(bound,inventory>5?inventory:5,err)||!work.take(0))return false;
  reserve=bound;report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
