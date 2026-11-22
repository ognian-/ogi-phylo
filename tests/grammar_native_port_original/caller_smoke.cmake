find_package(Python3 REQUIRED COMPONENTS Interpreter)
# BUILD_TESTING registration: focused caller builds also supply smoke inputs.
add_dependencies(larch3-grammar-experiment grammar_native_fixture_export_original)
add_test(NAME GrammarNativeCallerSmoke_Original
  COMMAND ${Python3_EXECUTABLE} -B
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/grammar_native_port_original/caller_smoke.py
    --caller $<TARGET_FILE:larch3-grammar-experiment>
    --exporter $<TARGET_FILE:grammar_native_fixture_export_original>
    --timeout-seconds 60)
set_tests_properties(GrammarNativeCallerSmoke_Original PROPERTIES
  TIMEOUT 210 RUN_SERIAL TRUE)
