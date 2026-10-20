#include <ogi_phylo/anchored_retained.hpp>

namespace ogi_phylo {
namespace {
bool overlap(const void* a,uint64_t n,const void* b,uint64_t m) noexcept {
  if(!n||!m)return false;const auto x=reinterpret_cast<uintptr_t>(a),y=reinterpret_cast<uintptr_t>(b);
  return x<=y?y-x<n:x-y<m;
}
bool fresh(const graph& g) noexcept {return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size();}
bool options_valid(const load_options& o) noexcept {
  return o.memory&&reinterpret_cast<uintptr_t>(o.memory)%alignof(memory_budget)==0&&o.workers&&o.workers<=256&&
    (o.storage==storage_backend::chain||o.storage==storage_backend::cdra)&&
    (o.genomes==genome_mode::copied||o.genomes==genome_mode::shared);
}
struct spans {
  const void* values[8]{};uint64_t sizes[8]{};
  explicit spans(const anchored_retained_job& j):values{j.seed,j.working,j.projection,j.output,
      j.seed_options.memory,j.working_options.memory,j.score_options.memory,j.trials},
    sizes{sizeof(graph),sizeof(working_tree),sizeof(graph),sizeof(graph),
      sizeof(memory_budget),sizeof(memory_budget),sizeof(memory_budget),uint64_t(j.trial_capacity)*sizeof(retained_spr_trial)}{}
};
bool observe_original(anchored_retained_job& j) noexcept {
  const auto& tree=*j.working;const auto& store=tree.source()->genome_storage;
  for(uint64_t e=0;e<tree.edge_slots();++e)if(tree.edge_at(e).active) {
    const auto& edge=tree.edge_at(e);genome_difference_cursor cursor{};genome_difference item{};
    if(!store.begin_difference(tree.node_at(edge.parent).genome,tree.node_at(edge.child).genome,cursor,j.problem))return false;
    while(store.next_difference(cursor,item,&j.original_genome_work)) {
      if(!checked_add(j.original_score,1,j.original_score)||
          (edge.parent==tree.root()&&!checked_add(j.original_ua_score,1,j.original_ua_score)))
        return fail(j.problem,errc::overflow,e,"anchored stored assignment score overflow");
    }
  }
  return true;
}
}

bool anchored_retained_detail::check_jobs(const anchored_retained_job* jobs,size_t count,memory_budget* controller,
                                         uint64_t aggregate,uint64_t& admission,error& err) noexcept {
  uint64_t span{};
  if(!jobs||!count||reinterpret_cast<uintptr_t>(jobs)%alignof(anchored_retained_job)||
      (controller&&reinterpret_cast<uintptr_t>(controller)%alignof(memory_budget)))
    return fail(err,errc::invalid_graph,0,"invalid anchored retained records/controller");
  if(!checked_mul(count,sizeof(anchored_retained_job),span)||span>__SIZE_MAX__||
      span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(jobs))
    return fail(err,errc::overflow,0,"anchored retained record span overflow");
  if(controller&&overlap(jobs,span,controller,sizeof(memory_budget)))
    return fail(err,errc::invalid_graph,0,"anchored retained records overlap controller");
  for(size_t i=0;i<count;++i) {
    const auto& j=jobs[i];uint64_t trial_span{};
    if(!j.anchor||reinterpret_cast<uintptr_t>(j.anchor)%alignof(anchor_handle)||
        !j.seed||reinterpret_cast<uintptr_t>(j.seed)%alignof(graph)||
        !j.working||reinterpret_cast<uintptr_t>(j.working)%alignof(working_tree)||
        !j.projection||reinterpret_cast<uintptr_t>(j.projection)%alignof(graph)||
        !j.output||reinterpret_cast<uintptr_t>(j.output)%alignof(graph)||
        !options_valid(j.seed_options)||!options_valid(j.working_options)||!options_valid(j.score_options)||
        (j.initialization!=anchored_working_initialization::owned&&j.initialization!=anchored_working_initialization::borrowed)||
        (j.leaf_access!=working_fitch_leaf_access::point&&j.leaf_access!=working_fitch_leaf_access::stream)||
        !j.algorithm.tile_sites||!j.operation.trials||j.operation.trials>64||!j.operation.attempts||
        (j.operation.rng_start!=retained_spr_rng_start::keyed&&j.operation.rng_start!=retained_spr_rng_start::continued)||
        !j.trials||reinterpret_cast<uintptr_t>(j.trials)%alignof(retained_spr_trial)||j.trial_capacity<j.operation.trials||
        j.status!=sampling_job_status::pending)
      return fail(err,errc::invalid_graph,i,"anchored retained needs fresh bounded private jobs");
    if(!checked_mul(j.trial_capacity,sizeof(retained_spr_trial),trial_span)||trial_span>__SIZE_MAX__||
        trial_span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(j.trials))
      return fail(err,errc::overflow,i,"anchored retained trial span overflow");
    for(size_t k=0;k<i;++k)if(j.id==jobs[k].id)
      return fail(err,errc::invalid_graph,i,"anchored retained identities repeat");
  }
  // All pointers and multiplication bounds are established before alias scans.
  for(size_t i=0;i<count;++i) {
    const spans a{jobs[i]};
    if(overlap(jobs,span,jobs[i].anchor,sizeof(anchor_handle)))
      return fail(err,errc::invalid_graph,i,"anchored handle overlaps job records");
    for(size_t x=0;x<8;++x) {
      if(overlap(a.values[x],a.sizes[x],jobs,span)||
          (controller&&overlap(a.values[x],a.sizes[x],controller,sizeof(memory_budget))))
        return fail(err,errc::invalid_graph,i,"anchored retained owners overlap records/controller");
      for(size_t k=0;k<count;++k) {
        if(overlap(a.values[x],a.sizes[x],jobs[k].anchor,sizeof(anchor_handle)))
          return fail(err,errc::invalid_graph,i,"anchored handle overlaps writable owners");
        const spans b{jobs[k]};
        for(size_t y=0;y<8;++y)if((i!=k||x!=y)&&overlap(a.values[x],a.sizes[x],b.values[y],b.sizes[y]))
          return fail(err,errc::invalid_graph,i,"anchored retained private owners overlap");
      }
    }
  }
  admission=controller?controller->current():0;
  for(size_t i=0;i<count;++i) {
    const auto& j=jobs[i];const auto* atlas=j.anchor->source();
    if(!atlas||!atlas->source()||!atlas->memory()||!atlas->source()->memory||
        !atlas->validate_anchor(*j.anchor,err))
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,i,"anchored retained source is unprepared");
    const auto* source=atlas->source();
    const auto boundary=atlas->boundary(*j.anchor);
    const load_options* configured[]{&j.seed_options,&j.working_options,&j.score_options};
    for(auto* options:configured) {
      const auto requested=options->root_boundary;
      if(!requested.storage) {
        if(requested.genome.id||requested.genome.count)
          return fail(err,errc::invalid_graph,i,"anchored boundary handle lacks a store");
      } else {
        int order{};
        if(!boundary.storage->compare(boundary.genome,*requested.storage,requested.genome,order,err))return false;
        if(order)return fail(err,errc::invalid_graph,i,"anchored job cannot reseed its source parent");
      }
    }
    const void* borrowed[]{j.anchor,atlas,source,atlas->memory(),source->memory};
    const uint64_t sizes[]{sizeof(anchor_handle),sizeof(anchored_source),sizeof(graph),sizeof(memory_budget),sizeof(memory_budget)};
    for(size_t x=0;x<5;++x) {
      if(overlap(jobs,span,borrowed[x],sizes[x]))
        return fail(err,errc::invalid_graph,i,"anchored retained records overlap borrowed owners");
      for(size_t k=0;k<count;++k) {
        const spans a{jobs[k]};
        for(size_t y=0;y<8;++y)if(overlap(a.values[y],a.sizes[y],borrowed[x],sizes[x]))
          return fail(err,errc::invalid_graph,k,"anchored retained writes overlap borrowed owners");
      }
    }
    if(!fresh(*j.seed)||j.working->memory()||j.working->usable()||!fresh(*j.projection)||!fresh(*j.output))
      return fail(err,errc::invalid_graph,i,"anchored retained output owners are not fresh");
    uint64_t nodes{};const auto extent=j.anchor->preorder_end()-j.anchor->preorder_begin();
    if(!checked_add(extent,1,nodes))return fail(err,errc::overflow,i,"anchored local size overflow");
    if(nodes>j.working_options.max_nodes||extent>j.working_options.max_edges||
        nodes>j.seed_options.max_nodes||extent>j.seed_options.max_edges||
        nodes>j.score_options.max_nodes||extent>j.score_options.max_edges)
      return fail(err,errc::resource_limit,i,"anchored local topology exceeds graph limits");
    // Deduplicate actual shared source/atlas current charges, including a
    // controller-owned atlas, then reserve three distinct private LIMITS.
    memory_budget* shared[]{source->memory,atlas->memory()};
    for(unsigned b=0;b<2;++b) {
      bool first=shared[b]!=controller&&(b==0||shared[b]!=shared[0]);
      for(size_t k=0;k<i;++k) {
        const auto* old=jobs[k].anchor->source();
        if(shared[b]==old->memory()||shared[b]==old->source()->memory)first=false;
      }
      if(first&&!checked_add(admission,shared[b]->current(),admission))
        return fail(err,errc::overflow,i,"anchored shared admission overflow");
    }
    memory_budget* private_memories[]{j.seed_options.memory,j.working_options.memory,j.score_options.memory};
    for(auto* m:private_memories)
      if(!checked_add(admission,m->limit(),admission))
        return fail(err,errc::overflow,i,"anchored private admission overflow");
  }
  return admission<=aggregate||fail(err,errc::resource_limit,0,"anchored retained aggregate reservation exceeded");
}

bool run_anchored_retained(anchored_retained_job& j,ogi::stop_token token) noexcept {
  const auto started=clock_ns();error problem{};uint64_t admission{};
  if(!anchored_retained_detail::check_jobs(&j,1,nullptr,__UINT64_MAX__,admission,problem)) {
    j.problem=problem;j.status=sampling_job_status::failed;j.total_ns=clock_ns()-started;return false;
  }
  // Reset outcomes only after preflight. Configuration lives before status.
  j.status=sampling_job_status::running;j.problem={};j.extraction={};j.search={};j.publication={};
  j.original_score=j.original_ua_score=0;j.original_genome_work={};
  j.extraction_ns=j.initialization_ns=j.original_score_ns=j.trajectory_ns=j.publication_ns=0;
  auto stopped=[&]() noexcept {
    if(!token.stop_requested())return false;
    j.status=sampling_job_status::cancelled;
    fail(j.problem,errc::unsupported,j.id,"anchored retained cancelled between synchronous phases");return true;
  };
  const bool ok=[&]() noexcept {
    if(stopped())return false;
    const auto& atlas=*j.anchor->source();const auto boundary=atlas.boundary(*j.anchor);
    auto seed_options=j.seed_options;seed_options.root_boundary=boundary;
    auto working_options=j.working_options;working_options.root_boundary=boundary;
    const spr_capacity_plan capacity{j.operation.trials};auto stage=clock_ns();
    bool initialized{};
    if(j.initialization==anchored_working_initialization::owned) {
      if(!atlas.extract(*j.anchor,*j.seed,seed_options,j.extraction,j.problem))return false;
      j.extraction_ns=clock_ns()-stage;if(stopped())return false;
      stage=clock_ns();
      initialized=j.working->initialize(*j.seed,working_options,j.problem,capacity);
    } else initialized=j.working->initialize(*j.anchor,working_options,j.problem,capacity);
    j.initialization_ns=clock_ns()-stage;if(!initialized||stopped())return false;
    stage=clock_ns();const bool observed=observe_original(j);j.original_score_ns=clock_ns()-stage;
    if(!observed||stopped())return false;
    j.search={.id=j.id,.working=j.working,.memory=j.score_options.memory,.options=j.score_options,
      .algorithm=j.algorithm,.operation=j.operation,.mode=retained_spr_mode::direct,
      .leaf_access=j.leaf_access,.trials=j.trials,.trial_capacity=j.trial_capacity};
    stage=clock_ns();const bool searched=run_retained_spr(j.search,token);j.trajectory_ns=clock_ns()-stage;
    if(!searched){j.problem=j.search.problem;j.status=j.search.status;return false;}
    if(j.search.initial.score>j.original_score)
      return fail(j.problem,errc::invalid_graph,j.id,"minimum score exceeds original stored assignment");
    if(stopped())return false;
    j.publication={.id=j.id,.input=j.working,.memory=j.score_options.memory,.options=j.score_options,
      .algorithm=j.algorithm,.mode=working_fitch_mode::compact_snapshot,
      .projection=j.projection,.output=j.output};
    stage=clock_ns();const bool published=run_working_fitch(j.publication);j.publication_ns=clock_ns()-stage;
    if(!published){j.problem=j.publication.problem;return false;}
    if(j.publication.score!=j.search.final_score||j.publication.ua_score!=j.search.final_ua_score)
      return fail(j.problem,errc::invalid_graph,j.id,"anchored chosen assignment disagrees with retained minimum");
    return !stopped();
  }();
  if(j.status!=sampling_job_status::cancelled)j.status=ok?sampling_job_status::succeeded:sampling_job_status::failed;
  j.total_ns=clock_ns()-started;return ok;
}

} // namespace ogi_phylo
