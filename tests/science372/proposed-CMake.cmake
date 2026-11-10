# Inert source-only proposal. Root reviews/installs/commits before configuration.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science372_adapter EXCLUDE_FROM_ALL tests/science372/adapter372.cpp)
  target_link_libraries(science372_adapter PRIVATE ogi_larch3)
endif()
# No CTest/default science execution. Root owns a later explicit reservation.
