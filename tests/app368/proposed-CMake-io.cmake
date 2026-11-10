# Proposed only. Root reviews and locally commits all independent originals
# before installing registration/configuring/building/running this fragment.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  add_executable(test_app368_local_domain_archive
    tests/app368/test_local_domain_archive.cpp
    tests/app368/io_fault.cpp)
  target_include_directories(test_app368_local_domain_archive PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/app368"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries(test_app368_local_domain_archive PRIVATE ogi_larch3)
  target_link_options(test_app368_local_domain_archive PRIVATE
    "LINKER:--wrap=malloc" "LINKER:--wrap=open" "LINKER:--wrap=write"
    "LINKER:--wrap=close" "LINKER:--wrap=mmap" "LINKER:--wrap=munmap")
  add_test(NAME app368_local_domain_archive COMMAND test_app368_local_domain_archive)
  set_tests_properties(app368_local_domain_archive PROPERTIES RUN_SERIAL TRUE TIMEOUT 3600)
  if(Python3_Interpreter_FOUND)
    add_test(NAME app368_local_domain_fresh_process COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app368/io_fresh_process.py"
      --fixture "$<TARGET_FILE:test_app368_local_domain_archive>")
    set_tests_properties(app368_local_domain_fresh_process PROPERTIES RUN_SERIAL TRUE TIMEOUT 3600)
    if(TARGET larch3)
      add_test(NAME app368_local_domain_cli COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/app368/test_local_domain_cli.py"
        --larch3 "$<TARGET_FILE:larch3>"
        --fixture "$<TARGET_FILE:test_app368_local_domain_archive>")
      set_tests_properties(app368_local_domain_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 3600)
    endif()
  endif()
endif()
