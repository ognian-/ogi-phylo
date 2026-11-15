# Original-only registration. Root includes this fragment after reviewing the
# frozen packet; no production/CMake implementation is part of the oracle.
set(_app386_original_tests "${CMAKE_CURRENT_LIST_DIR}/..")
if(NOT DEFINED APP386_ORIGINAL_SCRATCH_ROOT)
  set(APP386_ORIGINAL_SCRATCH_ROOT "${CMAKE_CURRENT_BINARY_DIR}/app386-original")
endif()
file(MAKE_DIRECTORY "${APP386_ORIGINAL_SCRATCH_ROOT}/native"
                    "${APP386_ORIGINAL_SCRATCH_ROOT}/workspace")

add_executable(test_rs_local_retained_multi_original
  "${_app386_original_tests}/test_rs_local_retained_multi_original.cpp")
target_link_libraries(test_rs_local_retained_multi_original PRIVATE ogi_phylo ogi_larch3)
add_executable(test_larch3_rs_local_retained_multi_original
  "${_app386_original_tests}/test_larch3_rs_local_retained_multi_original.cpp")
target_link_libraries(test_larch3_rs_local_retained_multi_original PRIVATE ogi_phylo ogi_larch3)

add_test(NAME test_rs_local_retained_multi_original
  COMMAND test_rs_local_retained_multi_original "${APP386_ORIGINAL_SCRATCH_ROOT}/native")
add_test(NAME test_rs_local_retained_multi_original_fresh
  COMMAND test_rs_local_retained_multi_original "${APP386_ORIGINAL_SCRATCH_ROOT}/native" fresh)
add_test(NAME test_larch3_rs_local_retained_multi_original
  COMMAND test_larch3_rs_local_retained_multi_original "${APP386_ORIGINAL_SCRATCH_ROOT}/workspace")
set_tests_properties(test_rs_local_retained_multi_original PROPERTIES
  FIXTURES_SETUP app386_original_owned_archive TIMEOUT 300)
set_tests_properties(test_rs_local_retained_multi_original_fresh PROPERTIES
  FIXTURES_REQUIRED app386_original_owned_archive TIMEOUT 180)
set_tests_properties(test_larch3_rs_local_retained_multi_original PROPERTIES TIMEOUT 300)
unset(_app386_original_tests)
