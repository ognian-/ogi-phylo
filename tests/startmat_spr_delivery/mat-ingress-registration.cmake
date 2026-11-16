# Root-only registration proposal; Original authors do not configure or build.
add_executable(mat_ingress_original tests/startmat_spr_delivery/test_mat_ingress_original.cpp)
target_link_libraries(mat_ingress_original PRIVATE ogi_larch3 ogi_phylo ZLIB::ZLIB)
set(_mat_ingress_owned "${CMAKE_CURRENT_BINARY_DIR}/mat-ingress-original-owned" CACHE PATH "Fresh absent directory for MAT ingress Original")
add_test(NAME MatIngressOriginalPrepare COMMAND mat_ingress_original prepare "${_mat_ingress_owned}")
add_test(NAME MatIngressOriginalFresh COMMAND mat_ingress_original fresh "${_mat_ingress_owned}")
set_tests_properties(MatIngressOriginalPrepare PROPERTIES FIXTURES_SETUP mat_ingress_original_owned RUN_SERIAL TRUE TIMEOUT 60)
set_tests_properties(MatIngressOriginalFresh PROPERTIES FIXTURES_REQUIRED mat_ingress_original_owned RUN_SERIAL TRUE TIMEOUT 60)
# No automatic cleanup: Root preserves logical.pb and any failure partials.

target_compile_options(mat_ingress_original PRIVATE -nostdinc++ -fno-exceptions -fno-rtti)
