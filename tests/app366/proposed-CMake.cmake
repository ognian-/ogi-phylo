# Root installs originals-App into tests/app366, reviews, and commits before any
# native operation. This fragment is a registration proposal, never executed by
# the independent author. Native jobs remain under Root's shared budget.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  foreach(app366_case IN ITEMS selection numerical trajectory)
    add_executable(test_app366_${app366_case}
      tests/app366/app366_${app366_case}.cpp)
    target_include_directories(test_app366_${app366_case} PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/tests"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app366")
    target_link_libraries(test_app366_${app366_case} PRIVATE ogi_larch3)
    add_test(NAME app366_${app366_case} COMMAND test_app366_${app366_case})
    set_tests_properties(app366_${app366_case} PROPERTIES RUN_SERIAL TRUE TIMEOUT 1200)
  endforeach()
  target_link_options(test_app366_trajectory PRIVATE "LINKER:--wrap=malloc")
  if(Python3_Interpreter_FOUND AND TARGET larch3)
    add_test(NAME app366_authored_cli COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app366/test_app366_cli.py"
      --larch3 "$<TARGET_FILE:larch3>"
      --fixture "$<TARGET_FILE:test_app366_trajectory>"
      --helpers "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    set_tests_properties(app366_authored_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
  endif()
endif()
