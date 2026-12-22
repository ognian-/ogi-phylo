cmake_minimum_required(VERSION 3.31)
if(NOT IS_ABSOLUTE "${LARCH3}" OR NOT IS_ABSOLUTE "${TEST_DIR}")
  message(FATAL_ERROR "Set LARCH3 and TEST_DIR to absolute paths")
endif()
string(RANDOM LENGTH 10 tag)
set(dir "${TEST_DIR}/${tag}")
file(MAKE_DIRECTORY "${dir}")

function(run expected)
  execute_process(COMMAND "${LARCH3}" ${ARGN} WORKING_DIRECTORY "${dir}"
    RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT "${status}" STREQUAL "${expected}")
    message(FATAL_ERROR "${ARGN} returned ${status}, expected ${expected}\n${out}\n${err}")
  endif()
endfunction()

function(expect result field value)
  file(READ "${dir}/${result}/RESULT.json" json)
  string(JSON actual GET "${json}" "${field}")
  if(NOT "${actual}" STREQUAL "${value}")
    message(FATAL_ERROR "${result} ${field} = ${actual}, expected ${value}")
  endif()
endfunction()

# UA -> center -> four named tips with identical observations. One displayed
# star in the source, 15 tied rooted binary topologies over the observations.
string(ASCII
  10 6 8 1 16 1 32 2
  10 6 8 2 16 2 32 3
  10 8 8 3 16 2 24 1 32 4
  10 8 8 4 16 2 24 2 32 5
  10 8 8 5 16 2 24 3 32 6
  18 2 8 1 18 2 8 2
  18 5 8 3 18 1 97 18 5 8 4 18 1 98
  18 5 8 5 18 1 99 18 5 8 6 18 1 100
  26 1 114 34 1 65 bytes)
file(WRITE "${dir}/star.pb" "${bytes}")
run(0 count-topologies --source star.pb --out star --support)
expect(star distinct_topologies 1)
expect(star proper_clades 0)
run(0 verify-count --source star.pb --result star --support)
run(2 count-topologies --source star.pb --out invalid --generators)
run(2 count-topologies --source star.pb --out invalid --contexts --suffix)
run(2 count-topologies --source star.pb --out invalid --contexts --lift)
run(2 count-topologies --source star.pb --out invalid --contexts --contexts)
run(2 symbolic-topologies --source star.pb --out invalid --directed --exchange)
run(2 symbolic-topologies --source star.pb --out invalid --second 1)
run(2 symbolic-topologies --source star.pb --out invalid --founders m --second 0)
run(2 symbolic-topologies --source star.pb --out invalid --iterations 1)
run(2 symbolic-topologies --source star.pb --out invalid --founders m --iterations 65)
run(2 symbolic-topologies --source star.pb --out invalid --founders m --union x)
run(2 symbolic-topologies --source star.pb --out invalid --founders m --exchange)
run(2 symbolic-topologies --source star.pb --out invalid --founders m --menus m)
run(2 symbolic-topologies --source star.pb --out invalid --rectangles in --iterations 1)
run(2 symbolic-topologies --source star.pb --out invalid --menus m --second 2)
run(2 symbolic-topologies --source star.pb --out invalid --rectangles in --exchange)
run(2 symbolic-topologies --source star.pb --out invalid --singleton-boxes)
run(2 symbolic-topologies --source star.pb --out invalid --rectangles in --singleton-boxes --shared-sides)
run(2 symbolic-topologies --source star.pb --out invalid --shared-sides)
run(2 symbolic-topologies --source star.pb --out invalid --menus m --union x)

# Another UA permits two different star nodes and one rooted cherry.
# The two stars have opposite slot orders and represent the same topology.
string(ASCII
  10 6 8 1 16 1 32 2
  10 6 8 2 16 1 32 3
  10 6 8 3 16 1 32 4
  10 6 8 4 16 2 32 6
  10 8 8 5 16 2 24 1 32 7
  10 8 8 6 16 2 24 2 32 8
  10 6 8 7 16 3 32 8
  10 8 8 8 16 3 24 1 32 7
  10 8 8 9 16 3 24 2 32 6
  10 6 8 10 16 4 32 5
  10 8 8 11 16 4 24 1 32 8
  10 6 8 12 16 5 32 6
  10 8 8 13 16 5 24 1 32 7
  18 2 8 1 18 2 8 2 18 2 8 3 18 2 8 4 18 2 8 5
  18 5 8 6 18 1 97 18 5 8 7 18 1 98 18 5 8 8 18 1 99
  26 1 114 34 1 65 bytes)
file(WRITE "${dir}/overlap.pb" "${bytes}")
run(0 count-topologies --source overlap.pb --out overlap --support)
expect(overlap distinct_topologies 2)
expect(overlap routes 3)
expect(overlap proper_clades 1)
file(READ "${dir}/overlap/support.tsv" row)
if(NOT row STREQUAL "3\t1\t1\n")
  message(FATAL_ERROR "The cherry must occur in one topology and one route")
endif()

run(0 optimal-topologies --source star.pb --out family)
expect(family minimum_changes 0)
expect(family represented_trees 15)
expect(family examined 15)
run(2 optimal-topologies --source star.pb --out family)
run(0 verify-topologies --source star.pb --result family)
run(0 count-topologies --source family/topologies.pb --support --out counts)
expect(counts distinct_topologies 15)
expect(counts routes 15)
expect(counts proper_clades 10)
run(0 verify-count --source family/topologies.pb --support --result counts)
file(STRINGS "${dir}/counts/support.tsv" rows)
list(LENGTH rows n)
list(FILTER rows INCLUDE REGEX "^[0-9a-f]+\t3\t3$")
list(LENGTH rows matched)
if(NOT n EQUAL 10 OR NOT matched EQUAL 10)
  message(FATAL_ERROR "Each proper clade must occur in three topologies")
endif()
file(APPEND "${dir}/counts/support.tsv" "3\t3\t3\n")
run(2 verify-count --source family/topologies.pb --support --result counts)
file(APPEND "${dir}/family/dag.json" "x")
run(2 verify-topologies --source star.pb --result family)
foreach(cmd IN ITEMS optimal-topologies count-topologies)
  run(3 ${cmd} --source star.pb --work 1 --out limited)
  if(EXISTS "${dir}/limited")
    message(FATAL_ERROR "Published incomplete ${cmd} output")
  endif()
endforeach()

# A2 must retain ties under both coverage strategies.
run(0 plan-topologies --source star.pb --out plan)
expect(plan remaining_refinements 15)
run(0 verify-plan --source star.pb --result plan)
foreach(mode IN ITEMS conditional bounded-chart)
  run(0 optimal-topologies --source star.pb --${mode} --out ${mode})
  expect(${mode} represented_trees 15)
  run(0 verify-topologies --source star.pb --${mode} --result ${mode})
endforeach()
run(0 symbolic-topologies --source star.pb --samples 5 --seed 13 --probes 4 --out refinements)
expect(refinements distinct_topologies 15)
expect(refinements expected_fraction_denominator 225)
run(0 verify-symbolic --source star.pb --samples 5 --seed 13 --probes 4 --result refinements)
include("${CMAKE_CURRENT_LIST_DIR}/a14_exchange.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/a15_exchange.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/a16_accept.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/a16_expand.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/a17_expand.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/b17_rectangles.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/b18_rectangles.cmake")
run(2 symbolic-topologies --source star.pb --rectangle-base old.tsv --out invalid)
run(2 symbolic-topologies --source star.pb --rectangles new.tsv --rectangle-base old.tsv --out invalid)
run(0 symbolic-topologies --source star.pb --union refinements/sample.pb --require 3 --out union)
expect(union sum_with_multiplicity 6)
expect(union distinct_topologies 3)
run(0 verify-symbolic --source star.pb --union refinements/sample.pb --require 3 --result union)

include("${CMAKE_CURRENT_LIST_DIR}/b14_suffix.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/b15_suffix.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/b16_context.cmake")

# The input has two displays, a star and one cherry with different multiplicities.
include("${CMAKE_CURRENT_LIST_DIR}/b14_moments.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/b15_lift.cmake")
run(0 count-topologies --source overlap.pb --support --proof --out proof)
run(0 verify-count --source overlap.pb --support --proof --result proof)
file(APPEND "${dir}/proof/transitions.bin" "x")
run(2 verify-count --source overlap.pb --support --proof --result proof)
run(0 query-topologies --source overlap.pb --require 3 --samples 5 --out cherry)
expect(cherry distinct_topologies 1)
expect(cherry samples 5)
run(0 verify-query --source overlap.pb --require 3 --samples 5 --result cherry)
file(WRITE "${dir}/member" "3\n")
run(0 query-topologies --source overlap.pb --contains member --out yes)
expect(yes distinct_topologies 1)
file(WRITE "${dir}/member" "5\n")
run(0 query-topologies --source overlap.pb --contains member --out absent)
expect(absent distinct_topologies 0)
run(2 verify-query --source overlap.pb --contains member --result yes)

# A3/B3. A zero-cost star has a tight empty cover. Every refinement
# preserves its score. Every cherry occurs in one fifth of the trees.
run(0 optimal-topologies --source star.pb --tight-covers --require 3 --multiset --samples 9 --out tight)
expect(tight represented_trees 15)
expect(tight selected_trees 3)
expect(tight samples 9)
run(0 verify-topologies --source star.pb --tight-covers --require 3 --multiset --samples 9 --result tight)
run(0 optimal-topologies --source star.pb --tight-covers --require 3 --require 5 --out incompatible)
expect(incompatible selected_trees 0)
run(2 verify-topologies --source star.pb --tight-covers --require 5 --multiset --samples 9 --result tight)
file(APPEND "${dir}/tight/hierarchy.tsv" "0\t3\n")
run(2 verify-topologies --source star.pb --tight-covers --require 3 --multiset --samples 9 --result tight)
run(2 optimal-topologies --source star.pb --slack --out invalid)
run(2 optimal-topologies --source star.pb --bounded-chart --tight-covers --out invalid)
run(2 optimal-topologies --source star.pb --multiset --out invalid)
run(2 plan-topologies --source star.pb --probes 3 --out invalid)
run(3 optimal-topologies --source star.pb --tight-covers --work 1 --out limited)
if(EXISTS "${dir}/limited" OR EXISTS "${dir}/invalid")
  message(FATAL_ERROR "Published incomplete A3/B3 output")
endif()

# A4/B4. Factor all 15 trees into one unresolved hierarchy, then ask
# the saved grammar for the three resolutions containing the cherry ab.
run(0 optimal-topologies --source star.pb --bounded-chart --grammar --symbolic-replay --out factored)
expect(factored represented_trees 15)
expect(factored replay all_grammar_stars_sankoff)
expect(factored examined 1)
run(0 verify-topologies --source star.pb --bounded-chart --grammar --symbolic-replay --result factored)
set(program --source star.pb --grammar factored/grammar.tsv)
run(0 query-grammar ${program} --require 3 --samples 5 --seed 71 --out conditioned)
expect(conditioned distinct_topologies 3)
expect(conditioned samples 5)
run(0 verify-grammar ${program} --require 3 --samples 5 --seed 71 --result conditioned)
run(0 query-grammar ${program} --require 3 --require 5 --samples 5 --out impossible)
expect(impossible distinct_topologies 0)
expect(impossible samples 0)
run(0 query-grammar ${program} --contains member --out partial)
expect(partial distinct_topologies 0)
run(2 verify-grammar ${program} --require 3 --samples 5 --seed 70 --result conditioned)
run(3 query-grammar ${program} --work 1 --out limited)
run(2 optimal-topologies --source star.pb --bounded-chart --symbolic-replay --out invalid)
run(2 plan-topologies --source star.pb --repack --out invalid)
run(2 plan-topologies --source star.pb --target --out invalid)
run(2 symbolic-topologies --source star.pb --release 1 --samples 2 --out invalid)
file(APPEND "${dir}/factored/grammar.tsv" "5\tchoice\tf\t4,4\n")
run(2 query-grammar ${program} --out invalid)
run(2 verify-topologies --source star.pb --bounded-chart --grammar --symbolic-replay --result factored)
if(EXISTS "${dir}/limited" OR EXISTS "${dir}/invalid" OR EXISTS "${dir}/impossible/sample.pb")
  message(FATAL_ERROR "Published incomplete A4/B4 output or sampled an empty family")
endif()

# A5/B5. All four tips are interchangeable for scoring. The chart emits
# one REFINE without allocating subset cells or a binary product DAG.
run(0 optimal-topologies --source star.pb --direct --factor --out direct)
expect(direct represented_trees 15)
expect(direct free_regions 1)
expect(direct table_cells 0)
expect(direct joins 0)
run(0 verify-topologies --source star.pb --direct --factor --result direct)
if(EXISTS "${dir}/direct/topologies.pb" OR EXISTS "${dir}/direct/dag.json")
  message(FATAL_ERROR "Direct chart materialized a binary projection")
endif()
set(program --source star.pb --grammar direct/grammar.tsv)
run(0 factor-grammar ${program} --out compressed)
expect(compressed represented_trees 15)
expect(compressed global_coverage OFF)
run(0 verify-factor ${program} --result compressed)
run(0 query-grammar --source star.pb --grammar compressed/grammar.tsv --require 3 --out restricted)
expect(restricted distinct_topologies 3)
run(2 factor-grammar ${program} --require 3 --out invalid)
run(2 optimal-topologies --source star.pb --factor --out invalid)
run(2 optimal-topologies --source star.pb --direct --joint --out invalid)
run(2 plan-topologies --source star.pb --joint --out invalid)
run(2 plan-topologies --source star.pb --residual --out invalid)
run(3 optimal-topologies --source star.pb --direct --work 1 --out limited)
file(APPEND "${dir}/direct/grammar.tsv" "x")
run(2 verify-topologies --source star.pb --direct --factor --result direct)
run(2 verify-factor ${program} --result compressed)
if(EXISTS "${dir}/invalid" OR EXISTS "${dir}/limited")
  message(FATAL_ERROR "Published incomplete A5/B5 output")
endif()

# A6/B6. A frontier derives every constraint from a verified witness.
run(2 plan-topologies --source star.pb --frontier --out invalid)
run(2 plan-topologies --source star.pb --reuse direct --out invalid)
run(2 plan-topologies --source star.pb --pairs 1 --out invalid)
run(2 plan-topologies --source star.pb --partitioned --out invalid)
run(2 plan-topologies --source star.pb --multiset --out invalid)
run(2 plan-topologies --source star.pb --certificate direct --frontier --pairs 0 --out invalid)
run(2 plan-topologies --source star.pb --certificate direct --frontier --partitioned --out invalid)
run(2 optimal-topologies --source star.pb --direct --frontier --out invalid)
run(2 optimal-topologies --source star.pb --direct --reuse direct --out invalid)
if(EXISTS "${dir}/invalid")
  message(FATAL_ERROR "Published incomplete A6/B6 output")
endif()

# A7/B7. Three columns prefer the mutually incompatible cherries ab, ac
# and ad. Each cherry has three completions at score five. Avoiding all
# three leaves six trees, each costing six changes.
string(ASCII
  10 6 8 1 16 1 32 2
  10 15 8 2 16 2 32 3 42 7 8 1 16 1 26 1 2
  10 8 8 3 16 2 24 1 32 4
  10 24 8 4 16 3 32 5 42 7 8 2 16 1 26 1 2 42 7 8 3 16 1 26 1 2
  10 8 8 5 16 3 24 1 32 6
  10 15 8 6 16 4 32 7 42 7 8 2 16 1 26 1 2
  10 17 8 7 16 4 24 1 32 8 42 7 8 3 16 1 26 1 2
  18 2 8 1 18 2 8 2 18 2 8 3 18 2 8 4
  18 5 8 5 18 1 97 18 5 8 6 18 1 98
  18 5 8 7 18 1 99 18 5 8 8 18 1 100
  26 1 82 34 3 67 67 67 fixture)
file(WRITE "${dir}/triangle.pb" "${fixture}")
run(0 certify --source triangle.pb --out triangle)
set(pair_args --source triangle.pb --certificate triangle --frontier --pairs 1)
set(refined ${pair_args} --adaptive 4 --partitioned --multiset)
run(0 plan-topologies ${refined} --out adaptive)
run(0 verify-plan ${refined} --result adaptive)
file(READ "${dir}/adaptive/adaptive.json" report)
foreach(key IN ITEMS roots splits candidates nodes rejected open max_cells score trees residual)
  string(JSON ${key} GET "${report}" "${key}")
endforeach()
if(NOT "${roots},${splits},${candidates},${nodes},${rejected},${open},${max_cells},${score},${trees},${residual}"
    STREQUAL "1,3,6,7,1,3,4,5,9,9")
  message(FATAL_ERROR "Unexpected triangle decomposition ${report}")
endif()
file(READ "${dir}/adaptive/bounds.tsv" bounds)
if(NOT bounds MATCHES "h3[+]2[+]1=1")
  message(FATAL_ERROR "Expected a joint triangle bound")
endif()
run(2 plan-topologies --source triangle.pb --certificate triangle --frontier --adaptive 1 --out invalid)
run(2 plan-topologies ${pair_args} --adaptive 0 --out invalid)
run(2 verify-plan ${pair_args} --partitioned --multiset --result adaptive)
file(APPEND "${dir}/adaptive/lookahead.tsv" "x")
run(2 verify-plan ${refined} --result adaptive)
if(EXISTS "${dir}/invalid")
  message(FATAL_ERROR "Published incomplete A7/B7 output")
endif()

# A8/B8. Stop after the first cherry and continue from the verified
# partition. The second question splits nine optimal trees into 3+3+3.
set(one_step ${pair_args} --adaptive 1 --partitioned --multiset)
run(0 plan-topologies ${one_step} --out one_step)
run(0 verify-plan ${one_step} --result one_step)
file(READ "${dir}/one_step/RESULT.json" base_plan)
file(READ "${dir}/one_step/adaptive.tsv" seeds)
string(SHA256 pin "${base_plan}${seeds}")
set(extended --source triangle.pb --certificate triangle --frontier --reuse one_step
    --extend "${pin}" --focus 2,3 --partitioned --multiset)
run(0 plan-topologies ${extended} --out extended)
run(0 verify-plan ${extended} --result extended)
file(READ "${dir}/extended/extension.json" report)
foreach(key IN ITEMS roots splits candidates proofs open score trees residual)
  string(JSON ${key} GET "${report}" "${key}")
endforeach()
if(NOT "${roots},${splits},${candidates},${proofs},${open},${score},${trees},${residual}"
    STREQUAL "2,1,2,6,3,5,9,15")
  message(FATAL_ERROR "Unexpected continued triangle decomposition ${report}")
endif()
file(APPEND "${dir}/extended/questions.tsv" "x")
run(2 verify-plan ${extended} --result extended)

# A9/B9. The two remaining cherries cannot coincide. Avoiding both
# loses all six trees on that side, but neither answer alone is forced.
set(pair_pass ${extended} --propagate --pair-focus 3)
run(0 plan-topologies ${pair_pass} --out propagated)
run(0 verify-plan ${pair_pass} --result propagated)
file(READ "${dir}/propagated/cross.tsv" cells)
if(NOT cells MATCHES "2\t1\t2\t0\t3\t3\t6\t0\t7\t8\t9\t8\n$")
  message(FATAL_ERROR "Unexpected pair counts or rejections ${cells}")
endif()
run(2 verify-plan ${extended} --result propagated)
run(2 plan-topologies ${extended} --propagate --pair-focus 1 --out invalid)

# A10/B10. Enforcing the excluded joint absence recovers three disjoint
# groups of three optima without any further clade questions.
set(evidence "")
foreach(file IN ITEMS RESULT.json propagation.json rounds.tsv deductions.tsv cross.tsv best.tsv variants.tsv common.tsv)
  file(READ "${dir}/propagated/${file}" part)
  string(APPEND evidence "${part}")
endforeach()
string(SHA256 inherited_pin "${evidence}")
set(disjoint --source triangle.pb --certificate triangle --frontier --reuse propagated
    --extend "${inherited_pin}" --disjoint --partitioned --multiset)
run(0 plan-topologies ${disjoint} --out boxes)
run(0 verify-plan ${disjoint} --result boxes)
file(READ "${dir}/boxes/disjoint.json" report)
foreach(key IN ITEMS roots clauses boxes tests open initial inherited residual score trees)
  string(JSON ${key} GET "${report}" "${key}")
endforeach()
if(NOT "${roots},${clauses},${boxes},${tests},${open},${initial},${inherited},${residual},${score},${trees}"
    STREQUAL "2,1,3,0,3,15,9,9,5,9")
  message(FATAL_ERROR "Unexpected disjoint pair count ${report}")
endif()
# A11/B11. The three live boxes become separate roots. Their original
# seed numbers remain available even though there are no clauses to replay.
set(evidence "")
foreach(file IN ITEMS RESULT.json disjoint.json boxes.tsv trials.tsv visits.tsv best.tsv variants.tsv common.tsv)
  file(READ "${dir}/boxes/${file}" part)
  string(APPEND evidence "${part}")
endforeach()
string(SHA256 boxes_pin "${evidence}")
set(resume --source triangle.pb --certificate triangle --frontier --reuse boxes
    --extend "${boxes_pin}" --resume-boxes --partitioned --multiset)
run(0 plan-topologies ${resume} --out resumed)
run(0 verify-plan ${resume} --result resumed)
file(READ "${dir}/resumed/disjoint.json" report)
foreach(key IN ITEMS schema roots clauses open initial residual score trees)
  string(JSON ${key} GET "${report}" "${key}")
endforeach()
if(NOT "${schema},${roots},${clauses},${open},${initial},${residual},${score},${trees}"
    STREQUAL "larch3.continuation.v1,3,0,3,9,9,5,9")
  message(FATAL_ERROR "Unexpected continued count ${report}")
endif()
run(2 plan-topologies ${resume} --focus 4 --out invalid)
run(2 plan-topologies ${resume} --priority 1/2,1/2 --out invalid)
# A12/B12. Check a second continuation, including explicit ancestry
# and the input schedule in the premise. Preserve all nine labeled trees.
set(evidence "")
foreach(file IN ITEMS RESULT.json disjoint.json boxes.tsv trials.tsv visits.tsv best.tsv variants.tsv common.tsv schedule.tsv local.tsv)
  file(READ "${dir}/resumed/${file}" part)
  string(APPEND evidence "${part}")
endforeach()
string(SHA256 continued_pin "${evidence}")
set(continued --source triangle.pb --certificate triangle --frontier --reuse resumed
    --extend "${continued_pin}" --continue-boxes --partitioned --multiset)
run(0 plan-topologies ${continued} --out continued)
run(0 verify-plan ${continued} --result continued)
file(READ "${dir}/continued/disjoint.json" report)
foreach(key IN ITEMS schema roots open residual score trees)
  string(JSON ${key} GET "${report}" "${key}")
endforeach()
if(NOT "${schema},${roots},${open},${residual},${score},${trees}"
    STREQUAL "larch3.continuation.v2,3,3,9,5,9")
  message(FATAL_ERROR "Unexpected second continuation ${report}")
endif()
run(2 plan-topologies ${continued} --reserve-tests 2 --out invalid)
run(2 plan-topologies ${continued} --chart-split --out invalid)
# A13/B13. Consume v2 with all thirteen core files. Check the loose
# bound against a separately scored optimum, including all tied trees.
set(evidence "")
foreach(file IN ITEMS RESULT.json disjoint.json boxes.tsv trials.tsv visits.tsv best.tsv variants.tsv common.tsv
    schedule.tsv local.tsv passes.tsv conditional.tsv inside.tsv)
  file(READ "${dir}/continued/${file}" part)
  string(APPEND evidence "${part}")
endforeach()
string(SHA256 next_pin "${evidence}")
set(next --source triangle.pb --certificate triangle --frontier --reuse continued
    --extend "${next_pin}" --continue-boxes --partitioned --multiset)
set(response ${next} --local-focus 1,2,3 --responses)
run(0 plan-topologies ${response} --out response)
run(0 verify-plan ${response} --result response)
file(READ "${dir}/response/disjoint.json" report)
foreach(key IN ITEMS profile_upper optimal_upper score trees)
  string(JSON ${key} GET "${report}" "${key}")
endforeach()
if(NOT "${profile_upper},${optimal_upper},${score},${trees}" STREQUAL "9,9,5,9")
  message(FATAL_ERROR "Response bound lost a tied optimum ${report}")
endif()
file(APPEND "${dir}/response/response.tsv" "x")
run(2 verify-plan ${response} --result response)
# Empty question menus leave each parent in place.
set(chain ${next} --split-focus 1,2,3 --absence-prefix 4)
run(0 plan-topologies ${chain} --out chain)
run(0 verify-plan ${chain} --result chain)
file(APPEND "${dir}/chain/absence.tsv" "x")
run(2 verify-plan ${chain} --result chain)
run(2 plan-topologies ${next} --responses --out invalid)
run(2 plan-topologies ${next} --reverse-delete --out invalid)
run(2 plan-topologies ${next} --regions --exact-marks --out invalid)
run(2 plan-topologies ${next} --regions --witnesses --out invalid)
run(2 plan-topologies ${next} --blocks --witnesses --out invalid)
run(2 plan-topologies ${next} --regions --distinguish --capacity --out invalid)
run(2 plan-topologies ${next} --regions --distinguish --exact-marks --mixed --out invalid)
run(2 plan-topologies ${next} --blocks --interfaces --local-focus 1 --witnesses --spectrum --out invalid)
run(2 plan-topologies ${next} --regions --distinguish --condition-probes --out invalid)
run(2 plan-topologies ${next} --blocks --interfaces --local-focus 1 --coarsen --out invalid)
run(2 plan-topologies ${next} --distinguish --out invalid)
run(2 plan-topologies ${next} --overlaps --out invalid)
run(2 plan-topologies ${next} --blocks --interfaces --out invalid)
run(2 plan-topologies ${next} --interfaces --local-focus 1 --out invalid)
run(2 plan-topologies ${next} --regions --blocks --distinguish --out invalid)
run(2 plan-topologies ${response} --if-better --out invalid)
run(2 plan-topologies ${response} --focus 1 --absence-prefix 1 --out invalid)
run(2 plan-topologies ${next} --focus 1 --absence-prefix 0 --out invalid)
run(2 plan-topologies ${next} --pair-focus 1 --absence-prefix 4 --out invalid)
run(2 plan-topologies ${next} --split-focus 1 --absence-prefix 33 --out invalid)
run(2 plan-topologies ${chain} --chart-split --out invalid)
file(APPEND "${dir}/continued/passes.tsv" "x")
run(2 plan-topologies ${next} --out invalid)
run(2 verify-plan ${continued} --result continued)
file(APPEND "${dir}/resumed/schedule.tsv" "x")
run(2 verify-plan ${resume} --result resumed)
run(2 plan-topologies ${continued} --out invalid)
file(APPEND "${dir}/boxes/boxes.tsv" "x")
run(2 plan-topologies ${resume} --out invalid)
run(2 verify-plan ${disjoint} --result boxes)
file(APPEND "${dir}/propagated/variants.tsv" "x")
run(2 verify-plan ${pair_pass} --result propagated)
run(2 plan-topologies ${disjoint} --out invalid)

# With two cherries already banned, the third becomes compulsory.
# The second round must agree with the exact nine-tree optimum.
set(two_steps ${pair_args} --adaptive 2 --partitioned --multiset)
run(0 plan-topologies ${two_steps} --out two_steps)
run(0 verify-plan ${two_steps} --result two_steps)
file(READ "${dir}/two_steps/RESULT.json" base_plan)
file(READ "${dir}/two_steps/adaptive.tsv" seeds)
string(SHA256 next_pin "${base_plan}${seeds}")
set(repeated --source triangle.pb --certificate triangle --frontier --reuse two_steps
    --extend "${next_pin}" --focus 5 --partitioned --multiset --propagate)
run(0 plan-topologies ${repeated} --out repeated)
run(0 verify-plan ${repeated} --result repeated)
file(READ "${dir}/repeated/propagation.json" report)
foreach(key IN ITEMS rounds reductions cuts questions open score trees residual)
  string(JSON ${key} GET "${report}" "${key}")
endforeach()
if(NOT "${rounds},${reductions},${cuts},${questions},${open},${score},${trees},${residual}"
    STREQUAL "4,1,1,1,3,5,9,9")
  message(FATAL_ERROR "Unexpected propagation ${report}")
endif()
file(APPEND "${dir}/one_step/adaptive.tsv" "x")
run(2 plan-topologies ${extended} --out invalid)
if(EXISTS "${dir}/invalid")
  message(FATAL_ERROR "Published extension with a changed premise")
endif()
