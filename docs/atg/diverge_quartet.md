# Native quartet lower bounds on the archived shape panel

**The native mixed search recovered all 200 archived Python lower endpoints.** The lower bound equaled the enumerated optimum on 184 cases alone and 195 after combining with the earlier evidence. Native replay also accepted all 200 older mixed certificates after lossless conversion. The [full archive](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/) contains 1,000 new recipes. A second execution reproduced every recipe and table byte for byte.

A separate [Sankoff cross-check](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartet-prices-final/README.md) matched the native Fitch calculation on 1,868,385 individual prices, including 403,200 under explicit rank lists. All 256 lists with duplicate or out-of-range ranks were rejected.

## What earned the increase?

| Native payments and connections | Exact alone | Beat historical prior | Points gained over prior | Exact with prior | Cases above / below Python | Production work, billions |
|---|---:|---:|---:|---:|---:|---:|
| Singletons with messages | 102 | 9 | 9 | 148 | 0 / 0 | 2.168 |
| One pair by direct gain | 128 | 32 | 33 | 158 | 0 / 2 | 2.090 |
| One pair by reduced cost | 142 | 42 | 43 | 165 | 3 / 7 | 3.144 |
| All pairs without messages | 179 | 54 | 78 | 192 | 0 / 0 | 1.729 |
| All pairs with messages | 184 | 56 | 81 | 195 | 0 / 0 | 4.436 |

[Mode totals](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/methods.tsv) · [Paired changes](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/comparisons.tsv) · [Per-case prices and work](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/results.tsv) · [Input and output digests](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/manifest.json)

The [native search](../../src/larch3_quartet_search.cpp) starts without messages. It skips zero singleton prices and pairs whose prices are exactly additive in every shape of a panel. A direct nomination maximizes the pair's guaranteed gain on a panel. A pressure nomination uses the current singleton fit, taking the largest expected pair price less both block prices. Both permit one nominated pair across all panels. In the linked variants, each shared triple connects the first panel containing it to the others. Five and six foreground tips allow ten and forty links respectively. Seven tips allow 105, of which the search admits at most 24 in two batches, repricing the L1 disagreement between triple marginals before each batch. Each solve allows up to 2,048 pivots. On integer ties the earlier candidate survives.

Pressure beat direct nomination on 19 cases and lost on four. Before rounding it won and lost 23 each. With earlier evidence the integer comparison became 11 wins and one loss. These are bounded searches. Different nominations, unused rows, link truncation and the choice among tied solutions can change prices. A receipt records the paid rows, so an absent pair alone cannot identify the nomination.

**A useful first pass was all pairs without messages.** It consumed the least total metered work and gave 78 of the full 81 points over prior evidence. Adding messages raised individual quartets on 016, 024, 028, 075, 137 and 190. Only 075, 137 and 190 improved the historical maximum. The mixed result and its Python counterpart differed before rounding on 64 cases. On case 190 the [native recipe](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/runs/190/mixed.txt) used 13 payments and two message entries to reach 36.111110. The [archived solution](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/converted/190.txt) reached 36.258004. Both prove 37, one more than independent panels. After pooling, case 006 remained two points below the optimum and 033, 059, 099 and 189 remained one point below.

Production work includes premise intake, discovery, replay and publication. Replaying all 200 native mixed certificates again cost 732,035,344 units. The highest single production work was 141,623,999 and peak metered memory was 3,084,891 bytes. Work counts depend on the implementation. These previously studied fixtures test reproducibility and bound strength.

## Evidence and comparisons

The [reproduction driver](diverge_quartet.py) fixes the original 200 [shape cases](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/shape/measured/synthetic.tsv) and the [five archived controls](flow_shape.md). Each case has a G4 v1 package with `source.pb` and `proof.txt`, 18 names and four to seven foreground names in bytewise rank order. Every other name is equal to the fixed reference. Removing those names and restoring them on the reference edge preserves the minimum. The independent enumeration uses all 15, 105, 945 or 10,395 rooted binary trees for the foreground. Resolving a polytomy with repeated ancestral states adds zero cost.

The [independent checker](flow_shape_check.py) reconstructs the observations, reference and site blocks, uses four-state Sankoff with the reference edge, and recomputes the known optimum and independent floor. It also checks the five historical controls case by case. The new driver reads each candidate receipt as canonical ASCII. It checks both SHA-256 pins, payment capacities, pair indices and common triples. It prices every paid row directly from the exhaustive tree costs, applies signed messages using induced triples and computes the resulting lower in unbounded signed integer arithmetic. These steps check the proposed witness independently of the native solver's choice of rows.

For a quartet shape, the price of a paid block pair is the least **sum** of the two excesses over trees displaying the shape. A singleton uses one excess. The total paid units per block cannot exceed denominator D. A realized tree restricts to the same rooted shape on the intersection of two panels. This makes the shared message entries cancel on the tree. Independent minimization on each quartet gives a valid relaxation. Add the independent floor, sum the signed minima divided by D and round up once. The [full derivation](flow_shape.md) gives the formula.

For conversion each singleton has the same block ID in both fields of one payment, charged once. For message entry v we wrote the two nonnegative parts max(v, 0) and max(−v, 0), omitting zero entries. The original denominators and numerators are unchanged across the 200 [converted receipts](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/converted), with 1,778 payments and 3,261 nonzero message entries. Both independent and native replay rejected [seven mutations](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/controls.tsv) of case 190 covering changed pins, a false claim, block overdraw, an invalid shape, a wrong intersection and removal of the messages.

The native producer and a fresh verifier invocation each receive 1,000,000,000 work units, 512 MiB and 120,000 ms. The driver requires a successful checked receipt and a matching second replay on every case. The published `lower` is the maximum of the verified G4 shape premise and the new quartet result. The historical comparison `with_prior` separately takes the maximum of the new quartet result, the archived ordinary native lower and the earlier [overlapping quartet bound](geo_shape.md). These are alternative floors on the same observations and must be combined by a maximum. Matching the enumerated optimum measures sharpness of the lower endpoint. It does not imply the original run stored an attaining tree.

## Separate check on d1–d10 and Startmat

**Changing the seven names raised the verified G4 floor on d1 and d4.** Neither improvement surpassed the [strongest independently verified lower endpoint](diverge_intervals.tsv). This check uses the [11 frozen packages](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/shape/measured/frozen.tsv) separately from the small cases above. The two native columns show the quartet score before the maximum with G4. The unanchored column is an independent Python calculation. The last column uses the current d-series record on the pinned observation and reference digests. Startmat retains the ordinary control from its own archive.

| Input | First seven, native | Unanchored ceiling | Anchored seven, native | Original G4 | Global comparator |
|---|---:|---:|---:|---:|---:|
| d1 | 4,936 | 4,947 | **4,960** | 4,954 | 10,999 |
| d2 | 316 | 321 | 320 | 351 | 490 |
| d3 | 3,995 | 4,007 | 4,010 | 4,017 | 7,931 |
| d4 | 3,430 | 3,427 | **3,435** | 3,433 | 11,039 |
| d5 | 381 | 383 | 385 | 386 | 392 |
| d6 | 527 | 532 | 539 | 570 | 839 |
| d7 | 3,076 | 3,076 | 3,083 | 3,101 | 4,208 |
| d8 | 1,823 | 1,829 | 1,835 | 1,853 | 2,213 |
| d9 | 1,593 | 1,594 | 1,594 | 1,601 | 1,770 |
| d10 | 375 | 381 | 380 | 385 | 604 |
| Startmat | 18,773 | 18,777 | 18,774 | 18,778 | 52,243 |

Start with the three named anchors from the G4 receipt. At each step add the name with greatest summed Hamming distance to the chosen names and the reference on the union of paid coordinates. Break ties by ascending bytewise name rank. The [unanchored control](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/frozen/names.tsv) starts with the reference alone. We tried these rules after observing weak performance on the first seven names. The selection comparison is exploratory.

For each seven-tip projected tree T and paid block b, take the larger of the singleton sum on **all** names and the restricted tree's score on b. Sum over blocks, add singleton costs on unused sites and minimize over all 10,395 trees. This integer is a lower bound for full-tree parsimony since restricting a tree cannot increase its cost. It is also a **ceiling** for every quartet allocation built from these same block prices. Every payment on the minimizing tree costs at most its assigned share, and every message cancels. An independent implementation computed this ceiling for all three choices.

The [first-seven results](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/frozen/results.tsv) and [anchored results](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/frozen/anchored/results.tsv) reached their respective ceilings on every input. No selected receipt used a message. The anchored scores rose on all eleven, totaling 90 points before combination with G4 and eight after combination. Increasing the effort spent on messages alone cannot close the remaining gaps in this fixed projection.

On d1 the [best single face](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/frozen/faces.tsv) with every block paid as a singleton gave 4,952. The [mixed receipt](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/frozen/anchored/d1.txt) used 49 payments including 23 distinct block pairs and reached 4,960. On d4 a single face already attained the [mixed result](../../../ogi-phylo-results/atg-diverge.J37CS3H5/quartets/frozen/anchored/d4.txt) of 3,435. A useful next test would compare the cost of the seven-tip exhaustive sum with solving and replaying its much larger quartet allocation when all panels use a common set of names.

The frozen runs allowed five billion work units per call, with the original memory and time limits. Several production calls exceeded one billion. Total production work was 10.578 billion for the first seven and 10.922 billion for the archived rank lists. These runs used separate builds to accommodate explicit ranks. Metered production excludes Python name selection. Each recipe was checked by a separate native process and by independent integer reconstruction.

## Reproduction

Run from the repository root with the archived executables and Python with NumPy. The first call checks the historical receipts and conversion. The second regenerates every synthetic native recipe in a temporary directory, submits each to the verifier, reruns independent enumeration and compares all recipe and table bytes. The last three commands reproduce the [first-seven check](diverge_quartet_frozen.py), [selection comparison](diverge_quartet_names.py) and [anchored replay](diverge_quartet_anchors.py). To create a separate archive, replace the output paths and omit `--verify` from all commands.

~~~sh
export OPENBLAS_NUM_THREADS=1
Q=../ogi-phylo-results/atg-diverge.J37CS3H5
python3 -B docs/atg/diverge_quartet.py "$Q/quartets" --verify
python3 -B docs/atg/diverge_quartet.py "$Q/quartets" --binary "$Q/complete/install/bin/larch3" --verify
python3 -B docs/atg/diverge_quartet_frozen.py "$Q/quartets/frozen" --binary "$Q/complete/install/bin/larch3" --verify
python3 -B docs/atg/diverge_quartet_names.py "$Q/quartets/frozen" --verify
python3 -B docs/atg/diverge_quartet_anchors.py "$Q/quartets/frozen" --binary "$Q/ranked/install/bin/larch3" --verify
~~~
