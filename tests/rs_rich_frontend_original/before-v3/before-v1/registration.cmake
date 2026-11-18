# Root installs this complete packet at tests/rs_rich_frontend_original.
# Keep the four closed dependency files in their recorded relative directories.
add_executable(rs_rich_frontend_original
  tests/rs_rich_frontend_original/test_rs_rich_frontend_original.cpp)
target_include_directories(rs_rich_frontend_original PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_rich_frontend_original)
target_link_libraries(rs_rich_frontend_original PRIVATE ogi_larch3 ogi_phylo)
set(rs_rich_frontend_owned "${CMAKE_CURRENT_BINARY_DIR}/rs-rich-frontend-owned")
file(MAKE_DIRECTORY "${rs_rich_frontend_owned}")
add_test(NAME RSRichFrontend_Original
  COMMAND rs_rich_frontend_original "${rs_rich_frontend_owned}")
add_test(NAME RSRichFrontend_Original_fresh
  COMMAND rs_rich_frontend_original "${rs_rich_frontend_owned}" fresh)
set_tests_properties(RSRichFrontend_Original PROPERTIES
  FIXTURES_SETUP RSRichFrontend_Original_owned TIMEOUT 300 RUN_SERIAL TRUE)
set_tests_properties(RSRichFrontend_Original_fresh PROPERTIES
  FIXTURES_REQUIRED RSRichFrontend_Original_owned TIMEOUT 300 RUN_SERIAL TRUE)
# Every qualification/retry needs a NEW output directory. Archives/history use
# exclusive creation; preserve failures before selecting a fresh output path.
