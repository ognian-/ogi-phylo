add_test(NAME Larch3_AdaptivePlateauArguments
  COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/larch3_plateau/cli.py
    --executable $<TARGET_FILE:larch3> --arguments-only)
set_tests_properties(Larch3_AdaptivePlateauArguments PROPERTIES TIMEOUT 60)

add_test(NAME Larch3_AdaptivePlateau
  COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/larch3_plateau/cli.py
    --executable $<TARGET_FILE:larch3>
    --oracle $<TARGET_FILE:test_incremental_chart_repair_original>)
set_tests_properties(Larch3_AdaptivePlateau PROPERTIES RUN_SERIAL TRUE
  TIMEOUT 180 SKIP_RETURN_CODE 77)

if(LARCH3_PUBLIC_RELEASE)
  add_test(NAME Larch3_AdaptivePlateauUnpinned
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/larch3_plateau/cli.py
      --executable $<TARGET_FILE:larch3>
      --oracle $<TARGET_FILE:test_incremental_chart_repair_original> --unpinned-only)
  set_tests_properties(Larch3_AdaptivePlateauUnpinned PROPERTIES RUN_SERIAL TRUE TIMEOUT 120)

  add_test(NAME Larch3_PublicFounderWorkflows
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/larch3_plateau/cli.py
      --executable $<TARGET_FILE:larch3>
      --oracle $<TARGET_FILE:test_incremental_chart_repair_original> --founders-only)
  set_tests_properties(Larch3_PublicFounderWorkflows PROPERTIES TIMEOUT 90)
endif()
