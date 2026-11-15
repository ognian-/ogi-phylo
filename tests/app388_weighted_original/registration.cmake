# Inert proposal: Root installs only after independent clean peer review.
# Requires the separately frozen tests/app388_original/fixture.hpp.
add_executable(app388_weighted_original
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/app388_weighted_original/test_weighted_original.cpp)
target_link_libraries(app388_weighted_original PRIVATE ogi_larch3 ogi_phylo)
add_test(NAME App388Original_weighted COMMAND app388_weighted_original)
set_tests_properties(App388Original_weighted PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
