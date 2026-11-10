# INERT original-only proposal. Root binds these to existing public targets/paths.
# U340_ORIGINAL_DIR: this frozen original-U directory or reviewed installed copy.
# U340_LIBOGI_INCLUDE: libogi/common/include
# U340_APP_TEST_INCLUDE: ogi-phylo/tests (six completed fixture headers)
# U340_MEMORY_TARGET: existing ogi::memory
# U340_APP_LIBRARY: existing ogi_phylo
add_executable(test_u340_sort_control "${U340_ORIGINAL_DIR}/test_u340_sort_control.cpp")
target_link_libraries(test_u340_sort_control PRIVATE ${U340_MEMORY_TARGET})
target_link_options(test_u340_sort_control PRIVATE
  -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=free)

# Intentionally no target_link_libraries: legacy four-argument linkage control.
add_executable(test_u340_sort_header_only "${U340_ORIGINAL_DIR}/test_u340_sort_header_only.cpp")
target_include_directories(test_u340_sort_header_only PRIVATE "${U340_LIBOGI_INCLUDE}")

add_executable(test_u340_sort_consumers "${U340_ORIGINAL_DIR}/test_u340_sort_consumers.cpp")
target_include_directories(test_u340_sort_consumers PRIVATE "${U340_APP_TEST_INCLUDE}")
target_link_libraries(test_u340_sort_consumers PRIVATE ${U340_APP_LIBRARY})
target_link_options(test_u340_sort_consumers PRIVATE -Wl,--wrap=malloc)

add_test(NAME u340_sort_control COMMAND test_u340_sort_control)
add_test(NAME u340_sort_header_only COMMAND test_u340_sort_header_only)
add_test(NAME u340_sort_consumers COMMAND test_u340_sort_consumers)
set_tests_properties(u340_sort_control PROPERTIES RUN_SERIAL TRUE TIMEOUT 180)
set_tests_properties(u340_sort_header_only PROPERTIES RUN_SERIAL TRUE TIMEOUT 30)
set_tests_properties(u340_sort_consumers PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
# Root applies its actual Release/ASan/nonrecovering-UBSan flags and budget.
# No compiler/configure/test commands have been executed by this author.
