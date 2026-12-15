# C3 · Widening a verified projection inside Larch3

**The native producer can extend an ordinary proof and continue from its own v5 output.** It preserved the strongest d-series intervals. From three earlier structural receipts, it found higher lower bounds on the same observations. All three fell short of the records established in [E3–E4](flow_intervals.tsv). No new d-series tree was sought here.

[Public commands](../../README.public.md#extend-a-verified-certificate) · [Study inputs](../../../ogi-phylo-results/atg-diverge.J37CS3H5/capped/records/inputs.json) · [Per-run comparison](../../../ogi-phylo-results/atg-diverge.J37CS3H5/capped/records/comparison.tsv) · [Independent replays](../../../ogi-phylo-results/atg-diverge.J37CS3H5/capped/records/receipts.tsv) · [Incremental comparison](../../../ogi-phylo-results/atg-diverge.J37CS3H5/reuse/comparison.tsv)

| Input | Older v2 | From v2 | Gain on input | Short of record | From record v5 | Best tree |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 10,962 | 10,982 | 20 | 17 | 10,999 | 11,870 |
| d3 | 7,771 | 7,806 | 35 | 125 | 7,931 | 9,364 |
| d4 | 10,920 | 10,946 | 26 | 93 | 11,039 | 14,229 |

The v2 runs start from a certified partition, without a mixed recipe. Their budgets allowed four passes at width ten, with 12,000 groups per pass. The record runs used five passes at width sixteen with 24,000 groups. These columns answer different restart questions. The native producer has yet to recover the full historical Python search from the older partitions. The earlier [Python comparisons](flow_bank.md) included additional pools, orders and intermediate restarts.

Each invocation had 120 billion work units, 4 GiB and 480 seconds, starting at graph intake and including the final verifier and publication. Producing the input receipt and running the independent external check are additional costs. On d2, d6, d7, d8 and d10 the verified previous floor stood and there was no qualifying replacement. The audit replayed d5 and d9, already closed. It retained distinct tree and proof owners on d7 and d8.

## What makes a new proof

1. **Revalidate the premises.** The [entry point](../../src/larch3_joint_widen.cpp) takes a named source, optional witness and structural v2, v3 or v5 receipt. The ordinary verifier reconstructs observations, partition, site constraints and any existing packing. Only a verified result reaches [discovery](../../src/topology_certify_wide.cpp). Ordinary verification has no discovery job.
2. **Price the same capacity ledger.** Keep paid rows and all ingredients of paid cuts. Reinsert missing unconditional bridges, clauses and positive-excess weighted rows. The [bounded simplex](../../src/topology_certify_repack.cpp) compresses identical column constraints within a capacity class, stores the active part of the basis inverse and uses a checked warm slate. Numerical prices suggest new inequalities. Integer repair and [exact capacity replay](../../src/topology_certify_hybrid_math.cpp) determine which weights can be used. The existing packing survives an inferior replacement.
3. **Choose projections.** The [separator](../../src/topology_certify_widen.cpp) starts from paid incidence rows and ranked pairs, adds high-conflict blocks, joins overlapping sets and tries two additions together. It rebuilds the observed tuple matrix on every proposed group and eliminates over the binary field. It considers fundamental dependencies and unions with expensive exclusive labels removed. An extension never inherits the earlier debit. The [row builder](../../src/topology_certify_hybrid_rows.cpp) checks the induced support and nullity, including the fixed reference and named representative convention. A pass has an additional 10,000-row emission cap.
4. **Repack with integer cuts.** [Cut discovery](../../src/topology_certify_wide_cuts.cpp) combines up to 48 primitive numerators using moduli 2, 3, 5 and 7, with up to 50 proposals per modulus. Reconstruct the full rounded inequalities before reoptimizing. No cut can contain another cut. On each successful packing, try the [residue DP](../../src/topology_certify_hybrid_dp.cpp) independently modulo 2, 3 and 5 with 4,096 states. Keep only the best completed extra numerator. Round the combined rational value once. A capped DP contributes no bonus.
5. **Publish through the previous format.** The [writer](../../src/topology_certify_wide_write.cpp) emits the selected rows plus indispensable zero-mass ingredients. It remaps indices and preserves the pre-mixing cutoff floor and original seal. The new work counters are reported by the command. The new v5 bytes have to pass ordinary replay and match or exceed the original integer lower bound before no-replace publication. Any metered stop leaves the input intact. A new search can use that receipt as its starting bank.

The ledger argument is in [the mixed proof description](hybrid.md). In particular, even a large incidence nullity costs site capacity through the bridge inequalities. Separate lower bounds on the same cost combine by maximum. Stored physical labels, optimizer prices and forecast probabilities supply no proof premises.

A [separate cut audit](../../../ogi-phylo-results/atg-diverge.J37CS3H5/cuts-dev/README.md) held two fractional solutions fixed. All 600 proposals for d3 and 478 for d4 were violated at those points under independent rational arithmetic. A positive violation alone does not establish that the rounded optimum will increase after reoptimization.

## When search became expensive

An early uncapped d3 run spent over 178,000 pivots and exhausted its work limit without publishing. The final producer limits each solve to 4,096 pivots and at most 3,072 active basis rows. The pivot cap stops numerical search while still permitting exact readback. On the record inputs, d3 and d4 completed six solves apiece. Only one and two, respectively, reached numerical convergence. Those diagnostics say nothing about global optimality. All 78 residue attempts completed across the eight record starts. Only 18 of 45 completed on the three older inputs.

The [reuse check](diverge_reuse.py) held orders, caps, source bytes and receipts fixed. Each iteration now materializes only new primitive rows and cuts. Old cuts keep their coefficient spans when primitive insertions change their ordinals. The cache is private to one verified immutable source and partition. Independent verification rebuilds every paid row.

| Work in billions | Full rebuild | Incremental | Reduction |
|---|---:|---:|---:|
| Eight open record inputs | 51.621 | 48.242 | 6.55% |
| Three older inputs | 26.709 | 24.658 | 7.68% |
| Combined | 78.330 | 72.900 | 6.93% |

All six emitted receipts matched byte for byte. All eleven trials made the same decisions and agreed on the numerical, projection, cut and DP counters. The highest per-call memory peak rose from 92,592,215 to 100,077,335 metered bytes. These are deterministic work comparisons. Clock frequency varied during the study.

Two [additional restarts](../../../ogi-phylo-results/atg-diverge.J37CS3H5/short/) on d3 and d4 used nine narrower passes of 3,600 groups at width sixteen. They again tied the records. The group limit left d3 with no two-block extensions after seed, pair and overlap scans. A useful next experiment would reserve a fraction of each pass for each family and limit admission to a diverse subset of violated rows, while retaining every paid dependency. Measure progress at fixed work with the same starting receipt.

## Reproduction

The first command below replays all distinct lower and tree owners, the three v2 inputs and the six emitted files in 24 fresh processes using the pinned earlier verifier. The second checks the incremental archive. The third rebuilds the eleven outputs with a new executable, including separate verification of every published proof. Run from the checkout with the companion results repository present.

~~~sh
A=../ogi-phylo-results
Q=$A/atg-diverge.J37CS3H5
D=$(mktemp -d)
python3 -B docs/atg/diverge_records.py "$A" "$D/check" --check
python3 -B docs/atg/diverge_reuse.py "$A" "$Q/reuse" >"$D/archive.tsv"
python3 -B docs/atg/diverge_reuse.py "$A" "$D/rerun" --binary build/larch3 >"$D/run.tsv"
cmp "$D/archive.tsv" "$D/run.tsv"
~~~

The [unit and end-to-end checks](../../tests/topology_certify/wide_cli.py) include a generated improvement from 19 to 28, a v5 restart, zero-mass dependencies, pinned witnesses, altered inputs, full work accounting, one-unit-short publication and no-overwrite behavior.
