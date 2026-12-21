# The compact arm must not build the exterior Fitch chart, even when
# preserving all original zero-change binary splits on identical tips.
run(0 symbolic-topologies ${exchange_args} --compact --out exchange-compact)
expect(exchange-compact exterior_pairs 0)
expect(exchange-compact optimal_trees 1)
expect(exchange-compact states 7)
expect(exchange-compact messages 3)
expect(exchange-compact response_vectors 0)
run(0 verify-symbolic ${exchange_args} --compact --result exchange-compact)
run(2 verify-symbolic ${exchange_args} --result exchange-compact)
file(APPEND "${dir}/exchange-compact/messages.tsv" "0xf\t6\t\t3\t3\t3\n")
run(2 verify-symbolic ${exchange_args} --compact --result exchange-compact)
run(2 symbolic-topologies --source refinements/sample.pb --compact --out invalid)
