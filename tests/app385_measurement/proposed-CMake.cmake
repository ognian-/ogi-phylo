# Root-owned build recipe only. No input/data-bearing test is auto-registered.
set(APP385_MEASUREMENT_DIR "${CMAKE_CURRENT_LIST_DIR}")
add_executable(app385_measurement_client "${APP385_MEASUREMENT_DIR}/client.cpp")
target_include_directories(app385_measurement_client PRIVATE "${APP385_MEASUREMENT_DIR}")
target_compile_features(app385_measurement_client PRIVATE cxx_std_20)
target_link_libraries(app385_measurement_client PRIVATE ogi_larch3)
