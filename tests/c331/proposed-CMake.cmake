# Root-reviewed installation proposal: copy the five C++/hpp originals into
# tests/c331, then include this inside BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3.
foreach(case scan evaluation fitch refusals)
  set(target "test_larch3_owner_bank_${case}")
  add_executable(${target} "${CMAKE_CURRENT_SOURCE_DIR}/tests/c331/${target}.cpp")
  target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries(${target} PRIVATE ogi_larch3 Threads::Threads)
  add_test(NAME ${target} COMMAND ${target})
  set_tests_properties(${target} PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)
endforeach()
target_link_options(test_larch3_owner_bank_refusals PRIVATE
  "LINKER:--wrap=malloc" "LINKER:--wrap=free")
