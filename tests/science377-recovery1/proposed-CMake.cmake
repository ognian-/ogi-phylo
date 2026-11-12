# Inert ORIGINAL recovery1 proposal. Root alone reviews/builds/executes.
# The original Science377 source, target and ELF remain untouched.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science377_recovery_adapter EXCLUDE_FROM_ALL
    /home/ogi-agent/github/ogi-phylo-results/campaign345-larch377.ews_z_vz/science377-recovery1/adapter377r1.cpp)
  target_link_libraries(science377_recovery_adapter PRIVATE ogi_larch3)
endif()
# No default CTest, import, scientific execution or authorization.
