# INERT recipe only. Root reviews/installs unchanged under tests/app381.
# CLOSED authorized helper closure must remain available under tests/.
foreach(parent numerical resources workspace authored)
  add_executable(test_app381_${parent} tests/app381/${parent}.cpp)
  target_include_directories(test_app381_${parent} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_link_libraries(test_app381_${parent} PRIVATE ogi_larch3)
  set(APP381_${parent}_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-app381-${parent}")
  file(MAKE_DIRECTORY "${APP381_${parent}_DIR}")
  add_test(NAME app381_${parent} COMMAND test_app381_${parent} "${APP381_${parent}_DIR}")
  set_tests_properties(app381_${parent} PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
endforeach()
target_sources(test_app381_resources PRIVATE tests/app381/malloc_fault.cpp)
target_link_options(test_app381_resources PRIVATE "LINKER:--wrap=malloc")

