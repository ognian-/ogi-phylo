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
# CMake elides implicit compiler directories even under inherited -nostdinc++.
# A build-local alias keeps hosted headers explicit and ahead of cppmagic.
set(_rs_original_std_alias "${CMAKE_CURRENT_BINARY_DIR}/rs-original-host-std")
file(CREATE_LINK "${_rs_original_std}" "${_rs_original_std_alias}" SYMBOLIC)
target_include_directories(rs_construction_original BEFORE PRIVATE
  "${_rs_original_std_alias}" "${_rs_original_std_alias}/${_rs_original_machine}")
# Source options follow the inherited strict interface options.
set_source_files_properties("${_rs_original_source}" PROPERTIES COMPILE_OPTIONS "-fexceptions;-frtti")
target_link_libraries(rs_construction_original PRIVATE ogi_phylo stdc++ gcc_s)
add_test(NAME RS_Original_construction COMMAND rs_construction_original)
set_tests_properties(RS_Original_construction PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
