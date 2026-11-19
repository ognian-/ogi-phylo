#include "rs_local_contributor_epoch.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_local_seam_factor_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
constexpr uint64_t maximum_loci=16;
constexpr uint64_t epoch_version=1,moderate_epoch_version=2,large_epoch_version=3,continued_epoch_version=4,scaffold_epoch_version=5,fixed_header_words=35;
constexpr uint64_t allocation_header_bytes=2*sizeof(uint64_t);

bool add(uint64_t& destination,uint64_t amount,error& err) noexcept {
  return checked_add(destination,amount,destination)||
    fail(err,errc::overflow,0,"local epoch accounting overflows");
}
bool policy_valid(const rs_locus_trajectory_limits& policy,error& err) noexcept {
  rs_local_experiment_geometry geometry{};return policy_geometry(policy,geometry,err);
}
bool allowance_valid(work_allowance value,rs_locus_experiment_kind kind) noexcept {
  return value.limit&&value.limit<=experiment_cumulative_ceiling(kind)&&value.spent<=value.limit;
}
bool historical_key_bound(uint64_t leaves,uint64_t paid_work,uint64_t& bound,error& err) noexcept {
  // Initial clades coexist. Each later append-only key pays acquisition WORK
  // before its push, even if its optional definition retires or is revived.
  const auto initial=leaves>=2?leaves-2:0;
  return checked_add(initial,paid_work,bound)||
    fail(err,errc::overflow,leaves,"local epoch historical key bound overflows");
}
bool empty(const epoch& value) noexcept {
  return value.rows.empty()&&value.history_members.empty()&&value.part_members.empty()&&
    value.changed_parts.empty()&&value.part_keys.empty()&&value.part_roles.empty()&&!value.acquisition.limit&&!value.persistence.limit&&
    !value.session.initialized&&value.session.tasks.empty();
}
void publish(epoch& out,epoch& staged) noexcept {
  out.policy=staged.policy;out.policy.search.local.kernel.cancellation={};
  out.acquisition=staged.acquisition;out.persistence=staged.persistence;
  out.original_leaves=staged.original_leaves;out.initial_rng=staged.initial_rng;out.next_rng=staged.next_rng;
  out.moves=staged.moves;out.starts=staged.starts;out.adoptions=staged.adoptions;
  out.rows=static_cast<buffer<epoch_row>&&>(staged.rows);
  out.history_members=static_cast<buffer<uint64_t>&&>(staged.history_members);
  out.part_members=static_cast<buffer<uint64_t>&&>(staged.part_members);
  out.changed_parts=static_cast<buffer<uint64_t>&&>(staged.changed_parts);
  out.part_keys=static_cast<buffer<range>&&>(staged.part_keys);
  out.part_roles=static_cast<buffer<uint8_t>&&>(staged.part_roles);
  exchange_session(out.session,staged.session);
}
bool dimensions(const rs_locus_trajectory_limits& policy,uint64_t part_count,uint64_t& history,
    uint64_t& changes,error& err) noexcept {
  return (checked_mul(policy.max_loci,policy.whole.max_leaves,history)&&
    checked_mul(policy.max_loci,part_count,changes))||
    fail(err,errc::overflow,part_count,"local epoch reserved geometry overflows");
}
template<class T> bool charge(uint64_t count,uint64_t& total,error& err) noexcept {
  if(!count)return true;
  uint64_t bytes{};
  return (count<=__SIZE_MAX__/sizeof(T)&&checked_mul(count,sizeof(T),bytes)&&
    checked_add(bytes,allocation_header_bytes,bytes)&&checked_add(total,bytes,total))||
    fail(err,errc::overflow,count,"local epoch allocation geometry overflows");
}
bool admission(const epoch& out,const rs_locus_trajectory_limits& policy,uint64_t parts,
    uint64_t member_count,uint64_t& history,uint64_t& changes,error& err) noexcept {
  uint64_t charge_bytes{};
  if(!dimensions(policy,parts,history,changes,err)||
     !charge<epoch_row>(policy.max_loci,charge_bytes,err)||!charge<uint64_t>(history,charge_bytes,err)||
     !charge<uint64_t>(member_count,charge_bytes,err)||!charge<uint64_t>(changes,charge_bytes,err)||
     !charge<range>(parts,charge_bytes,err)||!charge<uint8_t>(parts,charge_bytes,err))return false;
  return (out.memory.current()<=out.memory.limit()&&charge_bytes<=out.memory.limit()-out.memory.current())||
    fail(err,errc::resource_limit,charge_bytes,"local epoch banks exceed their memory role");
}
bool reserve(epoch& out,uint64_t rows,uint64_t history,uint64_t parts,uint64_t members,
    uint64_t changes,error& err) noexcept {
  return out.rows.reserve(size_t(rows),err)&&out.history_members.reserve(size_t(history),err)&&
    out.part_members.reserve(size_t(members),err)&&out.changed_parts.reserve(size_t(changes),err)&&
    out.part_keys.reserve(size_t(parts),err)&&out.part_roles.reserve(size_t(parts),err);
}
bool members_valid(ogi::span<const uint64_t> members,uint64_t leaves,meter& work) noexcept {
  if(members.empty()||!members.data)return fail(work.err,errc::invalid_graph,0,"local epoch member set is empty");
  for(size_t i=0;i<members.size();++i){
    if(!work.take())return false;
    if(members[i]>=leaves||(i&&members[i-1]>=members[i]))
      return fail(work.err,errc::invalid_graph,i,"local epoch member set is not exact sorted logical ranks");
  }
  return true;
}
bool same_members(ogi::span<const uint64_t> left,ogi::span<const uint64_t> right,
    meter& work,bool& same) noexcept {
  same=false;if(!work.take())return false;
  if(left.size()!=right.size())return true;
  for(size_t i=0;i<left.size();++i){if(!work.take())return false;if(left[i]!=right[i])return true;}
  same=true;return true;
}
bool member_relation(ogi::span<const uint64_t> earlier,ogi::span<const uint64_t> later,
    meter& work,bool& earlier_contains_later,bool& later_contains_earlier,bool& overlap) noexcept {
  earlier_contains_later=later_contains_earlier=overlap=false;
  bool earlier_inside=true,later_inside=true;size_t i{},j{};
  while(i<earlier.size()&&j<later.size()){
    if(!work.take())return false;
    if(earlier[i]==later[j]){overlap=true;++i;++j;}
    else if(earlier[i]<later[j]){earlier_inside=false;++i;}
    else{later_inside=false;++j;}
  }
  if(i<earlier.size())earlier_inside=false;
  if(j<later.size())later_inside=false;
  earlier_contains_later=later_inside;later_contains_earlier=earlier_inside;return true;
}
bool ordered_laminar(ogi::span<const uint64_t> earlier,ogi::span<const uint64_t> later,
    meter& work,bool& earlier_contains_later) noexcept {
  bool later_contains_earlier{},overlap{};
  if(!member_relation(earlier,later,work,earlier_contains_later,later_contains_earlier,overlap))return false;
  // Initial fixed-tree PLAN clades are laminar and ancestors precede their
  // selected descendants. Equality and a later ancestor are invalid here.
  if((overlap&&!earlier_contains_later&&!later_contains_earlier)||later_contains_earlier)
    return fail(work.err,errc::invalid_graph,0,"local epoch initial PLAN is not ordered laminar geometry");
  return true;
}
bool view(const buffer<uint64_t>& members,range span,ogi::span<const uint64_t>& out,error& err) noexcept {
  if(!valid_range(span,members.size()))return fail(err,errc::invalid_graph,span.first,"local epoch member range is invalid");
  out={span.count?members.data()+size_t(span.first):nullptr,size_t(span.count)};return true;
}
template<class T> bool copy_bank(buffer<T>& out,const buffer<T>& in,memory_budget& memory,meter& work,
    uint64_t& copies) noexcept {
  if(!out.resize(in.size(),work.err))return false;
  for(size_t i=0;i<in.size();++i){
    if(!work.take())return false;
    out[i]=in[i];memory.note_copy(sizeof(T));if(!add(copies,sizeof(T),work.err))return false;
  }
  return true;
}
bool absorb_metrics(metrics& out,const metrics& in,const rs_context_limits& limits,error& err) noexcept {
  if(out.work>limits.work.max_work||in.work>limits.work.max_work-out.work)
    return fail(err,errc::overflow,out.work,"local epoch validation exceeded remaining WORK");
  out.work+=in.work;out.cancelled|=in.cancelled;
  return add(out.member_work,in.member_work,err)&&add(out.comparison_work,in.comparison_work,err)&&
    add(out.copy_bytes,in.copy_bytes,err);
}
bool validate_remaining(const epoch& value,uint64_t leaves,const rs_context_limits& limits,
    metrics& report,error& err) noexcept {
  if(report.work>limits.work.max_work)return fail(err,errc::overflow,report.work,"local epoch WORK accounting is invalid");
  auto remaining=limits;remaining.work.max_work-=report.work;metrics checked{};
  const bool valid=validate_epoch(value,leaves,remaining,checked,err);
  return absorb_metrics(report,checked,limits,err)&&valid;
}
void observations(const epoch& value,metrics& out) noexcept {
  out.ports=value.part_keys.size();out.members=value.part_members.size()+value.history_members.size();
  out.contexts=value.rows.size();out.references=value.changed_parts.size();
}
} // namespace

bool valid_epoch_policy(const rs_locus_trajectory_limits& policy,error& err) noexcept {return policy_valid(policy,err);}

uint64_t epoch::remaining(work_role role,uint64_t operation_limit) const noexcept {
  const auto* allowance=role==work_role::acquisition?&acquisition:role==work_role::persistence?&persistence:nullptr;
  if(!allowance||!allowance_valid(*allowance,policy.experiment))return 0;
  const auto available=allowance->limit-allowance->spent;
  return available<operation_limit?available:operation_limit;
}
bool epoch::absorb(work_role role,uint64_t amount,error& err) noexcept {
  auto* allowance=role==work_role::acquisition?&acquisition:role==work_role::persistence?&persistence:nullptr;
  if(!allowance||!allowance_valid(*allowance,policy.experiment))return fail(err,errc::invalid_graph,0,"local epoch work role is invalid");
  if(amount>allowance->limit-allowance->spent)
    return fail(err,errc::resource_limit,allowance->spent,"local epoch cumulative WORK is exhausted");
  allowance->spent+=amount;return true;
}

bool epoch::begin(const values& language,uint64_t seed,rs_locus_trajectory_limits selected,
    work_allowance W,work_allowance P,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};
  if(!empty(*this)||selected.experiment==rs_locus_experiment_kind::continued_large||!policy_valid(selected,err))return err.code!=errc::none?false:
    fail(err,errc::invalid_graph,0,"local epoch requires an empty owner");
  if(!allowance_valid(W,selected.experiment)||!allowance_valid(P,selected.experiment)||!language.leaves)
    return fail(err,errc::invalid_graph,0,"local epoch initial allowances or original leaf domain are invalid");
  if(limits.work.max_work>W.limit-W.spent)limits.work.max_work=W.limit-W.spent;
  meter work{limits,report.work,report.cancelled,err};if(!work.take(0))return false;
  uint64_t count{};
  for(const auto& item:language.ports){
    if(!work.take())return false;
    if(!valid_range(item.members,language.members.size()))
      return fail(err,errc::invalid_graph,0,"local epoch PLAN geometry is invalid");
    if(!checked_add(count,item.members.count,count))
      return fail(err,errc::overflow,0,"local epoch PLAN member volume overflows");
  }
  const auto max_parts=language.leaves>=2?language.leaves-2:0;
  if(language.ports.size()>max_parts)
    return fail(err,errc::invalid_graph,language.ports.size(),"local epoch PLAN is outside the fixed-tree geometry");
  uint64_t history{},changes{};
  if(!admission(*this,selected,language.ports.size(),count,history,changes,err))return false;
  epoch staged{memory};staged.policy=selected;staged.policy.search.local.kernel.cancellation={};
  staged.acquisition=W;staged.persistence=P;staged.original_leaves=language.leaves;
  staged.initial_rng=staged.next_rng=seed;
  if(!work.take(0)||!reserve(staged,selected.max_loci,history,language.ports.size(),count,changes,err))return false;
  for(const auto& item:language.ports){
    ogi::span<const uint64_t> members{};
    if(!member_view(language,item.members,members,err)||!members_valid(members,language.leaves,work))return false;
    const auto role=uint8_t(item.role);uint64_t parent=none;
    if(role>uint8_t(rs_conditional_port_role::optional))return fail(err,errc::invalid_graph,staged.part_roles.size(),"local epoch initial PLAN role is invalid");
    // Only the initial PLAN is physical ordered geometry. Later key ordinals
    // are append-only identities and need not follow the current hierarchy.
    for(size_t previous=0;previous<staged.part_keys.size();++previous){
      ogi::span<const uint64_t> other{};bool contains{};
      if(!view(staged.part_members,staged.part_keys[previous],other,err)||
         !ordered_laminar(other,members,work,contains))return false;
      if(contains)parent=previous;
    }
    if(role==uint8_t(rs_conditional_port_role::optional)&&parent==none)
      return fail(err,errc::invalid_graph,staged.part_roles.size(),"local epoch initial optional PLAN key needs a selected parent");
    const range key{staged.part_members.size(),uint64_t(members.size())};
    if(!work.take()||!staged.part_keys.push(key,err))return false;
    memory.note_copy(sizeof(key));if(!add(report.copy_bytes,sizeof(key),err))return false;
    if(!work.take()||!staged.part_roles.push(role,err))return false;
    memory.note_copy(sizeof(role));if(!add(report.copy_bytes,sizeof(role),err))return false;
    for(const auto member:members){
      if(!work.take()||!staged.part_members.push(member,err))return false;
      memory.note_copy(sizeof(member));if(!add(report.copy_bytes,sizeof(member),err))return false;
    }
  }
  if(!validate_remaining(staged,language.leaves,limits,report,err)||!work.take(0))return false;
  publish(*this,staged);observations(*this,report);report.completed=true;return true;
}

bool epoch::history(rs_locus_member_view (&out)[16],size_t& count,error& err) const noexcept {
  count=0;for(auto& item:out)item={};
  if(rows.size()>maximum_loci||rows.size()>policy.max_loci)
    return fail(err,errc::invalid_graph,rows.size(),"local epoch history row count is invalid");
  for(size_t i=0;i<rows.size();++i){const auto span=rows[i].members;
    if(!span.count||!valid_range(span,history_members.size()))
      return fail(err,errc::invalid_graph,i,"local epoch history span is invalid");
    out[i]={history_members.data()+size_t(span.first),size_t(span.count)};
  }
  count=rows.size();return true;
}

bool epoch::append(ogi::span<const uint64_t> selection,
    ogi::span<const rs_locus_member_view> changed,uint64_t rng,uint64_t scored_moves,
    uint64_t genuine_starts,uint64_t new_contexts,bool adopted,bool outside_changed,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};
  if(!policy_valid(policy,err)||!allowance_valid(acquisition,policy.experiment)||!allowance_valid(persistence,policy.experiment)||!original_leaves)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local epoch is not initialized");
  if(limits.work.max_work>remaining(work_role::acquisition,limits.work.max_work))
    limits.work.max_work=remaining(work_role::acquisition,limits.work.max_work);
  meter work{limits,report.work,report.cancelled,err};if(!work.take(0))return false;
  if(rows.size()>=policy.max_loci||moves>policy.search.local.max_trials||
     scored_moves>policy.search.local.max_trials-moves)
    return fail(err,errc::resource_limit,rows.size(),"local epoch completed locus exceeds its admitted finite bounds");
  if(selection.size()<policy.whole.min_leaves||selection.size()>policy.whole.max_leaves||
     selection.size()>=original_leaves||genuine_starts>policy.search.starts||changed.size()>part_keys.size()||
     (changed.size()&&!changed.data)||(new_contexts&&!changed.size()))
    return fail(err,errc::invalid_graph,rows.size(),"local epoch completed locus metadata is invalid");
  if(experiment_profile(policy.experiment).modern){uint64_t per_locus{};
    if(!work.take()||!trial_bound(policy,selection.size(),per_locus,err))return false;
    if(scored_moves>per_locus)return fail(err,errc::invalid_graph,rows.size(),"local experiment trials exceed its actual leaf geometry");
  }
  if(!members_valid(selection,original_leaves,work))return false;
  uint64_t context_total=new_contexts;
  for(size_t i=0;i<rows.size();++i){ogi::span<const uint64_t> prior{};bool same{};
    if(!view(history_members,rows[i].members,prior,err)||!same_members(selection,prior,work,same))return false;
    if(same)return fail(err,errc::invalid_graph,i,"local epoch repeats a committed exact locus");
    if(!work.take()||!checked_add(context_total,rows[i].new_contexts,context_total))
      return err.code!=errc::none?false:fail(err,errc::overflow,i,"local epoch contextual diagnostic aggregate overflows");
  }
  uint64_t next_moves{},next_starts{},next_adoptions{},member_end{},change_end{};
  if(!checked_add(moves,scored_moves,next_moves)||!checked_add(starts,genuine_starts,next_starts)||
     !checked_add(adoptions,uint64_t(adopted),next_adoptions)||
     !checked_add(history_members.size(),selection.size(),member_end)||
     !checked_add(changed_parts.size(),changed.size(),change_end))
    return fail(err,errc::overflow,0,"local epoch completed-locus aggregate overflows");
  if(rows.capacity()<policy.max_loci||member_end>history_members.capacity()||change_end>changed_parts.capacity())
    return fail(err,errc::invalid_graph,0,"local epoch preallocated banks are unavailable");
  const auto old_members=history_members.size(),old_changes=changed_parts.size();
  const auto rollback=[&]() noexcept {
    while(history_members.size()>old_members)history_members.pop();
    while(changed_parts.size()>old_changes)changed_parts.pop();
    return false;
  };
  // Store stable initial-PLAN coordinates in ascending order. Current carrier
  // port ordinals may have changed after an adoption; member equality binds.
  for(size_t i=0;i<changed.size();++i){
    const auto& borrowed=changed[i];ogi::span<const uint64_t> wanted{borrowed.members,borrowed.count};
    if(!members_valid(wanted,original_leaves,work))return rollback();
    uint64_t found=none;
    for(size_t p=0;p<part_keys.size();++p){ogi::span<const uint64_t> key{};bool same{};
      if(!view(part_members,part_keys[p],key,err)||!same_members(wanted,key,work,same))return rollback();
      if(same){found=p;break;}
    }
    if(found==none){fail(err,errc::invalid_graph,i,"local epoch changed part is absent from its initial PLAN");return rollback();}
    size_t at=old_changes;
    while(at<changed_parts.size()){
      if(!work.take())return rollback();
      if(changed_parts[at]>=found)break;
      ++at;
    }
    if(at<changed_parts.size()&&changed_parts[at]==found){
      fail(err,errc::invalid_graph,i,"local epoch changed part is repeated");return rollback();
    }
    if(!work.take()||!changed_parts.push(found,err))return rollback();
    memory.note_copy(sizeof(uint64_t));if(!add(report.copy_bytes,sizeof(uint64_t),err))return rollback();
    for(size_t index=changed_parts.size()-1;index>at;--index){
      if(!work.take())return rollback();
      changed_parts[index]=changed_parts[index-1];memory.note_copy(sizeof(uint64_t));
      if(!add(report.copy_bytes,sizeof(uint64_t),err))return rollback();
    }
    if(at+1<changed_parts.size()){
      if(!work.take())return rollback();
      changed_parts[at]=found;memory.note_copy(sizeof(uint64_t));
      if(!add(report.copy_bytes,sizeof(uint64_t),err))return rollback();
    }
  }
  for(const auto member:selection){
    if(!work.take()||!history_members.push(member,err))return rollback();
    memory.note_copy(sizeof(member));if(!add(report.copy_bytes,sizeof(member),err))return rollback();
  }
  epoch_row row{{old_members,uint64_t(selection.size())},{old_changes,uint64_t(changed.size())},
    next_rng,rng,scored_moves,genuine_starts,new_contexts,adopted,outside_changed};
  uint64_t next_copies{};
  if(!checked_add(report.copy_bytes,sizeof(row),next_copies)){
    fail(err,errc::overflow,0,"local epoch completed-row copy observation overflows");return rollback();
  }
  if(!work.take()||!rows.push(row,err))return rollback();
  memory.note_copy(sizeof(row));
  // All aggregate arithmetic and allocation admission preceded the row. The
  // caller commits this private epoch with its verified carrier/language pair.
  next_rng=rng;moves=next_moves;starts=next_starts;adoptions=next_adoptions;
  report.copy_bytes=next_copies;
  observations(*this,report);report.completed=true;return true;
}

bool validate_epoch(const epoch& value,uint64_t original_leaves,rs_context_limits limits,
    metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};if(!work.take(0))return false;
  if(!policy_valid(value.policy,err)||!allowance_valid(value.acquisition,value.policy.experiment)||!allowance_valid(value.persistence,value.policy.experiment)||
     !original_leaves||value.original_leaves!=original_leaves||value.rows.size()>value.policy.max_loci)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local epoch header is inconsistent");
  uint64_t max_parts{},max_history{},max_changes{};
  if(!historical_key_bound(original_leaves,value.acquisition.spent,max_parts,err)||
     !dimensions(value.policy,value.part_keys.size(),max_history,max_changes,err))return false;
  if(value.part_keys.size()>max_parts||value.part_roles.size()!=value.part_keys.size()||
     value.history_members.size()>max_history||value.changed_parts.size()>max_changes)
    return fail(err,errc::invalid_graph,0,"local epoch bank counts exceed their finite geometry");
  uint64_t part_end{};
  for(size_t p=0;p<value.part_keys.size();++p){const auto span=value.part_keys[p];ogi::span<const uint64_t> members{};
    if(!work.take()||value.part_roles[p]>uint8_t(rs_conditional_port_role::optional)||
       span.first!=part_end||span.count<2||span.count>=original_leaves||
       (experiment_profile(value.policy.experiment).large&&value.policy.experiment!=rs_locus_experiment_kind::scaffold&&
         (span.count<101||span.count>1300))||
       !view(value.part_members,span,members,err))
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,p,"local epoch initial part span is invalid");
    if(!members_valid(members,original_leaves,work)||!checked_add(part_end,span.count,part_end))
      return err.code!=errc::none?false:fail(err,errc::overflow,p,"local epoch initial part extent overflows");
    uint64_t parent=none;
    for(size_t previous=0;previous<p;++previous){
      ogi::span<const uint64_t> other{};bool same{},ancestor{},descendant{},overlap{};
      if(!view(value.part_members,value.part_keys[previous],other,err)||!same_members(members,other,work,same))return false;
      if(same)return fail(err,errc::invalid_graph,p,"local epoch initial PLAN repeats an exact part");
      if(!member_relation(other,members,work,ancestor,descendant,overlap))return false;
      // Optional historical definitions need not coexist. Mandatory clades
      // never retire, so their relation with every stored key stays laminar.
      if(overlap&&!ancestor&&!descendant&&
         (value.part_roles[p]==uint8_t(rs_conditional_port_role::mandatory)||
          value.part_roles[previous]==uint8_t(rs_conditional_port_role::mandatory)))
        return fail(err,errc::invalid_graph,p,"local epoch history crosses a mandatory clade");
      if(ancestor){
        if(!work.take())return false;
        parent=previous;
      }
    }
    if(value.part_roles[p]==uint8_t(rs_conditional_port_role::optional)){
      if(!work.take())return false;
      if(parent==none)
        return fail(err,errc::invalid_graph,p,"local epoch initial optional PLAN key needs a selected parent");
    }
  }
  if(part_end!=value.part_members.size())return fail(err,errc::invalid_graph,part_end,"local epoch initial part bank has unused members");
  uint64_t history_end{},change_end{},moves{},starts{},adoptions{},contexts{},rng=value.initial_rng;
  for(size_t r=0;r<value.rows.size();++r){const auto& row=value.rows[r];ogi::span<const uint64_t> members{};
    if(!work.take()||row.initial_rng!=rng||row.members.first!=history_end||row.changed_parts.first!=change_end||
       row.members.count<value.policy.whole.min_leaves||row.members.count>value.policy.whole.max_leaves||
       row.members.count>=original_leaves||row.starts>value.policy.search.starts||
       row.changed_parts.count>value.part_keys.size()||(row.new_contexts&&!row.changed_parts.count)||
       !view(value.history_members,row.members,members,err)||!valid_range(row.changed_parts,value.changed_parts.size()))
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,r,"local epoch committed row is inconsistent");
    if(!members_valid(members,original_leaves,work))return false;
    if(experiment_profile(value.policy.experiment).modern){uint64_t per_locus{};
      if(!work.take()||!trial_bound(value.policy,row.members.count,per_locus,err))return false;
      if(row.moves>per_locus)return fail(err,errc::invalid_graph,r,"moderate history trials exceed its actual leaf geometry");
    }
    for(size_t previous=0;previous<r;++previous){ogi::span<const uint64_t> prior{};bool same{};
      if(!view(value.history_members,value.rows[previous].members,prior,err)||!same_members(members,prior,work,same))return false;
      if(same)return fail(err,errc::invalid_graph,r,"local epoch committed history repeats an exact locus");
    }
    uint64_t previous=none;
    for(uint64_t i=0;i<row.changed_parts.count;++i){
      if(!work.take())return false;
      const auto part=value.changed_parts[size_t(row.changed_parts.first+i)];
      if(part>=value.part_keys.size()||(i&&previous>=part))
        return fail(err,errc::invalid_graph,r,"local epoch changed part coordinates are invalid");
      previous=part;
    }
    if(!checked_add(history_end,row.members.count,history_end)||!checked_add(change_end,row.changed_parts.count,change_end)||
       !checked_add(moves,row.moves,moves)||!checked_add(starts,row.starts,starts)||
       !checked_add(adoptions,uint64_t(row.adopted),adoptions)||!checked_add(contexts,row.new_contexts,contexts))
      return fail(err,errc::overflow,r,"local epoch committed row aggregate overflows");
    rng=row.next_rng;
  }
  if(history_end!=value.history_members.size()||change_end!=value.changed_parts.size()||rng!=value.next_rng||
     moves!=value.moves||starts!=value.starts||adoptions!=value.adoptions||moves>value.policy.search.local.max_trials)
    return fail(err,errc::invalid_graph,0,"local epoch committed aggregates differ");
  if(!work.take(0))return false;
  auto remaining=limits;remaining.work.max_work-=report.work;metrics scheduling{};
  const bool valid=validate_session(value.session,value,nullptr,remaining,scheduling,err);
  if(!absorb_metrics(report,scheduling,limits,err)||!valid)return false;
  observations(value,report);report.completed=true;return true;
}

bool validate_epoch_model(const values& model,const epoch& cursor,rs_context_limits limits,
    metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};
  if(!work.take())return false;
  const bool whole=has_whole_envelope(model);
  if(!model.leaves||model.leaves!=cursor.original_leaves||!model.sites||!model.classes||model.classes>model.sites||
     cursor.part_roles.size()!=cursor.part_keys.size()||
     model.ports.size()-uint64_t(whole)>cursor.part_keys.size()||
     (cursor.policy.experiment==rs_locus_experiment_kind::scaffold&&
       (model.band.min_leaves<2||model.band.min_leaves>model.band.max_leaves||(!whole&&model.band.max_leaves>=model.leaves)))||
     (experiment_profile(cursor.policy.experiment).large&&cursor.policy.experiment!=rs_locus_experiment_kind::scaffold&&
       (model.band.min_leaves<101||model.band.min_leaves>model.band.max_leaves||(!whole&&model.band.max_leaves>1300))))
    return fail(err,errc::invalid_graph,0,"local epoch/model dimensions or PLAN counts differ");
  size_t initial{};
  const auto members_checked=[&](ogi::span<const uint64_t> members) noexcept {
    const auto before=report.work;const bool valid=members_valid(members,model.leaves,work);
    return add(report.member_work,report.work-before,err)&&valid;
  };
  if(!model.expressions.nodes.empty()){
    // A retired optional definition can be revived after newer surviving
    // definitions. Historical keys retain exact members/role, not PLAN order.
    for(size_t key=0;key<cursor.part_keys.size();++key){
      ogi::span<const uint64_t> members{};
      if(!work.take()||!view(cursor.part_members,cursor.part_keys[key],members,err)||!members_checked(members))return false;
      if(cursor.part_roles[key]>uint8_t(rs_conditional_port_role::optional))
        return fail(err,errc::invalid_graph,key,"local epoch PLAN role is invalid");
    }
    const auto matches=[&](ogi::span<const uint64_t> wanted,size_t key,bool& same) noexcept {
      ogi::span<const uint64_t> candidate{};
      if(!work.take()||!view(cursor.part_members,cursor.part_keys[key],candidate,err))return false;
      const auto before=report.work;const bool compared=same_members(wanted,candidate,work,same);
      return add(report.comparison_work,report.work-before,err)&&compared;
    };
    for(size_t current=size_t(whole);current<model.ports.size();++current){
      ogi::span<const uint64_t> wanted{};uint64_t found{};
      if(!work.take()||!member_view(model,model.ports[current].members,wanted,err)||!members_checked(wanted))return false;
      const auto role=uint8_t(model.ports[current].role);
      if(role>uint8_t(rs_conditional_port_role::optional))
        return fail(err,errc::invalid_graph,current,"local model PLAN role is invalid");
      for(size_t key=0;key<cursor.part_keys.size();++key){bool same{};
        if(!matches(wanted,key,same))return false;
        if(same){
          if(cursor.part_roles[key]!=role||++found>1)
            return fail(err,errc::invalid_graph,current,"local model PLAN epoch identity is ambiguous or changes role");
        }
      }
      if(found!=1)return fail(err,errc::invalid_graph,current,"local model PLAN has no exact epoch key");
    }
    for(size_t key=0;key<cursor.part_keys.size();++key){
      if(!work.take())return false;
      if(cursor.part_roles[key]!=uint8_t(rs_conditional_port_role::mandatory))continue;
      uint64_t found{};
      for(size_t current=size_t(whole);current<model.ports.size();++current){
        ogi::span<const uint64_t> wanted{};bool same{};
        if(!member_view(model,model.ports[current].members,wanted,err)||!matches(wanted,key,same))return false;
        if(same&&++found>1)return fail(err,errc::invalid_graph,key,"local epoch mandatory identity is ambiguous");
      }
      if(found!=1)return fail(err,errc::invalid_graph,key,"local model PLAN omits a mandatory epoch key");
    }
  }else{
  for(size_t current=size_t(whole);current<model.ports.size();++current){
    ogi::span<const uint64_t> wanted{};
    if(!work.take())return false;
    const auto current_role=uint8_t(model.ports[current].role);
    if(current_role>uint8_t(rs_conditional_port_role::optional))return fail(err,errc::invalid_graph,current,"local model PLAN role is invalid");
    if(!member_view(model,model.ports[current].members,wanted,err)||!members_checked(wanted))return false;
    bool matched{};
    while(initial<cursor.part_keys.size()){
      ogi::span<const uint64_t> candidate{};
      if(!work.take()||!view(cursor.part_members,cursor.part_keys[initial],candidate,err)||!members_checked(candidate))return false;
      const auto role=cursor.part_roles[initial++];
      if(role>uint8_t(rs_conditional_port_role::optional))return fail(err,errc::invalid_graph,initial-1,"local epoch initial PLAN role is invalid");
      const auto before=report.work;bool same{};
      const bool compared=same_members(wanted,candidate,work,same);
      if(!add(report.comparison_work,report.work-before,err)||!compared)return false;
      if(same){
        if(role!=current_role)return fail(err,errc::invalid_graph,current,"local model PLAN role differs from its initial epoch role");
        matched=true;break;
      }
      if(role==uint8_t(rs_conditional_port_role::mandatory))
        return fail(err,errc::invalid_graph,initial-1,"local model PLAN retired an initial mandatory epoch key");
    }
    if(!matched)return fail(err,errc::invalid_graph,current,"local model PLAN is not an exact ordered surviving epoch subset");
  }
  while(initial<cursor.part_keys.size()){
    if(!work.take())return false;
    const auto role=cursor.part_roles[initial++];
    if(role!=uint8_t(rs_conditional_port_role::optional))
      return fail(err,errc::invalid_graph,initial-1,"local model PLAN omits an initial mandatory epoch key or role is invalid");
  }
  }
  if(!work.take(0))return false;
  auto remaining=limits;remaining.work.max_work-=report.work;metrics scheduling{};
  const bool valid=validate_session(cursor.session,cursor,&model,remaining,scheduling,err);
  if(!absorb_metrics(report,scheduling,limits,err)||!valid)return false;
  report.ports=model.ports.size();report.members=model.members.size();report.references=cursor.part_keys.size();
  report.completed=true;return true;
}

bool copy_epoch(epoch& out,const epoch& source,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};
  if(&out==&source||!empty(out))return fail(err,errc::invalid_graph,0,"local epoch copy requires a fresh distinct owner");
  meter work{limits,report.work,report.cancelled,err};
  if(!validate_remaining(source,source.original_leaves,limits,report,err))return false;
  uint64_t history{},changes{};
  if(!admission(out,source.policy,source.part_keys.size(),source.part_members.size(),history,changes,err))return false;
  epoch staged{out.memory};staged.policy=source.policy;staged.policy.search.local.kernel.cancellation={};
  staged.acquisition=source.acquisition;staged.persistence=source.persistence;staged.original_leaves=source.original_leaves;
  staged.initial_rng=source.initial_rng;staged.next_rng=source.next_rng;staged.moves=source.moves;
  staged.starts=source.starts;staged.adoptions=source.adoptions;
  if(!work.take(0)||!reserve(staged,source.policy.max_loci,history,source.part_keys.size(),source.part_members.size(),changes,err)||
     !copy_bank(staged.rows,source.rows,out.memory,work,report.copy_bytes)||
     !copy_bank(staged.history_members,source.history_members,out.memory,work,report.copy_bytes)||
     !copy_bank(staged.part_members,source.part_members,out.memory,work,report.copy_bytes)||
     !copy_bank(staged.changed_parts,source.changed_parts,out.memory,work,report.copy_bytes)||
     !copy_bank(staged.part_keys,source.part_keys,out.memory,work,report.copy_bytes)||
     !copy_bank(staged.part_roles,source.part_roles,out.memory,work,report.copy_bytes)||!work.take(0))return false;
  auto remaining=limits;remaining.work.max_work-=report.work;metrics scheduling{};
  const bool copied=copy_session(staged.session,source.session,remaining,scheduling,err);
  if(!absorb_metrics(report,scheduling,limits,err)||!copied)return false;
  publish(out,staged);observations(out,report);report.completed=true;return true;
}

namespace {
enum count_index : unsigned {row_count,history_count,part_member_count,change_count,key_count,count_size};
struct header {
  uint64_t version{epoch_version},leaves{};
  rs_locus_trajectory_limits policy{};work_allowance W{},P{};
  uint64_t initial_rng{},next_rng{},moves{},starts{},adoptions{},count[count_size]{};
};
header describe(const epoch& value) noexcept {
  header h{};h.leaves=value.original_leaves;h.policy=value.policy;h.W=value.acquisition;h.P=value.persistence;
  h.version=experiment_profile(value.policy.experiment).epoch_version;
  h.initial_rng=value.initial_rng;h.next_rng=value.next_rng;h.moves=value.moves;h.starts=value.starts;h.adoptions=value.adoptions;
  h.count[row_count]=value.rows.size();h.count[history_count]=value.history_members.size();
  h.count[part_member_count]=value.part_members.size();h.count[change_count]=value.changed_parts.size();
  h.count[key_count]=value.part_keys.size();return h;
}
struct stream {
  codec io;meter& work;error& err;
  bool number(uint64_t& value) noexcept {
    if(!work.take())return false;
    if(io.number(io.context,value))return true;
    return err.code!=errc::none?false:
      fail(err,io.reading?errc::malformed:errc::io,work.work,"local epoch payload transport failed");
  }
  bool pair(range& value) noexcept {return number(value.first)&&number(value.count);}
  bool flag(bool& value) noexcept {
    auto bit=uint64_t(value);if(!number(bit))return false;
    if(bit>1)return fail(err,errc::malformed,work.work,"local epoch payload flag is invalid");
    value=bit!=0;return true;
  }
  bool extent(uint64_t words) noexcept {
    uint64_t bytes{};
    if(!checked_mul(words,sizeof(uint64_t),bytes))return fail(err,errc::overflow,words,"local epoch payload extent overflows");
    return !io.reading||bytes<=io.remaining(io.context)||
      fail(err,errc::malformed,words,"local epoch payload is truncated before declared records");
  }
  bool finish() noexcept {
    if(!work.take(0))return false;
    if(io.complete(io.context))return true;
    return err.code!=errc::none?false:fail(err,io.reading?errc::malformed:errc::io,work.work,"local epoch payload did not end exactly");
  }
};
bool configuration(stream& io,header& h) noexcept {
  auto domain=uint64_t(h.policy.domain),storage=uint64_t(h.policy.endpoint_storage);
  uint64_t workers=h.policy.search.local.workers;
  if(!io.number(h.version))return false;
  if(h.version!=epoch_version&&h.version!=moderate_epoch_version&&h.version!=large_epoch_version&&h.version!=continued_epoch_version&&h.version!=scaffold_epoch_version)
    return fail(io.err,errc::malformed,0,"local epoch payload version is unsupported");
  uint64_t* prefix[]{&h.leaves,&h.W.limit,&h.W.spent,&h.P.limit,&h.P.spent,&h.initial_rng,
    &h.next_rng,&h.moves,&h.starts,&h.adoptions,&h.policy.max_loci,&domain,&storage,
    &h.policy.whole.min_leaves,&h.policy.whole.max_leaves,&h.policy.whole.retain_per_locus,
    &h.policy.search.starts,&h.policy.search.max_sweeps,&h.policy.search.perturbations,
    &h.policy.search.max_keys,&h.policy.search.max_donors,&h.policy.search.local.max_nodes,
    &h.policy.search.local.max_moves,&h.policy.search.local.max_trials,&workers};
  for(auto* field:prefix)if(!io.number(*field))return false;
  if(!io.flag(h.policy.search.local.factor_invariant_patterns)||
     !io.number(h.policy.search.local.kernel.work.max_work)||!io.number(h.policy.search.local.kernel.max_classes)||
     !io.number(h.policy.search.local.kernel.tile_classes))return false;
  for(auto& count:h.count)if(!io.number(count))return false;
  if(h.version!=epoch_version){
    uint64_t kind=uint64_t(h.policy.experiment),batch=h.policy.search.local.cut_batch;
    if(!io.extent(2)||!io.number(kind)||!io.number(batch))return false;
    if(kind>uint64_t(rs_locus_experiment_kind::scaffold)||
       experiment_profile(rs_locus_experiment_kind(kind)).epoch_version!=h.version||!batch||batch>8)
      return fail(io.err,errc::malformed,0,"local epoch kind or batch is invalid");
    h.policy.experiment=rs_locus_experiment_kind(kind);h.policy.search.local.cut_batch=uint32_t(batch);
  }else{
    if(!io.io.reading&&(h.policy.experiment!=rs_locus_experiment_kind::legacy||h.policy.search.local.cut_batch!=1))
      return fail(io.err,errc::invalid_graph,0,"legacy epoch cannot encode a wider experiment");
    h.policy.experiment=rs_locus_experiment_kind::legacy;h.policy.search.local.cut_batch=1;
  }
  if(domain!=uint64_t(rs_locus_search_domain::whole_locus)||storage!=uint64_t(rs_locus_endpoint_storage::owned_local)||workers>4)
    return fail(io.err,errc::malformed,0,"local epoch payload execution policy is invalid");
  h.policy.domain=rs_locus_search_domain(domain);h.policy.endpoint_storage=rs_locus_endpoint_storage(storage);
  h.policy.search.local.workers=uint32_t(workers);h.policy.search.local.kernel.cancellation={};return true;
}
bool counts_valid(const header& h,uint64_t leaves,error& err) noexcept {
  if(h.version!=experiment_profile(h.policy.experiment).epoch_version||h.leaves!=leaves||!leaves||
     !allowance_valid(h.W,h.policy.experiment)||!allowance_valid(h.P,h.policy.experiment)||
     !policy_valid(h.policy,err))return err.code!=errc::none?false:
    fail(err,errc::malformed,0,"local epoch payload header is invalid");
  uint64_t history{},changes{},part_bound{},minimum_parts{},minimum_history{},maximum_history{},actual_changes{},maximum_starts{},keys{};
  if(!historical_key_bound(leaves,h.W.spent,keys,err)||
     !dimensions(h.policy,h.count[key_count],history,changes,err)||
     !checked_mul(h.count[key_count],leaves-1,part_bound)||!checked_mul(h.count[key_count],2,minimum_parts)||
     !checked_mul(h.count[row_count],h.policy.whole.min_leaves,minimum_history)||
     !checked_mul(h.count[row_count],h.policy.whole.max_leaves,maximum_history)||
     !checked_mul(h.count[row_count],h.count[key_count],actual_changes)||
     !checked_mul(h.count[row_count],h.policy.search.starts,maximum_starts))
    return err.code!=errc::none?false:fail(err,errc::overflow,0,"local epoch payload PLAN bound overflows");
  if(h.count[row_count]>h.policy.max_loci||h.count[history_count]>history||h.count[change_count]>changes||
     h.count[key_count]>keys||h.count[part_member_count]>part_bound||h.count[part_member_count]<minimum_parts||
     h.count[history_count]<minimum_history||h.count[history_count]>maximum_history||h.count[change_count]>actual_changes||
     h.adoptions>h.count[row_count]||h.starts>maximum_starts||h.moves>h.policy.search.local.max_trials||
     (!h.count[row_count]&&(h.moves||h.next_rng!=h.initial_rng)))
    return fail(err,errc::malformed,0,"local epoch payload bank counts exceed finite bounds");
  return true;
}
bool row_record(stream& io,epoch_row& row) noexcept {
  return io.pair(row.members)&&io.pair(row.changed_parts)&&io.number(row.initial_rng)&&io.number(row.next_rng)&&
    io.number(row.moves)&&io.number(row.starts)&&io.number(row.new_contexts)&&io.flag(row.adopted)&&io.flag(row.outside_changed);
}
bool body(stream& io,epoch& value,metrics& report) noexcept {
  for(size_t i=0;i<value.rows.size();++i){auto row=value.rows[i];if(!row_record(io,row))return false;
    if(io.io.reading){value.rows[i]=row;value.memory.note_copy(sizeof(row));if(!add(report.copy_bytes,sizeof(row),io.err))return false;}
  }
  buffer<uint64_t>* banks[]{&value.history_members,&value.part_members,&value.changed_parts};
  for(auto* bank:banks)for(size_t i=0;i<bank->size();++i){auto member=(*bank)[i];if(!io.number(member))return false;
    if(io.io.reading){(*bank)[i]=member;value.memory.note_copy(sizeof(member));if(!add(report.copy_bytes,sizeof(member),io.err))return false;}
  }
  for(size_t i=0;i<value.part_keys.size();++i){auto key=value.part_keys[i];if(!io.pair(key))return false;
    if(io.io.reading){value.part_keys[i]=key;value.memory.note_copy(sizeof(key));if(!add(report.copy_bytes,sizeof(key),io.err))return false;}
  }
  for(size_t i=0;i<value.part_roles.size();++i){auto role=uint64_t(value.part_roles[i]);if(!io.number(role))return false;
    if(role>uint64_t(rs_conditional_port_role::optional))return fail(io.err,errc::malformed,i,"local epoch payload initial PLAN role is invalid");
    if(io.io.reading){value.part_roles[i]=uint8_t(role);value.memory.note_copy(sizeof(uint8_t));
      if(!add(report.copy_bytes,sizeof(uint8_t),io.err))return false;}
  }
  return true;
}
} // namespace

bool epoch_payload(codec io,epoch& value,uint64_t leaves,rs_context_limits limits,metrics& report,error& err,
    bool with_session) noexcept {
  report={};
  if(!io.number||!io.complete||(io.reading&&!io.remaining)||!leaves)
    return fail(err,errc::invalid_graph,0,"local epoch payload codec or original leaf domain is invalid");
  if(io.reading&&!empty(value))return fail(err,errc::invalid_graph,0,"local epoch payload requires an empty private owner");
  if(!io.reading&&!with_session&&value.session.initialized)
    return fail(err,errc::unsupported,0,"old local epoch payload cannot omit active scheduling");
  meter work{limits,report.work,report.cancelled,err};stream transport{io,work,err};if(!work.take(0))return false;
  if(!io.reading&&!validate_remaining(value,leaves,limits,report,err))return false;
  header h=io.reading?header{}:describe(value);
  if(!transport.extent(fixed_header_words)||!configuration(transport,h)||!counts_valid(h,leaves,err))return false;
  uint64_t words{},rows{},keys{};
  if(!checked_mul(h.count[row_count],11,rows)||!checked_mul(h.count[key_count],3,keys)||
     !checked_add(rows,keys,words)||!checked_add(words,h.count[history_count],words)||
     !checked_add(words,h.count[part_member_count],words)||!checked_add(words,h.count[change_count],words))
    return fail(err,errc::overflow,0,"local epoch payload record extent overflows");
  if(!transport.extent(words))return false;
  if(io.reading){
    uint64_t history{},changes{};
    if(!admission(value,h.policy,h.count[key_count],h.count[part_member_count],history,changes,err))return false;
    epoch staged{value.memory};staged.policy=h.policy;staged.acquisition=h.W;staged.persistence=h.P;
    staged.original_leaves=h.leaves;staged.initial_rng=h.initial_rng;staged.next_rng=h.next_rng;
    staged.moves=h.moves;staged.starts=h.starts;staged.adoptions=h.adoptions;
    if(!work.take(0)||!reserve(staged,h.policy.max_loci,history,h.count[key_count],h.count[part_member_count],changes,err)||
       !staged.rows.resize(size_t(h.count[row_count]),err)||!staged.history_members.resize(size_t(h.count[history_count]),err)||
       !staged.part_members.resize(size_t(h.count[part_member_count]),err)||!staged.changed_parts.resize(size_t(h.count[change_count]),err)||
       !staged.part_keys.resize(size_t(h.count[key_count]),err)||!staged.part_roles.resize(size_t(h.count[key_count]),err)||
       !body(transport,staged,report))return false;
    if(with_session){
      auto remaining=limits;remaining.work.max_work-=report.work;metrics scheduling{};
      const bool decoded=session_payload(io,staged.session,staged,remaining,scheduling,err);
      if(!absorb_metrics(report,scheduling,limits,err)||!decoded)return false;
    }
    if(!transport.finish()||!validate_remaining(staged,leaves,limits,report,err)||!work.take(0))return false;
    publish(value,staged);
  }else{
    if(!body(transport,value,report))return false;
    if(with_session){
      auto remaining=limits;remaining.work.max_work-=report.work;metrics scheduling{};
      const bool encoded=session_payload(io,value.session,value,remaining,scheduling,err);
      if(!absorb_metrics(report,scheduling,limits,err)||!encoded)return false;
    }
    if(!transport.finish()||!work.take(0))return false;
  }
  observations(value,report);report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
