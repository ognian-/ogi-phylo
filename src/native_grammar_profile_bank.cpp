#include <ogi_phylo/native_grammar_profile_bank.hpp>
#include "dag_fitch_chart_unit.hpp"
namespace ogi_phylo {
namespace {
constexpr uint64_t no=__UINT64_MAX__;
bool finite(uint64_t n) noexcept{return n&&n!=no;}
struct bank_row {uint64_t node{},baseline{},masks{},choices{},count{},base_state{no};};
struct bank_choice {uint64_t edge{},row{};};
struct bank_frontier {uint64_t begin{},count{};bool complete{};};
struct bank_option {uint64_t edge{},row{};};
struct bank_family {uint64_t members{},member_count{},options{},option_count{};bool valid{true};};
struct edge_walk {uint64_t node{},state{};bool base{};};
struct bank_trial_row {uint64_t baseline{},masks{};};
struct bank_trial_ref {uint64_t row{};bool trial{};};
struct bank_trial_frontier {bank_frontier range{};bool actual{};};
template<class T> bool grow(buffer<T>& b,size_t size,error& e) noexcept {
 if(size<=b.capacity())return true;auto cap=b.capacity()?b.capacity():16;
 while(cap<size){if(cap>__SIZE_MAX__/2){cap=size;break;}cap*=2;}return b.reserve(cap,e);
}
bool soft(native_grammar_profile_bank_stop s) noexcept {
 return s==native_grammar_profile_bank_stop::work_limit||s==native_grammar_profile_bank_stop::product_limit||s==native_grammar_profile_bank_stop::state_limit;
}
}
struct native_grammar_profile_bank::state {
 const graph* base;const graph* observations;const graph* current;const dag_fitch_chart* chart;
 const graph* pending{};const native_grammar_patch_preparation* preparation{};
 memory_budget* owner;native_grammar_profile_bank_limits limits;native_grammar_port port;
 native_grammar_profile_bank_report m{};dag_fitch_chart_metrics frame{};
 native_grammar_patch_pending_view view{};uint64_t epoch{},call_end{},base_nodes{},current_nodes{},current_edges{};
 native_grammar_patch_trial_view trial_view{};const native_grammar_patch_preparation* trial_preparation{};bool trial_active{};
 bank_trial_frontier trial_frontiers[3]{};
 uint64_t checkpoint_rows{},checkpoint_masks{},checkpoint_choices{};bool checkpoint{};
 uint64_t replacement_node{no};bank_frontier replacement_before{};bool replacement_staged{};
 buffer<dag_fitch_chart_pattern_descriptor> patterns;buffer<uint8_t> unsafe,masks;
 buffer<bank_frontier> frontiers;buffer<bank_row> rows;buffer<bank_choice> choices;
 buffer<bank_family> families;buffer<uint64_t> family_members,family_options,family_invalidations;
 buffer<bank_trial_row> trial_rows;buffer<uint8_t> trial_masks;
 state(const graph& b,const graph& o,const dag_fitch_chart& c,native_grammar_port p,
  memory_budget& memory,native_grammar_profile_bank_limits l) noexcept
  :base{&b},observations{&o},current{&b},chart{&c},owner{&memory},limits{l},port{p},
   base_nodes{b.nodes.size()},current_nodes{b.nodes.size()},current_edges{b.edges.size()},
   patterns{memory},unsafe{memory},masks{memory},frontiers{memory},rows{memory},choices{memory},
   families{memory},family_members{memory},family_options{memory},family_invalidations{memory},trial_rows{memory},trial_masks{memory}{
  m.attempted=true;m.nodes=current_nodes;m.edges=current_edges;
 }
 void copied(uint64_t n) noexcept {if(!checked_add(m.copy_bytes,n,m.copy_bytes))m.copy_bytes=no;}
 bool problem(error& e,uint64_t at,const char* why,native_grammar_profile_bank_stop stop=native_grammar_profile_bank_stop::invalid) noexcept {
  m.stop=stop;return fail(e,stop==native_grammar_profile_bank_stop::unsupported?errc::unsupported:errc::invalid_graph,at,why);
 }
 bool memory(error& e) noexcept {m.stop=native_grammar_profile_bank_stop::memory_limit;
  if(e.code==errc::none)fail(e,errc::resource_limit,0,"grammar profile bank allocation failed");return false;}
 void allowance(uint64_t max_call) noexcept {const auto left=limits.max_work-m.work;call_end=m.work+(max_call<left?max_call:left);}
 bool take(uint64_t n,error& e,ogi::stop_token token) noexcept {
  if(token.stop_requested()){m.stop=native_grammar_profile_bank_stop::cancelled;m.cancelled=true;return fail(e,errc::resource_limit,m.work,"grammar profile bank cancelled");}
  if(n>call_end-m.work){m.stop=native_grammar_profile_bank_stop::work_limit;return false;}m.work+=n;return true;
 }
 bool live(error&) const noexcept;
 bool pending_live(error&) const noexcept;
 bool trial_live(error&) const noexcept;
 void snapshot(native_grammar_profile_bank_report& out) noexcept {
  m.nodes=current_nodes;m.edges=current_edges;m.active_states=rows.size()+trial_rows.size();
  m.pending=pending!=nullptr;m.pending_root=pending?view.root:no;
  m.pending_rows=pending&&view.root<frontiers.size()?frontiers[size_t(view.root)].count:0;
  m.trial=trial_active;m.trial_nonce=m.trial_revision=trial_active?trial_view.revision:0;
  m.trial_rows=trial_active&&trial_view.join_count?trial_frontiers[trial_view.join_count-1].range.count:0;
  m.owner_current_bytes=owner->current();m.owner_peak_bytes=owner->peak();out=m;
 }
 bool retain(uint64_t,uint64_t,const buffer<uint8_t>&,const bank_choice*,size_t,uint64_t,error&,ogi::stop_token) noexcept;
 bool import(uint64_t,buffer<dag_fitch_chart_profile_cell>&,buffer<uint8_t>&,error&,ogi::stop_token) noexcept;
 bool import_family(uint64_t,const native_grammar_patch_group_plan&,buffer<dag_fitch_chart_profile_cell>&,buffer<uint8_t>&,error&,ogi::stop_token) noexcept;
 bool stage_invalidations(uint64_t,error&,ogi::stop_token) noexcept;
 bool compose(const graph&,const native_grammar_patch_node_plan&,buffer<uint8_t>&,memory_budget&,error&,ogi::stop_token) noexcept;
 bool family(const graph&,const native_grammar_patch_group_plan&,buffer<bank_option>&,memory_budget&,error&,ogi::stop_token) noexcept;
 bool binary(uint64_t,const uint8_t*,uint64_t,const uint8_t*,buffer<uint8_t>&,uint64_t&,error&,ogi::stop_token) noexcept;
 bool trial_family(const native_grammar_patch_trial_ref&,uint64_t,buffer<bank_trial_ref>&,memory_budget&,error&,ogi::stop_token) noexcept;
 bool retain_trial(uint64_t,uint64_t,const buffer<uint8_t>&,error&,ogi::stop_token) noexcept;
 bank_trial_row numeric(bank_trial_ref r) const noexcept {return r.trial?trial_rows[size_t(r.row)]:bank_trial_row{rows[size_t(r.row)].baseline,rows[size_t(r.row)].masks};}
 const uint8_t* profile(bank_trial_ref r) const noexcept {const auto value=numeric(r);return patterns.size()?(r.trial?trial_masks.data():masks.data())+size_t(value.masks):nullptr;}
};
bool native_grammar_profile_bank::state::live(error& e) const noexcept {
 dag_fitch_chart_metrics now{};
 if(!m.initialized||!epoch||chart->incarnation()!=epoch||!chart->is_pattern_basis_for(*base,*observations)||
  !chart->inspect(now,e)||!now.initialized||!now.completed||!now.optimal||!now.pattern_descriptors_ready||
  now.profile_basis||now.objective!=dag_fitch_chart_objective::reference_ua||now.extension.pending||
  now.extension.generation!=frame.extension.generation||now.work!=frame.work||now.states!=frame.states||
  now.combinations!=frame.combinations||now.best_score!=frame.best_score||now.patterns!=frame.patterns||
  base->nodes.size()!=base_nodes||base->edges.size()!=frame.edges||base->reference_sequence.size!=frame.sites||
  observations->reference_sequence.size!=frame.sites||!base->finalized||!observations->finalized)
  return fail(e,errc::invalid_graph,0,"grammar profile bank Base chart frame is stale");
 return true;
}
bool native_grammar_profile_bank::state::pending_live(error& e) const noexcept {
 if(!live(e))return false;
 if(!pending||!preparation||!preparation->is_pending_for(*current,*pending,view.revision))
  return fail(e,errc::invalid_graph,0,"grammar profile bank has no live pending structural receipt");
 const auto now=preparation->pending_view();
 if(!now.complete||now.revision!=view.revision||now.generation!=view.generation||now.root!=view.root||now.inner!=view.inner||
    now.candidate!=pending||now.previous!=current||now.root_action!=view.root_action)return fail(e,errc::invalid_graph,0,"grammar profile bank pending frame changed");
 return true;
}
bool native_grammar_profile_bank::state::trial_live(error& e) const noexcept {
 if(!live(e))return false;
 if(!trial_active||!trial_preparation||!trial_preparation->is_trial_for(*current,trial_view.revision))
  return fail(e,errc::invalid_graph,0,"grammar profile bank has no live checked trial lease");
 const auto now=trial_preparation->trial_view();
 if(!now.complete||now.preparation!=trial_preparation||now.base!=base||now.current!=current||now.current_memory!=current->memory||
  now.current_nodes!=current_nodes||now.current_edges!=current_edges||now.generation!=trial_view.generation||
  now.revision!=trial_view.revision||now.join_count!=trial_view.join_count||now.root_action!=trial_view.root_action||now.parent!=port.parent||now.clade!=port.clade||
  current->nodes.size()!=current_nodes||current->edges.size()!=current_edges||!current->finalized)
  return fail(e,errc::invalid_graph,0,"grammar profile bank checked trial frame changed");
 return true;
}
bool native_grammar_profile_bank::state::retain(uint64_t node,uint64_t baseline,const buffer<uint8_t>& profile,
 const bank_choice* picked,size_t count,uint64_t base_state,error& e,ogi::stop_token token) noexcept {
 auto& f=frontiers[size_t(node)];uint64_t found=no;
 if(base_state==no)for(uint64_t r=0;r<f.count;++r){if(!take(1,e,token))return false;
  const auto id=f.begin+r;bool same=true;
  for(size_t p=0;p<profile.size();++p){if(!take(1,e,token))return false;
   if(masks[size_t(rows[size_t(id)].masks)+p]!=profile[p]){same=false;break;}}
  if(same){found=id;++m.deduplicated;if(baseline>=rows[size_t(id)].baseline)return true;break;}
 }
 if(m.states==limits.max_states||count>limits.max_choices-m.choices){m.stop=native_grammar_profile_bank_stop::state_limit;return false;}
 uint64_t end_masks{},end_choices{};
 if(!checked_add(masks.size(),found==no?profile.size():0,end_masks)||end_masks>__SIZE_MAX__||
  !checked_add(choices.size(),count,end_choices)||end_choices>__SIZE_MAX__)
  return problem(e,node,"grammar profile bank retained extent overflows");
 if(!take(profile.size()+count+1,e,token))return false;
 if(!grow(masks,size_t(end_masks),e)||!grow(choices,size_t(end_choices),e)||
    (found==no&&!grow(rows,rows.size()+1,e)))return memory(e);
 const auto mask_begin=found==no?masks.size():rows[size_t(found)].masks,choice_begin=choices.size();
 if(found==no)for(const auto mask:profile)if(!masks.push(mask,e))return memory(e);
 for(size_t i=0;i<count;++i)if(!choices.push(picked[i],e))return memory(e);
 bank_row value{node,baseline,mask_begin,choice_begin,count,base_state};
 if(found==no){if(!rows.push(value,e))return memory(e);++f.count;}else rows[size_t(found)]=value;
 ++m.states;m.choices+=count;copied((found==no?profile.size():0)+count*sizeof(bank_choice)+sizeof(bank_row));return true;
}
bool native_grammar_profile_bank::state::import(uint64_t node,buffer<dag_fitch_chart_profile_cell>& cells,
 buffer<uint8_t>& profile,error& e,ogi::stop_token token) noexcept {
 if(!take(1,e,token))return false;
 if(node>=frontiers.size())return problem(e,node,"grammar profile bank child node is outside its frame");
 if(frontiers[size_t(node)].complete){++m.reused_nodes;return true;}
 if(node>=base_nodes)return problem(e,node,"grammar profile bank prior appended node lacks a complete cached frontier");
 if(unsafe[size_t(node)])return problem(e,node,"grammar profile bank cannot reuse a Base frontier depending on the edit port",native_grammar_profile_bank_stop::unsupported);
 dag_fitch_chart_node_metrics info{};
 if(!chart->inspect_node(node,info,e)||!info.frontier_complete||!info.frontier_rows)
  return problem(e,node,"grammar profile bank needs a complete proper Base frontier");
 auto& f=frontiers[size_t(node)];f.begin=rows.size();
 for(uint64_t r=0;r<info.frontier_rows;++r){if(!take(patterns.size()+1,e,token))return false;
  dag_fitch_chart_frontier_row record{};size_t count{};
  if(!chart->inspect_frontier(node,r,record,e)||!chart->copy_profile(node,r,0,cells.data(),cells.size(),count,e)||count!=patterns.size())
   return problem(e,node,"grammar profile bank cannot copy a Base frontier");
  uint64_t bytes{};if(checked_mul(count,sizeof(dag_fitch_chart_profile_cell),bytes))copied(bytes);else m.copy_bytes=no;
  for(size_t p=0;p<patterns.size();++p){const auto& c=cells[p];const auto& d=patterns[p];
   if(c.pattern!=p||c.representative_site!=d.representative_site||c.weight!=d.weight||c.reference!=d.reference||!c.mask||c.mask>15)
    return problem(e,p,"grammar profile bank Base profile basis differs");profile[p]=c.mask;copied(1);}
  if(record.baseline==no)return problem(e,node,"grammar profile bank Base baseline is not finite");
  if(!retain(node,record.baseline,profile,nullptr,0,record.state_id,e,token))return false;
  ++m.imported_rows;
 }
 f.complete=true;++m.imported_nodes;return true;
}
bool native_grammar_profile_bank::state::import_family(uint64_t node,const native_grammar_patch_group_plan& group,
 buffer<dag_fitch_chart_profile_cell>& cells,buffer<uint8_t>& profile,error& e,ogi::stop_token token) noexcept {
 if(!take(1,e,token))return false;
 if(node>=current_nodes||!group.outgoing_count||group.outgoing_begin>current->outgoing.size()||
  group.outgoing_count>current->outgoing.size()-group.outgoing_begin)
  return problem(e,node,"grammar profile bank trial whole-family range is invalid");
 const auto& parent=current->nodes[node];
 if(group.outgoing_begin<parent.outgoing_begin||group.outgoing_begin-parent.outgoing_begin>parent.outgoing_count||
  group.outgoing_count>parent.outgoing_count-(group.outgoing_begin-parent.outgoing_begin))
  return problem(e,node,"grammar profile bank trial family lies outside its actual parent");
 const auto end=group.outgoing_begin+group.outgoing_count,parent_end=parent.outgoing_begin+parent.outgoing_count;
 if((group.outgoing_begin>parent.outgoing_begin&&current->edges[current->outgoing[group.outgoing_begin-1]].clade==group.clade)||
    (end<parent_end&&current->edges[current->outgoing[end]].clade==group.clade))
  return problem(e,node,"grammar profile bank trial family omits actual alternatives");
 for(uint64_t k=0;k<group.outgoing_count;++k){if(!take(1,e,token))return false;
  const auto edge=current->outgoing[group.outgoing_begin+k];
  if(edge>=current->edges.size()||current->edges[edge].parent!=node||current->edges[edge].clade!=group.clade)
   return problem(e,node,"grammar profile bank trial family is not actual current adjacency");
  if(!import(current->edges[edge].child,cells,profile,e,token))return false;
 }
 return true;
}
bool native_grammar_profile_bank::state::stage_invalidations(uint64_t node,error& e,ogi::stop_token token) noexcept {
 // Reserve and pay every later commit write before structural adoption. Old
 // records remain active until accept, so discard cannot poison Current.
 for(size_t i=0;i<families.size();++i){if(!take(1,e,token))return false;const auto& f=families[i];if(!f.valid)continue;
  bool contains=false;
  for(uint64_t j=0;j<f.member_count;++j){if(!take(1,e,token))return false;
   if(family_members[size_t(f.members+j)]==node){contains=true;break;}}
  if(!contains)continue;
  if(m.choices==limits.max_choices){m.stop=native_grammar_profile_bank_stop::state_limit;return false;}
  if(!take(2,e,token))return false;
  if(!family_invalidations.push(i,e))return memory(e);
  ++m.choices;copied(sizeof(uint64_t));
 }
 return true;
}
bool native_grammar_profile_bank::state::family(const graph& candidate,const native_grammar_patch_group_plan& group,
 buffer<bank_option>& output,memory_budget& scratch,error& e,ogi::stop_token token) noexcept {
 buffer<uint64_t> members{scratch,true};bool stable=true;
 for(uint64_t k=0;k<group.outgoing_count;++k){if(!take(1,e,token))return false;
  const auto edge_id=candidate.outgoing[group.outgoing_begin+k];const auto& edge=candidate.edges[edge_id];
  if(edge.clade!=group.clade||edge.child>=frontiers.size()||!frontiers[size_t(edge.child)].complete)
   return problem(e,edge_id,"grammar profile bank actual child family is incomplete");
  stable=stable&&edge.child<current_nodes;bool found=false;
  for(const auto id:members){if(!take(1,e,token))return false;if(id==edge.child){found=true;break;}}
  if(!found&&!members.push(edge.child,e))return memory(e);
 }
 uint64_t cached=no;
 if(stable)for(size_t f=0;f<families.size();++f){if(!take(1,e,token))return false;const auto record=families[f];
  if(!record.valid||record.member_count!=members.size())continue;bool equal=true;
  for(const auto node:members){bool found=false;for(uint64_t j=0;j<record.member_count;++j){if(!take(1,e,token))return false;
    if(family_members[size_t(record.members+j)]==node){found=true;break;}}
   if(!found){equal=false;break;}}
  if(equal){cached=f;break;}
 }
 const auto begin=output.size();
 if(cached!=no){++m.family_hits;const auto record=families[size_t(cached)];
  for(uint64_t i=0;i<record.option_count;++i){const auto row=family_options[size_t(record.options+i)];const auto child=rows[size_t(row)].node;
   uint64_t attachment=no;
   for(uint64_t k=0;k<group.outgoing_count;++k){if(!take(1,e,token))return false;
    const auto id=candidate.outgoing[group.outgoing_begin+k];if(candidate.edges[id].child==child){attachment=id;break;}}
   if(attachment==no)return problem(e,child,"grammar profile bank family cache attachment is absent");
   if(!output.push({attachment,row},e))return memory(e);copied(sizeof(bank_option));
  }
  return true;
 }
 for(uint64_t k=0;k<group.outgoing_count;++k){if(!take(1,e,token))return false;
  const auto edge=candidate.outgoing[group.outgoing_begin+k];const auto child=candidate.edges[edge].child;const auto f=frontiers[size_t(child)];
  for(uint64_t r=0;r<f.count;++r){const auto row=f.begin+r;bool found=false;
   for(size_t j=begin;j<output.size();++j){if(!take(1,e,token))return false;const auto old=output[j].row;bool equal=true;
    for(size_t p=0;p<patterns.size();++p){if(!take(1,e,token))return false;
     if(masks[size_t(rows[size_t(old)].masks)+p]!=masks[size_t(rows[size_t(row)].masks)+p]){equal=false;break;}}
    if(equal){found=true;if(rows[size_t(row)].baseline<rows[size_t(old)].baseline)output[j]={edge,row};break;}
   }
   if(!found){if(!take(1,e,token))return false;if(!output.push({edge,row},e))return memory(e);copied(sizeof(bank_option));}
  }
 }
 if(output.size()==begin)return problem(e,group.clade,"grammar profile bank actual family has no profiles");
 if(stable){uint64_t needed{},members_end{},options_end{};
  if(!checked_add(members.size(),output.size()-begin,needed)||!checked_add(needed,1,needed)||
     needed>limits.max_choices-m.choices){m.stop=native_grammar_profile_bank_stop::state_limit;return false;}
  if(!checked_add(family_members.size(),members.size(),members_end)||members_end>__SIZE_MAX__||
     !checked_add(family_options.size(),output.size()-begin,options_end)||options_end>__SIZE_MAX__)
   return problem(e,group.clade,"grammar profile bank family cache extent overflows");
  if(!take(needed,e,token))return false;
  if(!grow(family_members,size_t(members_end),e)||!grow(family_options,size_t(options_end),e)||!grow(families,families.size()+1,e))return memory(e);
  const bank_family record{family_members.size(),members.size(),family_options.size(),output.size()-begin};
  for(const auto node:members)if(!family_members.push(node,e))return memory(e);
  for(size_t j=begin;j<output.size();++j)if(!family_options.push(output[j].row,e))return memory(e);
  if(!families.push(record,e))return memory(e);m.choices+=needed;++m.cached_families;m.family_profile_rows+=record.option_count;
  copied(members.size()*sizeof(uint64_t)+record.option_count*sizeof(uint64_t)+sizeof(record));
 }
 return true;
}

bool native_grammar_profile_bank::state::binary(uint64_t left,const uint8_t* x,uint64_t right,const uint8_t* y,
 buffer<uint8_t>& profile,uint64_t& baseline,error& e,ogi::stop_token token) noexcept {
 if(!take(1,e,token))return false;
 if(m.products==limits.max_products){m.stop=native_grammar_profile_bank_stop::product_limit;return false;}++m.products;
 if(!checked_add(left,right,baseline)||baseline==no)return problem(e,0,"grammar profile bank child baselines overflow");
 for(size_t p=0;p<patterns.size();++p){if(!take(5,e,token))return false;uint8_t joined{};uint64_t delta{};
  if(!dag_fitch_chart_unit::binary_masks(x[p],y[p],joined,delta,e))return problem(e,p,"grammar profile bank binary masks are invalid");
  if(delta&&(!checked_add(baseline,patterns[p].weight,baseline)||baseline==no))return problem(e,p,"grammar profile bank weighted join overflows");
  profile[p]=joined;
 }
 return true;
}
bool native_grammar_profile_bank::state::compose(const graph& candidate,const native_grammar_patch_node_plan& plan,
 buffer<uint8_t>& profile,memory_budget& scratch,error& e,ogi::stop_token token) noexcept {
 const auto node=plan.node;const auto& source_node=candidate.nodes[node];
 const auto& a=plan.groups[0];const auto& b=plan.groups[1];uint64_t middle{},end{};
 if(!a.outgoing_count||!b.outgoing_count||a.clade>=b.clade||a.outgoing_begin!=source_node.outgoing_begin||
    !checked_add(a.outgoing_begin,a.outgoing_count,middle)||middle!=b.outgoing_begin||
    !checked_add(a.outgoing_count,b.outgoing_count,end)||end!=source_node.outgoing_count)
  return problem(e,node,"grammar profile bank composed node is not an exact binary actual-family plan");
 buffer<bank_option> options{scratch,true};size_t split{};
 for(unsigned group=0;group<2;++group){const auto& g=plan.groups[group];
  if(!family(candidate,g,options,scratch,e,token))return false;
  if(!group)split=options.size();
 }
 if(!split||split==options.size())return problem(e,node,"grammar profile bank actual family is empty");
 auto& frontier=frontiers[size_t(node)];frontier={rows.size(),0,false};
 for(size_t i=0;i<split;++i)for(size_t j=split;j<options.size();++j){
  const auto x=rows[size_t(options[i].row)],y=rows[size_t(options[j].row)];uint64_t baseline{};
  if(!binary(x.baseline,patterns.size()?masks.data()+size_t(x.masks):nullptr,
    y.baseline,patterns.size()?masks.data()+size_t(y.masks):nullptr,profile,baseline,e,token))return false;
  const bank_choice selected[2]{{options[i].edge,options[i].row},{options[j].edge,options[j].row}};
  if(!retain(node,baseline,profile,selected,2,no,e,token))return false;
 }
 frontier.complete=true;++m.composed_nodes;m.composition_rows+=frontier.count;return true;
}
bool native_grammar_profile_bank::state::trial_family(const native_grammar_patch_trial_ref& ref,uint64_t before,
 buffer<bank_trial_ref>& output,memory_budget& scratch,error& e,ogi::stop_token token) noexcept {
 if(!take(1,e,token))return false;
 if(ref.kind==native_grammar_patch_trial_ref_kind::whole_family||ref.kind==native_grammar_patch_trial_ref_kind::whole_family_union){
  buffer<bank_option> actual{scratch,true};if(!family(*current,ref.group,actual,scratch,e,token))return false;
  if(ref.kind==native_grammar_patch_trial_ref_kind::whole_family_union&&
    !family(*current,ref.union_group,actual,scratch,e,token))return false;
  const auto begin=output.size();
  for(const auto option:actual){if(!take(1,e,token))return false;bool found=false;
   // Quotient the full union by exact complete masks, never by a score/hash.
   for(size_t i=begin;ref.kind==native_grammar_patch_trial_ref_kind::whole_family_union&&i<output.size();++i){if(!take(1,e,token))return false;const auto old=output[i].row;bool same=true;
    for(size_t p=0;p<patterns.size();++p){if(!take(1,e,token))return false;
     if(masks[size_t(rows[size_t(old)].masks)+p]!=masks[size_t(rows[size_t(option.row)].masks)+p]){same=false;break;}}
    if(same){found=true;if(rows[size_t(option.row)].baseline<rows[size_t(old)].baseline){output[i]={option.row,false};copied(sizeof(bank_trial_ref));}break;}
   }
   if(!found){if(!output.push({option.row,false},e))return memory(e);copied(sizeof(bank_trial_ref));}
  }
  return true;
 }
 bank_trial_frontier frontier{};
 if(ref.kind==native_grammar_patch_trial_ref_kind::existing_node){
  if(ref.node>=current_nodes)return problem(e,ref.node,"grammar profile bank trial actual child is outside current Source");
  frontier={frontiers[size_t(ref.node)],true};
 }else if(ref.kind==native_grammar_patch_trial_ref_kind::prior_join){
  if(ref.join>=before)return problem(e,ref.join,"grammar profile bank trial child is not an earlier typed join");
  frontier=trial_frontiers[ref.join];
 }else return problem(e,before,"grammar profile bank trial child kind is invalid");
 if(!frontier.range.complete||!frontier.range.count)return problem(e,before,"grammar profile bank trial child frontier is incomplete");
 for(uint64_t r=0;r<frontier.range.count;++r){if(!take(1,e,token))return false;
  if(!output.push({frontier.range.begin+r,!frontier.actual},e))return memory(e);copied(sizeof(bank_trial_ref));}
 return true;
}
bool native_grammar_profile_bank::state::retain_trial(uint64_t join,uint64_t baseline,const buffer<uint8_t>& profile,
 error& e,ogi::stop_token token) noexcept {
 auto& f=trial_frontiers[join].range;uint64_t found=no;
 for(uint64_t r=0;r<f.count;++r){if(!take(1,e,token))return false;const auto id=f.begin+r;bool same=true;
  for(size_t p=0;p<profile.size();++p){if(!take(1,e,token))return false;
   if(trial_masks[size_t(trial_rows[size_t(id)].masks)+p]!=profile[p]){same=false;break;}}
  if(same){found=id;++m.deduplicated;if(baseline>=trial_rows[size_t(id)].baseline)return true;break;}
 }
 if(m.states==limits.max_states||2>limits.max_choices-m.choices){m.stop=native_grammar_profile_bank_stop::state_limit;return false;}
 uint64_t end{};if(!checked_add(trial_masks.size(),found==no?profile.size():0,end)||end>__SIZE_MAX__)
  return problem(e,join,"grammar profile bank numeric trial extent overflows");
 if(!take(profile.size()+3,e,token))return false;
 if(!grow(trial_masks,size_t(end),e)||(found==no&&!grow(trial_rows,trial_rows.size()+1,e)))return memory(e);
 if(found==no){const auto begin=trial_masks.size();
  for(const auto mask:profile)if(!trial_masks.push(mask,e))return memory(e);
  if(!trial_rows.push({baseline,begin},e))return memory(e);++f.count;copied(profile.size()+sizeof(bank_trial_row));
 }else{trial_rows[size_t(found)].baseline=baseline;copied(sizeof(uint64_t));}
 ++m.states;m.choices+=2;return true;
}

native_grammar_profile_bank::~native_grammar_profile_bank(){reset();}
void native_grammar_profile_bank::reset() noexcept {
 if(state_){state_->~state();memory_->deallocate(state_);}state_=nullptr;memory_=nullptr;
}
bool native_grammar_profile_bank::initialize(const graph& base,const graph& observations,const dag_fitch_chart& chart,
 native_grammar_port port,memory_budget& owner,memory_budget& scratch,native_grammar_profile_bank_limits limits,
 native_grammar_profile_bank_report& out,error& e,ogi::stop_token token) noexcept {
 e={};
 if(state_||&owner==&scratch||&owner==base.memory||&owner==observations.memory||&scratch==base.memory||&scratch==observations.memory||
  chart.is_owner_provider(owner)||chart.is_owner_provider(scratch)||!finite(owner.limit())||!finite(scratch.limit())||
  !finite(limits.max_nodes)||!finite(limits.max_edges)||!finite(limits.max_patterns)||!finite(limits.max_work)||
  !finite(limits.max_products)||!finite(limits.max_states)||!finite(limits.max_choices))
  return fail(e,errc::invalid_graph,0,"grammar profile bank needs fresh distinct finite ownership/caps");
 out={};out.attempted=true;dag_fitch_chart_metrics frame{};
 if(!base.finalized||!observations.finalized||port.parent>=base.nodes.size()||port.parent==base.root||
  base.nodes[port.parent].kind!=node_kind::inner||!chart.incarnation()||!chart.is_pattern_basis_for(base,observations)||
  !chart.inspect(frame,e)||!frame.initialized||!frame.completed||!frame.optimal||!frame.pattern_descriptors_ready||
  frame.profile_basis||frame.objective!=dag_fitch_chart_objective::reference_ua||frame.extension.pending||
  frame.nodes!=base.nodes.size()||frame.edges!=base.edges.size()||frame.sites!=base.reference_sequence.size||
  frame.sites!=observations.reference_sequence.size||frame.patterns>limits.max_patterns||frame.patterns>__SIZE_MAX__||
  base.nodes.size()>limits.max_nodes||base.edges.size()>limits.max_edges||base.nodes.size()>__SIZE_MAX__){
  out.stop=native_grammar_profile_bank_stop::unsupported;return fail(e,errc::unsupported,0,"grammar profile bank requires a completed ordinary full-basis Base and proper actual port");}
 const auto began=clock_ns(),oc=owner.tracked_copy_bytes(),sc=scratch.tracked_copy_bytes();
 auto* allocation=owner.allocate(sizeof(state),e);if(!allocation){out.stop=native_grammar_profile_bank_stop::memory_limit;return false;}
 memory_=&owner;state_=::new(allocation) state{base,observations,chart,port,owner,limits};auto& s=*state_;
 s.frame=frame;s.epoch=chart.incarnation();s.allowance(no);s.m.patterns=frame.patterns;s.m.original_columns=frame.sites;
 const bool okay=[&]() noexcept {
  uint64_t work{};if(!checked_mul(base.nodes.size(),2,work)||!checked_add(work,frame.patterns,work))return s.problem(e,0,"grammar profile bank preparation overflows");
  if(!s.take(work,e,token))return false;
  if(!s.patterns.resize(size_t(frame.patterns),e)||!s.unsafe.resize(size_t(base.nodes.size()),e)||!s.frontiers.resize(size_t(base.nodes.size()),e))return s.memory(e);
  size_t count{};if(!chart.copy_patterns(0,s.patterns.data(),s.patterns.size(),count,e)||count!=s.patterns.size())return s.problem(e,0,"grammar profile bank pattern copy failed");
  uint64_t bytes{};if(checked_mul(count,sizeof(dag_fitch_chart_pattern_descriptor),bytes))s.copied(bytes);else s.m.copy_bytes=no;
  uint64_t weight{};for(size_t p=0;p<count;++p){const auto& d=s.patterns[p];
   if(d.pattern!=p||!d.weight||!d.representative_site||d.representative_site>frame.sites||d.reference>3||!checked_add(weight,d.weight,weight))
    return s.problem(e,p,"grammar profile bank original descriptors differ");}
  if(weight!=frame.sites)return s.problem(e,weight,"grammar profile bank original pattern weights are incomplete");
  bool found=false;const auto& parent=base.nodes[port.parent];
  for(uint64_t i=0;i<parent.outgoing_count;++i){if(!s.take(1,e,token))return false;
   if(base.edges[base.outgoing[parent.outgoing_begin+i]].clade==port.clade)found=true;}
  if(!found)return s.problem(e,port.clade,"grammar profile bank port has no actual child group",native_grammar_profile_bank_stop::unsupported);
  for(uint64_t at=base.topological.size();at;){const auto node=base.topological[--at];bool unsafe=node==port.parent;
   const auto& source_node=base.nodes[node];for(uint64_t i=0;i<source_node.outgoing_count;++i){if(!s.take(1,e,token))return false;
    unsafe=unsafe||s.unsafe[size_t(base.edges[base.outgoing[source_node.outgoing_begin+i]].child)];}
   s.unsafe[size_t(node)]=uint8_t(unsafe);
  }
  s.m.initialized=true;return true;
 }();
 s.m.preparation_work=s.m.work;s.m.total_ns=clock_ns()-began;s.m.scratch_current_bytes=scratch.current();s.m.scratch_peak_bytes=scratch.peak();
 const auto oa=owner.tracked_copy_bytes(),sa=scratch.tracked_copy_bytes();
 if(oc==no||sc==no||oa==no||sa==no||oa<oc||sa<sc||!checked_add(s.m.copy_bytes,oa-oc,s.m.copy_bytes)||!checked_add(s.m.copy_bytes,sa-sc,s.m.copy_bytes))s.m.copy_bytes=no;
 s.snapshot(out);if(!okay&&soft(s.m.stop)){e={};return true;}return okay;
}
bool native_grammar_profile_bank::prepare_trial(const graph& current,const native_grammar_patch_preparation& preparation,
 memory_budget& scratch,native_grammar_profile_bank_report& out,error& e,ogi::stop_token token,uint64_t max_call_work) noexcept {
 e={};if(!state_)return fail(e,errc::invalid_graph,0,"grammar profile bank is unavailable");
 if(!state_->live(e))return false;auto& s=*state_;const auto view=preparation.trial_view();
 if(s.pending||s.trial_active||s.m.stop!=native_grammar_profile_bank_stop::none||&current!=s.current||
  current.nodes.size()!=s.current_nodes||current.edges.size()!=s.current_edges||!current.finalized||
  memory_==current.memory||memory_==preparation.memory()||&scratch==memory_||&scratch==current.memory||
  &scratch==s.base->memory||&scratch==s.observations->memory||&scratch==preparation.memory()||
  s.chart->is_owner_provider(scratch)||!finite(scratch.limit())||
  !preparation.is_trial_for(current,view.revision)||!view.complete||view.preparation!=&preparation||view.base!=s.base||
  view.current!=&current||view.current_memory!=current.memory||view.current_nodes!=s.current_nodes||view.current_edges!=s.current_edges||
  view.parent!=s.port.parent||view.clade!=s.port.clade||!view.revision||!view.join_count||
  view.join_count>sizeof(view.joins)/sizeof(view.joins[0])||view.join_count>sizeof(s.trial_frontiers)/sizeof(s.trial_frontiers[0]))
  return fail(e,errc::invalid_graph,0,"grammar profile bank trial needs its exact checked current lease and independent scratch");
 if(s.m.attempts==no||s.m.trial_attempts==no)return fail(e,errc::overflow,0,"grammar profile bank trial attempt count overflows");
 ++s.m.attempts;++s.m.trial_attempts;s.trial_active=true;s.trial_preparation=&preparation;s.trial_view=view;s.m.trial_complete=false;
 for(auto& frontier:s.trial_frontiers)frontier={};
 s.allowance(max_call_work);const auto began=clock_ns(),before=s.m.work,states=s.m.states,products=s.m.products,choices=s.m.choices;
 const auto oc=memory_->tracked_copy_bytes(),sc=scratch.tracked_copy_bytes();uint64_t composition{};
 const bool okay=[&]() noexcept {
  if(!s.take(1,e,token))return false;
  buffer<dag_fitch_chart_profile_cell> cells{scratch,true};buffer<uint8_t> profile{scratch,true};
  if(!s.take(s.patterns.size(),e,token))return false;
  if(!cells.resize(s.patterns.size(),e)||!profile.resize(s.patterns.size(),e))return s.memory(e);
  // Only real immutable current nodes enter the durable cache. Numeric join
  // rows below have separate storage and never acquire actual Source IDs.
  const bool enlarging=view.root_action==native_grammar_patch_root_action::family_union;
  if(enlarging&&(view.request.kind!=native_grammar_patch_kind::donor_join||view.join_count!=1||!view.changed))
   return s.problem(e,0,"grammar profile bank trial union is not one changed donor root");
  for(uint64_t i=0;i<view.join_count;++i){const auto& join=view.joins[i];if(!s.take(1,e,token))return false;
   if(join.anchor>=s.current_nodes||join.genome_origin>=s.base_nodes||
    (join.reused?join.node>=s.current_nodes:join.node!=no)||join.enlarged!=enlarging||
    (join.enlarged&&!join.reused))return s.problem(e,i,"grammar profile bank trial connector role is invalid");
   if(join.reused&&!join.enlarged){if(!s.import(join.node,cells,profile,e,token))return false;continue;}
   for(unsigned g=0;g<2;++g){const auto& ref=join.children[g];if(!s.take(1,e,token))return false;
    if(join.enlarged){const auto& old=join.groups[g];
     if(ref.kind!=native_grammar_patch_trial_ref_kind::whole_family_union||ref.join!=no||ref.node!=join.node||
       ref.group.clade!=old.clade||ref.group.outgoing_begin!=old.outgoing_begin||ref.group.outgoing_count!=old.outgoing_count)
      return s.problem(e,i,"grammar profile bank trial union does not retain the complete old root family");
    }else if(ref.kind==native_grammar_patch_trial_ref_kind::whole_family_union)
     return s.problem(e,i,"grammar profile bank trial union is outside the enlarged root");
    if(ref.kind==native_grammar_patch_trial_ref_kind::prior_join){
     if(ref.join>=i||ref.node!=no)return s.problem(e,i,"grammar profile bank trial reference is not an earlier symbolic join");
    }else if(ref.kind==native_grammar_patch_trial_ref_kind::existing_node){
     if(ref.join!=no||ref.node>=s.current_nodes)return s.problem(e,i,"grammar profile bank trial actual child role is invalid");
     if(!s.import(ref.node,cells,profile,e,token))return false;
    }else if(ref.kind==native_grammar_patch_trial_ref_kind::whole_family||ref.kind==native_grammar_patch_trial_ref_kind::whole_family_union){
     if(ref.join!=no)return s.problem(e,i,"grammar profile bank trial family has a symbolic join");
     if(!s.import_family(ref.node,ref.group,cells,profile,e,token))return false;
     if(ref.kind==native_grammar_patch_trial_ref_kind::whole_family_union&&
       !s.import_family(ref.union_node,ref.union_group,cells,profile,e,token))return false;
    }else return s.problem(e,i,"grammar profile bank trial reference kind is invalid");
   }
  }
  const auto join_before=s.m.work;bool joined=true;
  for(uint64_t i=0;i<view.join_count;++i){const auto& join=view.joins[i];auto& frontier=s.trial_frontiers[i];
   if(join.reused&&!join.enlarged){frontier={s.frontiers[size_t(join.node)],true};continue;}
   frontier.range.begin=s.trial_rows.size();buffer<bank_trial_ref> options{scratch,true};size_t split{};
   for(unsigned g=0;g<2;++g){if(!s.trial_family(join.children[g],i,options,scratch,e,token)){joined=false;break;}if(!g)split=options.size();}
   if(!joined)break;
   if(!split||split==options.size()){joined=s.problem(e,i,"grammar profile bank numeric trial family is empty");break;}
   for(size_t left=0;left<split&&joined;++left)for(size_t right=split;right<options.size();++right){
    const auto x=s.numeric(options[left]),y=s.numeric(options[right]);uint64_t baseline{};
    if(!s.binary(x.baseline,s.profile(options[left]),y.baseline,s.profile(options[right]),profile,baseline,e,token)||
      !s.retain_trial(i,baseline,profile,e,token)){joined=false;break;}
   }
   if(!joined)break;frontier.range.complete=true;++s.m.trial_composed_nodes;
  }
  composition=s.m.work-join_before;if(!joined||!s.take(0,e,token))return false;
  s.m.trial_complete=s.trial_frontiers[view.join_count-1].range.complete;
  return s.m.trial_complete||s.problem(e,0,"grammar profile bank numeric trial root is incomplete");
 }();
 const auto delta=s.m.work-before;s.m.trial_work+=delta;s.m.trial_states+=s.m.states-states;
 s.m.trial_products+=s.m.products-products;s.m.trial_choices+=s.m.choices-choices;
 s.m.composition_work+=composition;s.m.preparation_work+=delta-composition;s.m.total_ns+=clock_ns()-began;
 s.m.scratch_current_bytes=scratch.current();s.m.scratch_peak_bytes=scratch.peak();
 const auto oa=memory_->tracked_copy_bytes(),sa=scratch.tracked_copy_bytes();
 if(oc==no||sc==no||oa==no||sa==no||oa<oc||sa<sc||!checked_add(s.m.copy_bytes,oa-oc,s.m.copy_bytes)||!checked_add(s.m.copy_bytes,sa-sc,s.m.copy_bytes))s.m.copy_bytes=no;
 s.snapshot(out);if(!okay&&soft(s.m.stop)){e={};return true;}return okay;
}
void native_grammar_profile_bank::discard_trial() noexcept {
 if(!state_||!state_->trial_active)return;auto& s=*state_;s.trial_rows.clear();s.trial_masks.clear();
 for(auto& frontier:s.trial_frontiers)frontier={};
 s.trial_active=false;s.trial_preparation=nullptr;s.trial_view={};s.m.trial_complete=false;++s.m.trial_discards;
}
bool native_grammar_profile_bank::inspect_trial_row(uint64_t ordinal,native_grammar_profile_bank_trial_row& out,error& e) const noexcept {
 if(!state_)return fail(e,errc::invalid_graph,0,"grammar profile bank is unavailable");
 if(!state_->trial_live(e))return false;const auto& s=*state_;const auto f=s.trial_frontiers[s.trial_view.join_count-1];
 if(ordinal>=f.range.count)return fail(e,errc::invalid_graph,ordinal,"grammar profile bank numeric trial row is unavailable");
 out={ordinal,s.numeric({f.range.begin+ordinal,!f.actual}).baseline};e={};return true;
}
bool native_grammar_profile_bank::copy_trial_profile(uint64_t ordinal,uint64_t first,dag_fitch_chart_profile_cell* cells,
 size_t capacity,size_t& copied,error& e) const noexcept {
 if(!state_)return fail(e,errc::invalid_graph,0,"grammar profile bank is unavailable");
 if(!state_->trial_live(e))return false;const auto& s=*state_;const auto f=s.trial_frontiers[s.trial_view.join_count-1];
 if(ordinal>=f.range.count||first>s.patterns.size()||(!cells&&capacity))return fail(e,errc::invalid_graph,ordinal,"grammar profile bank numeric trial profile page is unavailable");
 const bank_trial_ref ref{f.range.begin+ordinal,!f.actual};const auto* masks=s.profile(ref);
 const auto remain=s.patterns.size()-size_t(first),count=remain<capacity?remain:capacity;
 for(size_t i=0;i<count;++i){const auto p=size_t(first)+i;const auto& d=s.patterns[p];cells[i]={p,d.representative_site,d.weight,d.reference,masks[p]};}
 copied=count;e={};return true;
}
bool native_grammar_profile_bank::prepare_pending(const graph& current,const graph& candidate,
 const native_grammar_patch_preparation& preparation,memory_budget& scratch,
 native_grammar_profile_bank_report& out,error& e,ogi::stop_token token,uint64_t max_call_work) noexcept {
 e={};
 if(!state_)return fail(e,errc::invalid_graph,0,"grammar profile bank is unavailable");
 if(!state_->live(e))return false;
 auto& s=*state_;const auto view=preparation.pending_view();
 if(s.pending||s.trial_active||s.m.stop!=native_grammar_profile_bank_stop::none||&current!=s.current||current.nodes.size()!=s.current_nodes||current.edges.size()!=s.current_edges||
  memory_==current.memory||memory_==candidate.memory||
  &scratch==memory_||&scratch==current.memory||&scratch==candidate.memory||&scratch==s.base->memory||&scratch==s.observations->memory||
  s.chart->is_owner_provider(scratch)||memory_==preparation.memory()||&scratch==preparation.memory()||!finite(scratch.limit())||
  !preparation.is_pending_for(current,candidate,view.revision)||!view.complete||view.base!=s.base||view.parent!=s.port.parent||view.clade!=s.port.clade||
  view.previous_nodes!=s.current_nodes||view.previous_edges!=s.current_edges||!view.node_count||
  view.node_count>sizeof(view.nodes)/sizeof(view.nodes[0])||
  candidate.nodes.size()<s.current_nodes||candidate.edges.size()<s.current_edges||candidate.nodes.size()>s.limits.max_nodes||
  candidate.edges.size()>s.limits.max_edges||candidate.nodes.size()>__SIZE_MAX__||view.root>=candidate.nodes.size()||!candidate.finalized)
  return fail(e,errc::invalid_graph,0,"grammar profile bank pending Source/receipt/provider frame is unsupported or stale");
 if(s.m.attempts==no)return fail(e,errc::overflow,0,"grammar profile bank attempt count overflows");
 ++s.m.attempts;s.pending=&candidate;s.preparation=&preparation;s.view=view;s.checkpoint=false;s.m.complete=false;
 s.replacement_node=no;s.replacement_before={};s.replacement_staged=false;s.family_invalidations.clear();
 s.allowance(max_call_work);const auto began=clock_ns(),before=s.m.work,oc=memory_->tracked_copy_bytes(),sc=scratch.tracked_copy_bytes();
 uint64_t composition{};
 const bool okay=[&]() noexcept {
  if(!s.take(1,e,token))return false;
  if(!grow(s.frontiers,size_t(candidate.nodes.size()),e)||!s.frontiers.resize(size_t(candidate.nodes.size()),e))return s.memory(e);
  for(uint64_t id=s.current_nodes;id<candidate.nodes.size();++id){unsigned matched{};
   for(uint64_t i=0;i<view.node_count;++i)matched+=view.nodes[i].appended&&view.nodes[i].node==id;
   if(matched!=1)return s.problem(e,id,"grammar profile bank pending new-node range is not exactly its checked plan");}
  buffer<dag_fitch_chart_profile_cell> cells{scratch,true};buffer<uint8_t> profile{scratch,true};
  if(!s.take(s.patterns.size(),e,token))return false;
  if(!cells.resize(s.patterns.size(),e)||!profile.resize(s.patterns.size(),e))return s.memory(e);
  // Import all Base capsules before the speculative row checkpoint. Their
  // complete frontiers survive discards. An enlarged root starts a separate
  // range; no historical row or retained witness is overwritten.
  const bool enlarging=view.root_action==native_grammar_patch_root_action::family_union;
  if(enlarging&&(view.node_count!=1||view.root>=s.current_nodes||!view.changed||!view.reused_root))
   return s.problem(e,view.root,"grammar profile bank pending union is not one changed existing root");
  for(uint64_t i=0;i<view.node_count;++i){const auto& plan=view.nodes[i];
   if(!s.take(1,e,token))return false;
   if(plan.node>=candidate.nodes.size()||plan.node==s.port.parent||plan.appended!=(plan.node>=s.current_nodes)||
     plan.enlarged!=(enlarging&&plan.node==view.root)||(enlarging&&plan.node!=view.root)||(plan.enlarged&&plan.appended))
    return s.problem(e,plan.node,"grammar profile bank pending node role differs from its actual prefix");
   if(!plan.appended){if(!s.import(plan.node,cells,profile,e,token))return false;if(!plan.enlarged)continue;}
   for(unsigned g=0;g<2;++g){const auto& group=plan.groups[g];
    if(!group.outgoing_count||group.outgoing_begin>candidate.outgoing.size()||group.outgoing_count>candidate.outgoing.size()-group.outgoing_begin)
     return s.problem(e,plan.node,"grammar profile bank actual family range is invalid");
    for(uint64_t k=0;k<group.outgoing_count;++k){if(!s.take(1,e,token))return false;
     const auto edge=candidate.outgoing[group.outgoing_begin+k];
     if(edge>=candidate.edges.size()||candidate.edges[edge].parent!=plan.node||candidate.edges[edge].clade!=group.clade)
      return s.problem(e,plan.node,"grammar profile bank actual family is not checked candidate adjacency");
     const auto child=candidate.edges[edge].child;
     if(child<s.current_nodes&&!s.import(child,cells,profile,e,token))return false;
    }
   }
  }
  if(view.root<s.current_nodes&&!s.import(view.root,cells,profile,e,token))return false;
  if(enlarging&&!s.stage_invalidations(view.root,e,token))return false;
  s.checkpoint_rows=s.rows.size();s.checkpoint_masks=s.masks.size();s.checkpoint_choices=s.choices.size();s.checkpoint=true;
  if(enlarging){s.replacement_node=view.root;s.replacement_before=s.frontiers[size_t(view.root)];s.replacement_staged=true;}
  const auto join_before=s.m.work;
  bool joined=true;
  for(uint64_t i=0;i<view.node_count;++i)if((view.nodes[i].appended||view.nodes[i].enlarged)&&
    !s.compose(candidate,view.nodes[i],profile,scratch,e,token)){joined=false;break;}
  composition=s.m.work-join_before;
  if(!joined)return false;
  s.m.complete=s.frontiers[size_t(view.root)].complete;
  return s.m.complete||s.problem(e,view.root,"grammar profile bank actual root frontier is unavailable");
 }();
 s.m.composition_work+=composition;s.m.preparation_work+=s.m.work-before-composition;
 s.m.total_ns+=clock_ns()-began;s.m.scratch_current_bytes=scratch.current();s.m.scratch_peak_bytes=scratch.peak();
 const auto oa=memory_->tracked_copy_bytes(),sa=scratch.tracked_copy_bytes();
 if(oc==no||sc==no||oa==no||sa==no||oa<oc||sa<sc||!checked_add(s.m.copy_bytes,oa-oc,s.m.copy_bytes)||!checked_add(s.m.copy_bytes,sa-sc,s.m.copy_bytes))s.m.copy_bytes=no;
 s.snapshot(out);if(!okay&&soft(s.m.stop)){e={};return true;}return okay;
}
bool native_grammar_profile_bank::accept_pending(const graph& candidate,error& e) noexcept {
 if(!state_)return fail(e,errc::invalid_graph,0,"grammar profile bank is unavailable");
 if(!state_->live(e))return false;auto& s=*state_;
 if(!s.pending||s.pending!=&candidate||!s.m.complete||!s.preparation||s.preparation->revision()!=s.view.revision||
    !s.preparation->is_for(candidate)||
    s.replacement_staged!=(s.view.root_action==native_grammar_patch_root_action::family_union))return fail(e,errc::invalid_graph,0,"grammar profile bank acceptance needs the exact structurally adopted complete candidate");
 // These exact cache indices and commit writes were admitted before pricing.
 // Invalidation changes no old rows or paid capacity, only future lookup use.
 for(const auto id:s.family_invalidations)s.families[size_t(id)].valid=false;
 s.family_invalidations.clear();s.replacement_node=no;s.replacement_before={};s.replacement_staged=false;
 s.current=&candidate;s.current_nodes=candidate.nodes.size();s.current_edges=candidate.edges.size();
 s.pending=nullptr;s.preparation=nullptr;s.checkpoint=false;s.view={};s.m.complete=false;++s.m.adoptions;e={};return true;
}
void native_grammar_profile_bank::discard_pending() noexcept {
 if(!state_||!state_->pending)return;auto& s=*state_;error ignored{};
 if(s.replacement_staged)s.frontiers[size_t(s.replacement_node)]=s.replacement_before;
 s.family_invalidations.clear();s.replacement_node=no;s.replacement_before={};s.replacement_staged=false;
 if(s.checkpoint){s.rows.resize(size_t(s.checkpoint_rows),ignored);s.masks.resize(size_t(s.checkpoint_masks),ignored);s.choices.resize(size_t(s.checkpoint_choices),ignored);}
 s.frontiers.resize(size_t(s.current_nodes),ignored);s.pending=nullptr;s.preparation=nullptr;s.checkpoint=false;s.view={};s.m.complete=false;++s.m.discards;
}
bool native_grammar_profile_bank::inspect(native_grammar_profile_bank_report& out,error& e) const noexcept {
 if(!state_)return fail(e,errc::invalid_graph,0,"grammar profile bank is unavailable");
 if(state_->m.initialized&&(!state_->live(e)||(state_->pending&&!state_->pending_live(e))||(state_->trial_active&&!state_->trial_live(e))))return false;
 state_->snapshot(out);e={};return true;
}
bool native_grammar_profile_bank::inspect_pending_row(uint64_t ordinal,native_grammar_profile_bank_row& out,error& e) const noexcept {
 if(!state_)return fail(e,errc::invalid_graph,0,"grammar profile bank is unavailable");
 if(!state_->pending_live(e))return false;const auto& s=*state_;
 if(s.view.root>=s.frontiers.size())return fail(e,errc::invalid_graph,ordinal,"grammar profile bank pending root has not been prepared");
 const auto f=s.frontiers[size_t(s.view.root)];
 if(ordinal>=f.count)return fail(e,errc::invalid_graph,ordinal,"grammar profile bank pending row is unavailable");
 const auto id=f.begin+ordinal;const auto& row=s.rows[size_t(id)];out={ordinal,id,row.baseline,row.count};e={};return true;
}
bool native_grammar_profile_bank::copy_pending_profile(uint64_t ordinal,uint64_t first,dag_fitch_chart_profile_cell* cells,
 size_t capacity,size_t& copied,error& e) const noexcept {
 if(!state_)return fail(e,errc::invalid_graph,0,"grammar profile bank is unavailable");
 if(!state_->pending_live(e))return false;const auto& s=*state_;
 if(s.view.root>=s.frontiers.size())return fail(e,errc::invalid_graph,ordinal,"grammar profile bank pending root has not been prepared");
 const auto f=s.frontiers[size_t(s.view.root)];
 if(ordinal>=f.count||first>s.patterns.size()||(!cells&&capacity))return fail(e,errc::invalid_graph,ordinal,"grammar profile bank pending profile page is unavailable");
 const auto& row=s.rows[size_t(f.begin+ordinal)];const auto remain=s.patterns.size()-size_t(first);const auto count=remain<capacity?remain:capacity;
 for(size_t i=0;i<count;++i){const auto p=size_t(first)+i;const auto& d=s.patterns[p];cells[i]={p,d.representative_site,d.weight,d.reference,s.masks[size_t(row.masks)+p]};}
 copied=count;e={};return true;
}
bool native_grammar_profile_bank::copy_pending_edges(uint64_t ordinal,memory_budget& output_owner,memory_budget& scratch,
 buffer<uint64_t>& output,native_grammar_profile_bank_witness_report& report,error& e,
 ogi::stop_token token,uint64_t max_call_work) noexcept {
 e={};report={};
 if(!state_)return fail(e,errc::invalid_graph,0,"grammar profile bank is unavailable");
 auto& s=*state_;if(!s.pending_live(e)){report.stop=native_grammar_profile_bank_stop::stale;return false;}
 if(s.view.root>=s.frontiers.size())return fail(e,errc::invalid_graph,ordinal,"grammar profile bank pending root has not been prepared");
 const auto f=s.frontiers[size_t(s.view.root)];
 if(ordinal>=f.count||output.size()||output.capacity()||!finite(output_owner.limit())||!finite(scratch.limit())||
  &output_owner==&scratch||&output_owner==memory_||&scratch==memory_||
  &output_owner==s.base->memory||&output_owner==s.observations->memory||&output_owner==s.current->memory||&output_owner==s.pending->memory||
  &scratch==s.base->memory||&scratch==s.observations->memory||&scratch==s.current->memory||&scratch==s.pending->memory||
  s.chart->is_owner_provider(output_owner)||s.chart->is_owner_provider(scratch)||
  &output_owner==s.preparation->memory()||&scratch==s.preparation->memory())
  return fail(e,errc::invalid_graph,ordinal,"grammar profile bank edge copy needs a live row and fresh distinct finite output");
 const auto began=clock_ns(),oc=output_owner.tracked_copy_bytes(),sc=scratch.tracked_copy_bytes();
 const auto allowance=max_call_work<s.limits.max_work-s.m.work?max_call_work:s.limits.max_work-s.m.work;
 const auto take=[&](uint64_t n) noexcept {
  if(token.stop_requested()){report.stop=native_grammar_profile_bank_stop::cancelled;report.cancelled=true;
   return fail(e,errc::resource_limit,report.work,"grammar profile bank edge copy cancelled");}
  if(n>allowance-report.work){report.stop=native_grammar_profile_bank_stop::work_limit;return false;}
  report.work+=n;s.m.work+=n;s.m.witness_work+=n;return true;
 };
 const bool okay=[&]() noexcept {
  buffer<uint64_t> staged{output_owner};buffer<edge_walk> stack{scratch,true};buffer<uint8_t> seen{scratch,true};
  if(!take(s.pending->nodes.size()))return false;
  if(!seen.resize(size_t(s.pending->nodes.size()),e)||!stack.push({s.view.root,f.begin+ordinal,false},e))return false;
  const auto append=[&](uint64_t edge,uint64_t parent,uint64_t child) noexcept {
   if(!take(1))return false;
   if(edge>=s.pending->edges.size()||s.pending->edges[edge].parent!=parent||s.pending->edges[edge].child!=child)
    return fail(e,errc::invalid_graph,edge,"grammar profile bank witness does not use actual candidate edges");
   if(staged.size()>=s.limits.max_edges)return fail(e,errc::resource_limit,edge,"grammar profile bank witness edge cap exhausted");
   if(!staged.push(edge,e))return false;output_owner.note_copy(sizeof(uint64_t));return true;
  };
  while(!stack.empty()){
   if(!take(1))return false;const auto item=stack[stack.size()-1];stack.pop();
   if(item.node>=seen.size()||seen[size_t(item.node)])return fail(e,errc::invalid_graph,item.node,"grammar profile bank witness repeats a physical node");
   seen[size_t(item.node)]=1;
   if(item.base){
    for(uint64_t at=0;;++at){if(!take(1))return false;dag_fitch_chart_choice_row choice{};size_t copied{};
     if(!s.chart->copy_state_choices(item.state,at,&choice,1,copied,e))return false;
     if(!copied)break;
     if(!append(choice.source_edge,item.node,choice.child_source_node)||!stack.push({choice.child_source_node,choice.child_state,true},e))return false;
    }
   }else{
    if(item.state>=s.rows.size())return fail(e,errc::invalid_graph,item.state,"grammar profile bank witness state is unavailable");
    const auto row=s.rows[size_t(item.state)];
    if(row.node!=item.node)return fail(e,errc::invalid_graph,item.node,"grammar profile bank witness state has another type");
    if(row.base_state!=no){
     // Dispatch the capsule without counting its root twice.
     seen[size_t(item.node)]=0;if(!stack.push({item.node,row.base_state,true},e))return false;
    }else for(uint64_t at=0;at<row.count;++at){if(!take(1))return false;
     const auto choice=s.choices[size_t(row.choices+at)];
     if(choice.row>=s.rows.size())return fail(e,errc::invalid_graph,choice.row,"grammar profile bank witness child is unavailable");
     const auto child=s.rows[size_t(choice.row)].node;
     if(!append(choice.edge,item.node,child)||!stack.push({child,choice.row,false},e))return false;
    }
   }
   if(stack.size()>s.pending->nodes.size())return fail(e,errc::invalid_graph,item.node,"grammar profile bank witness exceeds actual candidate nodes");
  }
  report.edges=staged.size();output=static_cast<buffer<uint64_t>&&>(staged);report.completed=true;return true;
 }();
 const auto oa=output_owner.tracked_copy_bytes(),sa=scratch.tracked_copy_bytes();
 if(oc==no||sc==no||oa==no||sa==no||oa<oc||sa<sc||!checked_add(oa-oc,sa-sc,report.copy_bytes))report.copy_bytes=no;
 s.copied(report.copy_bytes);s.m.total_ns+=clock_ns()-began;s.m.scratch_current_bytes=scratch.current();s.m.scratch_peak_bytes=scratch.peak();
 if(!okay&&report.stop==native_grammar_profile_bank_stop::none)report.stop=e.code==errc::resource_limit?
  native_grammar_profile_bank_stop::memory_limit:native_grammar_profile_bank_stop::invalid;
 return okay;
}
} // namespace ogi_phylo
