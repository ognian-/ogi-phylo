#include <ogi_phylo/sampling.hpp>

namespace ogi_phylo {
namespace {
struct polynomial_range {size_t begin{},count{};};
struct histogram_work {
  memory_budget& memory;record_histogram_limits limits;record_histogram_report& report;
  error& err;ogi::stop_token stop;
  bool cancelled() noexcept {
    if(!stop.stop_requested())return false;
    report.cancelled=true;fail(err,errc::unsupported,0,"record score histogram cancelled at a synchronous boundary");return true;
  }
  bool room(uint64_t amount) noexcept {
    return amount<=limits.max_work-report.work_units||fail(err,errc::resource_limit,0,"record score histogram WORK exhausted");
  }
  bool spend(uint64_t amount,uint64_t& counter) noexcept {
    if(!room(amount))return false;
    report.work_units+=amount;counter+=amount;return true;
  }
  bool reserve(buffer<record_score_count>& rows,size_t required,size_t limit) noexcept {
    if(required<=rows.capacity())return true;
    if(required>limit)return fail(err,errc::resource_limit,0,"record score histogram SUPPORT exhausted");
    auto capacity=rows.capacity();
    if(!capacity)capacity=limit<16?limit:16;
    while(capacity<required){if(capacity>limit/2){capacity=limit;break;}capacity*=2;}
    // Check the real old-row copy BEFORE reserve; failed allocation copies
    // nothing and therefore adds no fictitious work/moves to observations.
    if(!room(rows.size())||!rows.reserve(capacity,err))return false;
    return spend(rows.size(),report.row_moves);
  }
  bool insert(buffer<record_score_count>& rows,uint64_t score,uint64_t count) noexcept {
    if(cancelled())return false;
    size_t low{},high=rows.size();
    while(low<high){if(!spend(1,report.key_comparisons))return false;
      const auto middle=low+(high-low)/2;
      if(rows[middle].score<score)low=middle+1;else high=middle;
    }
    bool equal{};
    if(low<rows.size()){if(!spend(1,report.key_comparisons))return false;equal=rows[low].score==score;}
    if(equal){uint64_t combined{};
      if(!checked_add(rows[low].multiplicity,count,combined))return fail(err,errc::overflow,score,"record score histogram coefficient overflows");
      if(!spend(1,report.row_moves))return false;
      rows[low].multiplicity=combined;return true;
    }
    if(rows.size()>=limits.max_support)return fail(err,errc::resource_limit,score,"record score histogram SUPPORT exhausted");
    const auto old_size=rows.size();
    if(!reserve(rows,old_size+1,size_t(limits.max_support))||!room(old_size-low+1)||!rows.resize(old_size+1,err))return false;
    for(auto at=old_size;at>low;--at)rows[at]=rows[at-1];
    rows[low]={score,count};return spend(old_size-low+1,report.row_moves);
  }
  bool append(buffer<record_score_count>& rows,const buffer<record_score_count>& polynomial) noexcept {
    const auto limit=__SIZE_MAX__/sizeof(record_score_count);
    if(polynomial.size()>limit-rows.size())return fail(err,errc::overflow,0,"record score histogram retained terms overflow");
    const auto begin=rows.size(),required=begin+polynomial.size();
    if(!reserve(rows,required,limit)||!room(polynomial.size())||!rows.resize(required,err))return false;
    for(size_t i=0;i<polynomial.size();++i)rows[begin+i]=polynomial[i];
    return spend(polynomial.size(),report.row_moves);
  }
};
}

bool mutation_record_plan::score_histogram(buffer<record_score_count>& output,const load_options& options,
    record_histogram_limits limits,record_histogram_report& report,error& err,ogi::stop_token stop) const noexcept {
  if(!source_||!source_->finalized||!source_->memory||!memory_||source_->root>=source_->nodes.size()||
     costs_.size()!=source_->nodes.size())
    return fail(err,errc::invalid_graph,0,"record score histogram requires a prepared record plan");
  if(output.size()||output.capacity()||!options.memory||options.memory==source_->memory||options.memory==memory_||
     !options.workers||options.workers>256||!limits.max_support||!limits.max_work)
    return fail(err,errc::invalid_graph,0,"record score histogram needs fresh rows, positive SUPPORT/WORK and a distinct QUERY budget");
  if(limits.max_support>__SIZE_MAX__/sizeof(record_score_count)||source_->nodes.size()>__SIZE_MAX__/sizeof(polynomial_range))
    return fail(err,errc::overflow,0,"record score histogram support/index plan overflows");
  const auto& source=*source_;
  report={};err={};const auto began=clock_ns();report.attempted=true;report.root_policy=root_policy_;
  report.max_support=limits.max_support;report.max_work=limits.max_work;
  report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();
  const bool complete=[&]() noexcept {
    histogram_work work{*options.memory,limits,report,err,stop};
    if(work.cancelled())return false;
    buffer<polynomial_range> nodes{*options.memory,true};
    buffer<record_score_count> retained{*options.memory,true},current{*options.memory},clade{*options.memory,true},next{*options.memory};
    const auto observe=[&]() noexcept {
      uint64_t terms{},bytes{},metadata{};
      if(!checked_add(retained.capacity(),current.capacity(),terms)||!checked_add(terms,clade.capacity(),terms)||
         !checked_add(terms,next.capacity(),terms)||!checked_mul(terms,sizeof(record_score_count),bytes)||
         !checked_mul(nodes.capacity(),sizeof(polynomial_range),metadata)||!checked_add(bytes,metadata,bytes))
        return fail(err,errc::overflow,0,"record score histogram workspace observation overflows");
      report.workspace_bytes=bytes;return true;
    };
    const bool built=[&]() noexcept {
      if(!nodes.resize(size_t(source.nodes.size()),err))return false;
      for(uint64_t remaining=source.topological.size();remaining;--remaining){
        if(work.cancelled()||!work.spend(1,report.dp_nodes))return false;
        const auto id=source.topological[remaining-1];const auto& node=source.nodes[id];
        current.clear();if(!work.insert(current,0,1))return false;
        for(uint64_t begin=0;begin<node.outgoing_count;){
          if(work.cancelled()||!work.spend(1,report.dp_clades))return false;
          const auto group=source.edges[source.outgoing[node.outgoing_begin+begin]].clade;auto end=begin+1;
          while(end<node.outgoing_count){
            if(!work.spend(1,report.edge_visits))return false;
            if(source.edges[source.outgoing[node.outgoing_begin+end]].clade!=group)break;
            ++end;
          }
          clade.clear();
          for(auto at=begin;at<end;++at){
            if(work.cancelled()||!work.spend(1,report.edge_visits))return false;
            const auto edge_id=source.outgoing[node.outgoing_begin+at];const auto& edge=source.edges[edge_id];
            const auto child=nodes[size_t(edge.child)];
            if(!child.count||child.begin>retained.size()||child.count>retained.size()-child.begin)
              return fail(err,errc::invalid_graph,edge_id,"record score histogram child polynomial is unavailable");
            const auto shift=root_policy_==mutation_record_root_policy::exclude_ua&&id==source.root?0:edge.mutation_count;
            for(size_t i=0;i<child.count;++i){
              if(!work.spend(1,report.coefficient_visits))return false;
              const auto row=retained[child.begin+i];uint64_t score{};
              if(!checked_add(shift,row.score,score))return fail(err,errc::overflow,edge_id,"record score histogram edge score overflows");
              if(!work.insert(clade,score,row.multiplicity))return false;
            }
          }
          next.clear();
          for(size_t a=0;a<current.size();++a)for(size_t b=0;b<clade.size();++b){
            if(work.cancelled()||!work.spend(1,report.coefficient_products))return false;
            uint64_t score{},count{};
            if(!checked_add(current[a].score,clade[b].score,score)||
               !checked_mul(current[a].multiplicity,clade[b].multiplicity,count))
              return fail(err,errc::overflow,id,"record score histogram product overflows");
            if(!work.insert(next,score,count))return false;
          }
          auto previous=static_cast<buffer<record_score_count>&&>(current);
          current=static_cast<buffer<record_score_count>&&>(next);next=static_cast<buffer<record_score_count>&&>(previous);
          begin=end;
        }
        if(id==source.root){
          if(!current.size())return fail(err,errc::invalid_graph,id,"record score histogram root support is empty");
          uint64_t total{};
          for(size_t i=0;i<current.size();++i){if(!work.spend(1,report.coefficient_visits))return false;
            if(!checked_add(total,current[i].multiplicity,total))return fail(err,errc::overflow,id,"record score histogram total tree count overflows");}
          if(work.cancelled()||!observe())return false;
          if(!checked_mul(current.capacity(),sizeof(record_score_count),report.payload_bytes))
            return fail(err,errc::overflow,id,"record score histogram output payload overflows");
          report.total_trees=total;report.minimum_score=current[0].score;
          report.maximum_score=current[current.size()-1].score;report.support=current.size();
          output=static_cast<buffer<record_score_count>&&>(current);return true;
        }
        nodes[size_t(id)]={retained.size(),current.size()};
        if(!work.append(retained,current))return false;
        report.stored_terms=retained.size();
      }
      return fail(err,errc::invalid_graph,0,"record score histogram topological order omits root");
    }();
    if(!built)observe();
    return built;
  }();
  report.complete=complete;report.problem=err.code;report.problem_offset=err.offset;report.total_ns=clock_ns()-began;
  report.budget_current_bytes=options.memory->current();report.budget_peak_bytes=options.memory->peak();return complete;
}
} // namespace ogi_phylo
