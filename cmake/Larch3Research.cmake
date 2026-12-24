# Additional private controls for the in-tree research build.
if(NOT TARGET larch3_runtime)
  # With ExternalProject the inner build owns the runtime and tests.
  return()
endif()
target_compile_definitions(larch3_runtime PUBLIC LARCH3_RESEARCH_CONTROLS=1)
if(NOT TARGET ogi::natural)
  message(FATAL_ERROR "The topology research commands require libogi with OGI_BUILD_NATURAL=ON")
endif()
get_target_property(natural_profile ogi::natural OGI_NATURAL_SANITIZER_EFFECTIVE)
if(NOT natural_profile STREQUAL LARCH3_SANITIZER)
  message(FATAL_ERROR "libogi natural sanitizer profile must match LARCH3_SANITIZER")
endif()
target_link_libraries(larch3_runtime PRIVATE ogi::natural)
target_sources(larch3_runtime PRIVATE
  src/topology_family_cli.cpp
  src/topology_family_tight_ranges.cpp
  src/topology_family_partitions.cpp
  src/topology_family_pressure.cpp
  src/larch3_retain_splits.cpp
  src/topology_family_compile.cpp
  src/topology_family_invariant.cpp
  src/topology_family_factor.cpp
  src/topology_family_verify_direct.cpp
  src/topology_family_grammar_check.cpp
  src/topology_family_grammar_cli.cpp
  src/topology_family_target.cpp
  src/topology_family_pairs.cpp
  src/topology_family_clauses.cpp
  src/topology_family_profiles.cpp
  src/topology_family_frontier.cpp
  src/topology_family_projection.cpp
  src/topology_family_adaptive.cpp
  src/topology_family_seed.cpp
  src/topology_family_questions.cpp
  src/topology_family_extension.cpp
  src/topology_family_consensus.cpp
  src/topology_family_propagation.cpp
  src/topology_family_inherit.cpp
  src/topology_family_boxes.cpp
  src/topology_family_disjoint.cpp
  src/topology_family_terminals.cpp
  src/topology_family_local.cpp
  src/topology_family_incoming.cpp
  src/topology_family_response.cpp
  src/topology_family_junction.cpp
  src/topology_family_regions.cpp
  src/topology_family_events.cpp
  src/topology_family_cross.cpp
  src/topology_family_nested.cpp
  src/topology_family_overlaps.cpp
  src/topology_family_marked.cpp
  src/topology_family_interfaces.cpp
  src/topology_family_lift.cpp
  src/topology_family_blocks.cpp
  src/topology_family_sweep.cpp
  src/topology_family_exchange.cpp
  src/topology_family_expansion.cpp
  src/topology_family_rectangles.cpp
  src/topology_family_transfer.cpp
  src/topology_family_moments.cpp
  src/topology_family_stars.cpp
  src/topology_family_grammar_query.cpp
  src/topology_family_project.cpp
  src/topology_family_repack.cpp
  src/topology_family_residual.cpp
  src/topology_family_covers.cpp
  src/topology_family_multiset.cpp
  src/topology_family_tight.cpp
  src/topology_family_branch.cpp
  src/topology_family_quota.cpp
  src/topology_family_slack.cpp
  src/topology_family_steer.cpp
  src/topology_family_math.cpp
  src/topology_family_dual.cpp
  src/topology_family_priority.cpp
  src/topology_family_plan.cpp
  src/topology_family_planner.cpp
  src/topology_family_proof.cpp
  src/topology_family_queries.cpp
  src/topology_family_query.cpp
  src/topology_family_refinements.cpp
  src/topology_family_sample.cpp
  src/topology_family_symbolic.cpp
  src/topology_family_upper.cpp
  src/topology_family_force.cpp
  src/topology_family_chart.cpp
  src/topology_family_decompose.cpp
  src/topology_family_replay.cpp
  src/topology_family_input.cpp
  src/topology_family_count.cpp
  src/topology_family_contexts.cpp
  src/topology_family_numbers.cpp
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
  add_test(NAME TopologyFamily_roundtrip COMMAND "${CMAKE_COMMAND}"
    "-DLARCH3=$<TARGET_FILE:larch3>"
    "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/topology-family"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_family/native.cmake")
  set_tests_properties(TopologyFamily_roundtrip PROPERTIES TIMEOUT 60)
  find_program(LARCH3_TEST_PYTHON NAMES python3)
  if(LARCH3_TEST_PYTHON)
    add_test(NAME TopologyFamily_retention COMMAND "${LARCH3_TEST_PYTHON}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_family/t19_native.py" --quick "$<TARGET_FILE:larch3>")
    add_test(NAME TopologyFamily_coherence COMMAND "${LARCH3_TEST_PYTHON}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_family/a20_guards.py")
    add_test(NAME TopologyFamily_shared_options COMMAND "${LARCH3_TEST_PYTHON}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_family/a21_guards.py")
    add_test(NAME TopologyFamily_cover_intersection COMMAND "${LARCH3_TEST_PYTHON}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_family/a22_guards.py")
    add_test(NAME TopologyFamily_signed_prefixes COMMAND "${LARCH3_TEST_PYTHON}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/topology_family/a23_guards.py")
  endif()
  add_executable(test_topology_family_responses tests/topology_family/responses.cpp)
  target_link_libraries(test_topology_family_responses PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_responses COMMAND test_topology_family_responses)
  add_executable(test_topology_family_decompose tests/topology_family/s31_decompose.cpp)
  target_link_libraries(test_topology_family_decompose PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_decompose COMMAND test_topology_family_decompose)
  foreach(arm IN ITEMS events regions)
    add_executable(test_topology_family_${arm} tests/topology_family/a14_${arm}.cpp)
    target_link_libraries(test_topology_family_${arm} PRIVATE larch3_runtime)
    add_test(NAME TopologyFamily_${arm} COMMAND test_topology_family_${arm})
  endforeach()
  add_executable(test_topology_family_overlaps tests/topology_family/a15_events.cpp)
  target_link_libraries(test_topology_family_overlaps PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_overlaps COMMAND test_topology_family_overlaps)
  add_executable(test_topology_family_exact_marks tests/topology_family/a16_marked.cpp)
  target_link_libraries(test_topology_family_exact_marks PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_exact_marks COMMAND test_topology_family_exact_marks)
  add_executable(test_topology_family_stems tests/topology_family/a16_stems.cpp)
  target_link_libraries(test_topology_family_stems PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_stems COMMAND test_topology_family_stems)
  add_executable(test_topology_family_capacity tests/topology_family/a17_marked.cpp)
  target_link_libraries(test_topology_family_capacity PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_capacity COMMAND test_topology_family_capacity)
  add_executable(test_topology_family_mixed tests/topology_family/a18_marked.cpp)
  target_link_libraries(test_topology_family_mixed PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_mixed COMMAND test_topology_family_mixed)
  add_executable(test_topology_family_winning tests/topology_family/a19_marked.cpp)
  target_link_libraries(test_topology_family_winning PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_winning COMMAND test_topology_family_winning)
  add_executable(test_topology_family_fourth tests/topology_family/a20_marked.cpp)
  target_link_libraries(test_topology_family_fourth PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_fourth COMMAND test_topology_family_fourth)
  add_executable(test_topology_family_joint_scores tests/topology_family/a22_d2.cpp)
  target_link_libraries(test_topology_family_joint_scores PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_joint_scores COMMAND test_topology_family_joint_scores)
  add_executable(test_topology_family_joint_prices tests/topology_family/a23_d2.cpp)
  target_link_libraries(test_topology_family_joint_prices PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_joint_prices COMMAND test_topology_family_joint_prices)
  add_executable(test_topology_family_joint_chain tests/topology_family/a24_d2.cpp)
  target_link_libraries(test_topology_family_joint_chain PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_joint_chain COMMAND test_topology_family_joint_chain)
  add_executable(test_topology_family_packets tests/topology_family/b25_packet.cpp)
  target_link_libraries(test_topology_family_packets PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_packets COMMAND test_topology_family_packets)
  add_executable(test_topology_family_stem_conditions tests/topology_family/a17_stems.cpp)
  target_link_libraries(test_topology_family_stem_conditions PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_stem_conditions COMMAND test_topology_family_stem_conditions)
  add_executable(test_topology_family_lazy tests/topology_family/a19_probes.cpp)
  target_link_libraries(test_topology_family_lazy PRIVATE larch3_runtime)
  add_test(NAME TopologyFamily_lazy COMMAND test_topology_family_lazy)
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
