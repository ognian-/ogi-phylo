# Inert original proposal. Root owns installation, configuration and execution.
foreach(parent native failures workspace)
  add_executable(test_app374_reuse_${parent}
    tests/app374/reuse/test_reuse_${parent}.cpp tests/app370/pruning_fault.cpp)
  target_include_directories(test_app374_reuse_${parent} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_link_libraries(test_app374_reuse_${parent} PRIVATE ogi_larch3)
  target_link_options(test_app374_reuse_${parent} PRIVATE
    "LINKER:--wrap=malloc"
    "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
endforeach()
set(APP374_NATIVE_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-app374-native")
set(APP374_WORKSPACE_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-app374-workspace")
file(MAKE_DIRECTORY "${APP374_NATIVE_DIR}" "${APP374_WORKSPACE_DIR}")
add_test(NAME app374_reuse_native COMMAND test_app374_reuse_native "${APP374_NATIVE_DIR}")
add_test(NAME app374_reuse_failures COMMAND test_app374_reuse_failures)
add_test(NAME app374_reuse_workspace COMMAND test_app374_reuse_workspace "${APP374_WORKSPACE_DIR}")
set_tests_properties(app374_reuse_native app374_reuse_failures app374_reuse_workspace
  PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
