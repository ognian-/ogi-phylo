# Proposal only: Root integrates after independent Original review.
add_executable(rs_induced_original tests/rs_induced_original/induced_original.cpp)
target_link_libraries(rs_induced_original PRIVATE ogi_phylo)
add_test(NAME RS_Original_induced_kernel COMMAND rs_induced_original)
set_tests_properties(RS_Original_induced_kernel PROPERTIES RUN_SERIAL TRUE)
