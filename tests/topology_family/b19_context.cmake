# The mutation-free four-tip panel has exactly one class per span.
set(separation_args ${rectangle_args} --shared-sides --separators)
run(0 symbolic-topologies ${separation_args} --out separators)
run(0 verify-symbolic ${separation_args} --result separators)
expect(separators classes 15)
expect(separators class_pairs 0)
expect(separators named_count 15)
file(APPEND "${dir}/separators/separators.tsv" "0\t1\n")
run(2 verify-symbolic ${separation_args} --result separators)
run(2 symbolic-topologies ${rectangle_args} --separators --out no-sharing)
run(2 symbolic-topologies ${identity_args} --separators --out updated-separators)
run(2 symbolic-topologies ${rectangle_args} --shared-sides --intersection-sums --out no-base)
run(3 symbolic-topologies ${separation_args} --work 10 --out capped-separators)
if(EXISTS "${dir}/capped-separators")
  message(FATAL_ERROR "Partial separator artifact escaped")
endif()

# Repeat the incomparable-language control with intersection sums enabled.
file(WRITE "${dir}/base.tsv" "${base}")
file(WRITE "${dir}/edit.tsv" "${edit}")
run(0 symbolic-topologies ${update_args} --shared-sides --intersection-sums --out intersections)
run(0 verify-symbolic ${update_args} --shared-sides --intersection-sums --result intersections)
expect(intersections retained 1)
expect(intersections gained 1)
expect(intersections lost 1)
expect(intersections common_embedded_pairs 2)
expect(intersections common_direct_pairs 0)
run(2 verify-symbolic ${update_args} --shared-sides --result intersections)

set(display_args --source cover.pb --contexts --generators --support)
foreach(mode IN ITEMS stream-suffix batch-suffix)
  run(0 count-topologies ${display_args} --${mode} --out ${mode})
  run(0 verify-count ${display_args} --${mode} --result ${mode})
  expect(${mode} distinct_topologies 6)
  expect(${mode} routes 10)
  file(READ "${dir}/${mode}/support.tsv" rows)
  if(NOT rows STREQUAL cover_rows)
    message(FATAL_ERROR "Incorrect demand-filtered display support")
  endif()
  run(2 verify-count ${display_args} --result ${mode})
  run(2 count-topologies --source cover.pb --contexts --${mode} --out missing-generators)
endforeach()
run(2 count-topologies ${display_args} --stream-suffix --batch-suffix --out both-schedules)

# Two named AB-C interiors, both costing 1. The source observations are
# A,A,C,A,C. A missing sibling rejects a swapped interior even though both
# complete trees still cost 2. Context rejection alone cannot prune by price.
string(ASCII
  10 6 8 1 16 1 32 2
  10 6 8 2 16 2 32 3
  10 8 8 3 16 2 24 1 32 4
  10 14 8 4 16 2 24 2 32 5 42 4 8 1 24 1
  10 8 8 5 16 2 24 3 32 6
  10 14 8 6 16 2 24 4 32 7 42 4 8 1 24 1
  18 2 8 1 18 2 8 2
  18 5 8 3 18 1 97 18 5 8 4 18 1 98
  18 5 8 5 18 1 99 18 5 8 6 18 1 100
  18 5 8 7 18 1 101
  26 1 114 34 1 65 swaps)
file(WRITE "${dir}/swaps.pb" "${swaps}")
file(WRITE "${dir}/swaps.tsv"
  "state\tmask\tnamed_count\tchildren\n0\t1\t1\t-\n1\t2\t1\t-\n2\t3\t1\t0/1\n3\t4\t1\t-\n"
  "4\t5\t1\t0/3\n5\t7\t1\t2/3\n6\t7\t1\t1/4\n7\t8\t1\t-\n8\tf\t1\t5/7\n"
  "9\t10\t1\t-\n10\t17\t1\t6/9\n11\t1f\t1\t8/9\n12\t1f\t1\t7/10\n")
set(swap_args --source swaps.pb --rectangles swaps.tsv --shared-sides --separators)
run(0 symbolic-topologies ${swap_args} --out swaps)
run(0 verify-symbolic ${swap_args} --result swaps)
expect(swaps named_count 2)
expect(swaps score 2)
expect(swaps classes 12)
expect(swaps class_pairs 1)
expect(swaps prefix_joins 1)
expect(swaps complete_joins 2)
file(READ "${dir}/swaps/separators.tsv" swap_steps)
string(FIND "${swap_steps}" "5\t6\tcomplete\t3\t-\t-\t11\t2\t2\n" end_row)
if(end_row EQUAL -1)
  message(FATAL_ERROR "Incorrect tied physical swap")
endif()
file(APPEND "${dir}/swaps/classes.tsv" "extra\n")
run(2 verify-symbolic ${swap_args} --result swaps)
