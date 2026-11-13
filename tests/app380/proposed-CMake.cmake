# INERT ORIGINAL proposal. Root controls installation/configure/build/CTest.
# Install packet files unchanged under tests/app380, retain closed dependencies.
foreach(parent numerical workspace authored resources)
  add_executable(test_app380_${parent} tests/app380/${parent}.cpp)
  target_include_directories(test_app380_${parent} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_link_libraries(test_app380_${parent} PRIVATE ogi_larch3)
  set(APP380_${parent}_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-app380-${parent}")
  file(MAKE_DIRECTORY "${APP380_${parent}_DIR}")
  add_test(NAME app380_${parent}
    COMMAND test_app380_${parent} "${APP380_${parent}_DIR}")
  set_tests_properties(app380_${parent} PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
endforeach()
target_sources(test_app380_resources PRIVATE tests/app380/malloc_fault.cpp)
target_link_options(test_app380_resources PRIVATE "LINKER:--wrap=malloc")
