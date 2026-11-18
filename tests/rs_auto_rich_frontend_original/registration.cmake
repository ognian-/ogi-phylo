# Root proposal: install the packet at tests/rs_auto_rich_frontend_original.
add_executable(rs_auto_rich_frontend_original
  tests/rs_auto_rich_frontend_original/test_auto_rich_frontend_original.cpp)
target_include_directories(rs_auto_rich_frontend_original PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_auto_rich_frontend_original)
target_link_libraries(rs_auto_rich_frontend_original PRIVATE ogi_larch3 ogi_phylo)
set(rs_auto_rich_frontend_owned "${CMAKE_CURRENT_BINARY_DIR}/rs-auto-rich-frontend-owned")
file(MAKE_DIRECTORY "${rs_auto_rich_frontend_owned}")
add_test(NAME RSAutoRichFrontend_Original
  COMMAND rs_auto_rich_frontend_original "${rs_auto_rich_frontend_owned}")
add_test(NAME RSAutoRichFrontend_Original_fresh
  COMMAND rs_auto_rich_frontend_original "${rs_auto_rich_frontend_owned}" fresh)
set_tests_properties(RSAutoRichFrontend_Original PROPERTIES
  FIXTURES_SETUP RSAutoRichFrontend_Original_owned TIMEOUT 300 RUN_SERIAL TRUE)
set_tests_properties(RSAutoRichFrontend_Original_fresh PROPERTIES
  FIXTURES_REQUIRED RSAutoRichFrontend_Original_owned TIMEOUT 300 RUN_SERIAL TRUE)
# Requalification/retry must select a NEW existing output directory. Archives
# and receipt writers use exclusive creation. Root preserves prior failures.
