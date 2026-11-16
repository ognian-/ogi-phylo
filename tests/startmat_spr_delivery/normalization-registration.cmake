# Suggested Root-owned fragment; install the one new CPP beside held helpers.
add_executable(startmat_spr_normalization_original
  tests/startmat_spr_delivery/test_optimizer_normalization_original.cpp)
target_link_libraries(startmat_spr_normalization_original PRIVATE ogi_phylo)
set(startmat_normalization_original_dir
  "${CMAKE_CURRENT_BINARY_DIR}/startmat-normalization-original-owned" CACHE PATH "Fresh dedicated directory for normalized SPR owned outputs")
file(MAKE_DIRECTORY "${startmat_normalization_original_dir}")
add_test(NAME StartmatSPR_Original_normalization
  COMMAND startmat_spr_normalization_original "${startmat_normalization_original_dir}")
set_tests_properties(StartmatSPR_Original_normalization PROPERTIES
  TIMEOUT 180 FIXTURES_SETUP StartmatSPR_Normalization_owned)
add_test(NAME StartmatSPR_Original_normalization_fresh
  COMMAND startmat_spr_normalization_original "${startmat_normalization_original_dir}" fresh)
set_tests_properties(StartmatSPR_Original_normalization_fresh PROPERTIES
  TIMEOUT 180 FIXTURES_REQUIRED StartmatSPR_Normalization_owned)

target_compile_options(startmat_spr_normalization_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
set_tests_properties(StartmatSPR_Original_normalization StartmatSPR_Original_normalization_fresh PROPERTIES RUN_SERIAL TRUE)
