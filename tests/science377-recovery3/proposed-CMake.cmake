# Inert ORIGINAL recovery3 proposal. Root alone reviews/builds/executes.
# All earlier source bodies, targets and ELFs remain untouched.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science377_recovery3_adapter EXCLUDE_FROM_ALL
    /home/ogi-agent/github/ogi-phylo-results/campaign345-larch377.ews_z_vz/science377-recovery3/adapter377r3.cpp)
  target_link_libraries(science377_recovery3_adapter PRIVATE ogi_larch3)
endif()
# No default CTest, import, scientific execution or authorization.
