# Inert proposal for Root after independent clean review and local test commit.
add_executable(app389_rs_slice_original
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/app389_rs_slice_original/test_rs_slice_original.cpp)
target_link_libraries(app389_rs_slice_original PRIVATE ogi_phylo)
add_test(NAME App389Original_rs_slice COMMAND app389_rs_slice_original)
set_tests_properties(App389Original_rs_slice PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
