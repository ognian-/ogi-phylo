# When does a founder price survive two more jobs?

On 64 fresh founders at seed 7719321, the cached joint grammar price found both strict delayed admissions. Neither the cheaper literal nor either constituent chart identified one. Across the four nominated pairs per founder and 1,104 additional pairings, the delayed optimum always equaled the cheaper of the incumbent and the cached joint price. A structural test explains all **1,360** results.

A controlled challenge then broke that equality on all 46 eligible witnesses. Changing a single internal genome letter in one donor, at identical literal cost, removed all 46 improvements. The subsequent search also reversed the initial advantage in the paid sample. This distinguishes screening for immediate chart value from forecasting future search.

## A safe structural test

Let H be the initial physical grammar and P the paid grammar after two jobs. Assume H's rights remain available in P, and the same two donors A and B are accepted with all their rights. A right is a specific parent, child slot and target. Physical parent identity includes its genome and child partition. Internal states in the parsimony score remain free.

Set C to H augmented with both donors, and J to P augmented with both donors. Every derivation in P or C remains available in J. The smaller of their optima is therefore an **upper bound** on the delayed chart optimum. This direction alone cannot eliminate a bundle.

The [structural gate](bundles_probe_gate.py) counts complete derivations in J by a two-bit mask. An edge contributes bit zero if absent from P, bit one if absent from C. A leaf starts at mask zero. At each slot, sum counts of alternative edges after OR with the edge mask. Across required slots take products of counts and combine masks by OR. Each complete derivation contributes once. By induction on the acyclic physical grammar, mask 3 occurs exactly for derivations missing from **both** old languages. If its count is zero the cached minimum is exact. A Boolean implementation suffices when only existence matters. The number of mask states is bounded independently of the number of complete trees.

Two more bits test absence from P augmented with just A or just B. An empty mask-15 class permits the minimum of the two singleton prices and the cached joint price. A nonempty class warrants pricing. It does not imply a gain. The [independent scorer](bundles_probe.py) enumerates the coherent biallelic Sankoff messages over all observed pattern classes and tracks each complete derivation's provenance. It checks observed tips, original score, job-two score and all registered joint prices. The separate structural count matched enumeration throughout. Its two-bit and four-bit passes on the ordinary menu took 19.99 and 21.04 process seconds respectively on a throttled host, excluding file parsing. The full scorer took 14.16 seconds under different load. No wall-time speedup is established.

## Fresh menu and prospective screens

The [fixed plan](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/probe/plan.json) covers greedy, compensation, natural complementary and shared-label complementary proposals. Additional unordered pairs use distinct file hashes from each founder's nominated donors. The [screen](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/probe/prices.tsv) found no mixed derivation for any pair. All delayed singleton charts tied the incumbent. Only two shared-label pairs improved it. We physically purchased both, plus 12 apparently exhausted pairs sampled with the fixed hash order on different founders. Both individual donors were also purchased for every selected pair.

| Founder | Job 2 | Assigned literals | Founder singleton optima | Delayed singleton optima | Joint admission | Job 8 without or either alone | Job 8 together |
|---|---:|---|---|---|---:|---:|---:|
| test-019 | 300 | 307 / 313 | 304 / 311 | 300 / 300 | 298 | 295 | 278 |
| test-032 | 439 | 453 / 467 | 446 / 462 | 439 / 439 | 435 | 425 | 420 |

The twelve sampled exhausted pairs followed the unaided score trajectory at every job. All 28 singletons did likewise. The [paid records](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/probe/results.tsv) cover an enriched sample of 14 founders. Smaller scores are better. The lower endpoint is the sum of independent best proof owners retained through the branch, where larger is better.

| Arm | Arrival | Job 4 | Job 6 | Job 8 | 64M | 128M | 256M | Native work | Lower |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| No donor | 4,295 | 4,202 | 4,171 | 4,162 | 4,753 | 4,284 | 4,175 | 1,715,440,490 | 3,073 |
| A | 4,295 | 4,202 | 4,171 | 4,162 | 4,753 | 4,284 | 4,175 | 1,711,223,871 | 3,073 |
| B | 4,295 | 4,202 | 4,171 | 4,162 | 4,753 | 4,284 | 4,175 | 1,710,019,320 | 3,073 |
| A + B | 4,289 | 4,180 | 4,150 | 4,140 | 4,751 | 4,248 | 4,149 | 1,608,449,427 | 3,072 |

The common prefix lower sum was 3,071. On test-019 the paired score saved 17 by the end, but its best proof was 211 versus 212 without donors. Keep proof owners independently of the optimization winner. The 84 new restarts produced 154 externally checked proof records. Solver and external replay CPU totaled 148.35 seconds.

## A deliberate counterexample

The [supplemental design](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/probe/bridge/plan.json) followed the ordinary result. It uses the paid witness to construct donors, then retrospectively prices those same donors on the founder. This isolates a failure mode of the cache rule. It cannot estimate its prevalence in independent proposals.

1. Find the strongest improving NNI at a clade with at least four ancestors. Let N and P be its parent and grandparent. There are 46 eligible witnesses.
2. Embed P in a star of the remaining tips. Donor A retains its topology and P's physical identity, with a new label on N. The expensive exterior prevents the whole offer from helping on its own.
3. Donor B carries the improved split below the altered N, surrounded by a separate star. Its N has the same physical label and child partition as A's N. The paid exterior can now use A's choice at P and B's choice at N.
4. Replace just one letter in B's N with another letter absent from all incident neighbors at that site. This changes neither its topology nor its literal cost. A separate direct donor simply offers the improved complete tree.

All 46 matching pairs improved the delayed chart, **128 points in total**, while the cached price never beat the job-two incumbent. Both singletons tied it. Every mismatched pair also tied it. The [marked prices](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/probe/bridge/prices.tsv) give 467 derivations using all three sources on matching pairs and three on mismatches. The four-bit structural test passes all 46 positives for further pricing and can resolve 45/46 mismatches after singleton checks. All 92 pairs have at least one mixed path. The two-bit test alone cannot settle them.

The spectral diagnostic connects adjacent rights and coexisting siblings, excluding same-slot alternatives. With normalized adjacency S it compares the overlap of paid-only and donor-only edge indicators through the resolvent (I − 0.5 S)⁻¹, divided by the product of their norms. Larger overlap preferred the matched offer **zero** times in 46 comparisons. Permuting both indicators together gave 25/46. Counting complete three-source derivations ranked the matching pair higher 46/46. This local overlap score loses the requirement that the right choices coexist along one complete derivation. Its failure concerns this operator and challenge only.

Eight eligible founders were selected by hash without conditioning on exact overlay results. The [paid comparison](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/probe/bridge/results.tsv) added 96 restarts and 179 verified proof records, with 147.14 solver and replay CPU seconds.

| Arm | Arrival | Job 4 | Job 6 | Job 8 | 64M | 128M | 256M | Native work |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| No donor | 2,367 | 2,302 | 2,278 | 2,270 | 2,434 | 2,390 | 2,283 | 906,684,684 |
| Mismatch pair | 2,367 | 2,302 | 2,278 | 2,270 | 2,428 | 2,390 | 2,283 | 903,246,982 |
| Matched pair | 2,343 | 2,292 | 2,282 | 2,281 | 2,413 | 2,399 | 2,292 | 850,759,872 |
| Direct NNI | 2,343 | 2,292 | 2,282 | 2,281 | 2,420 | 2,399 | 2,292 | 857,661,578 |

All three singleton controls and the mismatch pair followed the no-donor job scores. The matched pair and direct donor saved 24 on admission, then **lost 11 by job eight** against no donor, winning once, tying five times and losing twice. All arms moved from a common retained lower sum of 1,685 to 1,689. The practical recommendation is to reuse the cached exact chart under a successful membership test, reprice possible new interactions, and separately estimate whether to spend more jobs. The artificial donor construction shows why the membership test matters.

## Accounting and reproduction

All experiments use the paid path-first no-donor two-job prefix. The next restart buys two jobs, the last four. The [driver](bundles_probe_pay.py) uses the frozen foundry install, path work 5M, unguided seed 788039, proof work 3M, verifier 120M and the external replay helper. Every paid donor commit is checked against the exact count and price, input bytes and literal score. The [grader](bundles_probe_grade.py) audits prefix imports, checkpoint costs and proof identities. Fixed native budgets include initial acquisition and every completed checkpoint up to the cap. The original feasible literal remains available. Python pricing, proposal generation and external replay sit outside native units. The [artificial construction](bundles_probe_bridge.py) took 82.40 process seconds. These are paired diagnostic samples, with no extrapolation of rates to historical production datasets.

From the repository root with the panel, paired menu, no-donor suffixes and installed solver in the neighboring archives, the following commands recheck the evidence. The paid checks validate the original replay receipts and branch transcripts. Fresh acquisition in an empty probe folder needs the two linked plan files and omits the check flag.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
P=/tmp/larch-atg/env/bin/python
R=$(realpath ../ogi-phylo-results/atg-bundles.I7Sm4FPE)
"$P" -B docs/atg/bundles_probe_test.py
"$P" -B docs/atg/bundles_probe.py "$R" --check
"$P" -B docs/atg/bundles_probe_pay.py "$R" --check
"$P" -B docs/atg/bundles_probe_grade.py "$R" --check
"$P" -B docs/atg/bundles_probe_bridge.py "$R" --check
"$P" -B docs/atg/bundles_probe_bridge.py "$R" --pay --check
"$P" -B docs/atg/bundles_probe_grade.py "$R" --bridge --check
"$P" -B docs/atg/bundles_probe_gate.py "$R" --check
"$P" -B docs/atg/bundles_probe_gate.py "$R" --bridge --check
~~~
