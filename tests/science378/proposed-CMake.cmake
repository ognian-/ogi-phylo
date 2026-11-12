# Inert ORIGINAL proposal only. Root alone reviews/builds/imports/executes.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science378_adapter EXCLUDE_FROM_ALL
    /home/ogi-agent/github/ogi-phylo-results/campaign346-larch378.2_v96lid/original-Science/adapter378.cpp)
  target_link_libraries(science378_adapter PRIVATE ogi_larch3)
endif()
# No default CTest, scientific parameters, time-window grant or execution.
