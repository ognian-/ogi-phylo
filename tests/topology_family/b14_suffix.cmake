# Two three-tip slots. Parent 2 requires the left star, parent 3 the right.
# Both can display star/star. Neither can display cherry/cherry.
string(ASCII
  26 3 114 101 102 34 1 65
  18 5 8 10 18 1 97 18 5 8 11 18 1 98 18 5 8 12 18 1 99
  18 5 8 13 18 1 100 18 5 8 14 18 1 101 18 5 8 15 18 1 102
  18 2 8 1 18 2 8 2 18 2 8 3 18 2 8 4 18 2 8 5
  18 2 8 6 18 2 8 7 18 2 8 8 18 2 8 9
  10 6 8 1 16 1 32 2
  10 6 8 2 16 1 32 3
  10 6 8 3 16 2 32 4
  10 8 8 4 16 2 24 1 32 5
  10 8 8 5 16 2 24 1 32 7
  10 6 8 6 16 3 32 4
  10 6 8 7 16 3 32 6
  10 8 8 8 16 3 24 1 32 5
  10 6 8 9 16 4 32 10
  10 8 8 10 16 4 24 1 32 11
  10 8 8 11 16 4 24 2 32 12
  10 6 8 12 16 5 32 13
  10 8 8 13 16 5 24 1 32 14
  10 8 8 14 16 5 24 2 32 15
  10 6 8 15 16 6 32 8
  10 8 8 16 16 6 24 1 32 12
  10 6 8 17 16 7 32 9
  10 8 8 18 16 7 24 1 32 15
  10 6 8 19 16 8 32 10
  10 8 8 20 16 8 24 1 32 11
  10 6 8 21 16 9 32 13
  10 8 8 22 16 9 24 1 32 14 suffix_bytes)
file(WRITE "${dir}/suffix.pb" "${suffix_bytes}")
run(0 count-topologies --source suffix.pb --support --out physical)
expect(physical max_prefix 3)
run(0 count-topologies --source suffix.pb --support --suffix --out suffix)
expect(suffix distinct_topologies 3)
expect(suffix routes 4)
expect(suffix max_prefix 2)
file(READ "${dir}/suffix/support.tsv" suffix_rows)
if(NOT suffix_rows STREQUAL "3\t1\t1\n7\t3\t4\n18\t1\t1\n38\t3\t4\n")
  message(FATAL_ERROR "Unexpected support after suffix reduction")
endif()
run(0 verify-count --source suffix.pb --support --suffix --result suffix)
file(APPEND "${dir}/suffix/support.tsv" "x")
run(2 verify-count --source suffix.pb --support --suffix --result suffix)
run(2 count-topologies --source suffix.pb --suffix --proof --out invalid-mode)
run(2 count-topologies --source suffix.pb --suffix --moments --out invalid-mode)
