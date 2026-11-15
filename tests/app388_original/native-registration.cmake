# Root installs fixture.hpp and this CPP under tests/app388_original first.
# Unique target name avoids the repository's test_*.cpp target glob.
add_executable(app388_cohort_original
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/app388_original/test_source_cohorts_original.cpp)
target_link_libraries(app388_cohort_original PRIVATE ogi_phylo)
add_test(NAME App388Original_cohort COMMAND app388_cohort_original)
set_tests_properties(App388Original_cohort PROPERTIES TIMEOUT 900 RUN_SERIAL TRUE)
