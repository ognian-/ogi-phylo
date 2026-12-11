cmake_minimum_required(VERSION 3.31)

if(NOT IS_ABSOLUTE "${LARCH3}" OR NOT IS_ABSOLUTE "${TEST_DIR}")
  message(FATAL_ERROR "Set LARCH3 and TEST_DIR to absolute paths")
endif()
file(MAKE_DIRECTORY "${TEST_DIR}")

# Native proto with a fixed C reference, a binary root and named C/G tips.
# No mutation on the UA edge. The G tip pays one change on its own edge.
string(ASCII
  10 6 8 1 16 1 32 2
  10 6 8 2 16 2 32 3
  10 17 8 3 16 2 24 1 32 4 42 7 8 1 16 1 26 1 2
  18 2 8 1 18 2 8 2 18 5 8 3 18 1 97 18 5 8 4 18 1 98
  26 1 82 34 1 67 fixture)
file(WRITE "${TEST_DIR}/fixture.pb" "${fixture}")

function(invoke name script failure)
  file(WRITE "${TEST_DIR}/${name}.l3" "${script}")
  execute_process(COMMAND "${LARCH3}" --script-mode submission --script "${name}.l3"
    WORKING_DIRECTORY "${TEST_DIR}" TIMEOUT 20 RESULT_VARIABLE result
    OUTPUT_VARIABLE output ERROR_VARIABLE diagnostics)
  file(WRITE "${TEST_DIR}/${name}.stdout" "${output}")
  file(WRITE "${TEST_DIR}/${name}.stderr" "${diagnostics}")
  if(NOT result MATCHES "^[0-9]+$" OR
     (NOT failure AND NOT result STREQUAL "0") OR (failure AND result STREQUAL "0"))
    message(FATAL_ERROR "${name} returned ${result}\n${output}\n${diagnostics}")
  endif()
  set(response "${output}" PARENT_SCOPE)
endfunction()

set(basis [=[
const WORK = 100 * 1000 * 1000;
const BYTES = 64 * 1024 * 1024;
load(S, "fixture.pb");
]=])
set(witness "${basis}load(W, \"fixture.pb\");\n")

invoke(proof "${basis}topology_certify(S, WORK, BYTES);\n" FALSE)
if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* lower_bound=1 upper_bound=1 " OR
   NOT response MATCHES "topology_certify_end S work=[0-9]+\n")
  message(FATAL_ERROR "Source-only proof lacks a sealed exact one-change score")
endif()
set(frame "${response}")

invoke(budgeted "${basis}topology_certify(S, WORK, BYTES, 10000);\n" FALSE)
if(NOT response MATCHES "topology_certify S [^\n]* millis_limit=10000 ")
  message(FATAL_ERROR "Typed work constant was not resolved in the optional-millis form")
endif()

invoke(witness_proof "${witness}topology_certify(S, W, WORK, BYTES);\n" FALSE)
if(NOT response MATCHES "topology_certify S [^\n]* witness=W ")
  message(FATAL_ERROR "Optional witness without millis was not resolved")
endif()

invoke(verify "${basis}topology_verify(S, \"proof.stdout\", WORK, BYTES, 10000);\n" FALSE)
if(NOT response MATCHES "topology_verify S status=verified [^\n]* lower_bound=1 upper_bound=1 ")
  message(FATAL_ERROR "Independent native Source-only verification failed")
endif()

if(PRIVATE_REPL)
  invoke(witness_verify "${witness}topology_verify(S, W, \"witness_proof.stdout\", WORK, BYTES);\n" FALSE)
else()
  set(witness_receipt "${witness}const RECEIPT = \"witness_proof.stdout\";\n")
  invoke(witness_verify "${witness_receipt}topology_verify(S, W, RECEIPT, WORK, BYTES);\n" FALSE)
endif()
if(NOT response MATCHES "topology_verify S status=verified [^\n]* lower_bound=1 upper_bound=1 ")
  message(FATAL_ERROR "Witness verification failed")
endif()

string(REGEX REPLACE "topology_certify_end S [^\n]*\n" "" torn "${frame}")
file(WRITE "${TEST_DIR}/torn.receipt" "${torn}")
invoke(torn "${basis}topology_verify(S, \"torn.receipt\", WORK, BYTES);\n" TRUE)
if(NOT response MATCHES "topology_verify S status=invalid ")
  message(FATAL_ERROR "Malformed receipt did not produce the native invalid verdict")
endif()

invoke(zero_work "${basis}topology_certify(S, 0, BYTES);\n" TRUE)
if(response MATCHES "topology_certify S " OR response MATCHES "load S")
  message(FATAL_ERROR "Zero work passed whole-submission semantic argument checks")
endif()
