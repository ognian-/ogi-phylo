# Inert original proposal. Root alone installs/configures/builds/executes.
foreach(parent native failures workspace)
  add_executable(test_app375_start_${parent}
    tests/app375/starts/test_start_${parent}.cpp tests/app370/pruning_fault.cpp)
  target_include_directories(test_app375_start_${parent} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_link_libraries(test_app375_start_${parent} PRIVATE ogi_larch3)
  target_link_options(test_app375_start_${parent} PRIVATE
    "LINKER:--wrap=malloc"
    "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
  set(APP375_${parent}_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-app375-${parent}")
  file(MAKE_DIRECTORY "${APP375_${parent}_DIR}")
  add_test(NAME app375_start_${parent}
    COMMAND test_app375_start_${parent} "${APP375_${parent}_DIR}")
  set_tests_properties(app375_start_${parent} PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
endforeach()
