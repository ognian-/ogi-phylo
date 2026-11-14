# INERT proposal. Root alone uses the existing build tree/global<=4 budget.
# No canonical file or new build tree is created by this packet.
if(NOT TARGET science383_adapter)
  add_executable(science383_adapter EXCLUDE_FROM_ALL
    /home/ogi-agent/github/ogi-phylo-results/campaign351-larch383.jxl6kwhk/original-Science383/adapter383.cpp)
  target_link_libraries(science383_adapter PRIVATE ogi_larch3)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(science383_adapter PRIVATE -nostdinc++)
  endif()
endif()
