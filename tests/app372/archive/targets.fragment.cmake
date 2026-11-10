# INERT until Root explicitly includes this file after the original-source gate.
# No producer/private directory is an include dependency.
set(app372_original_archive_dir "${CMAKE_CURRENT_LIST_DIR}")
foreach(app372_archive_case IN ITEMS local_batch local_epoch)
  set(app372_archive_target "test_original_App372_${app372_archive_case}_archive")
  add_executable("${app372_archive_target}"
    "${app372_original_archive_dir}/test_rs_${app372_archive_case}_archive.cpp")
  target_include_directories("${app372_archive_target}" PRIVATE
    "${app372_original_archive_dir}" "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries("${app372_archive_target}" PRIVATE ogi_phylo)
  target_compile_options("${app372_archive_target}" PRIVATE -Wall -Wextra -Wpedantic)
  set(app372_archive_artifacts "${CMAKE_CURRENT_BINARY_DIR}/original-App372-${app372_archive_case}-archive")
  file(MAKE_DIRECTORY "${app372_archive_artifacts}")
  add_test(NAME "${app372_archive_target}"
    COMMAND "${app372_archive_target}" "${app372_archive_artifacts}")
  set_tests_properties("${app372_archive_target}" PROPERTIES TIMEOUT 180)
endforeach()
