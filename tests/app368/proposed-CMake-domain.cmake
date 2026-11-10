# Proposal only: Root reviews and locally commits originals before registration.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  foreach(app368_domain_case IN ITEMS values acquisition)
    add_executable(test_app368_local_domain_${app368_domain_case}
      tests/app368/test_local_domain_${app368_domain_case}.cpp)
    target_include_directories(test_app368_local_domain_${app368_domain_case}
      PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests/app368")
    target_link_libraries(test_app368_local_domain_${app368_domain_case} PRIVATE ogi_larch3)
    add_test(NAME app368_local_domain_${app368_domain_case}
      COMMAND test_app368_local_domain_${app368_domain_case})
    set_tests_properties(app368_local_domain_${app368_domain_case}
      PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
  endforeach()
  target_include_directories(test_app368_local_domain_values PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_options(test_app368_local_domain_acquisition PRIVATE
    "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
endif()
