# Inert proposal. Root reviews/installs/commits these originals before configure.
# Intended installed source directory: tests/u339_external_ids/.
if(BUILD_TESTING)
  add_executable(test_u339_external_ids
    tests/u339_external_ids/test_u339_external_ids.cpp
    tests/u339_external_ids/u339_fault.cpp)
  target_link_libraries(test_u339_external_ids PRIVATE ogi_phylo)
  target_link_options(test_u339_external_ids PRIVATE
    "LINKER:--wrap=malloc" "LINKER:--wrap=calloc" "LINKER:--wrap=realloc")
  add_test(NAME u339_external_id_contract COMMAND test_u339_external_ids generic)
  add_test(NAME u339_external_id_consumers COMMAND test_u339_external_ids consumers)
  set_tests_properties(u339_external_id_contract u339_external_id_consumers
    PROPERTIES RUN_SERIAL TRUE TIMEOUT 180)
endif()
