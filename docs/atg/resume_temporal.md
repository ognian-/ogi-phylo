# Starting a bounded continuation from a tied tree

**At the two-edit horizon, the choice of starting tree mattered more than the extra reach of the forecast.** After a wide admission on the new 7719316 panel, the same search from the tied donor beat search from the incumbent on 31 of 63 comparable binary starts, tied on 17 and lost on 15. The net saving was 51 points. Searching farther during nomination recovered an earlier historical miss. It changed no fresh terminal prices.

## What the native controller does

* `--construct neutral` offers one different physical tree at equal price using the [five-arm window](shift_windows.md).
* `--construct active` first offers that same tree to the current grammar. When it ties, a second bounded job reads the **actual donor file** even if the original tree still wins the chart's tie. It searches up to two strictly improving nearest-neighbor interchanges (NNIs). Any improving continuation goes back to the same chart. Each physical publication is priced, read back and admitted separately. Both calls share the remaining constructive work budget. An interruption between calls leaves the first admission intact.
* `--construct active-band` uses the [earlier adjacent selector](shift_temporal.md) for the second job. `--construct active-wide` enumerates all strictly improving first moves and each best improving reply.
* `--construct propagate` runs the new two-step search directly on a binary incumbent. It separates the effect of spending on NNI from the effect of moving to an equal-price tree.

The [standalone producer](../../src/larch3_joint_construct.cpp) also accepts active names. It passes the selected neutral topology in memory to the second job and writes the final tree once. The result on a stall is the available tied donor. Only a genuine tied proposal triggers the extra search. For example, a multifurcation whose initial binary completion already lowers the total can lead to just the first strict donor. A standalone proposal has no authority over the grammar or the proof.

## Following a changed message

The [kernel](../../src/larch3_joint_temporal.cpp) first scans every improving NNI. Keep the starts with gains within three points of the maximum and reserve two complete reply scans for excluded starts. Rank exclusions by their gain plus the best local reply gain on the **edited child**. The first neighborhood contains the four edges incident to the new internal edge. For each of those arms the implementation compares the outgoing Fitch masks before and after the edit. If any site differs, extend pricing to the next internal edges on that arm, at most eight additional tests per excluded start. A common cost offset cancels when comparing replies at one edge. The final choice always uses complete scans for the nominated starts. `far_checks` counts the extra tests within `local_checks`. `stable` counts unchanged directed messages with a continuation to skip.

### Why the first stability test never fired

For an improving quartet site with new pairing `AD|BC`, some state belongs to both A and D, another to both B and C, and no state belongs to three arms. Call the first state x. In the new tree the message toward A combines D with the intersection of B and C. Those sets are disjoint, so the resulting union contains x. In the old pairing `AB|CD`, B and C both lack x. If C and D intersect, their intersection lacks x, as does its Fitch combination with B. Otherwise C and D unite and their union intersects B, so the combination is a subset of B and again lacks x. By symmetry all four outgoing messages change. Every strictly improving first move has at least one such site.

An [exhaustive check](resume_temporal_report.py) covers all 50,625 ordered quartets of nonempty four-state masks. All 1,178 site assignments favoring the new pairing change every outgoing message. The measured native code explicitly compares the masks. A future implementation can omit those comparisons for this first layer and test for stability farther out. This argument concerns propagation of a mask. It gives no guarantee that a profitable reply lies within two edges.

## Historical miss and new panel

The [historical replay](../../../ogi-phylo-results/atg-resume.GAZBbePV/temporal/history.tsv) uses 2,539 hypothetical ordered arrivals on 272 alignments and the previous 64 job-four hold actions. Each policy starts a separate bank per alignment. Native units include preparation, pricing and both reconstructions. The old miss, `7719311/test-035` word 2, motivated the extra layer. It follows 301 → 300 → 294, one better than adjacent nomination. These data informed the design.

| Panel | Selector | Terminal total | Reply scans | Far checks | Native units |
|---|---|---:|---:|---:|---:|
| Historical words | wide | 821,706 | 24,153 | 0 | 20,847,818 |
| Historical words | band | 821,707 | 15,749 | 0 | 15,531,663 |
| Historical words | propagate | 821,706 | 15,749 | 45,783 | 16,151,952 |
| Previous hold | wide | 20,280 | 631 | 0 | 709,213 |
| Previous hold | band | 20,280 | 393 | 0 | 554,993 |
| Previous hold | propagate | 20,280 | 393 | 1,236 | 573,324 |

The [new inputs](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/roster.tsv) are the 64 post-wide admissions, one per founder. All gave a tied binary proposal. Case `test-062` had a ternary incumbent, so direct binary continuation is defined on 63. We keep all 64 in the active-arm comparison. The following [results](../../../ogi-phylo-results/atg-resume.GAZBbePV/temporal/fresh.tsv) count prices of physically checked proposals, before chart recombination or later enrichment. The comparison with the original start is exploratory.

| Start and search | Cases | Start total | Terminal total | Full scans | NNI proposal work | Neutral work |
|---|---:|---:|---:|---:|---:|---:|
| Original, propagate | 63 | 19,703 | 19,315 | 284 | 5,453,388 | 0 |
| Paired neutral, propagate | 63 | 19,703 | 19,264 | 315 | 5,568,424 | 6,758,119 |
| All neutral, band | 64 | 19,963 | 19,515 | 319 | 5,638,874 | 6,853,583 |
| All neutral, propagate | 64 | 19,963 | 19,515 | 319 | 5,643,866 | 6,853,583 |
| All neutral, wide | 64 | 19,963 | 19,515 | 350 | 5,658,257 | 6,853,583 |

The three selectors agreed on every active terminal price. The farther layer cost 4,992 extra units over adjacent nomination. The selected bytes differed from wide on two ties. Passing the neutral tree in memory brought the standalone active total to 7,325,154 units across 64 cases. The separate proposal calls totaled 12,497,449 units before any grammar or proof work. The merged call omits physical publication of the tied intermediate. Its saving motivates reusing aligned messages in the controller while preserving the separately checked neutral owner.

## Two equal-price donors under subsequent search

The [live trajectories](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/history.tsv) allow a separate exploratory check. We selected the two pairs with equal admission prices and different donor bytes, then [bought a fresh proof](../../../ogi-phylo-results/atg-resume.GAZBbePV/temporal/tie.tsv) on each final owner. Each donor pair differed by four named clades in symmetric difference. The two terminal pairs differed by eight and four clades respectively.

| Case | Policy | Arrival | After eight jobs | Live units | Fresh proof interval | Extra units |
|---|---|---:|---:|---:|---|---:|
| test-029 | active | 305 | 296 | 64,005,838 | [214, 296] | 4,074,712 |
| test-029 | active-wide | 305 | 304 | 28,370,912 | [214, 304] | 4,033,341 |
| test-054 | active | 306 | 294 | 109,711,070 | [212, 294] | 4,234,031 |
| test-054 | active-wide | 306 | 295 | 101,299,672 | [212, 295] | 4,238,687 |

Both active runs used more work than the corresponding exhaustive nominations followed by the same number of jobs. The major difference on test-029 was in subsequent producer work. These are selected examples. They support retaining distinct tied choices for forecasting, with costs tracked through the later jobs. The earlier lower endpoints held throughout.

## Checks and reproduction

The [independent oracle](resume_temporal.py) rebuilds each complementary tree, computes Fitch masks explicitly and prices ordered neighbors with four-state Sankoff. All 7,809 earlier trajectories and 381 new paths passed. The [physical checker](resume_temporal_physical.py) compared all 192 active standalone outputs with running the two proposals separately. Digests agreed with the [pre-dispatch offers](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/donors.tsv) and the two physical publications in each live grammar. The [native regression](../../tests/topology_certify/temporal.cpp) reduces the old miss to ten tips and 23 sites. The [CLI tests](../../tests/topology_certify/window_cli.py) include a forced interruption with one remaining unit after neutral admission. All prices here concern particular trajectories. None supplies a global lower bound.

Run from the repository root in the archived environment. The build argument locates public compilation commands and compiled libogi archives. The driver rebuild takes place in a temporary directory, checks all 1,008 batch digests and tests another 216 ambiguous or multi-state paths. The subsequent commands repeat the independent audits against the pinned artifacts.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-resume.GAZBbePV
python -B docs/atg/resume_temporal_replay.py "$Q" /tmp/larch-ab/public
python -B docs/atg/resume_temporal.py "$Q" --workers 2 --check
python -B docs/atg/resume_temporal_physical.py "$Q" --workers 2 --check
python -B docs/atg/resume_temporal_report.py "$Q" --check --live
python -B docs/atg/resume_temporal_tie.py "$Q" --check
~~~
