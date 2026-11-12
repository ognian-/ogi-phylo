# Inert ORIGINAL recovery2 proposal. Root alone reviews/builds/executes.
# Original and recovery1 source, targets and ELFs remain untouched.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science377_recovery2_adapter EXCLUDE_FROM_ALL
    /home/ogi-agent/github/ogi-phylo-results/campaign345-larch377.ews_z_vz/science377-recovery2/adapter377r2.cpp)
  target_link_libraries(science377_recovery2_adapter PRIVATE ogi_larch3)
endif()
# No default CTest, import, scientific execution or authorization.
