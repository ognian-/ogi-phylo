# Ranking local exchanges on near-traceback trees

On the historical d1–d10 openings, **changing one physical choice along a near-traceback path** and rescoring exchanges from their three local branches found the two gains missed by the ordinary source prefix. The larger dynamic program over distinct topologies found exactly the same two donors. Changing the way multifurcations are resolved separately affected d3, d4, d6 and d10. None of these experiments improved the historical best intervals.

These are exploratory historical comparisons. The [archive](../../../ogi-phylo-results/atg-cursors.dIplKHsI/signal/) contains the initial scope in `plan.json`, the main screening tables, native offers and paid replays, followed by separate tie and regraft diagnostics. All ten starting grammars are the same `integrated/d*/run/grammar-000002` snapshots from `atg-alternatives.IorJGfXi`. They precede the historical best witnesses. Scores include the fixed universal ancestor.

## Where to look

[Forest and catalogues](cursors_signal.py) retain physical slots, labels and topology throughout construction. Joining adjacent fan entries in pairs and carrying the odd entry forward produces the baseline binary refinement. The size variant sorts every fan by leaf count and then minimum name before pairing. Both use aligned NNI traversal by that same size/name key after refinement.

For the first 128 derivations, compare native physical order, assigned mutation count, or nearest refined clade set. The last two order lexicographically by the two quantities in opposite priority. Distance is the number of internal clades outside the refined witness. Every slot has fixed descendant names, so at each binary join its additional clade penalty is constant across the product of child lists. A heap merges sorted products, truncating to 128 per node. A distinct variant also collapses repeated named binary trees at each OR, keeping the cheapest representation for this ordering. The child clades are disjoint, so distinct pairs yield distinct joins. Truncation still gives the first 128 distinct possibilities up to ties. This is a local enumeration cache. The donor grammar retains every physical production. Assigned count is an ordering proxy. Final filtering uses exact free-label Fitch prices.

In the simpler `cuts` control, find the nearest realization, replace one selected outgoing edge, and use the best completions of all untouched slots and the new subtree. Sort by assigned price and then distance, keeping at most 128. This used 417 complete source entries, including physical repeats. The full distinct nearest procedure used 1,170. Derivation counts omit internal heap operations.

A crucial refinement check came from [parents.tsv](../../../ogi-phylo-results/atg-cursors.dIplKHsI/signal/parents.tsv). The closest grammar tree differs from the witness by 51 refined clades on d2, 113 on d10 and 218 on d3 under physical fan order. Sorted fan pairing reduces minimum distance to zero in **all ten**. Distance therefore captures fan serialization as well as biological structure.

## Which exchange

At a rooted binary edge take the two incoming child messages A,B, their sibling C, and exterior D including the fixed reference. For one column, resolution AB|CD saves one relative to a star exactly if A intersects B, C intersects D and no state belongs to three or more branches. Indeed, when a state occurs at least three times the star already costs at most one. With at most one occurrence per state every resolution costs three. In the remaining case the star costs two and both pairs must have common states to bring this to one. The gain for AC|BD is its count of saving columns minus the AB|CD count. Packed bit planes implement both gains exactly, including tied state sets.

[The grid](cursors_signal_grid.py) ranks all alternatives using their own A,B,C and borrows D from the incumbent at the same aligned index. A second rule matches the named clade above A,B,C before falling back to index. Both are forecasts. Every retained exchange is charged its true source price minus its actual gain with the correct D. An aligned index can refer to different clades after a structural change.

With slack four, seven of the ten distinct nearest lists have at least 68 eligible trees. The table counts eligible named topologies including the incumbent. Prefix uses four incumbent-ranked indices. Near and sorted use distinct nearest order and two directly ranked indices. The sorted column changes fan refinement. All methods check the full incumbent neighborhood and can return a source without an exchange.

| Case | Literal | Refined | Eligible prefix | Eligible cuts | Eligible near | Prefix offer | Near offer | Sorted offer |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d1 | 12533 | 12533 | 1 | 14 | 68 | 12487 | 12487 | 12487 |
| d2 | 503 | 503 | 1 | 19 | 129 | 502 | 501 | 501 |
| d3 | 9415 | 9414 | 1 | 50 | 93 | 9412 | 9412 | 9408 |
| d4 | 14510 | 14504 | 1 | 58 | 88 | 14499 | 14499 | 14498 |
| d5 | 400 | 400 | 56 | 14 | 125 | 400 | 400 | 400 |
| d6 | 864 | 863 | 1 | 18 | 102 | 858 | 858 | 859 |
| d7 | 4290 | 4290 | 1 | 6 | 24 | 4284 | 4284 | 4284 |
| d8 | 2311 | 2311 | 1 | 5 | 10 | 2305 | 2305 | 2305 |
| d9 | 1809 | 1809 | 5 | 5 | 5 | 1799 | 1799 | 1799 |
| d10 | 644 | 641 | 1 | 20 | 86 | 640 | 639 | 640 |

[Two reversals](../../../ogi-phylo-results/atg-cursors.dIplKHsI/signal/reversals.tsv) explain the offer changes. On d2, index 93 had incumbent gain zero. The selected tree had assigned cost 505, exact cost 504 and a three-point gain at 93. On d10, index 35 went from −4 to +1 on a tree with assigned cost 648 and exact price 640. Both direct and clade forecasts got these gains right. A single changed physical choice found precisely the same parent and winner on each. Both survive slack two. The alternative sorted refinement loses the d10 gain.

For the distinct nearest lists with baseline refinement and slack four, a novel neighbor is a distinct named improving tree absent from the incumbent's improving neighborhood. A reversal also requires nonpositive gain at its incumbent index. Counts sum within-case sets over all ten.

| Transfer rule | Retained exchange slots | Novel | Reversals | d2 | d10 |
|---|---:|---:|---:|---:|---:|
| Incumbent top 4 | 8962 | 966 | 0 | 502 | 639 |
| Random 4 | 8962 | 4 | 3 | 502 | 640 |
| Direct 2 | 7522 | 552 | 33 | 501 | 639 |
| Direct 4 | 8962 | 989 | 34 | 501 | 639 |
| Clade 2 | 7522 | 656 | 101 | 501 | 639 |
| Clade 4 | 8962 | 1046 | 103 | 501 | 639 |
| Exact top 2 | 7522 | 679 | 159 | 501 | 639 |
| All | 542440 | 5327 | 779 | 501 | 639 |

The random control samples four positions once per case using Python seed 788039. Direct and clade retain the minimum price of the full finite list in every case. The gap in novelty could still matter when admitting more than one offer. With sorted fan pairing the full count of reversals falls from 779 to 41. Distinct assigned-price order yields 940 eligible trees and 12,424 novel neighbors under exhaustive evaluation, yet misses both improvements. Without deduplication nearest order yields only 99 eligible trees and misses both.

These are retrospective slot counts. Computing every A,B,C forecast is linear in the number of sites times positions using packed words. The research grid also computes exact exteriors at every position to compare all rules. Shared-cache preparation times in `*-cost.tsv` are marginal. The experiment establishes no wall-time speedup. The archived native prefix at slack two matches the grid on all ten for source counts, eligibility, price, selected position, moves, strict and novel counts.

## Paid checks

The [native materializer](cursors_signal_native.py) emitted and repriced 20 distinct nominations across the 30 principal arms. Every literal matched the archived solver. For the five cases with differing offers, [the follow-up](cursors_signal_pay.py) restored the same grammar, admitted the donor, then paid four rounds of two jobs with paths first, 5M path cap, seed 788039, 3M proof total and 120M verifier cap. Identical nominations reuse one run. All 12 branches passed external replay. These are matched restarts. A continuous run without a restart can differ.

| Case | Prefix jobs 2 / 4 / 6 / 8 | Near jobs 2 / 4 / 6 / 8 | Sorted jobs 2 / 4 / 6 / 8 | Fresh lower |
|---|---|---|---|---:|
| d2 | 498 / 497 / 497 / 497 | 495 / 495 / 495 / 495 | 496 / 495 / 495 / 495 | 379 |
| d3 | 9407 / 9405 / 9402 / 9397 | same as prefix | 9404 / 9400 / 9398 / 9393 | 3995 |
| d4 | 14489 / 14484 / 14479 / 14477 | same as prefix | 14489 / 14479 / 14474 / 14469 | none |
| d6 | 854 / 854 / 854 / 854 | same as prefix | 854 / 853 / 853 / 853 | 588 |
| d10 | 636 / 635 / 635 / 635 | 632 / 631 / 631 / 631 | 634 / 632 / 632 / 632 | 432 |

Totals across these five are 25,860 / 25,854 / 25,842 at eight jobs for prefix / near / sorted. Native suffix work including admission and verification totals 558,129,716 / 556,848,088 / 579,450,659. Proposal generation, independent quotes, pre-existing grammar construction and external replay are separate. See [paid.tsv](../../../ogi-phylo-results/atg-cursors.dIplKHsI/signal/paid.tsv) and [native.tsv](../../../ogi-phylo-results/atg-cursors.dIplKHsI/signal/native.tsv). Lower bounds did not differ by arm. The d6 sorted branch reaches the known 853 despite entering a point behind. The three sorted offer changes on d3, d4 and d6 came from the refined incumbent itself. This argues for testing more than one refinement.

A [supplemental tie comparison](cursors_signal_ties.py) isolated d10 source choice from exchange choice. On distinct nearest sources, fixed transfer picks index 269 at the same 639. Its trajectory was 633 / 632 / 631 / 631 with work 16,427,078. Direct transfer gives a faster early descent and ties by job six. The four-point terminal gain against prefix alone cannot be attributed to exchange ranking.

## Can a different attachment improve the historical best?

The exploratory [C++ scan](cursors_signal_spr.cpp) prunes every proper rooted clade Q and suppresses its parent. In the remaining tree R, the insertion state set on an edge is the Fitch join of the two incoming messages at that edge. The exact score is the price of R plus the inside cost of Q plus one per column where Q's message misses that set. Subdivision preserves the old optimum. Failure of the intersection forces at least one unit of extra cost, and connecting Q by one changed edge suffices. Include the root edge to the fixed reference and omit the original sibling edge. Repeated topologies count once for each physical cut and destination.

Every step takes the best strict move or a deterministic seeded neutral move when available. The program rebuilds and prices the selected tree. Python independently reprices final endpoints. For a transfer control, use the pre-detachment exterior on each candidate edge and shortlist two destinations per cut. This can double-count a detached subtree and is only a prediction. The exact scan drives the trajectory.

* From the d10 eight-job endpoints 631, 632 and 635, respectively 2, 3 and 6 strict steps recovered 629. The two-destination forecast captured the best price at all eleven productive steps and 86 of 439 strict moves on those scans. Over 16 scans per trajectory it retained 56,812 of 16,274,458 proposals. The control still ranks every edge. [Donation to each originating chart](cursors_signal_admit.py) of its own terminal and then three other 629 endpoints passed replay and stayed at 629 after each admission.
* [The d10 grammar at 629](cursors_signal_attach.py) gave 128 equal-price distinct starts. Four steps each tested 174,105,006 regrafts, with 2,017,983 ties and zero strict improvements.
* [All ten historical best owners](cursors_signal_late.py) from [the prior intervals](alternatives_intervals.tsv) were restored and replayed. Four scans each priced 30,193,460 regrafts, with 136,309 ties and zero improvements. The subsequent native incumbent NNI quotes were unchanged. This finite neighborhood result provides no certificate of global minimality.

The next economical experiment is to budget one changed physical production per nearest realization, try both fan pairings, and reuse exteriors by named clade. Require exact prices before admission. On the best witnesses, a joint intervention beyond one cut has more support for investigation than extending the same neutral walk.

## Replay

From the repository root, use the original sibling archives. The commands below recompute the grid, check the issued native commands and receipts against the saved tables, and repeat the C++ scans. The initial paid runs invoked external replay. The `--check` paths inspect existing native receipts. For a new sibling output directory create `signal/`, omit `--check` on first runs, and build the incumbent snapshot as shown.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
W=$(realpath ../ogi-phylo-results/atg-cursors.dIplKHsI)
V=$(realpath ../ogi-phylo-results/atg-alternatives.IorJGfXi)
cd docs/atg
taskset -c 8 python -B cursors_signal_test.py
taskset -c 7,8 python -B cursors_signal_grid.py "$W" --check
taskset -c 7,8 python -B cursors_signal_native.py "$W" --check
taskset -c 7,8 python -B cursors_signal_pay.py "$W" --check
taskset -c 8 python -B cursors_signal_ties.py "$W" --check
if ! test -f "$W/signal/incumbent/run/RESULT.json"; then
    mkdir -p "$W/signal/incumbent"
    taskset -c 8 "$V/release/final/bin/larch3" joint --shared-grammar \
      --source "$W/../atg-ab.AcpRA1PF/proofs/d10/lower/source.pb" \
      --out "$W/signal/incumbent/run" --unguided --rounds 0 \
      --proof-candidates 0 --proof-work 128000 --proof-total-work 128000 \
      --proof-preflight --verify-work 1000000 --seed 788039 || test "$?" -eq 3
fi
if ! test -x "$W/signal/spr-scan"; then
    taskset -c 7 g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror \
      cursors_signal_spr.cpp -o "$W/signal/spr-scan"
fi
for group in direct prefix size near; do
    taskset -c 7 python -B cursors_signal_attach.py "$W" "$group" --check
done
taskset -c 7,8 python -B cursors_signal_admit.py "$W" --check
taskset -c 7,8 python -B cursors_signal_late.py "$W" --check
taskset -c 8 python -B cursors_signal_summary.py "$W"
```

[Tests](cursors_signal_test.py) check all 50,625 nonempty four-state quartet combinations, small physical catalogues with duplicate topologies and both fan orders, local exchange gains against full rescoring, and exhaustive small-tree regraft counts and best prices at 1, 67 and 129 sites. The prototype assumes unambiguous unit-cost DNA, a fixed reference, and at least one active column for the regraft scan.
