cmake_minimum_required(VERSION 3.31)

if(NOT IS_ABSOLUTE "${LARCH3}" OR NOT IS_ABSOLUTE "${TEST_DIR}")
  message(FATAL_ERROR "Set LARCH3 and TEST_DIR to absolute paths")
endif()
string(RANDOM LENGTH 10 tag)
set(TEST_DIR "${TEST_DIR}/branch-${tag}")
file(MAKE_DIRECTORY "${TEST_DIR}")

# Build a star DAG directly from the 18 observed binary columns. The
# reference and center are C throughout, with a mutation on each G tip.
set(tips
  GCCCGGGGCCGCGCGGGC
  CGCGGGCCGCGGGGCCCG
  GGCGGGCGGGCCGCGGCG
  CGGCGGGGGGGGGCGCGG
  CGCCGCCCGCCCCGGCGG
  GGGGGGGCGGCGCCGGGG
  GCCGCCGCGGCGGGGGCG
  GGCGCGCGGGGGGGGCCC
  GCCCGCCCCCGGCGCCCC
  CCCCGGGGGCCCCCGCCC
  CGCCCGCCGCCGCGCGGG
  GCCGGCGCCGCCCCCGGG
  GGCCCCCCGCGCCCGCCC
  GGGGGCGCCCCCCGCGGG
  GCCGGGGGCCGGCCCGCG
  GCCGCCGCCGCGCCCGGG
  CGCGCCGCCCGCGCGCGC
  CCGCCGCGGGCCCGCGCC)
set(bytes 10 6 8 1 16 1 32 2)
set(nodes 18 2 8 1 18 2 8 2)
set(slot 0)
foreach(seq IN LISTS tips)
  math(EXPR label "97+${slot}")
  math(EXPR id "${slot}+2")
  math(EXPR child "${slot}+3")
  list(APPEND nodes 18 5 8 ${child} 18 1 ${label})
  set(edge 8 ${id} 16 2)
  if(slot)
    list(APPEND edge 24 ${slot})
  endif()
  list(APPEND edge 32 ${child})
  foreach(idx RANGE 0 17)
    string(SUBSTRING "${seq}" ${idx} 1 base)
    if(base STREQUAL "G")
      math(EXPR site "${idx}+1")
      list(APPEND edge 42 7 8 ${site} 16 1 26 1 2)
    endif()
  endforeach()
  list(LENGTH edge len)
  if(len GREATER 127)
    set(len ${len} 1)
  endif()
  list(APPEND bytes 10 ${len} ${edge})
  math(EXPR slot "${slot}+1")
endforeach()
string(ASCII ${bytes} ${nodes} 26 1 82 34 18 wire)
file(WRITE "${TEST_DIR}/star.pb" "${wire}CCCCCCCCCCCCCCCCCC")

function(call expected)
  execute_process(COMMAND "${LARCH3}" ${ARGN} WORKING_DIRECTORY "${TEST_DIR}"
    TIMEOUT 60 RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT status STREQUAL "${expected}")
    message(FATAL_ERROR "${ARGN} returned ${status}, expected ${expected}\n${out}\n${err}")
  endif()
  if(expected STREQUAL "2")
    if(out MATCHES "\"verified\":true")
      message(FATAL_ERROR "Tampered tree accepted")
    endif()
    return()
  endif()
  string(JSON verified GET "${out}" verified)
  string(JSON version GET "${out}" proof_version)
  string(JSON lower GET "${out}" lower_bound)
  if(NOT verified OR NOT version EQUAL expected_version OR NOT lower EQUAL 62)
    message(FATAL_ERROR "Expected a verified v${expected_version} floor of 62\n${out}")
  endif()
  set(report "${out}" PARENT_SCOPE)
endfunction()

set(expected_version 6)
call(3 certify --source star.pb --out certificate --work 300000000 --seconds 45)
string(JSON proved GET "${report}" discovery branch_proved)
if(NOT proved)
  message(FATAL_ERROR "No successful branch reported\n${report}")
endif()
call(0 verify --certificate certificate)

# Neither sibling can be dropped, and the payment must close the entire box.
file(READ "${TEST_DIR}/certificate/proof.txt" proof)
string(REGEX MATCH "topology_certify_hybrid S [^\n]*kind=leaf [^\n]*\n" leaf "${proof}")
if(NOT leaf OR NOT proof MATCHES " kind=split ")
  message(FATAL_ERROR "Expected a nontrivial split proof")
endif()
string(REPLACE "${leaf}" "" incomplete "${proof}")
file(WRITE "${TEST_DIR}/incomplete.txt" "${incomplete}")
call(2 verify --source star.pb --proof incomplete.txt)
string(REGEX REPLACE " kind=leaf d=[0-9]+" " kind=leaf d=9000000000000" weakened "${proof}")
file(WRITE "${TEST_DIR}/weakened.txt" "${weakened}")
call(2 verify --source star.pb --proof weakened.txt)

# A split proof is also a legal starting point. Its old leaves prove
# only the old bound. Any later increase needs an independent new proof.
execute_process(COMMAND "${LARCH3}" certify --resume certificate --out resumed
  --work 300000000 --seconds 45 WORKING_DIRECTORY "${TEST_DIR}"
  RESULT_VARIABLE rc OUTPUT_VARIABLE resumed TIMEOUT 60)
if(NOT rc MATCHES "^(0|3)$")
  message(FATAL_ERROR "v6 resume failed\n${resumed}")
endif()
string(JSON restored GET "${resumed}" discovery restored)
string(JSON lower GET "${resumed}" lower_bound)
execute_process(COMMAND "${LARCH3}" verify --certificate resumed
  WORKING_DIRECTORY "${TEST_DIR}" RESULT_VARIABLE checked OUTPUT_VARIABLE actual TIMEOUT 60)
string(JSON verified GET "${actual}" lower_bound)
if(NOT restored OR lower LESS 62 OR NOT checked EQUAL 0 OR NOT verified EQUAL lower)
  message(FATAL_ERROR "v6 continuation lost its bank or interval\n${resumed}\n${actual}")
endif()

# A protected share starts after the first fit. All internal work stays
# within the caller's single cap. A proof still needs separate replay.
call(3 certify --source star.pb --out reserved --work 300000000 --seconds 45
  --starter-work 60000000 --starter-seconds 10 --branch-percent 25)
foreach(key branch_reserved_work branch_reserved_ns branch_work branch_ns)
  string(JSON amount GET "${report}" discovery ${key})
  if(NOT amount GREATER 0)
    message(FATAL_ERROR "No ${key} recorded for protected branch")
  endif()
endforeach()
string(JSON amount GET "${report}" work)
string(JSON cap GET "${report}" starter_work_limit)
string(JSON elapsed_cap GET "${report}" starter_time_ns)
if(amount GREATER 300000000 OR NOT cap EQUAL 60000000 OR NOT elapsed_cap EQUAL 10000000000)
  message(FATAL_ERROR "Starter or work cap incorrect")
endif()
call(0 verify --certificate reserved)

# With the entire post-fit budget reserved, the first integer survivor
# must trigger growth before any normal pricing pass has chosen a width.
# A failed repair can still return a verified starter and exit code 3.
execute_process(COMMAND "${LARCH3}" certify --source star.pb --out branch-only
  --branch-percent 100 --work 300000000 --seconds 45 WORKING_DIRECTORY "${TEST_DIR}"
  RESULT_VARIABLE rc OUTPUT_VARIABLE repair TIMEOUT 60)
foreach(key status passes survivors growth_starts solves)
  string(JSON ${key} GET "${repair}" discovery ${key})
endforeach()
string(JSON verified GET "${repair}" verified)
if(NOT rc EQUAL 3 OR NOT verified OR status STREQUAL "failed" OR NOT passes EQUAL 0
   OR survivors LESS 1 OR growth_starts LESS 1 OR solves LESS 2)
  message(FATAL_ERROR "Expected survivor repair before the first pricing pass\n${repair}")
endif()

execute_process(COMMAND "${LARCH3}" certify --source star.pb --out relaxed --branch-percent 0
  --work 300000000 --seconds 45 WORKING_DIRECTORY "${TEST_DIR}"
  RESULT_VARIABLE rc OUTPUT_VARIABLE relaxed TIMEOUT 60)
string(JSON version GET "${relaxed}" proof_version)
string(JSON used GET "${relaxed}" discovery branch_work)
string(JSON floor GET "${relaxed}" lower_bound)
if(NOT rc EQUAL 3 OR version GREATER 5 OR NOT used EQUAL 0 OR floor GREATER 61)
  message(FATAL_ERROR "Expected a packing with no branch work")
endif()
call(2 certify --source star.pb --out bad --starter-work 5000 --work 1000)
call(2 certify --source star.pb --out bad --starter-seconds 31 --seconds 45)
call(2 certify --source star.pb --out bad --branch-percent 101)
call(2 certify --source star.pb --out bad --branch-percent 0 --branch-percent 10)
call(2 certify --source star.pb --out bad --no-improve --branch-percent 25)
call(2 certify --resume certificate --out bad --starter-work 5000)
call(2 verify --certificate reserved --branch-percent 50)

# Compact branching must emit an ordinary, independently replayable v6
# receipt. The replay input carries no subset or discovery information.
call(3 certify --source star.pb --out compact --starter classic --branch-bank compact
     --work 300000000 --seconds 45)
string(JSON policy GET "${report}" starter_policy)
string(JSON compact GET "${report}" discovery branch_compact)
string(JSON n GET "${report}" discovery branch_rows)
if(NOT policy STREQUAL "classic" OR NOT compact OR n LESS 1)
  message(FATAL_ERROR "Compact search not exercised\n${report}")
endif()
call(0 verify --source compact/source.pb --proof compact/proof.txt)
foreach(variant early challenger)
  call(3 certify --source star.pb --out ${variant} --starter ${variant} --branch-bank full
       --work 300000000 --seconds 45)
  string(JSON name GET "${report}" starter_policy)
  if(NOT name STREQUAL variant)
    message(FATAL_ERROR "Requested starter was lost")
  endif()
endforeach()

# Diagnostics require their own report. The operator cannot earn or
# serialize a production bound by emitting a counterfactual charge.
execute_process(COMMAND "${LARCH3}" certify --resume relaxed --donor early --attribute
  --out diagnostic --work 600000000 --seconds 45 WORKING_DIRECTORY "${TEST_DIR}"
  RESULT_VARIABLE rc OUTPUT_VARIABLE audit TIMEOUT 60)
if(NOT rc EQUAL 3)
  message(FATAL_ERROR "Attribution failed\n${audit}")
endif()
string(JSON status GET "${audit}" discovery donor_status)
string(JSON compared GET "${audit}" attribution complete)
string(JSON branched GET "${audit}" discovery branch_work)
string(JSON bound GET "${audit}" lower_bound)
if(NOT status STREQUAL "priced" OR NOT compared OR branched OR bound GREATER 61)
  message(FATAL_ERROR "Unexpected diagnostic\n${audit}")
endif()
execute_process(COMMAND "${LARCH3}" verify --certificate diagnostic
  WORKING_DIRECTORY "${TEST_DIR}" RESULT_VARIABLE rc OUTPUT_VARIABLE checked TIMEOUT 60)
string(JSON check_bound GET "${checked}" lower_bound)
if(NOT rc EQUAL 0 OR NOT check_bound EQUAL bound)
  message(FATAL_ERROR "Diagnostic changed the verified receipt")
endif()
call(2 certify --resume certificate --out bad --starter early)
call(2 certify --source star.pb --out bad --starter bogus)
call(2 certify --source star.pb --out bad --starter classic --starter early)
call(2 certify --source star.pb --out bad --donor reserved)
call(2 certify --resume certificate --out bad --donor missing)
call(2 certify --resume certificate --out bad --branch-percent 100 --donor relaxed)
call(2 certify --resume certificate --out bad --branch-bank compact --branch-percent 0)
call(2 certify --resume certificate --out bad --attribute --branch-bank compact)
call(2 certify --source star.pb --out bad --targeted --targeted)
call(2 certify --source star.pb --out bad --targeted --no-improve)
call(2 verify --certificate certificate --attribute)

call(2 certify --resume relaxed --out bad --donor-batch adaptive)
call(2 certify --resume relaxed --out bad --donor early --donor-batch 64)
call(2 certify --resume relaxed --out bad --donor early --donor-batch 32 --donor-batch adaptive)
call(2 certify --resume relaxed --out bad --revalidate --branch-bank full)
call(2 certify --resume relaxed --out bad --revalidate --branch-percent 0)
call(2 certify --resume relaxed --out bad --guards --no-improve)
call(2 certify --resume relaxed --out bad --guards --attribute)
call(2 certify --resume relaxed --out bad --compose unions --compose anchor)
call(2 certify --resume relaxed --out bad --compose pairs)
call(2 certify --resume relaxed --out bad --attribute --compose unions)
call(2 verify --certificate relaxed --revalidate)
# The improved relaxation already pays 62 without a branch proof.
set(expected_version 5)
call(3 certify --resume relaxed --out adaptive --donor early --donor-batch adaptive
  --work 600000000 --seconds 45 --guards --revalidate --branch-bank compact)
string(JSON batches GET "${report}" discovery donor_batches)
string(JSON guard_work GET "${report}" discovery guard_work)
string(JSON first_round GET "${report}" discovery first_round_work)
if(NOT batches OR NOT guard_work OR NOT first_round)
  message(FATAL_ERROR "Missing donor or guard work\n${report}")
endif()
call(0 verify --certificate adaptive)

# The first near-integral fit yields a checked point. Pricing the guards
# from that point improves the packing without a final branch search.
call(3 certify --resume relaxed --out challenge --early-challenger
  --branch-percent 0 --work 600000000 --seconds 45)
foreach(key early_attempted early_work early_point_work early_added early_gain_work)
  string(JSON value GET "${report}" discovery ${key})
  if(NOT value)
    message(FATAL_ERROR "Missing ${key} in challenge\n${report}")
  endif()
endforeach()
string(JSON floor GET "${report}" discovery early_target)
string(JSON gain GET "${report}" discovery early_gain_lower)
string(JSON branch GET "${report}" discovery branch_work)
if(NOT floor EQUAL 61 OR NOT gain EQUAL 62 OR branch)
  message(FATAL_ERROR "Unexpected early gain\n${report}")
endif()
call(0 verify --source challenge/source.pb --proof challenge/proof.txt)

# Stop before the guards remove the assignment. The next process must
# check it on intake and only then price a new generation of rows.
execute_process(COMMAND "${LARCH3}" certify --resume relaxed --out harvested
  --probe harvest --branch-percent 0 --work 600000000 --seconds 45
  WORKING_DIRECTORY "${TEST_DIR}" TIMEOUT 60 RESULT_VARIABLE status OUTPUT_VARIABLE parent)
foreach(key early_point_work early_added branch_work checkpointed)
  string(JSON ${key} GET "${parent}" discovery ${key})
endforeach()
if(NOT status EQUAL 3 OR NOT early_point_work OR early_added OR branch_work OR NOT checkpointed)
  message(FATAL_ERROR "Failed to isolate a surviving assignment\n${parent}")
endif()
execute_process(COMMAND "${LARCH3}" verify --source harvested/source.pb --proof harvested/proof.txt
  WORKING_DIRECTORY "${TEST_DIR}" TIMEOUT 60 RESULT_VARIABLE status OUTPUT_VARIABLE checked)
string(JSON lower GET "${checked}" lower_bound)
if(NOT status EQUAL 0 OR NOT lower EQUAL 61)
  message(FATAL_ERROR "Unexpected early handoff endpoint\n${checked}")
endif()
call(3 certify --resume harvested --out resumed-point --activation none
  --branch-percent 0 --work 600000000 --seconds 45)
string(JSON full GET "${report}" discovery temporal frames 0 full)
string(JSON first_action GET "${report}" discovery temporal frames 0 action)
string(JSON observation GET "${report}" discovery activation)
string(JSON observed GET "${observation}" observed)
string(JSON trigger GET "${observation}" triggered)
string(JSON assignments GET "${observation}" checked)
if(NOT full OR NOT first_action STREQUAL "guard" OR observed LESS 2 OR (trigger AND NOT assignments))
  message(FATAL_ERROR "Lost the restored assignment or triggered too early\n${report}")
endif()
call(0 verify --source resumed-point/source.pb --proof resumed-point/proof.txt)

# The restored fit is observable before each policy spends work. In
# particular, no after-probe repair charge can leak into the first frame.
foreach(mode observe refit deferred temporal)
  set(extra)
  if(mode STREQUAL "observe")
    set(extra --early-challenger)
  endif()
  set(dir trace-${mode})
  call(3 certify --resume relaxed --out ${dir} --probe ${mode} ${extra}
    --branch-percent 0 --work 600000000 --seconds 45)
  string(JSON trace GET "${report}" discovery temporal)
  foreach(key policy count dropped feature_work refit_work action_work)
    string(JSON ${key} GET "${trace}" ${key})
  endforeach()
  string(JSON n LENGTH "${trace}" frames)
  string(JSON branch GET "${report}" discovery branch_work)
  string(JSON attempted GET "${report}" discovery early_attempted)
  string(JSON spent GET "${report}" improvement_work)
  string(JSON first GET "${trace}" frames 0)
  foreach(key pass lower restored near work action prior_repair_work)
    string(JSON ${key} GET "${first}" ${key})
  endforeach()
  if(NOT policy STREQUAL mode OR NOT n EQUAL count OR n LESS 2 OR dropped OR branch
     OR NOT feature_work OR NOT refit_work OR NOT action_work GREATER work OR action_work GREATER spent
     OR NOT pass EQUAL 6 OR NOT lower EQUAL 61 OR NOT restored OR NOT near OR prior_repair_work)
    message(FATAL_ERROR "Unexpected ${mode} trace or charges\n${report}")
  endif()
  string(JSON features REMOVE "${first}" action)
  if(mode STREQUAL "observe")
    set(opening "${features}")
  elseif(NOT features STREQUAL opening)
    message(FATAL_ERROR "First fit changed before ${mode} chose an action\n${first}")
  endif()
  string(JSON next_action GET "${trace}" frames 1 action)
  string(JSON repair GET "${trace}" frames 1 prior_repair_work)
  if(mode STREQUAL "observe" OR mode STREQUAL "deferred")
    if(NOT attempted OR NOT action STREQUAL "probe" OR NOT repair OR NOT next_action STREQUAL "guard")
      message(FATAL_ERROR "Expected a probe followed by guard pricing\n${trace}")
    endif()
  elseif(attempted OR repair
         OR (mode STREQUAL "refit" AND NOT action STREQUAL "refit")
         OR (mode STREQUAL "temporal" AND (NOT action STREQUAL "guard" OR NOT next_action STREQUAL "refit")))
    message(FATAL_ERROR "Unexpected fractional refit decision\n${trace}")
  endif()
  call(0 verify --source ${dir}/source.pb --proof ${dir}/proof.txt)
endforeach()
call(2 certify --resume relaxed --out bad --probe unknown)
call(2 certify --resume relaxed --out bad --probe observe --probe refit)
call(2 certify --resume relaxed --out bad --probe observe --donor early)
call(2 certify --resume relaxed --out bad --probe refit --guards)
call(2 certify --resume relaxed --out bad --probe deferred --early-challenger)
call(2 certify --resume relaxed --out bad --probe temporal --branch-percent 100)
call(2 certify --resume relaxed --out bad --probe temporal --branch-bank full)
call(2 verify --certificate relaxed --probe observe)

# All five interventions must expose the same dormant rows and rankings
# before acting on the restored fit. A guard pass can find no new rows.
set(activation_modes none same frozen refit integer)
set(actions guard same frozen refit probe)
foreach(mode action IN ZIP_LISTS activation_modes actions)
  set(dir activate-${mode})
  call(3 certify --resume relaxed --out ${dir} --activation ${mode}
    --branch-percent 0 --work 600000000 --seconds 45)
  string(JSON audit GET "${report}" discovery activation)
  string(JSON policy GET "${audit}" mode)
  string(JSON decision GET "${report}" discovery temporal frames 0 action)
  string(JSON attempted GET "${report}" discovery early_attempted)
  string(JSON spent GET "${report}" improvement_work)
  set(preview)
  foreach(key trigger_pass trigger_work trigger_lower trigger_rows trigger_columns fingerprint
              observed dormant checked rounded violated top_k overlap direct_mean residual_mean spectral_share)
    string(JSON ${key} GET "${audit}" ${key})
    list(APPEND preview "${${key}}")
  endforeach()
  foreach(key triggered frozen evaluated limited intervention_work intervention_complete
              activated direct_hits residual_hits)
    string(JSON ${key} GET "${audit}" ${key})
  endforeach()
  math(EXPR charged "${trigger_work}+${intervention_work}")
  if(NOT policy STREQUAL mode OR NOT decision STREQUAL action OR NOT triggered OR NOT frozen
     OR NOT evaluated OR limited OR NOT trigger_pass EQUAL 6 OR NOT trigger_lower EQUAL 61
     OR NOT observed OR NOT dormant OR NOT top_k OR top_k GREATER dormant OR overlap GREATER top_k
     OR direct_hits GREATER activated OR residual_hits GREATER activated OR charged GREATER spent
     OR (mode STREQUAL "integer" AND NOT attempted) OR (NOT mode STREQUAL "integer" AND attempted))
    message(FATAL_ERROR "Unexpected ${mode} activation or charges\n${report}")
  endif()
  if(mode STREQUAL "none")
    set(baseline_preview "${preview}")
    if(intervention_work OR NOT intervention_complete)
      message(FATAL_ERROR "Unexpected charge for no intervention\n${audit}")
    endif()
  elseif(NOT preview STREQUAL baseline_preview OR NOT intervention_work)
    message(FATAL_ERROR "Activation preview changed or intervention uncharged\n${audit}")
  endif()
  call(0 verify --source ${dir}/source.pb --proof ${dir}/proof.txt)
endforeach()

# The one-node root test leaves this box open. Later pricing still
# reaches 62, with no final branch search or root proof credit.
call(3 certify --resume relaxed --out integral --root-integral
  --branch-percent 0 --work 600000000 --seconds 45)
foreach(key root_attempted root_proved root_pass root_target root_nodes root_pivots root_work branch_work)
  string(JSON ${key} GET "${report}" discovery ${key})
endforeach()
if(NOT root_attempted OR root_proved OR NOT root_pass EQUAL 6 OR NOT root_target EQUAL 61
   OR NOT root_nodes EQUAL 1 OR NOT root_pivots OR NOT root_work OR branch_work)
  message(FATAL_ERROR "Unexpected integral root report\n${report}")
endif()
call(0 verify --source integral/source.pb --proof integral/proof.txt)
call(2 certify --resume relaxed --out bad --activation unknown)
call(2 certify --resume relaxed --out bad --activation none --activation same)
call(2 certify --resume relaxed --out bad --activation frozen --guards)
call(2 certify --resume relaxed --out bad --activation integer --early-challenger)
call(2 certify --resume relaxed --out bad --activation refit --probe observe)
call(2 certify --resume relaxed --out bad --activation none --branch-percent 100)
call(2 certify --resume relaxed --out bad --activation same --root-integral)
call(2 certify --resume relaxed --out bad --root-integral --root-integral)
call(2 certify --resume relaxed --out bad --root-integral --probe temporal)
call(2 certify --resume relaxed --out bad --root-integral --branch-percent 100)
call(2 verify --certificate relaxed --activation frozen)
call(2 verify --certificate relaxed --root-integral)

set(expected_version 6)
# Depth bins count live solves. A paired shadow fit consumes pivots and
# work on the same box but cannot contribute another node to the proof.
foreach(mode measure siblings both paired)
  set(dir basis-${mode})
  set(prefix_mode standard)
  if(mode STREQUAL "siblings")
    set(prefix_mode large)
  elseif(mode STREQUAL "paired")
    set(prefix_mode compact)
  endif()
  call(3 certify --source star.pb --out ${dir} --basis-reuse ${mode}
    --prefix ${prefix_mode} --branch-bank compact --work 300000000 --seconds 45)
  foreach(key basis_reuse branch_compact branch_pivots sibling_restores sibling_work growth_work
              prefix checkpoint_write_work checkpoint_open checkpoint_repeats checkpoint_savings
              paired_attempts paired_completed paired_restored paired_equal paired_shadow_pivots
              paired_shadow_work paired_previous_work paired_parent_work)
    string(JSON ${key} GET "${report}" discovery ${key})
  endforeach()
  string(JSON profile GET "${report}" discovery depth_profile)
  string(JSON bins LENGTH "${profile}")
  set(total ${paired_shadow_pivots})
  foreach(i RANGE 0 7)
    string(JSON pivots GET "${profile}" ${i} pivots)
    math(EXPR total "${total}+${pivots}")
  endforeach()
  if(NOT basis_reuse STREQUAL mode OR NOT branch_compact OR NOT bins EQUAL 8 OR NOT total
     OR NOT total EQUAL branch_pivots OR NOT prefix STREQUAL prefix_mode
     OR NOT checkpoint_write_work OR checkpoint_open
     OR (mode STREQUAL "measure" AND (sibling_work OR sibling_restores))
     OR (NOT mode STREQUAL "measure" AND (NOT sibling_work OR NOT sibling_restores))
     OR (mode STREQUAL "both" AND NOT growth_work)
     OR (NOT mode STREQUAL "both" AND growth_work))
    message(FATAL_ERROR "Unexpected ${mode} profile or charges\n${report}")
  endif()
  if(mode STREQUAL "paired")
    if(NOT paired_equal OR paired_equal GREATER paired_restored OR paired_restored GREATER paired_completed
       OR paired_completed GREATER paired_attempts OR NOT paired_parent_work OR NOT paired_previous_work
       OR paired_previous_work GREATER paired_shadow_work OR NOT paired_shadow_pivots
       OR NOT checkpoint_repeats OR NOT checkpoint_savings)
      message(FATAL_ERROR "Incomplete paired comparison or compact prefix\n${report}")
    endif()
  elseif(paired_attempts OR paired_shadow_work OR paired_shadow_pivots OR checkpoint_savings)
    message(FATAL_ERROR "Unexpected diagnostic work or compression in ${mode}")
  endif()
  call(0 verify --source ${dir}/source.pb --proof ${dir}/proof.txt)
endforeach()
call(2 certify --source star.pb --out bad --prefix unknown)
call(2 certify --source star.pb --out bad --prefix standard --prefix large)
call(2 certify --source star.pb --out bad --prefix compact --branch-percent 0)
call(2 certify --source star.pb --out bad --basis-reuse paired --branch-percent 0)
call(2 verify --certificate compact --prefix compact)
call(2 certify --source star.pb --out bad --basis-reuse unknown)
call(2 certify --source star.pb --out bad --basis-reuse measure --basis-reuse siblings)
call(2 certify --source star.pb --out bad --basis-reuse siblings --branch-percent 0)
call(2 certify --source star.pb --out bad --basis-reuse both --branch-bank full)
call(2 certify --source star.pb --out bad --basis-reuse measure --no-improve)
call(2 verify --certificate compact --basis-reuse measure)

call(3 certify --source star.pb --out cached --leaf-cache --branch-scale 2
  --branch-bank compact --work 300000000 --seconds 45)
string(JSON scale GET "${report}" discovery branch_scale)
string(JSON count GET "${report}" discovery distinct_leaves)
if(NOT scale EQUAL 2 OR NOT count)
  message(FATAL_ERROR "Missing branch statistics\n${report}")
endif()
call(0 verify --source cached/source.pb --proof cached/proof.txt)
call(2 certify --source star.pb --out bad --restore rows)
call(2 certify --resume relaxed --out bad --restore rows --restore proof)
call(2 certify --resume relaxed --out bad --restore all)
call(2 certify --resume relaxed --out bad --pilot-rounds 2 --branch-percent 30)
call(2 certify --resume relaxed --out bad --pilot-rounds 0)
call(2 certify --resume relaxed --out bad --pilot-rounds 65)
call(2 certify --resume relaxed --out bad --early-challenger --branch-percent 100)
call(2 certify --resume relaxed --out bad --early-challenger --branch-bank full)
call(2 certify --resume relaxed --out bad --early-challenger --attribute)
call(2 certify --resume relaxed --out bad --early-challenger --early-challenger)
call(2 certify --resume relaxed --out bad --branch-scale 0)
call(2 certify --resume relaxed --out bad --branch-scale 65)
call(2 certify --resume relaxed --out bad --branch-scale 2 --branch-scale 1)
call(2 certify --resume relaxed --out bad --leaf-cache --branch-percent 0)
call(2 certify --resume relaxed --out bad --leaf-cache --branch-bank full)
call(2 verify --certificate cached --leaf-cache)

# A missing sidecar is a CLI error. A damaged hint cannot contribute to
# a promotion, and the ordinary search still owns the verified parent.
call(2 certify --source star.pb --out bad --paid-projections)
call(2 certify --resume relaxed --out bad --paid-projections --fixed-bank)
call(2 certify --resume relaxed --out bad --paid-projections --pilot-rounds 1)
call(2 certify --resume relaxed --out bad --paid-projections --restore proof)
call(2 certify --resume relaxed --out bad --paid-projections --paid-projections)
call(2 certify --resume relaxed --out bad --stagger-widths)
call(2 certify --resume relaxed --out bad --stagger-widths --operands --paid-projections)
call(2 certify --resume relaxed --out bad --operands --stagger-widths --stagger-widths)
call(2 certify --resume relaxed --out bad --operand-reserve 1)
call(2 certify --resume relaxed --out bad --operands --operand-reserve 0)
call(2 certify --resume relaxed --out bad --operands --operand-reserve 4)
call(2 certify --resume relaxed --out bad --operands --operand-reserve 2 --operand-reserve 3)
call(2 certify --resume relaxed --out bad --operands --mutation-cursor 0)
call(2 certify --resume relaxed --out bad --operands --stagger-widths --mutation-cursor 4294967296)
call(2 certify --resume relaxed --out bad --operands --stagger-widths --mutation-period 4)
call(2 certify --resume relaxed --out bad --operands --stagger-widths --mutation-cursor 0 --mutation-period 0)
call(2 verify --certificate relaxed --operand-reserve 2)
call(2 verify --certificate relaxed --paid-projections)
file(COPY "${TEST_DIR}/relaxed/source.pb" "${TEST_DIR}/relaxed/proof.txt" DESTINATION "${TEST_DIR}/bad-hint")
call(2 certify --resume bad-hint --out bad --paid-projections)
file(WRITE "${TEST_DIR}/bad-hint/discovery.bin" "broken")
foreach(mode IN ITEMS paid damaged stagger reserve)
  set(seed relaxed)
  set(opts --paid-projections)
  if(mode STREQUAL "damaged")
    set(seed bad-hint)
  elseif(mode STREQUAL "stagger")
    set(opts --operands --stagger-widths)
  elseif(mode STREQUAL "reserve")
    set(opts --operands --stagger-widths --operand-reserve 2 --mutation-cursor 0 --mutation-period 4)
  endif()
  execute_process(COMMAND "${LARCH3}" certify --resume ${seed} --out test-${mode}
    ${opts} --branch-percent 0 --work 600000000 --seconds 45 WORKING_DIRECTORY "${TEST_DIR}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
  if(NOT rc EQUAL 3)
    message(FATAL_ERROR "${mode} returned ${rc}: ${err}")
  endif()
  string(JSON checked GET "${out}" verified)
  if(NOT checked)
    message(FATAL_ERROR "Unchecked projection result")
  endif()
  if(mode STREQUAL "stagger" OR mode STREQUAL "reserve")
    string(JSON staggered GET "${out}" discovery widths staggered)
    string(JSON calls GET "${out}" discovery widths calls)
    string(JSON bins LENGTH "${out}" discovery widths checked)
    if(NOT staggered OR NOT calls OR NOT bins EQUAL 6)
      message(FATAL_ERROR "Expected measured staggered mutation")
    endif()
    foreach(key IN ITEMS reserve reserve_work period cursor_set cursor)
      string(JSON ${key} GET "${out}" discovery widths ${key})
    endforeach()
    if(mode STREQUAL "reserve")
      if(NOT reserve EQUAL 2 OR NOT reserve_work OR NOT period EQUAL 4 OR NOT cursor_set OR cursor)
        message(FATAL_ERROR "Missing reserve or mutation controls")
      endif()
    elseif(reserve OR reserve_work OR cursor_set OR period)
      message(FATAL_ERROR "Default staggered search used an explicit reserve or cursor")
    endif()
    execute_process(COMMAND "${LARCH3}" verify --source test-${mode}/source.pb --proof test-${mode}/proof.txt
      WORKING_DIRECTORY "${TEST_DIR}" RESULT_VARIABLE rc OUTPUT_VARIABLE replay TIMEOUT 60)
    if(NOT rc EQUAL 0)
      message(FATAL_ERROR "Failed independent projection replay")
    endif()
    foreach(key IN ITEMS verified proof_version lower_bound proof_sha256)
      string(JSON first GET "${out}" ${key})
      string(JSON second GET "${replay}" ${key})
      if(NOT first STREQUAL second)
        message(FATAL_ERROR "Projection replay changed ${key}")
      endif()
    endforeach()
  else()
    foreach(key IN ITEMS attempted opened promoted work)
      string(JSON ${key} GET "${out}" discovery paid ${key})
    endforeach()
    string(JSON skipped GET "${out}" discovery state_skipped)
    if(NOT attempted OR NOT work OR promoted OR
       (mode STREQUAL "paid" AND (NOT opened OR skipped)) OR
       (mode STREQUAL "damaged" AND (opened OR NOT skipped)))
      message(FATAL_ERROR "Invalid paid restart for ${mode}: ${out}")
    endif()
  endif()
endforeach()
