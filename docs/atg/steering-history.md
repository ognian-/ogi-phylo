# Steering on retained grammars

**The first experiment should move cheap paid releases ahead of the long regional pass on large inputs.** Compare against that stronger baseline before crediting a tensor policy. The most useful new signal in the frozen NNI data is whether a contact between *two* edits could actually recover the singleton deficit.

All figures except the edge replay and the ledger arithmetic below come from the historical studies. Paths abbreviated to experiment names resolve under `~/github/ogi-phylo-results`. Scores are original-column TOTAL including actual UA. A Source is the retained grammar of allowed derivations. Its optimum, a plateau on one menu and an all-topology lower bound answer different questions.

## A finite bound for steering two compatible edits

[Arithmetic tensor geometry](https://github.com/openai/math/blob/main/preprints/Arithmetic-tensor-geometry-December-11-2026/README.md) asks what it costs to reproduce shared indices. Here a shared index is an original column at a fixed interface. The useful transfer is to price only the channels that can benefit both participants. The following finite result follows directly from Larch3's unit-edge recurrence. It uses no asymptotic tensor lower bound or arithmetic approximation.

Freeze a witness, an original column and two compatible edits A and B. Use an unchanged separating edge for a nested edit wholly within a donor reused by the outer edit. For disjoint edits start at their meeting parent. Write $M_i,N_j$ for the two nonempty endpoint masks, with 0 for old and 1 for changed. After removing costs internal to each side, the interaction is

$$
g=h_{10}+h_{01}-h_{00}-h_{11}.
$$

On an edge $h_{ij}=[M_i\cap N_j=\emptyset]$. At a parent with fixed other branches and exterior costs $B_t$, use $h_{ij}=\min_t(B_t+[t\notin M_i]+[t\notin N_j])$. Any inside scalar depending on only one side cancels. On the whole witness let $W,Q_A,Q_B$ be the old and singleton scores. Then $Q_{AB}=Q_A+Q_B-W-\sum g$. Changes on just one side of a column give $g=0$.

**One-sided bound.** For each participant form

$$
c_M=h_{10}-h_{00}+[M_1\setminus M_0\ne\emptyset],\qquad
c_N=h_{01}-h_{00}+[N_1\setminus N_0\ne\emptyset].
$$

Changing $M_0$ to $M_1$ at fixed $N_1$ can save at most one, and can save nothing if it only removes allowed states. This holds pointwise in $t$, hence after minimization. Therefore $g\le\min(c_M,c_N)$, with both capacities in $\{0,1,2\}$. For siblings, obtain each difference against the child's old exterior independently, since folding all fixed neighbors into the exterior changes only a constant. No joint solve is needed.

Index two binary vectors per participant for $c\ge1$ and $c=2$. The sum of the two corresponding intersection counts is an upper bound $U$ on recoverable points. Equivalently, two ordinary sparse matrix products compute all pair bounds at a fixed interface, with compatibility checked separately. For target $T$, skip an immediate strict query when $U\le Q_A+Q_B-W-T$. **If that margin is negative, even an empty positive intersection must remain eligible.** Two independently strict edits can combine additively. A zero upper bound still permits harm. Preserve a separate neutral and future-value policy.

**Second test.** On a surviving disjoint pair, move the separator onto A's branch and project B into its exterior. On either kind of edge, recompute the capacity bound and take its minimum with $\sum(h_{10}+h_{01}-h_{00})$ over sites where both masks change. This drops the nonnegative $h_{11}$ only on those sites. When the actual masks are already together, benchmark direct exact mismatch against this extra pass. The small fourth-corner computation may cost less. A useful negative control is the early binary Startmat prototype in `startmat-pair-search.uwX1YG1e/RESULTS.md`. It spent 5.06 s on singletons and 0.75 s on indexing but only 0.011 s on joint prices. There the appropriate target is index work or the number of valuable probes under a hard quota.

### Replay on all seven frozen witnesses

Run `python3 -B docs/atg/edge-screen.py` from the repository. It checks hashes of the archived panel, scripts and input files, rebuilds singleton messages, uses the original sparse index and validates each overlapping pair against the original joint fold. `--small` checks all 50,625 one-edge mask quadruples without the archive. The reference is `grammar-adaptive-strategy.lPckYhw3/interaction-results.json`. The threshold is each pair's own $T=\min(W,Q_A,Q_B)$. “Strict” counts overlapping pairs beating that threshold, including those with an improving singleton. The last column requires neither singleton to improve.

| Witness | Overlapping | Old $2s$ bound open | One-sided open | After second test | Strict | Joint only |
|---|---:|---:|---:|---:|---:|---:|
| d1 early | 2,362 | 104 | 16 | 8 | 7 | 1 |
| d1 intermediate | 2,737 | 145 | 17 | 9 | 8 | 0 |
| d4 early | 5,160 | 843 | 120 | 59 | 54 | 11 |
| d4 intermediate | 5,828 | 774 | 61 | 20 | 17 | 10 |
| d1 late pre | 2,591 | 70 | 1 | 0 | 0 | 0 |
| d1 late post | 2,631 | 67 | 1 | 0 | 0 | 0 |
| d4 late | 5,162 | 445 | 12 | 4 | 1 | 1 |
| **Total** | **26,471** | **2,448** | **228** | **100** | **87** | **23** |

The original bank has 1,769,000 compatible pairs of rooted NNI edits. For the remaining 1,742,529 with no original shared change, the exact additive rule is unchanged. Its 23 joint-only improvements are all nested, including d4 at 14,244 → 14,243. The new first pass alone rejects 90.7% of the previously open overlap queries. Positive channels intersect for 15,404 pairs. Their intersection counts sum to 40,111 versus 105,494 raw shared-site occurrences. Only 37 distinct disjoint exterior projections are needed by first-pass survivors versus 3,173 for eager evaluation. The validation script deliberately computes both paths.

**A better decision threshold changes the answer.** After singleton acquisition, take the best of the witness, all singles and all compatible *disjoint* pairs of strict singles with zero overlap in that witness. That feasible score is available before pricing the nonlinear pairs. Against this stronger test the old bound leaves 710 overlap pairs open, the first pass leaves 17, and the second leaves five. Two win, both by one point, d4 early at 14,518 → 14,517 and d4 late at 14,244 → 14,243. The comparator is the frozen additive baseline. This is the preferred test for spending the next exact quote.

These are **work opportunities** after paying for singleton messages. The replay does not demonstrate a speedup or a better tree. Start with a sparse list alongside the existing mask changes. Compare total postings, bytes, full folds, projections and elapsed time against the old sparse index with direct exact evaluation. This bound applies to the frozen compatible pair with one common choice of exterior. Re-evaluate for each legal coherent context and preserve its derivation. It cannot discard an edit from a larger unknown family or certify a global score. The two NNI edits here are distinct from the native paid-release operator, which optimizes two *columns* to propose one layout.

## Where the schedule can improve

At revision `2b7cf56` the [research host](../../tools/larch3_shared/adaptive.py#L439) can take a DAG, reserve regional time, defer levels under memory or time pressure, try another exterior and re-enter SPR. The [native optimizer](../../src/larch3_plateau.cpp#L448) takes one ordinary TREE, classifies more than 12,000 nodes as large and uses [two ordered menus](../../src/larch3_plateau.cpp#L141). Its large order is pure refinement, paid depth 0, regional, then paid depths 1–3. Small runs put regional before all paid work. A strict improvement restarts the menu. A generation change requires another round. Only a complete unchanged round can qualify a plateau.

The table sums `wall_ns` for `event=enrichment-job` by `kind` in the archived `LEDGER.jsonl` files. Timings include offer processing inside the job. The first six rows use `native-plateau-port.V9eldLOr/<run>/` and the rest use `startmat-hamming-one.js9vnYuf/<run>/run/`.

| Run | Regional seconds | All paid seconds | Pure seconds | Handoff → final |
|---|---:|---:|---:|---:|
| d1-native | 128.53 | 0.14 | 0.03 | 11,875 → 11,870 |
| d2-native | 29.94 | 0.02 | 0.00 | 493 → 493 |
| d4-native | 24.86 | 0.29 | 0.02 | 14,229 → 14,229 |
| d10-native | 17.90 | 0.03 | 0.04 | 630 → 629 |
| startmat-native | 195.93 | 20.47 | 21.32 | 59,435 → 59,430 |
| startmat-serial-native | 401.35 | 22.05 | 11.79 | 59,427 → 59,422 |
| paired-search | 104.55 | 0.74 | 0.05 | 25,392 → 25,392 |
| paired-induced-search | 104.97 | 0.72 | 5.73 | 25,387 → 25,386 |
| remainder-search | 192.54 | 7.03 | 0.08 | 41,584 → 41,583 |
| full-graft-search | 605.41 | 52.98 | 51.59 | 59,434 → 59,426 |

At 59,423 a 201.65 s flat regional pass preceded the 10.05 s winning depth 1 release. On the graft at 59,427 the same sequence took 198.70 and 16.52 s. At 41,584 the remainder spent 100.52 s before a 5.70 s depth 3 win. **Do not count those seconds as realized savings.** The previous graft regional pass won at 59,428, and d1 needed regional work. Keep the final full round, compare both fixed orders, then test a cost-based interleave. Freeze per-operator seeds because [the current loop](../../src/larch3_plateau.cpp#L340) seeds regional work from the job serial. Otherwise moving another producer changes the lottery.

The final flat 59,422 pass spent 1.34 s on all paid levels versus 199.70 s on regional targets. [The pair solver](../../src/larch3_plateau_pairs.cpp#L867) sorts on room and debit, samples one or three minimizing supports, and grades concrete layouts over the active originals. At its deepest level the archived native probe completed 508 joint scopes and 150,858 binary layouts. Price additional layout diversity on open scopes before broadening that entire menu. [Regional preparation](../../src/larch3_plateau_regions.cpp#L249) already batches eight cuts. Measure the effect of replacing repeatedly flat cuts with new covers *within* that batch.

## Historical controls that change the experiment

Source references for this section are the named `REPORT.md` or `RESULTS.md` files in the sibling archive. The [grammar research log](../../GRAMMAR-NATIVE-SEARCH-DIRECTION.md) links to the original protocols, narrow controls and funding limits. This is a retrospective comparison across designs. A change in the starting Source, seed, CPU lease or verification boundary prevents interpreting end scores as paired treatment effects.

### What can be learned before proposing another tree

| Setting and evidence | Observation | Test consequence |
|---|---|---|
| One-port exactness, d1 banks, preflight, four-block, trial, donor, productive-port, shared-union and fragment experiments, [log lines 339–1061](../../GRAMMAR-NATIVE-SEARCH-DIRECTION.md#first-stage-execution-record--2026-11-22) | Despite novel masks or topologies, the late d1/d4 branches repeatedly held 11,870/14,244. At d1 a 30-recipe bank had 24 represented, two refused and four new. Sharing preparation over 32 ports cut d4 probe time from 1,483 to 103 ms. | Learn feasibility separately from profitability. Refused, represented and timed-out recipes cannot all be treated as scored failures. Cache full rows under physical port, basis and generation. |
| Endpoint pool, literal closure, goal selection and target-hidden regional producer | Supplying a target recovered d1 11,870 and a 59,447 → 59,446 Startmat change. The target-hidden d1 pre/post producer closed only 3/8 and 2/8 scopes with zero strict gains. Pooling used up all promotions in 16 probes versus 32 for eager on the same resulting Startmat bytes. | Reconstruct missing dependencies for diagnostics, then hide targets for acquisition. Count censored scopes separately. |
| Productive signals, seeded and deliberately crossed exteriors, `grammar-adaptive-strategy.lPckYhw3` | Direct host edits yielded 23/216 strict reuse, 247/5,471 bridge and 118/5,816 repartition cases. Of 388 strict, 331 had unchanged home minima. A purpose-built finite control reversed first choice. Wider context changed seven prices on d4 but no first choices. | Test for a reversal *large enough to cross the funded rank cutoff*. Mask novelty or a lower local scalar alone is weak. |
| `grammar-adaptive-strategy.lPckYhw3/policy-RESULTS.md`, two held-out datasets, 24 order seeds | At 15% nominal work, online and transferred policies scored 329.7 and 105.7 on direct edits but 226.7 and 234.1 on tree proposals. These are sums of per-frame gains. At 10% on intermediate d4, a fixed 20% joint allocation scored 0.85 versus 4 for singles. | Compare online with balanced and structural ordering, pay for revealing each cost and protect singleton work. Repeated seeds within one bank do not provide independent datasets. |
| `startmat-pair-search.uwX1YG1e`, multifurcation, compound exchanges, extended bundles and exteriors | Early nested scan found 710 overlaps in 26.94 million pairs and two joint-only gains. The best additive pair still won. At 59,446 over 842 million nested and 2.9 billion disjoint exchanges yielded no strict move. Two larger bundle scores had harmful three-way terms missed by pair corrections. | Compare against the best additive batch before buying interactions. Transfer the one-sided bound first to the early panel. On the late panel change the carrier or operation. Always reprice the whole bundle. |
| `startmat-epoch-comparison.ejfG2TVz`, `startmat-adaptive-discovery.3cApWh04`, early binary 59,918 | In 420 s direct epochs reached 59,845, hybrid 59,563, SPR/drift 59,530. Nine-piece work spent ~88% of closure folds for zero complete candidates at 604 capped openings. Guided regrouping found 388/388 strict versus seeded 15/3,051. Adding transfer gave 59,740 for one fixed seed. | Reuse exact no-op charts, penalize censored production cost, and switch between compacted, restored and transfer geometries. Keep a randomized reserve. |
| `startmat-grammar-research.OHZkAW3t` and `startmat-native-continuous.b2UELvMi` | Later 420 s fixed/adaptive comparisons ended at 59,724/59,727 and 59,729/59,721 on the two early seeds. Both methods tied at 59,562 intermediate and 59,446 late. Preparation and quoting cost 301–418 s versus 0.8–2.4 s for products and scope pricing. The rich late Source reached 59,443 using two appends. Twelve-hour native search reached 59,578. | Train on verified gain per full charge. Target Source-only cuts and buy new donors before more receivers per donor. Preserve continuation state. A 59,602 offer improved a 59,586 owner by two while a 59,595 offer did nothing. |
| `grammar-native-sweep-union`, `grammar-union-mode`, `startmat-three-frontiers` | All 40 draws improved under 12,288 quotes each. Matched charts beat best swept d4 early by eight and d1 early by four, tying intermediate d4. On the separate frontier study, 83/94 typed views closed by local floors and 510 post-seal retention prefixes gave zero delayed gains. The positive retained-production plus future control reproduced 59,914 → 59,913. | Archive under controlled capacity. Compare winner-only, distance and complementarity with the same future and charge repair. Keep old exact seed controls. |

### Which incumbent to beat

- **Regional versus global coverage.** `startmat-streaming-comparison` gave 59,560 ordinary versus 59,564 for either pool early, then a late tie at 59,451 with higher pool CPU. In `startmat-radius-band-comparison` wide first beat ascending 59,534 to 59,554 early. Local plus scout won by one late. `startmat-shared-dag` reused 44,802 nodes on one adoption and recorded 14 unchanged staging attempts. `startmat-live-grammar-targets` and `startmat-lane-scheduling` show why exact current-port prices cannot predict missing proposals. All 36 main cells matched the current minimum. Wider coverage still found 59,916 from 59,917 and 59,556 from 59,558 where narrow policies stayed flat.
- **Matched frontiers.** In `startmat-59918-matched-current` and `startmat-59443-matched-frontiers` both arms had four physical cores, 480 s wall, a 360 s search fence and 4 GiB. Unified SPR beat the early grammar arm 59,558 to 59,913, even with four recombination points in grammar. Both attained 59,442 late. Their separately charged union reached 59,441 in a 101.39 s cold chart. The control excluding the pure-refinement donor stayed at 59,442.
- **Raw Startmat at 59,946.** `universal-spr-grammar.Y6PJCZcr` reached 59,554 and the separate seedtree case went 1,642 → 1,605 with zero grammar gain. `startmat-deep-streaming.H0QRZ4ZW` resumed the 59,557 Source and reached 59,439 with a long lead and scouts. `startmat-pair-release-handoff.KvwdPgoP` improved this to 59,436 versus 59,437 baseline. The winning 17-atom layout saved at two originals while spending one elsewhere. `d1-d4-pair-release.ull2egcZ` found zero improvements on 356 paid pairs. Retain the uninterrupted lead and score all active originals.
- **Transfer and raw adaptive runs.** `adaptive-optimizer.yA9zIqzm` recorded 59,533 from raw in 275.48 s and 59,437 on a saved 59,439 handoff. `adaptive-records.5j5jcjNX` recovered d1 via protected regional work and d3 via pure refinement on a new tied endpoint. In `d1-d10-adaptive-comparison.3GiH1X2E` the strict handoff gate prevented enrichment on d5–d10. Treat these as SPR endpoints. Compare the ungated singleton runs separately.
- **Scale and time controls.** `20c-adaptive-comparison.i7hApPPB` started at 158,600. The retained Source gave 157,699 and post-run replay gave 157,698. The last private lease had just 2.6 s left for admission. MAT reached 157,655 with a 90-minute guard versus 60 minutes for adaptive. Measure pending admission and reserve time based on realized repair work. `startmat-strict-frozen-replay.XSdMlHMI` passed one-pass timing but failed sustained strict timing, 2.158 s versus 2.061 s. Repeat timing interleaved on isolated cores.
- **Latest distinct controls.** The matched singleton Startmat comparison in `same-tree-drift-qualification.lvUGGl18` ended at 59,422 / UA 1 in 1,454.57 s versus 59,454 / UA 2 for the better MAT control. The serial native reproduction took 1,322.89 s. `startmat-hamming-one.js9vnYuf` ended at 59,426 graft-only. Adding the original founder gave 59,423, and adding the historical 59,422 witness instead gave 59,420 / UA 1. This last result is an incumbent-assisted union. `startmat-chartability.X6YpzNTs` found at most four proper-node rows in the projected cohorts and higher work for some relaxations than for direct exact charts. Gate any compression overhead on actual row counts.

| Dataset | Raw DAG adaptive final | Same TREE drift handoff | Same TREE final | Matched best MAT | Larch3 time in same TREE study (s) |
|---|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,875 | 11,870 | 11,876 | 419.77 |
| d2 | 493 | 493 | 493 | 497 | 308.22 |
| d3 | 9,364 | 9,364 | 9,364 | 9,371 | 324.49 |
| d4 | 14,232 | 14,229 | 14,229 | 14,251 | 322.88 |
| d5 | 392 | 392 | 392 | 392 | 308.50 |
| d6 | 853 | 853 | 853 | 853 | 331.33 |
| d7 | 4,247 | 4,247 | 4,247 | 4,247 | 299.00 |
| d8 | 2,217 | 2,217 | 2,217 | 2,217 | 312.80 |
| d9 | 1,770 | 1,770 | 1,770 | 1,770 | 291.49 |
| d10 | 630 | 630 | 629 | 630 | 359.93 |

The two data sources for the table are `d1-d10-adaptive-comparison.3GiH1X2E/REPORT.md` and `same-tree-drift-qualification.lvUGGl18/REPORT.md`. On d6–d8 the latter study explicitly added 14, 12 and 4 co-optimal alternatives without improvement. Once a matching global certificate exists, compare time to verified optimum and time to proof on that basis. At every admission retain the old span, verify observations and UA, and report private literal, admitted literal, recombined score and any incompleteness independently.
