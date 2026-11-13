# V5 is an observer-only revision. No new native target or build is needed.
# The unchanged v4 native target description below is inherited only; do not
# configure/build/install it as part of preserved-run revalidation.
# Optional inert v4 candidate. Never relinks or replaces the running v3 target/ELF.
# Inert clean ORIGINAL proposal. Root alone reviews/installs/builds/runs.
# No production CMake modification and no automatic CTest/scientific run.
if(OGI_PHYLO_BUILD_LARCH3)
  add_executable(science380_adapter_v4 EXCLUDE_FROM_ALL
    /home/ogi-agent/github/ogi-phylo-results/campaign348-larch380.hdjt91hh/original-Science380-v4/adapter380.cpp)
  target_link_libraries(science380_adapter_v4 PRIVATE ogi_larch3)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(science380_adapter_v4 PRIVATE -nostdinc++)
  endif()
endif()
