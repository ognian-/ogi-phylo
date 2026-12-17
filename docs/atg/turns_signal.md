# Moving both attachment points and choosing the next search position

**The d4 upper bound falls from 14,229 to 14,227.** Two consecutive moves improve it by one point each. Both require relocating the connection on both sides of a cut. Separately, racing fixed cursors in one grammar rescues 42 points compared with alternating on earlier d1–d10 openings. Ordinary merged search still wins by 57.

[Archive](../../../ogi-phylo-results/atg-turns.jvVVmx1v/signal/) · [D4 final donor](../../../ogi-phylo-results/atg-turns.jvVVmx1v/signal/walk/d4/winner.pb) · [D4 moves](../../../ogi-phylo-results/atg-turns.jvVVmx1v/signal/walk/d4/summary.tsv) · [Opening-only forecasts](../../../ogi-phylo-results/atg-turns.jvVVmx1v/signal/offers.tsv)

## A broader late move

The earlier [one-sided regraft scans](cursors_signal.md) found no strict gain at the historical bests. [The new prototype](turns_signal_tbr.cpp) treats the reference as an extra fixed leaf. Cutting any edge of this unrooted tree produces two components. Suppress the degree-two endpoints and consider every pair of attachment edges, counting the original site on each component as an option. A singleton has just one option. Exclude only the original pair. Multiple representations of the same resulting topology are counted separately.

For one column, insert a point on an edge. Its state set at optimum is the intersection of the incoming Fitch sets when that intersection is nonempty and their union otherwise. The subdivision costs zero extra. Reconnecting two components costs one extra precisely when the insertion sets miss each other. Indeed, a zero-cost extension needs a joint optimum at a common state. Otherwise independently optimal assignments can be connected by one changed edge. The exact candidate score is the sum of the two component costs plus the count of disjoint insertion sets across columns. All internal states are free to change. The reference stays fixed even for cuts involving the root.

For each cut two passes compute bit planes for all incoming messages and insertion sets. A pair stops accumulating mismatches as soon as its cost exceeds the current tree. The best strict move is applied and checked by full-tree rescoring. In a tie, prefer a larger change in the set of sites requiring a mismatch across the bridge, then changing both endpoints, then a seeded hash. The initial d10 walk repeatedly reversed a cut. The second version also prefers edges with neither endpoint used for the last eight cuts, subject to equal score. Python independently reprices the extracted tree and the native checker prices it again. [Small exhaustive tests](turns_signal_test.py) compare to rebuilding literal trees for every attachment pair.

The first sweep on all ten historical best trees found just one strict move, on d4. In the first two d4 sweeps all 16 improving moves changed both endpoints. These counts include repeated topologies.

| d4 sweep | Before | Pairs | Both endpoints moved | Strict | After |
|---|---:|---:|---:|---:|---:|
| 1 | 14,229 | 66,208,376 | 62,034,528 | 1 | 14,228 |
| 2 | 14,228 | 66,420,228 | 62,246,380 | 15 | 14,227 |

Five subsequent sweeps retained 14,227. The checked endpoint has UA cost zero and SHA-256 `1e29ed10b96d4ce2600474ec5c86e4024df70ea47c042488ea23f17d16a4b540`. Independent readmission uses the exact historical owner. A finite move scan supplies no global lower bound.

## Ten earlier grammar openings

This is a historical study on familiar data. [The menu](turns_signal.py) uses the same ten `atg-alternatives.IorJGfXi/integrated/d*/run/grammar-000002` snapshots as [the previous study](cursors_signal.md). For each of two fan orders, physical and sorted by leaf count then smallest name, start from the nearest refined realization. Change one outgoing physical choice and keep the best completions of all other slots, ranking the resulting sources by assigned mutation count then clade distance. Keep at most 128 changes, plus the nearest path and the witness. Distinct physical choices can have identical named topology.

Allow four points of exact source excess. Rank the two best interchanges from local branch messages with the incumbent exterior borrowed by named clade or aligned index. Check their actual gains and allow returning the source unchanged. A is the cheapest offer across the two orders. B is a different topology from the other order, preferring a perturbed path. The pair is admitted A then B in every arm. The [plan](../../../ogi-phylo-results/atg-turns.jvVVmx1v/signal/plan.json) and hashed menus preceded native continuations.

The opening forecast combines the two donor grammars by matching the full physical vertex label and child partition. Across equivalent inside Fitch messages it keeps the cheapest total. This computes a coherent two-tree chart price with no access to the restored grammar's additional opportunities. On d4 this DP predicted 14,495 from children priced 14,498 and 14,499 using 1,349 joins for a language of 549,755,813,888 derivations. The native admission agreed. In contrast the two tied d2 fan offers at 501 yielded 501. Earlier a more expensive donor at 502 combined with a 501 to give 500. Keeping the two cheapest distinct offers can discard a useful complement.

Each [native run](turns_signal_paid.py) buys four two-job slices, paths first with 5M path cap, seed 788039, 3M proof total and 120M verifier allowance. The saved source and witness after the second admission agree across policies. Each branch has an external replay. Merged follows the chart. The other rules start with one slice each on A and B. Alternating continues A,B. Race chooses the lower current local score at each barrier. Gain subtracts the last local saving for that cursor, clipped at zero, before comparing. Both favor A on ties.

| Policy | Job 2 | Job 4 | Job 6 | Job 8 | Native work |
|---|---:|---:|---:|---:|---:|
| Merged | 46,927 | 46,857 | 46,816 | 46,754 | 1,142,229,913 |
| Alternating | 46,926 | 46,922 | 46,853 | 46,853 | 1,175,290,533 |
| Race | 46,926 | 46,922 | 46,853 | 46,811 | 1,186,297,103 |
| Gain | 46,926 | 46,922 | 46,853 | 46,837 | 1,184,319,578 |

Race chose A,A after warmup on all ten. Gain chose A,B five times, A,A four times and B,A once. The second warmup slice improved the common chart by only five points in aggregate. For example, on d1 the second cursor gained 131 locally while the chart stayed at 12,356. On d3, B moved from 9,412 to 9,408 with the chart at 9,401. Recombination cut its score to 9,399. The trajectory available after the next turn matters more than the local gain alone.

The work meter includes source intake, snapshot bytes, membership, producer, publication, chart, trace, proof and verifier work. Common proposal generation and replay CPU are separate. [The audit](turns_signal_grade.py) reconstructs the cursor choices and gains and sums the work at each completed publication. Its matched cap uses merged terminal work per case. This is a retrospective cutoff. No partial slice is credited.

At that [matched cutoff](../../../ogi-phylo-results/atg-turns.jvVVmx1v/signal/outcomes.tsv), each of alternating, race and gain published 44 of 80 jobs and scored **46,887**. On d9, ordinary search spent 93.3M for 1,770. Each dual policy spent about 29.2M and stalled at 1,799. A common job count alone hides both kinds of differences. The local proof attempts returned the same floors within each case. D1 and d4 yielded no fresh lower receipt at this small allowance.

## Opportunity cost of displacing a cursor

The [intervention](../../../ogi-phylo-results/atg-turns.jvVVmx1v/signal/decisions.tsv) pays A,B,A,A versus A,B,B,B on every case. The first two slices match in local and chart scores, source hash and witness hash. Measured work remains specific to each branch. The first plan beats the second by four on d3 and one on d10. The other eight tie. Following A after warmup thus captures every available terminal gain in this particular comparison. There are only two informative cases.

* More positive-gain splits selects B twice. The sum of the four best gains on splits absent from the other menu selects B three times. Both displace the productive d3 trajectory, costing four. Price minus the top four distinct split gains always selects A. A forecast using gain ranks three through six switches once and ties. No forecast beats simply retaining A.
* The coherent pair DP predicts all ten admission scores exactly. Forecast the first two jobs by subtracting the two largest improving split gains from each starting price. Total absolute error is 190 using A alone and 187 using the pair chart. At four jobs, using the top four gains, the pair chart scores 216 absolute error versus 217 for the better single projection. On d1 the pair forecast misses 111 points by job two. Bare NNI counts compress away much of the opportunity exploited by an actual paths producer.
* For [three post-hoc controls](../../../ogi-phylo-results/atg-turns.jvVVmx1v/signal/fixed-outcomes.tsv), d2, d6 and d10, keep both donors admitted. Extending just A for four slices totals 1,981. Just B totals 1,982. Pinning the original pre-admission witness instead scores 494, 853 and 630, one better on each than merged. It costs 90.0M against 58.1M. At the same three per-case work cutoffs as merged it publishes just four jobs and totals 1,992 against merged at 1,980. A useful next test would reserve access to a displaced cursor while letting a successful merged path continue.

The longer tree-bisection walks, including seven sweeps on each of d1, d3 and d4 and 128 on d10, retain 11,870, 9,364, 14,227 and 629, respectively. Their counts include repeated proposals. The d3 and d10 runs alone covered 225,035,920 and 374,003,564 cut and attachment triples. All 69 cursor branches and both d4 historical transfers have native replay receipts.

## Reproduction

Run from the checkout root with the archived sibling inputs. The menu and C++ scans recompute the choices. Native `--check` modes validate existing calls, artifacts and receipts. For a fresh output directory supply the same installed `release/cursor`, create `signal/`, copy `plan.json`, compile the scanner, and omit `--check` on first runs. All tree scripts assume ordinary unambiguous unit-cost DNA and a fixed reference.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
D=$(realpath ../ogi-phylo-results/atg-turns.jvVVmx1v)
cd docs/atg
taskset -c 13 python -B turns_signal_test.py
taskset -c 14,15 python -B turns_signal.py "$D" --check
taskset -c 14,15 python -B turns_signal_paid.py "$D" main --check
taskset -c 14,15 python -B turns_signal_paid.py "$D" fixed --cases d2,d10,d6 --check
taskset -c 14 python -B turns_signal_grade.py "$D" --check
taskset -c 14 python -B turns_signal_grade.py "$D" --fixed --check
if ! test -x "$D/signal/tbr-walk"; then
    taskset -c 13 g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror \
      turns_signal_tbr.cpp -o "$D/signal/tbr-walk"
fi
taskset -c 14 python -B turns_signal_cut.py "$D" d1,d2,d5,d6,d7,d8,d9,d3,d4 1 --check
taskset -c 14 python -B turns_signal_cut.py "$D" d10,direct,prefix,size 12 --check
taskset -c 13 python -B turns_signal_cut.py "$D" d4,d3,d1 7 --tabu --cpu 13 --check
taskset -c 13 python -B turns_signal_cut.py "$D" d10 128 --tabu --cpu 13 --check
taskset -c 15 python -B turns_signal_admit.py "$D" d4 --check
taskset -c 13 python -B turns_signal_admit.py "$D" d4 --label walk --cpu 13 --check
~~~

[The tests](turns_signal_test.py) check physical changes, coherent donor unions, cursor recurrences and work boundaries. For several eight-tip trees at 1, 67 and 133 columns they compare the C++ minimum and the counts of equal, strict and two-sided moves to independent reconstruction and full rescoring of each candidate.
