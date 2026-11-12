# Inert ORIGINAL V3 proposal only. Root reviews/installs/commits before compiling.
# Separate target/source preserve the frozen Science376 V1/V2 clients and ELFs.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science376v3_adapter EXCLUDE_FROM_ALL tests/science376/adapter376v3.cpp)
  target_link_libraries(science376v3_adapter PRIVATE ogi_larch3)
endif()
# No default CTest/scientific execution and no runtime authorization.
