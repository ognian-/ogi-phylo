# OPTIONAL, separate Root logical parent, after the four small parents qualify.
# Explicitly include this file in the final Release/ASan/UBSan campaign scope.
if(NOT TARGET test_app385_integration)
  message(FATAL_ERROR "Include App385 core recipe before continued extension")
endif()
set(APP385_CONTINUED_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-app385-continued")
file(MAKE_DIRECTORY "${APP385_CONTINUED_DIR}")
add_test(NAME app385_continued COMMAND test_app385_integration --continued "${APP385_CONTINUED_DIR}")
set_tests_properties(app385_continued PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
