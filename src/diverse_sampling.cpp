#include <ogi_phylo/diverse_sampling.hpp>
#include <ogi_phylo/leaf_set.hpp>
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
diverse_budget_metrics observe(const memory_budget& m) noexcept {
  return {m.limit(),m.current(),m.peak(),m.scratch_peak(),m.allocation_count(),m.tracked_copy_bytes()};
}
text_ref name(const graph& source,uint64_t id) noexcept {const auto& n=source.nodes[id];
  return n.compat_sample_present?n.compat_sample:n.sample_count?source.samples[n.samples_begin]:text_ref{};}
int compare(const graph& source,uint64_t a,uint64_t b) noexcept {const auto x=name(source,a),y=name(source,b);
  for(uint64_t i=0;i<x.size&&i<y.size;++i){const auto p=source.strings[x.offset+i],q=source.strings[y.offset+i];if(p!=q)return p<q?-1:1;}
  return x.size==y.size?0:x.size<y.size?-1:1;}
bool fresh(const graph& g) noexcept {return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&
  !g.alleles.size()&&!g.strings.size()&&!g.samples.size()&&!g.annotations.size();}
bool valid_graph_options(const load_options& o) noexcept {return o.workers&&o.workers<=256&&o.max_nodes&&o.max_edges&&
  (o.storage==storage_backend::chain||o.storage==storage_backend::cdra)&&
  (o.genomes==genome_mode::shared||o.genomes==genome_mode::copied);}
bool boundary(const graph& source,const load_options& o,error& e) noexcept {const auto b=o.root_boundary;
  if(!b.storage&&!b.genome.id&&!b.genome.count)return true;
  if(!b.storage)return fail(e,errc::invalid_graph,0,"diverse boundary needs its genome store");
  int order{};
  if(!source.genome_storage.compare(source.nodes[source.root].genome,*b.storage,b.genome,order,e))return false;
  return !order||fail(e,errc::unsupported,0,"diverse extraction cannot replace SOURCE UA");}
struct candidate {uint64_t id{},begin{},count{},score{},total{},nearest{none},sum{};bool selected{};};
bool increase(uint64_t& value,uint64_t amount,error& e) noexcept {
  return checked_add(value,amount,value)||fail(e,errc::overflow,0,"diverse observation/arithmetic overflow");
}
}

bool extract_diverse_trees(const graph& source,const diverse_sampling_options& requested,
    diverse_sampling_job* jobs,size_t capacity,diverse_sampling_report& report,error& err) noexcept {
  const auto options=requested;const auto began=clock_ns();uint64_t keep=options.keep_target,last{},reservation{};
  const auto k=options.requested_trees;
  if(!k||!options.pool_size||options.pool_size<k)
    return fail(err,errc::resource_limit,0,"diverse POOL must cover positive requested count");
  if(!keep){if(!checked_mul(k,2,keep))return fail(err,errc::overflow,0,"diverse default KEEP overflows");if(keep<20)keep=20;}
  if(keep<k)return fail(err,errc::resource_limit,0,"diverse KEEP must be at least COUNT");
  if(!checked_add(options.start,options.pool_size-1,last)||k>__SIZE_MAX__/sizeof(diverse_sampling_job)||
     options.pool_size>__SIZE_MAX__/sizeof(candidate)||options.pool_size>__SIZE_MAX__/sizeof(uint64_t))
    return fail(err,errc::overflow,0,"diverse logical range or metadata plan overflows");
  if(!jobs||k>capacity)return fail(err,errc::invalid_graph,0,"diverse output span does not cover requested count");
  if(!source.finalized||!source.memory||source.root>=source.nodes.size())return fail(err,errc::invalid_graph,0,"diverse extraction needs a finalized SOURCE");
  if(!options.memory||options.memory==source.memory||(options.graphs.memory&&options.graphs.memory!=options.memory)||
     !valid_graph_options(options.graphs)||!options.working_bytes||!options.score_bytes||!options.aggregate_owned_bytes)
    return fail(err,errc::invalid_graph,0,"invalid diverse controller/working/score plan");
  const auto& a=options.algorithm;
  if(!a.tile_sites||(a.genome_access!=fitch_genome_access::point&&a.genome_access!=fitch_genome_access::stream&&
     a.genome_access!=fitch_genome_access::stream_events&&a.genome_access!=fitch_genome_access::stream_bulk)||
     (a.emission!=fitch_emission::two_pass&&a.emission!=fitch_emission::transition_journal))
    return fail(err,errc::invalid_graph,0,"invalid diverse Fitch options");
  if(!boundary(source,options.graphs,err))return false;
  if(!checked_add(source.memory->current(),options.memory->limit(),reservation)||
     !checked_add(reservation,options.working_bytes,reservation)||!checked_add(reservation,options.score_bytes,reservation))
    return fail(err,errc::overflow,0,"diverse aggregate plan overflows");
  for(size_t i=0;i<size_t(k);++i){const auto& job=jobs[i];
    if(!job.output||job.output==&source||!fresh(*job.output)||!job.options.memory||!job.options.memory->limit()||
       job.options.memory==source.memory||job.options.memory==options.memory||!valid_graph_options(job.options))
      return fail(err,errc::invalid_graph,i,"diverse outputs require fresh graphs and distinct private budgets");
    for(size_t j=0;j<i;++j)if(job.output==jobs[j].output||job.options.memory==jobs[j].options.memory)
      return fail(err,errc::invalid_graph,i,"diverse output owners must be distinct");
    if(!boundary(source,job.options,err))return false;
    if(!checked_add(reservation,job.options.memory->limit(),reservation))return fail(err,errc::overflow,i,"diverse aggregate output plan overflows");
  }
  if(reservation>options.aggregate_owned_bytes)return fail(err,errc::resource_limit,0,"diverse aggregate limits exceed capacity");
  report={};err={};report.attempted=true;report.requested_trees=k;report.pool_size=options.pool_size;
  report.effective_keep=keep;report.aggregate_reserved_bytes=reservation;
  for(size_t i=0;i<size_t(k);++i){const auto output=jobs[i].output;const auto graph_options=jobs[i].options;jobs[i]={};jobs[i].output=output;jobs[i].options=graph_options;}
  memory_budget working{options.working_bytes},score{options.score_bytes};
  const auto cancelled=[&]() noexcept {if(!options.cancellation.stop_requested())return false;report.cancelled=true;
    fail(err,errc::unsupported,0,"diverse extraction cancelled at a synchronous boundary");return true;};
  const bool completed=[&]() noexcept {
    if(cancelled())return false;
    auto prepare=options.graphs;prepare.memory=options.memory;
    prepare.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    mutation_record_plan plan{};tree_sampler sampler{};
    if(!plan.initialize(source,prepare,report.preparation,err,options.cancellation)||!sampler.initialize(plan,err))return false;
    storage_pool pool{};leaf_set_store sets{};append_table<uint64_t,256> clades{};
    buffer<uint64_t> ranks{*options.memory,true},order{*options.memory,true},current{*options.memory,true};
    buffer<leaf_set_handle> labels{*options.memory,true},operands{*options.memory,true};
    buffer<candidate> candidates{*options.memory};leaf_set_workspace workspace{*options.memory};
    if(!pool.initialize(*options.memory,options.graphs.storage,err)||!sets.initialize(*options.memory,pool,err,options.graphs.force_hash_collisions)||
       !clades.initialize(pool,*options.memory,err)||!ranks.resize(size_t(source.nodes.size()),err)||
       !order.reserve(size_t(source.nodes.size()),err)||!candidates.reserve(size_t(options.pool_size),err))return false;
    for(auto& rank:ranks)rank=none;
    for(uint64_t id=0;id<source.nodes.size();++id)if(source.nodes[id].kind==node_kind::leaf){const auto n=name(source,id);
      if(!n.size)return fail(err,errc::unsupported,id,"diverse extraction needs nonempty primary taxon names");
      if(n.offset>source.strings.size()||n.size>source.strings.size()-n.offset)return fail(err,errc::invalid_graph,id,"diverse taxon name range is invalid");
      if(!order.push(id,err))return false;}
    struct name_order { const graph& source; } names{source};
    (void)ogi::fallible_sort_u64(order.data(),order.size(),
      [](void* context,uint64_t x,uint64_t y,int& result) noexcept {
        result=compare(static_cast<name_order*>(context)->source,x,y);return true;
      },&names);
    for(size_t i=0;i<order.size();++i){if(i&&!compare(source,order[i-1],order[i]))return fail(err,errc::unsupported,order[i],"diverse extraction needs unique primary taxon names");ranks[size_t(order[i])]=i;}
    const auto collect=[&](const graph& raw) noexcept {
      uint64_t max_children{};for(uint64_t id=0;id<raw.nodes.size();++id)
        if(raw.nodes[id].outgoing_count>max_children)max_children=raw.nodes[id].outgoing_count;
      current.clear();if(!labels.resize(size_t(raw.nodes.size()),err)||!operands.reserve(size_t(max_children),err)||
         !current.reserve(size_t(raw.nodes.size()),err)||(max_children>1&&!workspace.reserve(size_t(max_children),err)))return false;
      if(raw.root>=raw.nodes.size()||raw.nodes[raw.root].outgoing_count!=1)
        return fail(err,errc::invalid_graph,0,"diverse sample needs a single actual UA edge");
      const auto real_root=raw.edges[raw.outgoing[raw.nodes[raw.root].outgoing_begin]].child;
      for(uint64_t remaining=raw.topological.size();remaining;--remaining){const auto id=raw.topological[remaining-1];const auto& n=raw.nodes[id];
        if(n.kind==node_kind::leaf){if(n.source_id<0||uint64_t(n.source_id)>=ranks.size()||ranks[size_t(n.source_id)]==none)
            return fail(err,errc::invalid_graph,id,"diverse sampled leaf has no SOURCE taxon");
          if(!sets.singleton(ranks[size_t(n.source_id)],labels[size_t(id)],err))return false;
        }else{operands.clear();for(uint64_t at=0;at<n.outgoing_count;++at)if(!operands.push(labels[size_t(raw.edges[raw.outgoing[n.outgoing_begin+at]].child)],err))return false;
          bool overlap{};if(!sets.unite_many(operands.data(),operands.size(),workspace,labels[size_t(id)],overlap,err))return false;
          if(overlap)return fail(err,errc::invalid_graph,id,"diverse sampled clades overlap");
          if(id!=raw.root&&id!=real_root&&!current.push(labels[size_t(id)].id,err))return false;
        }
      }
      (void)ogi::fallible_sort_u64(current.data(),current.size(),
        [](void*,uint64_t x,uint64_t y,int& result) noexcept {
          result=x<y?-1:x>y?1:0;return true;
        },nullptr);return true;
    };
    const auto raw_options=[&]() noexcept {auto o=prepare;o.memory=&working;return o;};
    for(uint64_t draw=0;draw<options.pool_size;++draw){if(cancelled())return false;
      graph raw{};sampling_metrics sampled{};
      if(!sampler.sample(options.seed,options.start+draw,raw,raw_options(),sampled,err))return false;
      auto verify=prepare;verify.memory=&score;if(!sampler.verify(raw,verify,err)||!increase(report.sampled,1,err)||!collect(raw))return false;
      bool duplicate{};
      for(const auto& c:candidates){if(!increase(report.topology_comparisons,1,err))return false;if(c.count!=current.size())continue;
        bool same=true;for(uint64_t at=0;at<c.count;++at)if(clades[c.begin+at]!=current[size_t(at)]){same=false;break;}
        if(same){duplicate=true;break;}}
      if(duplicate){if(!increase(report.duplicates,1,err))return false;continue;}
      if(!increase(report.fitch_evaluations,1,err))return false;
      tree_fitch fitch{};graph assigned{};fitch_metrics evaluated{};
      auto scored=prepare;scored.memory=&score;
      if(!fitch.initialize(raw,prepare,err)||!fitch.reassign(assigned,scored,options.algorithm,evaluated,err)||
         !fitch.verify(assigned,scored,options.algorithm,err))return false;
      candidate c{};c.id=options.start+draw;c.begin=clades.size();c.count=current.size();c.score=evaluated.score;
      for(const auto value:current){uint64_t at{};if(!clades.push(value,at,err))return false;}
      if(!candidates.push(c,err)||!increase(report.fitch_completed,1,err))return false;
      report.unique_topologies=candidates.size();
    }
    report.clade_records=clades.size();order.clear();for(size_t i=0;i<candidates.size();++i)if(!order.push(i,err))return false;
    struct candidate_order { const buffer<candidate>& values; } ranking{candidates};
    (void)ogi::fallible_sort_u64(order.data(),order.size(),
      [](void* context,uint64_t x,uint64_t y,int& result) noexcept {
        const auto& values=static_cast<candidate_order*>(context)->values;
        const auto& a=values[size_t(x)];const auto& b=values[size_t(y)];
        result=a.score<b.score?-1:a.score>b.score?1:a.id<b.id?-1:a.id>b.id?1:0;return true;
      },&ranking);
    if(order.size()==0)return fail(err,errc::invalid_graph,0,"diverse pool has no verified candidates");
    const auto rank=keep<order.size()?size_t(keep):order.size();report.cutoff_score=candidates[size_t(order[rank-1])].score;
    size_t eligible{};while(eligible<order.size()&&candidates[size_t(order[eligible])].score<=report.cutoff_score)++eligible;
    report.retained=eligible;
    const auto distance=[&](const candidate& x,const candidate& y,uint64_t& result) noexcept {
      uint64_t shared{},a{},b{};
      while(a<x.count&&b<y.count){const auto p=clades[x.begin+a],q=clades[y.begin+b];if(p==q){++shared;++a;++b;}else if(p<q)++a;else ++b;}
      if(!checked_add(x.count,y.count,result)||shared>result/2)return fail(err,errc::overflow,0,"diverse RF distance overflows");
      result-=2*shared;return increase(report.pair_evaluations,1,err);
    };
    for(size_t i=0;i<eligible;++i)for(size_t j=i+1;j<eligible;++j){uint64_t d{};auto& x=candidates[size_t(order[i])];auto& y=candidates[size_t(order[j])];
      if(!distance(x,y,d)||!increase(x.total,d,err)||!increase(y.total,d,err))return false;}
    const auto count=k<eligible?size_t(k):eligible;
    for(size_t round=0;round<count;++round){if(cancelled())return false;uint64_t best=none;
      for(size_t i=0;i<eligible;++i){const auto id=order[i];const auto& x=candidates[size_t(id)];if(x.selected)continue;
        if(best==none){best=id;continue;}const auto& y=candidates[size_t(best)];
        const bool better=round?(x.nearest!=y.nearest?x.nearest>y.nearest:x.sum!=y.sum?x.sum>y.sum:x.id<y.id)
          :(x.total!=y.total?x.total>y.total:x.id<y.id);if(better)best=id;}
      if(best==none)return fail(err,errc::invalid_graph,round,"diverse selection exhausted its eligible pool");
      auto& selected=candidates[size_t(best)];selected.selected=true;auto& job=jobs[round];
      job.logical_id=selected.id;job.pool_index=selected.id-options.start;job.fitch_score=selected.score;job.total_rf=selected.total;
      job.minimum_rf_to_selected=round?selected.nearest:0;job.sum_rf_to_selected=round?selected.sum:0;++report.selected;
      if(round+1<count)for(size_t i=0;i<eligible;++i){auto& c=candidates[size_t(order[i])];if(c.selected)continue;uint64_t d{};
        if(!distance(c,selected,d)||!increase(c.sum,d,err))return false;
        if(d<c.nearest)c.nearest=d;}
    }
    report.shortfall=k-report.selected;
    for(size_t i=0;i<size_t(report.selected);++i){if(cancelled())return false;if(!increase(report.regenerations,1,err))return false;
      graph raw{};auto& job=jobs[i];if(!sampler.sample(options.seed,job.logical_id,raw,raw_options(),job.sampling,err))return false;
      auto verify=prepare;verify.memory=&score;if(!sampler.verify(raw,verify,err))return false;
      tree_fitch fitch{};auto output=job.options;output.root_boundary=prepare.root_boundary;
      if(!fitch.initialize(raw,prepare,err)||!fitch.reassign(*job.output,output,options.algorithm,job.reassignment,err)||
         !fitch.verify(*job.output,verify,options.algorithm,err,&job.validation))return false;
      if(job.reassignment.score!=job.fitch_score)return fail(err,errc::invalid_graph,i,"diverse regenerated Fitch score changed");
      job.complete=true;++report.completed_outputs;
    }
    return !cancelled();
  }();
  report.completed=completed;report.problem=err.code;report.problem_offset=err.offset;report.total_ns=clock_ns()-began;
  report.controller=observe(*options.memory);report.working=observe(working);report.score=observe(score);return completed;
}
} // namespace ogi_phylo
