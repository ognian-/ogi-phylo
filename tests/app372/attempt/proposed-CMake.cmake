# INERT ORIGINAL proposal. Root installs only after independent packet review.
add_executable(test_app372_attempt_native
  tests/app372/attempt/test_attempt_native.cpp
  tests/app372/attempt/attempt_fault.cpp)
target_include_directories(test_app372_attempt_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_app372_attempt_native PRIVATE ogi_phylo)
target_link_options(test_app372_attempt_native PRIVATE
  "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
add_executable(test_app372_attempt_workspace tests/app372/attempt/test_attempt_workspace.cpp)
target_include_directories(test_app372_attempt_workspace PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_app372_attempt_workspace PRIVATE ogi_larch3)
# Root creates two fresh writable directories before registering/executing.
# ATTEMPT_NATIVE_ARTIFACT_DIR and ATTEMPT_WORKSPACE_ARTIFACT_DIR must be distinct.
add_test(NAME app372_attempt_native COMMAND test_app372_attempt_native ${ATTEMPT_NATIVE_ARTIFACT_DIR})
add_test(NAME app372_attempt_workspace COMMAND test_app372_attempt_workspace ${ATTEMPT_WORKSPACE_ARTIFACT_DIR})
set_tests_properties(app372_attempt_native app372_attempt_workspace
  PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
