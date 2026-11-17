# Root installs this packet together under tests/optional_domain_original.
add_executable(optional_domain_original
  tests/optional_domain_original/test_optional_domain_original.cpp
  tests/optional_domain_original/app385_enrichment/malloc_fault.cpp)
target_link_libraries(optional_domain_original PRIVATE ogi_phylo)
target_link_options(optional_domain_original PRIVATE -Wl,--wrap=malloc)
set(optional_domain_original_dir
  "${CMAKE_CURRENT_BINARY_DIR}/optional-domain-original-owned")
file(MAKE_DIRECTORY "${optional_domain_original_dir}")
add_test(NAME RS_Original_optional_domain
  COMMAND optional_domain_original "${optional_domain_original_dir}")
set_tests_properties(RS_Original_optional_domain PROPERTIES
  TIMEOUT 180 FIXTURES_SETUP RS_Original_optional_domain_owned)
add_test(NAME RS_Original_optional_domain_fresh
  COMMAND optional_domain_original "${optional_domain_original_dir}" fresh)
set_tests_properties(RS_Original_optional_domain_fresh PROPERTIES
  TIMEOUT 180 FIXTURES_REQUIRED RS_Original_optional_domain_owned)
