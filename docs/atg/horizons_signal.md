# From a cost vector to a tree on d10

In this experiment an exact payment on a small projection determines which edges of an unknown tree can carry mutations. That deduction serves two purposes. It rules out proposed cost vectors, and it supplies part of a topology even when the full vector is impossible.

**The search recovered 629 from all five usable partial trees.** Seven of ten trials reached 629 with seven distinct cost vectors, all different from the historical 629 vector. None reached 628. The full structural screen rejected the 14 prior E4 residuals and all 148 additional panel positions. These are replayable research exclusions using prior integer premises. They do not prove global optimality. None of the new exclusions has been incorporated into the native lower-bound verifier here.

The archive is `atg-horizons.MyeWrJQf/signal` in the adjacent results repository. Prices include the fixed reference as terminal zero. Positions in the text are one-based for sites and zero-based for panel rows.

## What a paid row tells us

Let a proposed optimum pay `c_s` changes at site `s`. A saturated unit projection means the sum of those costs equals the verified lower bound for that projection. Two tips spelling the same word on it must have a constant path at every projected site. Otherwise identifying the two endpoint words creates a cycle with a positive-length edge. Deleting that edge, spanning the resulting connected graph and copying zero-length tips would realize a cheaper projection. This argument also works with the reference present. Take the transitive closure per site.

The input includes only unit rows from the previously verified `atg-reversals.kWiz1OWq/branch/issued/proof.txt`, extracted by `reversals_dual_verify.extract`, and the elementary per-site lower bounds. `horizons_signal_setup.py` regenerates the 298-tip data and uses the prior equality kernel. Each `.in` row lists the price, 298 equality representatives, 298 known region labels and 298 nucleotides.

A minimum assignment with `c_s` changes has `c_s + 1` monochromatic regions, each containing a terminal. Recolor any terminal-free region with an adjacent nucleotide to save a change. Thus fewer forced blocks than regions already contradict the proposed optimum. With exactly that many blocks, distinct blocks are distinct regions even if the letters agree.

### Mutation edges as unknown clades

Root the tree at the reference. A changed edge at site `s` subtends a nonempty union of forced blocks, excluding the reference block. Each pair of incompatible regions at another site forbids a split that separates members of **both** regions. Such a split would have to be crossed by two constant paths of incompatible regions. A region can include arbitrarily many inferred vertices.

`horizons_signal.cpp` projects these constraints to bit masks of blocks. If a partial assignment puts members of one region on opposite sides, it unions the blocks of the other region. It branches on the next undetermined component only after propagation stabilizes. Search with more than 63 blocks, too many states or too many splits is omitted. Retaining a partial list as a complete domain would be unsound.

The single-site cover DP starts with a parent nucleotide `a` and an allowed terminal set `U`. Pick a terminal of a different letter. It must be in an immediate descendant mutation clade `C` of the current region. Pay one, choose the new letter `b`, resolve `C` with `b` and resolve `U \ C` with `a`. Enumerating masks in increasing integer order puts every proper subset first. The fast minimum allows additional assignments, so only a completed minimum above the cap yields a rejection. The sentinel 1000 denotes infeasibility. `horizons_signal_covers.py` also enumerates exact-cost families, requiring a named terminal in every region. All clades in different families chosen for a common tree must be disjoint or nested. Exact search checks that compatibility. The ledger records sites omitted at resource limits.

### How to test a 300-site solution against the other twelve

`horizons_signal_closure.py` removes any choice without support in another site's remaining domain. Gather the clades common to all remaining options at each site. Together these specify a partial tree. For every omitted site, price **all possible binary refinements** of each unresolved fan independently. Let `D_i(a)` be the child's conditional cost including its incoming edge. If the fan root has letter `a`, minimize

`|S| − 1 + sum_i min_{b in S} D_i(b)`

over nonempty subsets of the four letters containing `a`. Visiting all letters of `S` needs at least that many changes. Grouping like letters and allowing zero-cost binary resolutions attains the bound. A retained edge crossed by a forced constant path pins both endpoints to that letter. The synthetic reference edge is also priced. Different sites may choose inconsistent refinements, which relaxes the joint problem. A violation for even one site eliminates that choice. Test the common clades alone, then each optional family added to the common clades, and iterate. No branch beyond the first node was required in these panel rejections. An unresolved or limited search supplies no exclusion.

For E4 index 57 the exact family search retained 639 options on 300 active sites, with 12 omitted. The first compatible choice produced 125 nontrivial clades. Its unconstrained fan minimum was 630, including excess two at both 393 and 543. That one choice alone would be a weak negative. After compatibility propagation, site 499 had only two candidate families. Either requires at least nine changes at site 393, which has a cap of eight. One also requires thirteen at 543, where the cap is twelve. Pruning all remaining options took 14 distinct backbone checks. For E4 indices 12, 34, 48 and 52, the shared clades alone require 13, 12, 13 and 13 changes respectively at site 543 against a cap of eleven. The compact transcript in `explanation.log` comes from `horizons_signal_closure.py "$H/signal" 57 12 34 48 52 --explain`.

| Panel | Positions | Too few regions | Single-site contradiction | Incompatible families | Fan completion |
|---|---:|---:|---:|---:|---:|
| Prior E4 residuals | 14 | 0 | 7 | 2 | 5 |
| First unrestricted proposals | 4 | 0 | 4 | 0 | 0 |
| Exceptional control | 1 | 0 | 0 | 0 | 1 |
| E5 with site 543 at least the anchor price | 15 | 0 | 13 | 0 | 2 |
| Frozen test | 64 | 1 | 59 | 2 | 2 |
| E5 with +411 and −543, −612 | 64 | 0 | 39 | 11 | 14 |

These are panel positions. Repeated controls and overlap across other studies cannot be counted as independent discoveries. The prior 14 use full domains subject to the stated limits. The other 148 use a short-circuit order learned from the prior cases. See `menus.log`, `closure.log`, `quick.log`, `verified.log` and the per-index `.sol.json` and `.closed.json`. `audit.log` was a stopped preliminary full scan and has no role in the counts.

## Transfer to the 3,576 archived vectors

The order follows the 56 previous `remaining*.points` files, exactly as in `horizons_branch_roster.domain`. These are historical discrete candidates. No completeness claim over the unrestricted integer master follows from their size. The fast structural screen alone rejects 3,006. This comprises 20 impossible region counts and 2,986 single-site cover failures. Of the first failing sites, 1,567 were 372, 741 were 305, 181 were 543 and 136 were 612. These counts depend on the priority order. The first 18 tested positions are listed in `horizons_signal_gate.cpp`. The archive `all.gate` gives the first failed site (zero if unseen), route (1 for regions, 2 for cover), number of attempts, block count, split count, DP steps and minimum.

`branch/nearest5.json` defines a complementary subset of 674 positions after other screens. The fast screen alone rejects 573, leaving 101. Of those, the extended scan rejects 14 by single-site cover, 48 by incompatibility of whole families and 39 by conditional fan costs. That is all 101. Within the more restrictive 526-row subset the corresponding counts are 427, 12, 48 and 39. The directed overlap is recorded in `deferred.json`. These are separate channels over the same positions. Adding the lengths of overlapping rejection lists would overstate coverage.

The independent transfer then screened the other 469 open positions too. Across all 3,576, `full.json` records 2,986 fast single-site contradictions, 20 region-count contradictions, 62 more single-site contradictions, 303 incompatible family sets, 183 conditional fan failures, 21 compatible relaxed hierarchies and one resource limit. This gives **3,554 independent rejections** at the declared caps. Increasing only the last search cap to 300 for position 1629 closed it at 38 nodes and 177 price tests (`1629.log`). That makes **3,555 independent rejections**. The 21 leftover positions all lie outside the 674-position comparison set. Removing the quick 256-split cutoff on the 22 remaining positions recovered the same result, including the 38-node rejection for 1629 (`extended/`). A compatible relaxed hierarchy need not have a single binary refinement realizing all missing sites. The alternative rejection channels matter even after the structural sweep.

For the 101 only, run the following command at the repository root with the archived dependencies available.

~~~bash
/tmp/larch-atg/env/bin/python -B docs/atg/horizons_signal_tail.py ../ogi-phylo-results/atg-horizons.MyeWrJQf
~~~

This command checks hashes of the previous verification inputs, equality library, panel, cached first-pass screen and 56 vector shards. It recompiles both structural kernels in a temporary directory, regenerates the 101 inputs from the vectors and previous receipt, and compares the final ledger exactly. It assumes the earlier native receipt was checked. The independent recompile and replay of these 101 cases succeeded, recorded in `replay-tail.log`. All 101 were also independently priced at exactly 628 against 1,218,607 rows before this rejection step (see `branch/tail.json`). Append `--all` to reconstruct the fast screen itself and price the other 469 open positions too. The 101-row option does not require the other 469 outcomes.

### Limits

* The fast screen admits at most 50 forced blocks per site and 800 split-search nodes, with at most 256 candidate splits passed to the DP. The extended scan admits 63 blocks and 100,000 nodes, stops split enumeration above 24,000 candidates and skips menus above 256 in quick mode. The full E4 scan uses the larger split list.
* Minimum cover stops after 25 million transition attempts per site. The Python exact family search stops above 250,000 candidate visits or 3,500 families per subproblem. Sites with incomplete domains are omitted. Their prices can still be lower-bounded over the remaining hierarchy. A limit by itself cannot justify a rejection.
* The compatibility search allows 3,000 nodes, followed when needed by up to 30 family search nodes with soft costs. A limit there remains open. Single-site rejection is permitted only with a completed minimum or complete empty family list.
* The historical binary TBR calls allow 5 billion work, 512 MiB and 30 seconds per step with at most 24 steps. All ten branches reached an explicit complete no-gain scan. The agreement-forest calculation allows three million hypothesis pairs per anchor and target. Its observed maximum was 386,669.

## Physical optimization

Use either the intersection of each site's exact options before cross-site pruning, or the first joint compatible menu. The former retains only mandatory splits. Each remaining fan is refined bottom-up. A tentative parent consensus uses incoming and outgoing star messages. A pair receives credit for sharing a change when its Fitch masks intersect but neither intersects the consensus. Disagreement incurs an additional penalty. Try eight refinements including the deterministic order and seeded reweightings, then choose the cheapest literal, breaking ties by excess above the target and trial number. No historical witness topology enters the clade choices. The historical witness supplies the same names, alignment and fixed-reference metadata for export.

The full d10 fixed-reference Fitch counter, the native literal readback and native exhaustive TBR must agree. Each step uses `joint --tbr-donor` with zero endpoint limit and stops at the first no-gain scan. All 69 scans together charged 77,560,761 native work units. This excludes the offline projection, reconstruction and unification costs. The two arms have equal trial counts but different TBR path lengths.

| Prior E4 ID | Forced clades | Joint clades | Forced start → endpoint | Joint start → endpoint |
|---|---:|---:|---:|---:|
| 12 | 106 | 129 | 639 → 632 | 634 → 629 |
| 34 | 102 | 126 | 639 → 630 | 635 → 629 |
| 48 | 105 | 127 | 639 → 630 | 634 → 629 |
| 52 | 108 | 129 | 640 → 629 | 636 → 629 |
| 57 | 101 | 125 | 636 → 629 | 634 → 629 |

The joint #57 witness in `refined/57-menu/04/witness.pb` has increases at 393, 435, 439 and 543 and decreases at 39, 156, 171 and 384. Its excess above the rejected vector is three. The second #57 witness from mandatory splits actually lowers site 543. `anchors.json` lists all 667 absolute costs, changed sites, relative paths and SHA-256 values for each final witness. `refined/*/paid.json` binds every input and output in order. The original source and all ten final trees pass independent binary pricing, and none failed the accelerated exclusion screen in 160 site trials.

To test recombination, combine named clades from the original tree and every paid step. Permit all decompositions whose child clades exist, then add a union of intersecting clades whenever a decomposition via an existing difference is available. The conditional Fitch chart uses safe dominance for every exterior. Clades rose from 1,361 to 11,809, binary decompositions from 1,685 to 58,973. Across the final 634,925 exact profile joins the optimum stayed at 629. This search is exact only for the generated grammar.

## How far does a different price vector move the physical tree?

One TBR deletes a connection and rejoins two trees. A sequence of `k` TBR moves leaves an agreement forest obtained with at most `k` cuts in the original tree. This follows inductively since an additional cut can split at most one existing component. The component forest is a restriction of the final tree, so its independent per-site payments cannot exceed the target. For every site where the anchor costs more than the target, demand the corresponding decrease. `horizons_signal_radius.cpp` propagates the exposed Fitch mask and the Pareto frontier of decreases indexed by cuts. With identical masks a larger decrease dominates. Every physical edge, including the reference attachment, is cuttable once. Empty components and unpriced reconnection are allowed, so passing the test does not exhibit a TBR path. Values six mean at least six, since the search stops after five cuts. At most sixteen demand sites are retained. The 162-position panel needed at most thirteen.

Against the original witness, the projected minimum was three for 18 positions, four for 75, five for 49 and at least six for 20. Taking the lowest requirement over all eight 629 anchors gives two for 8, three for 83, four for 54 and five for 17. This quantifies why different physical anchors can matter even after the incumbent price stalls. It also distinguishes proximity in site counts from actual editability. For #57 the joint anchor still needs at least three edits.

On all 3,576 positions, taking the best bound across eight anchors reduced the necessary projected cut count in 2,486 cases. Counts for one through five cuts and for at least six were 5, 92, 939, 1,906, 614 and 20. The five one-cut positions demonstrate the limits of this relaxation. Exhaustive native TBR already ruled out an improving one-edit neighbor of each new 629 anchor. On the 99 eligible tail positions, the minimum counts were two for one position (2048), three for 31, four for 53 and five for 14. None survived the mutation-family tests. See `broad.json` and `summary.log`.

## Reproduction

Run in the repository with the sibling results archives available, a C++20 compiler and the existing Python research environment.

~~~bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
H=../ogi-phylo-results/atg-horizons.MyeWrJQf
python -B -m unittest discover -s docs/atg -p 'horizons_signal_test.py'
python -B docs/atg/horizons_signal_verify.py "$H"
taskset -c 15 bash docs/atg/horizons_signal_replay.sh "$H" broad
~~~

The shell script uses a new sibling directory and compares deterministic outputs against the original archive. The main 162-position reconstruction and all physical manifests matched after recompilation and regeneration, captured in `replay.log`. Omit `broad` to skip the extended transfer and radius runs. The tests compile fresh binaries in a temporary directory, compare unresolved fan prices against exhaustive binary refinements, check small site menus, a forced crossing and a cut witness. The screen depends on the earlier verified integer projections and their source binding. Production acceptance would need a native replay of every added proof rule.
