# Inert ORIGINAL proposal only. Root reviews/installs/commits before compiling.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science377_adapter EXCLUDE_FROM_ALL
    /home/ogi-agent/github/ogi-phylo-results/campaign345-larch377.ews_z_vz/science377-original/adapter377.cpp)
  target_link_libraries(science377_adapter PRIVATE ogi_larch3)
endif()
# No default CTest, execution, import or scientific authorization.
