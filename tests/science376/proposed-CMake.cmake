# Inert ORIGINAL proposal only. Root reviews/installs/commits before compiling.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science376_adapter EXCLUDE_FROM_ALL tests/science376/adapter376.cpp)
  target_link_libraries(science376_adapter PRIVATE ogi_larch3)
endif()
# No default CTest/scientific execution and no runtime authorization.
