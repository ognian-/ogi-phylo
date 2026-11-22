# Root includes this fragment after the qualified fixture helper is registered.
if(Python3_Interpreter_FOUND AND TARGET larch3 AND TARGET test_global_feedback_admission_original)
 add_test(NAME ParentContextFrontend_Original
  COMMAND ${Python3_EXECUTABLE}
   ${CMAKE_CURRENT_SOURCE_DIR}/tests/parent_context_frontend_original/frontend.py
   --executable $<TARGET_FILE:larch3>
   --fixture-helper $<TARGET_FILE:test_global_feedback_admission_original>)
 set_tests_properties(ParentContextFrontend_Original PROPERTIES RUN_SERIAL TRUE TIMEOUT 900)
endif()
