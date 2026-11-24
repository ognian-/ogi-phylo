add_executable(larch3-grammar-literal-original EXCLUDE_FROM_ALL
  tests/grammar_native_literal_original/main.cpp)
target_link_libraries(larch3-grammar-literal-original PRIVATE ogi_phylo)
add_test(NAME GrammarNativeLiteral_Original
  COMMAND $<TARGET_FILE:larch3-grammar-literal-original>)
set_tests_properties(GrammarNativeLiteral_Original PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
