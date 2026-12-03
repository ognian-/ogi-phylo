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
