# Root installs this packet under tests/rs_nested_original; no author W changes.
add_executable(rs_nested_original tests/rs_nested_original/test_nested_original.cpp)
target_link_libraries(rs_nested_original PRIVATE ogi_phylo)
set(rs_nested_original_dir "${CMAKE_CURRENT_BINARY_DIR}/rs-nested-original-owned")
file(MAKE_DIRECTORY "${rs_nested_original_dir}")
add_test(NAME RS_Original_nested_retirement
  COMMAND rs_nested_original "${rs_nested_original_dir}")
set_tests_properties(RS_Original_nested_retirement PROPERTIES
  TIMEOUT 180 FIXTURES_SETUP RS_Original_nested_retirement_owned)
add_test(NAME RS_Original_nested_retirement_fresh
  COMMAND rs_nested_original "${rs_nested_original_dir}" fresh)
set_tests_properties(RS_Original_nested_retirement_fresh PROPERTIES
  TIMEOUT 180 FIXTURES_REQUIRED RS_Original_nested_retirement_owned)
