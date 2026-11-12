# INERT ORIGINAL proposal. Root owns installation, configuration and execution.
foreach(parent numerical refusals wire workspace)
  add_executable(test_app376_prepared_${parent}
    tests/app376_prepared/${parent}.cpp tests/app370/pruning_fault.cpp)
  target_include_directories(test_app376_prepared_${parent} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_link_libraries(test_app376_prepared_${parent} PRIVATE ogi_larch3)
  target_link_options(test_app376_prepared_${parent} PRIVATE
    "LINKER:--wrap=malloc"
    "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
  set(APP376_${parent}_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-app376-${parent}")
  file(MAKE_DIRECTORY "${APP376_${parent}_DIR}")
  add_test(NAME app376_prepared_${parent}
    COMMAND test_app376_prepared_${parent} "${APP376_${parent}_DIR}")
  set_tests_properties(app376_prepared_${parent} PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
endforeach()
