# Inert ORIGINAL registration proposal. Root owns installation/configuration.
add_executable(test_app373_refine_native
  tests/app373/refinement/test_refine_native.cpp)
target_include_directories(test_app373_refine_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_app373_refine_native PRIVATE ogi_phylo)
add_executable(test_app373_refine_archive tests/app373/refinement/test_refine_archive.cpp)
target_include_directories(test_app373_refine_archive PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_app373_refine_archive PRIVATE ogi_phylo)
add_executable(test_app373_refine_workspace tests/app373/refinement/test_refine_workspace.cpp)
target_include_directories(test_app373_refine_workspace PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_link_libraries(test_app373_refine_workspace PRIVATE ogi_larch3)
set(APP373_ARCHIVE_ORIGINAL_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-app373-archive")
set(APP373_WORKSPACE_ORIGINAL_DIR "${CMAKE_CURRENT_BINARY_DIR}/original-app373-workspace")
file(MAKE_DIRECTORY "${APP373_ARCHIVE_ORIGINAL_DIR}" "${APP373_WORKSPACE_ORIGINAL_DIR}")
add_test(NAME app373_refine_native COMMAND test_app373_refine_native)
add_test(NAME app373_refine_archive COMMAND test_app373_refine_archive "${APP373_ARCHIVE_ORIGINAL_DIR}")
add_test(NAME app373_refine_workspace COMMAND test_app373_refine_workspace "${APP373_WORKSPACE_ORIGINAL_DIR}")
set_tests_properties(app373_refine_native app373_refine_archive app373_refine_workspace
  PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
