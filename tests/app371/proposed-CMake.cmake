# Inert proposal; Root installs only after clean independent original peer.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  add_executable(test_app371_owned_compact
    tests/app371/test_owned_compact.cpp tests/app370/pruning_fault.cpp)
  target_link_libraries(test_app371_owned_compact PRIVATE ogi_larch3)
  target_link_options(test_app371_owned_compact PRIVATE
    "LINKER:--wrap=malloc"
    "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
  add_test(NAME app371_owned_compact COMMAND test_app371_owned_compact)
  add_test(NAME app371_owned_compact_failures COMMAND test_app371_owned_compact --failures)
  set_tests_properties(app371_owned_compact app371_owned_compact_failures
    PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
  add_test(NAME app371_owned_compact_cli
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/app371/test_app371_cli.py
      --larch3 $<TARGET_FILE:larch3>
      --fixture $<TARGET_FILE:test_app369_owned_query_archive>
      --completed-cli-dir ${CMAKE_CURRENT_SOURCE_DIR}/tests/app370
      --oracle-dir ${CMAKE_CURRENT_SOURCE_DIR}/tests/app369)
  set_tests_properties(app371_owned_compact_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1500)
endif()
