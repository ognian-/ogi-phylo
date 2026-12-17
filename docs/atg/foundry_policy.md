# Opening a physical grammar from the first tree

A physical internal genome can be a design variable. The same partition and genome let two inputs share a parent whose child alternatives can then be combined independently. Reassigning ancestral bases during optimization preserves the value of that freedom. On the small complementary-donor family below, coordinating the labels unlocked a better exact admission than independent labeling on 62 of 64 founders. It also improved four-job outcomes on 10 of 16 held founders, with 3 ties and 3 losses. The benefits to search and proof differed.

## Initial menu

The [plan](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/plan.json) covers all 64 seed-7719320 owners at the original 28-tip singleton, before any producer jobs. [foundry_policy.py](foundry_policy.py) uses a two-state per-column calculation on 512 assignments of eight triplets and two anchor matchings. It chooses two neutral placements for distance and root diversity, then a cheap strict placement and a distant strict partner. Six deterministic binary resolutions start from the original, cheapest, complementary and fixed codes. The fallback pairs adjacent subtrees in queue order. Each selected topology is rescored by four-state Sankoff with the fixed ancestral reference. Encoded donors must retain the actual source's named observations, and their assigned cost must equal that score.

For every pair of the ten resulting donors, the incremental chart overlays actual labeled nodes, including the partition by descendant sets, and edges on the founder. It reuses unaffected messages. A complete derivation chooses one child per occupied slot. On each such derivation the scoring states are free and the topology is common to all columns. The exhaustive whole-alignment frontier here is for small menus, with a 10,000-derivation guard. The separate coupled three-column DP verifies the block prices. Six triples comprise one representative each of the 18 most frequent distinct biallelic observations, without multiplicity weighting. Conditional block prices record the cost of demanding a block minimum, the deficit at a whole optimum, and the remaining deficit at one unit of whole slack. Different blocks may attain their conditional minima on different whole ties.

A physical context is one actual three-tip clade with its partition and stored genome. For each pair and each such context, take the minimum whole score over complete derivations using that node. Absence receives the founder score plus one for ranking. Regret is the excess over the lowest same-context price in this founder's bounded menu. These are attainable conditional costs inside a finite grammar, with an explicit convention for missing choices. They provide no topology-independent lower bound.

| Paired menu policy | Decision rule | Admission sum | Same pair as greedy |
|---|---|---:|---:|
| Greedy | Two cheapest strict literals | 21,498 | 64 |
| Diversity | Maximize contexts then edges among pairs flat at all stages | 28,151 | 0 |
| Compensation | Minimize whole score plus total block cost on whole-optimal support | 21,502 | 4 |
| Minimax | Minimize worst then total context regret, then whole score | 21,500 | 53 |

Four additional pairs per founder are uniformly sampled without replacement, allowing overlap with the controls. In [offers.tsv](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/offers.tsv) the historical names `neutral` and `child` denote delivery order only. All 64 diversity pairs truly preserve score, including after recombination. [candidates.tsv](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/candidates.tsv) stores all 2,880 comparisons, with context columns in [contexts.tsv](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/contexts.tsv) order within founder. The proposal pass took 38.19 summed process seconds including file generation. The [opening lock](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/lock.json) predates paid branch acquisition. [foundry_policy_audit.py](foundry_policy_audit.py) reconciles the six guided opening nominations including deduplicated arms against their step-zero physical donor bytes, commit hashes, exact scores, node and edge counts, and independently counted derivations. The [uptake ledger](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/uptake.tsv) confirms 384 nominations using 242 distinct paid pairs. All 484 donor deliveries were accepted. Predicted price and counts matched on all 1,152 nomination stages and every corresponding native chart reported exact completion. The adaptive arm has no fixed opening nomination.

Only 32 of 2,880 pairs yielded any extra derivations beyond the three inputs, with 31 counts of five and one count of nine. Just 12 pairs improved on the best input. The following supplemental experiment addresses that limited opportunity. It stays separate from the locked schedule study.

## Controlled label agreement

[foundry_policy_common.py](foundry_policy_common.py) resolves the ten-way source into one binary scaffold and fixes donors with opposite orientations (codes 0 and 255) at all eight terminal triplets. Both use the same two anchor cherries. A paired scaffold node requires the same descendant partition and the same genome in both donors. Equalizing every internal scaffold genome makes all 256 orientations available, plus the original star. The scaffold's minimum is checked by explicit enumeration. The minimum does not cover other scaffolds.

Natural labels optimize independently and prefer the assigned parent on ties. The ties arm chooses a common base when both conditional optima allow it, top down. The shared arm identifies each scaffold genome across the two copies and minimizes total literal cost by a Sankoff recursion charging the common scaffold edges twice and private subtrees once. The reference control writes the reference throughout the scaffold. Label debt is the sum of assigned literal scores minus the sum of the two independently optimized scores on those fixed topologies. Debt measures sacrificed donor fit. Native chart scores always optimize the internal states anew. The oracle control changes the two donor topologies to the two cheapest of the 256 with ordinary labels.

| 64 founders | Label debt | Total physical derivations including source | Admission sum |
|---|---:|---:|---:|
| Natural | 0 | 280 | 22,059 |
| Ties | 0 | 2,116 | 21,884 |
| Shared | 379 | 16,448 | 21,690 |
| Reference | 12,968 | 16,448 | 21,690 |
| Oracle topology | 0 | 192 | 21,690 |
| Broad zero-debt subset | 0 | 2,266 | 21,876 |
| Least-debt subset reaching optimum | 144 | 7,616 | 21,690 |

The cheaper of the two fixed donor trees sums to 22,130. Thus even natural labeling recovers 71 more units in the union. Coordinating ties improves a further 175 with no label debt. On test-000, admission moves from 332 over three derivations to 329 over nine via ties, then 324 over 257 at debt 11 via full agreement. The [measured common-label panel](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/common/menu.tsv) includes per-stage prices, actual assigned scores and source pins. Generating all five arms and checking their charts cost 30.21 summed process seconds.

### Exact cost of partial agreement

The last two rows are an exploratory extension. [foundry_policy_subsets.py](foundry_policy_subsets.py) enumerates 512 subsets of the nine internal scaffold vertices, each subset requiring agreement of the two copies at those vertices over **all** sites. Per column a state is a pair of alleles. Biallelic observations including the reference suffice because mapping any unused alleles to reference preserves equality and cannot increase edge cost. A node adds the child cost functions, excludes unequal pairs when required, then applies two one-coordinate min-plus transforms for unit Hamming cost. Terminal subtrees use independent Sankoff messages. The root receives a fixed pair of reference bases. Summing columns gives exact minimum debt for that agreement mask.

A second Boolean DP tests each of the 256 orientation vectors for each mask. Keep the two parental roles separately. An unmatched vertex passes the incoming role to both children. A matched vertex allows each child to choose independently. The top may use either role. Additional accidental genome matches in a traceback can only expand support. Every realized set of matched vertices is itself among the masks tested, so maximizing support at zero debt and minimizing debt to admit a template optimum are both exact on this two-copy family. The construction checks each trace's assigned score, observations, topology, monotonicity of price and support, and reconstructed physical chart. For all 192 decoded traces the actual support size equaled the guaranteed size.

The largest zero-debt support (ties broken by more forced vertices then mask order) also achieved the best zero-debt template price in every case. Nineteen founders need no debt to reach the scaffold optimum. The minimum-debt rule for admitting that optimum saves 235 of 379 label units relative to matching every vertex. On test-000 it needs six units and 128 of the 256 template orientations. [Per-owner masks and counts](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/common/subsets/counts.tsv) exclude the original singleton in the support columns. Subset scans with three tracebacks per founder cost 26.38 summed process seconds. The paired state recursion scales with the scaffold per mask, while the mask and orientation enumerations are exponential. A larger run should first restrict attention to a handful of repeated partitions with high conditional regret and preserve exact chart verification on each published bundle.

## Matched native continuation

The [supplemental design](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/common/plan.json) reserves test-000 for a native pilot, 001–047 for discovery and 048–063 for continuation. It reuses the main founders. All five arms were fixed before this held continuation. Broad and least-debt were later run on the same 16 owners as exploratory comparisons. Each invocation restores the common initial snapshot, admits two donors and runs two rounds of two unguided jobs with seed 788039, immediate paths capped at 1M per path job, fresh proof work 3M, preflight enabled and verification allowance 120M. Every invocation has a separate installed replay receipt. Both donors were accepted on all 112 runs, all admission prices and support counts matched, and all four jobs ran.

| Arm | Admission | Job 2 | Job 4 | Job 4 wins / ties / losses vs natural | Charged work M | Paid / replay CPU seconds | Retained lower sum |
|---|---:|---:|---:|---|---:|---|---:|
| Natural | 5,570 | 5,341 | 5,254 | 0 / 16 / 0 | 541.47 | 12.44 / 19.27 | 3,525 |
| Ties | 5,528 | 5,325 | 5,255 | 5 / 9 / 2 | 536.35 | 11.97 / 18.85 | 3,524 |
| Shared | 5,473 | 5,278 | 5,228 | 10 / 3 / 3 | 520.99 | 11.32 / 18.93 | 3,524 |
| Reference | 5,473 | 5,278 | 5,228 | 10 / 3 / 3 | 520.59 | 11.39 / 19.10 | 3,524 |
| Oracle topology | 5,473 | 5,272 | 5,211 | 12 / 2 / 2 | 546.55 | 12.03 / 19.29 | 3,525 |
| Broad | 5,525 | 5,322 | 5,248 | 6 / 8 / 2 | 536.18 | 11.85 / 18.92 | 3,524 |
| Least debt | 5,473 | 5,279 | 5,220 | 11 / 2 / 3 | 513.83 | 11.27 / 18.28 | 3,524 |

Work covers native profile, price, publication, producer, chart, trace, membership, fresh proof and verification counters after restore. The shared singleton preparation, offline proposal experiments and independent replay sit outside this measure. Equal job counts leave unequal total work. The retained proof uses the better of the prior and fresh receipts on each owner. Coverage was 15/16 for every arm. Test-051 has no evidence, represented by an empty lower and a zero sentinel in the native controls file's retained field. It contributes no proof to the sums. These synthetic results do not update any d1–d10 records.

The same admission score leads to three different four-job sums across shared, least-debt and oracle. Opening every choice may change downstream search even when the incumbent ties. Least debt beats full agreement on two founders with 14 ties. The artificially expensive reference labels give identical admission, job-two and job-four scores to optimized shared labels on every owner. This identifies physical access as a useful mechanism here and leaves predictive value of label debt unresolved. The proof total also falls by one on the shared arm, so this evidence supports retaining independent proof owners.

## Transfer back to the original menu

The common fixed scaffold starts weaker than the initial greedy policy. [foundry_policy_transfer.py](foundry_policy_transfer.py) therefore takes the cheapest actual binary donor of the initial menu and pairs it with its eight-triplet complement on the same scaffold, keeping its two anchor cherries. A second version scans all six binary scaffolds for the best of 256 terminal assignments before making the same paired intervention. Both deliver two trees. All prices below come from the rebuilt physical charts. The exhaustive comparison is exploratory and separate from the locked benchmark.

| Template and label policy | Admission sum | Wins / ties / losses vs best original pair |
|---|---:|---|
| Original greedy pair | 21,498 | 0 / 63 / 1 |
| Best of all 45 original pairs per founder | 21,497 | 0 / 64 / 0 |
| Cheapest donor scaffold, natural | 21,443 | 17 / 44 / 3 |
| Cheapest donor scaffold, ties | 21,313 | 38 / 25 / 1 |
| Cheapest donor scaffold, shared | 21,181 | 56 / 8 / 0 |
| Scanned scaffold, natural | 21,469 | 22 / 29 / 13 |
| Scanned scaffold, ties | 21,278 | 44 / 15 / 5 |
| Scanned scaffold, shared | 21,093 | 62 / 2 / 0 |

The [transfer sweep](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/transfer/menu.tsv) spent 112.59 summed process seconds including rebuilding the initial candidates, scanning the six template families and verifying six charts per founder. Selecting the cheapest donor then matching its complement requires no scan in production. Its exact physical language includes the cheapest donor, but the original pair can create its own third-party gains. The observed dominance over the 45-pair reference is empirical.

[foundry_policy_spot.py](foundry_policy_spot.py) selected test-040 for the largest admission improvement over that 45-pair reference. It used the original guided step-zero command unchanged except for the donor files and output location. The [native receipts](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/transfer/spot/native.tsv) verify all six physical counts and prices. The original 5M path clock after two jobs took 412 to 386. On the cheapest donor scaffold, natural took 404 to 377, while coordinated ties and shared both took 400 to 375. Scanning then sharing took 396 to 375. Fresh proof was 278 in every case. The ties run charged 14.00M work and the original 40.27M. This case was chosen for inspection and cannot estimate prospective improvement. A fresh comparison should retain the cheap topological control, compare complementary labels at equal producer and proposal budgets, and carry the resulting alternatives through longer continuations.

## Reproduction

Use the original archive paths for the absolute pins. From `docs/atg` run

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Z=../../../ogi-phylo-results/atg-foundry.uqqJNBeF
python -B -m unittest foundry_policy_test
python -B foundry_policy.py "$Z" --check
python -B foundry_policy_common.py "$Z" --check
python -B foundry_policy_live.py "$Z" --check
python -B foundry_policy_subsets.py "$Z" --check
python -B foundry_policy_frontier.py "$Z" --check
python -B foundry_policy_transfer.py "$Z" --check
python -B foundry_policy_spot.py "$Z" --check
python -B foundry_policy_audit.py "$Z" --check
```

The check modes rederive charts and assignments or inspect the recorded paid and independent replay commands and evidence. [Native controls](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/common/native.tsv) and [subset continuations](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/policy/common/subsets/native.tsv) contain receipt hashes. The first control runner stopped in reporting on the empty floor of test-051. The archived first script and both dispatch pins document the reporting fix. Completed invocation records were reused with identical argument checks. The five unit tests check scaffold recovery and compare literal and root pricing to the repository oracle, paired state costs to a small brute-force problem, mask endpoints and traceback costs to independent assignments, and conditioned prices to explicit whole-tree enumeration.
