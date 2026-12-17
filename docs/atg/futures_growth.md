# Hidden words, weighted charges and the limits of linear pricing on d10

The native global interval stays **628–629**. Two findings matter for continuation.
Conditional pricing helps almost every split in a paired experiment. Some integer
cost profiles survive even an unrestricted linear price search on the same
support, yet a two-way case distinction eliminates them.

## A concrete obstruction

On the 309 distance-four assignments, six supports each fail for the same
18 assignments. Each support has two local cost profiles among them.
For each of those 12 cases, let m be the number of distinct observed words.
Absolute site caps sum to m. The observed one-change graph is disconnected.
Expand each multi-site change into individual steps, identify equal words
and take a spanning tree. With at most m steps there is room for exactly
one extra word. It must touch every observed component. Enumerating all
neighbors gives six choices. For **every** choice the audit exhibits a
color subset I for which deleting I leaves more than one plus the combined
caps on I components. Any spanning tree must exceed those caps.

Nevertheless, each vector is an exact convex average of actual spanning
tree count vectors across completions. The integer audit reconstructs 48
trees across the 12 cases, verifies connectivity and every edge label,
checks each forbidden mask by independent component counts and balances
every coordinate with denominators 9 or 4. Thus no linear inequality valid
on this union of spanning profiles can separate that vector, even with
arbitrary real coefficients. These trees realize local words only. This
argument leaves open stronger constraints using the other sites.

All twelve cases permit the same two branches. Write c for absolute site
costs with **zero-based** site IDs. In ascending packed hidden-word order,
indices 0, 4, 5 require c359 + c624 ≥ 6. Indices 1, 2, 3 require
c359 + 2 c497 + c624 ≥ 16. The actual caps are (1, 5, 4), giving 5 and 15.
These 18 vectors survived the cumulative square stage. For each graph the audit
computes both deletion deficits and assigns the graph to whichever side gives
a positive deficit. It enumerates pairs of nested masks from the graph-specific
capacity failures and the empty mask.
The first branch follows from a single deletion mask. The second sums
two nested masks on the *same* graph. The bounds apply at the tight
support total m. A future verifier could branch on that total, then on
the first sum. Its low side forces the second bound. The present audit
checks this obstruction offline and adds no bound to native receipts.

## Fractional search

For support P with excess debit b and site floors f, let s = sum(x on P) − b.
If the underlying row holds and s < 1, the target color budget is
q = f + x/(1−s). Search the convex hull of feasible completion tree
count vectors using conditional gradients for half the squared distance
to the box z ≤ q. Each linear minimization is a Kruskal scan of each
completion. Nested suffixes of its edge color order have simultaneously
minimal charges on that graph. Score their sums before minimizing across
graphs. For a resulting two-level vector y let W be the minimum tree price
minus y·f. The native h row is

    W sum(x on P) + y·x ≥ W (b + 1).

At equality in the underlying projection this follows from the tree.
Otherwise integrality pays the entire right side. The search is heuristic.
The retained proposals undergo exact graph reconstruction.

From 872,934 unit supports, 122,810 have zero hidden words at the given
debit and 32,305 have one. The root search found 30 charges. The root LP
moved from 626.49808584 to 626.49858019. On the first 384 of 467 historical
split prices, examine up to four leaves per support with absolute slack
below 0.15. Some reduced-slate prices violate the base row. Of 67,852 raw
candidates, 33,606 improve at least one price where the base row holds
within tolerance. Keep the ten highest violations divided by W+2 per
leaf. Their union contains 1,941 rows. None hits a distance-two or
distance-three assignment. The new root price is 626.49887757.

Cold local refits keep inherited payments plus up to 96 violated rows.
Compare the same leaf routes and parent payments before and after adding
only those 1,941 rows. The reported gain uses the 252 excess cap and
counts changes above 0.000001. Payment retention also checks cap 253.

| Leaves | Improved | Worse | Mean paired gain |
|---|---:|---:|---:|
| First 384 used for proposals | 384 | 0 | 0.00678244 |
| Remaining 83 | 82 | 0 | 0.00543619 |
| All 467 | 466 | 0 | 0.00654317 |

The held leaves share the tree and inherited constraints. This measures
within-tree transfer only. Minimum leaf charge rose from 627.04286228 to
627.04565759. The two local trees here are arithmetic controls.

The separate integer search found 25 rows hitting 12/55 distance-two
and 100/500 distance-three assignments. Effects overlap other menus.
The 1,996 claims from these three searches passed native replay at zero
payment in an older 627 receipt using 2,260,397,934 work. This tests legality.
The later distance-four search found 16 further single-graph rows hitting
two assignments, separate from the mixture experiment. A fresh distance-nine
vector yielded no hit. Testing 514,871 one-step support edits from 160
parents on a further 138-vector panel found no new row.

For the nine distance-three assignments still live at the nine stage, no
capacity obstruction survived the zero- and one-hidden scans. The separate
two-hidden scan tested 27,843 supports and 228,346 contacts, or 28,458
distinct local cap groups. All were feasible on their individual support.
Joint feasibility across different supports remains open.

## Reproduction

Use the repository Python environment and archived inputs. The saved
branch panel equals the first 384 rows of the completed panel exactly.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH PYTHONPATH=$PWD/docs/atg OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
base=$PWD/../ogi-phylo-results
W=$base/atg-cursors.dIplKHsI
R=$base/atg-repairs.F9LZ0XcE
S=$base/atg-stitches.OhN7cZKH
F=$base/atg-futures.nXwQj86H
G=$(mktemp -d)
L=$S/release/final/bin/larch3
function growth_run() { taskset -c 5 python -B "docs/atg/$1.py" "${@:2}"; }
g++ -O3 -march=native -std=c++20 -fPIC -shared docs/atg/futures_growth.cpp -o "$G/price.so"
taskset -c 5 python -B -m unittest futures_growth_test
growth_run futures_growth_prepare "$S/branch/end" "$W/dual/base.npz" "$G/data.npz"
growth_run futures_growth "$G/data.npz" "$G/price.so" "$G/root" --iter 24
growth_run futures_growth "$G/data.npz" "$G/price.so" "$G/branch" --iter 12 --panel "$F/growth/branch.panel.npz" --ply 4 --threshold .15 --defer
growth_run futures_growth_select "$G/data.npz" "$G/branch" "$F/branch" "$G/firstlp"
growth_run futures_growth_integer "$G/data.npz" "$G/price.so" "$G/int" "$F/branch/d2" "$F/branch/d3"
growth_run futures_growth_integer "$G/data.npz" "$G/price.so" "$G/four" "$F/branch/d4"
growth_run futures_growth_d3 "$S/branch/end" "$W/dual/base.npz" "$G/price.so" "$F/branch" "$G/final"
growth_run futures_growth_mix "$G/data.npz" "$G/price.so" "$F/branch/d4" "$G/mix.json"
growth_run futures_growth_audit "$W/dual/base.npz" "$G/price.so" "$F/branch/d4" "$G/mix.json" "$G/check.json"
growth_run futures_growth_edit "$G/data.npz" "$F/branch/margins.npz" "$G/price.so" "$R/signal/site629.txt" "$G/edited" "$F/branch/third" --source "$G/root.cuts" "$G/int.cuts" --parents 120
growth_run stitches_growth_replay "$L" "$W/growth/deeper-627" "$G/verified" "$G/int.cuts" "$G/root.cuts" "$G/firstlp.cuts"
growth_run futures_split_local "$F/split/panel.tree" "$F/split/panel.npz" "$F/branch/root" "$G/ctrl"
growth_run futures_split_local "$F/split/panel.tree" "$F/split/panel.npz" "$F/branch/margins" "$G/full"
growth_run futures_growth_compare "$G"
```
