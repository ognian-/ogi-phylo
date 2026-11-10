# Proposal only. Root registers this fragment after independent source review
# and commits the originals before any compilation or execution.
if(BUILD_TESTING)
  add_executable(test_app368_intrusive_consumer_lifetimes
    tests/app368/test_intrusive_consumer_lifetimes.cpp)
  target_link_libraries(test_app368_intrusive_consumer_lifetimes
    PRIVATE ogi_phylo Threads::Threads)
  target_link_options(test_app368_intrusive_consumer_lifetimes
    PRIVATE "LINKER:--wrap=malloc")
  add_test(NAME app368_intrusive_consumer_lifetimes
    COMMAND test_app368_intrusive_consumer_lifetimes)
  set_tests_properties(app368_intrusive_consumer_lifetimes PROPERTIES
    RUN_SERIAL TRUE TIMEOUT 240 LABELS "app368;utility;ownership")
endif()
