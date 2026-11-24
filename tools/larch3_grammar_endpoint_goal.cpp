#include "larch3_grammar_endpoint_experiment.hpp"
namespace grammar_endpoint {
namespace {
uint64_t wire(const shape& target,uint64_t id) noexcept {return id==none?none:uint64_t(target.source->nodes[id].source_id);}
bool proper(const shape& source,const group& p,const settings& options) noexcept {
 return p.parent!=source.source->root&&source.source->nodes[p.parent].kind==node_kind::inner&&p.leaves.count>=options.minimum&&p.leaves.count<=options.maximum&&p.leaves.count<source.leaves[source.source->root].count;
}
bool same(const cut& a,const cut& b) noexcept {return a.port.parent==b.port.parent&&a.port.clade==b.port.clade&&a.root==b.root&&a.target==b.target;}
const char* role(const goal_obligation& r,uint64_t index) noexcept {return index==0?"goal":r.carrier?"carrier":"prerequisite";}
bool record(goal_state& state,goal_obligation value,const shape& target,memory& mem,meter& w,uint64_t epoch,uint64_t& id,error& e) noexcept {
 for(size_t i=0;i<state.obligations.size();++i){if(!w.take(1,e,true))return false;if(same(value.actual,state.obligations[i].actual)){id=i;return true;}}
 id=none;if(state.used>=w.p.candidates){state.truncated=true;return true;}if(!w.take(1,e,true)||!state.obligations.push(value,e))return false;++state.used;id=state.obligations.size()-1;mem.common.metadata.note_copy(sizeof(value));
 json_row r{w.out.stream,w.out.okay,"goal_obligation"};r.u("record",id);r.u("parent_record",value.parent_record);r.s("role",role(value,id));r.u("parent",value.actual.port.parent);r.u("clade",value.actual.port.clade);r.u("anchor",value.actual.root);r.u("target",value.actual.target);r.u("target_wire_id",wire(target,value.actual.target));r.u("blocker",value.blocker);r.u("blocker_target",value.blocker_target);r.u("epoch",epoch);r.u("selection_used",state.used);return true;
}
bool select_cut(goal_state& state,uint64_t id,buffer<cut>& cuts,memory& mem,meter& w,uint64_t epoch,error& e) noexcept {
 const auto& value=state.obligations[id];for(const auto& old:cuts){if(!w.take(1,e,true))return false;if(same(old,value.actual))return true;}
 if(cuts.size()>=w.p.cuts){state.truncated=true;return true;}if(!w.take(1,e,true)||!cuts.push(value.actual,e))return false;mem.common.metadata.note_copy(sizeof(cut));w.cut_count=cuts.size();
 json_row r{w.out.stream,w.out.okay,"goal_cut"};r.u("index",cuts.size()-1);r.u("record",id);r.s("role",role(value,id));r.u("parent",value.actual.port.parent);r.u("clade",value.actual.port.clade);r.u("anchor",value.actual.root);r.u("target",value.actual.target);r.u("epoch",epoch);r.u("inventory",cuts.size());r.u("selection_used",state.used);return true;
}
bool has_geometry(const shape& source,const shape& target,uint64_t t,const buffer<uint64_t>& index,meter& w,error& e,bool& found) noexcept {
 found=false;const auto leaves=target.leaves[t];if(leaves.count<w.p.minimum||leaves.count>w.p.maximum||leaves.count>=source.leaves[source.source->root].count)return true;
 size_t low{},high=index.size();while(low<high){if(!w.take(1,e,true))return false;const auto mid=low+(high-low)/2;if(source.leaves[index[mid]].id<leaves.id)low=mid+1;else high=mid;}
 for(;low<index.size()&&source.leaves[index[low]].id==leaves.id;++low){if(!w.take(1,e,true))return false;const auto& n=source.source->nodes[index[low]];if(n.kind!=node_kind::inner)continue;
  for(uint64_t k=0;k<n.incoming_count;++k){if(!w.take(1,e,true))return false;const auto parent=source.source->edges[source.source->incoming[n.incoming_begin+k]].parent;if(parent!=source.source->root&&source.source->nodes[parent].kind==node_kind::inner){found=true;return true;}}
 }return true;
}
bool better(const goal_obligation& a,const goal_obligation& b) noexcept {
 return a.continued!=b.continued?a.continued:a.actual.port.parent!=b.actual.port.parent?a.actual.port.parent<b.actual.port.parent:a.actual.port.clade!=b.actual.port.clade?a.actual.port.clade<b.actual.port.clade:a.actual.root<b.actual.root;
}
}
bool select_goal(const shape& source,const shape& target,const membership& member,const buffer<uint64_t>& source_index,const buffer<uint64_t>& missing,universe& names,
 buffer<cut>& cuts,goal_state& state,memory& mem,meter& w,error& e) noexcept {
 if(!w.take(target.source->nodes.size(),e,true)||!state.target_rank.resize(target.source->nodes.size(),e))return false;for(uint64_t k=0;k<target.source->topological.size();++k)state.target_rank[target.source->topological[k]]=k;mem.common.metadata.note_copy(target.source->nodes.size()*sizeof(uint64_t));
 uint64_t chosen=none;
 if(w.p.focus_basis){chosen=w.focus_target;if(chosen>=target.source->nodes.size())return fail(e,errc::invalid_graph,chosen,"goal focus was not resolved");state.target=chosen;
  for(;;){bool found{};if(!has_geometry(source,target,chosen,source_index,w,e,found))return false;if(found)break;const auto& n=target.source->nodes[chosen];if(!n.incoming_count){state.unsupported=true;state.status="unsupported";report_goal(state,false,cuts,w);return fail(e,errc::unsupported,chosen,"focus has no proper placement within declared leaf limits");}chosen=target.source->edges[target.source->incoming[n.incoming_begin]].parent;}
 }else{
  for(uint64_t t=0;t<target.source->nodes.size();++t){if(!w.take(1,e,true))return false;if(target.source->nodes[t].kind!=node_kind::inner||member.targets[t])continue;const auto count=target.leaves[t].count;if(count<w.p.minimum||count>w.p.maximum||count>=target.leaves[target.source->root].count)continue;
   bool found{};if(!has_geometry(source,target,t,source_index,w,e,found))return false;if(!found)continue;
   if(chosen==none||missing[t]>missing[chosen]||(missing[t]==missing[chosen]&&(count>target.leaves[chosen].count||(count==target.leaves[chosen].count&&target.source->nodes[t].source_id<target.source->nodes[chosen].source_id))))chosen=t;
  }if(chosen==none){state.status="no_goal";return true;}state.target=chosen;
 }
 state.placement_target=chosen;buffer<goal_obligation> carriers{mem.common.metadata};const auto keep=smaller(w.p.cuts,w.p.candidates);const auto& node=target.source->nodes[chosen];const auto parent=node.incoming_count?target.source->edges[target.source->incoming[node.incoming_begin]].parent:none;
 for(const auto& p:source.groups){if(!w.take(1,e,true))return false;if(!proper(source,p,w.p)||p.leaves.id!=target.leaves[chosen].id)continue;bool contained{};if(!port_contains(*source.source,p.parent,p.clade,chosen,member,w,e,contained))return false;if(contained)continue;++state.eligible_ports;
  bool continued=false;if(parent!=none){continued=names.partition(source,p.parent,target,parent,w,e);if(e.code!=errc::none)return false;}
  for(uint64_t k=0;k<p.count;++k){if(!w.take(1,e,true))return false;const auto anchor=source.source->edges[source.source->outgoing[p.begin+k]].child;if(source.source->nodes[anchor].kind!=node_kind::inner)continue;++state.carrier_candidates;goal_obligation value{};value.actual={{p.parent,p.clade},anchor,chosen,p.leaves.count,missing[chosen]};value.carrier=true;value.continued=continued;
   bool duplicate=false;for(const auto& old:carriers){if(!w.take(1,e,true))return false;duplicate|=same(old.actual,value.actual);}if(duplicate)continue;size_t place{};while(place<carriers.size()){if(!w.take(1,e,true))return false;if(better(value,carriers[place]))break;++place;}if(place>=keep)continue;if(carriers.size()<keep){if(!w.take(1,e,true)||!carriers.push(value,e))return false;mem.common.metadata.note_copy(sizeof(value));}for(size_t j=carriers.size()-1;j>place;--j){if(!w.take(1,e,true))return false;carriers[j]=carriers[j-1];mem.common.metadata.note_copy(sizeof(value));}if(!w.take(1,e,true))return false;carriers[place]=value;mem.common.metadata.note_copy(sizeof(value));
  }
 }
 if(carriers.empty()){state.status=w.p.focus_basis?"no_pending_goal":"no_goal";return true;}state.attempted=true;state.status="partial";state.truncated=state.carrier_candidates>carriers.size();
 for(const auto& value:carriers){uint64_t id{};if(!record(state,value,target,mem,w,0,id,e))return false;if(id==none)break;}
 if(state.obligations.empty())return true;if(!select_cut(state,0,cuts,mem,w,0,e))return false;
 const auto& first=state.obligations[0];json_row r{w.out.stream,w.out.okay,"goal_seed"};r.u("target",state.target);r.u("target_wire_id",wire(target,state.target));r.u("placement_target",chosen);r.u("placement_wire_id",wire(target,chosen));r.u("parent",first.actual.port.parent);r.u("clade",first.actual.port.clade);r.u("anchor",first.actual.root);r.b("continued",first.continued);r.b("focused",bool(w.p.focus_basis));r.u("carrier_candidates",state.carrier_candidates);r.u("carriers_retained",carriers.size());r.b("truncated",state.truncated);return true;
}
bool refresh_goal(const graph& current,const shape& actual,const shape& target,const membership& member,universe& names,production_epoch& literal,
 buffer<cut>& cuts,goal_state& state,memory& mem,meter& w,uint64_t epoch,error& e) noexcept {
 if(!state.attempted||state.obligations.empty())return true;const auto primary=state.obligations[0].actual;
 if(!port_contains(current,primary.port.parent,primary.port.clade,primary.target,member,w,e,state.regional_member))return false;if(state.regional_member){state.status="represented";return true;}
 state.status="blocked";struct ready_record {uint64_t record{};bool attachment{};};buffer<ready_record> ready{mem.common.metadata};
 auto ahead=[&](const ready_record& x,const ready_record& y) noexcept {const auto& a=state.obligations[x.record].actual;const auto& b=state.obligations[y.record].actual;
  return a.leaves!=b.leaves?a.leaves<b.leaves:state.target_rank[a.target]!=state.target_rank[b.target]?state.target_rank[a.target]>state.target_rank[b.target]:x.attachment!=y.attachment?x.attachment:a.port.parent!=b.port.parent?a.port.parent<b.port.parent:a.port.clade!=b.port.clade?a.port.clade<b.port.clade:a.root!=b.root?a.root<b.root:x.record<y.record;};
 for(size_t at=0;at<state.obligations.size();++at){const auto value=state.obligations[at];bool contained{};if(!port_contains(current,value.actual.port.parent,value.actual.port.clade,value.actual.target,member,w,e,contained))return false;if(contained)continue;
  if(state.used>=w.p.candidates){state.truncated=true;state.status="capped";break;}++state.used;++state.probes;const auto before=w.total.spent;production_plan probe{mem.common.metadata};const bool planned=plan_production(current,actual,target,member,value.actual,names,literal,probe,mem,w,e);const auto cause=e;
  const char* status=planned?(probe.changed?"constructible":"represented"):cause.code==errc::resource_limit?"cap":probe.blocker_node!=none?"blocker":"unsupported";
  {json_row r{w.out.stream,w.out.okay,"goal_probe"};r.u("record",at);r.u("epoch",epoch);r.s("status",status);r.u("blocker",probe.blocker_node);r.u("blocker_target",probe.blocker_target);r.u("work",w.total.spent-before);r.u("selection_used",state.used);}
  if(planned){if(probe.changed&&at){ready_record item{at,probe.rows.empty()};size_t place{};while(place<ready.size()){if(!w.take(1,e,true))return false;if(ahead(item,ready[place]))break;++place;}if(!w.take(1,e,true)||!ready.push(item,e))return false;mem.common.metadata.note_copy(sizeof(item));for(size_t j=ready.size()-1;j>place;--j){if(!w.take(1,e,true))return false;ready[j]=ready[j-1];mem.common.metadata.note_copy(sizeof(item));}ready[place]=item;mem.common.metadata.note_copy(sizeof(item));}continue;}
  if(cause.code!=errc::unsupported&&cause.code!=errc::resource_limit)return false;e={};if(!w.take(0,e,true))return false;
  if(cause.code==errc::resource_limit){state.truncated=true;state.status="capped";continue;}if(probe.blocker_node==none){state.unsupported=true;continue;}
  const auto blocker=probe.blocker_node,t=probe.blocker_target;if(blocker>=current.nodes.size()||t>=target.source->nodes.size())return fail(e,errc::invalid_graph,blocker,"goal canonical diagnostic out of range");
  for(uint64_t k=target.offsets[t];k<target.offsets[t+1];++k){if(!w.take(1,e,true))return false;const auto& required=target.groups[k];const auto child=target.source->edges[target.source->outgoing[required.begin]].child;
   for(uint64_t a=actual.offsets[blocker];a<actual.offsets[blocker+1];++a){if(!w.take(1,e,true))return false;const auto& family=actual.groups[a];if(family.leaves.id!=required.leaves.id)continue;bool child_present{};if(!port_contains(current,blocker,family.clade,child,member,w,e,child_present))return false;if(child_present)continue;
    for(uint64_t j=0;j<family.count;++j){if(!w.take(1,e,true))return false;const auto anchor=current.edges[current.outgoing[family.begin+j]].child;if(current.nodes[anchor].kind!=node_kind::inner||!proper(actual,family,w.p)){state.unsupported=true;continue;}goal_obligation next{};next.actual={{blocker,family.clade},anchor,child,family.leaves.count,0};next.parent_record=at;next.blocker=blocker;next.blocker_target=t;uint64_t id{};if(!record(state,next,target,mem,w,epoch,id,e))return false;
    }
   }
  }
 }
 for(const auto& item:ready)if(!select_cut(state,item.record,cuts,mem,w,epoch,e))return false;
 if(state.truncated&&state.status!="represented")state.status="capped";else if(state.unsupported)state.status="unsupported";return true;
}
void report_goal(const goal_state& state,bool whole,const buffer<cut>& cuts,meter& w) noexcept {
 json_row r{w.out.stream,w.out.okay,"goal_status"};r.s("status",state.regional_member?"represented":state.status);r.b("attempted",state.attempted);r.b("regional_member",state.regional_member);r.b("whole_target_member",whole);r.u("target",state.target);r.u("placement_target",state.placement_target);r.u("records",state.obligations.size());r.u("probes",state.probes);r.u("selection_used",state.used);r.u("cuts",cuts.size());r.b("truncated",state.truncated);
}
}
