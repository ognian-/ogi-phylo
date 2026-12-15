# Realizing folded prices with physical donors

**One carefully assembled donor can attain the chosen root's exact folded optimum in the binary-triplet family.** The donor carries the requested contacts, copies the complementary slots of an optimal derivation and uses an existing parent genome. Across 432 requests, native admission improved on 116 ordinary grafts and tied 316. Follow-up searches showed much less certain benefits.

## Which topology can a physical chart select?

The [generator](realize_trials.py) creates 144 fresh founders from a new seed, divided into four pilot, 80 training and 60 held cases. They use the [two-root triplet construction](frontier_trials.md) with 28 named tips. Both competing top partitions have eight binary triplet choices and two anchor pairs. All four initial inputs remain active. The first two use their optimal ancestral assignments. At the two subsequent additions, the new top genome can be copied from the original donor of the same partition, with all descendants optimized conditional on that genome. Cycling the founder index modulo four balances the four combinations of these two copying decisions.

Let $S_i(r,h)$ be the set of resolutions installed in slot $i$ at a physical top node with partition $r$ and stored genome $h$. In this family the exact sets of supported triplet masks are

$$
P_r=\bigcup_h\prod_i S_i(r,h),\qquad
F_r=\prod_i\bigcup_h S_i(r,h).
$$

The physical chart must share the same $h$ across all slots at the selected node. The folded chart pools choices by partition. In either chart the whole tree is scored with free internal states and a fixed-reference UA edge. Copying an ancestral genome changes the possibilities for combining branches. Its literal mutation cost need not survive reassignment.

The code enumerates 512 complete tree shapes per founder. It computes the union of products using bit masks, then independently recovers the actual input trees and top genomes from serialized files and enumerates Cartesian products. Every snapshot uses an independent unscreened native access call. The [checks](../../../ogi-phylo-results/atg-realize.tKbsBRi2/physical/snapshots.tsv) agree on 432 physical prefix prices, 5,040 folded singletons, 26,928 folded pairs, named root and edge identities, and reachability. Native diagnostic work ranged from 150,098 to 1,467,050 units per call. This excludes donor loading and submission.

The [12 action choices](realize_actions.md) are fixed using only the prefix through time 2. They include three partners for one anchor under one root, each installed jointly with ordinary optimal labels, jointly with the earliest stored root genome, or separately. Three controls hold, submit the anchor alone or use a pair from different roots. A separate random stream then selects the next donor's root, two currently missing edges and whether to copy the earlier top label. Future prices are stored separately. The [forecast study](realize_geometry.md) and original native comparison retain their own choice seal.

## A constructive result for the chosen parent

Suppose a request installs one previously absent bit at each of a set of distinct slots of partition $r$. Take the best folded derivation $z$ under that root after opening the requested choices. Its price $L_r$ minimizes over all options, so it may leave any requested choice unused.

1. Copy the resolutions of $z$ at every unrequested slot. All these resolutions are already historical under $r$.
2. Put the requested bits at the requested slots, even where $z$ uses the old resolution.
3. Copy the genome of one physical parent with partition $r$, optimize the descendants conditional on it and submit the literal.

**Proof.** Each requested slot previously had exactly one possible bit under $r$ because its other bit was missing. Every old realization therefore supplies that old bit. After admission the chosen realization supplies both bits at every requested slot, and supplies the target bit at every other slot by construction. Thus $z$ belongs to the new physical product. All newly supported configurations are in the enlarged folded product, so the new physical optimum under $r$ is exactly $L_r$. Writing $B_P$ for the earlier best physical score across roots, the new overall physical price is $\min(B_P,L_r)$. The other root's physical options are unchanged.

This proof uses independent slots, binary choices, one common affected parent, free reassignment and an additive merger that preserves the donor and existing edges. With a larger alphabet, a target may need an old choice unavailable in the selected realization. Then the sufficient check is whether the same physical parent supplies **every** old choice that the requested bits overwrite. A lower-level subtree in a deeper grammar may also require a compatible physical realization. The formula establishes a minimum within the active grammar. It has no all-topology lower-bound authority.

[The constructive implementation](realize_phase.py) chooses the earliest matching root genome and breaks target ties by lowest bit mask. It scans 16 or 32 admissible masks per pair from the precomputed tree scores. A scalable variant can start from an available folded traceback. Check the common physical parent condition, retain every unrequested subtree of that traceback, then verify the actual emitted tree and committed chart.

### Where the remaining gap goes

The [432 native probes](../../../ogi-phylo-results/atg-realize.tKbsBRi2/phase/probes.tsv) agreed with the predicted overall physical minimum in every case. The three pairs from each founder are repeated measurements.

| Scope | Pairs | Ordinary graft | Constructed donor | Folded envelope | Strict improvements |
|---|---:|---:|---:|---:|---:|
| Pilot | 12 | 5,146 | 5,135 | 5,135 | 3 |
| Training | 240 | 98,520 | 98,359 | 98,325 | 58 |
| Held | 180 | 76,438 | 76,287 | 76,272 | 55 |

In the remaining 26 cases the competing root had a lower folded score inaccessible to the first donor. A second donor materialized the competing root's minimizing tree using only historically installed resolutions. [All 26 checks](../../../ogi-phylo-results/atg-realize.tKbsBRi2/phase/completion.tsv) closed their residuals, 49 units in total, without changing the catalog of named installed and missing edges. This additional control used 1,735,197 chart and 439,287 membership work units. It is separate from the one-donor search comparison.

## Same request, different companion slots

We [fixed the follow-up](../../../ogi-phylo-results/atg-realize.tKbsBRi2/phase/plan.json) after locking the original policies. It reuses the 60 held founders and fixes partner 0, the cheapest current folded pair for the seeded anchor. Each arm uses the same top genome, requested pair, one donor, next donor, seed, proof budget and two one-job unguided search slices. The ordinary graft keeps the original donor's choices at untouched slots. The constructed graft takes them from the minimizing folded derivation. This is a follow-up on the same roster, so independent replication is still warranted.

| [Paired totals](../../../ogi-phylo-results/atg-realize.tKbsBRi2/phase/comparison.tsv) | Ordinary graft | Constructed | Saving and 95% interval | Lower / tied / higher |
|---|---:|---:|---:|---:|
| Committed after action | 25,434 | 25,366 | 68 [44, 94] | 23 / 37 / 0 |
| After exogenous arrival | 25,425 | 25,363 | 62 [39, 87] | 23 / 37 / 0 |
| First search | 22,525 | 22,526 | −1 [−106, 101] | 13 / 37 / 10 |
| Terminal literal and verified upper | 20,763 | 20,706 | 57 [−58, 167] | 12 / 38 / 10 |
| Verified lower | 7,504 | 7,504 | 0 [0, 0] | 0 / 60 / 0 |

Intervals use 10,000 paired founder resamples of summed savings. Each arm replayed 180 proof receipts. Immediate gains are reliable under the stated assumptions. The terminal interval includes deterioration. Chart work for the action rose from 4,474,505 to 5,458,353 units and total metered native work from 532,923,655 to 533,727,863. For the 60 fixed choices, the separate Python construction and checks consumed 3.67 process CPU seconds including founder setup. These costs do not establish equal-time performance.

## Reproduction

The generator and the supplementary construction use Python and NumPy. The archive is [atg-realize.tKbsBRi2](../../../ogi-phylo-results/atg-realize.tKbsBRi2). From the repository root, verify existing inputs, measurements and comparison tables with the commands below.

```bash
export OPENBLAS_NUM_THREADS=1
q=../ogi-phylo-results/atg-realize.tKbsBRi2
exe=../ogi-phylo-results/atg-frontier.hFN694A2/loss/install/bin/larch3
python3 -B docs/atg/realize_trials.py "$q/physical" verify
python3 -B docs/atg/realize_phase.py "$q" check --exe "$exe"
```

For a fresh physical cohort replay, run `realize_trials.py OUT generate`, then `realize_trials.py OUT native EXE` and `realize_trials.py OUT verify`. The original action and forecast studies consume that directory as `physical/`. After reproducing their held plan, choices and action table, call `realize_phase.py BASE create`, then `validate --exe EXE`, `search --cpus 0,1` and `price` with the same base directory each time. Choose available CPU IDs. The construction seals the action bytes before running probes. Searches use the paths pinned in the prior held plan. The archive's absolute paths must still resolve for replay.
