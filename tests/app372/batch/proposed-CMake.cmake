# Inert external proposal. Root installs only after independent original review.
add_executable(test_app372_cut_batches
  tests/app372/batch/test_rs_local_cut_batches.cpp
  tests/app372/batch/batch_fault.cpp)
target_include_directories(test_app372_cut_batches PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_app372_cut_batches PRIVATE ogi_phylo)
target_link_options(test_app372_cut_batches PRIVATE
  "LINKER:--wrap=malloc"
  "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
add_test(NAME app372_cut_batches COMMAND test_app372_cut_batches)
add_test(NAME app372_cut_batch_failures COMMAND test_app372_cut_batches --failures)
add_test(NAME app372_cut_batch_parallel COMMAND test_app372_cut_batches --parallel)
set_tests_properties(app372_cut_batches app372_cut_batch_failures app372_cut_batch_parallel
  PROPERTIES RUN_SERIAL TRUE TIMEOUT 1200)
add_executable(test_app372_moderate_acquisition
  tests/app372/batch/test_moderate_acquisition.cpp)
target_include_directories(test_app372_moderate_acquisition PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_app372_moderate_acquisition PRIVATE ogi_larch3)
add_test(NAME app372_moderate_acquisition COMMAND test_app372_moderate_acquisition)
set_tests_properties(app372_moderate_acquisition PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
