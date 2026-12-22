# An exterior class may contain distinct response witnesses. Its graph is
# explicitly marked and cannot be replayed as a raw-state certificate.
file(WRITE "${dir}/fixed-menu.list" "base.tsv\nbase.tsv\n")
set(fixed_args --source refinements/sample.pb --menus fixed-menu.list)
run(0 symbolic-topologies ${fixed_args} --compact --out compact-menu)
expect(compact-menu score 0)
expect(compact-menu named_count 1)
expect(compact-menu schema larch3.restricted-menu-repricing.v1)
run(0 verify-symbolic ${fixed_args} --compact --result compact-menu)
run(2 verify-symbolic ${fixed_args} --result compact-menu)
run(2 symbolic-topologies ${fixed_args} --compact --iterations 2 --out invalid)
run(2 symbolic-topologies ${fixed_args} --compact --directed --out invalid)
run(3 symbolic-topologies ${fixed_args} --compact --work 10 --out limited)
file(APPEND "${dir}/compact-menu/restricted.tsv" "6\tf\t2\t2/5\n")
run(2 verify-symbolic ${fixed_args} --compact --result compact-menu)

# Three incompatible binary cherries. Nine of fifteen rooted topologies
# tie at score five. Distinct responses at the root must merge on price.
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
file(WRITE "${dir}/price-profiles.pb" "${fixture}")
file(WRITE "${dir}/profiles.tsv" "state\tmask\tnamed_count\tchildren\n0\t1\t1\t-\n1\t2\t1\t-\n2\t3\t1\t0/1\n3\t4\t1\t-\n4\t5\t1\t0/3\n5\t6\t1\t1/3\n6\t7\t1\t0/5,1/4,2/3\n7\t8\t1\t-\n8\t9\t1\t0/7\n9\ta\t1\t1/7\n10\tb\t1\t0/9,1/8,2/7\n11\tc\t1\t3/7\n12\td\t1\t0/11,3/8,4/7\n13\te\t1\t1/11,3/9,5/7\n14\tf\t1\t0/13,1/12,2/11,3/10,4/9,5/8,6/7\n")
file(WRITE "${dir}/profiles.list" "profiles.tsv\n")
set(profile_args --source price-profiles.pb --menus profiles.list)
run(0 symbolic-topologies ${profile_args} --out raw-profiles)
run(0 symbolic-topologies ${profile_args} --compact --out profiles)
foreach(profile IN ITEMS raw-profiles profiles)
  expect(${profile} score 5)
  expect(${profile} named_count 9)
endforeach()
run(0 verify-symbolic ${profile_args} --compact --result profiles)
file(APPEND "${dir}/profiles.list" "base.tsv\n")
run(2 verify-symbolic ${profile_args} --compact --result profiles)
