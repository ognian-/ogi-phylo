#include <ogi_phylo/native_enrichment_response.hpp>
#include <ogi/new.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=none;}
bool hard(error e) noexcept {return e.code==errc::invalid_graph||e.code==errc::malformed||e.code==errc::overflow;}
struct response_row {uint64_t masks{},cost{};};
struct response_frame {
 uint64_t owned_node{},owned_parent{},owned_clade{},first{},count{},scalar{};
 bool port{},scalar_kind{},preimage{};
};
struct response_slot {uint64_t port{},parent{};};
struct response_meter {
 native_enrichment_response_report& r;const native_enrichment_response_limits& limits;
 uint64_t ceiling;error& e;ogi::stop_token stop;
 bool refuse(uint64_t at,const char* why) noexcept {return fail(e,errc::resource_limit,at,why);}
 bool take(uint64_t n=1) noexcept {
  if(stop.stop_requested()){r.cancelled=true;return refuse(r.work,"Source response comparison cancelled");}
  if(r.work>ceiling||n>ceiling-r.work)return refuse(r.work,"Source response cumulative WORK exhausted");
  r.work+=n;return true;
 }
 bool cells(uint64_t n) noexcept {
  if(n>limits.max_cells-r.inspected_cells)return refuse(r.inspected_cells,"Source response inspected-cell allowance exhausted");
  if(!take(n))return false;r.inspected_cells+=n;return true;
 }
};
bool same_descriptor(const dag_fitch_chart_pattern_descriptor& a,const dag_fitch_chart_pattern_descriptor& b) noexcept {
 return a.pattern==b.pattern&&a.representative_site==b.representative_site&&a.weight==b.weight&&a.reference==b.reference;
}
bool add_count(uint64_t& value,uint64_t n,error& e) noexcept {
 return checked_add(value,n,value)||fail(e,errc::overflow,value,"Source response counter overflows");
}
} // namespace

bool validate_native_enrichment_response_limits(const native_enrichment_response_limits& l,error& e) noexcept {
 if(!l.enabled){e={};return true;}
 if(!finite(l.max_roots)||l.max_roots>native_enrichment_response_root_capacity||
    !finite(l.max_slots)||l.max_slots>native_enrichment_response_slot_capacity||
    l.max_hops==none||!finite(l.max_branches)||
    !finite(l.max_observations)||l.max_observations>native_enrichment_response_observation_capacity||
    !finite(l.max_rows)||!finite(l.max_patterns)||!finite(l.max_cells)||!finite(l.max_bytes)||!finite(l.max_work)||
    l.exploration_slots==none||l.exploration_slots>l.max_roots)
  return fail(e,errc::invalid_graph,0,"Source response needs finite bounded roots, slots, observations and resources");
 e={};return true;
}

struct native_enrichment_response_comparison::state {
 // The outer provider reserves one arena. Each map charges its local query
 // limit against DATA, leaving only the planned map-owned extent available.
 // Query destruction precedes release of that charge. No fixed split remains.
 memory_budget data;
 dag_fitch_chart_extension old_embedding,origin_embedding,candidate_embedding;
 buffer<dag_fitch_chart_pattern_descriptor> patterns;
 buffer<response_row> before;
 buffer<uint8_t> before_masks,key;
 buffer<uint64_t> contributors;
 native_enrichment_response_limits limits{};
 native_enrichment_response_report result{};
 response_slot slots[native_enrichment_response_slot_capacity]{};
 uint64_t request_slots[native_enrichment_response_slot_capacity]{};
 response_frame frames[native_enrichment_response_observation_capacity]{};
 const graph* old{};const graph* origin{};const graph* candidate{};const graph* owned{};
 uint64_t reservation{},pattern_count{},forwarded_data{},forwarded_temporary{},temporary_copies{};
 bool prepared{},finished{},identity_origin{},identity_candidate{};
 explicit state(uint64_t reserved,native_enrichment_response_limits l) noexcept:
  data{reserved},patterns{data},before{data},before_masks{data},key{data},contributors{data},
  limits{l},reservation{reserved}{}

 bool unknown(error& e,const char* why,uint64_t at=0) noexcept {return fail(e,errc::unsupported,at,why);}
 bool invalid(error& e,const char* why,uint64_t at=0) noexcept {return fail(e,errc::invalid_graph,at,why);}
 void forward_copies(memory_budget& parent) noexcept {
  const auto owned_copies=data.tracked_copy_bytes();
  if(owned_copies==none||forwarded_data==none||owned_copies<forwarded_data)parent.note_copy(none);
  else parent.note_copy(owned_copies-forwarded_data);
  if(temporary_copies==none||forwarded_temporary==none||temporary_copies<forwarded_temporary)parent.note_copy(none);
  else parent.note_copy(temporary_copies-forwarded_temporary);
  forwarded_data=owned_copies;forwarded_temporary=temporary_copies;
 }
 void remember_query_copies(uint64_t copied) noexcept {
  if(copied==none||temporary_copies==none||!checked_add(temporary_copies,copied,temporary_copies))temporary_copies=none;
 }
 void retire(dag_fitch_chart_extension& embedding) noexcept {
  embedding.~dag_fitch_chart_extension();::new(&embedding)dag_fitch_chart_extension{};
 }
 bool group_count(const graph& g,uint64_t& groups,response_meter& w) noexcept {
  groups=0;
  for(uint64_t id=0;id<g.nodes.size();++id){if(!w.take())return false;const auto& node=g.nodes[id];
   if(node.outgoing_begin>g.outgoing.size()||node.outgoing_count>g.outgoing.size()-node.outgoing_begin)
    return invalid(w.e,"Source response map plan has an invalid outgoing range",id);
   uint64_t previous=none;
   for(uint64_t i=0;i<node.outgoing_count;++i){if(!w.take())return false;const auto edge=g.outgoing[node.outgoing_begin+i];
    if(edge>=g.edges.size()||g.edges[edge].parent!=id)return invalid(w.e,"Source response map plan has an invalid outgoing production",id);
    const auto clade=g.edges[edge].clade;
    if(!i||clade!=previous){if(!add_count(groups,1,w.e))return false;previous=clade;}
   }
  }
  return true;
 }
 bool map_owner_plan(const graph& a,const graph& b,uint64_t& bytes,response_meter& w) noexcept {
  uint64_t old_groups{},new_groups{},words{},count{};
  if(!group_count(a,old_groups,w)||!group_count(b,new_groups,w))return false;
  // Six uint64_t arrays and two byte arrays have exactly these public view
  // extents. The small reserve exceeds the current private control plus nine
  // allocation headers. An owner quota also safely refuses future growth.
  bytes=sizeof(dag_fitch_chart_extension)+6*sizeof(buffer<uint64_t>)+2*sizeof(buffer<uint8_t>)+512;
  if(!checked_add(a.nodes.size(),b.nodes.size(),count)||!checked_mul(count,2,words)||
     !checked_add(words,a.edges.size(),words)||!checked_add(words,old_groups,words)||!checked_add(words,2,words)||
     !checked_mul(words,sizeof(uint64_t),words)||!checked_add(bytes,words,bytes)||
     !checked_add(bytes,b.nodes.size(),bytes)||!checked_add(bytes,new_groups,bytes))
   return fail(w.e,errc::overflow,0,"Source response map-owned extent overflows");
  return true;
 }
 bool map(dag_fitch_chart_extension& embedding,const graph& a,const graph& b,
          dag_fitch_chart_extension_limits bounds,response_meter& w) noexcept {
  if(!w.take(0))return false;
  if(a.nodes.size()>bounds.max_nodes||b.nodes.size()>bounds.max_nodes||a.edges.size()>bounds.max_edges||b.edges.size()>bounds.max_edges)
   return w.refuse(bounds.max_nodes,"Source response map input allowance exhausted");
  uint64_t owner_bytes{};if(!map_owner_plan(a,b,owner_bytes,w))return false;
  const auto current=data.current();
  if(current>reservation||owner_bytes>=reservation-current)return w.refuse(owner_bytes,"Source response map-owned byte allowance exhausted");
  const auto query_bytes=reservation-current-owner_bytes;
  if(!data.charge(query_bytes,w.e))return false;
  struct release {
   memory_budget& data;uint64_t charge{};
   ~release(){data.uncharge(charge);}
  } held{data,query_bytes};
  // This object is declared after HELD, so it retires before the reservation
  // is returned to DATA on success, refusal, cancellation and hard failure.
  memory_budget temporary{query_bytes};
  const auto remaining=w.ceiling-result.work;
  if(!remaining)return w.refuse(result.work,"Source response mapping WORK exhausted");
  if(bounds.max_work>remaining)bounds.max_work=remaining;
  dag_fitch_chart_extension_report checked{};
  const bool okay=embedding.initialize(a,b,data,temporary,bounds,checked,w.e,w.stop);
  remember_query_copies(temporary.tracked_copy_bytes());
  if(!add_count(result.work,checked.work,w.e))return false;
  if(temporary.current())return invalid(w.e,"Source response map query retained storage");
  if(result.work>w.ceiling)return invalid(w.e,"Source response embedding exceeded its WORK allowance");
  if(checked.cancelled)result.cancelled=true;return okay;
 }
 uint64_t candidate_node(uint64_t id) const noexcept {return identity_origin?id:origin_embedding.view().nodes[size_t(id)];}
 uint64_t owned_node(uint64_t id) const noexcept {return identity_candidate?id:candidate_embedding.view().nodes[size_t(id)];}
 uint64_t candidate_edge(uint64_t id) const noexcept {return identity_origin?id:origin_embedding.view().edges[size_t(id)];}
 uint64_t owned_edge(uint64_t id) const noexcept {return identity_candidate?id:candidate_embedding.view().edges[size_t(id)];}
 bool exact_snapshot(response_meter& w) noexcept {
  if(identity_candidate)return true;
  const auto embedding=candidate_embedding.view();
  for(uint64_t node=0;node<embedding.new_nodes;++node){if(!w.take())return false;
   // Checked exact keys and full production coverage, never dimensions/tags.
   if(embedding.new_node_preimages[size_t(node)]!=1||embedding.new_node_changed[size_t(node)])
    return unknown(w.e,"Source response owned graph is not an exact candidate snapshot",node);
  }
  return true;
 }
 bool remap_frames(response_meter& w) noexcept {
  for(uint64_t i=0;i<result.observations;++i){if(!w.take())return false;auto& frame=frames[size_t(i)];
   const auto source_node=result.observation[size_t(i)].source_node;
   if(frame.port){uint64_t production{};
    if(!find_edge(*candidate,frame.owned_parent,source_node,frame.owned_clade,production,w))return false;
    const auto mapped=owned_edge(production);if(mapped>=owned->edges.size())return invalid(w.e,"Source response candidate edge map is invalid",production);
    const auto& next=owned->edges[mapped];
    if(next.parent!=owned_node(frame.owned_parent)||next.child!=owned_node(source_node))
     return invalid(w.e,"Source response candidate embedding contradicts its port",production);
    frame.owned_parent=next.parent;frame.owned_clade=next.clade;
   }
   frame.owned_node=owned_node(source_node);
  }
  return true;
 }
 bool chart_basis(const dag_fitch_chart& chart,const graph& g,dag_fitch_chart_metrics& m,response_meter& w) noexcept {
  if(!w.take())return false;
  if(!chart.is_pattern_basis_for(g,g))return unknown(w.e,"Source response lacks the genuine ordinary chart/pattern binding");
  if(!chart.inspect(m,w.e))return false;
  if(!m.initialized||!m.completed||!m.optimal||m.extension.pending||m.objective!=dag_fitch_chart_objective::reference_ua||m.profile_basis)
   return unknown(w.e,"Source response needs completed ordinary coherent frontiers");
  return true;
 }
 bool read_patterns(const dag_fitch_chart& chart,const dag_fitch_chart_metrics& metrics,response_meter& w,bool compare) noexcept {
  if(metrics.patterns>limits.max_patterns||metrics.patterns>__SIZE_MAX__)
   return w.refuse(metrics.patterns,"Source response pattern allowance exhausted");
  if(compare&&metrics.patterns!=pattern_count)return unknown(w.e,"Source response original pattern coordinates differ");
  if(!compare){pattern_count=metrics.patterns;if(!patterns.resize(size_t(pattern_count),w.e)||!key.resize(size_t(pattern_count),w.e))return false;}
  uint64_t weight{};dag_fitch_chart_pattern_descriptor page[64]{};
  for(uint64_t first=0;first<pattern_count;){
   const auto remaining=pattern_count-first;const auto capacity=remaining<64?size_t(remaining):size_t{64};size_t copied{};
   if(!w.cells(capacity)||!chart.copy_patterns(first,page,capacity,copied,w.e))return false;
   if(copied!=capacity)return invalid(w.e,"Source response pattern page is incomplete",first);
   for(size_t i=0;i<copied;++i){const auto& p=page[i];
    if(p.pattern!=first+i||!p.representative_site||p.representative_site>metrics.sites||!p.weight||p.weight==none||p.reference>3||
       !checked_add(weight,p.weight,weight))return invalid(w.e,"Source response pattern descriptor is invalid",first+i);
    if(compare){if(!same_descriptor(patterns[size_t(first)+i],p))return unknown(w.e,"Source response original pattern coordinates differ",first+i);}
    else {patterns[size_t(first)+i]=p;data.note_copy(sizeof(p));}
   }
   first+=copied;
  }
  if(weight!=metrics.sites)return invalid(w.e,"Source response pattern weights do not cover ordinary observations",weight);
  return true;
 }
 bool add_contributor(uint64_t node,response_meter& w) noexcept {
  for(const auto existing:contributors){if(!w.take())return false;if(existing==node)return true;}
  if(!contributors.push(node,w.e))return false;data.note_copy(sizeof(node));return true;
 }
 bool collect(const response_frame& frame,bool previous,response_meter& w) noexcept {
  contributors.clear();
  if(previous){const auto embedding=old_embedding.view();
   if(frame.port){
    for(uint64_t edge=0;edge<old->edges.size();++edge){if(!w.take())return false;
     const auto mapped=embedding.edges[size_t(edge)];if(mapped>=owned->edges.size())return invalid(w.e,"Source response old edge map is invalid",edge);
     const auto& production=owned->edges[mapped];
     if(production.parent==frame.owned_parent&&production.clade==frame.owned_clade&&!add_contributor(old->edges[edge].child,w))return false;
    }
   }else{
    for(uint64_t node=0;node<embedding.old_nodes;++node){if(!w.take())return false;
     if(embedding.nodes[size_t(node)]==frame.owned_node&&!add_contributor(node,w))return false;
    }
   }
  }else if(frame.port){const auto& parent=owned->nodes[frame.owned_parent];
   for(uint64_t i=0;i<parent.outgoing_count;++i){if(!w.take())return false;const auto& edge=owned->edges[owned->outgoing[parent.outgoing_begin+i]];
    if(edge.clade==frame.owned_clade&&!add_contributor(edge.child,w))return false;
   }
   if(contributors.empty())return invalid(w.e,"Source response current port has no alternatives",frame.owned_parent);
  }else if(!add_contributor(frame.owned_node,w))return false;
  return true;
 }
 bool equal_key(const buffer<uint8_t>& masks,uint64_t offset,bool& equal,response_meter& w) noexcept {
  equal=true;
  for(uint64_t p=0;p<pattern_count;++p){if(!w.cells(1))return false;
   if(masks[size_t(offset+p)]!=key[size_t(p)]){equal=false;break;}}
  return true;
 }
 bool capture(const dag_fitch_chart& chart,response_frame& frame,bool previous,
              buffer<response_row>& rows,buffer<uint8_t>& masks,response_meter& w) noexcept {
  if(!collect(frame,previous,w))return false;const auto first=rows.size();
  if(previous)frame.preimage=!contributors.empty();
  if(frame.scalar_kind){
   if(contributors.size()!=1)return invalid(w.e,"Source response UA scalar has an invalid embedding");
   dag_fitch_chart_node_metrics node{};
   if(!w.take()||!chart.inspect_node(contributors[0],node,w.e))return false;
   if(!node.is_ua||!node.frontier_complete||!node.coherent_inside_available)
    return unknown(w.e,"Source response UA scalar is incomplete",contributors[0]);
   frame.scalar=node.coherent_inside;frame.first=first;frame.count=0;return true;
  }
  dag_fitch_chart_profile_cell page[64]{};
  for(const auto id:contributors){dag_fitch_chart_node_metrics node{};
   if(!w.take()||!chart.inspect_node(id,node,w.e))return false;
   if(node.is_ua)return invalid(w.e,"Source response proper frontier names UA",id);
   if(!node.frontier_complete||!node.coherent_inside_available||!node.frontier_rows)
    return unknown(w.e,"Source response proper-node frontier is incomplete",id);
   for(uint64_t ordinal=0;ordinal<node.frontier_rows;++ordinal){dag_fitch_chart_frontier_row row{};
    if(!w.take()||!chart.inspect_frontier(id,ordinal,row,w.e))return false;
    if(row.source_node!=id||row.ordinal!=ordinal||row.baseline==none)
     return invalid(w.e,"Source response frontier aggregate baseline is invalid",id);
    for(uint64_t at=0;at<pattern_count;){const auto remaining=pattern_count-at;const auto capacity=remaining<64?size_t(remaining):size_t{64};size_t copied{};
     if(!w.cells(capacity)||!chart.copy_profile(id,ordinal,at,page,capacity,copied,w.e))return false;
     if(copied!=capacity)return invalid(w.e,"Source response complete profile page is incomplete",id);
     for(size_t p=0;p<copied;++p){const auto& cell=page[p];const auto& descriptor=patterns[size_t(at)+p];
      if(cell.pattern!=descriptor.pattern||cell.representative_site!=descriptor.representative_site||cell.weight!=descriptor.weight||
         cell.reference!=descriptor.reference||!cell.mask||cell.mask>15)
       return invalid(w.e,"Source response profile is outside the original pattern frame",id);
      key[size_t(at)+p]=cell.mask;data.note_copy(sizeof(cell.mask));}
     at+=copied;
    }
    bool found{};
    for(size_t i=first;i<rows.size();++i){bool equal{};if(!w.take()||!equal_key(masks,rows[i].masks,equal,w))return false;
     if(equal){if(row.baseline<rows[i].cost)rows[i].cost=row.baseline;found=true;break;}}
    if(!found){uint64_t end{};
     if(rows.size()-first>=limits.max_rows)return w.refuse(rows.size()-first,"Source response function row allowance exhausted");
     if(!checked_add(masks.size(),pattern_count,end)||end>__SIZE_MAX__)return w.refuse(masks.size(),"Source response profile-key extent exceeds host bounds");
     if(pattern_count>limits.max_cells-result.stored_cells)return w.refuse(result.stored_cells,"Source response stored-cell allowance exhausted");
     const auto offset=masks.size();if(!masks.resize(size_t(end),w.e))return false;
     for(uint64_t p=0;p<pattern_count;++p){if(!w.take())return false;masks[size_t(offset+p)]=key[size_t(p)];data.note_copy(1);}
     if(!rows.push(response_row{offset,row.baseline},w.e))return false;data.note_copy(sizeof(response_row));result.stored_cells+=pattern_count;
    }
   }
  }
  frame.first=first;frame.count=rows.size()-first;return true;
 }
 bool append_observation(uint64_t slot,uint64_t candidate_id,uint64_t depth,uint64_t previous,bool port,
                         uint64_t clade,uint64_t owned_parent,uint64_t owned_clade,uint64_t& index,response_meter& w) noexcept {
  if(result.observations>=limits.max_observations)return w.refuse(result.observations,"Source response observation allowance exhausted");
  if(!w.take())return false;index=result.observations++;
  auto& observation=result.observation[size_t(index)];observation.slot=slot;observation.source_node=candidate_id;observation.clade=clade;
  observation.depth=depth;observation.previous=previous;
  const bool scalar=!port&&candidate->nodes[candidate_id].kind==node_kind::ua;
  observation.kind=port?native_enrichment_response_kind::port:scalar?native_enrichment_response_kind::ua:native_enrichment_response_kind::node;
  // These start as actual-candidate coordinates. The bounded frame is remapped
  // once, while the candidate-to-owned map is live, before any old-bank read.
  frames[size_t(index)]={candidate_id,owned_parent,owned_clade,0,0,0,port,scalar,false};
  ++result.slot[size_t(slot)].observations;if(!port)++result.visited_nodes;
  if(depth>result.maximum_hops)result.maximum_hops=depth;
  if(depth>result.slot[size_t(slot)].hops)result.slot[size_t(slot)].hops=depth;
  return true;
 }
 bool find_edge(const graph& graph,uint64_t parent,uint64_t child,uint64_t clade,uint64_t& found,response_meter& w) noexcept {
  if(parent>=graph.nodes.size()||child>=graph.nodes.size())return invalid(w.e,"Source response port coordinate is outside its Source",parent);
  found=none;const auto& node=graph.nodes[parent];
  for(uint64_t i=0;i<node.outgoing_count;++i){if(!w.take())return false;const auto id=graph.outgoing[node.outgoing_begin+i];const auto& edge=graph.edges[id];
   if(edge.child==child&&edge.clade==clade){found=id;break;}}
  if(found==none)return invalid(w.e,"Source response port is not an actual Source parent/clade production",parent);
  return true;
 }
 bool add_slot(uint64_t root,uint64_t parent,uint64_t clade,uint64_t request_root_bits,uint64_t& output,response_meter& w) noexcept {
  for(uint64_t i=0;i<result.slots;++i){if(!w.take())return false;auto& slot=result.slot[size_t(i)];
   if(slot.source_root==root&&slot.parent==parent&&slot.clade==clade){slot.request_root_bits|=request_root_bits;output=i;return true;}}
  if(result.slots>=limits.max_slots)return w.refuse(result.slots,"Source response slot allowance exhausted");
  uint64_t production{};if(!find_edge(*candidate,parent,root,clade,production,w))return false;
  output=result.slots++;auto& slot=result.slot[size_t(output)];slot.source_root=root;slot.parent=parent;slot.clade=clade;slot.request_root_bits=request_root_bits;
  auto& owned_slot=slots[size_t(output)];
  if(!append_observation(output,root,0,none,true,clade,parent,clade,owned_slot.port,w)||
     !append_observation(output,parent,0,owned_slot.port,false,0,0,0,owned_slot.parent,w))return false;
  return true;
 }
 bool actual_ancestor(const graph& g,uint64_t child,uint64_t parent,response_meter& w) noexcept {
  if(child>=g.nodes.size()||parent>=g.nodes.size())return invalid(w.e,"Source response path coordinate is outside its Source",parent);
  const auto& node=g.nodes[child];
  for(uint64_t i=0;i<node.incoming_count;++i){if(!w.take())return false;
   if(g.edges[g.incoming[node.incoming_begin+i]].parent==parent)return true;}
  return invalid(w.e,"Source response path does not follow an actual incoming edge",parent);
 }
 bool roots_and_slots(const native_enrichment_response_request& request,response_meter& w) noexcept {
  if(!request.count)return unknown(w.e,"Source response has no selected roots");
  if(request.count>limits.max_roots)return w.refuse(request.count,"Source response root allowance exhausted");
  if(request.slot_count>limits.max_slots)return w.refuse(request.slot_count,"Source response explicit-slot allowance exhausted");
  if(request.path_count>limits.max_observations)return w.refuse(request.path_count,"Source response explicit-path allowance exhausted");
  uint64_t roots[native_enrichment_response_root_capacity]{};result.requested_roots=request.count;
  for(uint64_t i=0;i<request.count;++i){if(!w.take())return false;const auto id=request.roots[i];
   if(id>=origin->nodes.size()||origin->nodes[id].kind==node_kind::ua)return invalid(w.e,"Source response selected root is not a proper Source node",id);
   roots[size_t(i)]=candidate_node(id);
  }
  if(request.slot_count){
   for(uint64_t i=0;i<request.slot_count;++i){const auto& slot=request.slots[i];
    if(slot.source_root>=origin->nodes.size()||slot.parent>=origin->nodes.size())return invalid(w.e,"Source response explicit slot is outside its Source",i);
    const auto root=candidate_node(slot.source_root);uint64_t request_root_bits{};
    for(uint64_t j=0;j<request.count;++j){if(!w.take())return false;if(roots[size_t(j)]==root)request_root_bits|=uint64_t{1}<<j;}
    if(!request_root_bits)return invalid(w.e,"Source response explicit slot does not belong to a selected root",i);
    uint64_t edge{};if(!find_edge(*origin,slot.parent,slot.source_root,slot.clade,edge,w))return false;
    const auto mapped=candidate_edge(edge);if(mapped>=candidate->edges.size())return invalid(w.e,"Source response origin edge map is invalid",edge);
    const auto& actual=candidate->edges[mapped];
    if(!add_slot(root,candidate_node(slot.parent),actual.clade,request_root_bits,request_slots[size_t(i)],w))return false;
   }
  }else{
   for(uint64_t i=0;i<request.count;++i){const auto root=roots[size_t(i)];const auto& node=candidate->nodes[root];uint64_t branches{};
    for(uint64_t j=0;j<node.incoming_count;++j){if(!w.take())return false;const auto& edge=candidate->edges[candidate->incoming[node.incoming_begin+j]];
     bool duplicate{};
     for(uint64_t k=0;k<j;++k){if(!w.take())return false;const auto& prior=candidate->edges[candidate->incoming[node.incoming_begin+k]];
      if(prior.parent==edge.parent&&prior.clade==edge.clade){duplicate=true;break;}}
     if(duplicate)continue;
     if(branches>=limits.max_branches){for(uint64_t s=0;s<result.slots;++s){if(!w.take())return false;
       if(result.slot[size_t(s)].source_root==root)result.slot[size_t(s)].path_capped=true;}break;}
     uint64_t slot{};if(!add_slot(root,edge.parent,edge.clade,uint64_t{1}<<i,slot,w))return false;++branches;
    }
    if(!node.incoming_count)return invalid(w.e,"Source response selected proper node has no incoming port",root);
   }
  }
  if(!result.slots)return unknown(w.e,"Source response selected roots have no observed ports");
  return true;
 }
 bool paths(const native_enrichment_response_request& request,response_meter& w) noexcept {
  if(request.path_count){
   if(!request.slot_count)return invalid(w.e,"Source response explicit paths require explicit slots");
   uint64_t branches[native_enrichment_response_slot_capacity]{};
   for(uint64_t i=0;i<request.path_count;++i){if(!w.take())return false;const auto& path=request.paths[i];
    if(path.slot>=request.slot_count||!path.count||!path.nodes)return invalid(w.e,"Source response explicit path frame is incomplete",i);
    const auto slot=request_slots[size_t(path.slot)];
    if(branches[size_t(slot)]>=limits.max_branches){result.slot[size_t(slot)].path_capped=true;continue;}
    ++branches[size_t(slot)];
    if(path.nodes[0]!=request.slots[size_t(path.slot)].parent||path.nodes[0]>=origin->nodes.size()||
       candidate_node(path.nodes[0])!=result.slot[size_t(slot)].parent)
     return invalid(w.e,"Source response explicit path must begin at its port parent",i);
    uint64_t count=path.count;
    if(count-1>limits.max_hops){count=limits.max_hops+1;result.slot[size_t(slot)].path_capped=true;}
    auto previous=slots[size_t(slot)].parent;
    for(uint64_t depth=1;depth<count;++depth){if(!w.take())return false;
     if(path.nodes[depth]>=origin->nodes.size())return invalid(w.e,"Source response explicit path node is outside its Source",i);
     const auto child=candidate_node(path.nodes[depth-1]),parent=candidate_node(path.nodes[depth]);
     if(!actual_ancestor(*origin,path.nodes[depth-1],path.nodes[depth],w)||
        !actual_ancestor(*candidate,child,parent,w)||!append_observation(slot,parent,depth,previous,false,0,0,0,previous,w))return false;
    }
    ++result.paths;++result.slot[size_t(slot)].paths;
   }
  }else{
   // Previous indices retain actual incoming paths. An ancestor reached on
   // distinct paths remains a distinct context; no clade-level pooling occurs.
   for(uint64_t cursor=0;cursor<result.observations;++cursor){const auto observation=result.observation[size_t(cursor)];
    if(observation.kind==native_enrichment_response_kind::port||observation.kind==native_enrichment_response_kind::ua)continue;
    const auto& node=candidate->nodes[observation.source_node];
    if(observation.depth>=limits.max_hops){if(node.incoming_count)result.slot[size_t(observation.slot)].path_capped=true;continue;}
    uint64_t branches{};
    for(uint64_t j=0;j<node.incoming_count;++j){if(!w.take())return false;const auto parent=candidate->edges[candidate->incoming[node.incoming_begin+j]].parent;
     bool duplicate{};
     for(uint64_t k=0;k<j;++k){if(!w.take())return false;
      if(candidate->edges[candidate->incoming[node.incoming_begin+k]].parent==parent){duplicate=true;break;}}
     if(duplicate)continue;
     if(branches>=limits.max_branches){result.slot[size_t(observation.slot)].path_capped=true;break;}
     ++branches;uint64_t next{};
     if(!append_observation(observation.slot,parent,observation.depth+1,cursor,false,0,0,0,next,w))return false;
     ++result.paths;++result.slot[size_t(observation.slot)].paths;
    }
   }
  }
  return true;
 }
 bool compare_function(const response_frame& old_frame,const response_frame& next_frame,
                       const buffer<response_row>& after,const buffer<uint8_t>& after_masks,
                       native_enrichment_response_change& change,response_meter& w) noexcept {
  change.before_rows=old_frame.count;change.after_rows=next_frame.count;
  if(old_frame.scalar_kind){
   if(next_frame.scalar>old_frame.scalar)return invalid(w.e,"Source response UA value increased under a checked additive embedding");
   if(!w.take())return false;
   change.maximum_decrease=old_frame.scalar-next_frame.scalar;change.changed=change.maximum_decrease!=0;change.available=true;return true;
  }
  // All old keys/costs survive an additive family. Loss or raised aggregate
  // cost is a numerical contradiction, never an unavailable or flat result.
  for(uint64_t i=0;i<old_frame.count;++i){const auto& old_row=before[size_t(old_frame.first+i)];bool found{};
   for(uint64_t j=0;j<next_frame.count;++j){if(!w.take())return false;const auto& next=after[size_t(next_frame.first+j)];bool equal=true;
    for(uint64_t p=0;p<pattern_count;++p){if(!w.cells(1))return false;
     if(before_masks[size_t(old_row.masks+p)]!=after_masks[size_t(next.masks+p)]){equal=false;break;}}
    if(equal){if(next.cost>old_row.cost)return invalid(w.e,"Source response aggregate cost increased for a preserved mask vector");found=true;break;}
   }
   if(!found)return invalid(w.e,"Source response lost a preserved complete mask vector");
  }
  for(uint64_t j=0;j<next_frame.count;++j){const auto& next=after[size_t(next_frame.first+j)];bool found{};
   for(uint64_t i=0;i<old_frame.count;++i){if(!w.take())return false;const auto& old_row=before[size_t(old_frame.first+i)];bool equal=true;
    for(uint64_t p=0;p<pattern_count;++p){if(!w.cells(1))return false;
     if(before_masks[size_t(old_row.masks+p)]!=after_masks[size_t(next.masks+p)]){equal=false;break;}}
    if(equal){found=true;if(next.cost<old_row.cost){++change.cheaper_profiles;const auto decrease=old_row.cost-next.cost;
      if(decrease>change.maximum_decrease)change.maximum_decrease=decrease;}break;}
   }
   if(!found)++change.new_profiles;
  }
  change.new_function=!old_frame.preimage;change.changed=change.new_profiles||change.cheaper_profiles;change.available=true;return true;
 }
 bool summarize(response_meter& w) noexcept {
  for(uint64_t i=0;i<result.slots;++i){if(!w.take())return false;auto& slot=result.slot[size_t(i)];
   slot.slot=result.observation[size_t(slots[size_t(i)].port)].function;
   slot.parent_function=result.observation[size_t(slots[size_t(i)].parent)].function;slot.complete=true;
   uint64_t maximum{};
   for(uint64_t j=0;j<result.observations;++j){if(!w.take())return false;const auto& observation=result.observation[size_t(j)];if(observation.slot!=i)continue;
    const auto& change=observation.function;if(!change.available)slot.complete=false;
    if(change.maximum_decrease>maximum)maximum=change.maximum_decrease;
    if(observation.depth&&change.changed){++slot.ancestor_changes;
     if(!add_count(slot.ancestor_new_profiles,change.new_profiles,w.e)||!add_count(slot.ancestor_cheaper_profiles,change.cheaper_profiles,w.e))return false;
     if(observation.depth>slot.deepest_changed)slot.deepest_changed=observation.depth;
    }
   }
   slot.propagated=slot.complete&&slot.slot.available&&slot.slot.changed&&slot.parent_function.available&&slot.parent_function.changed;
   if(slot.slot.available&&slot.slot.changed&&slot.parent_function.available&&!slot.parent_function.changed)++result.blocked_parents;
   if(!slot.propagated)continue;++result.propagated_slots;
   uint64_t preference=none;
   for(uint64_t j=0;j<result.preferences;++j){if(!w.take())return false;if(result.preference[size_t(j)].source_root==slot.source_root){preference=j;break;}}
   if(preference==none){if(result.preferences>=native_enrichment_response_preference_capacity)return w.refuse(result.preferences,"Source response preference capacity exhausted");
    preference=result.preferences++;result.preference[size_t(preference)].source_root=slot.source_root;}
   auto& p=result.preference[size_t(preference)];++p.parent_changes;
   if(!add_count(p.ancestor_changes,slot.ancestor_changes,w.e)||!add_count(p.new_profiles,slot.slot.new_profiles,w.e)||
      !add_count(p.new_profiles,slot.parent_function.new_profiles,w.e)||!add_count(p.new_profiles,slot.ancestor_new_profiles,w.e)||
      !add_count(p.cheaper_profiles,slot.slot.cheaper_profiles,w.e)||!add_count(p.cheaper_profiles,slot.parent_function.cheaper_profiles,w.e)||
      !add_count(p.cheaper_profiles,slot.ancestor_cheaper_profiles,w.e))return false;
   if(maximum>p.maximum_decrease)p.maximum_decrease=maximum;
  }
  return true;
 }
 bool publish(bool okay,native_enrichment_response_report& report,error& e) noexcept {
  if(!okay){result.available=result.complete=false;result.problem=e;
   if(e.code==errc::resource_limit)result.capped=true;
   // A comparable prefix survives for inspection, but an unfinished capture
   // cannot grant preferences or turn its missing functions into zeroes.
   result.preferences=result.propagated_slots=0;
   for(uint64_t i=0;i<result.slots;++i){result.slot[size_t(i)].complete=false;result.slot[size_t(i)].propagated=false;}
  }
  report=result;if(okay||!hard(e)){e={};return true;}return false;
 }
};

native_enrichment_response_comparison::~native_enrichment_response_comparison() noexcept {
 if(state_){const auto reserved=state_->reservation;state_->forward_copies(*memory_);state_->~state();memory_->uncharge(reserved);memory_->deallocate(state_);}
}

bool native_enrichment_response_comparison::prepare(const graph& old_source,const dag_fitch_chart& old_chart,
 const graph& source,const graph& owned,const native_enrichment_response_request& request,memory_budget& memory,
 memory_budget& query,native_enrichment_response_limits limits,dag_fitch_chart_extension_limits extension_limits,
 uint64_t owner_revision,native_enrichment_response_report& report,error& e,ogi::stop_token stop) noexcept {
 report={};e={};
 if(state_)return fail(e,errc::invalid_graph,0,"Source response comparison is one-shot");
 if(!validate_native_enrichment_response_limits(limits,e))return false;
 if(!limits.enabled)return true;
 report.attempted=true;report.owner_revision=owner_revision;
 if(!request.source||(request.count&&!request.roots)||(request.slot_count&&!request.slots)||(request.path_count&&!request.paths)||
    !finite(extension_limits.max_nodes)||!finite(extension_limits.max_edges)||!finite(extension_limits.max_work)||
    !finite(memory.limit())||!finite(query.limit())||&memory==&query||
    &memory==old_source.memory||&memory==source.memory||&memory==owned.memory||&memory==request.source->memory||
    &query==old_source.memory||&query==source.memory||&query==owned.memory||&query==request.source->memory)
  return fail(e,errc::invalid_graph,0,"Source response needs complete requests, finite caps and distinct private providers");
 // Reserve before allocating any map/profile. Conservative header space
 // keeps every private owner and temporary allocation within MAX_BYTES.
 const uint64_t control=sizeof(state)+32;
 if(limits.max_bytes<=control){report.capped=true;report.problem={errc::resource_limit,control,"Source response byte allowance cannot hold its control state"};return true;}
 const auto reserved=limits.max_bytes-control;
 auto* allocation=memory.allocate(sizeof(state),e);
 if(!allocation){report.capped=true;report.problem=e;e={};return true;}
 if(!memory.charge(reserved,e)){memory.deallocate(allocation);report.capped=true;report.problem=e;e={};return true;}
 memory_=&memory;state_=::new(allocation)state{reserved,limits};auto& s=*state_;
 s.old=&old_source;s.origin=request.source;s.candidate=&source;s.owned=&owned;s.result=report;s.result.bytes=limits.max_bytes;
 response_meter w{s.result,s.limits,s.limits.max_work,e,stop};
 const bool okay=[&]() noexcept {
  dag_fitch_chart_metrics metrics{};if(!s.chart_basis(old_chart,old_source,metrics,w))return false;
  s.identity_candidate=&source==&owned;
  s.identity_origin=request.source==&source;
  // Coordinate scans follow a genuine graph check. The all-alias case has
  // no separate coordinate map, so its old map must perform that check first.
  const bool old_first=s.identity_candidate&&s.identity_origin;
  if(old_first&&!s.map(s.old_embedding,old_source,owned,extension_limits,w))return false;
  if(s.identity_origin&&!s.identity_candidate&&!s.map(s.candidate_embedding,source,owned,extension_limits,w))return false;
  if(!s.identity_origin&&!s.map(s.origin_embedding,*request.source,source,extension_limits,w))return false;
  if(!s.roots_and_slots(request,w)||!s.paths(request,w))return false;
  s.retire(s.origin_embedding);
  if(!s.identity_origin&&!s.identity_candidate&&!s.map(s.candidate_embedding,source,owned,extension_limits,w))return false;
  if(!s.exact_snapshot(w)||!s.remap_frames(w))return false;
  s.retire(s.candidate_embedding);
  s.result.source_binding=&source;s.result.source_bound=true;
  if(!old_first&&!s.map(s.old_embedding,old_source,owned,extension_limits,w))return false;
  if(!s.read_patterns(old_chart,metrics,w,false))return false;s.result.pattern_bound=true;
  for(uint64_t i=0;i<s.result.observations;++i){auto& frame=s.frames[size_t(i)];
   if(!s.capture(old_chart,frame,true,s.before,s.before_masks,w)||!add_count(s.result.before_rows,frame.count,e))return false;
  }
  s.retire(s.old_embedding);s.contributors=buffer<uint64_t>{s.data};
  if(!w.take(0))return false;s.prepared=true;s.result.baseline_available=true;return true;
 }();
 s.forward_copies(memory);return s.publish(okay,report,e);
}

bool native_enrichment_response_comparison::finish(const graph& owned,const dag_fitch_chart& chart,memory_budget& query,
 native_enrichment_response_report& report,error& e,ogi::stop_token stop,uint64_t work_allowance) noexcept {
 e={};
 if(!state_||!state_->prepared||state_->finished)return fail(e,errc::invalid_graph,0,"Source response finish needs one prepared complete baseline");
 auto& s=*state_;s.finished=true;
 // Prepared frames/banks own the checked map results. Immutable graph objects
 // retain the exact identities previously checked by each map's is_for.
 if(&owned!=s.owned||!finite(query.limit())||&query==memory_||&query==owned.memory||&query==s.old->memory||
    &query==s.origin->memory||&query==s.candidate->memory){
  fail(e,errc::invalid_graph,0,"Source response finish has a different Source/owner/lifetime binding");return s.publish(false,report,e);
 }
 uint64_t ceiling=s.limits.max_work;
 if(work_allowance!=none&&work_allowance<ceiling-s.result.work)ceiling=s.result.work+work_allowance;
 response_meter w{s.result,s.limits,ceiling,e,stop};
 const bool okay=[&]() noexcept {
  dag_fitch_chart_metrics metrics{};if(!s.chart_basis(chart,owned,metrics,w)||!s.read_patterns(chart,metrics,w,true))return false;
  buffer<response_row> rows{s.data};buffer<uint8_t> masks{s.data};
  for(uint64_t i=0;i<s.result.observations;++i){rows.clear();masks.clear();auto frame=s.frames[size_t(i)];
   if(!s.capture(chart,frame,false,rows,masks,w)||
      !s.compare_function(s.frames[size_t(i)],frame,rows,masks,s.result.observation[size_t(i)].function,w)||
      !add_count(s.result.after_rows,frame.count,e))return false;
   const auto& change=s.result.observation[size_t(i)].function;
   if(!add_count(s.result.new_profiles,change.new_profiles,e)||!add_count(s.result.cheaper_profiles,change.cheaper_profiles,e))return false;
  }
  if(!s.summarize(w)||!w.take(0))return false;s.result.available=s.result.complete=true;return true;
 }();
 s.forward_copies(*memory_);return s.publish(okay,report,e);
}
} // namespace ogi_phylo
