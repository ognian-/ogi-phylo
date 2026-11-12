# Inert ORIGINAL V2 proposal only. Root reviews/installs/commits before compiling.
# Separate target/source preserve the frozen Science376 V1 client and ELF.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science376v2_adapter EXCLUDE_FROM_ALL tests/science376/adapter376v2.cpp)
  target_link_libraries(science376v2_adapter PRIVATE ogi_larch3)
endif()
# No default CTest/scientific execution and no runtime authorization.
