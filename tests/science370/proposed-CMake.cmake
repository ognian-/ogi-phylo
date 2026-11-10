# Inert proposal only. Root installs/reviews/commits before any build.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  add_executable(science370_adapter EXCLUDE_FROM_ALL tests/science370/adapter370.cpp)
  target_link_libraries(science370_adapter PRIVATE ogi_larch3)
endif()
# No science CTest, default build, automatic execution or reservation.
