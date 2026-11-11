# Inert original proposal. Root installs and commits before compiling.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science374_adapter EXCLUDE_FROM_ALL tests/science374/adapter374.cpp)
  target_link_libraries(science374_adapter PRIVATE ogi_larch3)
endif()
# No CTest or default scientific execution.
