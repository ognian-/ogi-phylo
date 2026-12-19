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

# Second valid native proto with a fixed T reference (mismatched vs fixture.pb).
string(ASCII
  10 6 8 1 16 1 32 2
  10 6 8 2 16 2 32 3
  10 17 8 3 16 2 24 1 32 4 42 7 8 1 16 3 26 1 2
  18 2 8 1 18 2 8 2 18 5 8 3 18 1 97 18 5 8 4 18 1 98
  26 1 82 34 1 84 bad_fixture)
file(WRITE "${TEST_DIR}/bad_fixture.pb" "${bad_fixture}")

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

# The legacy workspace takes a quoted plan after the limits. Its own
# REPL tests cover that syntax. These cases use the public argument order.
if(PRIVATE_REPL)
  return()
endif()

function(invoke_check name script failure)
  file(WRITE "${TEST_DIR}/${name}.l3" "${script}")
  execute_process(COMMAND "${LARCH3}" --script-mode submission --check --script "${name}.l3"
    WORKING_DIRECTORY "${TEST_DIR}" TIMEOUT 20 RESULT_VARIABLE result
    OUTPUT_VARIABLE output ERROR_VARIABLE diagnostics)
  if(NOT result MATCHES "^[0-9]+$" OR
     (NOT failure AND NOT result STREQUAL "0") OR (failure AND result STREQUAL "0"))
    message(FATAL_ERROR "${name} (--check) returned ${result}\n${output}\n${diagnostics}")
  endif()
endfunction()

# No-plan forms keep plan_available=0 plan_bytes=0 and preserve witness+millis disambiguation.
if(NOT frame MATCHES "plan_available=0 " OR NOT frame MATCHES "plan_bytes=0 " OR
   NOT frame MATCHES "millis_limit=0 ")
  message(FATAL_ERROR "Source-only no-plan proof altered plan or millis fields")
endif()

invoke(witness_budgeted "${witness}topology_certify(S, W, WORK, BYTES, 10000);\n" FALSE)
if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* witness=W " OR
   NOT response MATCHES "millis_limit=10000 " OR
   NOT response MATCHES "plan_available=0 " OR NOT response MATCHES "plan_bytes=0 ")
  message(FATAL_ERROR "Witness+millis no-plan form did not resolve cleanly")
endif()

# Valid topology_certify_plan 2 file: exact forwarding, pinning, and receipt replay.
file(WRITE "${TEST_DIR}/plan.txt" "topology_certify_plan 2\ndiscover\ncount_block 1 1\n")
file(SIZE "${TEST_DIR}/plan.txt" plan_size)
file(SHA256 "${TEST_DIR}/plan.txt" plan_sha)

invoke(plan_proof "${basis}topology_certify(S, \"plan.txt\", WORK, BYTES);\n" FALSE)
if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* lower_bound=1 upper_bound=1 " OR
   NOT response MATCHES "millis_limit=0 " OR
   NOT response MATCHES "plan_available=1 " OR
   NOT response MATCHES "plan_bytes=${plan_size} " OR
   NOT response MATCHES "plan_sha256=${plan_sha} ")
  message(FATAL_ERROR "Source+plan proof did not pin plan_available, plan_bytes, and plan_sha256")
endif()

invoke(plan_verify "${basis}topology_verify(S, \"plan_proof.stdout\", WORK, BYTES, 10000);\n" FALSE)
if(NOT response MATCHES "topology_verify S status=verified [^\n]* lower_bound=1 upper_bound=1 ")
  message(FATAL_ERROR "Independent verification of plan-bearing receipt failed")
endif()

invoke(plan_budgeted "${basis}topology_certify(S, \"plan.txt\", WORK, BYTES, 10000);\n" FALSE)
if(NOT response MATCHES "topology_certify S [^\n]* status=optimal " OR
   NOT response MATCHES "millis_limit=10000 " OR
   NOT response MATCHES "plan_available=1 " OR
   NOT response MATCHES "plan_bytes=${plan_size} " OR
   NOT response MATCHES "plan_sha256=${plan_sha} ")
  message(FATAL_ERROR "Source+plan+millis form did not resolve cleanly")
endif()

invoke(witness_plan_proof "${witness}topology_certify(S, W, \"plan.txt\", WORK, BYTES);\n" FALSE)
if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* witness=W " OR
   NOT response MATCHES "millis_limit=0 " OR
   NOT response MATCHES "plan_available=1 " OR
   NOT response MATCHES "plan_bytes=${plan_size} " OR
   NOT response MATCHES "plan_sha256=${plan_sha} ")
  message(FATAL_ERROR "Witness+plan form did not resolve cleanly")
endif()

invoke(witness_plan_verify "${witness}topology_verify(S, W, \"witness_plan_proof.stdout\", WORK, BYTES);\n" FALSE)
if(NOT response MATCHES "topology_verify S status=verified [^\n]* lower_bound=1 upper_bound=1 ")
  message(FATAL_ERROR "Witness verification of plan-bearing receipt failed")
endif()

invoke(witness_plan_budgeted "${witness}topology_certify(S, W, \"plan.txt\", WORK, BYTES, 10000);\n" FALSE)
if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* witness=W " OR
   NOT response MATCHES "millis_limit=10000 " OR
   NOT response MATCHES "plan_available=1 " OR
   NOT response MATCHES "plan_bytes=${plan_size} " OR
   NOT response MATCHES "plan_sha256=${plan_sha} ")
  message(FATAL_ERROR "Witness+plan+millis (arity 6) form did not resolve cleanly")
endif()

if(NOT PRIVATE_REPL)
  set(const_plan "${basis}const PLAN = \"plan.txt\";\n")
  set(const_witness_plan "${witness}const PLAN = \"plan.txt\";\n")

  invoke_check(check_const_plan_4 "${const_plan}topology_certify(S, PLAN, WORK, BYTES);\n" FALSE)
  invoke_check(check_const_plan_5 "${const_plan}topology_certify(S, PLAN, WORK, BYTES, 10000);\n" FALSE)
  invoke_check(check_const_wplan_5 "${const_witness_plan}topology_certify(S, W, PLAN, WORK, BYTES);\n" FALSE)
  invoke_check(check_const_wplan_6 "${const_witness_plan}topology_certify(S, W, PLAN, WORK, BYTES, 10000);\n" FALSE)

  invoke(const_plan_proof "${const_plan}topology_certify(S, PLAN, WORK, BYTES);\n" FALSE)
  if(NOT response MATCHES "plan_available=1 " OR NOT response MATCHES "plan_sha256=${plan_sha} " OR
     NOT response MATCHES "millis_limit=0 ")
    message(FATAL_ERROR "const PLAN arity-4 form did not resolve cleanly")
  endif()

  invoke(const_plan_budgeted "${const_plan}topology_certify(S, PLAN, WORK, BYTES, 10000);\n" FALSE)
  if(NOT response MATCHES "plan_available=1 " OR NOT response MATCHES "plan_sha256=${plan_sha} " OR
     NOT response MATCHES "millis_limit=10000 ")
    message(FATAL_ERROR "const PLAN arity-5 (no witness) form did not resolve cleanly")
  endif()

  invoke(const_wplan_proof "${const_witness_plan}topology_certify(S, W, PLAN, WORK, BYTES);\n" FALSE)
  if(NOT response MATCHES "witness=W " OR NOT response MATCHES "plan_available=1 " OR
     NOT response MATCHES "plan_sha256=${plan_sha} " OR NOT response MATCHES "millis_limit=0 ")
    message(FATAL_ERROR "const PLAN arity-5 (with witness) form did not resolve cleanly")
  endif()

  invoke(const_wplan_budgeted "${const_witness_plan}topology_certify(S, W, PLAN, WORK, BYTES, 10000);\n" FALSE)
  if(NOT response MATCHES "witness=W " OR NOT response MATCHES "plan_available=1 " OR
     NOT response MATCHES "plan_sha256=${plan_sha} " OR NOT response MATCHES "millis_limit=10000 ")
    message(FATAL_ERROR "const PLAN arity-6 form did not resolve cleanly")
  endif()

  # Negative: numeric constant in slot 2 at arity 5 must fail semantic resolution.
  invoke_check(check_bad_num_slot2 "${basis}const N = 100;\ntopology_certify(S, N, WORK, BYTES, 10000);\n" TRUE)
  invoke(bad_num_slot2 "${basis}const N = 100;\ntopology_certify(S, N, WORK, BYTES, 10000);\n" TRUE)
  if(response MATCHES "topology_certify S " OR response MATCHES "load S")
    message(FATAL_ERROR "Numeric constant in slot 2 at arity 5 passed semantic resolution")
  endif()

  # Witness/path-constant namespace collisions must preserve witness semantics.
  set(collide_witness_pb "${basis}const W = \"fixture.pb\";\nload(W, W);\n")
  invoke(collide_pb_4 "${collide_witness_pb}topology_certify(S, W, WORK, BYTES);\n" FALSE)
  if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* witness=W " OR
     NOT response MATCHES "plan_available=0 " OR NOT response MATCHES "plan_bytes=0 " OR
     NOT response MATCHES "millis_limit=0 ")
    message(FATAL_ERROR "Colliding witness/pb path constant (arity 4) did not use witness")
  endif()

  invoke(collide_pb_5 "${collide_witness_pb}topology_certify(S, W, WORK, BYTES, 10000);\n" FALSE)
  if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* witness=W " OR
     NOT response MATCHES "plan_available=0 " OR NOT response MATCHES "plan_bytes=0 " OR
     NOT response MATCHES "millis_limit=10000 ")
    message(FATAL_ERROR "Colliding witness/pb path constant (arity 5+millis) did not use witness")
  endif()

  set(collide_valid_plan "${basis}const W = \"plan.txt\";\nload(W, \"fixture.pb\");\n")
  invoke(collide_plan_4 "${collide_valid_plan}topology_certify(S, W, WORK, BYTES);\n" FALSE)
  if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* witness=W " OR
     NOT response MATCHES "plan_available=0 " OR NOT response MATCHES "plan_bytes=0 ")
    message(FATAL_ERROR "Colliding witness/plan path constant silently omitted witness")
  endif()

  set(collide_bad_witness "${basis}const W = \"plan.txt\";\nload(W, \"bad_fixture.pb\");\n")
  invoke(collide_bad_4 "${collide_bad_witness}topology_certify(S, W, WORK, BYTES);\n" TRUE)
  if(NOT response MATCHES "topology_certify S [^\n]* status=invalid [^\n]* witness=W " OR
     NOT response MATCHES "accepted=0 " OR NOT response MATCHES "plan_available=0 " OR
     NOT response MATCHES "lower_available=0 " OR NOT response MATCHES "upper_available=0 ")
    message(FATAL_ERROR "Colliding incompatible witness skipped witness observation check")
  endif()

  # Unambiguous 5-argument forms where slot 3 is a path must succeed even when
  # slot 2 (WITNESS) also names a path constant.
  invoke(collide_w_quoted_plan_5 "${collide_witness_pb}topology_certify(S, W, \"plan.txt\", WORK, BYTES);\n" FALSE)
  if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* witness=W " OR
     NOT response MATCHES "plan_available=1 " OR NOT response MATCHES "plan_bytes=${plan_size} " OR
     NOT response MATCHES "plan_sha256=${plan_sha} " OR NOT response MATCHES "millis_limit=0 ")
    message(FATAL_ERROR "Arity-5 (S, W, quoted plan, WORK, BYTES) failed when W is also a path constant")
  endif()

  invoke(collide_w_const_plan_5 "${collide_witness_pb}const PLAN = \"plan.txt\";\ntopology_certify(S, W, PLAN, WORK, BYTES);\n" FALSE)
  if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* witness=W " OR
     NOT response MATCHES "plan_available=1 " OR NOT response MATCHES "plan_sha256=${plan_sha} " OR
     NOT response MATCHES "millis_limit=0 ")
    message(FATAL_ERROR "Arity-5 (S, W, const PLAN, WORK, BYTES) failed when W is also a path constant")
  endif()

  invoke(collide_w_same_name_5 "${collide_valid_plan}topology_certify(S, W, W, WORK, BYTES);\n" FALSE)
  if(NOT response MATCHES "topology_certify S [^\n]* status=optimal [^\n]* witness=W " OR
     NOT response MATCHES "plan_available=1 " OR NOT response MATCHES "plan_sha256=${plan_sha} " OR
     NOT response MATCHES "millis_limit=0 ")
    message(FATAL_ERROR "Arity-5 (S, W, W, WORK, BYTES) did not resolve both witness object and plan constant")
  endif()
endif()

# Negative: swapped plan/witness order and unbound identifier in slot 3 must fail semantic checks.
invoke_check(check_swapped_plan_witness "${witness}topology_certify(S, \"plan.txt\", W, WORK, BYTES);\n" TRUE)
invoke(swapped_plan_witness "${witness}topology_certify(S, \"plan.txt\", W, WORK, BYTES);\n" TRUE)
if(response MATCHES "topology_certify S " OR response MATCHES "load S")
  message(FATAL_ERROR "Swapped PLAN/WITNESS form passed semantic checks")
endif()

invoke_check(check_unbound_slot3 "${witness}topology_certify(S, W, UNDECLARED, BYTES, 10000);\n" TRUE)
invoke(unbound_slot3 "${witness}topology_certify(S, W, UNDECLARED, BYTES, 10000);\n" TRUE)
file(READ "${TEST_DIR}/unbound_slot3.stderr" unbound_slot3_stderr)
if(response MATCHES "topology_certify S " OR response MATCHES "load S" OR
   NOT unbound_slot3_stderr MATCHES "numeric expression")
  message(FATAL_ERROR "Unbound slot 3 at arity 5 did not fail with numeric-expression diagnostic")
endif()

# Missing plan file must fail execution with status=invalid and zero bounds.
invoke(missing_plan "${basis}topology_certify(S, \"missing_plan.txt\", WORK, BYTES);\n" TRUE)
if(NOT response MATCHES "topology_certify S [^\n]* status=invalid " OR
   NOT response MATCHES "accepted=0 " OR NOT response MATCHES "plan_available=0 " OR
   NOT response MATCHES "lower_available=0 " OR NOT response MATCHES "upper_available=0 ")
  message(FATAL_ERROR "Missing plan file did not produce invalid verdict")
endif()

# Malformed version-2 plan file must fail execution with status=invalid and zero bounds.
file(WRITE "${TEST_DIR}/malformed_plan.txt" "topology_certify_plan 2\nbad_directive 1\n")
invoke(malformed_plan "${basis}topology_certify(S, \"malformed_plan.txt\", WORK, BYTES);\n" TRUE)
if(NOT response MATCHES "topology_certify S [^\n]* status=invalid " OR
   NOT response MATCHES "accepted=0 " OR NOT response MATCHES "plan_available=0 " OR
   NOT response MATCHES "lower_available=0 " OR NOT response MATCHES "upper_available=0 ")
  message(FATAL_ERROR "Malformed version-2 plan did not produce invalid verdict")
endif()
