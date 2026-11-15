# Root installs the three Original bodies under tests/ at the paths recorded
# in freeze.json, then includes this fragment. No author configure/build/run.
# Distinct target names deliberately avoid the repository's test_*.cpp glob.
add_executable(app387_native_original
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_rs_local_parts_original.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/app385_enrichment/malloc_fault.cpp)
target_link_libraries(app387_native_original PRIVATE ogi_phylo)
target_link_options(app387_native_original PRIVATE -Wl,--wrap=malloc)
add_executable(app387_workspace_original
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_larch3_rs_local_parts_original.cpp)
target_link_libraries(app387_workspace_original PRIVATE ogi_larch3 ogi_phylo)
set(APP387_ORIGINAL_NATIVE_DIR "${CMAKE_CURRENT_BINARY_DIR}/App387-original-native")
set(APP387_ORIGINAL_WORKSPACE_DIR "${CMAKE_CURRENT_BINARY_DIR}/App387-original-workspace")
file(MAKE_DIRECTORY "${APP387_ORIGINAL_NATIVE_DIR}" "${APP387_ORIGINAL_WORKSPACE_DIR}")
add_test(NAME App387Original_native
  COMMAND app387_native_original "${APP387_ORIGINAL_NATIVE_DIR}")
add_test(NAME App387Original_native_fresh
  COMMAND app387_native_original "${APP387_ORIGINAL_NATIVE_DIR}" fresh)
add_test(NAME App387Original_workspace
  COMMAND app387_workspace_original "${APP387_ORIGINAL_WORKSPACE_DIR}")
add_test(NAME App387Original_workspace_fresh
  COMMAND app387_workspace_original "${APP387_ORIGINAL_WORKSPACE_DIR}" fresh)
set_tests_properties(App387Original_native App387Original_workspace
  PROPERTIES TIMEOUT 900 RUN_SERIAL TRUE)
set_tests_properties(App387Original_native_fresh App387Original_workspace_fresh
  PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE)
set_tests_properties(App387Original_native PROPERTIES FIXTURES_SETUP App387_native_saved)
set_tests_properties(App387Original_native_fresh PROPERTIES FIXTURES_REQUIRED App387_native_saved)
set_tests_properties(App387Original_workspace PROPERTIES FIXTURES_SETUP App387_workspace_saved)
set_tests_properties(App387Original_workspace_fresh PROPERTIES FIXTURES_REQUIRED App387_workspace_saved)
