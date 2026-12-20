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
