# Inert Root proposal. Original review, installation and commit precede build.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  add_executable(science371_adapter EXCLUDE_FROM_ALL tests/science371/adapter371.cpp)
  target_link_libraries(science371_adapter PRIVATE ogi_larch3)
endif()
# No production change, default build, science CTest or automatic execution.
