# When the next receipt cannot possibly replay

The [earlier audit](response_audit.md#the-transfer-run-that-exceeded-its-reservation) found an expensive boundary case in joint search. A proof left three units in the internal replay budget. The next three improvements cost 745,591 units to turn into receipts. All three failed at the file read.

The [joint controller](../../src/larch3_joint.cpp) now offers `--proof-preflight`. Use it with either the per-call `--verify-work` or the lifetime `--verify-total-work` cap. It applies to fresh ordinary proofs in shared and unshared search. Imported evidence and G4 retain their independent replay contracts. Default runs follow the earlier scheduling rules.

## The necessary cost

For a successful ordinary file replay on a reference of length \(S\), the native work meter must charge at least

\[
  M(S) = 1 + 2(64+64) + S + 2S + 3S = 257 + 6S.
\]

* [Joint replay](../../src/larch3_joint_proof.cpp) calls [the file verifier](../../src/larch3_topology_certify.cpp). The [file reader](../../src/topology_certify_verify.cpp) charges one unit and then the full byte count. The [frame parser](../../src/topology_certify_verify_internal.hpp) charges each line again, including its delimiter. A verified identity needs both 64-character hexadecimal digests. A receipt lacking identity can only be unresolved.
* [Leaf collection and census](../../src/larch3_topology_bound.cpp) examine every reference position. Let \(B\) and \(P\) be the byte lengths of the observation basis and its reference prefix. The two mandatory census charges are \(B+S\) and \(B+P+S\), with \(B\ge P\ge S\). The formula leaves out graph traversal, variable fields, observations beyond the reference, witness scoring and all proof-specific work.
* The controller reads the [checked tree profile](../../src/larch3_joint_profile.cpp), whose [literal score vector](../../src/topology_certify_block_witness.cpp) has one entry per original reference site, including constant positions. Candidates must share the same named observations and reference. No new graph traversal or proof construction is needed.

This is a work bound for the current ordinary **file** verification path. It gives no parsimony bound. A change to identity encoding, metering, census, or an in-memory replay path would require reviewing it.

## Admission and evidence

An attempt with less than \(M(S)\) available cannot earn credit. Equality still permits an attempt. After checking exhausted pools, the controller compares the smaller of the remaining replay budget and the per-call limit with \(M(S)\). A rejected attempt records `proof_skip` with `stop=verify_preflight`, the effective allowance, the minimum and both cumulative debits. It writes no proof directory, spends neither pool and contributes no guidance, lower bound or certified upper. Search may still improve the independently checked tree.

With `--proof-reserve`, a call affordable only by dipping into the final reserve is deferred. The controller checks again for the final call. The same test precedes optional alternative selection and discovery planning. [Regression tests](../../tests/topology_certify/obligation.py) check the threshold on both sides, a final reserved call, an unshared per-call cap, unchanged ample guidance and the independent prior and G4 paths.

## Historical opportunity

The [inventory](../../../ogi-phylo-results/atg-adapt.WyorJsxv/gate/study/affected.tsv) checks every ledger in the three completed [schedule panels](response_schedule.md) against its original table and external replay record. It excludes the separate rejected launch. Each action includes a full four-round continuation. These counts include actions bought for diagnosis after the prospective queues had finished.

| Panel | Actions | Affected actions | Attempts below minimum | Production spent below minimum |
|---|---:|---:|---:|---:|
| Original donor law | 1,440 | 93 | 200 | 49,804,287 |
| Three flips | 384 | 14 | 31 | 7,711,269 |
| Two jobs per round | 384 | 21 | 64 | 15,930,843 |
| Total | 2,208 | 128 | 295 | 73,446,399 |

Each of the 295 attempts spent one additional internal replay unit. None earned credit. Across the complete menus this accounts for 3.58% of proof production and 0.45% of total native work. This inventory does not reprice any earlier prospective decision.

## New paired executions

The [driver](adapt_gate.py) launches each action with preflight off and on, alternating which runs first. It uses the original pinned inputs, order, seed, producer and proof budgets, with a new binary and external replayer. It reconciles the actual meters, verified evidence, witness hashes and committed score trajectories. The [three-flip comparison](../../../ogi-phylo-results/atg-adapt.WyorJsxv/gate/study/pairs.tsv) includes all 14 affected actions and one ample control, test-000/0-graft. The [extension](../../../ogi-phylo-results/atg-adapt.WyorJsxv/gate/extended/pairs.tsv) covers the other 114 affected actions.

On test-006/0-packed, \(S=59\) gives a minimum of 611. The initial replay left seven units with preflight off and five with it on, compared with three in the original archive. Receipt timing fields change byte lengths. The new comparison reproduced the exact production reduction from 993,562 to 247,971, saving 745,591 units. Both runs ended at a checked 244 with no certified interval. A separate sensitivity tightened the per-call cap to 6,999,997 so the first replay had to leave at least three units. Both sides left five and the same production saving recurred. This sensitivity is excluded from the panel totals.

On the 128 actions selected by the historical inventory, both arms matched every archived witness hash, score trajectory, credited receipt count and final bracket. The following totals exclude the ample control and the sensitivity.

| Panel | Attempts off → on | Credited each | Production off → on | Native work saved |
|---|---:|---:|---:|---:|
| Original donor law | 367 → 167 | 74 | 91,346,051 → 41,541,017 | 49,805,142 |
| Three flips | 61 → 30 | 16 | 15,177,390 → 7,466,121 | 7,711,285 |
| Two jobs per round | 105 → 41 | 20 | 26,128,229 → 10,197,386 | 15,930,911 |
| Total | 533 → 238 | 110 | 132,651,670 → 59,204,524 | 73,447,338 |

Total native work fell from 1,363,923,155 to 1,290,475,817, a 5.39% reduction on this selected subset. Eight original-law actions had different below-minimum production charges in the new control than in the old ledger. Even though the aggregate count stayed at 295, the fresh production saving of 73,447,146 differs from the historical inventory by 747.

The ample control replayed all four receipts on each side and retained the interval [139, 363]. Host frequency varied sharply during the extension. These comparisons report charged native work. They do not measure throughput or the effect of spending saved work on additional candidates.

## Reproduction

The following checks reconstruct the exported tables from the saved runs. To repeat the native launches, use new output directories and replace `--check` with `--binary /path/to/larch3 --cpus 6,7`, selecting available CPUs on the host. The archived tables and inputs remain fixed. Timing-dependent byte widths can affect the measurements.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-response.ipIBLdJA
G=../ogi-phylo-results/atg-adapt.WyorJsxv/gate
python3 -B docs/atg/adapt_gate.py "$Q" "$G/study" --check
python3 -B docs/atg/adapt_gate.py "$Q" "$G/extended" --extend --check
python3 -B tests/topology_certify/obligation.py "$G/study/larch3"
~~~
