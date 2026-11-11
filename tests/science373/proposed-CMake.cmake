# Inert original proposal. Root installs/commits before its build grant.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science373_adapter EXCLUDE_FROM_ALL tests/science373/adapter373.cpp)
  target_link_libraries(science373_adapter PRIVATE ogi_larch3)
endif()
# No CTest/default science execution. A separate exclusive Root grant is required.
