# Root installs this independent fixture and CPP before including this fragment.
add_executable(app389_numeric_original
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/app389_original/test_numeric_forests_original.cpp)
target_link_libraries(app389_numeric_original PRIVATE ogi_phylo)
add_test(NAME App389Original_numeric COMMAND app389_numeric_original)
set_tests_properties(App389Original_numeric PROPERTIES TIMEOUT 900 RUN_SERIAL TRUE)
