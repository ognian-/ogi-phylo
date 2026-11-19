# Proposal only; Root integrates after independent Original review/Source gate.
add_executable(rs_rich_split_payload4_original tests/rs_rich_split_payload4_original/payload4_compat.cpp)
target_link_libraries(rs_rich_split_payload4_original PRIVATE ogi_phylo)
set(OGI_RS_RICH_SPLIT_PAYLOAD4_COHORT "" CACHE PATH "Explicit actual entry-a002 payload4 Original cohort")
if(OGI_RS_RICH_SPLIT_PAYLOAD4_COHORT)
  add_test(NAME RS_Original_rich_split_payload4 COMMAND rs_rich_split_payload4_original "${OGI_RS_RICH_SPLIT_PAYLOAD4_COHORT}")
  set_tests_properties(RS_Original_rich_split_payload4 PROPERTIES RUN_SERIAL TRUE)
endif()
