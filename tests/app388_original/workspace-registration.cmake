# Root installs into tests/app388_original and includes after public targets.
add_executable(app388_publication_original
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/app388_original/test_publication_original.cpp)
target_link_libraries(app388_publication_original PRIVATE ogi_larch3 ogi_phylo)
set(APP388_ORIGINAL_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/App388-original-owned"
  CACHE PATH "Fresh dedicated directory for independent App388 owned outputs")
file(MAKE_DIRECTORY "${APP388_ORIGINAL_OUTPUT_DIR}")
add_test(NAME App388Original_publication
  COMMAND app388_publication_original "${APP388_ORIGINAL_OUTPUT_DIR}")
add_test(NAME App388Original_publication_fresh
  COMMAND app388_publication_original "${APP388_ORIGINAL_OUTPUT_DIR}" fresh)
set_tests_properties(App388Original_publication PROPERTIES
  TIMEOUT 900 RUN_SERIAL TRUE FIXTURES_SETUP App388_owned)
set_tests_properties(App388Original_publication_fresh PROPERTIES
  TIMEOUT 300 RUN_SERIAL TRUE FIXTURES_REQUIRED App388_owned)
