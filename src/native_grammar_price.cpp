#include <ogi_phylo/native_grammar_price.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct node_price {uint64_t indegree{},derivations{};bool capped{};};
bool finite(uint64_t value) noexcept {return value&&value!=none;}
struct meter {
  native_grammar_price_report& report;const native_grammar_price_limits& limits;error& problem;ogi::stop_token stop;
  bool take(uint64_t amount,uint64_t& phase) noexcept {
    if(stop.stop_requested()){
      report.cancelled=true;report.stop=native_grammar_price_stop::cancelled;
      return fail(problem,errc::unsupported,report.work,"native grammar price cancelled");
    }
    if(amount>limits.max_work-report.work){
      report.stop=native_grammar_price_stop::work_limit;
      return fail(problem,errc::resource_limit,report.work,"native grammar price WORK exhausted");
    }
    report.work+=amount;phase+=amount;return true;
  }
  bool invalid(uint64_t offset,const char* message) noexcept {
    report.stop=native_grammar_price_stop::invalid;return fail(problem,errc::invalid_graph,offset,message);
  }
  native_grammar_price_count bound(uint64_t value) const noexcept {
    return {value>limits.multiplicity_cap?limits.multiplicity_cap:value,value>limits.multiplicity_cap};
  }
  bool add(native_grammar_price_count& value,native_grammar_price_count other,uint64_t& phase) noexcept {
    if(!take(1,phase))return false;
    if(value.capped||other.capped||other.value>limits.multiplicity_cap-value.value)value={limits.multiplicity_cap,true};
    else value.value+=other.value;
    return true;
  }
  bool multiply(native_grammar_price_count& value,native_grammar_price_count other,uint64_t& phase) noexcept {
    if(!take(1,phase))return false;
    if(!value.value||!other.value)value={};
    else if(value.capped||other.capped||other.value>limits.multiplicity_cap/value.value)value={limits.multiplicity_cap,true};
    else value.value*=other.value;
    return true;
  }
  bool histogram(uint64_t value,uint64_t* bins,uint64_t& phase) noexcept {
    uint64_t at{};
    while(value>1){if(!take(1,phase))return false;value>>=1;++at;}
    if(!take(1,phase))return false;
    ++bins[at];return true;
  }
  bool copy(native_grammar_price_heavy& destination,const native_grammar_price_heavy& value,uint64_t& phase) noexcept {
    if(!take(1,phase))return false;
    if(sizeof(value)>none-report.copy_bytes)return invalid(report.work,"native grammar price copy count overflows");
    destination=value;report.copy_bytes+=sizeof(value);return true;
  }
};
bool heavier(const native_grammar_price_heavy& a,const native_grammar_price_heavy& b) noexcept {
  if(a.direct_combinations.capped!=b.direct_combinations.capped)return a.direct_combinations.capped;
  if(a.direct_combinations.value!=b.direct_combinations.value)return a.direct_combinations.value>b.direct_combinations.value;
  if(a.child_groups!=b.child_groups)return a.child_groups>b.child_groups;
  if(a.outgoing_edges!=b.outgoing_edges)return a.outgoing_edges>b.outgoing_edges;
  return a.source_node<b.source_node;
}
bool retain_heavy(native_grammar_price_heavy value,meter& work) noexcept {
  auto& r=work.report;uint64_t slot{};
  while(slot<r.heavy_count){
    if(!work.take(1,r.structure_work))return false;
    if(heavier(value,r.heavy[slot]))break;
    ++slot;
  }
  if(slot==native_grammar_price_heavy_capacity)return true;
  const auto last=r.heavy_count<native_grammar_price_heavy_capacity?r.heavy_count:native_grammar_price_heavy_capacity-1;
  for(uint64_t at=last;at>slot;--at)if(!work.copy(r.heavy[at],r.heavy[at-1],r.structure_work))return false;
  if(!work.copy(r.heavy[slot],value,r.structure_work))return false;
  if(r.heavy_count<native_grammar_price_heavy_capacity)++r.heavy_count;
  return true;
}
}

bool price_native_grammar(const graph& source,memory_budget& query,native_grammar_price_limits limits,
    native_grammar_price_report& report,error& problem,ogi::stop_token stop) noexcept {
  if(!finite(limits.max_nodes)||!finite(limits.max_edges)||!finite(limits.max_work)||!finite(limits.multiplicity_cap)||
     !finite(query.limit())||&query==source.memory)
    return fail(problem,errc::invalid_graph,0,"native grammar price needs finite caps and a distinct query provider");
  report={};problem={};report.attempted=true;report.nodes=source.nodes.size();report.edges=source.edges.size();
  report.query_limit_bytes=query.limit();report.query_entry_bytes=query.current();
  if(source.memory){report.source_provider_current_bytes=source.memory->current();report.source_provider_peak_bytes=source.memory->peak();}
  const auto began=clock_ns();meter work{report,limits,problem,stop};
  const bool okay=[&]() noexcept {
    if(!work.take(0,report.validation_work))return false;
    const auto n=source.nodes.size(),e=source.edges.size();
    if(n>limits.max_nodes||e>limits.max_edges){
      report.stop=native_grammar_price_stop::source_limit;
      return fail(problem,errc::resource_limit,n>limits.max_nodes?n:e,"native grammar price source exceeds captured graph caps");
    }
    if(!source.finalized||!source.memory||!n||source.root>=n||source.topological.size()!=n||
       source.outgoing.size()!=e||source.incoming.size()!=e)
      return work.invalid(0,"native grammar price needs complete finalized adjacency tables");
    uint64_t node_bytes{},payload{};
    if(!checked_mul(n,sizeof(node_price),node_bytes)||!checked_add(node_bytes,e,payload)||n>__SIZE_MAX__||e>__SIZE_MAX__)
      return work.invalid(0,"native grammar price scratch extent overflows");
    if(payload>query.limit()-query.current())return fail(problem,errc::resource_limit,payload,"native grammar price scratch exceeds query allowance");
    buffer<node_price> nodes{query,true};buffer<uint8_t> seen{query,true};
    struct scratch_observer {
      native_grammar_price_report& report;memory_budget& query;const buffer<node_price>& nodes;const buffer<uint8_t>& seen;
      ~scratch_observer(){
        report.scratch_payload_bytes=nodes.capacity()*sizeof(node_price)+seen.capacity();
        report.scratch_owned_bytes=query.current()-report.query_entry_bytes;
      }
    } observed{report,query,nodes,seen};
    if(!work.take(n,report.validation_work)||!nodes.resize(size_t(n),problem)||
       !work.take(e,report.validation_work)||!seen.resize(size_t(e),problem))return false;
    // Fixed exact-capacity arrays; no transient growth or retained source view.
    for(uint64_t id=0;id<e;++id){
      if(!work.take(1,report.validation_work))return false;
      const auto& edge=source.edges[id];
      if(edge.parent>=n||edge.child>=n||edge.parent==edge.child)
        return work.invalid(id,"native grammar price edge endpoint is invalid");
      ++nodes[size_t(edge.child)].indegree;
    }
    uint64_t outgoing{},incoming{},roots{};
    for(uint64_t id=0;id<n;++id){
      if(!work.take(1,report.validation_work))return false;
      const auto& node=source.nodes[id];
      if(node.outgoing_begin!=outgoing||node.incoming_begin!=incoming||outgoing>e||incoming>e||
         node.outgoing_count>e-outgoing||node.incoming_count>e-incoming||node.incoming_count!=nodes[size_t(id)].indegree)
        return work.invalid(id,"native grammar price node adjacency range is invalid");
      if(!nodes[size_t(id)].indegree){
        ++roots;
        if(id!=source.root||node.kind!=node_kind::ua||!node.outgoing_count)
          return work.invalid(id,"native grammar price universal ancestor is invalid");
      }else if(node.kind!=(node.outgoing_count?node_kind::inner:node_kind::leaf))
        return work.invalid(id,"native grammar price node kind disagrees with adjacency");
      if(node.kind==node_kind::leaf)++report.leaves;
      uint64_t group_count{},width{},previous{};native_grammar_price_count direct{1,false};
      const auto finish_group=[&]() noexcept {
        if(!work.take(1,report.structure_work))return false;
        ++group_count;++report.child_groups;
        if(width>report.max_group_alternatives)report.max_group_alternatives=width;
        if(width>1){++report.alternative_groups;report.alternative_edges+=width-1;}
        return work.histogram(width,report.group_alternatives_histogram,report.structure_work)&&
          work.multiply(direct,work.bound(width),report.structure_work);
      };
      for(uint64_t at=0;at<node.outgoing_count;++at){
        if(!work.take(1,report.validation_work))return false;
        const auto edge_id=source.outgoing[outgoing+at];
        if(edge_id>=e||(seen[size_t(edge_id)]&1)||source.edges[edge_id].parent!=id)
          return work.invalid(edge_id,"native grammar price outgoing adjacency is invalid");
        seen[size_t(edge_id)]|=1;const auto clade=source.edges[edge_id].clade;
        if((!at&&clade)||(at&&clade!=previous&&(previous==none||clade!=previous+1)))
          return work.invalid(id,"native grammar price finalized child-group ordering is invalid");
        if(at&&clade!=previous){if(!finish_group())return false;width=0;}
        ++width;previous=clade;
      }
      if(width&&!finish_group())return false;
      for(uint64_t at=0;at<node.incoming_count;++at){
        if(!work.take(1,report.validation_work))return false;
        const auto edge_id=source.incoming[incoming+at];
        if(edge_id>=e||(seen[size_t(edge_id)]&2)||source.edges[edge_id].child!=id)
          return work.invalid(edge_id,"native grammar price incoming adjacency is invalid");
        seen[size_t(edge_id)]|=2;
      }
      outgoing+=node.outgoing_count;incoming+=node.incoming_count;
      if(group_count>report.max_node_child_groups)report.max_node_child_groups=group_count;
      if(node.outgoing_count>report.max_node_outgoing)report.max_node_outgoing=node.outgoing_count;
      if(direct.capped)++report.direct_nodes_capped;
      else if(!work.histogram(direct.value,report.direct_combinations_histogram,report.structure_work))return false;
      if(!work.add(report.direct_combinations_sum,direct,report.structure_work)||
         !retain_heavy({id,group_count,node.outgoing_count,direct,{}},work))return false;
    }
    if(roots!=1||outgoing!=e||incoming!=e)return work.invalid(0,"native grammar price root/adjacency coverage is invalid");
    for(uint64_t id=0;id<e;++id){
      if(!work.take(1,report.validation_work))return false;
      if(seen[size_t(id)]!=3)return work.invalid(id,"native grammar price edge is absent from adjacency");
    }
    for(uint64_t at=0;at<n;++at){
      if(!work.take(1,report.validation_work))return false;
      const auto id=source.topological[at];
      if(id>=n||nodes[size_t(id)].indegree||(!at&&id!=source.root))
        return work.invalid(at,"native grammar price topological order is invalid or disconnected");
      nodes[size_t(id)].indegree=none;const auto& node=source.nodes[id];
      for(uint64_t j=0;j<node.outgoing_count;++j){
        if(!work.take(1,report.validation_work))return false;
        const auto child=source.edges[source.outgoing[node.outgoing_begin+j]].child;auto& degree=nodes[size_t(child)].indegree;
        if(!degree||degree==none)return work.invalid(child,"native grammar price topology contains a cycle");
        --degree;
      }
    }
    for(uint64_t at=n;at;--at){
      if(!work.take(1,report.derivation_work))return false;
      const auto id=source.topological[at-1];const auto& node=source.nodes[id];native_grammar_price_count derivations{1,false};
      for(uint64_t begin=0;begin<node.outgoing_count;){
        const auto group=source.edges[source.outgoing[node.outgoing_begin+begin]].clade;native_grammar_price_count choices{};
        do {
          if(!work.take(1,report.derivation_work))return false;
          const auto child=source.edges[source.outgoing[node.outgoing_begin+begin]].child;const auto& row=nodes[size_t(child)];
          if(!row.derivations)return work.invalid(child,"native grammar price child derivations are unavailable");
          if(!work.add(choices,{row.derivations,row.capped},report.derivation_work))return false;
          ++begin;
        }while(begin<node.outgoing_count&&source.edges[source.outgoing[node.outgoing_begin+begin]].clade==group);
        if(!work.multiply(derivations,choices,report.derivation_work))return false;
      }
      auto& row=nodes[size_t(id)];row.derivations=derivations.value;row.capped=derivations.capped;
      if(derivations.capped)++report.derivation_nodes_capped;
      if(!work.add(report.derivations_sum,derivations,report.derivation_work))return false;
    }
    for(uint64_t at=0;at<report.heavy_count;++at){
      if(!work.take(1,report.derivation_work))return false;
      auto& heavy=report.heavy[at];const auto& row=nodes[size_t(heavy.source_node)];heavy.derivations={row.derivations,row.capped};
    }
    const auto& root=nodes[size_t(source.root)];report.root_derivations={root.derivations,root.capped};
    report.completed=true;return true;
  }();
  if(!okay&&report.stop==native_grammar_price_stop::none)
    report.stop=problem.code==errc::resource_limit?native_grammar_price_stop::memory_limit:native_grammar_price_stop::invalid;
  report.query_exit_bytes=query.current();report.total_ns=clock_ns()-began;return okay;
}
} // namespace ogi_phylo
