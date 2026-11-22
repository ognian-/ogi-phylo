add_executable(grammar_native_preflight_fixture_export_original EXCLUDE_FROM_ALL
  tests/grammar_native_preflight_original/fixture_export.cpp)
target_link_libraries(grammar_native_preflight_fixture_export_original PRIVATE ogi_phylo)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_dependencies(larch3-grammar-reuse-experiment grammar_native_preflight_fixture_export_original grammar_native_reuse_fixture_export_original)
add_test(NAME GrammarNativePreflightCallerSmoke_Original
  COMMAND ${Python3_EXECUTABLE} -B
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/grammar_native_preflight_original/caller_smoke.py
    --caller $<TARGET_FILE:larch3-grammar-reuse-experiment>
    --exporter $<TARGET_FILE:grammar_native_preflight_fixture_export_original>
    --rich-exporter $<TARGET_FILE:grammar_native_reuse_fixture_export_original>
    --timeout-seconds 60)
set_tests_properties(GrammarNativePreflightCallerSmoke_Original PROPERTIES TIMEOUT 570 RUN_SERIAL TRUE)
