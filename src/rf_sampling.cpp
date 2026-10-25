#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/leaf_set.hpp>

namespace ogi_phylo {
namespace {
bool signed_add(int64_t a, int64_t b, int64_t& out) noexcept {
  if ((b > 0 && a > __INT64_MAX__-b) || (b < 0 && a < (-__INT64_MAX__-1)-b)) return false;
  out = a+b; return true;
}
bool contribution(uint64_t trees, uint64_t occurrences, int64_t& out) noexcept {
  if (trees > uint64_t(__INT64_MAX__) || occurrences > uint64_t(__INT64_MAX__)) return false;
  const auto twice = occurrences*2;
  if (twice <= trees) { out = int64_t(trees-twice); return true; }
  const auto magnitude = twice-trees;
  if (magnitude > (uint64_t{1} << 63)) return false;
  out = magnitude == (uint64_t{1} << 63) ? -__INT64_MAX__-1 : -int64_t(magnitude);
  return true;
}
struct phase_timer {
  uint64_t& value; uint64_t start{clock_ns()};
  ~phase_timer() { value = clock_ns()-start; }
};
struct observer {
  rf_sampling_report& report; const memory_budget* memory; const error& problem;
  uint64_t start{clock_ns()};
  ~observer() {
    report.total_ns = clock_ns()-start; report.problem = problem.code; report.problem_offset = problem.offset;
    if (memory) { report.budget_current_bytes = memory->current(); report.budget_peak_bytes = memory->peak(); }
  }
};
template<class Less>
void sort_ids(uint64_t* values, size_t count, Less less) noexcept {
  const auto sift = [&](size_t root, size_t end) noexcept {
    while (root < end/2) {
      auto child = root*2+1;
      if (child+1 < end && less(values[child],values[child+1])) ++child;
      if (!less(values[root],values[child])) break;
      const auto saved=values[root]; values[root]=values[child]; values[child]=saved; root=child;
    }
  };
  for (size_t root=count/2; root; --root) sift(root-1,count);
  for (size_t end=count; end>1; --end) {
    const auto saved=values[0]; values[0]=values[end-1]; values[end-1]=saved; sift(0,end-1);
  }
}
text_ref primary_name(const graph& source, uint64_t id) noexcept {
  const auto& value=source.nodes[id];
  return value.compat_sample_present ? value.compat_sample : value.sample_count ? source.samples[value.samples_begin] : text_ref{};
}
int compare_names(const graph& source, uint64_t a, uint64_t b) noexcept {
  const auto x=primary_name(source,a), y=primary_name(source,b);
  const auto length=x.size<y.size?x.size:y.size;
  for (uint64_t i=0;i<length;++i) {
    const auto p=source.strings[x.offset+i],q=source.strings[y.offset+i];
    if(p!=q)return p<q?-1:1;
  }
  return x.size==y.size?0:x.size<y.size?-1:1;
}
} // namespace

bool rf_sampling_plan::initialize(const graph& source, const load_options& options,
    rf_sampling_objective objective, rf_sampling_report& report, error& err, ogi::stop_token stop) noexcept {
  return initialize(source,options,objective,minimum_sampling_policy::local_edges,report,err,stop);
}
bool rf_sampling_plan::initialize(const graph& source, const load_options& options,
    rf_sampling_objective objective, minimum_sampling_policy policy,
    rf_sampling_report& report, error& err, ogi::stop_token stop) noexcept {
  if (objective != rf_sampling_objective::minimum_sum && objective != rf_sampling_objective::maximum_sum)
    return fail(err,errc::invalid_graph,0,"invalid RF sampling objective");
  if (policy != minimum_sampling_policy::local_edges && policy != minimum_sampling_policy::full_minimum_trees)
    return fail(err,errc::invalid_graph,0,"invalid RF sampling policy");
  report={}; err={}; report.objective=objective; report.policy=policy;
  observer observed{report,options.memory,err};
  if (source_) return fail(err,errc::invalid_graph,0,"RF sampling plan initialized twice");
  if (!options.memory || !options.workers || options.workers>256 ||
      (options.storage!=storage_backend::chain && options.storage!=storage_backend::cdra))
    return fail(err,errc::resource_limit,0,"invalid RF preparation budget or options");
  if (source.nodes.size()>uint64_t(__INT64_MAX__) || source.edges.size()>uint64_t(__INT64_MAX__) ||
      source.nodes.size()>__SIZE_MAX__ || source.edges.size()>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"RF source runtime ID range overflow");
  report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();report.attempted=true;
  const auto cancelled=[&]() noexcept {
    if(!stop.stop_requested())return false;
    report.cancelled=true;return fail(err,errc::unsupported,0,"RF preparation cancelled at a synchronous boundary"),true;
  };
  if(cancelled())return false;
  {phase_timer timer{report.validation_ns};if(!validate_semantics(source,options,err))return false;}
  if(cancelled())return false;
  buffer<int64_t> candidate{*options.memory},weights{*options.memory};
  buffer<uint64_t> counted{*options.memory};
  const auto size=size_t(source.nodes.size());
  const bool retained_ready=candidate.resize(size,err)&&weights.resize(size,err);
  uint64_t signed_slots{};
  if(!checked_add(candidate.capacity(),weights.capacity(),signed_slots)||
     !checked_mul(signed_slots,sizeof(int64_t),report.payload_bytes))
    return fail(err,errc::overflow,0,"RF retained table byte count overflow");
  if(!retained_ready)return false;
  {
    phase_timer timer{report.preparation_ns};
    storage_pool pool{};leaf_set_store sets{};
    buffer<leaf_set_handle> labels{*options.memory,true},operands{*options.memory,true};
    buffer<uint64_t> order{*options.memory,true},below{*options.memory,true},above{*options.memory,true};
    buffer<uint64_t> sums{*options.memory,true},prefix{*options.memory,true};
    leaf_set_workspace workspace{*options.memory};
    struct temporary_observer {
      rf_sampling_report& report;const leaf_set_store& sets;const leaf_set_workspace& workspace;
      const buffer<leaf_set_handle>& labels;const buffer<leaf_set_handle>& operands;
      const buffer<uint64_t>& order;const buffer<uint64_t>& below;const buffer<uint64_t>& above;
      const buffer<uint64_t>& sums;const buffer<uint64_t>& prefix;
      ~temporary_observer(){
        report.temporary_payload_bytes=(labels.capacity()+operands.capacity())*sizeof(leaf_set_handle)+
          (order.capacity()+below.capacity()+above.capacity()+sums.capacity()+prefix.capacity())*sizeof(uint64_t)+workspace.workspace_bytes();
        report.leaf_set_nodes=sets.stored_nodes();report.leaf_set_bytes=sets.stored_node_bytes();report.leaf_set_index_bytes=sets.index_bytes();
      }
    } temporary{report,sets,workspace,labels,operands,order,below,above,sums,prefix};
    if(!pool.initialize(*options.memory,options.storage,err)||!sets.initialize(*options.memory,pool,err,options.force_hash_collisions)||
       !labels.resize(size,err)||!order.reserve(size,err)||!below.resize(size,err)||!above.resize(size,err))return false;
    uint64_t max_clades{};
    for(uint64_t id=0;id<source.nodes.size();++id){
      if(cancelled())return false;
      const auto& n=source.nodes[id];uint64_t groups{};
      for(uint64_t begin=0;begin<n.outgoing_count;){
        ++groups;const auto clade=source.edges[source.outgoing[n.outgoing_begin+begin]].clade;
        do{++begin;}while(begin<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+begin]].clade==clade);
      }
      if(groups>max_clades)max_clades=groups;
      if(n.kind!=node_kind::leaf)continue;
      if(n.samples_begin>source.samples.size()||n.sample_count>source.samples.size()-n.samples_begin)
        return fail(err,errc::invalid_graph,id,"RF leaf sample range is invalid");
      const auto name=primary_name(source,id);
      if(!name.size)return fail(err,errc::unsupported,id,"RF sampling requires nonempty scalar leaf names");
      if(name.offset>source.strings.size()||name.size>source.strings.size()-name.offset)
        return fail(err,errc::invalid_graph,id,"RF leaf name range is invalid");
      if(!order.push(id,err))return false;
    }
    sort_ids(order.data(),order.size(),[&](uint64_t a,uint64_t b){return compare_names(source,a,b)<0;});
    for(size_t i=0;i<order.size();++i){
      if(i&&!compare_names(source,order[i-1],order[i]))
        return fail(err,errc::unsupported,order[i],"RF sampling requires unique scalar leaf names");
      if(!sets.singleton(i,labels[size_t(order[i])],err))return false;
    }
    if(max_clades>=__SIZE_MAX__)return fail(err,errc::overflow,0,"RF sibling scratch size overflow");
    if(!operands.reserve(size_t(max_clades),err)||!sums.resize(size_t(max_clades),err)||
       !prefix.resize(size_t(max_clades)+1,err)||(max_clades>1&&!workspace.reserve(size_t(max_clades),err)))return false;
    for(uint64_t remaining=source.topological.size();remaining;--remaining){
      if(cancelled())return false;
      const auto id=source.topological[remaining-1];const auto& n=source.nodes[id];
      operands.clear();uint64_t product=1;
      for(uint64_t begin=0;begin<n.outgoing_count;){
        const auto clade=source.edges[source.outgoing[n.outgoing_begin+begin]].clade;
        auto end=begin+1;
        while(end<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+end]].clade==clade)++end;
        const auto leaves=labels[size_t(source.edges[source.outgoing[n.outgoing_begin+begin]].child)];uint64_t sum{};
        for(auto at=begin;at<end;++at){
          const auto edge_id=source.outgoing[n.outgoing_begin+at];const auto child=source.edges[edge_id].child;
          if(!sets.exact_equal(leaves,labels[size_t(child)]))return fail(err,errc::invalid_graph,edge_id,"RF clade alternatives change descendant identities");
          if(!checked_add(sum,below[size_t(child)],sum))return fail(err,errc::overflow,edge_id,"RF all-tree clade count overflow");
        }
        if(!checked_mul(product,sum,product))return fail(err,errc::overflow,id,"RF all-tree product count overflow");
        if(!operands.push(leaves,err))return false;
        begin=end;
      }
      below[size_t(id)]=product;
      if(n.kind!=node_kind::leaf){
        bool overlap{};if(!sets.unite_many(operands.data(),operands.size(),workspace,labels[size_t(id)],overlap,err))return false;
        if(overlap)return fail(err,errc::invalid_graph,id,"RF clades overlap descendant identities");
      }
    }
    report.represented_trees=below[size_t(source.root)];
    if(report.represented_trees>uint64_t(__INT64_MAX__))return fail(err,errc::overflow,source.root,"RF represented-tree signed range overflow");
    above[size_t(source.root)]=1;
    for(uint64_t at=0;at<source.topological.size();++at){
      if(cancelled())return false;
      const auto id=source.topological[at];const auto& n=source.nodes[id];size_t groups{};
      for(uint64_t begin=0;begin<n.outgoing_count;){
        const auto clade=source.edges[source.outgoing[n.outgoing_begin+begin]].clade;uint64_t sum{};
        do{
          const auto edge_id=source.outgoing[n.outgoing_begin+begin];
          if(!checked_add(sum,below[size_t(source.edges[edge_id].child)],sum))return fail(err,errc::overflow,edge_id,"RF sibling clade count overflow");
          ++begin;
        }while(begin<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+begin]].clade==clade);
        sums[groups++]=sum;
      }
      prefix[0]=1;
      for(size_t group=0;group<groups;++group)
        if(!checked_mul(prefix[group],sums[group],prefix[group+1]))return fail(err,errc::overflow,id,"RF sibling prefix count overflow");
      uint64_t suffix=1;auto end=n.outgoing_count;
      for(size_t group=groups;group;--group){
        const auto clade=source.edges[source.outgoing[n.outgoing_begin+end-1]].clade;auto begin=end-1;
        while(begin&&source.edges[source.outgoing[n.outgoing_begin+begin-1]].clade==clade)--begin;
        uint64_t outside{};
        if(!checked_mul(prefix[group-1],suffix,outside)||!checked_mul(outside,above[size_t(id)],outside))
          return fail(err,errc::overflow,id,"RF above-tree sibling product overflow");
        for(auto edge_at=begin;edge_at<end;++edge_at){
          const auto edge_id=source.outgoing[n.outgoing_begin+edge_at];auto& value=above[size_t(source.edges[edge_id].child)];
          if(!checked_add(value,outside,value))return fail(err,errc::overflow,edge_id,"RF above-tree sum overflow");
        }
        if(!checked_mul(suffix,sums[group-1],suffix))return fail(err,errc::overflow,id,"RF sibling suffix count overflow");
        end=begin;
      }
    }
    order.clear();
    for(uint64_t id=0;id<source.nodes.size();++id)if(id!=source.root&&!order.push(id,err))return false;
    sort_ids(order.data(),order.size(),[&](uint64_t a,uint64_t b){return labels[size_t(a)].id<labels[size_t(b)].id;});
    for(size_t begin=0;begin<order.size();){
      if(cancelled())return false;
      auto end=begin+1;while(end<order.size()&&labels[size_t(order[begin])].id==labels[size_t(order[end])].id)++end;
      uint64_t occurrences{};
      for(auto at=begin;at<end;++at){
        const auto id=order[at];uint64_t count{};
        if(!checked_mul(above[size_t(id)],below[size_t(id)],count)||!checked_add(occurrences,count,occurrences))
          return fail(err,errc::overflow,id,"RF clade occurrence count overflow");
      }
      int64_t edge_cost{};
      if(!contribution(report.represented_trees,occurrences,edge_cost)||occurrences>uint64_t(__INT64_MAX__)||
         !signed_add(report.shift_sum,int64_t(occurrences),report.shift_sum))
        return fail(err,errc::overflow,order[begin],"RF contribution or shift signed range overflow");
      for(auto at=begin;at<end;++at)weights[size_t(order[at])]=edge_cost;
      begin=end;
    }
  } // ALL temporary sets, counts, ordering and sibling scratch retire here.
  {
    phase_timer timer{report.dp_ns};
    for(uint64_t remaining=source.topological.size();remaining;--remaining){
      if(cancelled())return false;
      const auto id=source.topological[remaining-1];const auto& n=source.nodes[id];int64_t total{};++report.dp_nodes;
      for(uint64_t begin=0;begin<n.outgoing_count;){
        const auto clade=source.edges[source.outgoing[n.outgoing_begin+begin]].clade;bool first=true;int64_t best{};++report.dp_clades;
        do{
          const auto edge_id=source.outgoing[n.outgoing_begin+begin];const auto child=source.edges[edge_id].child;int64_t cost{};++report.dp_edges;
          if(!signed_add(weights[size_t(child)],candidate[size_t(child)],cost))return fail(err,errc::overflow,edge_id,"RF edge DP signed range overflow");
          if(first||(objective==rf_sampling_objective::maximum_sum?cost>best:cost<best)){best=cost;first=false;}
          ++begin;
        }while(begin<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+begin]].clade==clade);
        if(!signed_add(total,best,total))return fail(err,errc::overflow,id,"RF clade DP signed range overflow");
      }
      candidate[size_t(id)]=total;
    }
  }
  report.optimal_unshifted_sum=candidate[size_t(source.root)];
  if(!signed_add(report.optimal_unshifted_sum,report.shift_sum,report.optimal_sum))return fail(err,errc::overflow,source.root,"RF natural optimum signed range overflow");
  if(policy==minimum_sampling_policy::full_minimum_trees){
    phase_timer timer{report.count_ns};
    const bool count_ready=counted.resize(size,err);
    if(!checked_mul(counted.capacity(),sizeof(uint64_t),report.count_payload_bytes))return fail(err,errc::overflow,0,"RF optimum count payload overflow");
    if(!count_ready)return false;
    counted[size_t(source.root)]=1;
    // Mark only optimal families, reusing the count table before bottom-up counts.
    for(uint64_t at=0;at<source.topological.size();++at){
      if(cancelled())return false;
      const auto id=source.topological[at];if(!counted[size_t(id)])continue;const auto& n=source.nodes[id];
      for(uint64_t begin=0;begin<n.outgoing_count;){
        const auto clade=source.edges[source.outgoing[n.outgoing_begin+begin]].clade;auto end=begin+1;
        while(end<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+end]].clade==clade)++end;
        bool first=true;int64_t best{};
        for(auto edge_at=begin;edge_at<end;++edge_at){
          const auto child=source.edges[source.outgoing[n.outgoing_begin+edge_at]].child;int64_t cost{};
          if(!signed_add(weights[size_t(child)],candidate[size_t(child)],cost))return fail(err,errc::overflow,child,"RF count edge signed range overflow");
          if(first||(objective==rf_sampling_objective::maximum_sum?cost>best:cost<best)){best=cost;first=false;}
        }
        for(auto edge_at=begin;edge_at<end;++edge_at){const auto child=source.edges[source.outgoing[n.outgoing_begin+edge_at]].child;
          int64_t cost{};if(!signed_add(weights[size_t(child)],candidate[size_t(child)],cost))return fail(err,errc::overflow,child,"RF count mark signed range overflow");
          if(cost==best)counted[size_t(child)]=1;}
        begin=end;
      }
    }
    for(uint64_t remaining=source.topological.size();remaining;--remaining){
      if(cancelled())return false;
      const auto id=source.topological[remaining-1];if(!counted[size_t(id)])continue;const auto& n=source.nodes[id];uint64_t product=1;++report.count_nodes;
      for(uint64_t begin=0;begin<n.outgoing_count;){
        const auto clade=source.edges[source.outgoing[n.outgoing_begin+begin]].clade;auto end=begin+1;
        while(end<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+end]].clade==clade)++end;
        bool first=true;int64_t best{};++report.count_clades;
        for(auto edge_at=begin;edge_at<end;++edge_at){const auto child=source.edges[source.outgoing[n.outgoing_begin+edge_at]].child;int64_t cost{};++report.count_edges;
          if(!signed_add(weights[size_t(child)],candidate[size_t(child)],cost))return fail(err,errc::overflow,child,"RF optimum count edge signed range overflow");
          if(first||(objective==rf_sampling_objective::maximum_sum?cost>best:cost<best)){best=cost;first=false;}}
        uint64_t sum{};
        for(auto edge_at=begin;edge_at<end;++edge_at){const auto child=source.edges[source.outgoing[n.outgoing_begin+edge_at]].child;int64_t cost{};++report.count_edges;
          if(!signed_add(weights[size_t(child)],candidate[size_t(child)],cost))return fail(err,errc::overflow,child,"RF optimum count signed range overflow");
          if(cost==best&&(!counted[size_t(child)]||!checked_add(sum,counted[size_t(child)],sum)))return fail(err,errc::overflow,child,"RF optimum clade count overflow");}
        if(!checked_mul(product,sum,product))return fail(err,errc::overflow,id,"RF optimum product count overflow");
        begin=end;
      }
      counted[size_t(id)]=product;
    }
    report.optimal_trees=counted[size_t(source.root)];
  }
  if(cancelled())return false;
  costs_=static_cast<buffer<int64_t>&&>(candidate);contributions_=static_cast<buffer<int64_t>&&>(weights);counts_=static_cast<buffer<uint64_t>&&>(counted);
  objective_=objective;policy_=policy;represented_trees_=report.represented_trees;shift_sum_=report.shift_sum;memory_=options.memory;source_=&source;
  report.prepared=true;return true;
}
} // namespace ogi_phylo
