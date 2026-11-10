# Proposal only. Root reviews and commits originals before registration/build.
# Full-pattern science is explicit-only, absent from ALL and CTest.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  add_executable(science369_adapter EXCLUDE_FROM_ALL
    tests/science369/adapter.cpp)
  target_link_libraries(science369_adapter PRIVATE ogi_larch3)
endif()
