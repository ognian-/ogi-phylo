#include <ogi_phylo/sampling.hpp>
#include <ogi/ranges.hpp>

namespace ogi_phylo {
namespace {
bool fresh(const graph& g) noexcept {return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&
  !g.alleles.size()&&!g.strings.size()&&!g.samples.size()&&!g.annotations.size();}
uint64_t record_cost(const graph& source,const edge& e,mutation_record_root_policy policy) noexcept {
  return policy==mutation_record_root_policy::exclude_ua&&e.parent==source.root?0:e.mutation_count;
}
template<class T>bool copy_table(const table<T>& source,table<T>& output,uint64_t& bytes,error& e) noexcept {
  uint64_t size{};if(source.size()!=output.size()||!checked_mul(source.size(),sizeof(T),size)||!checked_add(bytes,size,bytes))
    return fail(e,errc::overflow,0,"penalty graph payload copy plan overflows");
  ogi::copy(source, output.begin());
  return true;
}
}
bool exact_edge_penalty_weight(uint64_t value,float& result,error& err) noexcept {
  static_assert(sizeof(float)==4&&__FLT_MANT_DIG__==24&&__FLT_MAX_EXP__==128);
  if(value){const auto bits=64-unsigned(__builtin_clzll(value));
    if(bits>24){const auto shift=bits-24;
      if(value&((uint64_t{1}<<shift)-1))return fail(err,errc::unsupported,0,"edge penalty is not exactly representable as float32");}}
  result=static_cast<float>(value);err={};return true;
}

bool mutation_record_plan::global_edge_penalties(buffer<record_edge_score>& output,const load_options& options,
    global_edge_penalty_report& report,error& err,ogi::stop_token stop) const noexcept {
  if(!source_||!source_->finalized||!source_->memory||!memory_||source_->root>=source_->nodes.size()||
     costs_.size()!=source_->nodes.size()||objective_!=mutation_record_objective::minimum)
    return fail(err,errc::invalid_graph,0,"global edge penalties require a prepared minimum record plan");
  if(output.size()||output.capacity()||!options.memory||options.memory==source_->memory||options.memory==memory_||
     !options.workers||options.workers>256)
    return fail(err,errc::invalid_graph,0,"global edge penalties need a fresh table and distinct private query budget");
  const auto& source=*source_;
  if(source.nodes.size()>__SIZE_MAX__/sizeof(uint64_t)||source.edges.size()>__SIZE_MAX__/sizeof(record_edge_score))
    return fail(err,errc::overflow,0,"global edge penalty table/index plan overflows");
  report={};err={};const auto began=clock_ns();report.attempted=true;report.root_policy=root_policy_;
  report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();report.global_minimum=minimum_mutations();
  const auto cancelled=[&]() noexcept {if(!stop.stop_requested())return false;report.cancelled=true;
    fail(err,errc::unsupported,0,"global edge penalty analysis cancelled at a synchronous boundary");return true;};
  const bool complete=[&]() noexcept {
    if(cancelled())return false;
    buffer<record_edge_score> values{*options.memory};
    buffer<uint64_t> above{*options.memory,true};buffer<uint8_t> reached{*options.memory,true};
    const bool acquired=values.resize(size_t(source.edges.size()),err)&&above.resize(size_t(source.nodes.size()),err)&&
      reached.resize(size_t(source.nodes.size()),err);
    if(!checked_mul(values.capacity(),sizeof(record_edge_score),report.payload_bytes)||
       !checked_mul(above.capacity(),sizeof(uint64_t),report.workspace_bytes)||
       !checked_add(report.workspace_bytes,reached.capacity(),report.workspace_bytes))
      return fail(err,errc::overflow,0,"global edge penalty allocated payload overflows");
    if(!acquired)return false;
    reached[size_t(source.root)]=1;
    for(uint64_t order=0;order<source.topological.size();++order){if(cancelled())return false;
      const auto id=source.topological[order];const auto& n=source.nodes[id];
      if(!reached[size_t(id)])return fail(err,errc::invalid_graph,id,"SOURCE node has no complete-tree context");
      ++report.above_nodes;
      for(uint64_t begin=0;begin<n.outgoing_count;){if(cancelled())return false;
        const auto clade=source.edges[source.outgoing[n.outgoing_begin+begin]].clade;auto end=begin+1;
        while(end<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+end]].clade==clade)++end;
        ++report.above_clades;bool first=true;uint64_t best{};
        for(auto at=begin;at<end;++at){const auto edge_id=source.outgoing[n.outgoing_begin+at];const auto& e=source.edges[edge_id];uint64_t cost{};
          ++report.edge_visits;if(!checked_add(record_cost(source,e,root_policy_),costs_[size_t(e.child)],cost))
            return fail(err,errc::overflow,edge_id,"global edge penalty below cost overflows");
          if(first||cost<best){best=cost;first=false;}}
        if(first||best>costs_[size_t(id)])return fail(err,errc::invalid_graph,id,"minimum plan sibling cost is inconsistent");
        const auto siblings=costs_[size_t(id)]-best;
        for(auto at=begin;at<end;++at){const auto edge_id=source.outgoing[n.outgoing_begin+at];const auto& e=source.edges[edge_id];
          uint64_t context{},forced{};++report.edge_visits;
          if(!checked_add(above[size_t(id)],siblings,context)||!checked_add(context,record_cost(source,e,root_policy_),context)||
             !checked_add(context,costs_[size_t(e.child)],forced))
            return fail(err,errc::overflow,edge_id,"global forced-edge minimum overflows");
          if(forced<report.global_minimum)return fail(err,errc::invalid_graph,edge_id,"forced-edge minimum is below global minimum");
          const auto penalty=forced-report.global_minimum;values[size_t(edge_id)]={forced,penalty};
          if(penalty){++report.nonzero_penalties;if(penalty>report.maximum_penalty)report.maximum_penalty=penalty;}else ++report.zero_penalties;
          if(!reached[size_t(e.child)]||context<above[size_t(e.child)]){reached[size_t(e.child)]=1;above[size_t(e.child)]=context;++report.relaxations;}
        }
        begin=end;
      }
    }
    if(cancelled())return false;
    output=static_cast<buffer<record_edge_score>&&>(values);return true;
  }();
  report.complete=complete;report.problem=err.code;report.problem_offset=err.offset;report.total_ns=clock_ns()-began;
  report.budget_current_bytes=options.memory->current();report.budget_peak_bytes=options.memory->peak();return complete;
}

bool mutation_record_plan::penalty_graph(graph& output,const load_options& requested,memory_budget& query,
    buffer<record_edge_score>& table,penalty_graph_report& report,error& err,ogi::stop_token stop) const noexcept {
  if(!source_||!source_->finalized||!source_->memory||!memory_||source_->root>=source_->nodes.size()||
     costs_.size()!=source_->nodes.size()||objective_!=mutation_record_objective::minimum)
    return fail(err,errc::invalid_graph,0,"penalty projection requires a prepared minimum record plan");
  if(&output==source_||!fresh(output)||table.size()||table.capacity()||!requested.memory||
     requested.memory==source_->memory||requested.memory==memory_||requested.memory==&query||
     &query==source_->memory||&query==memory_||!requested.workers||requested.workers>256||
     (requested.storage!=storage_backend::chain&&requested.storage!=storage_backend::cdra)||
     (requested.genomes!=genome_mode::shared&&requested.genomes!=genome_mode::copied))
    return fail(err,errc::invalid_graph,0,"penalty projection requires fresh outputs and distinct SOURCE/PREP/QUERY/OUTPUT budgets");
  const auto& source=*source_;
  if(source.nodes.size()>requested.max_nodes||source.edges.size()>requested.max_edges)
    return fail(err,errc::resource_limit,0,"penalty projection exceeds output node/edge limits");
  const auto boundary=requested.root_boundary;
  if(boundary.storage||boundary.genome.id||boundary.genome.count){
    if(!boundary.storage)return fail(err,errc::invalid_graph,0,"penalty projection boundary requires its owning store");
    int order{};if(!source.genome_storage.compare(source.nodes[source.root].genome,*boundary.storage,boundary.genome,order,err))return false;
    if(order)return fail(err,errc::unsupported,0,"penalty projection cannot replace SOURCE UA");
  }
  auto options=requested;options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
  report={};err={};report.attempted=true;const auto began=clock_ns();
  const auto cancelled=[&]() noexcept {if(!stop.stop_requested())return false;report.cancelled=true;
    fail(err,errc::unsupported,0,"penalty graph projection cancelled at a synchronous boundary");return true;};
  const bool complete=[&]() noexcept {
    if(cancelled())return false;
    buffer<record_edge_score> values{};auto query_options=options;query_options.memory=&query;
    if(!global_edge_penalties(values,query_options,report.analysis,err,stop))return false;
    for(size_t i=0;i<values.size();++i){if(cancelled())return false;float value{};
      if(!exact_edge_penalty_weight(values[i].penalty,value,err)){err.offset=i;return false;}++report.weights_checked;}
    // No graph allocation or payload write precedes the COMPLETE float check.
    const graph_plan shape{source.nodes.size(),source.edges.size(),source.mutations.size(),source.alleles.size(),
      source.strings.size(),source.samples.size(),source.annotations.size()};
    if(!output.initialize(shape,options,err))return false;
    if(!copy_table(source.nodes,output.nodes,report.copied_payload_bytes,err)||
       !copy_table(source.edges,output.edges,report.copied_payload_bytes,err)||
       !copy_table(source.mutations,output.mutations,report.copied_payload_bytes,err)||
       !copy_table(source.alleles,output.alleles,report.copied_payload_bytes,err)||
       !copy_table(source.strings,output.strings,report.copied_payload_bytes,err)||
       !copy_table(source.samples,output.samples,report.copied_payload_bytes,err)||
       !copy_table(source.annotations,output.annotations,report.copied_payload_bytes,err))return false;
    for(uint64_t i=0;i<output.nodes.size();++i){auto& n=output.nodes[i];n.genome={};n.outgoing_begin=n.outgoing_count=n.incoming_begin=n.incoming_count=0;}
    for(uint64_t i=0;i<output.edges.size();++i)output.edges[i].weight=static_cast<float>(values[size_t(i)].penalty);
    output.reference_id=source.reference_id;output.reference_sequence=source.reference_sequence;output.newick=source.newick;output.format=source.format;
    if(cancelled()||!finalize_graph(output,options,err)||cancelled())return false;
    if(output.root!=source.root)return fail(err,errc::invalid_graph,0,"penalty projection changes actual SOURCE root ID");
    if(!validate_semantics(output,query_options,err,&report.validation))return false;
    for(uint64_t i=0;i<source.nodes.size();++i){if(cancelled())return false;int order{};
      if(!source.genome_storage.compare(source.nodes[i].genome,output.genome_storage,output.nodes[i].genome,order,err))return false;
      if(order)return fail(err,errc::invalid_graph,i,"penalty projection changes SOURCE genome");
      ++report.genome_comparisons;}
    if(cancelled())return false;
    table=static_cast<buffer<record_edge_score>&&>(values);return true;
  }();
  report.complete=complete;report.cancelled=report.cancelled||report.analysis.cancelled;
  report.problem=err.code;report.problem_offset=err.offset;report.total_ns=clock_ns()-began;
  report.output_current_bytes=requested.memory->current();report.output_peak_bytes=requested.memory->peak();
  report.query_current_bytes=query.current();report.query_peak_bytes=query.peak();return complete;
}
} // namespace ogi_phylo
