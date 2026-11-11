# INERT ORIGINAL proposal. Root installs after clean source-only review.
add_executable(test_app372_staging_native
  tests/app372/staging/test_staging_native.cpp
  tests/app372/staging/staging_fault.cpp)
target_include_directories(test_app372_staging_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_app372_staging_native PRIVATE ogi_phylo)
target_link_options(test_app372_staging_native PRIVATE
  "LINKER:--wrap=malloc"
  "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
add_executable(test_app372_staging_workspace tests/app372/staging/test_staging_workspace.cpp)
target_include_directories(test_app372_staging_workspace PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_app372_staging_workspace PRIVATE ogi_larch3)
# Root creates distinct fresh writable directories and provides these variables.
add_test(NAME app372_staging_native COMMAND test_app372_staging_native ${STAGING_NATIVE_ARTIFACT_DIR})
add_test(NAME app372_staging_workspace COMMAND test_app372_staging_workspace ${STAGING_WORKSPACE_ARTIFACT_DIR})
set_tests_properties(app372_staging_native app372_staging_workspace
  PROPERTIES RUN_SERIAL TRUE TIMEOUT 1200)
