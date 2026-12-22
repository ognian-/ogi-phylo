# A, A, C, C, C against a fixed A. Span 7 has two responses, A and AC.
# The old exterior AC cannot distinguish them. Attaching the two C leaves
# in series adds exterior C. Only the AC response pays 2 on that path.
string(ASCII
  10 6 8 1 16 1 32 2
  10 6 8 2 16 2 32 3
  10 8 8 3 16 2 24 1 32 4
  10 14 8 4 16 2 24 2 32 5 42 4 8 1 24 1
  10 14 8 5 16 2 24 3 32 6 42 4 8 1 24 1
  10 14 8 6 16 2 24 4 32 7 42 4 8 1 24 1
  18 2 8 1 18 2 8 2
  18 5 8 3 18 1 97 18 5 8 4 18 1 98
  18 5 8 5 18 1 99 18 5 8 6 18 1 100
  18 5 8 7 18 1 101
  26 1 114 34 1 65 outer)
file(WRITE "${dir}/outer.pb" "${outer}")
file(WRITE "${dir}/stem.tsv"
  "state\tmask\tnamed_count\tchildren\n0\t1\t1\t-\n1\t2\t1\t-\n2\t3\t1\t0/1\n3\t4\t1\t-\n"
  "4\t5\t1\t0/3\n5\t7\t2\t2/3,1/4\n6\t8\t1\t-\n7\t10\t1\t-\n8\t18\t1\t6/7\n"
  "9\t1f\t2\t5/8\n")
file(WRITE "${dir}/outer.tsv" "parent\tleft\tright\nf\t7\t8\n1f\tf\t10\n")
file(WRITE "${dir}/stem.list" "stem.tsv\nouter.tsv\nouter.tsv\n")
set(stem_args --source outer.pb --menus stem.list)
run(0 symbolic-topologies ${stem_args} --compact --out stem-cold)
run(0 symbolic-topologies ${stem_args} --out stem-raw)
run(0 symbolic-topologies ${stem_args} --compact --update-menu --out stem-update)
run(0 verify-symbolic ${stem_args} --compact --update-menu --result stem-update)
foreach(variant stem-cold stem-raw stem-update)
  expect(${variant} named_count 3)
  expect(${variant} score 2)
endforeach()
foreach(file restricted.tsv restricted.pb)
  file(SHA256 "${dir}/stem-cold/${file}" cold)
  file(SHA256 "${dir}/stem-update/${file}" update)
  if(NOT cold STREQUAL update)
    message(FATAL_ERROR "Updated menu differs from full compile")
  endif()
endforeach()
file(READ "${dir}/stem-update/menu-updates.tsv" renewals)
string(FIND "${renewals}" "2\t2\t1\t3\t2\t2\t4\t2\t2\t8\t" changed_outer)
string(FIND "${renewals}" "3\t0\t0\t0\t0\t0\t0\t0\t6\t0\t" no_change)
if(changed_outer EQUAL -1 OR no_change EQUAL -1)
  message(FATAL_ERROR "Wrong invalidation or repeated-menu trace")
endif()
run(2 verify-symbolic ${stem_args} --compact --result stem-update)
run(2 symbolic-topologies ${stem_args} --update-menu --out no-restriction)
run(3 symbolic-topologies ${stem_args} --compact --update-menu --work 10 --out partial-update)
if(EXISTS "${dir}/partial-update")
  message(FATAL_ERROR "Partial menu passed the budget stop")
endif()
file(APPEND "${dir}/stem-update/menu-updates.tsv" "extra\n")
run(2 verify-symbolic ${stem_args} --compact --update-menu --result stem-update)
file(WRITE "${dir}/outer.tsv" "parent\tleft\tright\nf\t7\t8\n")
run(2 verify-symbolic ${stem_args} --compact --update-menu --result stem-update)
