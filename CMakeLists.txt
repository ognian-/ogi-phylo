cmake_minimum_required(VERSION 3.31)
option(LARCH3_PRODUCTION "Build only the native production tool and its tests" OFF)
if(LARCH3_PRODUCTION)
  set(LARCH3_PUBLIC_RELEASE ON)
endif()
option(LARCH3_PUBLIC_RELEASE "Build the public adaptive Larch3 tool" OFF)
option(LARCH3_PRIVATE_LIBC_BUDGET "Use libc backing for private allocation-fault tests" OFF)
if(NOT LARCH3_PUBLIC_RELEASE AND NOT DEFINED CMAKE_CXX_COMPILER AND EXISTS "/home/ogi-agent/install/gcc-trunk/bin/g++-trunk")
  set(CMAKE_CXX_COMPILER "/home/ogi-agent/install/gcc-trunk/bin/g++-trunk" CACHE FILEPATH "C++26 reflection compiler")
endif()
project(Larch3 VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(LARCH3_SANITIZER "none" CACHE STRING "none, address, undefined, or thread")
if(LARCH3_PUBLIC_RELEASE)
  set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
  if(LARCH3_PRODUCTION)
    option(LARCH3_RESEARCH_CONTROLS "Build diagnostic search options and experiments in the research checkout" ON)
    include(cmake/Larch3Production.cmake)
    if(LARCH3_RESEARCH_CONTROLS)
      include(cmake/Larch3Research.cmake)
    endif()
  else()
    include(cmake/Larch3Public.cmake)
  endif()
  return()
endif()
include(CTest)
find_package(Threads REQUIRED)
option(LARCH3_WITH_ZLIB "Enable native gzip decoding (legacy option name)" ON)
option(LARCH3_BUILD_REFERENCE "Build an independent hosted larch2 reference tool" ON)
option(LARCH3_BUILD_LARCH3 "Build the resident ckit-based workbench" ON)
set(LARCH3_LIBOGI_SOURCE "/home/ogi-agent/github/libogi" CACHE PATH "Local libogi checkout")
set(LARCH3_CKIT_SOURCE "/home/ogi-agent/github/ckit" CACHE PATH "Local ckit checkout")
set(LARCH3_LARCH2_SOURCE "/home/ogi-agent/matsen/larch2-vcf-bug" CACHE PATH "Reference larch2 checkout")
function(add_local_libogi)
  set(BUILD_TESTING OFF)
  set(OGI_BUILD_IO ON)
  set(OGI_IO_SANITIZER "${LARCH3_SANITIZER}")
  set(OGI_BUILD_NATURAL ON)
  set(OGI_NATURAL_SANITIZER "${LARCH3_SANITIZER}")
  set(OGI_BUILD_MEMORY ON)
  set(OGI_MEMORY_SANITIZER "${LARCH3_SANITIZER}")
  set(OGI_STRICT_RUNTIME OFF)
  add_subdirectory("${LARCH3_LIBOGI_SOURCE}" "${CMAKE_BINARY_DIR}/libogi" EXCLUDE_FROM_ALL)
endfunction()
if(NOT TARGET ogi::core)
  add_local_libogi()
endif()

function(add_local_ckit)
  set(BUILD_TESTING OFF)
  set(CKIT_BUILD_TESTS OFF)
  set(CKIT_SANITIZER "${LARCH3_SANITIZER}")
  add_subdirectory("${LARCH3_CKIT_SOURCE}" "${CMAKE_BINARY_DIR}/ckit" EXCLUDE_FROM_ALL)
endfunction()
if(LARCH3_BUILD_LARCH3 AND NOT TARGET ckit::core)
  add_local_ckit()
endif()

add_library(ogi_phylo src/graph.cpp src/graph_dump.cpp src/native.cpp src/usher.cpp src/input.cpp src/genome.cpp src/leaf_set.cpp src/merge.cpp src/save_native.cpp src/spr.cpp src/sampling.cpp src/sampling_executor_core.cpp src/minimum_sampling.cpp src/sampling_view.cpp src/sampling_batch.cpp src/sampling_session.cpp src/sampling_export.cpp src/sampling_spr.cpp src/spr_merge.cpp src/fitch.cpp src/fitch_batch.cpp src/working_fitch.cpp src/working_fitch_batch.cpp src/retained_spr.cpp src/scored_spr.cpp src/scored_spr_batch.cpp src/scored_spr_session.cpp src/anchored.cpp src/anchored_batch.cpp src/anchored_session.cpp)
if(LARCH3_PRIVATE_LIBC_BUDGET)
  target_sources(ogi_phylo PRIVATE src/private_budget_backing.cpp)
  target_compile_definitions(ogi_phylo PUBLIC LARCH3_PRIVATE_LIBC_BUDGET=1)
endif()
target_sources(ogi_phylo PRIVATE src/working_fitch_sparse.cpp src/working_fitch_sparse_query.cpp src/working_fitch_source.cpp src/working_fitch_numeric_source.cpp src/working_fitch_sparse_build_internal.cpp)
target_sources(ogi_phylo PRIVATE src/ordinary_fitch_sparse_build_internal.cpp src/radius_spr_optimizer.cpp src/spr_publication.cpp src/working_fitch_search.cpp src/ordinary_zero_traceback_internal.cpp)
target_sources(ogi_phylo PRIVATE src/grammar_production_edit.cpp src/grammar_union.cpp)
target_sources(ogi_phylo PRIVATE src/save_newick.cpp)
target_sources(ogi_phylo PRIVATE src/native_clade_repair.cpp)
target_sources(ogi_phylo PRIVATE src/diverse_sampling.cpp)
target_sources(ogi_phylo PRIVATE src/edge_penalties.cpp)
target_sources(ogi_phylo PRIVATE src/score_histogram.cpp)
target_sources(ogi_phylo PRIVATE src/score_histogram_exact.cpp)
target_sources(ogi_phylo PRIVATE src/dag_count_exact.cpp)
target_sources(ogi_phylo PRIVATE src/dag_fitch_chart.cpp src/dag_fitch_chart_extension.cpp)
target_sources(ogi_phylo PRIVATE src/topology_bound.cpp src/topology_bound_cover.cpp)
target_sources(ogi_phylo PRIVATE src/topology_certify_attainment.cpp src/topology_certify_connector.cpp
  src/topology_certify_conflict.cpp src/topology_certify_backbone.cpp src/topology_certify_projection.cpp)
target_sources(ogi_phylo PRIVATE src/topology_certify_block_count.cpp src/topology_certify_block_partition.cpp
  src/topology_certify_block_splits.cpp src/topology_certify_block_witness.cpp
  src/topology_certify_connector_chart.cpp src/topology_certify_multiblock.cpp)
if(NOT LARCH3_PUBLIC_RELEASE)
  target_sources(ogi_phylo PRIVATE
    src/topology_certify_structure.cpp src/topology_certify_structure_prices.cpp
    src/topology_certify_hybrid_rows.cpp
    src/topology_certify_shape_prices.cpp
    src/topology_certify_hybrid_math.cpp
    src/topology_certify_hybrid_dp.cpp
    src/topology_certify_widen.cpp
    src/topology_certify_repack.cpp
    src/topology_certify_dicut.cpp
    src/topology_certify_dicut_search.cpp
    src/topology_certify_dicut_reduce.cpp
    src/topology_certify_active.cpp
    src/topology_certify_wide_cuts.cpp
    src/topology_certify_shells.cpp src/topology_certify_shell_groups.cpp
    src/topology_certify_network.cpp src/topology_certify_network_catalog.cpp src/topology_certify_network_decision.cpp
    src/topology_certify_paths.cpp
    src/topology_certify_hidden.cpp src/topology_certify_cycle.cpp src/topology_certify_attachment.cpp src/topology_certify_surplus.cpp src/topology_certify_weighted.cpp src/topology_certify_weighted_plan.cpp
    src/topology_certify_weighted_congruence.cpp
    src/topology_certify_reprice.cpp src/topology_certify_refinement.cpp
    src/topology_certify_complement.cpp src/topology_certify_arrangements.cpp src/topology_certify_arrangement_cuts.cpp
    src/topology_certify_near_floor.cpp src/topology_certify_near_floor_symbolic.cpp
    src/topology_certify_near_floor_basis.cpp
    src/topology_certify_wide_connector.cpp src/topology_certify_one_spend.cpp
    src/topology_certify_pivot.cpp src/topology_certify_continuation.cpp)
endif()
target_sources(ogi_phylo PRIVATE src/chart_spr_guidance.cpp)
target_sources(ogi_phylo PRIVATE src/chart_hot_clades.cpp)
target_sources(ogi_phylo PRIVATE src/dag_witness_tension.cpp)
target_sources(ogi_phylo PRIVATE src/native_context_search.cpp src/native_context_search_prepare.cpp src/native_context_search_publication.cpp)
target_sources(ogi_phylo PRIVATE src/native_context_search_outcomes.cpp src/context_target_plan.cpp)
target_sources(ogi_phylo PRIVATE src/native_context_boundary.cpp src/native_context_chart.cpp)
target_sources(ogi_phylo PRIVATE src/native_context_witness.cpp src/native_context_search_warm.cpp src/native_context_tree_map.cpp)
target_sources(ogi_phylo PRIVATE src/native_context_search_local.cpp src/native_context_local_materialize.cpp src/native_context_compose.cpp)
target_sources(ogi_phylo PRIVATE src/native_context_response.cpp)
target_sources(ogi_phylo PRIVATE src/native_enrichment_response.cpp)
target_sources(ogi_phylo PRIVATE src/native_context_checked.cpp src/native_context_active.cpp src/native_context_joint.cpp)
target_sources(ogi_phylo PRIVATE src/native_context_joint_plan.cpp src/native_context_joint_profiles.cpp)
target_sources(ogi_phylo PRIVATE src/native_grammar_price.cpp src/native_enrichment_witness.cpp src/native_enrichment_round.cpp)
target_sources(ogi_phylo PRIVATE src/native_grammar_outside.cpp src/native_grammar_patch.cpp)
target_sources(ogi_phylo PRIVATE src/native_grammar_literal_facts.cpp
  src/native_grammar_literal_plan.cpp src/native_grammar_literal_build.cpp)
target_sources(ogi_phylo PRIVATE src/native_grammar_profile_bank.cpp)
target_sources(ogi_phylo PRIVATE src/native_chart_part.cpp)
target_sources(ogi_phylo PRIVATE src/native_context_selection.cpp)
target_sources(ogi_phylo PRIVATE src/native_enrichment_retained.cpp src/native_enrichment_retained_policy.cpp)
target_sources(ogi_phylo PRIVATE src/native_enrichment_admission.cpp)
target_sources(ogi_phylo PRIVATE src/native_enrichment_feedback.cpp src/native_enrichment_feedback_policy.cpp src/native_enrichment_checkpoint_session.cpp)
target_sources(ogi_phylo PRIVATE src/exact_count_work_internal.cpp)
target_sources(ogi_phylo PRIVATE src/sampling_output_path_internal.cpp)
target_sources(ogi_phylo PRIVATE src/fasta_newick.cpp)
target_sources(ogi_phylo PRIVATE src/vcf.cpp)
target_sources(ogi_phylo PRIVATE src/compact_snapshot.cpp src/anchored_retained.cpp src/anchored_retained_session.cpp src/validation_batch.cpp src/radius_spr.cpp src/radius_spr_descent.cpp src/radius_spr_collect.cpp)
target_sources(ogi_phylo PRIVATE src/radius_spr_walk.cpp)
target_sources(ogi_phylo PRIVATE src/merge_prepare.cpp)
target_sources(ogi_phylo PRIVATE src/rf_sampling.cpp)
target_sources(ogi_phylo PRIVATE src/rs_tree.cpp)
target_sources(ogi_phylo PRIVATE src/rs_site_patterns.cpp)
target_sources(ogi_phylo PRIVATE src/rs_joint_profiles.cpp)
target_sources(ogi_phylo PRIVATE src/rs_root_responses.cpp)
target_sources(ogi_phylo PRIVATE src/rs_root_completion.cpp)
target_sources(ogi_phylo PRIVATE src/rs_attached_minimum.cpp)
target_sources(ogi_phylo PRIVATE src/rs_fold.cpp)
target_sources(ogi_phylo PRIVATE src/rs_spr.cpp)
target_sources(ogi_phylo PRIVATE src/rs_locus_round.cpp)
target_sources(ogi_phylo PRIVATE src/rs_spr_descent.cpp)
target_sources(ogi_phylo PRIVATE src/rs_spr_descent_session.cpp)
target_sources(ogi_phylo PRIVATE src/rs_chart_session.cpp src/rs_chart_session_io.cpp)
target_sources(ogi_phylo PRIVATE src/rs_chart_identity.cpp)
target_sources(ogi_phylo PRIVATE src/rs_chart_builder.cpp src/rs_chart_builder_io.cpp)
target_sources(ogi_phylo PRIVATE src/rs_spr_reuse.cpp)
target_sources(ogi_phylo PRIVATE src/rs_spr_session_io.cpp)
target_sources(ogi_phylo PRIVATE src/rs_part_family.cpp)
target_sources(ogi_phylo PRIVATE src/rs_scaffold.cpp)
target_sources(ogi_phylo PRIVATE src/rs_chart.cpp)
target_sources(ogi_phylo PRIVATE src/rs_conditional_chart.cpp src/rs_conditional_chart_io.cpp src/rs_conditional_baseline.cpp)
target_sources(ogi_phylo PRIVATE src/rs_conditional_response.cpp src/rs_conditional_compact.cpp src/rs_conditional_reuse.cpp)
target_sources(ogi_phylo PRIVATE src/rs_fold_union.cpp)
target_sources(ogi_phylo PRIVATE src/rs_fold_envelopes.cpp)
target_sources(ogi_phylo PRIVATE src/rs_context.cpp src/rs_context_fixed.cpp src/rs_selected_contexts_internal.cpp src/rs_local_spr.cpp src/rs_local_spr_execution.cpp src/rs_local_spr_batch.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_contributor.cpp src/rs_local_contributor_projection.cpp
  src/rs_local_contributor_update.cpp src/rs_local_contributor_io.cpp src/rs_local_contributor_epoch.cpp
  src/rs_local_contributor_domain.cpp src/rs_local_contributor_staging.cpp
  src/rs_local_experiment.cpp src/rs_local_contributor_query.cpp
  src/rs_local_contributor_query_io.cpp src/rs_local_contributor_archive.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_nni_response.cpp src/rs_local_start.cpp src/rs_local_refinement.cpp
  src/rs_local_refinement_io.cpp src/rs_local_fork.cpp src/rs_local_contributor_stage.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_prepared_refinement.cpp src/rs_local_part_round.cpp src/rs_local_continuation.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_repartition.cpp src/rs_local_construction.cpp
  src/rs_local_nested_plan.cpp)
target_sources(ogi_phylo PRIVATE src/rs_induced_grammar.cpp src/rs_local_induced_response.cpp
  src/rs_local_expression.cpp src/rs_local_expression_identity.cpp)
target_sources(ogi_phylo PRIVATE src/rs_induced_search.cpp src/rs_local_induced_optimize.cpp
  src/rs_local_rich_whole.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_ordinary_source.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_seam_round.cpp src/rs_local_optimal_pool.cpp src/rs_local_seam_factor_internal.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_session.cpp src/rs_local_session_state.cpp
  src/rs_local_line_probe.cpp src/rs_local_line_round.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_scaffold.cpp src/rs_local_scaffold_retention.cpp src/rs_local_scaffold_binding.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_scaffold_response.cpp src/rs_local_scaffold_spr.cpp src/rs_local_scaffold_spr_geometry.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_scaffold_domain.cpp src/rs_local_scaffold_materialize.cpp src/rs_local_endpoint_graft.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_endpoint_decode_internal.cpp)
target_sources(ogi_phylo PRIVATE src/rs_local_endpoint_stage.cpp
  src/rs_local_ordinary_bridge.cpp src/rs_local_ordinary_enrichment.cpp
  src/rs_local_rich_sweep.cpp)
target_sources(ogi_phylo PRIVATE src/rs_fold_clone.cpp src/rs_local_spr_session.cpp src/rs_local_spr_session_io.cpp)
target_sources(ogi_phylo PRIVATE src/rs_envelope_kernel.cpp src/rs_context_envelopes.cpp)
target_sources(ogi_phylo PRIVATE src/rs_fold_optimize.cpp src/rs_fold_materialize.cpp)
target_sources(ogi_phylo PRIVATE src/rs_context_optimize.cpp src/rs_fold_emit.cpp src/rs_fold_splice.cpp)
target_sources(ogi_phylo PRIVATE src/rs_fold_checkpoint.cpp src/native_writer_internal.cpp src/owned_native_file_internal.cpp)
target_include_directories(ogi_phylo PUBLIC include)
if(NOT TARGET ogi::io)
  message(FATAL_ERROR "Larch3 requires the optional libogi I/O component (OGI_BUILD_IO=ON)")
endif()
get_target_property(_ogi_phylo_io_profile ogi::io OGI_IO_SANITIZER_EFFECTIVE)
if(NOT _ogi_phylo_io_profile STREQUAL LARCH3_SANITIZER)
  message(FATAL_ERROR "ogi::io sanitizer profile '${_ogi_phylo_io_profile}' must match LARCH3_SANITIZER='${LARCH3_SANITIZER}'")
endif()
unset(_ogi_phylo_io_profile)
if(NOT TARGET ogi::natural)
  message(FATAL_ERROR "Larch3 requires optional libogi natural arithmetic (OGI_BUILD_NATURAL=ON)")
endif()
get_target_property(_ogi_phylo_natural_profile ogi::natural OGI_NATURAL_SANITIZER_EFFECTIVE)
if(NOT _ogi_phylo_natural_profile STREQUAL LARCH3_SANITIZER)
  message(FATAL_ERROR "ogi::natural sanitizer profile '${_ogi_phylo_natural_profile}' must match LARCH3_SANITIZER='${LARCH3_SANITIZER}'")
endif()
unset(_ogi_phylo_natural_profile)
if(NOT TARGET ogi::memory)
  message(FATAL_ERROR "Larch3 requires optional libogi memory ownership (OGI_BUILD_MEMORY=ON)")
endif()
get_target_property(_ogi_phylo_memory_profile ogi::memory OGI_MEMORY_SANITIZER_EFFECTIVE)
if(NOT _ogi_phylo_memory_profile STREQUAL LARCH3_SANITIZER)
  message(FATAL_ERROR "ogi::memory sanitizer profile '${_ogi_phylo_memory_profile}' must match LARCH3_SANITIZER='${LARCH3_SANITIZER}'")
endif()
unset(_ogi_phylo_memory_profile)
target_link_libraries(ogi_phylo PUBLIC ogi::core ogi::io ogi::natural ogi::memory ogi::executor ogi_cdra_experiment Threads::Threads m)
if(LARCH3_SANITIZER STREQUAL "none")
  target_link_libraries(ogi_phylo PUBLIC ogi::strict)
else()
  # Keep the core's compile profile while allowing the compiler driver to link
  # its development instrumentation runtimes. Default builds retain strict
  # explicit C/compiler-helper linkage through ogi::strict above.
  target_compile_options(ogi_phylo PUBLIC -nostdinc++ -fno-exceptions -fno-rtti)
  target_compile_definitions(ogi_phylo PUBLIC OGI_STRICT_RUNTIME=1)
endif()
target_compile_options(ogi_phylo PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter -fno-exceptions -fno-rtti)
target_compile_definitions(ogi_phylo PUBLIC OGI_CONTAINER_OBSERVABILITY=0)
if(LARCH3_WITH_ZLIB)
  target_compile_definitions(ogi_phylo PRIVATE LARCH3_NATIVE_GZIP=1)
endif()
if(NOT LARCH3_SANITIZER STREQUAL "none")
  if(NOT LARCH3_SANITIZER MATCHES "^(address|undefined|thread)$")
    message(FATAL_ERROR "Unsupported LARCH3_SANITIZER")
  endif()
  target_compile_options(ogi_phylo PUBLIC "-fsanitize=${LARCH3_SANITIZER}" -fno-omit-frame-pointer)
  target_link_options(ogi_phylo PUBLIC "-fsanitize=${LARCH3_SANITIZER}")
  if(LARCH3_SANITIZER STREQUAL "undefined")
    target_compile_options(ogi_phylo PUBLIC -fno-sanitize-recover=undefined)
    target_link_options(ogi_phylo PUBLIC -fno-sanitize-recover=undefined)
  endif()
endif()

add_executable(ogi-phylo tools/ogi_phylo.cpp tools/spr_cli.cpp tools/sampling_cli.cpp tools/fitch_cli.cpp tools/scored_spr_cli.cpp tools/anchored_cli.cpp)
target_link_libraries(ogi-phylo PRIVATE ogi_phylo)
target_compile_options(ogi-phylo PRIVATE -Wformat=2 -Werror=format)
add_executable(larch3-context-search tools/larch3_context_search.cpp)
target_link_libraries(larch3-context-search PRIVATE ogi_phylo)
target_compile_options(larch3-context-search PRIVATE -Wformat=2 -Werror=format)
add_executable(larch3-grammar-experiment tools/larch3_grammar_experiment.cpp tools/larch3_grammar_experiment_support.cpp)
target_link_libraries(larch3-grammar-experiment PRIVATE ogi_phylo)
target_compile_options(larch3-grammar-experiment PRIVATE -Wformat=2 -Werror=format)
add_executable(larch3-grammar-reuse-experiment tools/larch3_grammar_reuse_experiment.cpp
  tools/larch3_grammar_reuse_experiment_support.cpp tools/larch3_grammar_reuse_trial.cpp
  tools/larch3_grammar_experiment_support.cpp)
target_link_libraries(larch3-grammar-reuse-experiment PRIVATE ogi_phylo)
target_compile_options(larch3-grammar-reuse-experiment PRIVATE -Wformat=2 -Werror=format)
add_executable(larch3-grammar-endpoint-experiment tools/larch3_grammar_endpoint_main.cpp
  tools/larch3_grammar_endpoint_topology.cpp tools/larch3_grammar_endpoint_replay.cpp
  tools/larch3_grammar_endpoint_production.cpp
  tools/larch3_grammar_endpoint_goal.cpp
  tools/larch3_grammar_experiment_support.cpp)
target_link_libraries(larch3-grammar-endpoint-experiment PRIVATE ogi_phylo)
target_compile_options(larch3-grammar-endpoint-experiment PRIVATE -Wformat=2 -Werror=format)
add_executable(larch3-grammar-regional-experiment tools/larch3_grammar_regional_main.cpp
  tools/larch3_grammar_regional_search.cpp tools/larch3_grammar_regional_run.cpp
  tools/larch3_grammar_experiment_support.cpp)
target_link_libraries(larch3-grammar-regional-experiment PRIVATE ogi_phylo)
target_compile_options(larch3-grammar-regional-experiment PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_fasta_newick tools/fasta_newick.cpp)
target_link_libraries(ogi_phylo_fasta_newick PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_fasta_newick PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_vcf tools/vcf.cpp)
target_link_libraries(ogi_phylo_vcf PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_vcf PRIVATE -Wformat=2 -Werror=format)
if(LARCH3_BUILD_LARCH3)
  add_library(ogi_larch3 src/larch3.cpp src/larch3_workspace.cpp src/larch3_workspace_core.cpp src/larch3_extract.cpp src/larch3_merge_clade.cpp
    src/larch3_merge_clades_into.cpp src/larch3_merge_fragment.cpp src/larch3_merger.cpp src/larch3_merger_workbench.cpp
    src/larch3_syntax_grammar.cpp src/larch3_semantic_grammar.cpp src/larch3_walk_response.cpp
    src/larch3_checkpoint_response.cpp src/larch3_fanout_response.cpp
    src/larch3_checkpoint_fanout_response.cpp src/larch3_weighted_response.cpp
    src/larch3_collect_all_response.cpp src/larch3_collect_rounds_response.cpp src/larch3_trim_response.cpp
    src/larch3_automatic_response.cpp src/larch3_subdags_prepared_response.cpp src/larch3_resume_response.cpp
    src/larch3_grammar_union_trace.cpp)
  target_include_directories(ogi_larch3 PUBLIC include)
  include(CheckCXXSourceCompiles)
  set(_ogi_phylo_required_defs "${CMAKE_REQUIRED_DEFINITIONS}")
  list(APPEND CMAKE_REQUIRED_DEFINITIONS -D_GNU_SOURCE)
  check_cxx_source_compiles([[
    #include <stdio.h>
    #include <sys/types.h>
    static ssize_t write_cookie(void*, const char*, size_t) { return 0; }
    int main() {
      cookie_io_functions_t callbacks{};
      callbacks.write = write_cookie;
      FILE* stream = fopencookie(nullptr, "w", callbacks);
      if (stream) fclose(stream);
      return 0;
    }
  ]] LARCH3_HAVE_FOPENCOOKIE)
  set(CMAKE_REQUIRED_DEFINITIONS "${_ogi_phylo_required_defs}")
  unset(_ogi_phylo_required_defs)
  set_property(SOURCE src/larch3_machine_session.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    _GNU_SOURCE "LARCH3_HAVE_FOPENCOOKIE=$<BOOL:${LARCH3_HAVE_FOPENCOOKIE}>")
  target_compile_definitions(ogi_larch3 PUBLIC LARCH3_RESEARCH_CONTROLS=1)
  target_sources(ogi_larch3 PRIVATE src/larch3_import.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_machine_session.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_rs_session_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/staged_graph_output.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_diverse.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_edge_penalties.cpp)
target_sources(ogi_larch3 PRIVATE src/larch3_score_histogram.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_native_dag_chart.cpp src/larch3_native_dag_chart_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_native_chart_grammar.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_native_chart_session.cpp src/larch3_native_chart_session_workbench.cpp
    src/larch3_native_chart_session_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_root.cpp src/larch3_root_chart.cpp src/larch3_root_discover.cpp
    src/larch3_root_expand.cpp src/larch3_root_modes.cpp src/larch3_root_frontier.cpp
    src/larch3_root_lineage.cpp src/larch3_root_probes.cpp src/larch3_root_history.cpp src/larch3_root_temporal.cpp
    src/larch3_root_rights.cpp src/larch3_root_sheaf.cpp src/larch3_root_retain.cpp
    src/larch3_joint_rank.cpp src/larch3_root_rank.cpp src/larch3_root_rank_cost.cpp src/larch3_root_rank_math.cpp
    src/larch3_root_neutral.cpp
    src/larch3_root_watch.cpp
    src/larch3_root_access.cpp
    src/larch3_root_screen.cpp
    src/larch3_root_uphill.cpp src/larch3_root_close.cpp src/larch3_root_seed.cpp src/larch3_root_alias.cpp src/larch3_joint_route.cpp
    src/larch3_root_grammar.cpp src/larch3_root_repair.cpp
    src/larch3_companion.cpp
    src/larch3_joint.cpp src/larch3_joint_guidance.cpp
    src/larch3_joint_profile.cpp src/larch3_joint_proof.cpp
    src/larch3_joint_priority.cpp
    src/larch3_joint_condition.cpp
    src/larch3_joint_recover.cpp
    src/larch3_joint_refinement.cpp
    src/larch3_joint_request.cpp
    src/larch3_joint_contacts.cpp
    src/larch3_joint_spectral.cpp
    src/larch3_joint_pricing.cpp
    src/larch3_joint_g4.cpp
    src/larch3_coverage.cpp
    src/larch3_shape.cpp
    src/larch3_shape_verify.cpp
    src/larch3_quartet_prices.cpp
    src/larch3_quartet_check.cpp
    src/larch3_quartet_search.cpp
    src/larch3_quartet_cli.cpp
    src/larch3_joint_snapshot.cpp
    src/larch3_joint_trace.cpp
    src/larch3_plateau.cpp src/larch3_plateau_owner.cpp
    src/larch3_plateau_exchange.cpp
    src/larch3_root_novelty.cpp
    src/larch3_plateau_pairs.cpp src/larch3_plateau_pure.cpp src/larch3_plateau_regions.cpp src/larch3_plateau_spr.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_native_enrichment.cpp src/larch3_native_enrichment_grammar.cpp src/larch3_native_enrichment_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_native_chart_part.cpp src/larch3_native_chart_part_grammar.cpp src/larch3_native_chart_part_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_topology_bound.cpp src/larch3_topology_bound_grammar.cpp
    src/larch3_topology_bound_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_topology_certify.cpp src/larch3_topology_certify_combined.cpp
    src/larch3_topology_certify_combined_response.cpp src/topology_certify_plan.cpp
    src/larch3_topology_certify_grammar.cpp src/larch3_topology_certify_response.cpp
    src/topology_certify_hybrid.cpp
    src/topology_family_slack.cpp
    src/topology_certify_paid.cpp
    src/topology_certify_wide.cpp
    src/topology_certify_recover.cpp
    src/topology_certify_wedge.cpp
    src/topology_certify_transfer.cpp
    src/topology_certify_portfolios.cpp
    src/topology_certify_compose.cpp
    src/topology_certify_guards.cpp
    src/topology_certify_attribution.cpp
    src/topology_certify_branch_bank.cpp
    src/topology_certify_discovery_state.cpp
    src/topology_certify_complement_search.cpp
    src/topology_certify_projection_search.cpp src/topology_certify_branch.cpp
    src/topology_certify_fixing.cpp
    src/topology_certify_shape_search.cpp
    src/topology_certify_conflicts.cpp
    src/topology_certify_joint_conflicts.cpp
    src/topology_certify_counter.cpp
    src/topology_certify_counter_bank.cpp
    src/topology_certify_projections.cpp
    src/topology_certify_target.cpp
    src/topology_certify_round.cpp
    src/topology_certify_restart.cpp
    src/topology_certify_bridge.cpp
    src/topology_certify_diversity.cpp
    src/topology_certify_archive.cpp
    src/topology_certify_growth.cpp
    src/topology_certify_retention.cpp
    src/topology_certify_tighten.cpp
    src/topology_certify_spread.cpp
    src/larch3_joint_portfolio.cpp
    src/larch3_joint_menu.cpp
    src/larch3_joint_temporal.cpp
    src/larch3_joint_alternatives.cpp
    src/larch3_joint_tbr.cpp
    src/larch3_joint_construct.cpp
    src/larch3_joint_pair.cpp
    src/larch3_joint_five.cpp
    src/larch3_joint_window.cpp
    src/larch3_joint_forecast.cpp
    src/larch3_joint_slots.cpp
    src/topology_certify_wide_write.cpp
    src/larch3_joint_widen.cpp
    src/topology_certify_verify.cpp src/topology_certify_verify_banks.cpp src/topology_certify_verify_cutoff.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_native_chart_context.cpp src/larch3_native_chart_context_grammar.cpp src/larch3_native_chart_context_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_native_chart_portfolio.cpp src/larch3_native_chart_portfolio_grammar.cpp src/larch3_native_chart_portfolio_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_native_chart_enrich.cpp src/larch3_native_chart_enrich_grammar.cpp src/larch3_native_chart_enrich_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_native_chart_join.cpp src/larch3_native_chart_join_grammar.cpp src/larch3_native_chart_join_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_merger_enrichment_grammar.cpp src/larch3_merger_enrichment_response.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_spr_checkpoint.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_rs_score.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_rs_fold.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_rs_locus_spr.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_rs_local_search_session.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_rs_local_contributors.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_rs_chart_builder.cpp)
  target_sources(ogi_larch3 PRIVATE src/larch3_rs_conditional_chart.cpp)
  target_link_libraries(ogi_larch3 PUBLIC ogi_phylo ckit::core ckit::grammar)
  target_compile_options(ogi_larch3 PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter)
  add_executable(larch3 tools/larch3.cpp)
  target_link_libraries(larch3 PRIVATE ogi_larch3)
  target_compile_options(larch3 PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_science tools/larch3_science.cpp)
  target_include_directories(ogi_phylo_larch3_science PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_science PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_science PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_lifecycle tools/larch3_lifecycle.cpp)
  target_include_directories(ogi_phylo_larch3_lifecycle PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_lifecycle PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_lifecycle PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_graph_drop tools/larch3_graph_drop.cpp)
  target_include_directories(ogi_phylo_larch3_graph_drop PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_graph_drop PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_graph_drop PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_workspace_inventory tools/larch3_workspace_inventory.cpp)
  target_include_directories(ogi_phylo_larch3_workspace_inventory PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_workspace_inventory PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_workspace_inventory PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_save_reload tools/larch3_save_reload.cpp)
  target_include_directories(ogi_phylo_larch3_save_reload PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_save_reload PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_save_reload PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_fitch_batch tools/larch3_fitch_batch.cpp)
  target_include_directories(ogi_phylo_larch3_fitch_batch PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_fitch_batch PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_fitch_batch PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_named_merge tools/larch3_named_merge.cpp)
  target_include_directories(ogi_phylo_larch3_named_merge PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_named_merge PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_named_merge PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_sample_batch tools/larch3_sample_batch.cpp)
  target_include_directories(ogi_phylo_larch3_sample_batch PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_sample_batch PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_sample_batch PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_spr_batch tools/larch3_spr_batch.cpp)
  target_include_directories(ogi_phylo_larch3_spr_batch PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_spr_batch PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_spr_batch PRIVATE -Wformat=2 -Werror=format)
  add_executable(ogi_phylo_larch3_fitch_stream tools/larch3_fitch_stream.cpp)
  target_include_directories(ogi_phylo_larch3_fitch_stream PRIVATE tests)
  target_link_libraries(ogi_phylo_larch3_fitch_stream PRIVATE ogi_larch3)
  target_compile_options(ogi_phylo_larch3_fitch_stream PRIVATE -Wformat=2 -Werror=format)
endif()
add_executable(ogi_phylo_fitch_journal tools/fitch_journal.cpp)
target_include_directories(ogi_phylo_fitch_journal PRIVATE tests)
target_link_libraries(ogi_phylo_fitch_journal PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_fitch_journal PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_measure tools/measure_process.cpp)
target_link_libraries(ogi_phylo_measure PRIVATE ogi::strict)
add_executable(ogi_phylo_merge_prepare_bench tools/merge_prepare_bench.cpp)
target_link_libraries(ogi_phylo_merge_prepare_bench PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_merge_prepare_bench PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_spr_merge tools/spr_merge.cpp)
target_link_libraries(ogi_phylo_spr_merge PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_spr_merge PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_working_fitch tools/working_fitch.cpp)
target_link_libraries(ogi_phylo_working_fitch PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_working_fitch PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_retained_spr tools/retained_spr.cpp)
target_link_libraries(ogi_phylo_retained_spr PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_retained_spr PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_anchored_retained tools/anchored_retained_spr.cpp)
target_link_libraries(ogi_phylo_anchored_retained PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_anchored_retained PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_anchored_retained_session tools/anchored_retained_session.cpp)
target_link_libraries(ogi_phylo_anchored_retained_session PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_anchored_retained_session PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_anchored_retained_groups tools/anchored_retained_groups.cpp)
target_link_libraries(ogi_phylo_anchored_retained_groups PRIVATE ogi_phylo)
target_compile_options(ogi_phylo_anchored_retained_groups PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_verify_sampling tools/verify_sampling.cpp)
target_link_libraries(ogi_phylo_verify_sampling PRIVATE ogi_phylo)
add_executable(ogi_phylo_verify_fitch tools/verify_fitch.cpp)
target_link_libraries(ogi_phylo_verify_fitch PRIVATE ogi_phylo)
add_executable(ogi_phylo_verify_anchor tools/verify_anchor.cpp)
target_link_libraries(ogi_phylo_verify_anchor PRIVATE ogi_phylo)

if(LARCH3_BUILD_REFERENCE)
  if(NOT LARCH3_WITH_ZLIB)
    message(FATAL_ERROR "Reference tool requires LARCH3_WITH_ZLIB")
  endif()
  find_package(ZLIB REQUIRED)
  add_executable(ogi_phylo_larch2_reference
    tools/larch2_reference.cpp "${LARCH3_LARCH2_SOURCE}/src/protobuf.cpp")
  target_include_directories(ogi_phylo_larch2_reference PRIVATE "${LARCH3_LARCH2_SOURCE}/include")
  target_compile_options(ogi_phylo_larch2_reference PRIVATE -freflection)
  target_link_libraries(ogi_phylo_larch2_reference PRIVATE Threads::Threads ZLIB::ZLIB)
  add_executable(ogi_phylo_convert_reference tools/convert_reference.cpp
    "${LARCH3_LARCH2_SOURCE}/src/protobuf.cpp" "${LARCH3_LARCH2_SOURCE}/src/protobuf_encode.cpp")
  target_include_directories(ogi_phylo_convert_reference PRIVATE "${LARCH3_LARCH2_SOURCE}/include")
  target_compile_options(ogi_phylo_convert_reference PRIVATE -freflection)
  target_link_libraries(ogi_phylo_convert_reference PRIVATE Threads::Threads ZLIB::ZLIB)
  add_executable(ogi_phylo_verify_native tools/verify_native.cpp)
  target_link_libraries(ogi_phylo_verify_native PRIVATE ogi_phylo)
endif()

if(BUILD_TESTING)
  file(GLOB campaign_tests CONFIGURE_DEPENDS "test/test_*.cpp" "tests/test_*.cpp")
  foreach(source IN LISTS campaign_tests)
    get_filename_component(name "${source}" NAME_WE)
    # These argument-bearing Originals have explicit fixture-aware registration.
    if(name STREQUAL "test_rs_local_retained_multi_original" OR
       name STREQUAL "test_larch3_rs_local_retained_multi_original" OR
       name STREQUAL "test_rs_local_parts_original" OR
       name STREQUAL "test_larch3_rs_local_parts_original")
      continue()
    endif()
    if((name MATCHES "^test_larch3($|_)" OR name STREQUAL "test_fanout_response_io") AND NOT LARCH3_BUILD_LARCH3)
      continue()
    endif()
    add_executable("${name}" "${source}")
    target_link_libraries("${name}" PRIVATE ogi_phylo)
    if(name STREQUAL "test_runtime_owned_aligned_region")
      target_link_options("${name}" PRIVATE "LINKER:--wrap=malloc")
    endif()
    if(name STREQUAL "test_rs_chart_builder")
      target_link_options("${name}" PRIVATE "LINKER:--wrap=malloc")
    endif()
    if(name STREQUAL "test_rs_conditional_chart")
      target_link_options("${name}" PRIVATE "LINKER:--wrap=malloc")
    endif()
    if(name STREQUAL "test_owned_native_file_adapter")
      target_link_options("${name}" PRIVATE
        "LINKER:--wrap=fstat" "LINKER:--wrap=fcntl")
    endif()
    if(name MATCHES "^test_larch3($|_)" OR name STREQUAL "test_fanout_response_io")
      target_link_libraries("${name}" PRIVATE ogi_larch3)
    endif()
    if(LARCH3_WITH_ZLIB)
      target_compile_definitions("${name}" PRIVATE LARCH3_ZLIB=1)
    endif()
    add_test(NAME "${name}" COMMAND "${name}")
    set_tests_properties("${name}" PROPERTIES TIMEOUT 60)
    if(name STREQUAL "test_runtime_owned_aligned_region")
      set_tests_properties("${name}" PROPERTIES TIMEOUT 240)
    endif()
    if(name STREQUAL "test_rs_chart_builder")
      set_tests_properties("${name}" PROPERTIES TIMEOUT 180)
    endif()
    if(name STREQUAL "test_rs_conditional_chart")
      set_tests_properties("${name}" PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
    endif()
    if(name MATCHES "^test_larch3_(science|lifecycle|drop|objects|save|fitch|merge|sample_batch|spr_batch|feedback|numeric|constants|paths|stay|validate|extract)$" OR name MATCHES "^test_fitch_(stream|journal|events|bulk)$" OR name STREQUAL "test_validation_batch")
      set_tests_properties("${name}" PROPERTIES TIMEOUT 180)
    endif()
    if(name STREQUAL "test_larch3_extract_many")
      set_tests_properties("${name}" PROPERTIES TIMEOUT 180)
    endif()
    if(name STREQUAL "test_larch3_fragment_spr")
      set_tests_properties("${name}" PROPERTIES TIMEOUT 180)
    endif()
    if(name STREQUAL "test_larch3_merge_clade")
      set_tests_properties("${name}" PROPERTIES TIMEOUT 180)
    endif()
    if(name STREQUAL "test_larch3_merge_clades")
      set_tests_properties("${name}" PROPERTIES TIMEOUT 180)
    endif()
    if(name STREQUAL "test_larch3_merge_clades_into")
      set_tests_properties("${name}" PROPERTIES TIMEOUT 180)
    endif()
    if(name STREQUAL "test_context_fragments_final" OR name STREQUAL "test_larch3_merge_fragments_final")
      set_tests_properties("${name}" PROPERTIES TIMEOUT 180)
    endif()
  endforeach()
  if(TEST test_larch3_rs_part_bank_round)
    set_tests_properties(test_larch3_rs_part_bank_round PROPERTIES TIMEOUT 180)
  endif()
  if(TEST test_larch3_rs_sampled_round)
    set_tests_properties(test_larch3_rs_sampled_round PROPERTIES TIMEOUT 180)
  endif()
  if(TEST test_larch3_rs_part_bank_continuation)
    set_tests_properties(test_larch3_rs_part_bank_continuation PROPERTIES TIMEOUT 180)
  endif()
  if(TEST test_larch3_rs_part_bank_objective)
    set_tests_properties(test_larch3_rs_part_bank_objective PROPERTIES TIMEOUT 180)
  endif()
  if(TEST test_larch3_rs_part_bank_stage)
    set_tests_properties(test_larch3_rs_part_bank_stage PROPERTIES TIMEOUT 180)
  endif()
  if(TARGET test_larch3_rs_sampled_search)
    target_link_options(test_larch3_rs_sampled_search PRIVATE "LINKER:--wrap=malloc")
    set_tests_properties(test_larch3_rs_sampled_search PROPERTIES TIMEOUT 180)
  endif()
  if(TEST test_larch3_rs_sampled_seed_authority)
    set_tests_properties(test_larch3_rs_sampled_seed_authority PROPERTIES TIMEOUT 180)
  endif()
  if(TARGET test_fd_write_consumers)
    target_link_options(test_fd_write_consumers PRIVATE "LINKER:--wrap=write")
    if(TEST test_fd_write_consumers)
      set_tests_properties(test_fd_write_consumers PROPERTIES TIMEOUT 180)
    endif()
  endif()
  if(TARGET test_proof_map_sink_adapters)
    target_sources(test_proof_map_sink_adapters PRIVATE
    tests/proof_anchor_map_sink_probe.cpp tests/proof_scored_spr_map_sink_probe.cpp
    tests/proof_retained_groups_map_sink_probe.cpp tests/proof_retained_session_map_sink_probe.cpp)
    target_link_options(test_proof_map_sink_adapters PRIVATE
      "LINKER:--wrap=open" "LINKER:--wrap=write" "LINKER:--wrap=close")
    if(TEST test_proof_map_sink_adapters)
      set_tests_properties(test_proof_map_sink_adapters PROPERTIES TIMEOUT 180)
    endif()
  endif()
  # The expanded ownership/policy crossings are intentionally bounded, but
  # instrumented builds need more than the ordinary native test's 60 seconds.
  set_tests_properties(test_sampling_session test_sampling_view test_spr_view test_working_fitch test_working_fitch_stream test_working_fitch_batch test_spr_trial test_retained_spr test_spr_anchored test_compact_snapshot test_anchored_retained test_retained_spr_resume test_anchored_retained_session test_anchored_retained_groups test_radius_spr test_radius_spr_descent PROPERTIES TIMEOUT 180)
  set_tests_properties(test_radius_spr_collect PROPERTIES TIMEOUT 180)
  set_tests_properties(test_radius_spr_walk PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_joint_profiles PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_joint_bnb PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_joint_cache PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_joint_completion PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_joint_candidates PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_joint_minima test_rs_attached_minimum PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_joint_dominance PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_context_bounded PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_fold_input_order PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_spr PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_spr_descent PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_spr_batches PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_context_family PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_part_joint PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_part_partitions test_rs_part_four_partitions PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_part_cache PROPERTIES TIMEOUT 180)
  set_tests_properties(test_rs_part_cache_early PROPERTIES TIMEOUT 180)
  if(LARCH3_BUILD_LARCH3)
    set_tests_properties(test_larch3_rs_part_three PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_rs_part_authored_modes PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_rs_part_anchor PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_rs_part_partitions test_larch3_rs_part_four_partitions PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_rs_part_bank PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_rs_part_bank_checkpoint PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_rs_part_bank_partitioned PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_rs_part_bank_partitioned_checkpoint PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_rs_part_bank_pair PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_rs_part_bank_pair_bnb PROPERTIES TIMEOUT 180)
    if(TEST test_larch3_rs_part_bank_pair_cached)
      set_tests_properties(test_larch3_rs_part_bank_pair_cached PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_select)
      set_tests_properties(test_larch3_rs_part_bank_pair_select PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_identity_reuse)
      set_tests_properties(test_larch3_rs_part_bank_pair_identity_reuse PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_identity_seed)
      set_tests_properties(test_larch3_rs_part_bank_pair_identity_seed PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_secondary_donors)
      set_tests_properties(test_larch3_rs_part_bank_secondary_donors PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_uncached_select)
      set_tests_properties(test_larch3_rs_part_bank_pair_uncached_select PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_uncached_reuse)
      set_tests_properties(test_larch3_rs_part_bank_pair_uncached_reuse PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_uncached_identity)
      set_tests_properties(test_larch3_rs_part_bank_pair_uncached_identity PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_prepare_select)
      set_tests_properties(test_larch3_rs_part_bank_pair_prepare_select PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_inside_reuse)
      set_tests_properties(test_larch3_rs_part_bank_pair_inside_reuse PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_left_dag)
      set_tests_properties(test_larch3_rs_part_bank_pair_left_dag PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_left_cache)
      set_tests_properties(test_larch3_rs_part_bank_pair_left_cache PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_pair_prefix_select)
      set_tests_properties(test_larch3_rs_part_bank_pair_prefix_select PROPERTIES TIMEOUT 180)
    endif()
  endif()
  if(LARCH3_BUILD_LARCH3)
    set_tests_properties(test_larch3_spr_min_feedback test_larch3_spr_min_collect test_larch3_merger_collect test_larch3_merger_collect_neutral PROPERTIES TIMEOUT 180)
    set_tests_properties(test_larch3_merger_walk_neutral PROPERTIES TIMEOUT 180)
  endif()
  if(LARCH3_SANITIZER STREQUAL "thread")
    # The legacy exhaustive sampler matrix exceeds 60s even in isolation under
    # unoptimized TSan. Keep its workload and instrumentation; bound it like the
    # larger ownership tests rather than imposing a host-speed requirement.
    set_tests_properties(test_sampling PROPERTIES TIMEOUT 180)
  endif()
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  if(TARGET test_larch3_rs_part_bank_round AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_round_cli.py")
    add_test(NAME test_larch3_rs_part_bank_round_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_round_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_round_cli PROPERTIES TIMEOUT 180)
  endif()
  if(TARGET test_larch3_rs_sampled_round AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_sampled_round_cli.py")
    add_test(NAME test_larch3_rs_sampled_round_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_sampled_round_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_sampled_round_cli PROPERTIES TIMEOUT 180)
  endif()
  if(TARGET test_larch3_rs_part_bank_continuation AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_continuation_cli.py")
    add_test(NAME test_larch3_rs_part_bank_continuation_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_continuation_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_continuation_cli PROPERTIES TIMEOUT 180)
  endif()
  if(TARGET test_larch3_rs_part_bank_objective AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_objective_cli.py")
    add_test(NAME test_larch3_rs_part_bank_objective_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_objective_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_objective_cli PROPERTIES TIMEOUT 180)
  endif()
  if(TARGET test_larch3_rs_part_bank_stage AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_stage_cli.py")
    add_test(NAME test_larch3_rs_part_bank_stage_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_stage_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_stage_cli PROPERTIES TIMEOUT 180)
  endif()
  if(TARGET test_larch3_rs_sampled_search AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_sampled_search_cli.py")
    add_test(NAME test_larch3_rs_sampled_search_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_sampled_search_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_sampled_search_cli PROPERTIES TIMEOUT 180)
  endif()
  if(TARGET test_larch3_rs_sampled_seed_authority AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_sampled_seed_authority_cli.py")
    add_test(NAME test_larch3_rs_sampled_seed_authority_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_sampled_seed_authority_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_sampled_seed_authority_cli PROPERTIES TIMEOUT 180)
  endif()
  add_test(NAME test_decimal_importers_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_decimal_importers_cli.py" --fasta-newick "$<TARGET_FILE:ogi_phylo_fasta_newick>" --vcf "$<TARGET_FILE:ogi_phylo_vcf>")
  set_tests_properties(test_decimal_importers_cli PROPERTIES TIMEOUT 180)
  if(LARCH3_BUILD_LARCH3)
    add_test(NAME test_decimal_u64_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_decimal_u64_cli.py" --larch3 "$<TARGET_FILE:larch3>" --ogi "$<TARGET_FILE:ogi-phylo>")
    set_tests_properties(test_decimal_u64_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_science_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_science_campaign.py")
    add_test(NAME test_larch3_rs_score_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_score_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_score_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_fold_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_fold_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_fold_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_fold_input_order_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_fold_input_order_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_fold_input_order_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_spr_sweep_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_spr_sweep_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_spr_sweep_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_spr_descent_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_spr_descent_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_spr_descent_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_spr_batches_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_spr_batches_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_spr_batches_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_display_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_display_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_display_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_joint_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_joint_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_joint_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_cache_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_cache_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_cache_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_three_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_three_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_three_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_authored_modes_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_authored_modes_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_authored_modes_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_anchor_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_anchor_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_anchor_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_partitions_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_partitions_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_partitions_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_four_partitions_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_four_partitions_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_four_partitions_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_checkpoint_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_checkpoint_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_checkpoint_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_partitioned_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_partitioned_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_partitioned_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_partitioned_checkpoint_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_partitioned_checkpoint_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_partitioned_checkpoint_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_bnb_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_bnb_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_bnb_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_cached_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_cached_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_cached_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_select_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_select_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_select_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_identity_reuse_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_identity_reuse_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_identity_reuse_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_identity_seed_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_identity_seed_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_identity_seed_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_secondary_donors_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_secondary_donors_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_secondary_donors_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_uncached_select_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_uncached_select_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_uncached_select_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_uncached_reuse_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_uncached_reuse_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_uncached_reuse_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_uncached_identity_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_uncached_identity_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_uncached_identity_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_prepare_select_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_prepare_select_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_prepare_select_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_prefix_select_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_prefix_select_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_prefix_select_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_left_cache_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_left_cache_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_left_cache_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_left_dag_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_left_dag_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_left_dag_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_bank_pair_inside_reuse_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_inside_reuse_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_inside_reuse_cli PROPERTIES TIMEOUT 180)
    if(TEST test_larch3_rs_part_bank_pair_cached_early)
      set_tests_properties(test_larch3_rs_part_bank_pair_cached_early PROPERTIES TIMEOUT 180)
    endif()
    add_test(NAME test_larch3_rs_part_bank_pair_cached_early_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_pair_cached_early_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_pair_cached_early_cli PROPERTIES TIMEOUT 180)
    if(TEST test_larch3_rs_part_bank_triple)
      set_tests_properties(test_larch3_rs_part_bank_triple PROPERTIES TIMEOUT 180)
    endif()
    add_test(NAME test_larch3_rs_part_bank_triple_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_triple_cli PROPERTIES TIMEOUT 180)
    if(TEST test_larch3_rs_part_bank_triple_global_bnb)
      set_tests_properties(test_larch3_rs_part_bank_triple_global_bnb PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_triple_prepare_global_bnb)
      set_tests_properties(test_larch3_rs_part_bank_triple_prepare_global_bnb PROPERTIES TIMEOUT 180)
    endif()
    add_test(NAME test_larch3_rs_part_bank_triple_global_bnb_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_global_bnb_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_triple_global_bnb_cli PROPERTIES TIMEOUT 180)
    if(TARGET test_larch3_rs_part_bank_triple_aux_inside_reuse AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_aux_inside_reuse_cli.py")
      set_tests_properties(test_larch3_rs_part_bank_triple_aux_inside_reuse PROPERTIES TIMEOUT 180)
      add_test(NAME test_larch3_rs_part_bank_triple_aux_inside_reuse_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_aux_inside_reuse_cli.py" --larch3 "$<TARGET_FILE:larch3>")
      set_tests_properties(test_larch3_rs_part_bank_triple_aux_inside_reuse_cli PROPERTIES TIMEOUT 180)
    endif()
    if(TARGET test_larch3_rs_part_bank_triple_a_inside_reuse AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_a_inside_reuse_cli.py")
      set_tests_properties(test_larch3_rs_part_bank_triple_a_inside_reuse PROPERTIES TIMEOUT 180)
      add_test(NAME test_larch3_rs_part_bank_triple_a_inside_reuse_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_a_inside_reuse_cli.py" --larch3 "$<TARGET_FILE:larch3>")
      set_tests_properties(test_larch3_rs_part_bank_triple_a_inside_reuse_cli PROPERTIES TIMEOUT 180)
    endif()
    if(TARGET test_larch3_rs_part_bank_triple_shared_prepare AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_shared_prepare_cli.py")
      set_tests_properties(test_larch3_rs_part_bank_triple_shared_prepare PROPERTIES TIMEOUT 180)
      add_test(NAME test_larch3_rs_part_bank_triple_shared_prepare_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_shared_prepare_cli.py" --larch3 "$<TARGET_FILE:larch3>")
      set_tests_properties(test_larch3_rs_part_bank_triple_shared_prepare_cli PROPERTIES TIMEOUT 180)
    endif()
    if(TARGET test_larch3_rs_part_bank_triple_active_a_profile AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_active_a_profile_cli.py")
      set_tests_properties(test_larch3_rs_part_bank_triple_active_a_profile PROPERTIES TIMEOUT 180)
      add_test(NAME test_larch3_rs_part_bank_triple_active_a_profile_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_active_a_profile_cli.py" --larch3 "$<TARGET_FILE:larch3>")
      set_tests_properties(test_larch3_rs_part_bank_triple_active_a_profile_cli PROPERTIES TIMEOUT 180)
    endif()
    if(TARGET test_larch3_rs_part_bank_triple_first_b_profile AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_first_b_profile_cli.py")
      set_tests_properties(test_larch3_rs_part_bank_triple_first_b_profile PROPERTIES TIMEOUT 180)
      add_test(NAME test_larch3_rs_part_bank_triple_first_b_profile_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_first_b_profile_cli.py" --larch3 "$<TARGET_FILE:larch3>")
      set_tests_properties(test_larch3_rs_part_bank_triple_first_b_profile_cli PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_triple_prefix_select)
      set_tests_properties(test_larch3_rs_part_bank_triple_prefix_select PROPERTIES TIMEOUT 180)
    endif()
    if(TEST test_larch3_rs_part_bank_triple_bnb)
      set_tests_properties(test_larch3_rs_part_bank_triple_bnb PROPERTIES TIMEOUT 180)
    endif()
    add_test(NAME test_larch3_rs_part_bank_triple_bnb_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_triple_bnb_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_bank_triple_bnb_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_part_cache_early_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_cache_early_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_part_cache_early_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_share_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_share_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_share_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_union_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_union_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_union_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_envelopes_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_envelopes_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_envelopes_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_context_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_context_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_context_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_context_envelopes_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_context_envelopes_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_context_envelopes_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_joint_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_joint_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_joint_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_joint_profiles_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_joint_profiles_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_joint_profiles_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_joint_bnb_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_joint_bnb_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_joint_bnb_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_joint_cache_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_joint_cache_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_joint_cache_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_joint_completion_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_joint_completion_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_joint_completion_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_joint_candidates_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_joint_candidates_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_joint_candidates_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_joint_minima_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_joint_minima_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_joint_minima_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_joint_dominance_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_joint_dominance_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_joint_dominance_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_context_joint_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_context_joint_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_context_joint_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_context_bounded_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_context_bounded_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_context_bounded_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_checkpoint_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_checkpoint_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_checkpoint_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_site_patterns_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_site_patterns_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_site_patterns_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rs_sparse_rows_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_sparse_rows_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_sparse_rows_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_lifecycle_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_lifecycle_campaign.py")
    add_test(NAME test_larch3_graph_drop_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_graph_drop_campaign.py")
    add_test(NAME test_larch3_workspace_inventory_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_workspace_inventory_campaign.py")
    add_test(NAME test_larch3_save_reload_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_save_reload_campaign.py")
    add_test(NAME test_larch3_fitch_batch_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_fitch_batch_campaign.py")
    add_test(NAME test_larch3_named_merge_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_named_merge_campaign.py")
    add_test(NAME test_larch3_sample_batch_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_sample_batch_campaign.py")
    add_test(NAME test_larch3_spr_batch_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_batch_campaign.py")
    add_test(NAME test_larch3_fitch_stream_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_fitch_stream_campaign.py")
    add_test(NAME test_larch3_genome_access_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_genome_access_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_genome_access_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_submission_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_submission_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_submission_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_graph_commands_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_graph_commands_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_graph_commands_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_prepared_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_prepared_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merge_prepared_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_add_prepared_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_add_prepared_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merger_add_prepared_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_sampling_extraction_grammar_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_sampling_extraction_grammar_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_sampling_extraction_grammar_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_remaining_grammar_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_remaining_grammar_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_remaining_grammar_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_budgeted_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_budgeted_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_budgeted_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_checkpoint_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_checkpoint_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_checkpoint_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_fanout_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_fanout_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_fanout_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_checkpoints_fanout_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_checkpoints_fanout_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_checkpoints_fanout_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_weighted_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_weighted_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_weighted_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_collect_all_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_collect_all_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_collect_all_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_collect_rounds_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_collect_rounds_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_collect_rounds_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_trim_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_trim_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_trim_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_optimize_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_optimize_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_optimize_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_optimizer_session_grammar_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_optimizer_session_grammar_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_optimizer_session_grammar_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_weight_modes_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_weight_modes_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_weight_modes_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_weight_batches_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_weight_batches_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_weight_batches_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_rf_grammar_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rf_grammar_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rf_grammar_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_ua_free_optimizer_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_ua_free_optimizer_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_ua_free_optimizer_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_optimize_drift_grammar_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_optimize_drift_grammar_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_optimize_drift_grammar_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_radius_index_guards_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_radius_index_guards_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_radius_index_guards_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_subdags_prepared_command_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_subdags_prepared_command_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_subdags_prepared_command_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_stay_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_stay_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    add_test(NAME test_larch3_stay_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_stay_campaign.py")
    set_tests_properties(test_larch3_stay_cli test_larch3_stay_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_validate_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_validate_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    add_test(NAME test_larch3_validate_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_validate_campaign.py")
    set_tests_properties(test_larch3_validate_cli test_larch3_validate_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_extract_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_extract_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    add_test(NAME test_larch3_extract_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_extract_campaign.py")
    set_tests_properties(test_larch3_extract_cli test_larch3_extract_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_fragment_fitch_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_fragment_fitch_campaign.py")
    set_tests_properties(test_larch3_fragment_fitch_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_extract_many_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_extract_many_campaign.py")
    set_tests_properties(test_larch3_extract_many_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_fragment_spr_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_fragment_spr_campaign.py")
    set_tests_properties(test_larch3_fragment_spr_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_clade_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_clade_campaign.py")
    set_tests_properties(test_larch3_merge_clade_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_clades_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_clades_campaign.py")
    set_tests_properties(test_larch3_merge_clades_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_fragment_fitch_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_fragment_fitch_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_fragment_fitch_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_extract_many_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_extract_many_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_extract_many_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_fragment_spr_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_fragment_spr_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_fragment_spr_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_clade_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_clade_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merge_clade_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_clades_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_clades_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merge_clades_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_clades_into_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_clades_into_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merge_clades_into_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_clades_into_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_clades_into_campaign.py")
    set_tests_properties(test_larch3_merge_clades_into_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_fragment_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_fragment_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merge_fragment_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_fragment_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_fragment_campaign.py")
    set_tests_properties(test_larch3_merge_fragment_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_fragments_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_fragments_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merge_fragments_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_fragments_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_fragments_campaign.py")
    set_tests_properties(test_larch3_merge_fragments_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_fragments_final_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_fragments_final_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merge_fragments_final_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_fragments_final_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_fragments_final_campaign.py")
    set_tests_properties(test_larch3_merge_fragments_final_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_subdag_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_subdag_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merge_subdag_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_subdag_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_subdag_campaign.py")
    set_tests_properties(test_larch3_merge_subdag_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_subdags_final_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_subdags_final_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merge_subdags_final_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merge_subdags_final_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merge_subdags_final_campaign.py")
    set_tests_properties(test_larch3_merge_subdags_final_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merger_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_campaign.py")
    set_tests_properties(test_larch3_merger_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_prepared_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_prepared_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merger_prepared_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_prepared_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_prepared_campaign.py")
    set_tests_properties(test_larch3_merger_prepared_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_add_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_add_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merger_add_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_add_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_add_campaign.py")
    set_tests_properties(test_larch3_merger_add_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_fragment_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_fragment_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merger_fragment_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_fragment_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_fragment_campaign.py")
    set_tests_properties(test_larch3_merger_fragment_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_sample_min_many_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_sample_min_many_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_sample_min_many_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_sample_min_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_sample_min_campaign.py")
    set_tests_properties(test_larch3_sample_min_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_many_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_many_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_spr_min_many_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_campaign.py")
    set_tests_properties(test_larch3_spr_min_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_best_many_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_best_many_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_spr_min_best_many_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_best_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_best_campaign.py")
    set_tests_properties(test_larch3_spr_min_best_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_descent_many_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_descent_many_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_spr_min_descent_many_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_descent_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_descent_campaign.py")
    set_tests_properties(test_larch3_spr_min_descent_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_feedback_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_feedback_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_spr_min_feedback_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_feedback_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_feedback_campaign.py")
    set_tests_properties(test_larch3_spr_min_feedback_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_collect_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_collect_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_spr_min_collect_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_spr_min_collect_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_spr_min_collect_campaign.py")
    set_tests_properties(test_larch3_spr_min_collect_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_collect_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_collect_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merger_collect_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_collect_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_collect_campaign.py")
    set_tests_properties(test_larch3_merger_collect_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_collect_neutral_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_collect_neutral_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merger_collect_neutral_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_collect_neutral_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_collect_neutral_campaign.py")
    set_tests_properties(test_larch3_merger_collect_neutral_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_walk_neutral_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_walk_neutral_cli.py" --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_merger_walk_neutral_cli PROPERTIES TIMEOUT 180)
    add_test(NAME test_larch3_merger_walk_neutral_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_merger_walk_neutral_campaign.py")
    set_tests_properties(test_larch3_merger_walk_neutral_campaign PROPERTIES TIMEOUT 180)
  endif()
  add_test(NAME test_fitch_journal_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_fitch_journal_campaign.py")
  add_test(NAME test_exact_comparison COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_compare_loaders.py")
  add_test(NAME test_sampling_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_sampling_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_sampling>")
  set_tests_properties(test_sampling_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_sampling_session_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_sampling_session_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_sampling>")
  set_tests_properties(test_sampling_session_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_sampling_view_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_sampling_view_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_sampling>")
  set_tests_properties(test_sampling_view_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_sampling_export_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_sampling_export_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_sampling>")
  set_tests_properties(test_sampling_export_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_sampling_parallel_export_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_sampling_parallel_export_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_sampling>")
  set_tests_properties(test_sampling_parallel_export_campaign PROPERTIES TIMEOUT 180)
  set(sampling_spr_reference_args)
  if(LARCH3_BUILD_REFERENCE AND LARCH3_WITH_ZLIB)
    list(APPEND sampling_spr_reference_args --spr-verifier "$<TARGET_FILE:ogi_phylo_verify_native>")
  endif()
  add_test(NAME test_sampling_spr_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_sampling_spr_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" ${sampling_spr_reference_args})
  set_tests_properties(test_sampling_spr_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_spr_merge_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_spr_merge_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --spr-merge "$<TARGET_FILE:ogi_phylo_spr_merge>")
  set_tests_properties(test_spr_merge_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_working_fitch_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_working_fitch_campaign.py"
    --working-fitch "$<TARGET_FILE:ogi_phylo_working_fitch>")
  set_tests_properties(test_working_fitch_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_retained_spr_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_retained_spr_campaign.py"
    --retained-spr "$<TARGET_FILE:ogi_phylo_retained_spr>")
  set_tests_properties(test_retained_spr_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_streaming_fitch_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_streaming_fitch_campaign.py"
    --retained-spr "$<TARGET_FILE:ogi_phylo_retained_spr>")
  set_tests_properties(test_streaming_fitch_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_anchored_retained_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_anchored_retained_spr_campaign.py"
    --anchored-retained "$<TARGET_FILE:ogi_phylo_anchored_retained>")
  set_tests_properties(test_anchored_retained_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_anchored_retained_session_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_anchored_retained_session_campaign.py"
    --anchored-retained-session "$<TARGET_FILE:ogi_phylo_anchored_retained_session>")
  set_tests_properties(test_anchored_retained_session_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_anchored_retained_groups_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_anchored_retained_groups_campaign.py"
    --anchored-retained-groups "$<TARGET_FILE:ogi_phylo_anchored_retained_groups>")
  set_tests_properties(test_anchored_retained_groups_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_anchored_retained_checkpoints_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_anchored_retained_checkpoints_campaign.py"
    --anchored-retained-groups "$<TARGET_FILE:ogi_phylo_anchored_retained_groups>" --ogi "$<TARGET_FILE:ogi-phylo>")
  set_tests_properties(test_anchored_retained_checkpoints_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_fitch_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_fitch_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_fitch>")
  set_tests_properties(test_fitch_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_proof_map_sink_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_proof_map_sink_cli.py"
    --ogi "$<TARGET_FILE:ogi-phylo>")
  set_tests_properties(test_proof_map_sink_cli PROPERTIES TIMEOUT 180)
  set(scored_spr_reference_args)
  if(LARCH3_BUILD_REFERENCE AND LARCH3_WITH_ZLIB)
    list(APPEND scored_spr_reference_args --spr-verifier "$<TARGET_FILE:ogi_phylo_verify_native>"
      --larch2 "$<TARGET_FILE:ogi_phylo_larch2_reference>")
  endif()
  add_test(NAME test_scored_spr_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_scored_spr_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --fitch-verifier "$<TARGET_FILE:ogi_phylo_verify_fitch>" ${scored_spr_reference_args})
  set_tests_properties(test_scored_spr_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_scored_spr_session_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_scored_spr_session_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --fitch-verifier "$<TARGET_FILE:ogi_phylo_verify_fitch>" ${scored_spr_reference_args})
  set_tests_properties(test_scored_spr_session_campaign PROPERTIES TIMEOUT 180)
  set(anchored_reference_args)
  if(LARCH3_BUILD_REFERENCE AND LARCH3_WITH_ZLIB)
    list(APPEND anchored_reference_args --larch2 "$<TARGET_FILE:ogi_phylo_larch2_reference>")
  endif()
  add_test(NAME test_anchored_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_anchored_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_anchor>" ${anchored_reference_args})
  set_tests_properties(test_anchored_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_anchored_session_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_anchored_session_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_anchor>" ${anchored_reference_args})
  set_tests_properties(test_anchored_session_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_anchored_collection_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_anchored_collection_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_anchor>" ${anchored_reference_args})
  set_tests_properties(test_anchored_collection_campaign PROPERTIES TIMEOUT 180)
  add_test(NAME test_anchored_schedule_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_anchored_schedule_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_anchor>" ${anchored_reference_args})
  set_tests_properties(test_anchored_schedule_campaign PROPERTIES TIMEOUT 180)
  if(LARCH3_BUILD_REFERENCE AND LARCH3_WITH_ZLIB)
    add_test(NAME test_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_campaign.py"
      --ogi "$<TARGET_FILE:ogi-phylo>" --larch2 "$<TARGET_FILE:ogi_phylo_larch2_reference>"
      --larch2-source "${LARCH3_LARCH2_SOURCE}")
    set_tests_properties(test_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_merge_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_merge_campaign.py"
      --ogi "$<TARGET_FILE:ogi-phylo>" --larch2 "$<TARGET_FILE:ogi_phylo_larch2_reference>"
      --larch2-source "${LARCH3_LARCH2_SOURCE}")
    set_tests_properties(test_merge_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_frontier_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_frontier_campaign.py"
      --ogi "$<TARGET_FILE:ogi-phylo>" --larch2 "$<TARGET_FILE:ogi_phylo_larch2_reference>")
    set_tests_properties(test_frontier_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_conversion COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_conversion.py"
      --converter "$<TARGET_FILE:ogi_phylo_convert_reference>" --verifier "$<TARGET_FILE:ogi_phylo_verify_native>"
      --ogi "$<TARGET_FILE:ogi-phylo>" --larch2 "$<TARGET_FILE:ogi_phylo_larch2_reference>")
    set_tests_properties(test_conversion PROPERTIES TIMEOUT 180)
    add_test(NAME test_spr_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_spr_campaign.py"
      --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_native>"
      --converter "$<TARGET_FILE:ogi_phylo_convert_reference>" --larch2 "$<TARGET_FILE:ogi_phylo_larch2_reference>")
    set_tests_properties(test_spr_campaign PROPERTIES TIMEOUT 180)
  endif()
endif()

if(BUILD_TESTING)
  if(TARGET test_anchored_retained_map_sink)
    target_link_options(test_anchored_retained_map_sink PRIVATE
      "LINKER:--wrap=open" "LINKER:--wrap=write" "LINKER:--wrap=close")
    set_tests_properties(test_anchored_retained_map_sink PROPERTIES TIMEOUT 180)
  endif()
endif()

# App303 independently authored completed-boundary continuation controls.
# The native source joins the held CONFIGURE_DEPENDS tests/test_*.cpp glob.
if(BUILD_TESTING AND TARGET test_larch3_rs_sampled_search_continuation)
  target_link_options(test_larch3_rs_sampled_search_continuation PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_larch3_rs_sampled_search_continuation PROPERTIES TIMEOUT 180)
  if(TARGET larch3)
    add_test(NAME test_larch3_rs_sampled_search_continuation_cli
      COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_sampled_search_continuation_cli.py"
        --larch3 "$<TARGET_FILE:larch3>")
    set_tests_properties(test_larch3_rs_sampled_search_continuation_cli PROPERTIES TIMEOUT 180)
  endif()
endif()

# C272/App304 independently authored scaffold originals. Both native targets
# are discovered by the existing test/test_*.cpp + tests/test_*.cpp GLOB.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  add_test(NAME test_rs_scaffold_oracle
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_scaffold_oracle.py")
  set_tests_properties(test_rs_scaffold_oracle PROPERTIES TIMEOUT 60)
  add_test(NAME test_larch3_rs_scaffold_bounds_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_scaffold_bounds_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_scaffold_bounds_cli PROPERTIES TIMEOUT 180)
endif()

# C273/App305 independent optimizer originals; two native targets are supplied
# by the existing tests/test_*.cpp GLOB, without old-test registration changes.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  add_test(NAME test_rs_scaffold_optimize_oracle
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_scaffold_optimize_oracle.py")
  set_tests_properties(test_rs_scaffold_optimize_oracle PROPERTIES TIMEOUT 60)
  add_test(NAME test_larch3_rs_scaffold_optimize_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_scaffold_optimize_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_scaffold_optimize_cli PROPERTIES TIMEOUT 180)
endif()

# C274/App306 independent whole-prefix originals. Existing test GLOB supplies
# both new native targets without altering any predecessor registration.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  add_test(NAME test_rs_scaffold_bnb_oracle
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_scaffold_bnb_oracle.py")
  set_tests_properties(test_rs_scaffold_bnb_oracle PROPERTIES TIMEOUT 60)
  add_test(NAME test_larch3_rs_scaffold_bnb_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_scaffold_bnb_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_scaffold_bnb_cli PROPERTIES TIMEOUT 180)
endif()

# C275/App307 independent laminar-chart originals. The held test GLOB supplies
# the two new native targets; predecessor targets/registrations stay held.
if(BUILD_TESTING AND TARGET test_rs_chart_bounds)
  set_tests_properties(test_rs_chart_bounds PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND TARGET test_larch3_rs_chart_bounds)
  set_tests_properties(test_larch3_rs_chart_bounds PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  add_test(NAME test_rs_chart_oracle
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_chart_oracle.py")
  set_tests_properties(test_rs_chart_oracle PROPERTIES TIMEOUT 60)
  add_test(NAME test_larch3_rs_chart_bounds_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_chart_bounds_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_chart_bounds_cli PROPERTIES TIMEOUT 180)
endif()

# C276/App308 independent prefix originals. Held GLOB supplies native targets.
if(BUILD_TESTING AND TARGET test_rs_chart_prefix_bounds)
  set_tests_properties(test_rs_chart_prefix_bounds PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND TARGET test_larch3_rs_chart_prefix_bounds)
  set_tests_properties(test_larch3_rs_chart_prefix_bounds PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  if(LARCH3_SANITIZER STREQUAL "none")
    add_test(NAME test_rs_chart_prefix_oracle
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_chart_prefix_oracle.py")
    set_tests_properties(test_rs_chart_prefix_oracle PROPERTIES TIMEOUT 60)
  endif()
  add_test(NAME test_larch3_rs_chart_prefix_bounds_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_chart_prefix_bounds_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_chart_prefix_bounds_cli PROPERTIES TIMEOUT 180)
endif()

# C277/App309 independent sibling-fanout originals; held GLOB owns natives.
if(BUILD_TESTING AND TARGET test_rs_chart_prefix_fanout)
  set_tests_properties(test_rs_chart_prefix_fanout PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND TARGET test_larch3_rs_chart_prefix_fanout)
  set_tests_properties(test_larch3_rs_chart_prefix_fanout PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  if(LARCH3_SANITIZER STREQUAL "none")
    add_test(NAME test_rs_chart_prefix_fanout_oracle
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_chart_prefix_fanout_oracle.py")
    set_tests_properties(test_rs_chart_prefix_fanout_oracle PROPERTIES TIMEOUT 60)
  endif()
  add_test(NAME test_larch3_rs_chart_prefix_fanout_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_chart_prefix_fanout_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_chart_prefix_fanout_cli PROPERTIES TIMEOUT 180)
endif()

# C278/App310 independent chart-optimizer originals; held GLOB owns natives.
if(BUILD_TESTING AND TARGET test_rs_chart_optimize)
  set_tests_properties(test_rs_chart_optimize PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND TARGET test_larch3_rs_chart_optimize)
  set_tests_properties(test_larch3_rs_chart_optimize PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  if(LARCH3_SANITIZER STREQUAL "none")
    add_test(NAME test_rs_chart_optimize_oracle
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_chart_optimize_oracle.py")
    set_tests_properties(test_rs_chart_optimize_oracle PROPERTIES TIMEOUT 60)
  endif()
  add_test(NAME test_larch3_rs_chart_optimize_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_chart_optimize_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_chart_optimize_cli PROPERTIES TIMEOUT 180)
endif()

# C278/App310 independent public sampling export path originals.
# The held tests/test_*.cpp GLOB supplies the executable and CTest parent.
if(BUILD_TESTING AND TARGET test_sampling_export_paths)
  set_tests_properties(test_sampling_export_paths PROPERTIES TIMEOUT 180)
endif()

# C279/App311 independent chart-source admission originals; held GLOB owns natives.
if(BUILD_TESTING AND TARGET test_rs_part_bank_add_chart)
  set_tests_properties(test_rs_part_bank_add_chart PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND TARGET test_larch3_rs_part_bank_add_chart)
  set_tests_properties(test_larch3_rs_part_bank_add_chart PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  if(LARCH3_SANITIZER STREQUAL "none")
    add_test(NAME test_rs_part_bank_add_chart_oracle
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_part_bank_add_chart_oracle.py")
    set_tests_properties(test_rs_part_bank_add_chart_oracle PROPERTIES TIMEOUT 60)
  endif()
  add_test(NAME test_larch3_rs_part_bank_add_chart_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_add_chart_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_part_bank_add_chart_cli PROPERTIES TIMEOUT 180)
endif()

# C279/App311 independent direct optimal physical-count originals.
# Existing tests/test_*.cpp GLOB supplies the native target and CTest parent.
if(BUILD_TESTING AND TARGET test_optimal_dag_count_exact)
  set_tests_properties(test_optimal_dag_count_exact PROPERTIES TIMEOUT 180)
endif()

# C280/App312 independent fixed-carrier accumulation originals; held GLOB owns native.
if(BUILD_TESTING AND TARGET test_larch3_rs_part_bank_accumulate)
  set_tests_properties(test_larch3_rs_part_bank_accumulate PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  if(LARCH3_SANITIZER STREQUAL "none")
    add_test(NAME test_rs_part_bank_accumulate_oracle
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_part_bank_accumulate_oracle.py")
    set_tests_properties(test_rs_part_bank_accumulate_oracle PROPERTIES TIMEOUT 120)
  endif()
  add_test(NAME test_larch3_rs_part_bank_accumulate_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_accumulate_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_part_bank_accumulate_cli PROPERTIES TIMEOUT 180)
endif()

# C280/App312 independent public exact-count resource failure originals.
# Append only after the complete reviewed production SOURCE-FIRST CMake bytes.
if(BUILD_TESTING AND TARGET test_exact_count_resource_failures)
  target_link_options(test_exact_count_resource_failures PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_exact_count_resource_failures PROPERTIES TIMEOUT 180)
endif()

# C281/App313 independent preserving-SPR originals; held GLOB owns natives.
if(BUILD_TESTING AND TARGET test_rs_locus_preserving)
  set_tests_properties(test_rs_locus_preserving PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND TARGET test_larch3_rs_part_bank_preserving)
  set_tests_properties(test_larch3_rs_part_bank_preserving PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  if(LARCH3_SANITIZER STREQUAL "none")
    add_test(NAME test_rs_part_bank_preserving_oracle
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_part_bank_preserving_oracle.py")
    set_tests_properties(test_rs_part_bank_preserving_oracle PROPERTIES TIMEOUT 120)
  endif()
  add_test(NAME test_larch3_rs_part_bank_preserving_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_preserving_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_part_bank_preserving_cli PROPERTIES TIMEOUT 180)
endif()

# C281/App313 independent shipped map-only sampling path originals.
# Append after the complete reviewed production SOURCE-FIRST CMake bytes.
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET ogi-phylo)
  add_test(NAME test_sampling_map_only_paths_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_sampling_map_only_paths_cli.py"
      --ogi "$<TARGET_FILE:ogi-phylo>")
  set_tests_properties(test_sampling_map_only_paths_cli PROPERTIES TIMEOUT 180)
endif()

# C282/App314 independent resident accumulation-stream originals; held GLOB owns native.
if(BUILD_TESTING AND TARGET test_larch3_rs_part_bank_accumulation_stream)
  set_tests_properties(test_larch3_rs_part_bank_accumulation_stream PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  add_test(NAME test_larch3_rs_part_bank_accumulation_stream_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_accumulation_stream_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_part_bank_accumulation_stream_cli PROPERTIES TIMEOUT 180)
endif()

# C283/App315 independent durable accumulation checkpoint originals; held GLOB owns native.
if(BUILD_TESTING AND TARGET test_larch3_rs_part_bank_accumulation_checkpoint)
  set_tests_properties(test_larch3_rs_part_bank_accumulation_checkpoint PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  add_test(NAME test_larch3_rs_part_bank_accumulation_checkpoint_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_accumulation_checkpoint_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_part_bank_accumulation_checkpoint_cli PROPERTIES TIMEOUT 180)
endif()

# C285/App317 independent originals; held tests/test_*.cpp GLOB owns targets.
# ROOT may append only after reviewed all-three production SOURCE-FIRST commits
# and commits the reviewed originals before configuring/compiling/running them.
if(BUILD_TESTING AND TARGET test_storage_table_seek)
  set_tests_properties(test_storage_table_seek PROPERTIES TIMEOUT 120)
endif()
if(BUILD_TESTING AND TARGET test_partial_text_emitters)
  set_tests_properties(test_partial_text_emitters PROPERTIES TIMEOUT 180)
endif()

# Additive registration candidate only. ROOT installs it after the reviewed
# all-three production SOURCE-FIRST commits and commits originals before runtime.
# The held tests/test_*.cpp GLOB owns this native target.
if(BUILD_TESTING AND TARGET test_larch3_rs_part_bank_accumulation_status)
  set_tests_properties(test_larch3_rs_part_bank_accumulation_status PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND Python3_Interpreter_FOUND)
  add_test(NAME test_larch3_rs_part_bank_accumulation_status_cli
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_part_bank_accumulation_status_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_part_bank_accumulation_status_cli PROPERTIES TIMEOUT 180)
endif()


# C286/App318 independent original; the held test_*.cpp GLOB owns its target.
if(BUILD_TESTING AND TARGET test_sampling_vcf_metadata)
  set_tests_properties(test_sampling_vcf_metadata PROPERTIES TIMEOUT 180)
endif()

# Additive source-only candidate. ROOT installs after all-three SOURCE-FIRST,
# commits originals before runtime, and uses the held native test GLOB.
if(BUILD_TESTING AND TARGET test_rs_locus_selection_index)
  set_tests_properties(test_rs_locus_selection_index PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND TARGET test_larch3_rs_locus_index_accumulation)
  set_tests_properties(test_larch3_rs_locus_index_accumulation PROPERTIES TIMEOUT 180)
endif()
# Optional full597 mode is deliberately NOT registered automatically:
# test_rs_locus_selection_index --full-input ROOT_SUPPLIED_NATIVE_INPUT

# C287/App319 independent originals; held test_*.cpp GLOB owns native target.
if(BUILD_TESTING AND TARGET test_anchored_retained_paths)
  set_tests_properties(test_anchored_retained_paths PROPERTIES TIMEOUT 60)
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET ogi_phylo_anchored_retained_session AND TARGET ogi_phylo_anchored_retained_groups)
  add_test(NAME test_retained_proof_paths_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_retained_proof_paths_cli.py"
      --session "$<TARGET_FILE:ogi_phylo_anchored_retained_session>"
      --groups "$<TARGET_FILE:ogi_phylo_anchored_retained_groups>")
  set_tests_properties(test_retained_proof_paths_cli PROPERTIES TIMEOUT 420)
endif()

# External additive registration candidate only. ROOT installs after all-three
# reviewed/compiled SOURCE-FIRST commits, then commits originals before runtime.
# The held test_larch3* GLOB owns the Larch3-enabled native target/linkage.
if(BUILD_TESTING AND TARGET test_larch3_constant_artifact_reads)
  set_tests_properties(test_larch3_constant_artifact_reads PROPERTIES TIMEOUT 180)
endif()

# Final C288/App320 independent originals; held test_*.cpp GLOB owns native target.
if(BUILD_TESTING AND TARGET test_retained_spr_paths)
  set_tests_properties(test_retained_spr_paths PROPERTIES TIMEOUT 60)
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET ogi_phylo_retained_spr AND TARGET ogi_phylo_anchored_retained)
  add_test(NAME test_retained_spr_export_paths_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_retained_spr_export_paths_cli.py"
      --retained "$<TARGET_FILE:ogi_phylo_retained_spr>"
      --anchored "$<TARGET_FILE:ogi_phylo_anchored_retained>")
  set_tests_properties(test_retained_spr_export_paths_cli PROPERTIES TIMEOUT 420)
endif()

# App322 independent frozen-response cache failure and accounting coverage.
if(BUILD_TESTING AND TARGET test_rs_spr_frozen_cache)
  target_link_options(test_rs_spr_frozen_cache PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_rs_spr_frozen_cache PROPERTIES TIMEOUT 180)
endif()

# C291/App323 independent join and initialized pool-append originals.
if(BUILD_TESTING AND TARGET test_rs_spr_triple_join)
  set_tests_properties(test_rs_spr_triple_join PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND TARGET test_exact_pool_append)
  set_tests_properties(test_exact_pool_append PROPERTIES TIMEOUT 180)
endif()

# Independent U292 original; Root installs after all-three source-first.
# The held tests/test_*.cpp GLOB owns the native target and CTest parent.
if(BUILD_TESTING AND TARGET test_exact_initialized_assign)
  set_tests_properties(test_exact_initialized_assign PROPERTIES TIMEOUT 180)
endif()

# ogi-phylo/CMakeLists.txt -- the existing test_*.cpp GLOB owns this target/test.
if(BUILD_TESTING AND TARGET test_fd_read_consumers)
  target_link_options(test_fd_read_consumers PRIVATE
    "LINKER:--wrap=read" "LINKER:--wrap=close"
    "LINKER:--wrap=dup" "LINKER:--wrap=mkstemp")
  set_tests_properties(test_fd_read_consumers PROPERTIES TIMEOUT 180)
endif()

if(BUILD_TESTING AND TARGET test_rs_spr_outside_cache)
  target_link_options(test_rs_spr_outside_cache PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_rs_spr_outside_cache PROPERTIES TIMEOUT 180)
endif()

if(BUILD_TESTING)
  add_test(NAME test_tool_export_paths COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_tool_export_paths.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --spr-merge "$<TARGET_FILE:ogi_phylo_spr_merge>")
  set_tests_properties(test_tool_export_paths PROPERTIES TIMEOUT 180)
endif()

if(BUILD_TESTING AND TARGET test_rs_spr_outside_word_width)
  target_link_options(test_rs_spr_outside_word_width PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_rs_spr_outside_word_width PROPERTIES TIMEOUT 180)
endif()

if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET ogi-phylo)
  add_test(NAME test_spr_cli_path_exports
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_spr_cli_path_exports.py"
      --ogi "$<TARGET_FILE:ogi-phylo>")
  set_tests_properties(test_spr_cli_path_exports PROPERTIES TIMEOUT 180)
endif()

# App346 independent originals; existing test glob owns native targets.
if(BUILD_TESTING AND TARGET test_rs_spr_session)
  target_link_options(test_rs_spr_session PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_rs_spr_session PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND TARGET test_larch3_rs_spr_session)
  set_tests_properties(test_larch3_rs_spr_session PROPERTIES TIMEOUT 180)
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3)
  add_test(NAME test_larch3_rs_spr_session_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_spr_session_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_spr_session_cli PROPERTIES TIMEOUT 180)
endif()

# App347 independent persistence originals; native targets use the existing GLOB.
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3)
  add_test(NAME test_larch3_rs_spr_session_persistence_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_spr_session_persistence_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --archive-producer "$<TARGET_FILE:test_rs_spr_session_persistence>")
  set_tests_properties(test_larch3_rs_spr_session_persistence_cli PROPERTIES TIMEOUT 180)
endif()


if(BUILD_TESTING AND TARGET test_input_archive_mapping_owner)
  target_link_options(test_input_archive_mapping_owner PRIVATE
    "LINKER:--wrap=open" "LINKER:--wrap=fstat" "LINKER:--wrap=read"
    "LINKER:--wrap=mmap" "LINKER:--wrap=munmap" "LINKER:--wrap=close")
  set_tests_properties(test_input_archive_mapping_owner PROPERTIES TIMEOUT 180)
endif()

# App348 independent MAT/reference-policy pipeline originals.
if(BUILD_TESTING AND TARGET test_reference_weighted_policy AND TARGET ogi_larch3)
  target_link_libraries(test_reference_weighted_policy PRIVATE ogi_larch3)
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3)
  add_test(NAME test_larch3_reference_weighted_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_reference_weighted_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_reference_weighted_cli PROPERTIES TIMEOUT 180)
endif()

# Independent App349 actual-CLI original; existing larch3 target, no new runner.
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3)
  add_test(NAME test_larch3_rs_descent_session_cli
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_descent_session_cli.py"
      --larch3 "$<TARGET_FILE:larch3>")
  set_tests_properties(test_larch3_rs_descent_session_cli PROPERTIES TIMEOUT 240)
endif()

# App350 independently authored durable chart CLI; native original uses existing GLOB.
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3)
  add_test(NAME ogi_phylo_larch3_rs_chart_session_cli
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_chart_session_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --closed-helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set_tests_properties(ogi_phylo_larch3_rs_chart_session_cli PROPERTIES
    RUN_SERIAL TRUE TIMEOUT 1500)
endif()

target_sources(ogi_phylo PRIVATE src/rs_chart_execution.cpp)

# C319 independent complete scratch-owner workflows use the existing test GLOB.
if(TARGET test_rs_checkpoint_temporary_directory)
  target_link_libraries(test_rs_checkpoint_temporary_directory PRIVATE ogi_larch3)
  target_link_options(test_rs_checkpoint_temporary_directory PRIVATE
    "LINKER:--wrap=mkdtemp" "LINKER:--wrap=open" "LINKER:--wrap=fstat"
    "LINKER:--wrap=lstat" "LINKER:--wrap=close" "LINKER:--wrap=rmdir"
    "LINKER:--wrap=fstatat" "LINKER:--wrap=unlinkat")
  set_tests_properties(test_rs_checkpoint_temporary_directory PROPERTIES TIMEOUT 240)
endif()

# Independent C319 parallel-chart public-contract workflow.
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3 AND TARGET test_rs_chart_parallel)
  add_test(NAME ogi_phylo_larch3_rs_chart_parallel_cli
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_chart_parallel_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --provider "$<TARGET_FILE:test_rs_chart_parallel>"
      --artifacts "${CMAKE_CURRENT_BINARY_DIR}/chart-parallel-artifacts")
  set_tests_properties(ogi_phylo_larch3_rs_chart_parallel_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1500)
endif()

# Independent App352 authored parallel SPR/descent CLI workflows.
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3)
add_test(NAME ogi_phylo_larch3_rs_spr_parallel_cli
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_spr_parallel_cli.py
    --larch3 $<TARGET_FILE:larch3>)
set_tests_properties(ogi_phylo_larch3_rs_spr_parallel_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 2500)
endif()

# C320 independent actual SPR/descent/chart archive transport workflows.
if(TARGET test_rs_archive_transport)
  target_link_options(test_rs_archive_transport PRIVATE
    "LINKER:--wrap=mkstemp" "LINKER:--wrap=open" "LINKER:--wrap=write"
    "LINKER:--wrap=close" "LINKER:--wrap=mmap" "LINKER:--wrap=munmap")
  set_tests_properties(test_rs_archive_transport PROPERTIES TIMEOUT 240)
endif()

# App352 independent actual parallel scoring and persistence original.
if(TARGET test_rs_spr_parallel)
  target_link_options(test_rs_spr_parallel PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_rs_spr_parallel PROPERTIES TIMEOUT 420)
endif()

if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3 AND TARGET test_rs_chart_builder)
add_test(NAME ogi_phylo_larch3_rs_chart_builder_cli
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_chart_builder_cli.py
    --larch3 $<TARGET_FILE:larch3> --provider $<TARGET_FILE:test_rs_chart_builder>)
set_tests_properties(ogi_phylo_larch3_rs_chart_builder_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 3600)
endif()

if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3 AND TARGET test_rs_conditional_chart)
  add_test(NAME ogi_phylo_larch3_rs_conditional_chart_cli
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_conditional_chart_cli.py
      --larch3 $<TARGET_FILE:larch3> --provider $<TARGET_FILE:test_rs_conditional_chart>)
  set_tests_properties(ogi_phylo_larch3_rs_conditional_chart_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 3600)
endif()

# C323 source-blind conditional accumulation originals, after production source-first.
if(BUILD_TESTING AND TARGET test_larch3_rs_conditional_accumulation)
  set_tests_properties(test_larch3_rs_conditional_accumulation PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
  if(Python3_Interpreter_FOUND AND TARGET larch3)
    add_test(NAME ogi_phylo_larch3_rs_conditional_accumulation_cli
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_conditional_accumulation_cli.py"
        --larch3 "$<TARGET_FILE:larch3>" --provider "$<TARGET_FILE:test_larch3_rs_conditional_accumulation>")
    set_tests_properties(ogi_phylo_larch3_rs_conditional_accumulation_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 3600)
  endif()
endif()

# The existing test GLOB supplies both independently authored native parents.
if(BUILD_TESTING AND TARGET test_rs_part_preparation_reuse)
  set_tests_properties(test_rs_part_preparation_reuse PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
endif()

# C325 independently authored local-context SPR and persistent BANK owners.
foreach(_local357_test test_rs_local_spr test_larch3_rs_local_spr
    test_larch3_rs_bank_array_ownership)
  if(TARGET ${_local357_test})
    set_tests_properties(${_local357_test} PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
  endif()
endforeach()
if(TARGET test_larch3_rs_bank_array_ownership)
  target_link_options(test_larch3_rs_bank_array_ownership PRIVATE "LINKER:--wrap=malloc")
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3 AND
   TARGET test_larch3_rs_local_spr)
  add_test(NAME test_larch3_rs_local_spr_cli
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_local_spr_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --fixture "$<TARGET_FILE:test_larch3_rs_local_spr>"
      --helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set_tests_properties(test_larch3_rs_local_spr_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
endif()
if(BUILD_TESTING AND TARGET test_larch3_rs_preparation_reuse)
  set_tests_properties(test_larch3_rs_preparation_reuse PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
  if(Python3_Interpreter_FOUND AND TARGET larch3)
    add_test(NAME test_larch3_rs_preparation_reuse_cli
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_preparation_reuse_cli.py"
        --larch3 "$<TARGET_FILE:larch3>"
        --fixture "$<TARGET_FILE:test_larch3_rs_preparation_reuse>"
        --helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    set_tests_properties(test_larch3_rs_preparation_reuse_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
  endif()
endif()

# App358 source-blind multistart and paired-publication originals.
foreach(_local358_test test_rs_local_spr_multistart test_larch3_rs_locus_search)
  if(TARGET ${_local358_test})
    set_tests_properties(${_local358_test} PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
  endif()
endforeach()
if(TARGET test_larch3_rs_locus_search)
  target_link_options(test_larch3_rs_locus_search PRIVATE "LINKER:--wrap=malloc")
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3 AND
   TARGET test_larch3_rs_locus_search)
  add_test(NAME test_larch3_rs_locus_search_cli
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_locus_search_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --fixture "$<TARGET_FILE:test_larch3_rs_locus_search>"
      --helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set_tests_properties(test_larch3_rs_locus_search_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 3600)
endif()

# C327 buffer original uses the established native-test discovery.
if(TARGET test_buffer_backing_owner)
  target_link_libraries(test_buffer_backing_owner PRIVATE Threads::Threads)
  target_link_options(test_buffer_backing_owner PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_buffer_backing_owner PROPERTIES RUN_SERIAL TRUE TIMEOUT 120)
endif()

# App359 source-blind current-carrier round originals.
if(TARGET test_larch3_rs_locus_round)
  target_link_options(test_larch3_rs_locus_round PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_larch3_rs_locus_round PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3 AND TARGET test_larch3_rs_locus_round)
  add_test(NAME ogi_phylo_larch3_rs_locus_round_cli
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_locus_round_cli.py"
      --larch3 "$<TARGET_FILE:larch3>" --fixture "$<TARGET_FILE:test_larch3_rs_locus_round>"
      --helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set_tests_properties(ogi_phylo_larch3_rs_locus_round_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
endif()

# App360 independent originals. Existing BUILD_TESTING campaign_tests GLOB
# registers both C++ files; this stanza adds their ownership/CLI properties.
if(TARGET test_rs_local_spr_protected)
  set_tests_properties(test_rs_local_spr_protected PROPERTIES RUN_SERIAL TRUE TIMEOUT 1200)
endif()
if(TARGET test_larch3_rs_locus_round_protected)
  target_link_options(test_larch3_rs_locus_round_protected PRIVATE "LINKER:--wrap=malloc")
  set_tests_properties(test_larch3_rs_locus_round_protected PROPERTIES RUN_SERIAL TRUE TIMEOUT 1200)
endif()
if(BUILD_TESTING AND Python3_Interpreter_FOUND AND TARGET larch3 AND TARGET test_larch3_rs_locus_round_protected)
  add_test(NAME ogi_phylo_larch3_rs_locus_round_protected_cli
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_locus_round_protected_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --fixture "$<TARGET_FILE:test_larch3_rs_locus_round_protected>"
      --helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set_tests_properties(ogi_phylo_larch3_rs_locus_round_protected_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
endif()

if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
# Proposed wiring ONLY. Root reviews, copies source files, and edits repo CMake.
# No author configure/build/test is authorized. Add under the ordinary tests arm.
# Root confirmed ogi_phylo low-level and ogi_larch3 workspace targets.
set(APP361_ORIGINALS "${CMAKE_CURRENT_SOURCE_DIR}/tests/app361")
add_executable(test_app361_compact "${APP361_ORIGINALS}/test_app361_compact.cpp")
target_link_libraries(test_app361_compact PRIVATE ogi_phylo)
add_test(NAME app361_compact COMMAND test_app361_compact)

add_executable(test_app361_input_workflows "${APP361_ORIGINALS}/test_app361_input_workflows.cpp")
target_link_libraries(test_app361_input_workflows PRIVATE ogi_phylo)
target_link_options(test_app361_input_workflows PRIVATE
  -Wl,--wrap=open -Wl,--wrap=fstat -Wl,--wrap=mmap -Wl,--wrap=munmap
  -Wl,--wrap=close -Wl,--wrap=malloc)
add_test(NAME app361_input_workflows COMMAND test_app361_input_workflows)

add_executable(test_app361_score_api "${APP361_ORIGINALS}/test_app361_score_api.cpp")
target_link_libraries(test_app361_score_api PRIVATE ogi_larch3)
add_test(NAME app361_score_api COMMAND test_app361_score_api)

add_test(NAME app361_score_cli COMMAND "${Python3_EXECUTABLE}"
  "${APP361_ORIGINALS}/test_app361_score_cli.py" --larch3 "$<TARGET_FILE:larch3>")

# Root-reserved acquisition adapter; intentionally outside CTest.
add_executable(startmat361_adapter EXCLUDE_FROM_ALL "${APP361_ORIGINALS}/startmat361_adapter.cpp")
target_link_libraries(startmat361_adapter PRIVATE ogi_larch3)

# Root's serial runtime selection must also retain the affected completed
# originals for conditional chart/session/accumulation and retained chart/session,
# including their exact old wire/WORK assertions. New fixtures do not replace them.
endif()

if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  set(APP362_ORIGINALS "${CMAKE_CURRENT_SOURCE_DIR}/tests/app362")
  add_executable(test_app362_trajectory "${APP362_ORIGINALS}/test_app362_trajectory.cpp")
  target_include_directories(test_app362_trajectory PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries(test_app362_trajectory PRIVATE ogi_larch3)
  target_link_options(test_app362_trajectory PRIVATE "LINKER:--wrap=malloc")
  add_test(NAME app362_trajectory COMMAND test_app362_trajectory)
  set_tests_properties(app362_trajectory PROPERTIES RUN_SERIAL TRUE TIMEOUT 1200)

  add_test(NAME app362_trajectory_cli COMMAND "${Python3_EXECUTABLE}"
    "${APP362_ORIGINALS}/test_app362_trajectory_cli.py"
    --larch3 "$<TARGET_FILE:larch3>" --fixture "$<TARGET_FILE:test_app362_trajectory>"
    --helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set_tests_properties(app362_trajectory_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)

  add_executable(test_app362_total_ties "${APP362_ORIGINALS}/test_app362_total_ties.cpp")
  target_include_directories(test_app362_total_ties PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries(test_app362_total_ties PRIVATE ogi_phylo)
  add_test(NAME app362_total_ties COMMAND test_app362_total_ties)
  set_tests_properties(app362_total_ties PROPERTIES RUN_SERIAL TRUE TIMEOUT 120)

  # Root-reserved acquisition adapter; intentionally outside CTest.
  add_executable(trajectory362_adapter EXCLUDE_FROM_ALL
    "${APP362_ORIGINALS}/science/trajectory362_adapter.cpp")
  target_link_libraries(trajectory362_adapter PRIVATE ogi_larch3)
endif()

# C331/App363 source-blind numerical/lifecycle/CLI and U owner-bank originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  set(APP363_ORIGINALS "${CMAKE_CURRENT_SOURCE_DIR}/tests/app363")
  foreach(_app363_target test_app363_numerical test_app363_lifecycle)
    add_executable(${_app363_target} "${APP363_ORIGINALS}/${_app363_target}.cpp")
    target_include_directories(${_app363_target} PRIVATE
      "${APP363_ORIGINALS}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app362")
    target_link_libraries(${_app363_target} PRIVATE Threads::Threads)
    target_link_options(${_app363_target} PRIVATE
      "LINKER:--wrap=malloc"
      "LINKER:--wrap=_ZN6matsen17sampling_executor22run_rs_local_spr_tilesEPNS_29rs_local_spr_execution_detail3jobEmRNS_24rs_spr_execution_metricsERNS_5errorE")
  endforeach()
  target_link_libraries(test_app363_numerical PRIVATE ogi_phylo)
  target_link_libraries(test_app363_lifecycle PRIVATE ogi_larch3)
  add_test(NAME app363_numerical COMMAND test_app363_numerical)
  add_test(NAME app363_lifecycle COMMAND test_app363_lifecycle)
  set_tests_properties(app363_numerical app363_lifecycle
    PROPERTIES RUN_SERIAL TRUE TIMEOUT 1200)

  if(Python3_Interpreter_FOUND AND TARGET larch3)
    add_test(NAME app363_cli COMMAND "${Python3_EXECUTABLE}"
      "${APP363_ORIGINALS}/test_app363_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --fixture "$<TARGET_FILE:test_app363_lifecycle>"
      --helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests"
      --app362-helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests/app362")
    set_tests_properties(app363_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
  endif()

  set(C331_U_ORIGINALS "${CMAKE_CURRENT_SOURCE_DIR}/tests/c331")
  foreach(_owner_bank_case scan evaluation fitch refusals)
    set(_owner_bank_target "test_larch3_owner_bank_${_owner_bank_case}")
    add_executable(${_owner_bank_target}
      "${C331_U_ORIGINALS}/${_owner_bank_target}.cpp")
    target_include_directories(${_owner_bank_target} PRIVATE
      "${C331_U_ORIGINALS}" "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(${_owner_bank_target} PRIVATE ogi_larch3 Threads::Threads)
    add_test(NAME ${_owner_bank_target} COMMAND ${_owner_bank_target})
    set_tests_properties(${_owner_bank_target} PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)
  endforeach()
  target_link_options(test_larch3_owner_bank_refusals PRIVATE
    "LINKER:--wrap=malloc" "LINKER:--wrap=free")
  add_executable(trajectory363_adapter EXCLUDE_FROM_ALL
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/app363/science/trajectory363_adapter.cpp")
  target_link_libraries(trajectory363_adapter PRIVATE ogi_larch3)
endif()

# C332/App364 independent full-pattern science adapter, outside CTest.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  add_executable(trajectory364_adapter EXCLUDE_FROM_ALL
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/app364/science/trajectory364_adapter.cpp")
  target_link_libraries(trajectory364_adapter PRIVATE ogi_larch3)
endif()

# C332/App364 independent exact factoring and profile-lifetime originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
add_executable(test_app364_numerical tests/app364/app364_numerical.cpp)
target_include_directories(test_app364_numerical PRIVATE tests tests/app364)
target_link_libraries(test_app364_numerical PRIVATE ogi_phylo Threads::Threads)
add_test(NAME app364_numerical COMMAND test_app364_numerical)

add_executable(test_app364_lifecycle tests/app364/app364_lifecycle.cpp)
target_include_directories(test_app364_lifecycle PRIVATE tests tests/app362 tests/app364)
target_link_libraries(test_app364_lifecycle PRIVATE ogi_larch3 Threads::Threads)
target_link_options(test_app364_lifecycle PRIVATE
  "LINKER:--wrap=malloc"
  "LINKER:--wrap=_ZN6matsen17sampling_executor22run_rs_local_spr_tilesEPNS_29rs_local_spr_execution_detail3jobEmRNS_24rs_spr_execution_metricsERNS_5errorE")
add_test(NAME app364_lifecycle COMMAND test_app364_lifecycle)
set_tests_properties(app364_numerical app364_lifecycle PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
endif()

# C332 independent stable typed-lane consumer and refusal originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
set(c332_u_originals "${CMAKE_CURRENT_SOURCE_DIR}/tests/c332_u")
add_executable(test_c332_u_consumer_lifecycle
  "${c332_u_originals}/c332_u_consumer_lifecycle.cpp")
target_include_directories(test_c332_u_consumer_lifecycle PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/tests" "${c332_u_originals}")
target_link_libraries(test_c332_u_consumer_lifecycle PRIVATE ogi_phylo Threads::Threads)
add_test(NAME test_c332_u_consumer_lifecycle COMMAND test_c332_u_consumer_lifecycle)
set_tests_properties(test_c332_u_consumer_lifecycle PROPERTIES TIMEOUT 900 RUN_SERIAL TRUE)

add_executable(test_c332_u_refusal_lifecycle
  "${c332_u_originals}/c332_u_refusal_lifecycle.cpp"
  "${c332_u_originals}/c332_u_fault.cpp")
target_include_directories(test_c332_u_refusal_lifecycle PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/tests" "${c332_u_originals}")
target_link_libraries(test_c332_u_refusal_lifecycle PRIVATE ogi_phylo Threads::Threads)
target_link_options(test_c332_u_refusal_lifecycle PRIVATE
  "LINKER:--wrap=malloc"
  "LINKER:--wrap=_ZNK6matsen7rs_fold4maskEmmRhRNS_5errorE"
  "LINKER:--wrap=_ZNK6matsen7rs_tree4maskEmmRhRNS_5errorE")
add_test(NAME test_c332_u_refusal_lifecycle COMMAND test_c332_u_refusal_lifecycle)
set_tests_properties(test_c332_u_refusal_lifecycle PROPERTIES TIMEOUT 1800 RUN_SERIAL TRUE)
endif()

# C333 independently authored complete pin-bank consumer lifecycle checks.
if(BUILD_TESTING AND UNIX AND NOT APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
# PROPOSAL ONLY. Root reviews/installs/local-commits before any first runtime.
# Copy app/* to ogi-phylo/tests/c333_u/.
foreach(u333_case family_lifecycle left_lifecycle)
  add_executable(test_u333_${u333_case}
    tests/c333_u/test_u333_${u333_case}.cpp tests/c333_u/u333_fault.cpp)
  target_link_libraries(test_u333_${u333_case} PRIVATE ogi_phylo)
  target_link_options(test_u333_${u333_case} PRIVATE
    "LINKER:--wrap=malloc"
    "LINKER:--wrap=_ZN6matsen7rs_fold10share_fromERKS0_RNS_5errorE")
  add_test(NAME test_u333_${u333_case} COMMAND test_u333_${u333_case})
  set_tests_properties(test_u333_${u333_case} PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
endforeach()

endif()

# App365 independent owned-session continuation and durability checks.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
# Proposed installation: copy all App365 authored sources into tests/app365/.
# Root reviews actual library-target spelling and commits before first native use.
foreach(app365_case IN ITEMS resume persistence bounds)
  add_executable(test_app365_${app365_case} tests/app365/app365_${app365_case}.cpp)
  if(app365_case STREQUAL "bounds")
    target_link_libraries(test_app365_${app365_case} PRIVATE ogi_larch3)
  else()
    target_link_libraries(test_app365_${app365_case} PRIVATE ogi_phylo)
  endif()
  add_test(NAME app365_${app365_case} COMMAND test_app365_${app365_case})
  set_tests_properties(app365_${app365_case} PROPERTIES TIMEOUT 600)
endforeach()
add_test(NAME app365_authored_cli
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/app365/test_app365_cli.py
    --larch3 $<TARGET_FILE:larch3> --fixture $<TARGET_FILE:test_app365_resume>)
set_tests_properties(app365_authored_cli PROPERTIES TIMEOUT 1200)
endif()

# App365 Root-reserved real full-pattern session acquisition; no CTest timing.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
# Root reviews/installs/locally commits this packet before its first build/run.
# Scientific acquisition stays outside CTest and the shared native build lane.
add_executable(session365_adapter EXCLUDE_FROM_ALL
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/app365/science/session365_adapter.cpp")
target_link_libraries(session365_adapter PRIVATE ogi_larch3)
endif()

# Root installs originals-App into tests/app366, reviews, and commits before any
# native operation. This fragment is a registration proposal, never executed by
# the independent author. Native jobs remain under Root's shared budget.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  foreach(app366_case IN ITEMS selection numerical trajectory)
    add_executable(test_app366_${app366_case}
      tests/app366/app366_${app366_case}.cpp)
    target_include_directories(test_app366_${app366_case} PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/tests"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app366")
    target_link_libraries(test_app366_${app366_case} PRIVATE ogi_larch3)
    add_test(NAME app366_${app366_case} COMMAND test_app366_${app366_case})
    set_tests_properties(app366_${app366_case} PROPERTIES RUN_SERIAL TRUE TIMEOUT 1200)
  endforeach()
  target_link_options(test_app366_trajectory PRIVATE "LINKER:--wrap=malloc")
  if(Python3_Interpreter_FOUND AND TARGET larch3)
    add_test(NAME app366_authored_cli COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app366/test_app366_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --fixture "$<TARGET_FILE:test_app366_trajectory>"
      --helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    set_tests_properties(app366_authored_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
  endif()
endif()

# Bounded independent restore ownership and shared-world resource checks.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  add_executable(test_app366_restore_shared_world tests/app366/app366_restore.cpp)
  target_include_directories(test_app366_restore_shared_world PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries(test_app366_restore_shared_world PRIVATE ogi_larch3)
  add_test(NAME app366_restore_shared_world COMMAND test_app366_restore_shared_world)
  set_tests_properties(app366_restore_shared_world PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)
endif()

include(tests/app367/proposed-CMake.cmake)

# U336/App368 independently reviewed intrusive consumer lifetime original.
include(tests/app368/proposed-CMake-utility.cmake)

# App368 independent local-domain value/acquisition originals.
include(tests/app368/proposed-CMake-domain.cmake)

# App368 independently reviewed archive/workspace/CLI originals.
include(tests/app368/proposed-CMake-io.cmake)

# The frozen science fragments use their original workbench guard.
set(OGI_PHYLO_BUILD_LARCH3 "${LARCH3_BUILD_LARCH3}")

# App368 Root-reserved full-pattern science; never automatic or CTest.
include(tests/science368/proposed-CMake.cmake)

# App369 independent finite-query and durable owner consumers.
include(tests/app369/proposed-CMake-domain.cmake)
include(tests/app369/proposed-CMake-io.cmake)

# Explicit Root-reserved real-data query; excluded from ALL and CTest.
include(tests/science369/proposed-CMake.cmake)

# Independent bounded pruning controls and explicit Root-reserved science.
include(tests/app370/proposed-CMake.cmake)
include(tests/science370/proposed-CMake.cmake)

# Independent compact-response controls; scientific execution is Root-reserved.
include(tests/app371/proposed-CMake.cmake)
include(tests/science371/proposed-CMake.cmake)

# Explicit Root-reserved moderate-part science, never part of ALL or CTest.
include(tests/science372/proposed-CMake.cmake)

# Explicit owned-parent refinement science, never part of ALL or CTest.
include(tests/science373/proposed-CMake.cmake)

# Borrowed external-ID index and complete genome/leaf-set consumer originals.
include(tests/u339_external_ids/proposed-CMake.cmake)

# C340 independent controlled-sort originals, reviewed after production source-first.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  set(U340_ORIGINAL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tests/c340_u")
  set(U340_LIBOGI_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/../libogi/common/include")
  set(U340_APP_TEST_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set(U340_MEMORY_TARGET ogi::memory)
  set(U340_APP_LIBRARY ogi_phylo)
  include(tests/c340_u/proposed-CMake.cmake)
  # Carry the public header prerequisites without a compiled-library link.
  target_include_directories(test_u340_sort_header_only PRIVATE
    "$<TARGET_PROPERTY:ogi_core,INTERFACE_INCLUDE_DIRECTORIES>"
    "$<TARGET_PROPERTY:ogi_cppmagic,INTERFACE_INCLUDE_DIRECTORIES>")
  target_compile_options(test_u340_sort_header_only PRIVATE
    "$<TARGET_PROPERTY:ogi_cppmagic,INTERFACE_COMPILE_OPTIONS>")
  if(NOT LARCH3_SANITIZER STREQUAL "none")
    target_compile_options(test_u340_sort_header_only PRIVATE
      "-fsanitize=${LARCH3_SANITIZER}" -fno-omit-frame-pointer)
    target_link_options(test_u340_sort_header_only PRIVATE "-fsanitize=${LARCH3_SANITIZER}")
    if(LARCH3_SANITIZER STREQUAL "undefined")
      target_compile_options(test_u340_sort_header_only PRIVATE -fno-sanitize-recover=undefined)
      target_link_options(test_u340_sort_header_only PRIVATE -fno-sanitize-recover=undefined)
    endif()
  endif()
endif()

# App372 independently authored batching, ownership and archive controls.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app372/batch/proposed-CMake.cmake)
  include(tests/app372/archive/targets.fragment.cmake)
  set(ATTEMPT_NATIVE_ARTIFACT_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-App372-attempt-native")
  set(ATTEMPT_WORKSPACE_ARTIFACT_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-App372-attempt-workspace")
  file(MAKE_DIRECTORY "${ATTEMPT_NATIVE_ARTIFACT_DIR}" "${ATTEMPT_WORKSPACE_ARTIFACT_DIR}")
  include(tests/app372/attempt/proposed-CMake.cmake)
  set_tests_properties(test_original_App372_local_batch_archive
    test_original_App372_local_epoch_archive PROPERTIES RUN_SERIAL TRUE)
  foreach(app372_bootstrap_case IN ITEMS native workspace frontend)
    add_executable(test_app372_bootstrap_${app372_bootstrap_case}
      tests/app372/bootstrap/test_${app372_bootstrap_case}.cpp)
    target_include_directories(test_app372_bootstrap_${app372_bootstrap_case}
      PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_app372_bootstrap_${app372_bootstrap_case}
      PRIVATE ogi_larch3)
  endforeach()
  add_test(NAME app372_bootstrap_native COMMAND test_app372_bootstrap_native)
  add_test(NAME app372_bootstrap_workspace COMMAND test_app372_bootstrap_workspace
    "${CMAKE_CURRENT_BINARY_DIR}/app372-workspace-original.pb")
  add_test(NAME app372_bootstrap_frontend COMMAND test_app372_bootstrap_frontend)
  set_tests_properties(app372_bootstrap_native app372_bootstrap_workspace
    app372_bootstrap_frontend PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
  if(Python3_Interpreter_FOUND AND TARGET larch3)
    add_test(NAME app372_bootstrap_cli COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app372/bootstrap/test_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --native-helper "$<TARGET_FILE:test_app372_bootstrap_native>"
      --output "${CMAKE_CURRENT_BINARY_DIR}/original-app372-bootstrap-cli")
    set_tests_properties(app372_bootstrap_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
  endif()
endif()

# Independent bounded moderate publication and retained-prefix originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  set(STAGING_NATIVE_ARTIFACT_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-App372-staging-native")
  set(STAGING_WORKSPACE_ARTIFACT_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-App372-staging-workspace")
  file(MAKE_DIRECTORY "${STAGING_NATIVE_ARTIFACT_DIR}" "${STAGING_WORKSPACE_ARTIFACT_DIR}")
  include("${CMAKE_CURRENT_SOURCE_DIR}/tests/app372/staging/proposed-CMake.cmake")
endif()

# Independent U341 resident-merger admission and owner-retirement original.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  add_executable(test_u341_merger_admission tests/u341/test_u341_merger_admission.cpp)
  target_link_libraries(test_u341_merger_admission PRIVATE ogi_larch3)
  add_test(NAME test_u341_merger_admission COMMAND test_u341_merger_admission)
  set_tests_properties(test_u341_merger_admission PROPERTIES TIMEOUT 180)
endif()

# Independent App373 numeric, archive and authored refinement originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app373/refinement/proposed-CMake.cmake)
endif()

# Independent App374 bounded conditional-response reuse originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app374/reuse/proposed-CMake.cmake)
endif()
# Explicit Root-only real-data client; no default execution.
include(tests/science374/proposed-CMake.cmake)

# Independent U342 primitive and five public consumer workflow originals.
include(tests/u342_external_workflows/proposed-CMake.cmake)

# Independent App375 legal starts, persistence and authored workspace originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app375/starts/proposed-CMake.cmake)
endif()

# Explicit Root-only generated-start full-data client; no default execution.
include(tests/science375/proposed-CMake.cmake)

# Root-installed, independently reviewed App376 originals after all-four source-first.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app376_prepared/proposed-CMake.cmake)
endif()

# Reviewed V3 compound client; V1/V2 remain frozen as historical evidence.
# Execution needs Root's explicit schedule, budgets and native reservation.
include(tests/science376/proposed-CMake-v3.cmake)
unset(OGI_PHYLO_BUILD_LARCH3)

# Independent C345/App377 literal large-profile ownership and refresh original.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  add_executable(test_campaign345_large_native tests/campaign345_large_prepared/native.cpp)
  target_include_directories(test_campaign345_large_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_link_libraries(test_campaign345_large_native PRIVATE ogi_phylo)
  target_compile_options(test_campaign345_large_native PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  add_test(NAME campaign345_large_native COMMAND test_campaign345_large_native)
  set_tests_properties(campaign345_large_native PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)

  add_executable(test_campaign345_large_wire tests/campaign345_large_prepared/wire.cpp)
  target_include_directories(test_campaign345_large_wire PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_link_libraries(test_campaign345_large_wire PRIVATE ogi_phylo)
  target_compile_options(test_campaign345_large_wire PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  set(CAMPAIGN345_LARGE_WIRE_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-campaign345-large-wire")
  file(MAKE_DIRECTORY "${CAMPAIGN345_LARGE_WIRE_DIR}")
  add_test(NAME campaign345_large_wire COMMAND test_campaign345_large_wire "${CAMPAIGN345_LARGE_WIRE_DIR}")
  set_tests_properties(campaign345_large_wire PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
endif()

# Current reviewed large full-pattern client; no default execution.
# Earlier failed original bodies remain frozen for history and evidence.
if(LARCH3_BUILD_LARCH3)
  add_executable(science377_recovery3_adapter EXCLUDE_FROM_ALL tests/science377-recovery3/adapter377r3.cpp)
  target_link_libraries(science377_recovery3_adapter PRIVATE ogi_larch3)
endif()

# Root-installed independently reviewed App378 originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app378/proposed-CMake.cmake)
  target_link_libraries(test_app378_workspace PRIVATE ogi_larch3)
endif()

# Reviewed Root-only full-pattern client; no automatic scientific execution.
if(LARCH3_BUILD_LARCH3)
  add_executable(science378_adapter EXCLUDE_FROM_ALL
    tests/science378/adapter378.cpp)
  target_link_libraries(science378_adapter PRIVATE ogi_larch3)
endif()

# Independently authored/reviewed Science379 client; Root-only scientific execution.
if(LARCH3_BUILD_LARCH3)
  add_executable(science379_adapter EXCLUDE_FROM_ALL tests/science379/adapter379.cpp)
  target_link_libraries(science379_adapter PRIVATE ogi_larch3)
endif()

# Independently authored/reviewed App379 FIRST/H bounded Originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  foreach(_app379_parent numerical resources workspace)
    add_executable(test_app379_h_${_app379_parent} EXCLUDE_FROM_ALL
      tests/app379/${_app379_parent}.cpp)
    target_include_directories(test_app379_h_${_app379_parent} PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_app379_h_${_app379_parent} PRIVATE ogi_phylo)
    if(_app379_parent STREQUAL "workspace")
      target_link_libraries(test_app379_h_${_app379_parent} PRIVATE ogi_larch3)
    endif()
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/app379-h-${_app379_parent}-v4")
    add_test(NAME app379_h_${_app379_parent}
      COMMAND test_app379_h_${_app379_parent}
      "${CMAKE_CURRENT_BINARY_DIR}/app379-h-${_app379_parent}-v4")
    set_tests_properties(app379_h_${_app379_parent} PROPERTIES
      RUN_SERIAL TRUE TIMEOUT 300)
  endforeach()
endif()

# Independently authored/reviewed App380 owning-carrier handoff Originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  foreach(_app380_parent numerical workspace authored resources)
    add_executable(test_app380_${_app380_parent} EXCLUDE_FROM_ALL
      tests/app380/${_app380_parent}.cpp)
    target_include_directories(test_app380_${_app380_parent} PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_app380_${_app380_parent} PRIVATE ogi_larch3)
    set(_app380_directory "${CMAKE_CURRENT_BINARY_DIR}/original-app380-${_app380_parent}")
    file(MAKE_DIRECTORY "${_app380_directory}")
    add_test(NAME app380_${_app380_parent}
      COMMAND test_app380_${_app380_parent} "${_app380_directory}")
    set_tests_properties(app380_${_app380_parent} PROPERTIES
      RUN_SERIAL TRUE TIMEOUT 900)
  endforeach()
  target_sources(test_app380_resources PRIVATE tests/app380/malloc_fault.cpp)
  target_link_options(test_app380_resources PRIVATE "LINKER:--wrap=malloc")
endif()

# Explicit one-time trial continuation client; Root alone grants scientific runs.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  add_executable(science380_adapter_v4 EXCLUDE_FROM_ALL
    tests/science380_v4/adapter380.cpp)
  target_link_libraries(science380_adapter_v4 PRIVATE ogi_larch3)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(science380_adapter_v4 PRIVATE -nostdinc++)
  endif()
endif()

# Independently reviewed complete-cut continuation and actual-J originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app381/proposed-CMake.cmake)
  add_executable(science381_adapter EXCLUDE_FROM_ALL tests/science381/adapter381.cpp)
  target_link_libraries(science381_adapter PRIVATE ogi_larch3)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(science381_adapter PRIVATE -nostdinc++)
  endif()
endif()

# Independently reviewed exact scaffold and owned-domain Originals, doc v2.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app382/proposed-CMake.cmake)
  foreach(_app382_parent IN ITEMS numerical resources integration authored)
    target_compile_options(test_app382_${_app382_parent} PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  endforeach()
endif()

# Independently reviewed scaffold client; Root grants each real-data invocation.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  add_executable(science382_adapter EXCLUDE_FROM_ALL tests/science382/adapter382.cpp)
  target_link_libraries(science382_adapter PRIVATE ogi_larch3)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(science382_adapter PRIVATE -nostdinc++)
  endif()
endif()

# App383 independently reviewed scalable scaffold and owned-route Originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app383/proposed-CMake.cmake)
  foreach(_app383_parent IN ITEMS numerical resources integration authored)
    target_compile_options(test_app383_${_app383_parent} PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  endforeach()
endif()

# Reviewed Science383 Original; every data invocation remains Root-granted.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  add_executable(science383_adapter EXCLUDE_FROM_ALL tests/science383/adapter383.cpp)
  target_link_libraries(science383_adapter PRIVATE ogi_larch3)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(science383_adapter PRIVATE -nostdinc++)
  endif()
endif()

# Reviewed Science384 rooted-SPR client; Root grants every real-data invocation.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  add_executable(science384_adapter EXCLUDE_FROM_ALL tests/science384/adapter384.cpp)
  target_link_libraries(science384_adapter PRIVATE ogi_larch3)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(science384_adapter PRIVATE -nostdinc++)
  endif()
endif()

# Independently reviewed exact rooted-SPR numerical, ownership and language checks.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app384/proposed-CMake.cmake)
  foreach(_app384_parent IN ITEMS numerical resources integration authored)
    target_compile_options(test_app384_${_app384_parent} PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  endforeach()
endif()

# Revised ordinary sparse-SPR Originals, independently reviewed before execution.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app384_sparse/proposed-CMake.cmake)
  foreach(_app384_sparse_parent IN ITEMS numerical promotion guards integration)
    target_compile_options(test_app384_sparse_${_app384_sparse_parent} PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  endforeach()
endif()

# Reviewed public-API measurement client; every input invocation is Root-granted.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app384_ordinary_probe/proposed-CMake.cmake)
  app384_add_ordinary_probe(ogi_larch3)
  set_target_properties(app384_ordinary_probe PROPERTIES EXCLUDE_FROM_ALL TRUE)
  target_compile_options(app384_ordinary_probe PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
endif()

# App385 independent multipart enrichment and finite-continuation Originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app385_enrichment/proposed-CMake.cmake)
  include(tests/app385_enrichment/proposed-continued-CMake.cmake)
  foreach(_app385_parent IN ITEMS numerical resources integration authored)
    target_compile_options(test_app385_${_app385_parent} PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  endforeach()
endif()

# Generic reviewed client; Root grants every data-bearing invocation explicitly.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app385_measurement/proposed-CMake.cmake)
  set_target_properties(app385_measurement_client PROPERTIES EXCLUDE_FROM_ALL TRUE)
  target_compile_options(app385_measurement_client PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
endif()

# App386 current independently reviewed retained multi-part Originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app386_original/registration.cmake)
  foreach(_app386_parent IN ITEMS test_rs_local_retained_multi_original test_larch3_rs_local_retained_multi_original)
    target_compile_options(${_app386_parent} PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  endforeach()
  set_tests_properties(test_rs_local_retained_multi_original
    test_rs_local_retained_multi_original_fresh test_larch3_rs_local_retained_multi_original
    PROPERTIES RUN_SERIAL TRUE)
endif()

# Independent App387 Original qualification.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app387_original/registration.cmake)
endif()

# Independent App388 ordinary scoring and weighted selection Originals.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app388_original/native-registration.cmake)
  include(tests/app388_weighted_original/registration.cmake)
  include(tests/app388_original/workspace-registration.cmake)
  foreach(_app388_original IN ITEMS app388_cohort_original app388_weighted_original app388_publication_original)
    target_compile_options(${_app388_original} PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  endforeach()
endif()

# App389 independently authored numerical source-removal journals.
if(BUILD_TESTING)
  include(tests/app389_original/native-registration.cmake)
endif()

# Independent App389 actual frozen RS tile-view consumer.
if(BUILD_TESTING)
  include(tests/app389_rs_slice_original/registration.cmake)
  foreach(_app389_original IN ITEMS app389_numeric_original app389_rs_slice_original)
    target_compile_options(${_app389_original} PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  endforeach()
endif()

# Independent numerical retained ownership and normal fresh-process reload.
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/app389_original/workspace-registration.cmake)
  target_compile_options(app389_numeric_checkpoint_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
endif()

# Independent productive SPR controls and normal fresh-process reloads.
if(BUILD_TESTING)
  add_executable(startmat_spr_optimizer_original tests/startmat_spr_delivery/test_optimizer_original.cpp)
  target_link_libraries(startmat_spr_optimizer_original PRIVATE ogi_phylo)
  target_compile_options(startmat_spr_optimizer_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  set(STARTMAT_SPR_NATIVE_OUTPUT_DIR "${CMAKE_BINARY_DIR}/startmat-spr-native-original" CACHE PATH "Fresh dedicated directory for productive SPR native owned outputs")
  file(MAKE_DIRECTORY "${STARTMAT_SPR_NATIVE_OUTPUT_DIR}")
  add_test(NAME StartmatSPR_Original_native COMMAND startmat_spr_optimizer_original "${STARTMAT_SPR_NATIVE_OUTPUT_DIR}")
  add_test(NAME StartmatSPR_Original_native_fresh COMMAND startmat_spr_optimizer_original "${STARTMAT_SPR_NATIVE_OUTPUT_DIR}" fresh)
  set_tests_properties(StartmatSPR_Original_native PROPERTIES FIXTURES_SETUP StartmatSPROriginalNative)
  set_tests_properties(StartmatSPR_Original_native_fresh PROPERTIES FIXTURES_REQUIRED StartmatSPROriginalNative)
  set_tests_properties(StartmatSPR_Original_native StartmatSPR_Original_native_fresh PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  add_executable(startmat_spr_frontend_original tests/startmat_spr_delivery/test_productive_frontend_original.cpp)
  target_link_libraries(startmat_spr_frontend_original PRIVATE ogi_larch3 ogi_phylo)
  target_compile_options(startmat_spr_frontend_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  set(STARTMAT_SPR_FRONTEND_OUTPUT_DIR "${CMAKE_BINARY_DIR}/startmat-spr-frontend-original" CACHE PATH "Fresh dedicated directory for productive SPR frontend owned outputs")
  file(MAKE_DIRECTORY "${STARTMAT_SPR_FRONTEND_OUTPUT_DIR}")
  add_test(NAME StartmatSPR_Original_frontend COMMAND startmat_spr_frontend_original "${STARTMAT_SPR_FRONTEND_OUTPUT_DIR}")
  add_test(NAME StartmatSPR_Original_frontend_fresh COMMAND startmat_spr_frontend_original "${STARTMAT_SPR_FRONTEND_OUTPUT_DIR}" fresh)
  set_tests_properties(StartmatSPR_Original_frontend PROPERTIES FIXTURES_SETUP StartmatSPROriginalFrontend)
  set_tests_properties(StartmatSPR_Original_frontend_fresh PROPERTIES FIXTURES_REQUIRED StartmatSPROriginalFrontend)
  set_tests_properties(StartmatSPR_Original_frontend StartmatSPR_Original_frontend_fresh PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
endif()

if(BUILD_TESTING)
  include(tests/startmat_spr_delivery/ancestor-registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/startmat_spr_delivery/normalization-registration.cmake)
endif()
if(BUILD_TESTING AND LARCH3_BUILD_LARCH3 AND LARCH3_WITH_ZLIB)
  # This private test compresses independent fixtures with zlib.
  if(NOT TARGET ZLIB::ZLIB)
    find_package(ZLIB REQUIRED)
  endif()
  include(tests/startmat_spr_delivery/mat-ingress-registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/startmat_spr_delivery/source-best-registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/startmat_spr_delivery/drift-registration.cmake)
  add_executable(startmat_spr_grammar_trial_original tests/startmat_spr_delivery/test_optimizer_grammar_trial_original.cpp)
  target_link_libraries(startmat_spr_grammar_trial_original PRIVATE ogi_phylo)
  target_compile_options(startmat_spr_grammar_trial_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  add_test(NAME StartmatSPR_Original_grammar_trial COMMAND startmat_spr_grammar_trial_original)
  set_tests_properties(StartmatSPR_Original_grammar_trial PROPERTIES RUN_SERIAL TRUE TIMEOUT 180)
  add_executable(grammar_union_original tests/grammar_union/test_grammar_union.cpp)
  target_link_libraries(grammar_union_original PRIVATE ogi_phylo)
  target_compile_options(grammar_union_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  add_test(NAME GrammarUnion_Original COMMAND grammar_union_original)
  set_tests_properties(GrammarUnion_Original PROPERTIES RUN_SERIAL TRUE TIMEOUT 180)
endif()

if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/startmat_loop_delivery/registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/optional_domain_original/registration.cmake)
  target_compile_options(optional_domain_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  set_tests_properties(RS_Original_optional_domain RS_Original_optional_domain_fresh PROPERTIES RUN_SERIAL TRUE)
  include(tests/rs_controller_original/registration.cmake)
  target_link_libraries(rs_authored_controller_original PRIVATE ogi_larch3)
  foreach(t rs_controller_original rs_fast_seam_original rs_authored_controller_original)
    target_compile_options(${t} PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  endforeach()
  include(tests/repartition_original/registration.cmake)
  target_compile_options(repartition_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
  set_tests_properties(RS_Original_repartition RS_Original_repartition_fresh PROPERTIES RUN_SERIAL TRUE)
endif()

if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  set(machine_session_original_executable "$<TARGET_FILE:larch3>")
  include(tests/machine_session_original/registration.cmake)
  set_tests_properties(Larch3_MachineSession_Original PROPERTIES RUN_SERIAL TRUE)
endif()

if(BUILD_TESTING)
  include(tests/rs_construction_original/registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/rs_full_line_original/registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/rs_nested_original/registration.cmake)
  set_tests_properties(RS_Original_nested_retirement RS_Original_nested_retirement_fresh PROPERTIES RUN_SERIAL TRUE)
endif()

if(BUILD_TESTING)
  include(tests/rs_induced_original/registration.cmake)
endif()

if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/rs_induced_frontend_original/registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/rs_rich_carriers_original/registration.cmake)
endif()

if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/rs_rich_frontend_original/registration.cmake)
endif()

if(BUILD_TESTING AND LARCH3_BUILD_LARCH3)
  include(tests/rs_auto_rich_frontend_original/registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/native_dag_chart/registration.cmake)
  include(tests/native_context_search/registration.cmake)
  include(tests/automatic_enrichment/registration.cmake)
  include(tests/bounded_enrichment_round/registration.cmake)
  include(tests/admitted_enrichment_parts/registration.cmake)
  include(tests/coupled_context_chart/registration.cmake)
  include(tests/warm_context_portfolio/registration.cmake)
  include(tests/local_family_enrichment/registration.cmake)
  include(tests/active_scaffold_chart/registration.cmake)
  include(tests/ordinary_scaffold_round/registration.cmake)
  include(tests/global_chart_feedback/registration.cmake)
  include(tests/propagated_response_original/registration.cmake)
  include(tests/parent_context_frontend_original/registration.cmake)
  include(tests/parent_context_original/registration.cmake)
  add_executable(grammar_native_chart_probe_original tests/grammar_native_exactness_original/native_probe.cpp)
  target_link_libraries(grammar_native_chart_probe_original PRIVATE ogi_phylo)
  include(tests/grammar_native_exactness_original/registration.cmake)
  include(tests/grammar_native_port_original/registration.cmake)
  include(tests/grammar_native_port_original/fixture_export.cmake)
  include(tests/grammar_native_port_original/caller_smoke.cmake)
  include(tests/grammar_native_reuse_original/registration.cmake)
  include(tests/grammar_native_reuse_original/caller_smoke.cmake)
  include(tests/grammar_native_preflight_original/registration.cmake)
  include(tests/grammar_native_preflight_original/caller_smoke.cmake)
  include(tests/grammar_native_fourblock_original/registration.cmake)
  include(tests/grammar_native_fourblock_original/caller_smoke.cmake)
  include(tests/grammar_native_trial_original/registration.cmake)
  include(tests/grammar_native_trial_original/caller_smoke.cmake)
  include(tests/grammar_native_donor_original/registration.cmake)
  include(tests/grammar_native_donor_original/caller_smoke.cmake)
  include(tests/grammar_native_productive_original/caller_smoke.cmake)
  include(tests/grammar_native_shared_union_original/registration.cmake)
  include(tests/grammar_native_shared_union_original/caller_smoke.cmake)
  include(tests/grammar_native_fragment_original/registration.cmake)
  include(tests/grammar_native_fragment_original/caller_smoke.cmake)
  include(tests/grammar_native_continuation_original/caller_smoke.cmake)
  include(tests/grammar_native_endpoint_original/caller_smoke.cmake)
  include(tests/grammar_native_literal_original/caller_smoke.cmake)
  include(tests/grammar_native_regional_original/caller_smoke.cmake)
  include(tests/source_chart_seeding/registration.cmake)
  include(tests/incremental_chart_repair/registration.cmake)
  add_executable(test_topology_bound tests/topology_bound/oracle.cpp)
  target_link_libraries(test_topology_bound PRIVATE ogi_phylo)
  add_test(NAME TopologyBound_Oracle COMMAND test_topology_bound)
  add_executable(test_topology_certify_connector tests/topology_certify/connector.cpp)
  target_link_libraries(test_topology_certify_connector PRIVATE ogi_phylo)
  add_test(NAME TopologyCertify_Connector COMMAND test_topology_certify_connector)
  add_executable(test_topology_certify_backbone tests/topology_certify/backbone.cpp)
  target_link_libraries(test_topology_certify_backbone PRIVATE ogi_phylo)
  add_test(NAME TopologyCertify_Backbone COMMAND test_topology_certify_backbone)
  add_executable(test_topology_certify_multiblock tests/topology_certify/multiblock.cpp)
  target_link_libraries(test_topology_certify_multiblock PRIVATE ogi_phylo)
  add_test(NAME TopologyCertify_Multiblock COMMAND test_topology_certify_multiblock)
  foreach(proof IN ITEMS attachment three_site dicut network surplus weighted congruence refinement structure reprice complement arrangements shells shell_groups
                        arrangement_cuts near_floor hybrid_dp hybrid_math hybrid_rows shape_prices widen wide_cuts repack carry active one_spend pivot)
    add_executable(test_topology_certify_${proof} tests/topology_certify/${proof}.cpp)
    target_link_libraries(test_topology_certify_${proof} PRIVATE ogi_phylo)
    add_test(NAME TopologyCertify_${proof} COMMAND test_topology_certify_${proof})
  endforeach()
  if(LARCH3_BUILD_LARCH3)
    foreach(component IN ITEMS joint_profile joint_guidance joint_condition joint_recover joint_request
                                joint_contacts coverage shape shape_verify quartet_prices shape_search
                                conflicts joint_conflicts spread portfolio temporal five window counter bridge probe)
      add_executable(test_${component} tests/topology_certify/${component}.cpp)
      target_link_libraries(test_${component} PRIVATE ogi_larch3)
      add_test(NAME TopologyCertify_${component} COMMAND test_${component})
    endforeach()
    add_executable(test_topology_certify_verify tests/topology_certify/verify.cpp)
    target_link_libraries(test_topology_certify_verify PRIVATE ogi_larch3)
    add_test(NAME TopologyCertify_Verify COMMAND test_topology_certify_verify)
    add_test(NAME TopologyCertify_Native_REPL COMMAND ${CMAKE_COMMAND}
      "-DLARCH3=$<TARGET_FILE:larch3>"
      "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/topology-certify-public"
      -DPRIVATE_REPL=ON
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/public_cli.cmake")
    include(tests/larch3_plateau/registration.cmake)
    add_test(NAME TopologyBound_REPL COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_bound/repl.py" "$<TARGET_FILE:larch3>")
    add_test(NAME Larch3_TopologyCertify COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/repl.py" "$<TARGET_FILE:larch3>")
    set(topology_session_test_arg)
    if(LARCH3_HAVE_FOPENCOOKIE)
      set(topology_session_test_arg --machine-session)
    endif()
    add_test(NAME TopologyCertify_Combined_REPL COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/combined_repl.py" "$<TARGET_FILE:larch3>"
      ${topology_session_test_arg})
    add_test(NAME TopologyCertify_ShellReplay COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/shell_replay.py" "$<TARGET_FILE:larch3>")
    add_test(NAME TopologyCertify_JointReplay COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/joint_replay.py" "$<TARGET_FILE:larch3>")
    add_test(NAME TopologyCertify_JointCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/joint_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_JointCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_PortfolioCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/portfolio_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_PortfolioCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_ForecastCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/forecast_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_ForecastCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_ConstructCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/construct_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_ConstructCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_AlternativeNNICLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/alternative_nni_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_AlternativeNNICLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_CycleCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/cycle_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_CycleCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_TripleCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/triple_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_TripleCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_CenterCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/center_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_CenterCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_FiberCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/fiber_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_FiberCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_HiddenCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/hidden_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_HiddenCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_TbrCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/tbr_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_TbrCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_CursorCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/cursor_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_CursorCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_HorizonCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/horizon_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_HorizonCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_PathPackingCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/path_packing_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_PathPackingCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_PairCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/pair_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_PairCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_WindowCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/window_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_WindowCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_CounterCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/counter_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_CounterCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_RoundCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/round_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_RoundCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_RestartCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/restart_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_RestartCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_ModularCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/modular_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_ModularCLI PROPERTIES TIMEOUT 120)
    foreach(feature IN ITEMS Archive Carry Growth Parity Retention Connector Networks)
      string(TOLOWER "${feature}" feature_lower)
      add_test(NAME TopologyCertify_${feature}CLI COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/${feature_lower}_cli.py" "$<TARGET_FILE:larch3>")
      set_tests_properties(TopologyCertify_${feature}CLI PROPERTIES TIMEOUT 120)
    endforeach()
    add_test(NAME TopologyCertify_OnlineCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/online_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_OnlineCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_FinalProofsCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/final_proofs_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_FinalProofsCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_CompactProofsCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/compact_proofs_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_CompactProofsCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_GrammarJointCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/grammar_joint_cli.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_GrammarJointCLI PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_JointG4 COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/joint_g4.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_JointG4 PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_D1Contacts COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/docs/atg/d1_tests.py")
    set_tests_properties(TopologyCertify_D1Contacts PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_D2Circuit COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/docs/atg/d2_circuit_tests.py")
    set_tests_properties(TopologyCertify_D2Circuit PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_D2Frozen COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/docs/atg/d2_frozen_tests.py")
    set_tests_properties(TopologyCertify_D2Frozen PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_JointD2 COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/joint_d2.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_JointD2 PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_RootRepair COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/root_repair.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_RootRepair PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_RootExpand COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/root_expand.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_RootExpand PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_JointExpand COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/joint_expand.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_JointExpand PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Temporal COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/temporal.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Temporal PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Retain COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/retain.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Retain PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Route COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/route.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Route PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Rank COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/rank.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Rank PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Wait COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/wait.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Wait PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Access COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/access.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Access PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Obligation COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/obligation.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Obligation PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Frontier COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/frontier.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Frontier PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Realize COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/realize.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Realize PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Discover COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/discover.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Discover PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_Companion COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/companion.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_Companion PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_JointRoot COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/joint_root.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_JointRoot PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_GrammarRefinement COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/grammar_refinement.py" "$<TARGET_FILE:larch3>")
    set_tests_properties(TopologyCertify_GrammarRefinement PROPERTIES TIMEOUT 120)
    add_test(NAME TopologyCertify_HybridReplay COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/hybrid_replay.py" "$<TARGET_FILE:larch3>")
    add_test(NAME TopologyCertify_WideCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/wide_cli.py" "$<TARGET_FILE:larch3>")
    add_test(NAME TopologyCertify_ShapeCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/shape_cli.py" "$<TARGET_FILE:larch3>")
    add_test(NAME TopologyCertify_QuartetCLI COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/quartet_cli.py" "$<TARGET_FILE:larch3>")
    add_executable(test_plateau_regions tests/native_context_search/plateau_regions.cpp)
    target_link_libraries(test_plateau_regions PRIVATE ogi_larch3)
    add_test(NAME PlateauRegions_Original COMMAND test_plateau_regions)
    add_executable(test_plateau_producers tests/larch3_plateau/producers.cpp)
    target_link_libraries(test_plateau_producers PRIVATE ogi_larch3)
    add_test(NAME PlateauProducers_Original COMMAND test_plateau_producers)
    add_executable(test_plateau_trace tests/larch3_plateau/trace.cpp)
    target_link_libraries(test_plateau_trace PRIVATE ogi_larch3)
    add_test(NAME PlateauTrace_Original COMMAND test_plateau_trace)
    add_executable(test_plateau_session tests/larch3_plateau/session.cpp)
    target_link_libraries(test_plateau_session PRIVATE ogi_larch3)
    add_test(NAME PlateauSession_Original COMMAND test_plateau_session)
    add_executable(test_plateau_pricing tests/larch3_plateau/pricing.cpp)
    target_link_libraries(test_plateau_pricing PRIVATE ogi_larch3)
    add_test(NAME PlateauPricing_Original COMMAND test_plateau_pricing)
    add_executable(test_plateau_exchange tests/larch3_plateau/exchange.cpp)
    target_link_libraries(test_plateau_exchange PRIVATE ogi_larch3)
    add_test(NAME PlateauExchange_Original COMMAND test_plateau_exchange)
  endif()
  include(tests/rs_auto_rich_original/registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/rs_rich_splits_original/registration.cmake)
  if(LARCH3_BUILD_LARCH3)
    include(tests/rs_rich_split_frontend_original/registration.cmake)
  endif()
  include(tests/rs_rich_split_payload4_original/registration.cmake)
endif()

if(BUILD_TESTING)
  include(tests/rs_rich_split_controls_original/registration.cmake)
endif()
