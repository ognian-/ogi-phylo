cmake_minimum_required(VERSION 3.31)
if(NOT DEFINED CMAKE_CXX_COMPILER AND EXISTS "/home/ogi-agent/install/gcc-trunk/bin/g++-trunk")
  set(CMAKE_CXX_COMPILER "/home/ogi-agent/install/gcc-trunk/bin/g++-trunk" CACHE FILEPATH "C++26 reflection compiler")
endif()
project(ogi_phylo VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(CTest)
find_package(Threads REQUIRED)
option(OGI_PHYLO_WITH_ZLIB "Enable gzip compatibility through the C zlib API" ON)
option(OGI_PHYLO_BUILD_REFERENCE "Build an independent hosted larch2 reference tool" ON)
set(OGI_PHYLO_LIBOGI_SOURCE "/home/ogi-agent/github/libogi" CACHE PATH "Local libogi checkout")
set(OGI_PHYLO_LARCH2_SOURCE "/home/ogi-agent/matsen/larch2-vcf-bug" CACHE PATH "Reference larch2 checkout")
set(OGI_PHYLO_SANITIZER "none" CACHE STRING "none, address, undefined, or thread")
function(add_local_libogi)
  set(BUILD_TESTING OFF)
  add_subdirectory("${OGI_PHYLO_LIBOGI_SOURCE}" "${CMAKE_BINARY_DIR}/libogi" EXCLUDE_FROM_ALL)
endfunction()
add_local_libogi()

add_library(ogi_phylo src/graph.cpp src/native.cpp src/usher.cpp src/input.cpp src/genome.cpp src/leaf_set.cpp src/merge.cpp src/save_native.cpp src/spr.cpp src/sampling.cpp src/sampling_view.cpp src/sampling_batch.cpp src/sampling_session.cpp src/sampling_export.cpp src/sampling_spr.cpp src/spr_merge.cpp src/fitch.cpp src/fitch_batch.cpp src/working_fitch.cpp src/working_fitch_batch.cpp src/retained_spr.cpp src/scored_spr.cpp src/scored_spr_batch.cpp src/scored_spr_session.cpp src/anchored.cpp src/anchored_batch.cpp src/anchored_session.cpp)
target_sources(ogi_phylo PRIVATE src/compact_snapshot.cpp src/anchored_retained.cpp src/anchored_retained_session.cpp)
target_include_directories(ogi_phylo PUBLIC include)
target_link_libraries(ogi_phylo PUBLIC ogi::core ogi::executor ogi_cdra_experiment Threads::Threads)
if(OGI_PHYLO_SANITIZER STREQUAL "none")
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
if(OGI_PHYLO_WITH_ZLIB)
  find_package(ZLIB REQUIRED)
  target_link_libraries(ogi_phylo PRIVATE ZLIB::ZLIB)
  target_compile_definitions(ogi_phylo PRIVATE OGI_PHYLO_ZLIB=1)
endif()
if(NOT OGI_PHYLO_SANITIZER STREQUAL "none")
  if(NOT OGI_PHYLO_SANITIZER MATCHES "^(address|undefined|thread)$")
    message(FATAL_ERROR "Unsupported OGI_PHYLO_SANITIZER")
  endif()
  target_compile_options(ogi_phylo PUBLIC "-fsanitize=${OGI_PHYLO_SANITIZER}" -fno-omit-frame-pointer)
  target_link_options(ogi_phylo PUBLIC "-fsanitize=${OGI_PHYLO_SANITIZER}")
  if(OGI_PHYLO_SANITIZER STREQUAL "undefined")
    target_compile_options(ogi_phylo PUBLIC -fno-sanitize-recover=undefined)
    target_link_options(ogi_phylo PUBLIC -fno-sanitize-recover=undefined)
  endif()
endif()
add_executable(ogi-phylo tools/ogi_phylo.cpp tools/spr_cli.cpp tools/sampling_cli.cpp tools/fitch_cli.cpp tools/scored_spr_cli.cpp tools/anchored_cli.cpp)
target_link_libraries(ogi-phylo PRIVATE ogi_phylo)
target_compile_options(ogi-phylo PRIVATE -Wformat=2 -Werror=format)
add_executable(ogi_phylo_measure tools/measure_process.cpp)
target_link_libraries(ogi_phylo_measure PRIVATE ogi::strict)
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

if(OGI_PHYLO_BUILD_REFERENCE)
  if(NOT OGI_PHYLO_WITH_ZLIB)
    message(FATAL_ERROR "Reference tool requires OGI_PHYLO_WITH_ZLIB")
  endif()
  add_executable(ogi_phylo_larch2_reference
    tools/larch2_reference.cpp "${OGI_PHYLO_LARCH2_SOURCE}/src/protobuf.cpp")
  target_include_directories(ogi_phylo_larch2_reference PRIVATE "${OGI_PHYLO_LARCH2_SOURCE}/include")
  target_compile_options(ogi_phylo_larch2_reference PRIVATE -freflection)
  target_link_libraries(ogi_phylo_larch2_reference PRIVATE Threads::Threads ZLIB::ZLIB)
  add_executable(ogi_phylo_convert_reference tools/convert_reference.cpp
    "${OGI_PHYLO_LARCH2_SOURCE}/src/protobuf.cpp" "${OGI_PHYLO_LARCH2_SOURCE}/src/protobuf_encode.cpp")
  target_include_directories(ogi_phylo_convert_reference PRIVATE "${OGI_PHYLO_LARCH2_SOURCE}/include")
  target_compile_options(ogi_phylo_convert_reference PRIVATE -freflection)
  target_link_libraries(ogi_phylo_convert_reference PRIVATE Threads::Threads ZLIB::ZLIB)
  add_executable(ogi_phylo_verify_native tools/verify_native.cpp)
  target_link_libraries(ogi_phylo_verify_native PRIVATE ogi_phylo)
endif()

if(BUILD_TESTING)
  file(GLOB campaign_tests CONFIGURE_DEPENDS "test/test_*.cpp" "tests/test_*.cpp")
  foreach(source IN LISTS campaign_tests)
    get_filename_component(name "${source}" NAME_WE)
    add_executable("${name}" "${source}")
    target_link_libraries("${name}" PRIVATE ogi_phylo)
    if(OGI_PHYLO_WITH_ZLIB)
      target_compile_definitions("${name}" PRIVATE OGI_PHYLO_ZLIB=1)
    endif()
    add_test(NAME "${name}" COMMAND "${name}")
    set_tests_properties("${name}" PROPERTIES TIMEOUT 60)
  endforeach()
  # The expanded ownership/policy crossings are intentionally bounded, but
  # instrumented builds need more than the ordinary native test's 60 seconds.
  set_tests_properties(test_sampling_session test_sampling_view test_spr_view test_working_fitch test_working_fitch_stream test_working_fitch_batch test_spr_trial test_retained_spr test_spr_anchored test_compact_snapshot test_anchored_retained test_retained_spr_resume test_anchored_retained_session test_anchored_retained_groups PROPERTIES TIMEOUT 180)
  if(OGI_PHYLO_SANITIZER STREQUAL "thread")
    # The legacy exhaustive sampler matrix exceeds 60s even in isolation under
    # unoptimized TSan. Keep its workload and instrumentation; bound it like the
    # larger ownership tests rather than imposing a host-speed requirement.
    set_tests_properties(test_sampling PROPERTIES TIMEOUT 180)
  endif()
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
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
  if(OGI_PHYLO_BUILD_REFERENCE AND OGI_PHYLO_WITH_ZLIB)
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
  add_test(NAME test_fitch_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_fitch_campaign.py"
    --ogi "$<TARGET_FILE:ogi-phylo>" --verifier "$<TARGET_FILE:ogi_phylo_verify_fitch>")
  set_tests_properties(test_fitch_campaign PROPERTIES TIMEOUT 180)
  set(scored_spr_reference_args)
  if(OGI_PHYLO_BUILD_REFERENCE AND OGI_PHYLO_WITH_ZLIB)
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
  if(OGI_PHYLO_BUILD_REFERENCE AND OGI_PHYLO_WITH_ZLIB)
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
  if(OGI_PHYLO_BUILD_REFERENCE AND OGI_PHYLO_WITH_ZLIB)
    add_test(NAME test_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_campaign.py"
      --ogi "$<TARGET_FILE:ogi-phylo>" --larch2 "$<TARGET_FILE:ogi_phylo_larch2_reference>"
      --larch2-source "${OGI_PHYLO_LARCH2_SOURCE}")
    set_tests_properties(test_campaign PROPERTIES TIMEOUT 180)
    add_test(NAME test_merge_campaign COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_merge_campaign.py"
      --ogi "$<TARGET_FILE:ogi-phylo>" --larch2 "$<TARGET_FILE:ogi_phylo_larch2_reference>"
      --larch2-source "${OGI_PHYLO_LARCH2_SOURCE}")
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
