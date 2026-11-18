# Hosted independent oracle only. Shipped targets retain their strict profile.
get_filename_component(_rs_original_compiler_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
get_filename_component(_rs_original_compiler_prefix "${_rs_original_compiler_bin}" DIRECTORY)
set(_rs_original_std "${_rs_original_compiler_prefix}/include/c++/${CMAKE_CXX_COMPILER_VERSION}")
execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -dumpmachine
  OUTPUT_VARIABLE _rs_original_machine OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
if(NOT EXISTS "${_rs_original_std}/vector")
  message(FATAL_ERROR "The hosted RS Original oracle needs this compiler's C++ headers")
endif()
set(_rs_original_source tests/rs_construction_original/test_rs_local_construction_original.cpp)
add_executable(rs_construction_original "${_rs_original_source}")
# CMake removes implicit standard include paths even under -nostdinc++.
# Prepend them at invocation, before the inherited cppmagic include directory.
set_property(TARGET rs_construction_original PROPERTY CXX_COMPILER_LAUNCHER
  "/bin/sh;${CMAKE_CURRENT_SOURCE_DIR}/tests/rs_construction_original/hosted-compiler.sh;${_rs_original_std};${_rs_original_std}/${_rs_original_machine}")
# Source options follow the inherited strict interface options.
set_source_files_properties("${_rs_original_source}" PROPERTIES COMPILE_OPTIONS "-fexceptions;-frtti")
target_link_libraries(rs_construction_original PRIVATE ogi_phylo stdc++ gcc_s)
add_test(NAME RS_Original_construction COMMAND rs_construction_original)
set_tests_properties(RS_Original_construction PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)

if(OGI_PHYLO_BUILD_LARCH3)
  set(_rs_original_frontend tests/rs_construction_original/test_rs_construction_frontend_original.cpp)
  add_executable(rs_construction_frontend_original "${_rs_original_frontend}")
  get_target_property(_rs_original_launcher rs_construction_original CXX_COMPILER_LAUNCHER)
  set_property(TARGET rs_construction_frontend_original PROPERTY CXX_COMPILER_LAUNCHER "${_rs_original_launcher}")
  set_source_files_properties("${_rs_original_frontend}" PROPERTIES COMPILE_OPTIONS "-fexceptions;-frtti")
  target_link_libraries(rs_construction_frontend_original PRIVATE ogi_larch3 stdc++ gcc_s)
  set(_rs_original_frontend_dir "${CMAKE_CURRENT_BINARY_DIR}/rs-construction-frontend-original-owned")
  file(MAKE_DIRECTORY "${_rs_original_frontend_dir}")
  add_test(NAME RS_Original_construction_frontend
    COMMAND rs_construction_frontend_original "${_rs_original_frontend_dir}")
  set_tests_properties(RS_Original_construction_frontend PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
endif()
