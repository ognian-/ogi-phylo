add_executable(larch3-grammar-endpoint-original-export EXCLUDE_FROM_ALL
  tests/grammar_native_endpoint_original/fixture_export.cpp)
target_link_libraries(larch3-grammar-endpoint-original-export PRIVATE ogi_phylo)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_dependencies(larch3-grammar-endpoint-experiment larch3-grammar-endpoint-original-export)
add_test(NAME GrammarNativeEndpointCallerSmoke_Original
  COMMAND ${Python3_EXECUTABLE} -B
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/grammar_native_endpoint_original/caller_smoke.py
    $<TARGET_FILE:larch3-grammar-endpoint-experiment>
    $<TARGET_FILE:larch3-grammar-endpoint-original-export>)
set_tests_properties(GrammarNativeEndpointCallerSmoke_Original PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
