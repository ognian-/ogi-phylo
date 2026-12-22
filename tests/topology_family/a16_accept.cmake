# A single resolved binary witness has no ambiguous swap boundary.
run(0 symbolic-topologies ${exchange_args} --compact --directed --out exchange-directed)
expect(exchange-directed directed_pairs 0)
expect(exchange-directed optimal_trees 1)
run(0 verify-symbolic ${exchange_args} --compact --directed --result exchange-directed)
run(2 verify-symbolic ${exchange_args} --compact --result exchange-directed)
file(APPEND "${dir}/exchange-directed/directed.tsv" "0\t1\t1\n")
run(2 verify-symbolic ${exchange_args} --compact --directed --result exchange-directed)
run(2 symbolic-topologies ${exchange_args} --directed --out bad-directed)
