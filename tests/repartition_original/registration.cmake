# Root installs this complete packet under tests/repartition_original.
add_executable(repartition_original
  tests/repartition_original/test_repartition_original.cpp
  tests/repartition_original/app385_enrichment/malloc_fault.cpp)
target_link_libraries(repartition_original PRIVATE ogi_phylo)
target_link_options(repartition_original PRIVATE -Wl,--wrap=malloc)
set(repartition_original_dir "${CMAKE_CURRENT_BINARY_DIR}/repartition-original-owned")
file(MAKE_DIRECTORY "${repartition_original_dir}")
add_test(NAME RS_Original_repartition
  COMMAND repartition_original "${repartition_original_dir}")
set_tests_properties(RS_Original_repartition PROPERTIES
  TIMEOUT 180 FIXTURES_SETUP RS_Original_repartition_owned)
add_test(NAME RS_Original_repartition_fresh
  COMMAND repartition_original "${repartition_original_dir}" fresh)
set_tests_properties(RS_Original_repartition_fresh PROPERTIES
  TIMEOUT 180 FIXTURES_REQUIRED RS_Original_repartition_owned)
