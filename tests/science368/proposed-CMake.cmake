# Proposal only: Root reviews/commits originals before registration/build.
# Scientific acquisition is deliberately absent from CTest and ALL targets.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  add_executable(science368_adapter EXCLUDE_FROM_ALL
    tests/science368/acquire368.cpp)
  target_link_libraries(science368_adapter PRIVATE ogi_larch3)
  # Root explicitly builds science368_adapter after native jobs drain.
  # No configure/build/native/checker run is authorized by this fragment.
endif()
