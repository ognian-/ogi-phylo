# Constructing continuations and retaining stronger proofs

16 December 2026 · Native revision `49a4c5f` · [Previous questions](phase_results.md) · [CLI](../../README.public.md#construct-a-tree-from-a-forecast) · [Evidence directory](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/README.md)

**Two independently verified global records improved.** d1 reached 11,007 by combining complementary inequalities. d3 reached 7,935 by improving the packing on an expanded bank. All ten best tree scores held. On fresh synthetic histories the most useful change was to allow a less profitable first move when it enables a better second move. The interaction spectrum changed nominations but did not beat a shuffled control for predicting longer trajectories.

## Global results

We checked against the [strongest earlier receipts](phase_records_intervals.tsv), including the older tree owners where they differ. Lower means a proof for every topology on that named observation and fixed reference basis. Upper means a checked physical tree on the same basis. Only d5 and d9 are certified optimal.

| Dataset | Prior lower | Verified lower | Best tree | Gap |
|---|---:|---:|---:|---:|
| d1 | 11,006 | **11,007** | 11,870 | 863 |
| d2 | 490 | 490 | 493 | 3 |
| d3 | 7,934 | **7,935** | 9,364 | 1,429 |
| d4 | 11,043 | 11,043 | 14,229 | 3,186 |
| d5 | 392 | 392 | 392 | 0 |
| d6 | 839 | 839 | 853 | 14 |
| d7 | 4,208 | 4,208 | 4,247 | 39 |
| d8 | 2,213 | 2,213 | 2,217 | 4 |
| d9 | 1,770 | 1,770 | 1,770 | 0 |
| d10 | 604 | 604 | 629 | 25 |

The [ledger](construct_records_intervals.tsv) pins both owners and their hashes. The [comparison](construct_records.md) rechecked 15 historical and six new receipts. Later alternative proofs retain the first verified owner on equal endpoints. Replays with the last public build verified [d1](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/sparse/d1.log) and [d3](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/sparse/d3.log).

### What raised each bound

* **d1.** Pooling the first native bank with historical projections and regenerated rows gave a rational charge of 11,007. The [deletion study](construct_points.md) reduced the historical contribution needed to clear 11,006 to just five additional site pairs over 15,799 rows. The resulting charge of 66,037/6 suffices before any modular bonus. Delete any one of the five and an independently checked integer assignment at 11,006 satisfies all remaining inequalities. This establishes inclusion-minimality in this bank. One necessary pair, sites 7707 and 8735, was tight on every one of the 16 original assignments and excluded none. Immediate exclusion would have discarded it. Pooling, replacement searches and sparse support selection still use offline Python.
* **d3.** An exact refit first reached 7,935 with 32 additional incidence primitives and eight rounded cuts. The [installed native solver](construct_counter.md) reproduced this bound from the 7,934 receipt, both with fresh expansion and by repricing a byte-identical 10,906-row checkpoint. Neither proof used the novel shape. Extending the pivot cap alone had failed. Pricing the warm subset until it stalled before opening the full bank succeeded. Fresh expansion and both solves used 6.069 billion native units, excluding separate replay.
* **Limits.** All 32 single-bank fractional optima have matching rational covering assignments. Further improvement on these banks needs additional constraints or integer reasoning beyond that continuous objective. On d4 modular inference still matters for reaching 11,043. In the matched second round on eight open datasets, fresh full assignments admitted eight shape rows versus 2,832 with frozen site prices. Reoptimized exact charges and bonuses agreed in every case. The new filter and new prices changed together. Five of 16 refreshes missed the target within budget. The higher-cost fallback points guided search only.

## Moving from a forecast to a shared grammar

The opt-in controller reconstructs a literal TREE from a committed witness, checks every mutation against the original observations, and offers the tree to the live incremental chart. It can repeat after strict improvement. A separate proposal budget pays for pricing and materialization. A skipped or exhausted proposal grants no admission. The controller can attempt a proof before a switch. Earlier receipts retain their own source and witness. Default searches are unchanged.

The sample units below matter. A possible ordered tree, a distinct action, a chosen branch and the best result per founder answer different questions. Their totals cannot be added.

| Experiment | Observation | Interpretation |
|---|---|---|
| [Path oracle](construct_temporal.md) | 75,657 paths checked. Across 2,539 historical trees, tied lookahead saved 302 over ordered. Wide saved another 8,012. | Even with every strict reply available, 535 trees required a first gain below the maximum to attain the optimum over these paths. |
| [Fresh admissions](construct_panel.md) | 531 branches independently replayed. Best binary total across 64 founders went from 20,784 ordered to 20,775 lookahead and 20,577 wide. | The registered tie comparison gained nine on four founders. The larger secondary gain came from broader eligibility. The chart never immediately beat the proposed price. |
| [Eight further jobs](construct_policy.md) | From one preselected action per held founder, ordered finished at 20,461 and wide at 20,203. There were 46 wins, 13 ties and five losses. | Average saving 4.03, paired 95% interval 2.70–5.39. The admission advantage was already 253. Total native work rose from 2.233 to 2.599 billion. This compares equal job counts. |
| [Five arms](construct_five.md) | Direct beat unrestricted one-NNI continuation on 140 of 1,664 induced stars. Two extra crossings per adjacent edge pair beat wide on 12 of 176 fresh binary representatives. | Across those 12 selected interventions, the initial saving of 23 became 33 after eight jobs, with nine wins, one tie and two reversals. These are exploratory results on ten founders. |
| [Historical trees](construct_natural.md) | Eight fan layouts, crossings and 30,607 exact local windows found no lower tree score. Sparse pricing cut proposal work by 64% for the ten crossing trials. | The window result conditions on one completion per tree. It leaves larger or nonlocal rearrangements open. |

The [allocation study](construct_policy.md#proof-ownership) checked 2,348 distinct certificates. Two proof calls of 24 million units each lost 287 aggregate lower-bound points against one 48 million call on the selected owner. Retaining already paid proofs can still help. On one live historical switch the old interval [275, 385] and new [273, 374] combined to [275, 374]. Buying both proofs there almost doubled the cost.

## Where the shared index helped

The constructive path enforces one sequence of physical edits for all sites. The [spectral experiment](construct_spectral.md) indexed first edits by the later named splits they actually enable. It compared direct prices, a normalized shared-successor Gram matrix, its resolvent and a shuffle preserving the eigenvalues. The locked predictions targeted admission gain, subsequent savings and proof movement separately. This is a heuristic motivated by the shared-index perspective. The proof checker relies only on Larch3 certificates.

For the 192 held histories, mean squared error for subsequent savings was 51.28 direct, 47.82 raw, 48.38 filtered, 44.58 shuffled and 18.93 for the exact next pair. Selecting by cheapest donor alone produced lower regret than any extrapolation. For 352 matched proof changes the zero forecast won. On eight selected contests the selectors generated 18 distinct trees outside the original menu. Direct finished nine points ahead of the filter. The tested filter remains an offline research tool.

A more informative event was the transition after a stall. In four panels all 93 arms flat through the first two additional job pairs improved on the third. These arms represent 43 founders. Eight held arms on four founders lacked any improving NNI. The timing could come from the producer schedule itself. This is an argument for a clock control before crediting geometry.

## Recommended continuation

1. **Shift the window after a neutral move.** Use the exact boundary DP to expose equal-price reconnections with different conditional masks. Retain a small diverse set, move the window along or across the tree and compare to spending the same work on one larger window, a distant prune and regraft, and ordinary enrichment. A distinct exploratory branch should bear the cost of neutral imports. Require physical readback before claiming improvement. Start with the ten historical owners and track every reversal.
2. **Predict access to later edits.** Freeze fresh paired runs that advance, delay or omit enrichment after a stall. Give the temporal operator the actual producer, remaining work, newly admitted clades and the reachable replies on each child. Compare clock alone, direct compatible continuations, shuffled incidence and a directed transfer operator. Allow first moves within three points of the best, then reserve a small fixed number of reply scans for excluded moves. The historical band recovered 1,122 of 1,340 points at half the exhaustive scans. Measure extra verified savings, proof change and work separately.
3. **Carry complementary inequalities natively.** Restore sparse historical projection recipes beside the expanded bank. Price bundles on both violating and tight assignments. Feed deletion witnesses back after each successful refit. Use d1's five rows and d3's exact LP as regression cases, then test on unchanged d4 and the small open gaps. Keep the strongest verified receipt at every stage. Report numerical convergence, rational charge, modular increment, checked endpoint and unresolved searches separately.

## Verification and reproduction

[Public suite](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/sparse/public-tests.log) 90/90 · [Development certification suite](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/sparse/dev-tests.log) 78/78 · [New Python tests](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/release/py-tests.log) 23/23 · [Previous phase](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/release/phase-tests.log) 20/20.

Use the archived environment and installations named by each component report. The final sparse build reproduced all 717 paired donor decisions and emitted identical bytes. Earlier timing and work figures refer to the specific pinned binaries. The following checks run from the repository root.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-construct.Ds7nvgQZ
python -B -m unittest discover -s docs/atg -p 'construct*test.py'
python -B -m unittest discover -s docs/atg -p 'phase*test.py'
python -B docs/atg/construct_sparse.py "$Q"
for case in d1 d3
do
  "$Q/sparse/install/bin/larch3" --script-mode submission --script "$Q/final/$case.l3"
done
~~~
