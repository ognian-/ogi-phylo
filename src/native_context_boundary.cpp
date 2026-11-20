#include <ogi_phylo/native_context_boundary.hpp>
#include "native_context_search_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=native_context_none;
bool finite(uint64_t value) noexcept {return value&&value!=none;}
text_ref primary(const graph& g,const node& n) noexcept {
  return n.sample_count?g.samples[n.samples_begin]:n.compat_sample;
}
bool valid_text(const graph& g,text_ref t) noexcept {
  return t.offset<=g.strings.size()&&t.size<=g.strings.size()-t.offset;
}
}
struct native_context_boundary::implementation {
  native_context_report preparation_report{};
  error preparation_error{};
  native_context_detail::state preparation;
  implementation(const graph& witness,uint64_t carrier,memory_budget& owner,
      memory_budget& scratch,native_context_limits limits,ogi::stop_token stop) noexcept:
    preparation{witness,carrier,owner,scratch,limits,preparation_report,preparation_error,stop}{}
};
native_context_boundary::~native_context_boundary(){reset();}
void native_context_boundary::reset() noexcept {
  if(state_){state_->~implementation();memory_->deallocate(state_);}
  state_=nullptr;memory_=nullptr;
}
bool native_context_boundary::usable() const noexcept {
  return state_&&state_->preparation_report.prepared;
}
dag_fitch_chart_boundary native_context_boundary::response() const noexcept {
  if(!usable())return {};
  const auto& s=state_->preparation;
  return {s.boundary_masks.data(),s.boundary_masks.size(),s.outside_constant};
}
uint64_t native_context_boundary::target_leaf_count() const noexcept {
  return usable()?state_->preparation.leaf_ids.size():0;
}
uint64_t native_context_boundary::target_leaf(uint64_t ordinal) const noexcept {
  return usable()&&ordinal<state_->preparation.leaf_ids.size()?state_->preparation.leaf_ids[size_t(ordinal)]:none;
}
bool native_context_boundary::initialize(const graph& witness,uint64_t carrier,memory_budget& owner,
    memory_budget& scratch,native_context_boundary_limits limits,
    native_context_boundary_report& report,error& err,ogi::stop_token stop) noexcept {
  report={};err={};
  if(state_||!witness.finalized||!witness.memory||&owner==witness.memory||&scratch==witness.memory||&owner==&scratch||
     !finite(owner.limit())||!finite(scratch.limit())||!finite(limits.max_nodes)||
     !finite(limits.max_target_leaves)||!finite(limits.max_classes)||!finite(limits.max_work))
    return fail(err,errc::invalid_graph,carrier,"native boundary needs finite distinct providers and an unused owner");
  report.attempted=true;const auto began=clock_ns();
  auto* allocation=owner.allocate(sizeof(implementation),err);
  if(!allocation)return false;
  native_context_limits preparation_limits{};
  preparation_limits.max_nodes=limits.max_nodes;preparation_limits.max_target_leaves=limits.max_target_leaves;
  preparation_limits.max_classes=limits.max_classes;preparation_limits.max_work=limits.max_work;
  preparation_limits.outcomes.max_count=0;
  memory_=&owner;state_=::new(allocation)implementation{witness,carrier,owner,scratch,preparation_limits,stop};
  auto& s=state_->preparation;auto& r=state_->preparation_report;
  const bool prepared=s.prepare(true);
  // Tokens are joined-call borrows. No stop_source lifetime crosses this call.
  s.cancellation={};
  report.target=r.target;report.target_nodes=r.target_nodes;report.target_leaves=r.target_leaves;
  report.columns=witness.reference_sequence.size;report.classes=r.classes;
  report.work=r.work;report.copy_bytes=r.copy_bytes;report.prepare_ns=clock_ns()-began;
  report.cancelled=r.cancelled;report.prepared=prepared&&r.prepared;
  if(report.prepared){report.outside_constant=s.outside_constant;report.identity_total=r.initial_score;}
  err=state_->preparation_error;
  if(!report.prepared)reset();
  return report.prepared;
}
bool native_context_boundary::publish_local_tree(const graph& local,uint64_t expected_total,
    graph& output,const load_options& output_options,uint64_t max_work,
    native_context_graft_report& report,error& err,ogi::stop_token stop) noexcept {
  report={};err={};
  if(!usable()||!finite(max_work)||expected_total>=native_context_detail::infinity)
    return fail(err,errc::invalid_graph,0,"native boundary graft needs prepared context and finite bounds");
  auto& s=state_->preparation;const auto& witness=s.witness;
  if(!local.finalized||!local.memory||local.memory==&s.owner||local.memory==&s.scratch||
     !output_options.memory||!finite(output_options.memory->limit())||
     output_options.memory==local.memory||output_options.memory==witness.memory||
     output_options.memory==&s.owner||output_options.memory==&s.scratch||
     &output==&local||&output==&witness||output.memory||output.finalized||output.nodes.size()||output.edges.size()||
     output_options.root_boundary.storage||output_options.root_boundary.genome.id||output_options.root_boundary.genome.count||
     local.nodes.size()>s.limits.max_nodes||local.root>=local.nodes.size())
    return fail(err,errc::invalid_graph,0,"native boundary graft needs independent inputs and fresh whole output");
  report.attempted=true;s.cancellation=stop;
  struct token_footer {native_context_detail::state& value;~token_footer(){value.cancellation={};}} joined{s};
  struct cancellation_footer {native_context_graft_report& report;ogi::stop_token stop;~cancellation_footer(){report.cancelled=stop.stop_requested();}} observed{report,stop};
  const auto take=[&](uint64_t amount=1) noexcept {
    if(stop.stop_requested())return fail(err,errc::unsupported,report.mapping_work,"native boundary graft cancelled");
    if(amount>max_work-report.mapping_work)return fail(err,errc::resource_limit,report.mapping_work,"native boundary graft mapping WORK exhausted");
    report.mapping_work+=amount;return true;
  };
  const auto equal_text=[&](const graph& a,text_ref x,const graph& b,text_ref y,bool& equal) noexcept {
    equal=false;
    if(!valid_text(a,x)||!valid_text(b,y))return fail(err,errc::invalid_graph,0,"native boundary text extent is invalid");
    if(x.size!=y.size)return true;
    if(!take(x.size))return false;equal=true;
    for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i]){equal=false;break;}
    return true;
  };
  if(!take(0))return false;
  auto intake=output_options;intake.memory=&s.scratch;intake.max_nodes=s.limits.max_nodes;intake.max_edges=s.limits.max_nodes;
  validation_metrics valid{};
  if(!validate_semantics(local,intake,err,&valid)||!valid.tree_fast_path||
     local.nodes[local.root].kind!=node_kind::ua||local.nodes[local.root].outgoing_count!=1||
     local.nodes[local.root].genome.id||local.nodes[local.root].genome.count)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,local.root,"native boundary local topology needs one ordinary reference UA");
  bool equal{};
  if(!equal_text(witness,witness.reference_sequence,local,local.reference_sequence,equal)||!equal)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"native boundary local reference sequence differs");
  if(!equal_text(witness,witness.reference_id,local,local.reference_id,equal)||!equal)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"native boundary local reference identity differs");
  buffer<native_context_node> topology{s.scratch,true};buffer<uint8_t> seen{s.scratch,true};
  if(!topology.resize(local.nodes.size(),err)||!seen.resize(s.leaf_ids.size(),err))return false;
  const auto local_root=local.edges[local.outgoing[local.nodes[local.root].outgoing_begin]].child;
  report.local_nodes=local.nodes.size()-1;
  for(uint64_t id=0;id<local.nodes.size();++id){
    if(!take())return false;if(id==local.root)continue;
    const auto& source=local.nodes[id];auto& destination=topology[size_t(id)];destination.active=true;
    if(source.kind==node_kind::leaf){
      if(source.sample_count>1||(!source.sample_count&&(!source.compat_sample_present||!source.compat_sample.size)))
        return fail(err,errc::unsupported,id,"native boundary local terminals must be singly named");
      const auto wanted=primary(local,source);if(!wanted.size)return fail(err,errc::invalid_graph,id,"native boundary local leaf identity is absent");
      uint64_t found=none;
      for(uint64_t at=0;at<s.leaf_ids.size();++at){
        if(!take()||!equal_text(local,wanted,witness,primary(witness,witness.nodes[s.leaf_ids[size_t(at)]]),equal))return false;
        if(equal){if(found!=none)return fail(err,errc::invalid_graph,id,"native boundary original leaf identity is ambiguous");found=at;}
      }
      if(found==none||seen[size_t(found)])return fail(err,errc::invalid_graph,id,"native boundary local leaf set differs from carrier");
      const auto original=s.leaf_ids[size_t(found)];const auto& observed_leaf=witness.nodes[original];uint64_t cells{};
      if(!checked_add(source.genome.count,observed_leaf.genome.count,cells)||!checked_add(cells,1,cells))
        return fail(err,errc::overflow,id,"native boundary leaf comparison extent overflows");
      int order{};
      if(!take(cells)||!local.genome_storage.compare(source.genome,witness.genome_storage,observed_leaf.genome,order,err))return false;
      if(order)return fail(err,errc::invalid_graph,id,"native boundary local terminal observation differs");
      seen[size_t(found)]=1;destination.witness_leaf=original;++report.local_leaves;
    }else if(source.kind!=node_kind::inner)return fail(err,errc::invalid_graph,id,"native boundary local subtree contains a UA");
    for(uint64_t j=0;j<source.outgoing_count;++j){
      if(!take())return false;
      const auto child=local.edges[local.outgoing[source.outgoing_begin+j]].child;
      auto& c=topology[size_t(child)];c.parent=id;c.previous=destination.last;
      if(destination.last!=none)topology[size_t(destination.last)].next=child;else destination.first=child;
      destination.last=child;++destination.children;
    }
  }
  if(report.local_leaves!=s.leaf_ids.size())return fail(err,errc::invalid_graph,report.local_leaves,"native boundary local terminal count differs");
  if(report.mapping_work==max_work)return fail(err,errc::resource_limit,report.mapping_work,"native boundary graft publication has no remaining WORK");
  native_context_detail::publication_result publication{};
  const bool published=s.publish_local(topology.data(),topology.size(),local_root,expected_total,
    output,output_options,max_work-report.mapping_work,publication,err);
  report.publication_work=publication.work;report.publication_ns=publication.ns;report.copy_bytes=publication.copy_bytes;
  report.assignment=publication.assignment;report.verification=publication.verification;
  report.published=publication.published;report.whole_verified=publication.whole_verified;
  if(published){report.total=publication.score;report.ua=publication.ua_score;}
  return published;
}
} // namespace ogi_phylo
