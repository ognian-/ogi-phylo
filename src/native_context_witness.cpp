#include "native_context_witness_internal.hpp"
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo::native_context_detail {
namespace {constexpr uint64_t none=__UINT64_MAX__;bool finite(uint64_t x) noexcept{return x&&x!=none;}}
bool context_work::account(uint64_t amount) noexcept {
  if(spent>limit||amount>limit-spent){limited=true;return fail(problem,errc::resource_limit,spent,"native context preparation WORK exhausted");}
  spent+=amount;return true;
}
bool context_work::take(uint64_t amount) noexcept {
  return (!stop.stop_requested()||fail(problem,errc::resource_limit,spent,"native context preparation cancelled"))&&account(amount);
}
text_ref context_name(const graph& g,uint64_t id) noexcept {
  if(id>=g.nodes.size())return {};const auto& n=g.nodes[id];
  return n.sample_count?(n.samples_begin<g.samples.size()?g.samples[n.samples_begin]:text_ref{}):n.compat_sample;
}
bool compare_context_text(const graph& a,text_ref x,const graph& b,text_ref y,int& order,context_work& work) noexcept {
  if(x.offset>a.strings.size()||x.size>a.strings.size()-x.offset||y.offset>b.strings.size()||y.size>b.strings.size()-y.offset)
    return fail(work.problem,errc::invalid_graph,0,"native context text extent is invalid");
  if(!work.take())return false;
  for(uint64_t i=0;i<(x.size<y.size?x.size:y.size);++i){
    if(!work.take())return false;const auto u=a.strings[x.offset+i],v=b.strings[y.offset+i];
    if(u!=v){order=u<v?-1:1;return true;}
  }
  order=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
namespace {
struct name_order {const graph& whole;const rs_tree& observations;context_work& work;bool logical;};
bool compare_names(void* opaque,uint64_t a,uint64_t b,int& order) noexcept {
  auto& s=*static_cast<name_order*>(opaque);
  if(!s.logical)return compare_context_text(s.whole,context_name(s.whole,a),s.whole,context_name(s.whole,b),order,s.work);
  const auto x=s.observations.name(a),y=s.observations.name(b);if(!s.work.take())return false;
  for(size_t i=0;i<(x.size<y.size?x.size:y.size);++i){if(!s.work.take())return false;if(x.data[i]!=y.data[i]){order=x.data[i]<y.data[i]?-1:1;return true;}}
  order=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
bool compare_logical(const graph& g,uint64_t id,const rs_tree& observations,uint64_t logical,int& order,context_work& work) noexcept {
  const auto x=context_name(g,id);const auto y=observations.name(logical);
  if(x.offset>g.strings.size()||x.size>g.strings.size()-x.offset)return fail(work.problem,errc::invalid_graph,id,"native context leaf name extent is invalid");
  if(!work.take())return false;
  for(uint64_t i=0;i<(x.size<y.size?x.size:y.size);++i){if(!work.take())return false;const auto a=g.strings[x.offset+i],b=y.data[i];if(a!=b){order=a<b?-1:1;return true;}}
  order=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
}
bool prepare_context_observations(const graph& whole,memory_budget& owner,memory_budget& scratch,
    native_context_witness_limits limits,rs_tree& observations,buffer<uint64_t>& logical,buffer<uint64_t>& sorted,
    native_context_witness_report& report,error& problem,ogi::stop_token stop) noexcept {
  context_work work{limits.max_work,report.work,problem,stop};
  if(!work.take(0))return false;
  if(whole.nodes.size()>limits.max_nodes)return fail(problem,errc::resource_limit,whole.nodes.size(),"native context whole node cap exceeded");
  const load_options intake{.memory=&owner,.max_nodes=limits.max_nodes,.max_edges=whole.edges.size()};validation_metrics valid{};
  if(!validate_semantics(whole,intake,problem,&valid)||!valid.tree_fast_path||whole.root>=whole.nodes.size()||
     whole.nodes[whole.root].kind!=node_kind::ua||whole.nodes[whole.root].outgoing_count!=1)
    return problem.code!=errc::none?false:fail(problem,errc::unsupported,0,"native context whole requires one ordinary TREE UA");
  rs_score_metrics observed{};
  const bool initialized=observations.initialize(whole,intake,{limits.max_work-report.work},observed,problem);
  if(!work.account(observed.work))return false;report.observation_work=observed.work;
  if(!initialized||!work.take(0))return false;
  report.nodes=whole.nodes.size();report.columns=observations.site_count();report.classes=observations.class_count();report.leaves=observations.leaf_count();
  if(report.classes>limits.max_classes)return fail(problem,errc::resource_limit,report.classes,"native context whole class cap exceeded");
  const auto began=report.work;
  struct join_footer {native_context_witness_report& report;uint64_t began;~join_footer(){report.join_work=report.work-began;}} observed_join{report,began};
  if(!logical.resize(whole.nodes.size(),problem))return false;
  for(uint64_t id=0;id<whole.nodes.size();++id){
    if(!work.take())return false;logical[size_t(id)]=none;const auto& n=whole.nodes[id];
    if(n.kind!=node_kind::leaf)continue;
    if(n.sample_count>1||(!n.sample_count&&(!n.compat_sample_present||!n.compat_sample.size)))
      return fail(problem,errc::unsupported,id,"native context requires singly named uncondensed leaves");
    if(!sorted.push(id,problem))return false;
  }
  if(sorted.size()!=observations.leaf_count())return fail(problem,errc::unsupported,0,"native context logical leaf count differs");
  buffer<uint64_t> order{scratch,true};if(!order.resize(sorted.size(),problem))return false;
  for(uint64_t i=0;i<order.size();++i){if(!work.take())return false;order[size_t(i)]=i;}
  name_order runtime{whole,observations,work,false},names{whole,observations,work,true};
  if(!ogi::fallible_sort_u64(sorted.data(),sorted.size(),compare_names,&runtime)||
     !ogi::fallible_sort_u64(order.data(),order.size(),compare_names,&names))return false;
  for(size_t i=0;i<sorted.size();++i){
    int relation{};
    if(i){
      if(!compare_names(&runtime,sorted[i-1],sorted[i],relation))return false;
      if(!relation)return fail(problem,errc::unsupported,sorted[i],"native context repeats a terminal name");
      if(!compare_names(&names,order[i-1],order[i],relation))return false;
      if(!relation)return fail(problem,errc::unsupported,order[i],"native context repeats an observation name");
    }
    if(!compare_logical(whole,sorted[i],observations,order[i],relation,work))return false;
    if(relation)return fail(problem,errc::invalid_graph,sorted[i],"native context original terminal not found");
    logical[size_t(sorted[i])]=order[i];
  }
  return true;
}
witness_data::witness_data(const graph& g,memory_budget& memory) noexcept:
  whole{g},owner{memory},logical{memory,true},sorted{memory,true},parent{memory,true},depth{memory,true},counts{memory,true}{}
bool witness_data::initialize(memory_budget& scratch,native_context_witness_limits limits,error& problem,ogi::stop_token stop) noexcept {
  report.attempted=true;max_nodes=limits.max_nodes;const auto began=clock_ns();
  if(!prepare_context_observations(whole,owner,scratch,limits,observations,logical,sorted,report,problem,stop)){
    report.prepare_ns=clock_ns()-began;report.cancelled=stop.stop_requested();return false;
  }
  context_work work{limits.max_work,report.work,problem,stop};const auto index_begin=report.work;
  const auto okay=[&]() noexcept {
    if(!parent.resize(whole.nodes.size(),problem)||!depth.resize(whole.nodes.size(),problem)||!counts.resize(whole.nodes.size(),problem))return false;
    for(const auto id:whole.topological){
      if(!work.take())return false;
      if(id==whole.root){parent[size_t(id)]=none;continue;}
      const auto& n=whole.nodes[id];if(n.incoming_count!=1)return fail(problem,errc::invalid_graph,id,"native context ancestry requires a TREE");
      const auto p=whole.edges[whole.incoming[n.incoming_begin]].parent;parent[size_t(id)]=p;depth[size_t(id)]=depth[size_t(p)]+1;
    }
    for(size_t at=whole.topological.size();at-- >0;){
      if(!work.take())return false;const auto id=whole.topological[at];const auto& n=whole.nodes[id];
      if(n.kind==node_kind::leaf)counts[size_t(id)]=1;
      else for(uint64_t j=0;j<n.outgoing_count;++j){
        if(!work.take())return false;const auto child=whole.edges[whole.outgoing[n.outgoing_begin+j]].child;
        if(!checked_add(counts[size_t(id)],counts[size_t(child)],counts[size_t(id)]))return fail(problem,errc::overflow,id,"native context leaf count overflows");
      }
    }
    return true;
  }();
  report.index_work=report.work-index_begin;report.prepare_ns=clock_ns()-began;report.cancelled=stop.stop_requested();
  ready=report.prepared=okay;return okay;
}
bool witness_data::find_leaf(const graph& part,uint64_t leaf,uint64_t& result,context_work& work) const noexcept {
  if(leaf>=part.nodes.size()||part.nodes[leaf].kind!=node_kind::leaf||part.nodes[leaf].sample_count>1||
     (!part.nodes[leaf].sample_count&&(!part.nodes[leaf].compat_sample_present||!part.nodes[leaf].compat_sample.size)))
    return fail(work.problem,errc::invalid_graph,leaf,"native context part leaf is not singly named");
  const auto wanted=context_name(part,leaf);uint64_t low{},high=sorted.size();int relation{};
  while(low<high){const auto mid=low+(high-low)/2;if(!compare_context_text(whole,context_name(whole,sorted[size_t(mid)]),part,wanted,relation,work))return false;if(relation<0)low=mid+1;else high=mid;}
  if(low==sorted.size())return fail(work.problem,errc::invalid_graph,leaf,"native context part taxon absent from whole witness");
  const auto id=sorted[size_t(low)];
  if(!compare_context_text(whole,context_name(whole,id),part,wanted,relation,work))return false;
  if(relation)return fail(work.problem,errc::invalid_graph,leaf,"native context part taxon absent from whole witness");
  uint64_t cells{};if(!checked_add(whole.nodes[id].genome.count,part.nodes[leaf].genome.count,cells)||!checked_add(cells,1,cells))return fail(work.problem,errc::overflow,leaf,"native context leaf comparison overflows");
  int comparison{};if(!work.take(cells)||!whole.genome_storage.compare(whole.nodes[id].genome,part.genome_storage,part.nodes[leaf].genome,comparison,work.problem))return false;
  if(comparison)return fail(work.problem,errc::invalid_graph,leaf,"native context part original genome differs");
  result=id;return true;
}
bool witness_data::match_clade(const graph& part,memory_budget& query,uint64_t max_work,uint64_t& spent,uint64_t& carrier,error& problem,ogi::stop_token stop) const noexcept {
  spent=0;carrier=none;problem={};
  if(!ready||!part.finalized||!part.memory||&query==part.memory||&query==whole.memory||&query==&owner||!finite(max_work)||part.nodes.size()>max_nodes)
    return fail(problem,errc::invalid_graph,0,"native context clade match needs prepared whole and bounded independent query");
  context_work work{max_work,spent,problem,stop};int relation{};
  if(!compare_context_text(whole,whole.reference_id,part,part.reference_id,relation,work)||relation)
    return problem.code!=errc::none?false:fail(problem,errc::invalid_graph,0,"native context part reference identity differs");
  if(!compare_context_text(whole,whole.reference_sequence,part,part.reference_sequence,relation,work)||relation)
    return problem.code!=errc::none?false:fail(problem,errc::invalid_graph,0,"native context part reference sequence differs");
  buffer<uint8_t> seen{query,true};if(!seen.resize(whole.nodes.size(),problem))return false;
  uint64_t lca=none,leaves{};
  for(uint64_t id=0;id<part.nodes.size();++id){
    if(!work.take())return false;if(part.nodes[id].kind!=node_kind::leaf)continue;uint64_t node{};
    if(!find_leaf(part,id,node,work))return false;
    if(seen[size_t(node)])return fail(problem,errc::invalid_graph,node,"native context part repeats a taxon");
    seen[size_t(node)]=1;++leaves;if(lca==none){lca=node;continue;}
    while(depth[size_t(node)]>depth[size_t(lca)]){if(!work.take())return false;node=parent[size_t(node)];}
    while(depth[size_t(lca)]>depth[size_t(node)]){if(!work.take())return false;lca=parent[size_t(lca)];}
    while(node!=lca){if(!work.take())return false;node=parent[size_t(node)];lca=parent[size_t(lca)];}
  }
  if(leaves<2||lca==none||lca==whole.root||whole.nodes[lca].kind!=node_kind::inner||leaves==sorted.size()||counts[size_t(lca)]!=leaves)
    return fail(problem,errc::unsupported,lca,"native context part has no exact proper whole carrier");
  carrier=lca;return true;
}
bool witness_data::match_clade(const graph& source,uint64_t source_root,memory_budget& query,uint64_t max_work,
    uint64_t& spent,uint64_t& carrier,error& problem,ogi::stop_token stop) const noexcept {
  spent=0;carrier=none;problem={};
  if(!ready||!source.finalized||!source.memory||source_root>=source.nodes.size()||source.nodes.size()>max_nodes||
     &query==source.memory||&query==whole.memory||&query==&owner||!finite(query.limit())||!finite(max_work))
    return fail(problem,errc::invalid_graph,source_root,"native context Source clade match needs prepared whole and bounded independent query");
  context_work work{max_work,spent,problem,stop};int relation{};
  if(!compare_context_text(whole,whole.reference_id,source,source.reference_id,relation,work)||relation)
    return problem.code!=errc::none?false:fail(problem,errc::invalid_graph,0,"native context Source reference identity differs");
  if(!compare_context_text(whole,whole.reference_sequence,source,source.reference_sequence,relation,work)||relation)
    return problem.code!=errc::none?false:fail(problem,errc::invalid_graph,0,"native context Source reference sequence differs");
  // Bitmaps only record visits; no Source node, internal genome or score is
  // copied. Initialize scratch under the same meter as the reachable walk.
  buffer<uint64_t> reached{query,true},seen{query,true},pending{query,true};
  const auto source_words=source.nodes.size()/64+(source.nodes.size()%64!=0);
  const auto whole_words=whole.nodes.size()/64+(whole.nodes.size()%64!=0);
  if(!reached.reserve(source_words,problem)||!seen.reserve(whole_words,problem))return false;
  for(size_t i=0;i<source_words;++i)if(!work.take()||!reached.push(0,problem))return false;
  for(size_t i=0;i<whole_words;++i)if(!work.take()||!seen.push(0,problem))return false;
  if(!work.take()||!pending.push(source_root,problem))return false;
  reached[size_t(source_root/64)]|=uint64_t{1}<<(source_root%64);
  uint64_t lca=none,leaves{};
  while(!pending.empty()){
    if(!work.take())return false;const auto id=pending[pending.size()-1];pending.pop();const auto& n=source.nodes[id];
    if(n.outgoing_begin>source.outgoing.size()||n.outgoing_count>source.outgoing.size()-n.outgoing_begin)
      return fail(problem,errc::invalid_graph,id,"native context Source outgoing extent is invalid");
    if(n.kind==node_kind::leaf){
      if(n.outgoing_count)return fail(problem,errc::invalid_graph,id,"native context Source terminal has children");
      uint64_t node{};if(!find_leaf(source,id,node,work))return false;
      const auto bit=uint64_t{1}<<(node%64);auto& names=seen[size_t(node/64)];
      if(names&bit)return fail(problem,errc::invalid_graph,node,"native context Source repeats a taxon");
      names|=bit;++leaves;if(lca==none){lca=node;continue;}
      while(depth[size_t(node)]>depth[size_t(lca)]){if(!work.take())return false;node=parent[size_t(node)];}
      while(depth[size_t(lca)]>depth[size_t(node)]){if(!work.take())return false;lca=parent[size_t(lca)];}
      while(node!=lca){if(!work.take())return false;node=parent[size_t(node)];lca=parent[size_t(lca)];}
      continue;
    }
    for(uint64_t j=0;j<n.outgoing_count;++j){
      if(!work.take())return false;const auto edge_id=source.outgoing[n.outgoing_begin+j];
      if(edge_id>=source.edges.size())return fail(problem,errc::invalid_graph,id,"native context Source outgoing edge is invalid");
      const auto& e=source.edges[edge_id];
      if(e.parent!=id||e.child>=source.nodes.size())return fail(problem,errc::invalid_graph,edge_id,"native context Source outgoing endpoint is invalid");
      const auto bit=uint64_t{1}<<(e.child%64);auto& visited=reached[size_t(e.child/64)];
      if(visited&bit)continue;
      if(!pending.push(e.child,problem))return false;visited|=bit;
    }
  }
  if(leaves<2||lca==none||lca==whole.root||whole.nodes[lca].kind!=node_kind::inner||leaves==sorted.size()||counts[size_t(lca)]!=leaves)
    return fail(problem,errc::unsupported,lca,"native context Source has no exact proper whole carrier");
  if(!work.take(0))return false;carrier=lca;return true;
}
} // namespace ogi_phylo::native_context_detail

namespace ogi_phylo {
native_context_witness::~native_context_witness(){reset();}
void native_context_witness::reset() noexcept {if(data_){data_->~witness_data();memory_->deallocate(data_);}data_=nullptr;memory_=nullptr;checked_baseline_=false;checked_total_=checked_ua_=0;}
bool native_context_witness::usable() const noexcept {return data_&&data_->ready;}
bool native_context_witness::is_for(const graph& value) const noexcept {return usable()&&&data_->whole==&value;}
bool native_context_witness::initialize(const graph& whole,memory_budget& owner,memory_budget& scratch,native_context_witness_limits limits,
    native_context_witness_report& report,error& problem,ogi::stop_token stop) noexcept {
  report={};problem={};const auto finite=[](uint64_t n) noexcept{return n&&n!=__UINT64_MAX__;};
  if(data_||!whole.finalized||!whole.memory||&owner==whole.memory||&scratch==whole.memory||&owner==&scratch||!finite(owner.limit())||!finite(scratch.limit())||
     !finite(limits.max_nodes)||!finite(limits.max_classes)||!finite(limits.max_work))return fail(problem,errc::invalid_graph,0,"native context shared witness needs finite distinct providers and unused owner");
  report.attempted=true;auto* allocation=owner.allocate(sizeof(native_context_detail::witness_data),problem);if(!allocation)return false;
  memory_=&owner;data_=::new(allocation)native_context_detail::witness_data{whole,owner};
  const bool okay=data_->initialize(scratch,limits,problem,stop);report=data_->report;if(!okay)reset();return okay;
}
bool native_context_witness::match_clade(const graph& local,memory_budget& query,uint64_t max_work,uint64_t& work,uint64_t& carrier,error& problem,ogi::stop_token stop) const noexcept {
  if(!usable()){work=0;carrier=__UINT64_MAX__;return fail(problem,errc::invalid_graph,0,"native context shared witness is unavailable");}
  return data_->match_clade(local,query,max_work,work,carrier,problem,stop);
}
bool native_context_witness::match_clade(const graph& source,uint64_t source_root,memory_budget& query,uint64_t max_work,
    uint64_t& work,uint64_t& carrier,error& problem,ogi::stop_token stop) const noexcept {
  if(!usable()){work=0;carrier=__UINT64_MAX__;return fail(problem,errc::invalid_graph,0,"native context shared witness is unavailable");}
  return data_->match_clade(source,source_root,query,max_work,work,carrier,problem,stop);
}
} // namespace ogi_phylo
