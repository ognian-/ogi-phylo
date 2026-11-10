# Source-only proposal. Root reviews/commits originals before configuration.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  add_executable(test_app369_owned_query_archive
    tests/app369/test_owned_query_archive.cpp
    tests/app368/io_fault.cpp)
  target_include_directories(test_app369_owned_query_archive PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/app369"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  target_link_libraries(test_app369_owned_query_archive PRIVATE ogi_larch3)
  target_link_options(test_app369_owned_query_archive PRIVATE
    "LINKER:--wrap=malloc" "LINKER:--wrap=open" "LINKER:--wrap=write"
    "LINKER:--wrap=close" "LINKER:--wrap=mmap" "LINKER:--wrap=munmap")
  add_test(NAME app369_owned_query_archive COMMAND test_app369_owned_query_archive)
  set_tests_properties(app369_owned_query_archive PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
  if(Python3_Interpreter_FOUND)
    add_test(NAME app369_owned_query_fresh_process COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app369/io_fresh_process.py"
      --fixture "$<TARGET_FILE:test_app369_owned_query_archive>")
    set_tests_properties(app369_owned_query_fresh_process PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
    if(TARGET larch3)
      add_test(NAME app369_owned_query_cli COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/app369/test_owned_query_cli.py"
        --fixture "$<TARGET_FILE:test_app369_owned_query_archive>"
        --larch3 "$<TARGET_FILE:larch3>")
      set_tests_properties(app369_owned_query_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
    endif()
  endif()
endif()
