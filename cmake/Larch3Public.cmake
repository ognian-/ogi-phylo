if(NOT LARCH3_SANITIZER MATCHES "^(none|address|undefined|thread)$")
  message(FATAL_ERROR "Unsupported LARCH3_SANITIZER=${LARCH3_SANITIZER}")
endif()
if(LARCH3_PRIVATE_LIBC_BUDGET)
  message(FATAL_ERROR "The private allocation-fault profile cannot be used in the public build")
endif()

set(LARCH3_LIBOGI_SOURCE "" CACHE PATH "Optional libogi source checkout")
set(LARCH3_CKIT_SOURCE "" CACHE PATH "Optional ckit source checkout")
option(BUILD_TESTING "Build the public Larch3 tests" OFF)
include(CTest)
find_package(Threads REQUIRED)

function(larch3_public_add_libogi)
  set(BUILD_TESTING OFF)
  set(OGI_STRICT_RUNTIME OFF)
  set(OGI_BUILD_IO ON)
  set(OGI_IO_SANITIZER "${LARCH3_SANITIZER}")
  set(OGI_BUILD_MEMORY ON)
  set(OGI_MEMORY_SANITIZER "${LARCH3_SANITIZER}")
  add_subdirectory("${LARCH3_LIBOGI_SOURCE}" "${CMAKE_BINARY_DIR}/libogi" EXCLUDE_FROM_ALL)
endfunction()

function(larch3_public_add_ckit)
  set(BUILD_TESTING OFF)
  set(CKIT_BUILD_TESTS OFF)
  set(CKIT_SANITIZER "${LARCH3_SANITIZER}")
  add_subdirectory("${LARCH3_CKIT_SOURCE}" "${CMAKE_BINARY_DIR}/ckit" EXCLUDE_FROM_ALL)
endfunction()

if(NOT TARGET ogi::core)
  if(LARCH3_LIBOGI_SOURCE)
    larch3_public_add_libogi()
  else()
    find_package(Ogi CONFIG REQUIRED COMPONENTS core strict executor io memory)
  endif()
endif()
if(NOT TARGET ckit::grammar)
  if(LARCH3_CKIT_SOURCE)
    larch3_public_add_ckit()
  else()
    find_package(Ckit CONFIG REQUIRED COMPONENTS core grammar)
  endif()
endif()

foreach(component IN ITEMS IO MEMORY)
  string(TOLOWER "${component}" target)
  if(NOT TARGET "ogi::${target}")
    message(FATAL_ERROR "Larch3 requires the libogi ${target} component")
  endif()
  get_target_property(profile "ogi::${target}" "OGI_${component}_SANITIZER_EFFECTIVE")
  if(NOT profile STREQUAL LARCH3_SANITIZER)
    message(FATAL_ERROR
      "ogi::${target} profile '${profile}' does not match '${LARCH3_SANITIZER}'")
  endif()
endforeach()
get_target_property(profile ckit::grammar CKIT_SANITIZER_EFFECTIVE)
if(NOT profile STREQUAL LARCH3_SANITIZER)
  message(FATAL_ERROR "ckit profile '${profile}' does not match '${LARCH3_SANITIZER}'")
endif()

# Keep this list explicit. It is also the starting point for the source snapshot
# and records kernels used by the adaptive controller and its founder workflows.
add_library(larch3_core STATIC
  src/graph.cpp
  src/genome.cpp
  src/input.cpp
  src/leaf_set.cpp
  src/native.cpp
  src/native_clade_repair.cpp
  src/native_writer_internal.cpp
  src/owned_native_file_internal.cpp
  src/save_native.cpp
  src/usher.cpp
  src/fasta_newick.cpp
  src/fitch.cpp
  src/fitch_batch.cpp
  src/merge.cpp
  src/merge_prepare.cpp
  src/compact_snapshot.cpp
  src/sampling.cpp
  src/sampling_executor_core.cpp
  src/sampling_view.cpp
  src/spr.cpp
  src/spr_publication.cpp
  src/working_fitch.cpp
  src/working_fitch_batch.cpp
  src/working_fitch_sparse.cpp
  src/working_fitch_sparse_query.cpp
  src/working_fitch_source.cpp
  src/working_fitch_numeric_source.cpp
  src/working_fitch_sparse_build_internal.cpp
  src/working_fitch_search.cpp
  src/ordinary_fitch_sparse_build_internal.cpp
  src/ordinary_zero_traceback_internal.cpp
  src/radius_spr.cpp
  src/radius_spr_optimizer.cpp
  src/grammar_production_edit.cpp
  src/dag_fitch_chart.cpp
  src/dag_fitch_chart_extension.cpp
  src/dag_witness_tension.cpp
  src/context_target_plan.cpp
  src/rs_tree.cpp
  src/rs_site_patterns.cpp
  src/native_enrichment_witness.cpp
  src/native_grammar_literal_facts.cpp
  src/native_grammar_literal_plan.cpp
  src/native_context_search.cpp
  src/native_context_search_prepare.cpp
  src/native_context_search_publication.cpp
  src/native_context_search_outcomes.cpp
  src/native_context_boundary.cpp
  src/native_context_chart.cpp
  src/native_context_witness.cpp
  src/native_context_search_warm.cpp
  src/native_context_tree_map.cpp
  src/native_context_search_local.cpp
  src/native_context_local_materialize.cpp
  src/native_context_checked.cpp
  src/native_context_active.cpp
  src/topology_bound.cpp
  src/topology_bound_cover.cpp
  src/topology_certify_arrangements.cpp
  src/topology_certify_arrangement_cuts.cpp
  src/topology_certify_attainment.cpp
  src/topology_certify_backbone.cpp
  src/topology_certify_block_count.cpp
  src/topology_certify_block_partition.cpp
  src/topology_certify_block_splits.cpp
  src/topology_certify_block_witness.cpp
  src/topology_certify_complement.cpp
  src/topology_certify_conflict.cpp
  src/topology_certify_connector.cpp
  src/topology_certify_connector_chart.cpp
  src/topology_certify_continuation.cpp
  src/topology_certify_multiblock.cpp
  src/topology_certify_near_floor.cpp
  src/topology_certify_near_floor_symbolic.cpp
  src/topology_certify_near_floor_basis.cpp
  src/topology_certify_network.cpp
  src/topology_certify_network_catalog.cpp
  src/topology_certify_network_decision.cpp
  src/topology_certify_one_spend.cpp
  src/topology_certify_pivot.cpp
  src/topology_certify_projection.cpp
  src/topology_certify_refinement.cpp
  src/topology_certify_reprice.cpp
  src/topology_certify_structure.cpp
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
  src/topology_certify_shells.cpp
  src/topology_certify_shell_groups.cpp
  src/topology_certify_structure_prices.cpp
  src/topology_certify_surplus.cpp
  src/topology_certify_weighted.cpp
  src/topology_certify_weighted_congruence.cpp
  src/topology_certify_cycle.cpp
  src/topology_certify_paths.cpp
  src/topology_certify_hidden.cpp
  src/topology_certify_attachment.cpp
  src/topology_certify_weighted_plan.cpp
  src/topology_certify_wide_connector.cpp
)
target_include_directories(larch3_core PUBLIC include)
target_compile_definitions(larch3_core PUBLIC
  LARCH3_PUBLIC_RELEASE=1 LARCH3_CHAIN_ONLY=1 OGI_CONTAINER_OBSERVABILITY=0)
target_compile_definitions(larch3_core PRIVATE LARCH3_NATIVE_GZIP=1)
target_link_libraries(larch3_core PUBLIC ogi::core ogi::io ogi::memory ogi::executor Threads::Threads)
target_link_options(larch3_core INTERFACE "LINKER:--gc-sections")

if(LARCH3_SANITIZER STREQUAL "none")
  target_link_libraries(larch3_core PUBLIC ogi::strict)
else()
  target_compile_definitions(larch3_core PUBLIC OGI_STRICT_RUNTIME=1)
  target_compile_options(larch3_core PUBLIC -nostdinc++ -fno-exceptions -fno-rtti
    "-fsanitize=${LARCH3_SANITIZER}" -fno-omit-frame-pointer)
  target_link_options(larch3_core PUBLIC "-fsanitize=${LARCH3_SANITIZER}")
  if(LARCH3_SANITIZER STREQUAL "undefined")
    target_compile_options(larch3_core PUBLIC -fno-sanitize-recover=undefined)
  endif()
endif()

add_library(larch3_runtime STATIC
  src/larch3_public.cpp
  src/larch3_workspace_core.cpp
  src/larch3_import.cpp
  src/larch3_merger.cpp
  src/larch3_native_dag_chart.cpp
  src/larch3_native_chart_session.cpp
  src/larch3_spr_checkpoint.cpp
  src/larch3_topology_bound.cpp
  src/larch3_topology_certify.cpp
  src/larch3_topology_certify_combined.cpp
  src/larch3_topology_certify_combined_response.cpp
  src/larch3_topology_certify_response.cpp
  src/topology_certify_plan.cpp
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
  src/topology_certify_projection_search.cpp
  src/topology_certify_branch.cpp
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
  src/topology_certify_verify.cpp
  src/topology_certify_verify_banks.cpp
  src/topology_certify_verify_cutoff.cpp
  src/staged_graph_output.cpp
  src/larch3_root.cpp
  src/larch3_root_chart.cpp
  src/larch3_root_discover.cpp
  src/larch3_root_expand.cpp
  src/larch3_root_frontier.cpp
  src/larch3_root_lineage.cpp
  src/larch3_root_probes.cpp
  src/larch3_root_history.cpp
  src/larch3_root_temporal.cpp
  src/larch3_root_rights.cpp
  src/larch3_root_sheaf.cpp
  src/larch3_root_retain.cpp
  src/larch3_joint_rank.cpp
  src/larch3_root_rank.cpp
  src/larch3_root_rank_cost.cpp
  src/larch3_root_rank_math.cpp
  src/larch3_root_neutral.cpp
  src/larch3_root_watch.cpp
  src/larch3_root_access.cpp
  src/larch3_root_screen.cpp
  src/larch3_root_uphill.cpp
  src/larch3_root_close.cpp
  src/larch3_root_seed.cpp
  src/larch3_root_alias.cpp
  src/larch3_joint_route.cpp
  src/larch3_root_modes.cpp
  src/larch3_root_grammar.cpp
  src/larch3_root_repair.cpp
  src/larch3_companion.cpp
  src/larch3_joint.cpp
  src/larch3_joint_guidance.cpp
  src/larch3_joint_profile.cpp
  src/larch3_joint_proof.cpp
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
  src/larch3_plateau.cpp
  src/larch3_plateau_owner.cpp
  src/larch3_plateau_exchange.cpp
  src/larch3_root_novelty.cpp
  src/larch3_plateau_pairs.cpp
  src/larch3_plateau_pure.cpp
  src/larch3_plateau_regions.cpp
  src/larch3_plateau_spr.cpp
)
# The in-tree legacy CLI still includes the manual search drivers.
target_compile_definitions(larch3_runtime PUBLIC LARCH3_RESEARCH_CONTROLS=1)
target_link_libraries(larch3_runtime PUBLIC larch3_core ckit::core ckit::grammar)
foreach(target IN ITEMS larch3_core larch3_runtime)
  target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter
    -ffunction-sections -fdata-sections)
endforeach()

add_executable(larch3 tools/larch3_public.cpp)
target_link_libraries(larch3 PRIVATE larch3_runtime)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND LARCH3_SANITIZER STREQUAL "none")
  if(NOT CMAKE_READELF)
    find_program(CMAKE_READELF NAMES readelf llvm-readelf REQUIRED)
  endif()
  set(public_elf_check "${CMAKE_CURRENT_LIST_DIR}/CheckPublicLarch3.cmake")
  set_property(TARGET larch3 APPEND PROPERTY LINK_DEPENDS "${public_elf_check}")
  add_custom_command(TARGET larch3 POST_BUILD
    COMMAND "${CMAKE_COMMAND}"
      "-DREADELF=${CMAKE_READELF}" "-DBINARY=$<TARGET_FILE:larch3>" -P "${public_elf_check}"
    VERBATIM)
endif()

include(GNUInstallDirs)
install(TARGETS larch3 RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES LICENSE tools/larch3_joint_replay.py DESTINATION "${CMAKE_INSTALL_DATADIR}/larch3")
set(larch3_public_readme README.md)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/README.public.md")
  set(larch3_public_readme README.public.md)
endif()
install(FILES "${larch3_public_readme}" DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME README.md)

option(LARCH3_PUBLIC_PYTHON_TESTS "Enable the Python-based legacy public regression harness" OFF)
if(BUILD_TESTING)
  add_executable(test_save_native tests/test_save_native.cpp)
  target_link_libraries(test_save_native PRIVATE larch3_core)
  add_test(NAME test_save_native COMMAND test_save_native)

  add_executable(test_incremental_chart_repair_original tests/incremental_chart_repair/repair.cpp)
  target_link_libraries(test_incremental_chart_repair_original PRIVATE larch3_core)
  add_test(NAME IncrementalChartRepair_Original COMMAND test_incremental_chart_repair_original)
  set_tests_properties(IncrementalChartRepair_Original PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)

  add_executable(test_plateau_regions tests/native_context_search/plateau_regions.cpp)
  target_link_libraries(test_plateau_regions PRIVATE larch3_runtime)
  add_test(NAME PlateauRegions_Original COMMAND test_plateau_regions)
  add_executable(test_plateau_producers tests/larch3_plateau/producers.cpp)
  target_link_libraries(test_plateau_producers PRIVATE larch3_runtime)
  add_test(NAME PlateauProducers_Original COMMAND test_plateau_producers)
  add_executable(test_plateau_trace tests/larch3_plateau/trace.cpp)
  target_link_libraries(test_plateau_trace PRIVATE larch3_runtime)
  add_test(NAME PlateauTrace_Original COMMAND test_plateau_trace)
  add_executable(test_plateau_session tests/larch3_plateau/session.cpp)
  target_link_libraries(test_plateau_session PRIVATE larch3_runtime)
  add_test(NAME PlateauSession_Original COMMAND test_plateau_session)
  add_executable(test_plateau_pricing tests/larch3_plateau/pricing.cpp)
  target_link_libraries(test_plateau_pricing PRIVATE larch3_runtime)
  add_test(NAME PlateauPricing_Original COMMAND test_plateau_pricing)
  add_executable(test_plateau_exchange tests/larch3_plateau/exchange.cpp)
  target_link_libraries(test_plateau_exchange PRIVATE larch3_runtime)
  add_test(NAME PlateauExchange_Original COMMAND test_plateau_exchange)

  add_executable(test_topology_bound tests/topology_bound/oracle.cpp)
  target_link_libraries(test_topology_bound PRIVATE larch3_core)
  add_test(NAME TopologyBound_Oracle COMMAND test_topology_bound)
  foreach(proof IN ITEMS attachment three_site dicut arrangement_cuts arrangements backbone complement congruence connector multiblock near_floor network
                        hybrid_dp hybrid_math hybrid_rows shape_prices widen wide_cuts repack carry active one_spend pivot refinement reprice shells shell_groups structure surplus weighted)
    add_executable(test_topology_certify_${proof} tests/topology_certify/${proof}.cpp)
    target_link_libraries(test_topology_certify_${proof} PRIVATE larch3_core)
    add_test(NAME TopologyCertify_${proof} COMMAND test_topology_certify_${proof})
  endforeach()
  foreach(component IN ITEMS joint_profile joint_guidance joint_condition joint_recover joint_request
                              joint_contacts coverage shape shape_verify quartet_prices shape_search
                              conflicts joint_conflicts spread portfolio temporal five window counter bridge probe)
    add_executable(test_${component} tests/topology_certify/${component}.cpp)
    target_link_libraries(test_${component} PRIVATE larch3_runtime)
    add_test(NAME TopologyCertify_${component} COMMAND test_${component})
  endforeach()
  add_executable(test_topology_certify_verify tests/topology_certify/verify.cpp)
  target_link_libraries(test_topology_certify_verify PRIVATE larch3_runtime)
  add_test(NAME TopologyCertify_Verify COMMAND test_topology_certify_verify)
  add_test(NAME TopologyCertify_Public_REPL COMMAND "${CMAKE_COMMAND}"
    "-DLARCH3=$<TARGET_FILE:larch3>"
    "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/topology-certify-public"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/public_cli.cmake")

  if(LARCH3_PUBLIC_PYTHON_TESTS)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME TopologyCertify_ShellReplay COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/shell_replay.py" "$<TARGET_FILE:larch3>" --public)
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
    include(tests/larch3_plateau/registration.cmake)
  endif()
endif()
