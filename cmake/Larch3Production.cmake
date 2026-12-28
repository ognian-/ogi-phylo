if(NOT LARCH3_SANITIZER MATCHES "^(none|address|undefined|thread)$")
  message(FATAL_ERROR "Unsupported LARCH3_SANITIZER=${LARCH3_SANITIZER}")
endif()
if(LARCH3_PRIVATE_LIBC_BUDGET)
  message(FATAL_ERROR "The private allocation-fault profile cannot be used in the public build")
endif()

set(LARCH3_LIBOGI_SOURCE "" CACHE PATH "Optional libogi source checkout")
set(LARCH3_CKIT_SOURCE "" CACHE PATH "Optional ckit source checkout")
set(LARCH3_FETCH_CKIT "AUTO" CACHE STRING "Automatically select, force, or disable fetching Ckit")
set_property(CACHE LARCH3_FETCH_CKIT PROPERTY STRINGS AUTO ON OFF)
set(larch3_ogi_components core strict executor io memory)
if(LARCH3_RESEARCH_CONTROLS)
  list(APPEND larch3_ogi_components natural)
endif()
if(NOT LARCH3_FETCH_CKIT MATCHES "^(AUTO|ON|OFF)$")
  message(FATAL_ERROR "Unsupported LARCH3_FETCH_CKIT=${LARCH3_FETCH_CKIT}")
endif()
option(BUILD_TESTING "Build the public Larch3 tests" OFF)
include(CTest)

if(PROJECT_IS_TOP_LEVEL AND NOT LARCH3_FETCH_CKIT STREQUAL "OFF" AND
   NOT LARCH3_LIBOGI_SOURCE AND NOT LARCH3_CKIT_SOURCE AND
   NOT TARGET ogi::core AND NOT TARGET ckit::grammar)
  if(LARCH3_FETCH_CKIT STREQUAL "AUTO")
    find_package(Ogi QUIET CONFIG COMPONENTS ${larch3_ogi_components})
    if(Ogi_FOUND)
      find_package(Ckit QUIET CONFIG COMPONENTS core grammar)
    endif()
  endif()
  if(LARCH3_FETCH_CKIT STREQUAL "ON" OR NOT (Ogi_FOUND AND Ckit_FOUND))
    include("${CMAKE_CURRENT_LIST_DIR}/Larch3Bootstrap.cmake")
    return()
  endif()
endif()

find_package(Threads REQUIRED)

function(larch3_public_add_libogi)
  set(BUILD_TESTING OFF)
  set(OGI_STRICT_RUNTIME OFF)
  set(OGI_BUILD_IO ON)
  set(OGI_IO_SANITIZER "${LARCH3_SANITIZER}")
  set(OGI_BUILD_MEMORY ON)
  set(OGI_MEMORY_SANITIZER "${LARCH3_SANITIZER}")
  if(LARCH3_RESEARCH_CONTROLS)
    set(OGI_BUILD_NATURAL ON)
    set(OGI_NATURAL_SANITIZER "${LARCH3_SANITIZER}")
  endif()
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
    find_package(Ogi CONFIG REQUIRED COMPONENTS ${larch3_ogi_components})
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
  src/topology_certify_paid.cpp
  src/topology_certify_wide.cpp
  src/topology_certify_recover.cpp
  src/topology_certify_wedge.cpp
  src/topology_certify_transfer.cpp
  src/topology_certify_portfolios.cpp
  src/topology_certify_compose.cpp
  src/topology_certify_guards.cpp
  src/topology_certify_branch_bank.cpp
  src/topology_certify_discovery_state.cpp
  src/topology_certify_complement_search.cpp
  src/topology_certify_shape_search.cpp
  src/topology_certify_conflicts.cpp
  src/topology_certify_joint_conflicts.cpp
  src/topology_certify_counter.cpp
  src/topology_certify_counter_bank.cpp
  src/topology_certify_round.cpp
  src/topology_certify_bridge.cpp
  src/topology_certify_growth.cpp
  src/topology_certify_retention.cpp
  src/topology_certify_tighten.cpp
  src/topology_certify_spread.cpp
  src/larch3_joint_tbr.cpp
  src/larch3_joint_recover.cpp
  src/larch3_joint_profile.cpp
  src/larch3_joint_guidance.cpp
  src/larch3_joint_trace.cpp
  src/larch3_root_novelty.cpp
  src/larch3_certificate_cli.cpp
  src/larch3_certificate_refit.cpp
  src/topology_certify_dependencies.cpp
  src/topology_certify_complete.cpp
  src/larch3_certificate_improve.cpp
  src/larch3_solve_cli.cpp
  src/larch3_solve_guidance.cpp
  src/topology_certify_projection_search.cpp
  src/topology_certify_branch.cpp
  src/topology_certify_fixing.cpp
  src/larch3_production_optimize.cpp
  src/topology_certify_wide_write.cpp
  src/topology_certify_verify.cpp
  src/topology_certify_verify_banks.cpp
  src/topology_certify_verify_cutoff.cpp
  src/staged_graph_output.cpp
  src/larch3_plateau.cpp
  src/larch3_plateau_owner.cpp
  src/larch3_plateau_exchange.cpp
  src/larch3_plateau_pairs.cpp
  src/larch3_plateau_pure.cpp
  src/larch3_plateau_regions.cpp
  src/larch3_plateau_spr.cpp
)
target_link_libraries(larch3_runtime PUBLIC larch3_core ckit::core ckit::grammar)
foreach(target IN ITEMS larch3_core larch3_runtime)
  target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter
    -ffunction-sections -fdata-sections)
endforeach()

add_executable(larch3 tools/larch3_production.cpp)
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
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/README.production.md")
  install(FILES publication/LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/larch3")
  install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/larch3" RENAME LICENSE.research)
  install(FILES README.production.md DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME README.md)
else()
  install(FILES LICENSE LICENSE.research DESTINATION "${CMAKE_INSTALL_DATADIR}/larch3")
  install(FILES README.md DESTINATION "${CMAKE_INSTALL_DOCDIR}")
endif()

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
  add_executable(test_topology_certify_verify tests/topology_certify/verify.cpp)
  target_link_libraries(test_topology_certify_verify PRIVATE larch3_runtime)
  add_test(NAME TopologyCertify_Verify COMMAND test_topology_certify_verify)
  add_test(NAME TopologyCertify_Public_REPL COMMAND "${CMAKE_COMMAND}"
    "-DLARCH3=$<TARGET_FILE:larch3>"
    "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/topology-certify-public"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/public_cli.cmake")

  foreach(proof IN ITEMS joint_conflicts complement_search recover discovery_state bridge_stream complete dependencies paid)
    add_executable(test_topology_certify_${proof} tests/topology_certify/${proof}.cpp)
    target_link_libraries(test_topology_certify_${proof} PRIVATE larch3_runtime)
    add_test(NAME TopologyCertify_${proof} COMMAND test_topology_certify_${proof}
      "${CMAKE_CURRENT_BINARY_DIR}/${proof}-test.bin")
  endforeach()
  foreach(component IN ITEMS branch projection growth widen network wedge transfer panels branch_bank compose guards restore features temporal activation frozen prefix portfolios)
    add_executable(test_production_${component} tests/topology_certify/production_${component}.cpp)
    target_link_libraries(test_production_${component} PRIVATE larch3_runtime)
    add_test(NAME Production_kernel_${component} COMMAND test_production_${component})
  endforeach()
  foreach(component IN ITEMS certificate optimize solve)
    add_test(NAME Production_${component} COMMAND "${CMAKE_COMMAND}"
      "-DLARCH3=$<TARGET_FILE:larch3>"
      "-DLARCH3_RESEARCH_CONTROLS=${LARCH3_RESEARCH_CONTROLS}"
      "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/production-${component}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/production_${component}.cmake")
    set_tests_properties(Production_${component} PROPERTIES TIMEOUT 120)
  endforeach()
endif()
