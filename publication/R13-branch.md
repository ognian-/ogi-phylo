# R13 · Fixed-bank split experiments on d10

## What the comparison measures

The two [R12 continuations](R12.md#integer-search-on-d10) both proved 616. Ordinary search needed 20 leaves and strong splitting needed eight, but their final banks had different rows. To isolate split selection, each new pair reads the same pre-branch 615 receipt together with one final R12 checkpoint. The two completed R12 proofs at 616 supply no premises. We compare policies within a bank. The historical independent proof at **628** remains the d10 reference.

`certify --resume DIR --fixed-bank` requires a replayable native checkpoint and uses the verified starting lower bound as its integer exclusion target. The solver validates the full matrix, discards any old branch prefix and performs one root fit for numerical guidance. It attempts exactly one branching search with no pricing rounds, donor rows, guard generation or outer survivor repair. Only a completed split proof, independently replayed, can raise this endpoint.

The default compact search starts with a deterministic subset of the full bank. It checks each integer survivor against every omitted row and activates **all** violated inequalities before retrying. Each rejected assignment is distinct within the search because all later survivors must pass the newly admitted rows. An assignment passing the full bank terminates the search and provides no bound credit. The full-bank option starts with all rows and bypasses this separation loop. A feasible integer assignment need not correspond to a tree.

The [driver](benchmark-r13-branch.sh) checks identical sources, freezes one copy of both inputs, records all commands and replays each result in a new directory containing only source and proof. The [audit](benchmark-r13-branch-summary.sh) checks the parent, observations, reference, work limits, zero pricing rounds, one fit, identical startup work, root charge, matrix hashes and first-subset hashes. The native solver records up to 64 rejected assignment hashes for cross-arm comparisons. These identify complete vectors of 32-bit coordinates on the benchmark machine. Hashes provide no proof credit.

Branch work includes trial LPs, exact child checks and any compact repairs. Total work in the exclusion rate includes generation and the producer's verification meter. The fresh standalone replay is reported separately. An exclusion rate counts assignments rejected by the frozen system, so it can also reflect a weaker initial subset. The primary metric remains the independently verified endpoint. For equal completed proofs, compare work and serialized leaves.

## Matched outcomes

The [paired measurements](R13-branch.tsv) and [full run archive](../../ogi-phylo-results/larch3-r13.0nYf7N7K/d10/) give ordinary and strong results in that order. Branch work is in millions of charged units. A dash means no new split proof was produced. Every independently verified upper bound is 629.

| Input bank | Full / starting rows | Initial LB | Verified LB | New leaves | Branch work | Full-bank rejections |
|---|---:|---:|---:|---:|---:|---:|
| Held10 compact | 2,163 / 360 | 601 | 601 / 601 | — | 7.95 / 78.48 | 3 / 3 |
| Held10 full | 2,163 / 2,163 | 601 | 601 / 601 | — | 4.08 / 32.06 | 0 / 0 |
| R11 late prefix bank | 3,835 / 390 | 613 | 613 / 613 | — | 3,427.30 / 1,764.60 | 0 / 0 |
| R12 ordinary continuation | 59,952 / 496 | 615 | 616 / 616 | 19 / 13 | 353.04 / 286.58 | 0 / 0 |
| R12 strong continuation | 61,574 / 438 | 615 | 616 / 616 | 19 / 8 | 417.10 / 139.29 | 0 / 0 |

All ten receipts also passed the [R12 standalone verifier](../../ogi-phylo-results/larch3-r13.0nYf7N7K/d10/previous/summary.tsv). Every output checkpoint matched its original frozen input byte for byte. The two large banks descend from the same 615 parent. The results measure policy effects within each of two related banks on one dataset.

On the **59,952-row bank**, both policies split first on coordinate 488 at 1. They first diverged at the fourth split in preorder. Ordinary search chose coordinate 389 at 3 and strong search chose coordinate 327 at 0. Strong branching changed two local recommendations and kept 13 of 15 trial closures. Pivots fell from 5,140 to 3,453, including all 56 trial solves. Branch work fell 18.8%. Including generation and verification reduced the observed saving to 0.40%, from 16.811 to 16.743 billion units.

**The first split mattered on the 61,574-row bank.** Both arms reconstructed the same 438-row initial matrix and the same root charge of 614.95450673. The [ordinary proof](../../ogi-phylo-results/larch3-r13.0nYf7N7K/d10/compact-new/ordinary/replay/proof.txt) splits first on coordinate 389 at 2. The [strong proof](../../ogi-phylo-results/larch3-r13.0nYf7N7K/d10/compact-new/strong/replay/proof.txt) splits on coordinate 65 at 0 and closes the left child immediately. This root choice accounts for the single recorded override of the local ordinary recommendation. Subsequent recommendations apply to different boxes. Thirty-eight trial solves produced nine exact closures, eight of which entered the proof. Pivots fell from 6,736 to 1,552 including trials. Charged branch work fell 66.6%.

The same comparison saved only 1.55% of overall generation and verification work, 18.113 to 17.833 billion. Reconstructing the checkpoint alone cost 17.222 billion in each arm. Elapsed times on the shared machine were 543 and 547 seconds. These timings do not establish an end-to-end speedup. The complete proof also used retained child witnesses, so the results do not isolate the effect of overriding only the root. Both large banks closed on the initial compact subsets. Neither proof improvement involved excluding more integer survivors.

The R11 prefix case discarded 12,802,814 bytes of incoming branch history. Both searches reached the node allowance before closing the root. Ordinary search closed 503 boxes. Strong search spent 858 of its 1,022 LP solves on trials, changed 37 splits and retained 148 closures. With the same node allowance these searches can spend very different amounts of work. The lower strong work count on this case does not imply a cheaper proof.

## A pilot exposed an unintended change to the LP

On the first Held10 run both policies rejected three compact assignments before returning a full survivor. No trial changed a split or supplied a retained closure, yet their rejected sets were disjoint. A trial on a previously unsplit column had appended bound rows to the live LP. Restoring the old right sides left dormant rows that could change simplex tie ordering. The solver now removes temporary rows and restores the column mapping before trying the next candidate. Committed splits retain their ordinary bound rows. The [branch regression](../tests/topology_certify/production_branch.cpp) checks that the resulting numerical basis can account for every persistent bound through an actual split.

After the fix, both Held10 runs rejected exactly the same three vectors in the same order, admitted 47 previously omitted rows and reached a full-bank survivor at 601. Ordinary search spent 7.946 million branch units and strong search spent 78.483 million. The 330 trial solves found no exact closure and selected no alternative split. Including startup and producer verification, the rejection rates were 24.91 and 15.71 per billion units, respectively. Neither result raised the lower bound. This is a useful negative control because the extra LP probes changed the cost without changing which witnesses were separated.

With all Held10 rows active from the start, each policy found a full survivor directly. Ordinary search used 4.08 million units and strong search used 32.06 million. A comparison based on rejection counts alone would miss this advantage of the full matrix on a small bank.

## Follow-up experiments

Separate two decisions on the same initial matrix. First allow trial solves only at the root, then also at lower levels. For each policy, compare recycling checked child witnesses with solving the selected children again. Count tree nodes and trial solves separately and apply a common work budget. This distinguishes a better first split from saved child solves and prevents the node lease from obscuring the comparison. A paired implementation could validate the immutable input once and create two fresh solver states. Keep reporting the full cost of a cold invocation and verify each proposed certificate independently.

## Reproducing the paired runs

The [native regression](benchmark-r13-branch.test.sh) exercises CLI conflicts, rejects missing or damaged checkpoints, compares both full and compact matrices and replays the generated proofs. The [compact test](../tests/topology_certify/production_branch_bank.cpp) checks monotone repairs, survivor accounting and identical initial matrices. Use a fresh directory for each run. Optional final arguments `13 15` pin the two arms to the CPUs used in the original experiments.

~~~bash
A=$HOME/github/ogi-phylo-results
U=$A/larch3-activation.r4byyuCr
B=$A/larch3-r12.SDetaCcP/d10
S=$A/larch3-r13.0nYf7N7K
L=$S/larch3-branch
D=$(mktemp -d)
P=publication/benchmark-r13-branch.sh
publication/benchmark-r13-branch.test.sh "$L" "$D/test"
H=$U/harvest/held10/run
R13_BRANCH_SECONDS=600 "$P" "$L" "$H" "$H" "$D/held" compact 16000000000 13 15
"$P" "$L" "$H" "$H" "$D/held-full" full 16000000000 13 15
F=$U/persistence/prefix-large/s2/run
"$P" "$L" "$F" "$F" "$D/prefix" compact 24000000000 13 15
R13_BRANCH_SECONDS=1800 "$P" "$L" "$B/flip10/operands/run" "$B/combined/control/run" "$D/compact-repeat" compact 64000000000 13 15
"$P" "$L" "$B/flip10/operands/run" "$B/combined/strong/run" "$D/compact-new" compact 64000000000 13 15
publication/benchmark-r13-branch-collect.sh "$D" held held-full prefix compact-repeat compact-new
~~~

Both arms of a pair have identical limits. The driver allows 1,200 seconds by default. The separate verification limit is 120 billion work units. The first corrected attempt to reconstruct the 59,952-row bank hit the internal time limit in both arms. With 600 seconds on the command line the search had about 375 seconds after reserving time for verification and publication. The rerun extends the wall allowance to 1,800 seconds and retains the same work cap. The [collector](benchmark-r13-branch-collect.sh) excludes the pilot and incomplete attempts explicitly.
