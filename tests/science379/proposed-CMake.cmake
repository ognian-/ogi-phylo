# Inert ORIGINAL App379 proposal. Root alone reviews/builds/imports/executes.
# New target only; no old FIRST target or frozen legacy ELF is relinked.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science379_adapter EXCLUDE_FROM_ALL
    /home/ogi-agent/github/ogi-phylo-results/campaign347-larch379.0zdawkpp/original-Science379/adapter379.cpp)
  target_link_libraries(science379_adapter PRIVATE ogi_larch3)
endif()
# No default CTest, scientific parameters, time-window grant or execution.
