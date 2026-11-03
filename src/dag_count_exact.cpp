#include <ogi_phylo/dag_count_exact.hpp>
#include <ogi_phylo/sampling.hpp>
#include "exact_count_work_internal.hpp"

namespace ogi_phylo {
namespace {
using view=ogi::span<const uint32_t>;
struct count_slot { size_t begin{},count{}; };
struct count_work {
  memory_budget& memory;dag_exact_count_limits limits;dag_exact_count_report& report;
  error& err;ogi::stop_token stop;
  exact_count_work_detail::limb_work resources;
  exact_count_work_detail::arithmetic_scratch arithmetic;
  count_work(memory_budget& owner,dag_exact_count_limits cap,dag_exact_count_report& observed,
      error& problem,ogi::stop_token token) noexcept
      :memory{owner},limits{cap},report{observed},err{problem},stop{token},
       resources{owner,cap.max_work,{report.work_units,report.count_limb_work,
         report.count_limb_products,report.count_limb_copies,report.count_limb_zeroes,
         report.count_limb_normalizations,report.copied_bytes,report.growth_copied_bytes,
         report.cancelled},stop},arithmetic{owner}{}
  bool accept(bool complete) noexcept {
    if(complete)return true;
    switch(resources.failure()){
      case exact_count_work_detail::work_failure::cancelled:
        return fail(err,errc::unsupported,0,"exact DAG count cancelled at a synchronous boundary");
      case exact_count_work_detail::work_failure::work_limit:
        return fail(err,errc::resource_limit,0,"exact DAG count WORK exhausted");
      case exact_count_work_detail::work_failure::copy_overflow:
        return fail(err,errc::overflow,0,"exact DAG count copy observation overflows");
      case exact_count_work_detail::work_failure::growth_overflow:
        return fail(err,errc::overflow,0,"exact DAG count growth observation overflows");
      case exact_count_work_detail::work_failure::storage_limit:
        return fail(err,errc::resource_limit,0,"exact DAG count storage capacity exhausted");
      case exact_count_work_detail::work_failure::allocator_failure:
      case exact_count_work_detail::work_failure::none:return false;
    }
    return false;
  }
  bool cancelled() noexcept {
    if(!resources.cancelled())return false;
    accept(false);return true;
  }
  bool spend(uint64_t amount,uint64_t& counter) noexcept { return accept(resources.spend(amount,counter)); }
  bool copy_plan(size_t count,size_t width,uint64_t& bytes,uint64_t& after) noexcept {
    return accept(resources.copy_plan(count,width,bytes,after));
  }
  bool resize_words(buffer<uint32_t>& out,size_t required,size_t limit) noexcept {
    return accept(resources.resize_words(out,required,limit,err));
  }
  bool copy_words(uint32_t* out,view source) noexcept {
    return accept(resources.copy_words(out,source));
  }
  bool assign(buffer<uint32_t>& out,view source) noexcept {
    if(source.count>limits.max_count_limbs)
      return fail(err,errc::resource_limit,0,"exact DAG count COUNT_LIMBS exhausted");
    return resize_words(out,source.count,size_t(limits.max_count_limbs))&&copy_words(out.data(),source);
  }
  bool calculate(bool multiply,view a,view b,view& result) noexcept {
    const auto plan=multiply?ogi::natural_multiply_size_plan(a.count,b.count)
                            :ogi::natural_add_size_plan(a.count,b.count);
    if(!plan){
      if(multiply)return fail(err,errc::overflow,0,"exact DAG count product extent overflows");
      return fail(err,errc::invalid_graph,0,"exact DAG count natural arithmetic storage is invalid");
    }
    if(!plan->scratch_limbs){result={nullptr,0};return true;}
    // Unlike histogram ADD, this caller rejects the lower bound before preparation.
    if(plan->minimum_result_limbs>limits.max_count_limbs)
      return fail(err,errc::resource_limit,0,"exact DAG count COUNT_LIMBS exhausted");
    ogi::span<uint32_t> scratch{};
    if(!accept(arithmetic.prepare(resources,plan->scratch_limbs,size_t(limits.max_count_limbs)+1,scratch,err)))return false;
    const auto computed=multiply
      ?ogi::natural_multiply(a,b,scratch,size_t(limits.max_count_limbs),
          {&resources,exact_count_work_detail::limb_work::natural_step})
      :ogi::natural_add(a,b,scratch,size_t(limits.max_count_limbs),
          {&resources,exact_count_work_detail::limb_work::natural_step});
    if(computed){result={arithmetic.data(),*computed};return true;}
    if(computed.error()==ogi::natural_errc::interrupted)return accept(false);
    if(computed.error()==ogi::natural_errc::result_limit)
      return fail(err,errc::resource_limit,0,"exact DAG count COUNT_LIMBS exhausted");
    return fail(err,errc::invalid_graph,0,"exact DAG count natural arithmetic storage is invalid");
  }
  bool append(buffer<uint32_t>& pool,view source,size_t& begin) noexcept {
    const auto limit=__SIZE_MAX__/sizeof(uint32_t);
    if(source.count>limit-pool.size())return fail(err,errc::overflow,0,"exact DAG count pool extent overflows");
    begin=pool.size();return resize_words(pool,begin+source.count,limit)&&copy_words(pool.data()+begin,source);
  }
  template<class T> bool initialize(buffer<T>& out,size_t count) noexcept {
    // These fixed index arrays are new/empty: no old-range copy is claimed.
    return out.reserve(count,err)&&spend(count,report.index_work)&&out.resize(count,err);
  }
};
}

namespace dag_count_detail {
struct query {
  static bool run(const graph&,const load_options&,dag_exact_count_limits,
      dag_exact_count&,dag_exact_count_report&,error&,ogi::stop_token,
      const uint64_t* costs,bool maximum,bool exclude_ua) noexcept;
};
}

bool dag_count_detail::query::run(const graph& source,const load_options& options,dag_exact_count_limits limits,
    dag_exact_count& output,dag_exact_count_report& report,error& err,ogi::stop_token stop,
    const uint64_t* costs,bool maximum,bool exclude_ua) noexcept {
  const auto n=source.nodes.size(),e=source.edges.size();
  if(!source.finalized||!source.memory||!n||source.root>=n||source.topological.size()!=n||source.outgoing.size()!=e||
     !output.fresh()||!options.memory||options.memory==source.memory||!options.workers||options.workers>256||
     !limits.max_work||!limits.max_count_limbs)
    return fail(err,errc::invalid_graph,0,"exact DAG count needs finalized SOURCE, fresh output, positive WORK/COUNT_LIMBS and distinct QUERY");
  if(n>options.max_nodes||e>options.max_edges)
    return fail(err,errc::resource_limit,0,"exact DAG count SOURCE exceeds query graph limits");
  if(n>__SIZE_MAX__/sizeof(count_slot)||n>__SIZE_MAX__/sizeof(uint64_t)||e>__SIZE_MAX__||
     limits.max_count_limbs>__SIZE_MAX__/sizeof(uint32_t)-1)
    return fail(err,errc::overflow,0,"exact DAG count index/count plan overflows");
  report={};err={};const auto began=clock_ns();report.attempted=true;
  report.max_work=limits.max_work;report.max_count_limbs=limits.max_count_limbs;report.source_nodes=n;report.source_edges=e;
  if(costs){
    report.optimal_records=true;report.maximum_records=maximum;report.exclude_ua_cost=exclude_ua;
    report.optimal_record_cost=costs[size_t(source.root)];
  }
  const bool complete=[&]() noexcept {
    count_work work{*options.memory,limits,report,err,stop};
    buffer<uint64_t> ranks{*options.memory,true};buffer<uint8_t> reached{*options.memory,true},seen{*options.memory,true};
    buffer<uint8_t> eligible{*options.memory,true}; // Remains unallocated for ALL.
    buffer<count_slot> slots{*options.memory,true};
    buffer<uint32_t> pool{*options.memory,true},product{*options.memory,true},sum{*options.memory,true};
    dag_exact_count candidate{};
    const auto observe=[&]() noexcept {
      uint64_t bytes{},part{};
      const auto add_bytes=[&](size_t count,size_t width) noexcept {
        return checked_mul(count,width,part)&&checked_add(bytes,part,bytes);
      };
      if(!add_bytes(ranks.capacity(),sizeof(uint64_t))||!add_bytes(reached.capacity(),sizeof(uint8_t))||
         !add_bytes(seen.capacity(),sizeof(uint8_t))||!add_bytes(eligible.capacity(),sizeof(uint8_t))||
         !add_bytes(slots.capacity(),sizeof(count_slot))||
         !add_bytes(pool.capacity(),sizeof(uint32_t))||!add_bytes(product.capacity(),sizeof(uint32_t))||
         !add_bytes(sum.capacity(),sizeof(uint32_t))||!add_bytes(work.arithmetic.capacity(),sizeof(uint32_t))||
         !add_bytes(candidate.limbs_.capacity(),sizeof(uint32_t)))
        return fail(err,errc::overflow,0,"exact DAG count workspace observation overflows");
      report.workspace_bytes=bytes;report.stored_limbs=pool.size();return true;
    };
    const bool built=[&]() noexcept {
      if(work.cancelled()||!work.initialize(ranks,size_t(n))||!work.initialize(reached,size_t(n))||
         !work.initialize(seen,size_t(e))||!work.initialize(slots,size_t(n)))return false;
      for(auto& rank:ranks){if(!work.spend(1,report.index_work))return false;rank=__UINT64_MAX__;}
      for(uint64_t order=0;order<n;++order){
        if(!work.spend(1,report.validation_nodes))return false;
        const auto id=source.topological[order];
        if(id>=n||ranks[size_t(id)]!=__UINT64_MAX__)
          return fail(err,errc::invalid_graph,order,"exact DAG count topological schedule is not a permutation");
        ranks[size_t(id)]=order;
      }
      for(uint64_t id=0;id<n;++id){
        if(!work.spend(1,report.validation_nodes))return false;
        const auto& node=source.nodes[id];
        if(node.outgoing_begin>e||node.outgoing_count>e-node.outgoing_begin)
          return fail(err,errc::invalid_graph,id,"exact DAG count outgoing span is invalid");
        uint64_t previous{};bool first=true;
        for(uint64_t at=0;at<node.outgoing_count;++at){
          if(!work.spend(1,report.validation_edges))return false;
          const auto edge_id=source.outgoing[node.outgoing_begin+at];
          if(edge_id>=e||seen[size_t(edge_id)])
            return fail(err,errc::invalid_graph,id,"exact DAG count outgoing incidence is duplicated or outside SOURCE");
          const auto& edge=source.edges[edge_id];
          if(edge.parent!=id||edge.child>=n||ranks[size_t(edge.child)]<=ranks[size_t(id)]||(!first&&edge.clade<previous))
            return fail(err,errc::invalid_graph,edge_id,"exact DAG count parent/child order or grouped clades are invalid");
          seen[size_t(edge_id)]=1;previous=edge.clade;first=false;
        }
      }
      for(size_t at=0;at<seen.size();++at){
        if(!work.spend(1,report.validation_edges))return false;
        if(!seen[at])return fail(err,errc::invalid_graph,at,"exact DAG count SOURCE edge is absent from outgoing incidence");
      }
      if(costs){
        if(!work.initialize(eligible,size_t(e)))return false;
        // Recheck the prepared scalar recurrence against current SOURCE before
        // borrowing its ties. This validates all costs, not only the eventual
        // selected branch; no wide count is computed during this pass.
        for(uint64_t remaining=n;remaining;--remaining){
          if(!work.spend(1,report.validation_nodes))return false;
          const auto id=source.topological[remaining-1];const auto& node=source.nodes[id];uint64_t total{};
          for(uint64_t begin=0;begin<node.outgoing_count;){
            const auto clade=source.edges[source.outgoing[node.outgoing_begin+begin]].clade;auto end=begin+1;
            while(end<node.outgoing_count){
              if(!work.spend(1,report.validation_edges))return false;
              if(source.edges[source.outgoing[node.outgoing_begin+end]].clade!=clade)break;
              ++end;
            }
            uint64_t best{};bool first=true;
            for(auto at=begin;at<end;++at){
              if(!work.spend(1,report.validation_edges))return false;
              const auto edge_id=source.outgoing[node.outgoing_begin+at];const auto& edge=source.edges[edge_id];
              uint64_t candidate{};
              if(!checked_add(exclude_ua&&id==source.root?0:edge.mutation_count,costs[size_t(edge.child)],candidate))
                return fail(err,errc::overflow,edge_id,"optimal exact DAG count prepared edge cost overflows");
              if(first||(maximum?candidate>best:candidate<best)){best=candidate;first=false;}
            }
            if(!checked_add(total,best,total))
              return fail(err,errc::overflow,id,"optimal exact DAG count prepared node cost overflows");
            for(auto at=begin;at<end;++at){
              if(!work.spend(1,report.validation_edges))return false;
              const auto edge_id=source.outgoing[node.outgoing_begin+at];const auto& edge=source.edges[edge_id];
              uint64_t candidate{};
              if(!checked_add(exclude_ua&&id==source.root?0:edge.mutation_count,costs[size_t(edge.child)],candidate))
                return fail(err,errc::overflow,edge_id,"optimal exact DAG count prepared tie cost overflows");
              if(candidate==best)eligible[size_t(edge_id)]=1;
            }
            begin=end;
          }
          if(total!=costs[size_t(id)])
            return fail(err,errc::invalid_graph,id,"optimal exact DAG count prepared costs disagree with SOURCE");
        }
      }
      if(!work.spend(1,report.index_work))return false;
      reached[size_t(source.root)]=1;
      for(uint64_t order=0;order<n;++order){
        if(!work.spend(1,report.index_work))return false;
        const auto id=source.topological[order];if(!reached[size_t(id)])continue;
        if(!work.spend(1,report.mark_nodes))return false;
        const auto& node=source.nodes[id];
        for(uint64_t at=0;at<node.outgoing_count;++at){
          if(!work.spend(1,report.mark_edges))return false;
          const auto edge_id=source.outgoing[node.outgoing_begin+at];
          if(!costs||eligible[size_t(edge_id)])reached[size_t(source.edges[edge_id].child)]=1;
        }
      }
      const uint32_t one=1;
      for(uint64_t remaining=n;remaining;--remaining){
        if(!work.spend(1,report.index_work))return false;
        const auto id=source.topological[remaining-1];if(!reached[size_t(id)])continue;
        if(!work.spend(1,report.count_nodes)||!work.assign(product,{&one,1}))return false;
        const auto& node=source.nodes[id];
        for(uint64_t begin=0;begin<node.outgoing_count;){
          if(!work.spend(1,report.count_clades))return false;
          const auto clade=source.edges[source.outgoing[node.outgoing_begin+begin]].clade;auto end=begin+1;
          while(end<node.outgoing_count){
            if(!work.spend(1,report.count_edges))return false;
            if(source.edges[source.outgoing[node.outgoing_begin+end]].clade!=clade)break;
            ++end;
          }
          sum.clear();
          for(auto at=begin;at<end;++at){
            if(!work.spend(1,report.count_edges))return false;
            const auto edge_id=source.outgoing[node.outgoing_begin+at];
            if(costs&&!eligible[size_t(edge_id)])continue;
            const auto child=source.edges[edge_id].child;
            const auto slot=slots[size_t(child)];
            if(!slot.count||slot.begin>pool.size()||slot.count>pool.size()-slot.begin)
              return fail(err,errc::invalid_graph,child,"exact DAG count child is not complete");
            view combined{};
            if(!work.calculate(false,{sum.data(),sum.size()},{pool.data()+slot.begin,slot.count},combined)||
               !work.assign(sum,combined))return false;
          }
          if(costs&&!sum.size())return fail(err,errc::invalid_graph,id,"optimal exact DAG count clade has no eligible completion");
          view combined{};
          if(!work.calculate(true,{product.data(),product.size()},{sum.data(),sum.size()},combined)||
             !work.assign(product,combined))return false;
          begin=end;
        }
        size_t begin{};if(!work.append(pool,{product.data(),product.size()},begin))return false;
        uint64_t bytes{},after{};
        if(!work.copy_plan(1,sizeof(count_slot),bytes,after)||!work.spend(1,report.row_moves))return false;
        slots[size_t(id)]={begin,product.size()};options.memory->note_copy(bytes);report.copied_bytes=after;
      }
      const auto root=slots[size_t(source.root)];
      if(!root.count)return fail(err,errc::invalid_graph,source.root,"exact DAG count root is not complete");
      candidate.limbs_=buffer<uint32_t>{*options.memory};
      // Exact final capacity, still overlapping all private memoized storage.
      if(!candidate.limbs_.reserve(root.count,err)||!work.spend(root.count,report.count_limb_work)||
         !candidate.limbs_.resize(root.count,err))return false;
      report.count_limb_zeroes+=root.count;
      if(!work.copy_words(candidate.limbs_.data(),{pool.data()+root.begin,root.count})||work.cancelled()||!observe())return false;
      if(!checked_mul(candidate.limbs_.capacity(),sizeof(uint32_t),report.payload_bytes))
        return fail(err,errc::overflow,0,"exact DAG count result payload observation overflows");
      report.result_limbs=root.count;candidate.ready_=true;
      output=static_cast<dag_exact_count&&>(candidate);return true;
    }();
    if(!built)observe();
    return built;
  }();
  report.complete=complete;report.problem=err.code;report.problem_offset=err.offset;report.total_ns=clock_ns()-began;
  report.budget_current_bytes=options.memory->current();report.budget_peak_bytes=options.memory->peak();return complete;
}

bool count_dag_completions_exact(const graph& source,const load_options& options,dag_exact_count_limits limits,
    dag_exact_count& output,dag_exact_count_report& report,error& err,ogi::stop_token stop) noexcept {
  return dag_count_detail::query::run(source,options,limits,output,report,err,stop,nullptr,false,false);
}

bool mutation_record_plan::count_optimal_completions_exact(const load_options& options,dag_exact_count_limits limits,
    dag_exact_count& output,dag_exact_count_report& report,error& err,ogi::stop_token stop) const noexcept {
  if(!source_||!source_->finalized||!source_->memory||!memory_||source_->root>=source_->nodes.size()||
     costs_.size()!=source_->nodes.size()||!costs_.data()||options.memory==memory_||
     (objective_!=mutation_record_objective::minimum&&objective_!=mutation_record_objective::maximum)||
     (root_policy_!=mutation_record_root_policy::include_ua&&root_policy_!=mutation_record_root_policy::exclude_ua))
    return fail(err,errc::invalid_graph,0,"optimal exact DAG count needs a ready frozen record plan and distinct QUERY");
  return dag_count_detail::query::run(*source_,options,limits,output,report,err,stop,costs_.data(),
      objective_==mutation_record_objective::maximum,root_policy_==mutation_record_root_policy::exclude_ua);
}
} // namespace ogi_phylo
