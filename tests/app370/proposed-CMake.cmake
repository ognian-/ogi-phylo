# External proposal only. Root reviews/installs after clean independent peer.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  add_executable(test_app370_owned_pruning
    tests/app370/test_owned_pruning.cpp tests/app370/pruning_fault.cpp)
  target_link_libraries(test_app370_owned_pruning PRIVATE ogi_larch3)
  target_link_options(test_app370_owned_pruning PRIVATE
    "LINKER:--wrap=malloc"
    "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
  add_test(NAME app370_owned_pruning COMMAND test_app370_owned_pruning)
  add_test(NAME app370_owned_pruning_failures COMMAND test_app370_owned_pruning --failures)
  set_tests_properties(app370_owned_pruning app370_owned_pruning_failures
    PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
  # Reuse completed App369 fixture emitter and independent host decoder.
  # Python3_EXECUTABLE and test_app369_owned_query_archive are existing setup;
  # Root resolves their current selected target availability before install.
  add_test(NAME app370_owned_pruning_cli
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/app370/test_app370_cli.py
      --larch3 $<TARGET_FILE:larch3>
      --fixture $<TARGET_FILE:test_app369_owned_query_archive>
      --oracle-dir ${CMAKE_CURRENT_SOURCE_DIR}/tests/app369)
  set_tests_properties(app370_owned_pruning_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1500)
endif()
