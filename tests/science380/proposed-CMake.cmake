# Inert clean ORIGINAL proposal. Root alone reviews/installs/builds/runs.
# No production CMake modification and no automatic CTest/scientific run.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science380_adapter EXCLUDE_FROM_ALL
    /home/ogi-agent/github/ogi-phylo-results/campaign348-larch380.hdjt91hh/original-Science380-v3/adapter380.cpp)
  target_link_libraries(science380_adapter PRIVATE ogi_larch3)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(science380_adapter PRIVATE -nostdinc++)
  endif()
endif()
