# Root-conditioned repair and adaptive profile reuse

[Public commands](../../README.public.md#combine-repairs-within-each-root-alternative) · [Frozen donors](root_qualification.md) · [Generated donors](root_generated.md) · [Profile experiments](root_profiles.md) · [Archive](../../../ogi-phylo-results/atg-root.m5SE6Evt/)

**Keep both policies opt-in.** On the historical Startmat F,H,B pool the new producer lowered the shared grammar score from 59,416 to 59,412 using four missing contacts. The unrestricted exchange control matched it. On 96 generated cases unrestricted exchange was cheaper overall and reached six better scores. Root repair is useful when we want a short list of compatible changes, including several ways of realizing a gain. The experiments give no reason to replace ordinary exchange when it fits.

## One derivation through all the sites

The shared index in this experiment is a concrete derivation. A change to a slot selects an entire subtree, with all its original-site messages. Independently preferred columns cannot choose different root partitions or incompatible replacements for one slot. This is a use of the shared-index idea from the [ATG investigation](papers.md). The cost model remains the unit-cost parsimony model with free internal assignments and a fixed reference edge.

1. [Pool the inputs](../../src/larch3_root_grammar.cpp). Rank tips by name after checking the reference, original observations and sample ownership. A partition is the sorted tuple of the child leaf sets. Physical copies of an equal partition contribute their observed outgoing choices. The existing persistent Patricia leaf sets share subtrees across covers. Give a missing choice a mark identified by parent partition, child slot and replacement partition. An unmarked derivation in this pooled grammar may already recombine two physical copies.
2. [Compute a response chart](../../src/larch3_root_chart.cpp). For each partition keep an internal cost, sparse Fitch masks, child pointers and up to one or two distinct marks. A binary join merges sorted lists. A hard multifurcation votes over all children together. Before enumerating wide products, fix positions with a guaranteed winning state, then count the surviving combinations by multiplying slot polynomials truncated to the allowed degree. The UA cost is added at each root.
3. [Build proposals](../../src/larch3_root_discover.cpp). For each root collect the strict local savings of surviving traces against its own unmarked minimum. Trace back to the first changed slot along each differing path. Combine disjoint sets of marks on that root, rejecting competing replacements and checking that a nested patch's parent survives. The reachability filter uses at most 256 bits per response. When different parents share a bit, an exact traversal resolves a positive match. Rank by the sum of local savings charged against that root once. Keep the best forecast per support and filter supports matched by a smaller one.
4. [Reconstruct and score](../../src/larch3_root_repair.cpp). Follow the actual replacement paths, apply nested changes by partition identity and check every advertised mark. Reuse unchanged messages and recompute the affected ancestors, including the root edge. A forecast can be wrong in either direction. A better exact chart row within the contact cap always survives proposal truncation or a misleading forecast.
5. [Publish and admit](../../src/larch3_root.cpp). Reassign the selected layout and compare TOTAL and actual UA. Check tip identities and genomes again. In shared mode skip publication if the result cannot improve the incumbent. A strict improvement goes through ordinary literal intake, writer admission, chart settlement and an independent proof attempt. A resource stop in discovery gives the existing producer its remaining opportunity. The [controller](../../src/larch3_joint.cpp) admits global endpoints only through receipt verification.

### What the chart preserves

For rows A and B at the same interface, let their costs before the incoming edge be c(A), c(B). A sufficient dominance test is

~~~text
marks(A) ⊆ marks(B)
c(A) + count of sites s where mask(B,s) contains a state outside mask(A,s) ≤ c(B).
~~~

At a site counted on the left the incoming edge can cost A at most one more than B. At any other site A can match every parent state B can match. The subset condition preserves the right to substitute A anywhere B was affordable. On an already fixed position the actual edge charge is folded into the cost comparison. The chart indexes surviving rows by their mark sets, so a degree-two candidate needs at most four subset lookups.

With a completed chart this preserves the optimum with **at most** the smaller of the chart degree and contact limit. It need not preserve every tree that uses a specified set exactly. Combining three or four marks from a lower-degree chart is heuristic. The unmarked minimum, the chart optimum and the best proposal all concern restricted languages. None excludes a cheaper tree elsewhere.

### Reading the diagnostics

In `trace.json`, `winner` is the zero-based offer index. A null winner with `exact_row` set means the exact chart beat all priced proposals. In that case `exact_root` and `exact_marks` identify the selected support. Both indices null select the unmarked baseline on a completed run. The trace is advisory even if output publication later fails. Consult `verified` in the result or ledger before using a witness.

Both native exchange modes now charge semantic validation visits, including work spent on failed inputs. Under tight work limits an existing exchange task can therefore stop earlier. Compare work within the same build. The individual phase counters omit shared intake, trace writing and final publication, all included in total metered work.

## Checks and measurements

* In the [15-tip regression](../../tests/topology_certify/joint_root.py), the two unmarked roots cost 9 and 6. Four one-point changes on the first root reach 5. With a one-unit work cap the controller keeps the verified interval 5–6 and continues the usual search. With sufficient work the writer admits the new tree, and fresh replay verifies 5–5. Corrupting the advisory trace leaves both proof endpoints unchanged.
* The [exhaustive small-grammar tests](../../tests/topology_certify/root_repair.py) cover aliases, hard stars, reattachment under a relocated parent, an initially losing root and mismatched observations. In a one-trial test two local improvements suggest 9 but together cost 11. The exact singleton fallback retains 10. Under a one-combination limit another fixture retains the exact two-contact 3 over a proposal priced at 4.
* The [17 frozen comparisons](root_qualification.md) include d1–d10, two d4 order controls, a later Startmat pair and four configurations of F,H,B. The d-series pools had no improving missing contacts even under full exchange. These frozen comparisons leave earlier global intervals unchanged. In F,H,B native repair recovered 415 of 454 known strict supports, including all eight best supports and all 216 quartets with flat proper subsets. A separate direct DP breaking score ties by fewest missing links matched the four-link optimum.
* On [96 new simulated cases](root_generated.md), the degree-two producer attained the best score with up to four contacts on 93 cases and the unrestricted pooled score on 90. The six remaining gaps to unrestricted exchange were one point each. Of 748 repriced proposals, 159 cost more than forecast. This is why the exact chart fallback and whole-tree check matter.
* The [depth test](root_scale.py) exercised the installed binary on randomly ordered combs with one constant site and no competing partitions. At 99,000 tips it exported a verified zero-cost tree with 197,999 response rows. The [sum of memory-pool peaks](../../../ogi-phylo-results/atg-root.m5SE6Evt/validation/depth.tsv) rose from 32.7 MB at 12,000 tips to 281.0 MB at 99,000. These are allocation counters. This case tests depth and leaf-set sharing, with no evidence about response width on highly variable sites.

### The live Startmat run

The [run script](../../../ogi-phylo-results/atg-root.m5SE6Evt/joint.sh) uses the installed executable and accepts a fresh output path. The [ledger](../../../ogi-phylo-results/atg-root.m5SE6Evt/joint/LEDGER.jsonl) starts at generation zero on the 59,416 F tree. The first proof had 700 million production units. H and B were deferred because of graph size. A single repair request on F, the committed Source and both donors considered seven root alternatives and 18,377 missing links. It priced 415 offers. Its chosen root started at 59,418. Marks 3371, 8117, 10572 and 12271 brought it to **59,412 including UA 1**. The writer admitted it and committed generation one. One additional ordinary slice kept that price.

[Installed replay](../../../ogi-phylo-results/atg-root.m5SE6Evt/joint.replay) checked three commits and two proofs. The short run went from 48,615–59,416 to **48,615–59,412**. This measures a four-point improvement on the specified starting pool. A [separate fresh replay](../../../ogi-phylo-results/atg-root.m5SE6Evt/validation/strongest-startmat.json) of the stronger [phase C receipt](NATIVE-C.md#startmat) on the same observations still gives **52,783–59,406**. There is no new Startmat record or global lower bound here.

As a separate [five-input check](../../../ogi-phylo-results/atg-root.m5SE6Evt/cross/run.sh), we joined both 59,406 phase C literals to F,H,B. The [repair pass](../../../ogi-phylo-results/atg-root.m5SE6Evt/cross/repair/RESULT.json) counted 421 locally improving actions and 56,470 compatible partial combinations. None forecast a strict gain against 59,406. Both repair and [unrestricted exchange](../../../ogi-phylo-results/atg-root.m5SE6Evt/cross/exchange/RESULT.json) exported 59,406 including UA 1.

## Scheduling numerical reuse

The [adaptive provider](../../src/larch3_joint_pricing.cpp) charges a small comparison of the incoming literal digest before the first price of the batch. A changed incumbent starts locally. A consecutive repeat earns a persistent bank and further repeats can reuse it. Every hit depends on the same exact observation and ordered-child checks as [persistent pricing](NATIVE-D2.md#persistent-numerical-profiles). A digest collision can change the scheduling decision only. Overlapping sequential requests cannot take back a newer writer's adaptive bank. This is an option for the named contact producer. The root chart is rebuilt for each new request.

The [29-snapshot replay](root_profiles.md) matched the direct trial and winner hashes. Adaptive pricing saved about 41% of pricing work on d1 and d4, or 2.46% and 1.55% of the respective whole requests. Unconditional retention saved more on both. Across seven changing Startmat incumbents the adaptive policy cost only 231 units more than fresh pricing. On a deliberately fixed Startmat request promotion paid back on the fourth call. A bounded bank has a real reservation cost even while local pricing is active.

## What to try next

**Follow-up.** [Native adaptive expansion](NATIVE-EXPAND.md) now implements the optional pivot, neighborhood growth and incremental chart described below. [Joint experiments](expand_joint.md) track which improvements survive admission, further search and proof replay.

The [retrospective expansion](root_qualification.md#recovering-the-39-missed-quartets) connects local savings to grammatical availability. One mark belonged to all six pairs with savings above additivity. Allowing that mark for free and applying the original repair procedure failed to recover any of the 39 missed quartets. Including neighbors that share a slot or a child with the original winners, then running a restricted degree-three DP, recovered all 39. The rule was designed after examining the misses. It adds coverage without improving TOTAL.

Test this rule on new pools before extending the native chart. Also try the union of two beneficial pairs sharing one mark, as suggested by [generated case 16](root_generated.md). Charge the common mark once and recompute the actual joint cost. Freeze the pivot rule and compare it with random pivots, expansion alone, direct lexicographic exchange and an exact degree-four chart when feasible. Cache the unmarked rows and reprice only ancestors of affected slots. Measure work through export and the writer's next chart, including the cost of unsuccessful attempts. For reuse, test whether expected remaining repetitions justify promotion before the last scheduled batch. Keep discovery gains, verified score gains and global proof gains separate.

## Reproduction

See the [public usage guide](../../README.public.md#combine-repairs-within-each-root-alternative) and the individual experiment pages for commands and input pins. From the repository root, a fresh output directory and this installed binary suffice for the depth control.

~~~sh
python3 -B docs/atg/root_scale.py build/larch3 /tmp/root-depth
~~~

The [archive](../../../ogi-phylo-results/atg-root.m5SE6Evt/) for implementation `f6d3fec` includes the installed executable, replay helper, run commands, frozen inputs or hashes, detailed counters and CTest logs.
