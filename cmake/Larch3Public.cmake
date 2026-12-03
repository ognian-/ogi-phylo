if(NOT OGI_PHYLO_SANITIZER MATCHES "^(none|address|undefined|thread)$")
  message(FATAL_ERROR "Unsupported OGI_PHYLO_SANITIZER=${OGI_PHYLO_SANITIZER}")
endif()
if(OGI_PHYLO_PRIVATE_LIBC_BUDGET)
  message(FATAL_ERROR "The private allocation-fault profile cannot be used in the public build")
endif()

set(OGI_PHYLO_LIBOGI_SOURCE "" CACHE PATH "Optional libogi source checkout")
set(OGI_PHYLO_CKIT_SOURCE "" CACHE PATH "Optional ckit source checkout")
option(BUILD_TESTING "Build the public Larch3 tests" OFF)
include(CTest)
find_package(Threads REQUIRED)

function(larch3_public_add_libogi)
  set(BUILD_TESTING OFF)
  set(OGI_STRICT_RUNTIME OFF)
  set(OGI_BUILD_IO ON)
  set(OGI_IO_SANITIZER "${OGI_PHYLO_SANITIZER}")
  set(OGI_BUILD_MEMORY ON)
  set(OGI_MEMORY_SANITIZER "${OGI_PHYLO_SANITIZER}")
  add_subdirectory("${OGI_PHYLO_LIBOGI_SOURCE}" "${CMAKE_BINARY_DIR}/libogi" EXCLUDE_FROM_ALL)
endfunction()

function(larch3_public_add_ckit)
  set(BUILD_TESTING OFF)
  set(CKIT_BUILD_TESTS OFF)
  set(CKIT_SANITIZER "${OGI_PHYLO_SANITIZER}")
  add_subdirectory("${OGI_PHYLO_CKIT_SOURCE}" "${CMAKE_BINARY_DIR}/ckit" EXCLUDE_FROM_ALL)
endfunction()

if(NOT TARGET ogi::core)
  if(OGI_PHYLO_LIBOGI_SOURCE)
    larch3_public_add_libogi()
  else()
    find_package(Ogi CONFIG REQUIRED COMPONENTS core strict executor io memory)
  endif()
endif()
if(NOT TARGET ckit::grammar)
  if(OGI_PHYLO_CKIT_SOURCE)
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
  if(NOT profile STREQUAL OGI_PHYLO_SANITIZER)
    message(FATAL_ERROR
      "ogi::${target} profile '${profile}' does not match '${OGI_PHYLO_SANITIZER}'")
  endif()
endforeach()
get_target_property(profile ckit::grammar CKIT_SANITIZER_EFFECTIVE)
if(NOT profile STREQUAL OGI_PHYLO_SANITIZER)
  message(FATAL_ERROR "ckit profile '${profile}' does not match '${OGI_PHYLO_SANITIZER}'")
endif()

# Keep this list explicit. It is also the starting point for the source snapshot
# and records kernels used by the adaptive controller and its founder workflows.
add_library(ogi_phylo STATIC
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
)
target_include_directories(ogi_phylo PUBLIC include)
target_compile_definitions(ogi_phylo PUBLIC
  OGI_PHYLO_PUBLIC_RELEASE=1 OGI_PHYLO_CHAIN_ONLY=1 OGI_CONTAINER_OBSERVABILITY=0)
target_compile_definitions(ogi_phylo PRIVATE OGI_PHYLO_NATIVE_GZIP=1)
target_link_libraries(ogi_phylo PUBLIC ogi::core ogi::io ogi::memory ogi::executor Threads::Threads)
target_link_options(ogi_phylo INTERFACE "LINKER:--gc-sections")

if(OGI_PHYLO_SANITIZER STREQUAL "none")
  target_link_libraries(ogi_phylo PUBLIC ogi::strict)
else()
  target_compile_definitions(ogi_phylo PUBLIC OGI_STRICT_RUNTIME=1)
  target_compile_options(ogi_phylo PUBLIC -nostdinc++ -fno-exceptions -fno-rtti
    "-fsanitize=${OGI_PHYLO_SANITIZER}" -fno-omit-frame-pointer)
  target_link_options(ogi_phylo PUBLIC "-fsanitize=${OGI_PHYLO_SANITIZER}")
  if(OGI_PHYLO_SANITIZER STREQUAL "undefined")
    target_compile_options(ogi_phylo PUBLIC -fno-sanitize-recover=undefined)
  endif()
endif()

add_library(ogi_larch3 STATIC
  src/larch3_public.cpp
  src/larch3_workspace_core.cpp
  src/larch3_import.cpp
  src/larch3_merger.cpp
  src/larch3_native_dag_chart.cpp
  src/larch3_native_chart_session.cpp
  src/larch3_spr_checkpoint.cpp
  src/staged_graph_output.cpp
  src/larch3_plateau.cpp
  src/larch3_plateau_owner.cpp
  src/larch3_plateau_pairs.cpp
  src/larch3_plateau_pure.cpp
  src/larch3_plateau_regions.cpp
  src/larch3_plateau_spr.cpp
)
target_link_libraries(ogi_larch3 PUBLIC ogi_phylo ckit::core ckit::grammar)
foreach(target IN ITEMS ogi_phylo ogi_larch3)
  target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter
    -ffunction-sections -fdata-sections)
endforeach()

add_executable(larch3 tools/larch3_public.cpp)
target_link_libraries(larch3 PRIVATE ogi_larch3)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND OGI_PHYLO_SANITIZER STREQUAL "none")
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
install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/larch3")
set(larch3_public_readme README.md)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/README.public.md")
  set(larch3_public_readme README.public.md)
endif()
install(FILES "${larch3_public_readme}" DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME README.md)

if(BUILD_TESTING)
  add_executable(test_save_native tests/test_save_native.cpp)
  target_link_libraries(test_save_native PRIVATE ogi_phylo)
  add_test(NAME test_save_native COMMAND test_save_native)

  add_executable(test_incremental_chart_repair_original tests/incremental_chart_repair/repair.cpp)
  target_link_libraries(test_incremental_chart_repair_original PRIVATE ogi_phylo)
  add_test(NAME IncrementalChartRepair_Original COMMAND test_incremental_chart_repair_original)
  set_tests_properties(IncrementalChartRepair_Original PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)

  add_executable(test_plateau_regions tests/native_context_search/plateau_regions.cpp)
  target_link_libraries(test_plateau_regions PRIVATE ogi_larch3)
  add_test(NAME PlateauRegions_Original COMMAND test_plateau_regions)
  add_executable(test_plateau_producers tests/larch3_plateau/producers.cpp)
  target_link_libraries(test_plateau_producers PRIVATE ogi_larch3)
  add_test(NAME PlateauProducers_Original COMMAND test_plateau_producers)

  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  include(tests/larch3_plateau/registration.cmake)
endif()
