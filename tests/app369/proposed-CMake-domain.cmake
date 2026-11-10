# Proposal only. Root reviews and commits originals before registration/build.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  add_executable(test_app369_owned_conditional_query
    tests/app369/test_owned_conditional_query.cpp
    tests/app369/query_fault.cpp)
  target_link_libraries(test_app369_owned_conditional_query PRIVATE ogi_larch3)
  target_link_options(test_app369_owned_conditional_query PRIVATE
    "LINKER:--wrap=malloc"
    "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
  add_test(NAME app369_owned_conditional_query
    COMMAND test_app369_owned_conditional_query)
  add_test(NAME app369_owned_conditional_query_lifetime
    COMMAND test_app369_owned_conditional_query --lifetime)
  add_test(NAME app369_owned_conditional_query_arithmetic
    COMMAND test_app369_owned_conditional_query --arithmetic)
  set_tests_properties(app369_owned_conditional_query
    app369_owned_conditional_query_lifetime
    app369_owned_conditional_query_arithmetic
    PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
endif()
