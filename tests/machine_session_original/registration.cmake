# External proposal only. Root supplies the actual current CLI target expression,
# qualified Python executable and a fresh directory per profile/repetition.
# Install machine_session.py and INPUTS.json together; no C++ target is needed.
if(NOT DEFINED machine_session_original_executable)
  message(FATAL_ERROR "Root must set machine_session_original_executable to the qualified CLI target")
endif()
if(NOT DEFINED Python3_EXECUTABLE)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
endif()
set(machine_session_original_owned_directory
  "${CMAKE_CURRENT_BINARY_DIR}/machine-session-original-owned"
  CACHE PATH "Fresh owned directory; must not exist before this invocation")
set(machine_session_original_mat
  "/home/ogi-agent/matsen/larch2-vcf-bug/data/seedtree/seedtree.pb.gz"
  CACHE FILEPATH "Byte-identical pinned seedtree MAT")
set(machine_session_original_reference
  "/home/ogi-agent/matsen/larch2-vcf-bug/data/seedtree/refseq.txt.gz"
  CACHE FILEPATH "Byte-identical pinned seedtree reference")
add_test(NAME Larch3_MachineSession_Original
  COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/machine_session_original/machine_session.py"
    --executable "${machine_session_original_executable}"
    --owned-directory "${machine_session_original_owned_directory}"
    --mat "${machine_session_original_mat}"
    --reference "${machine_session_original_reference}"
    --io-timeout 120)
set_tests_properties(Larch3_MachineSession_Original PROPERTIES TIMEOUT 900)
