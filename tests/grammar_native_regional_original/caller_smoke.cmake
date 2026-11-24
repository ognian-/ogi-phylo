add_executable(larch3-grammar-regional-original-export EXCLUDE_FROM_ALL
  tests/grammar_native_regional_original/fixture_export.cpp)
target_link_libraries(larch3-grammar-regional-original-export PRIVATE ogi_phylo)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_dependencies(larch3-grammar-regional-experiment larch3-grammar-regional-original-export)
add_test(NAME GrammarNativeRegionalCallerSmoke_Original
  COMMAND ${Python3_EXECUTABLE} -B
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/grammar_native_regional_original/caller_smoke.py
    $<TARGET_FILE:larch3-grammar-regional-experiment>
    $<TARGET_FILE:larch3-grammar-regional-original-export>)
set_tests_properties(GrammarNativeRegionalCallerSmoke_Original PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
