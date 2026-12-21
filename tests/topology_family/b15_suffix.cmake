# After one slot, owners 13 and 16 jointly cover 17. On the right
# they permit {star,AC}, {AB,AC}, {star,AB} respectively. Neither of
# the first two owners alone accepts both choices of the third.
string(ASCII
  26 3 114 101 102 34 1 65
  18 5 8 1 18 1 97 18 5 8 2 18 1 98 18 5 8 3 18 1 99
  18 5 8 4 18 1 100 18 5 8 5 18 1 101 18 5 8 6 18 1 102
  18 2 8 7 18 2 8 8 18 2 8 9 18 2 8 10 18 2 8 11 18 2 8 12
  18 2 8 13 18 2 8 14 18 2 8 15 18 2 8 16 18 2 8 17 18 2 8 18
  10 6 8 1 16 7 32 1
  10 8 8 2 16 7 24 1 32 2
  10 8 8 3 16 7 24 2 32 3
  10 6 8 4 16 8 32 1
  10 8 8 5 16 8 24 1 32 2
  10 6 8 6 16 9 32 8
  10 8 8 7 16 9 24 1 32 3
  10 6 8 8 16 10 32 4
  10 8 8 9 16 10 24 1 32 5
  10 8 8 10 16 10 24 2 32 6
  10 6 8 11 16 11 32 4
  10 8 8 12 16 11 24 1 32 6
  10 6 8 13 16 12 32 11
  10 8 8 14 16 12 24 1 32 5
  10 6 8 15 16 13 32 7
  10 6 8 16 16 13 32 9
  10 8 8 17 16 13 24 1 32 10
  10 8 8 18 16 13 24 1 32 12
  10 6 8 19 16 14 32 4
  10 8 8 20 16 14 24 1 32 5
  10 6 8 21 16 15 32 14
  10 8 8 22 16 15 24 1 32 6
  10 6 8 23 16 16 32 7
  10 6 8 24 16 16 32 9
  10 8 8 25 16 16 24 1 32 15
  10 8 8 26 16 16 24 1 32 12
  10 6 8 27 16 17 32 7
  10 8 8 28 16 17 24 1 32 10
  10 8 8 29 16 17 24 1 32 15
  10 6 8 30 16 18 32 13
  10 6 8 31 16 18 32 16
  10 6 8 32 16 18 32 17 cover_bytes)
file(WRITE "${dir}/cover.pb" "${cover_bytes}")
run(0 count-topologies --source cover.pb --support --suffix --out single-product)
expect(single-product max_prefix 2)
run(0 count-topologies --source cover.pb --support --suffix --cover --out cover)
expect(cover distinct_topologies 6)
expect(cover routes 10)
expect(cover max_prefix 1)
file(READ "${dir}/cover/support.tsv" cover_rows)
if(NOT cover_rows STREQUAL "3\t3\t4\n7\t6\t10\n18\t2\t3\n28\t2\t4\n38\t6\t10\n")
  message(FATAL_ERROR "Unexpected support after union coverage")
endif()
run(0 verify-count --source cover.pb --support --suffix --cover --result cover)
run(2 verify-count --source cover.pb --support --suffix --result cover)
run(2 count-topologies --source cover.pb --cover --out invalid-mode)
run(2 count-topologies --source cover.pb --suffix --cover --cover --out invalid-mode)
