# Root-owned suggested registration after installing the one new CPP next to
# the two byte-held helpers in tests/startmat_spr_delivery.
add_executable(startmat_spr_ancestor_original
  tests/startmat_spr_delivery/test_optimizer_ancestors_original.cpp)
target_link_libraries(startmat_spr_ancestor_original PRIVATE ogi_phylo)
set(startmat_ancestor_original_dir
  "${CMAKE_CURRENT_BINARY_DIR}/startmat-ancestor-original-owned" CACHE PATH "Fresh dedicated directory for ancestor SPR owned outputs")
file(MAKE_DIRECTORY "${startmat_ancestor_original_dir}")
add_test(NAME StartmatSPR_Original_ancestors
  COMMAND startmat_spr_ancestor_original "${startmat_ancestor_original_dir}")
set_tests_properties(StartmatSPR_Original_ancestors PROPERTIES
  TIMEOUT 180 FIXTURES_SETUP StartmatSPR_Ancestor_owned)
add_test(NAME StartmatSPR_Original_ancestors_fresh
  COMMAND startmat_spr_ancestor_original "${startmat_ancestor_original_dir}" fresh)
set_tests_properties(StartmatSPR_Original_ancestors_fresh PROPERTIES
  TIMEOUT 180 FIXTURES_REQUIRED StartmatSPR_Ancestor_owned)

target_compile_options(startmat_spr_ancestor_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
set_tests_properties(StartmatSPR_Original_ancestors StartmatSPR_Original_ancestors_fresh PROPERTIES RUN_SERIAL TRUE)
