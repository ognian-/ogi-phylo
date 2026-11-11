# Inert original proposal. Root reviews, installs and commits before compiling.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science375_adapter EXCLUDE_FROM_ALL tests/science375/adapter375.cpp)
  target_link_libraries(science375_adapter PRIVATE ogi_larch3)
endif()
# No CTest/default scientific execution or independent runtime authorization.
