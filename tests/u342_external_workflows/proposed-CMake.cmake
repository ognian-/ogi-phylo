# Inert source registration proposal. Root alone installs, reviews, commits,
# configures, builds and executes. Installed directory: tests/u342_external_workflows.
if(BUILD_TESTING)
  foreach(family foundation grammar)
    add_executable(test_u342_${family}
      tests/u342_external_workflows/test_u342_${family}.cpp
      tests/u342_external_workflows/u342_fault.cpp)
    target_link_libraries(test_u342_${family} PRIVATE ogi_phylo)
    target_link_options(test_u342_${family} PRIVATE
      "LINKER:--wrap=malloc" "LINKER:--wrap=calloc" "LINKER:--wrap=realloc")
    add_test(NAME u342_external_${family} COMMAND test_u342_${family})
  endforeach()
  set_tests_properties(u342_external_foundation u342_external_grammar
    PROPERTIES RUN_SERIAL TRUE TIMEOUT 180)
endif()
