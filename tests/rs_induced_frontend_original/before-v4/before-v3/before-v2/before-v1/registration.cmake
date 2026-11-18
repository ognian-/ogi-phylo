# Root installs the complete packet at tests/rs_induced_frontend_original.
# No author configure/build/run or Source/CMake mutation.
add_executable(rs_induced_frontend_original
  tests/rs_induced_frontend_original/test_rs_induced_frontend_original.cpp)
target_link_libraries(rs_induced_frontend_original PRIVATE ogi_larch3 ogi_phylo)
set(rs_induced_frontend_original_dir
  "${CMAKE_CURRENT_BINARY_DIR}/rs-induced-frontend-original-owned")
file(MAKE_DIRECTORY "${rs_induced_frontend_original_dir}")
add_test(NAME RSInducedFrontend_Original
  COMMAND rs_induced_frontend_original "${rs_induced_frontend_original_dir}")
set_tests_properties(RSInducedFrontend_Original PROPERTIES
  TIMEOUT 300 RUN_SERIAL TRUE FIXTURES_SETUP RSInducedFrontend_Original_owned)
add_test(NAME RSInducedFrontend_Original_fresh
  COMMAND rs_induced_frontend_original "${rs_induced_frontend_original_dir}" fresh)
set_tests_properties(RSInducedFrontend_Original_fresh PROPERTIES
  TIMEOUT 300 RUN_SERIAL TRUE FIXTURES_REQUIRED RSInducedFrontend_Original_owned)
