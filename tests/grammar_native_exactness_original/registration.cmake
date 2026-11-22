find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME GrammarNativeExactness_Original
  COMMAND ${Python3_EXECUTABLE} -B
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/grammar_native_exactness_original/run_exactness.py
    --native-probe $<TARGET_FILE:grammar_native_chart_probe_original>)
set_tests_properties(GrammarNativeExactness_Original PROPERTIES
  TIMEOUT 600 RUN_SERIAL TRUE)
