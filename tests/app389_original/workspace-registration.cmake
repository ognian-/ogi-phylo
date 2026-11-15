# Root installs the shared d93 fixture and this CPP into tests/app389_original.
add_executable(app389_numeric_checkpoint_original
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/app389_original/test_numeric_checkpoint_original.cpp)
target_link_libraries(app389_numeric_checkpoint_original PRIVATE ogi_larch3 ogi_phylo)
set(APP389_ORIGINAL_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/App389-original-owned"
  CACHE PATH "Fresh dedicated directory for independent App389 owned outputs")
file(MAKE_DIRECTORY "${APP389_ORIGINAL_OUTPUT_DIR}")
add_test(NAME App389Original_checkpoint
  COMMAND app389_numeric_checkpoint_original "${APP389_ORIGINAL_OUTPUT_DIR}")
add_test(NAME App389Original_checkpoint_fresh
  COMMAND app389_numeric_checkpoint_original "${APP389_ORIGINAL_OUTPUT_DIR}" fresh)
set_tests_properties(App389Original_checkpoint PROPERTIES
  TIMEOUT 900 RUN_SERIAL TRUE FIXTURES_SETUP App389_owned)
set_tests_properties(App389Original_checkpoint_fresh PROPERTIES
  TIMEOUT 300 RUN_SERIAL TRUE FIXTURES_REQUIRED App389_owned)
