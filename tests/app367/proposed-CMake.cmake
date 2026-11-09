# Proposed only. Root installs/reviews/commits the original packet before
# configure/build/run. No author has executed this registration.
if(BUILD_TESTING AND OGI_PHYLO_BUILD_LARCH3)
  foreach(app367_case IN ITEMS numerical transaction checkpoint)
    add_executable(test_app367_${app367_case} tests/app367/app367_${app367_case}.cpp)
    target_include_directories(test_app367_${app367_case} PRIVATE
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app367"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app367/closed")
    target_link_libraries(test_app367_${app367_case} PRIVATE ogi_larch3)
    add_test(NAME app367_${app367_case} COMMAND test_app367_${app367_case})
    set_tests_properties(app367_${app367_case} PROPERTIES RUN_SERIAL TRUE TIMEOUT 3600)
  endforeach()
  target_include_directories(test_app367_numerical PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src")
  foreach(app367_case IN ITEMS transaction checkpoint)
    target_sources(test_app367_${app367_case} PRIVATE tests/app367/app367_score_probe.cpp)
    target_link_options(test_app367_${app367_case} PRIVATE
      "LINKER:--wrap=_ZNK9ogi_phylo7rs_fold5scoreENS_9rs_limitsERNS_16rs_score_metricsERNS_5errorEPNS_13memory_budgetE")
  endforeach()
  target_link_options(test_app367_transaction PRIVATE "LINKER:--wrap=malloc")
  if(Python3_Interpreter_FOUND AND TARGET larch3)
    add_test(NAME app367_authored_cli COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/app367/test_app367_cli.py"
      --larch3 "$<TARGET_FILE:larch3>" --fixture "$<TARGET_FILE:test_app367_transaction>")
    set_tests_properties(app367_authored_cli PROPERTIES RUN_SERIAL TRUE TIMEOUT 1800)
  endif()
endif()
