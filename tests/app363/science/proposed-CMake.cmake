# Root installs/reviews/commits before configure/build; outside CTest.
add_executable(trajectory363_adapter EXCLUDE_FROM_ALL
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/app363/science/trajectory363_adapter.cpp")
target_link_libraries(trajectory363_adapter PRIVATE ogi_larch3)
