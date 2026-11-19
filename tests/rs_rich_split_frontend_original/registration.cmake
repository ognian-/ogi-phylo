# Root proposal only. Install the eight .cpp/.hpp payload files preserving closed/.
add_executable(rs_rich_split_frontend_original
  tests/rs_rich_split_frontend_original/test_rich_split_frontend_original.cpp)
target_include_directories(rs_rich_split_frontend_original PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_rich_split_frontend_original)
target_link_libraries(rs_rich_split_frontend_original PRIVATE ogi_larch3 ogi_phylo)
set(rs_rich_split_frontend_owned "${CMAKE_CURRENT_BINARY_DIR}/rs-rich-split-frontend-owned")
file(MAKE_DIRECTORY "${rs_rich_split_frontend_owned}")
add_test(NAME RSRichSplitFrontend_Original
  COMMAND rs_rich_split_frontend_original "${rs_rich_split_frontend_owned}")
set_tests_properties(RSRichSplitFrontend_Original PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE)
# Archives are exclusive; every retry/requalification requires a NEW directory.
