#include <ogi_phylo/working_fitch_batch.hpp>
#include "fitch_verify_internal.hpp"
#include "fitch_generate_internal.hpp"

namespace ogi_phylo {
namespace {
bool overlap(const void* a,uint64_t n,const void* b,uint64_t m) noexcept {
  if (!n||!m) return false;
  const auto x=reinterpret_cast<uintptr_t>(a),y=reinterpret_cast<uintptr_t>(b);
  return x<=y?y-x<n:x-y<m;
}
bool preflight(const working_fitch_job& j,error& err) noexcept {
  if (!j.input||reinterpret_cast<uintptr_t>(j.input)%alignof(working_tree)||!j.memory||
      reinterpret_cast<uintptr_t>(j.memory)%alignof(memory_budget)||
      j.options.memory!=j.memory||!j.algorithm.tile_sites||
      (j.mode!=working_fitch_mode::direct&&j.mode!=working_fitch_mode::snapshot&&j.mode!=working_fitch_mode::compact_snapshot)||
      (j.leaf_access!=working_fitch_leaf_access::point&&j.leaf_access!=working_fitch_leaf_access::stream)||
      (j.mode!=working_fitch_mode::direct&&j.leaf_access!=working_fitch_leaf_access::point)||
      (j.mode==working_fitch_mode::direct?(j.projection||j.output):
        (!j.projection||!j.output||reinterpret_cast<uintptr_t>(j.projection)%alignof(graph)||
          reinterpret_cast<uintptr_t>(j.output)%alignof(graph))))
    return fail(err,errc::invalid_graph,0,"working Fitch needs retained input and independent scoring memory");
  const void* known[]{&j,j.input,j.memory,j.projection,j.output};
  const uint64_t known_sizes[]{sizeof(j),sizeof(working_tree),sizeof(memory_budget),
    j.projection?sizeof(graph):0,j.output?sizeof(graph):0};
  for(size_t i=0;i<5;++i)for(size_t k=0;k<i;++k)
    if(overlap(known[i],known_sizes[i],known[k],known_sizes[k]))
      return fail(err,errc::invalid_graph,0,"working Fitch owner aliases a query record");
  if(!j.input->usable()||!j.input->source()||!j.input->memory()||
      j.memory==j.input->memory()||j.memory==j.input->source()->memory)
    return fail(err,errc::invalid_graph,0,"working Fitch needs independently budgeted input");
  if(j.input->live_node_count()>j.options.max_nodes||j.input->live_edge_count()>j.options.max_edges)
    return fail(err,errc::resource_limit,0,"working Fitch input exceeds explicit graph limits");
  const void* owners[]{&j,j.input,j.input->source(),j.memory,j.input->memory(),j.input->source()->memory,
    j.projection,j.output};
  const uint64_t sizes[]{sizeof(j),sizeof(working_tree),sizeof(graph),sizeof(memory_budget),
    sizeof(memory_budget),sizeof(memory_budget),j.projection?sizeof(graph):0,j.output?sizeof(graph):0};
  for (size_t i=0;i<8;++i)for(size_t k=0;k<i;++k)
    if(overlap(owners[i],sizes[i],owners[k],sizes[k]))
      return fail(err,errc::invalid_graph,0,"working Fitch owners overlap");
  if ((j.projection&&(j.projection->memory||j.projection->finalized||j.projection->nodes.size()||j.projection->edges.size()))||
      (j.output&&(j.output->memory||j.output->finalized||j.output->nodes.size()||j.output->edges.size())))
    return fail(err,errc::invalid_graph,0,"working Fitch controls must be fresh owners");
  return true;
}
}

namespace {
bool run_working_fitch_impl(working_fitch_job& job, tree_fitch* retained, bool source_only = false) noexcept {
  const auto started=clock_ns();error problem{};
  const bool valid=preflight(job,problem);
  if (valid && retained && (retained->usable() || job.mode==working_fitch_mode::direct))
    fail(problem,errc::invalid_graph,0,"prepared Fitch output needs a fresh verifier and snapshot mode");
  if (!valid || problem.code!=errc::none) {
    job.problem=problem;job.status=sampling_job_status::failed;job.total_ns=clock_ns()-started;return false;
  }
  const auto id=job.id;const auto* input=job.input;auto* memory=job.memory;
  const auto options=job.options;const auto algorithm=job.algorithm;const auto mode=job.mode;const auto leaf_access=job.leaf_access;
  auto* projection=job.projection;auto* output=job.output;
  job={.id=id,.input=input,.memory=memory,.options=options,.algorithm=algorithm,.mode=mode,.leaf_access=leaf_access,
    .projection=projection,.output=output,.status=sampling_job_status::running};
  auto& working_memory=*input->memory();
  const auto allocations=memory->allocation_count()+working_memory.allocation_count();
  const auto copies=memory->tracked_copy_bytes()+working_memory.tracked_copy_bytes();
  const bool ok=[&]() noexcept {
    if(mode==working_fitch_mode::direct) {
      const auto stage=clock_ns();const bool scored=score_working_tree(*input,*memory,algorithm,leaf_access,job.direct,job.problem);
      job.score_ns=clock_ns()-stage;job.score=job.direct.score;job.ua_score=job.direct.ua_score;return scored;
    }
    auto projection_options=options;projection_options.memory=&working_memory;
    projection_options.root_boundary=input->boundary();
    auto stage=clock_ns();const bool emitted=mode==working_fitch_mode::compact_snapshot
      ?snapshot_working_tree_compact(*input,*projection,projection_options,job.compact,job.problem)
      :input->snapshot(*projection,projection_options,job.problem);
    job.snapshot_ns=clock_ns()-stage;if(!emitted)return false;
    stage=clock_ns();const bool verified=input->verify_snapshot(*projection,job.problem)&&
      validate_semantics(*projection,projection_options,job.problem);
    job.verification_ns=clock_ns()-stage;if(!verified)return false;
    tree_fitch local{}; auto& fitch=retained?*retained:local;
    stage=clock_ns();const bool initialized=fitch.initialize(*projection,projection_options,job.problem);
    job.initialize_ns=clock_ns()-stage;if(!initialized)return false;
    if (source_only) return true;
    stage=clock_ns();const bool scored=fitch.reassign(*output,options,algorithm,job.reassignment,job.problem);
    job.score_ns=clock_ns()-stage;job.score=job.reassignment.score;job.ua_score=job.reassignment.ua_score;
    if(!scored)return false;
    if (retained) return true; // Exact verification follows only after JOIN.
    stage=clock_ns();const bool output_ok=fitch.verify(*output,options,algorithm,job.problem,&job.validation);
    job.verification_ns+=clock_ns()-stage;return output_ok;
  }();
  job.allocation_delta=memory->allocation_count()+working_memory.allocation_count()-allocations;
  job.copy_delta=memory->tracked_copy_bytes()+working_memory.tracked_copy_bytes()-copies;
  job.total_ns=clock_ns()-started;job.status=ok?(retained?sampling_job_status::running:sampling_job_status::succeeded):sampling_job_status::failed;
  return ok;
}
} // namespace
bool run_working_fitch(working_fitch_job& job) noexcept { return run_working_fitch_impl(job,nullptr); }
namespace working_fitch_detail {
bool prepare_source(working_fitch_job& job, tree_fitch& owner) noexcept {
  return run_working_fitch_impl(job,&owner,true);
}
bool prepare_output(working_fitch_job& job, tree_fitch& verifier) noexcept {
  return run_working_fitch_impl(job,&verifier);
}
}
}  // namespace ogi_phylo
