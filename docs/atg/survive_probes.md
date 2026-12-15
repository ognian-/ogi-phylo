# When does a second proof find a complementary lower bound?

**The most promising cases were the five whose prior receipt had zero counted blocks.** At a fresh 20M producer cap, ordinary discovery repeated its earlier lower on nine cases. On d8 the ordinary receipt failed to finish replay under 120M. A fixed proposal restricted to sites where the current tree pays more than the singleton floor improved d3, d4 and d7. Exploring other widths and shortlist sizes also produced improvements on d1 and d8. The five prior proofs with counted blocks all beat the fixed proposal. These are exploratory observations on ten frozen witnesses. The native controller study tests the scheduling decision under a lifetime budget.

## Paired observations

Each pair uses the same final grammar and checked literal. For d1 and d3 these are [two-round pilot snapshots](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/natural/pilot). The other eight use [16-round archived snapshots](../../../ogi-phylo-results/atg-realize.tKbsBRi2/natural/runs/main), arm `refresh` except d8 `keep-refresh`, whose compact prior replay succeeded. The checked d4 literal at 14,475 improved on the archived certified upper of 14,477. Each successful fresh replay checks its own upper and lower.

The fixed plan takes the first 24 available columns as candidates for each step, up to 12 sites per block. The menu column shows the best *observed* alternative among all tried plans including the fixed one, with shortlist × width. Extra probes targeted cases where the first receipt had no counted blocks. A dash means only the fixed plan was tested. The two work columns are millions of units for the indicated plan, fixed where there is no menu. Python planning is extra.

| Case | Prior L | Checked U | Ordinary L | Fixed L | Menu L | Shortlist × width | Produce | Replay |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d1 | 4,957 | 12,525 | 4,957 | 4,934 | 9,877 | 64 × 8 | 20.00 | 13.02 |
| d2 | 480 | 497 | 480 | 450 | — | — | 1.55 | 0.57 |
| d3 | 4,002 | 9,409 | 4,002 | 5,723 | 6,413 | 128 × 12 | 12.73 | 8.11 |
| d4 | 3,449 | 14,475 | 3,449 | 8,125 | 8,125 | 24 × 12 | 20.00 | 18.96 |
| d5 | 392 | 393 | 392 | 386 | — | — | 1.51 | 0.56 |
| d6 | 825 | 854 | 825 | 788 | — | — | 3.04 | 1.24 |
| d7 | 3,189 | 4,269 | 3,189 | 3,819 | 4,004 | 128 × 12 | 8.39 | 4.34 |
| d8 | 2,115 | 2,227 | unresolved | 2,095 | 2,130 | 400 × 12 | 4.25 | 1.95 |
| d9 | 1,756 | 1,799 | 1,756 | 1,693 | — | — | 1.72 | 1.06 |
| d10 | 583 | 632 | 583 | 535 | — | — | 3.02 | 0.79 |

## Why this partition

Let \(f_s\) be the number of observed states including UA minus one, and \(w_s\) the edge changes on the literal at site \(s\). The [proposal](survive_probes.py) orders sites with \(w_s>f_s\) by descending excess, descending number of terminals outside the most frequent state, then ascending original site. For current block \(B\), let \(t(B)\) count distinct projected tuples over the names and fixed UA. Add the available shortlisted site maximizing

\[
t(B\cup\{s\})-t(B)-f_s.
\]

Break ties by the standing order and close the block if every shortlisted gain is negative. Starting with \(t(\varnothing)=1\) selects the first remaining site. The score is the increment in the elementary tuple lower above singleton costs. Every tree projects to a connected graph on each block and must pay at least \(t(B)-1\) changes there. The native [counted-block proof](../../src/topology_certify_multiblock.cpp) can strengthen that floor with connectors, paired splits and exact chart exclusions. It charges untouched columns at their singleton floor. The literal only orders candidates. The only cross-receipt operation on lower bounds is maximum after matching reference and named observations.

Several parameter changes illustrate the scheduling tradeoff.

* Increasing the shortlist to 128 at width 12 gave d7 4,004 and d8 2,127. For d7 the successive connector, split and chart floors were 3,991, 4,001 and 4,004. Most of the gain was already present before chart exclusions.
* Admitting all active sites at 24 × 12 gave d7 3,824 and d8 2,099, slightly above the restricted plan. It left d4 at 3,427. Restricting sites makes the proposal cheaper but can omit useful partners.
* Seven of fifty planned proofs sealed no block rows within the cap and replayed the singleton floor. On d1, moving from 24 × 12 to 24 × 6 yielded 9,023 in 14.47M production units. On d4 the same narrower setting retained 6,408 in 16.37M units. This motivates sealing a completed prefix when later blocks run out of work.

## Limits and replay

The [six suites](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/probes/README.md) include all 50 count plans and ten ordinary controls. The experimental private producer `bffdbcf9` accepts explicit v1 count plans. The earlier public binary `590c223a` produced ordinary receipts and separately replayed every receipt in a fresh process. All 50 planned receipts and nine ordinary ones verified. The failed d8 replay spent 119,999,997 units and earned no credit. A separate 40M d7 sizing run also exhausted 120M verifier units. Neither failure invalidates its previously verified lower.

The standalone public control omits controller-specific grammar nominations and compact emission. These trials reset the caps and exclude Python feature extraction and partition planning from the native meter. Each manifest includes CPU time for constructing the plan after feature extraction. For example, 128 × 12 took 0.33 CPU seconds on d7. The menu used several fresh budgets and selected results after seeing them. This pilot establishes feasible evidence and parameter sensitivity. It cannot establish an equal-cost speedup, a historical record or an out-of-sample success rate.

To regenerate into a new directory from the repository root with the sibling results archive available, run

```sh
study=../ogi-phylo-results/atg-survive.CYM2Q0qV/probes
DEST=$(mktemp -d) bash "$study/reproduce.sh"
```

The [record check](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/probes/recheck.log) rederived all 60 proposals or controls, checked hashes and matched the reference and observation identities against the earlier verified lower receipts. In the original workspace, `bash "$study/reproduce.sh" --check` repeats that check without invoking Larch3.
