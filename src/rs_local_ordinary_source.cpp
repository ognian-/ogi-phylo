#include "rs_local_ordinary_source_internal.hpp"
#include "rs_context_internal.hpp"

namespace ogi_phylo::rs_local_ordinary_detail {
bool source_access::build(const rs_fold& carrier,graph& out,const load_options& requested,
    memory_budget& scratch,rs_context_limits limits,source_metrics& report,error& err) noexcept {
  report={};rs_context_detail::meter work{limits,report.work,report.cancelled,err};
  if(!carrier.usable()||carrier.metrics().root_union||!requested.memory||requested.memory==&scratch||
     out.memory||out.finalized||out.nodes.size()||out.edges.size())
    return fail(err,errc::unsupported,0,"ordinary current source needs a fresh fixed carrier projection");
  const auto& observations=carrier.observations();
  if(!observations.ready_||observations.physical_.size()!=observations.leaves_.size()||
     observations.reference_.size()>uint64_t(__INT32_MAX__))
    return fail(err,errc::unsupported,0,"ordinary current source rejects condensed or wide-coordinate observations");
  const uint64_t before[]{requested.memory->tracked_copy_bytes(),scratch.tracked_copy_bytes()};
  const bool done=[&]() noexcept {
    rs_context_detail::fixed_tree topology{scratch};
    if(!rs_context_detail::prepare_tree(carrier,carrier.root(),carrier.root(),topology,work))return false;
    graph_plan plan{};plan.edges=topology.nodes.size();plan.samples=observations.leaves_.size();
    if(!checked_add(plan.edges,1,plan.nodes)||plan.nodes>requested.max_nodes||plan.edges>requested.max_edges||
       plan.nodes>uint64_t(__INT64_MAX__))
      return fail(err,errc::resource_limit,plan.nodes,"ordinary current source topology exceeds output bounds");
    if(!checked_add(observations.reference_identity_.size(),observations.reference_.size(),plan.strings))
      return fail(err,errc::overflow,0,"ordinary current source reference extent overflows");
    // Fixed-fold leaf IDs are canonical full-name ranks; RS_TREE payload
    // ordinals retain observation order. Join those domains once, without
    // changing the carrier's input-order topology or scanning dense masks.
    buffer<uint64_t> observation_for_rank{scratch,true};
    if(!work.take()||!observation_for_rank.resize(observations.leaves_.size(),err))return false;
    for(auto& leaf:observation_for_rank){if(!work.take())return false;leaf=__UINT64_MAX__;scratch.note_copy(sizeof(uint64_t));}
    const auto compare_name=[&](byte_view a,byte_view b,int& order) noexcept {
      if(!work.take())return false;
      if(!a.size||!b.size||!a.data||!b.data)return fail(err,errc::invalid_graph,0,"ordinary current source full leaf name is unavailable");
      const auto count=a.size<b.size?a.size:b.size;
      for(size_t i=0;i<count;++i){if(!work.take())return false;
        if(a.data[i]!=b.data[i]){order=a.data[i]<b.data[i]?-1:1;return true;}}
      order=a.size<b.size?-1:a.size>b.size?1:0;return true;
    };
    for(size_t leaf=0;leaf<observations.leaves_.size();++leaf){
      if(!work.take())return false;
      const auto text=observations.leaves_[leaf].name;
      if(!text.size||text.offset>observations.names_.size()||text.size>observations.names_.size()-text.offset)
        return fail(err,errc::invalid_graph,leaf,"ordinary current source leaf name range escapes observations");
      const auto name=observations.name(leaf);size_t first{},end=observations.leaves_.size();
      while(first<end){const auto middle=first+(end-first)/2;int order{};
        if(!compare_name(carrier.name(middle),name,order))return false;
        if(order<0)first=middle+1;else end=middle;
      }
      if(first==observations.leaves_.size())return fail(err,errc::invalid_graph,leaf,"ordinary current source canonical leaf name differs");
      int order{};if(!compare_name(carrier.name(first),name,order))return false;
      if(order||observation_for_rank[first]!=__UINT64_MAX__)
        return fail(err,errc::invalid_graph,leaf,"ordinary current source canonical leaf names are not bijective");
      observation_for_rank[first]=leaf;scratch.note_copy(sizeof(uint64_t));
    }
    buffer<uint8_t> seen{scratch,true};if(!work.take()||!seen.resize(observations.leaves_.size(),err))return false;
    uint64_t leaves{};
    for(const auto state:observations.reference_){if(!work.take())return false;
      if(state>3)return fail(err,errc::unsupported,0,"ordinary current source reference is not concrete");}
    for(const auto& node:topology.nodes){if(!work.take())return false;
      if(node.logical_leaf==__UINT64_MAX__){
        if(node.child_count!=2)return fail(err,errc::unsupported,0,"ordinary current source needs binary fixed topology");
        continue;
      }
      const auto leaf=node.logical_leaf;
      if(leaf>=observations.leaves_.size()||seen[size_t(leaf)]||node.child_count)
        return fail(err,errc::invalid_graph,leaf,"ordinary current source repeats or changes a logical leaf");
      seen[size_t(leaf)]=1;++leaves;scratch.note_copy(sizeof(uint8_t));
      const auto observation=observation_for_rank[size_t(leaf)];
      if(observation>=observations.leaves_.size())return fail(err,errc::invalid_graph,leaf,"ordinary current source canonical leaf mapping is incomplete");
      const auto& logical=observations.leaves_[size_t(observation)];
      if(logical.payload>=observations.payloads_.size())return fail(err,errc::invalid_graph,leaf,"ordinary observation payload is absent");
      const auto& payload=observations.payloads_[size_t(logical.payload)];const auto name=carrier.name(leaf);
      if(!name.size||payload.begin>observations.entries_.size()||payload.count>observations.entries_.size()-payload.begin||
         !checked_add(plan.strings,name.size,plan.strings)||!checked_add(plan.mutations,payload.count,plan.mutations))
        return fail(err,errc::overflow,leaf,"ordinary current source payload extent is invalid");
      for(uint64_t at=0;at<payload.count;++at){if(!work.take())return false;
        const auto& entry=observations.entries_[size_t(payload.begin+at)];
        if(!entry.site||entry.site>observations.reference_.size()||!entry.mask||entry.mask>15||
           (entry.mask&(entry.mask-1)))
          return fail(err,errc::unsupported,leaf,"ordinary current source requires original singleton masks");
      }
    }
    if(leaves!=observations.leaves_.size())return fail(err,errc::invalid_graph,leaves,"ordinary current source omits a logical leaf");
    plan.alleles=plan.mutations;report.supported=true;report.nodes=plan.nodes;report.mutations=plan.mutations;
    auto options=requested;options.root_boundary={};
    options.native_clade_cancellation=limits.cancellation;
    options.max_native_clade_work=limits.work.max_work-report.work;
    if(!work.take()||!out.initialize(plan,options,err))return false;
    uint64_t text{},sample{},mutation_at{};
    const auto copy_text=[&](byte_view input,text_ref& result) noexcept {
      result={text,input.size};
      for(size_t i=0;i<input.size;++i){if(!work.take())return false;
        out.strings[text++]=input.data[i];requested.memory->note_copy(sizeof(uint8_t));}
      return true;
    };
    if(!copy_text(observations.reference_identity(),out.reference_id))return false;
    out.reference_sequence={text,observations.reference_.size()};
    constexpr uint8_t bases[]{'A','C','G','T'};
    for(const auto state:observations.reference_){if(!work.take())return false;
      out.strings[text++]=bases[state];requested.memory->note_copy(sizeof(uint8_t));}
    out.root=0;out.nodes[0].kind=node_kind::ua;out.nodes[0].source_id=0;
    requested.memory->note_copy(sizeof(node));
    for(size_t at=0;at<topology.nodes.size();++at){if(!work.take())return false;
      const auto& from=topology.nodes[at];node target{};target.source_id=int64_t(at+1);
      target.kind=from.logical_leaf==__UINT64_MAX__?node_kind::inner:node_kind::leaf;
      if(target.kind==node_kind::leaf){text_ref name{};
        if(!copy_text(carrier.name(from.logical_leaf),name))return false;
        target.samples_begin=sample;target.sample_count=1;target.compat_sample=name;target.compat_sample_present=true;
        out.samples[sample++]=name;requested.memory->note_copy(sizeof(text_ref));
      }
      out.nodes[at+1]=target;requested.memory->note_copy(sizeof(node));
    }
    uint64_t edge_at{};
    const auto emit_edge=[&](uint64_t parent,uint64_t child,uint64_t clade) noexcept {
      if(!work.take()||edge_at>=plan.edges||!child||child>=plan.nodes||parent>=plan.nodes)
        return err.code!=errc::none?false:fail(err,errc::invalid_graph,child,"ordinary current source edge extent differs");
      edge link{};link.source_id=int64_t(edge_at);link.parent=parent;link.child=child;link.clade=clade;
      link.mutation_begin=mutation_at;
      const auto logical=topology.nodes[size_t(child-1)].logical_leaf;
      if(logical!=__UINT64_MAX__){const auto payload_id=observations.leaves_[size_t(observation_for_rank[size_t(logical)])].payload;
        const auto& payload=observations.payloads_[size_t(payload_id)];link.mutation_count=payload.count;
        for(uint64_t i=0;i<payload.count;++i){if(!work.take())return false;
          const auto& entry=observations.entries_[size_t(payload.begin+i)];unsigned state{};
          while(entry.mask!=uint8_t(1u<<state))++state;
          mutation value{};value.position=int32_t(entry.site);value.parent=observations.reference_[size_t(entry.site-1)];
          value.reference=value.parent;value.has_reference=true;value.alleles_begin=mutation_at;value.allele_count=1;
          out.mutations[mutation_at]=value;out.alleles[mutation_at++]=int32_t(state);
          requested.memory->note_copy(sizeof(mutation)+sizeof(int32_t));
        }
      }
      out.edges[edge_at++]=link;requested.memory->note_copy(sizeof(edge));return true;
    };
    if(!emit_edge(0,1,0))return false;
    for(size_t at=0;at<topology.nodes.size();++at){const auto& parent=topology.nodes[at];
      for(uint64_t c=0;c<parent.child_count;++c){if(!work.take())return false;
        if(parent.children_begin+c>=topology.children.size())return fail(err,errc::invalid_graph,at,"ordinary current source child slice escapes topology");
        const auto child=topology.children[size_t(parent.children_begin+c)];
        if(child>=topology.nodes.size()||!emit_edge(at+1,child+1,c))return false;
      }
    }
    if(edge_at!=plan.edges||mutation_at!=plan.mutations||sample!=plan.samples||text!=plan.strings)
      return fail(err,errc::invalid_graph,0,"ordinary current source planned/emitted extents differ");
    if(!work.take()||!finalize_graph(out,options,err))return false;
    return work.take(0);
  }();
  const memory_budget* providers[]{requested.memory,&scratch};
  for(unsigned i=0;i<2;++i){const auto now=providers[i]->tracked_copy_bytes();uint64_t total{};
    if(now<before[i]||!checked_add(report.copy_bytes,now-before[i],total))
      return fail(err,errc::overflow,i,"ordinary current source copy accounting overflows");
    report.copy_bytes=total;
  }
  report.completed=done;return done;
}
}
