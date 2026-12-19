# Additional private controls for the in-tree research build.
target_compile_definitions(larch3_runtime PUBLIC LARCH3_RESEARCH_CONTROLS=1)
target_sources(larch3_runtime PRIVATE
  src/larch3_certificate_portfolio.cpp
  src/larch3_certificate_join.cpp
  src/topology_certify_projections.cpp
  src/topology_certify_restart.cpp
  src/topology_certify_target.cpp
  src/topology_certify_archive.cpp
  src/topology_certify_diversity.cpp
  src/topology_certify_attribution.cpp
  src/topology_certify_history.cpp
  src/topology_certify_rotate.cpp
)
if(BUILD_TESTING)
  add_executable(test_production_attribution tests/topology_certify/production_attribution.cpp)
  target_link_libraries(test_production_attribution PRIVATE larch3_runtime)
  add_test(NAME Production_kernel_attribution COMMAND test_production_attribution)
  foreach(proof IN ITEMS join history rotate)
    add_executable(test_topology_certify_${proof} tests/topology_certify/${proof}.cpp)
    target_link_libraries(test_topology_certify_${proof} PRIVATE larch3_runtime)
    add_test(NAME TopologyCertify_${proof} COMMAND test_topology_certify_${proof}
      "${CMAKE_CURRENT_BINARY_DIR}/${proof}-test.bin")
  endforeach()
  foreach(component IN ITEMS autonomous branch portfolio)
    add_test(NAME Production_${component} COMMAND "${CMAKE_COMMAND}"
      "-DLARCH3=$<TARGET_FILE:larch3>"
      "-DLARCH3_RESEARCH_CONTROLS=${LARCH3_RESEARCH_CONTROLS}"
      "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/production-${component}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_certify/production_${component}.cmake")
    set_tests_properties(Production_${component} PROPERTIES TIMEOUT 120)
  endforeach()
endif()
