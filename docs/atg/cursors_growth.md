# Connectivity, edited partners and the d10 lower bound

The native d10 interval improved from **625–629 to 627–629**. The first
direct version 5 proof of 627 in this study is `growth/search-627`.
`growth/deeper-627` raises the exact unrounded charge further. Both use the
same source upper witness and actual UA 0. [Branching](cursors_branch.md)
also reached 627 on an earlier bank using a split proof. We do not add these
gains together.

## Pricing controls

The prior `final` bank from [alternatives](alternatives_growth.md) has
821,415 inequalities. We froze all 61 archived 625 assignments. Each
assignment represents an integer vector of excess costs and occurrences.
Its existence limits what a relaxation can prove. It gives no tree.

We evaluated the attachment estimator on all 807,297 indexed projections.
344,937 had three through eight components. The pass used 193,467,013
attachment visits with 127 local caps. It suggested 5,382 stronger prices,
of which eight strictly challenged the LP or a frozen integer. Admitting
these eight excluded 40 of 61. The numerical fit stayed at 624.324504.
[Attachment replay](cursors_cover.md) tests the new claims and ablates
their contribution.

We then drew 90 shared partial blocks from lifted, paid and nearly binding
supports. Each trial tested **all pairs** outside the partial block drawn
from the cheapest informative site representatives. This produced 1,112,012
tests, counting shared candidates across trials, including 666,719 chart
queries, 493,009,688 visits and 601 local caps. In 326,189 cases the
attachment price exceeded the contact estimate. For every shortlist we
used a common LP and point mixture and the same random perturbation. We
excluded known dominating prices and kept 32 offers per trial. All arms
received the strongest common price for evaluation.

| Ranking | Distinct nominations | LP violations | Rows hitting a survivor | Distinct survivors hit out of 21 |
|---|---:|---:|---:|---:|
| Diversity | 2,880 | 39 | 0 | 0 |
| Contact and metric | 2,867 | 59 | 27 | 18 |
| Attachment | 2,864 | 118 | 38 | 18 |
| Shuffle | 2,880 | 5 | 0 | 0 |

For proof discovery we separately kept all 2,681 strictly violating offers.
An independent regrowth pass retained one seed per distinct response mask,
supplemented these by paid and tight supports, removed part of each support
and extended them greedily using connectivity and current pressure.
Its first round also hit 18 of 21. The sets of three survivors were
disjoint. The combined `anchor` excluded the whole original panel. Among
6,828 offers with 33 distinct nonempty response masks, the minimum cover
uses three. We replayed those three as supplemental claims on `plain-625`
and verified rejection after raising the first debit by one. A new
assignment `branch/panchor.point` survived all three and the full anchor.

## Changing what is paired

The paired rule combines two independently checked projection costs with
a bonus bounded by the cycle rank of their observed bipartite graph. A
site shared by both blocks spends capacity twice. We check the aggregate
coefficients including repeats, weight ordinals and integer prices before
clipping and native replay. Any shape used as a projection must qualify
again as an ordinary weighted row. The compact encoder puts the paired
terms before the rounded cuts so their primitive references are unchanged.

| Snapshot | Rows | Numerical price | Native version 5 lower |
|---|---:|---:|---:|
| Pairs alone after lifting | 824,096 | 624.342796 | 625 |
| Anchor incl. first regrowth | 828,235 | 624.346261 | 625 |
| Blend incl. five more regrowth rounds | 858,474 | 624.525234 | 625 |
| Joined, anchor plus 20,000 pair proposals | 848,235 | 625.283482 | 626 |
| Current, blend plus 30,963 proposals | 889,437 | 625.506339 | 626 |
| Search, five rounds editing paid operands | 946,234 | 626.034772 | 627 |
| Deeper, nine rounds on a new challenge | 993,396 | 626.214579 | 627 |

The joined and current fits use [paired proposals](cursors_branch.md) and
[repeated separation](cursors_dual.md). Search mutates both paid single
blocks and the operands of paid pairs. It attempts single insertions and
samples up to three deletions per support followed by all representative
insertions. Positive new operands within 1.01 of the LP or tight or
violating on any challenger are matched against paid pivots. We retain
standalone violations and up to 8,000 new paired violations per round,
favoring hits on the integer panel. After each batch the LP separates
over the entire restored bank, including the inherited rounded rows.
This is a finite heuristic menu. We use only individually replayed
premises in a proof.

On search the sequence was 625.667636, 625.766791, 625.825873, 625.911555
and 626.034772. The native charge is **6260347714653 / 10000000000**.
Of its 146 paid terms, 55 use pairs, including 46 using newly edited
supports. Fifty-two pairs overlap and nine earn a bonus of two. Capping
each bonus at one while holding the allocation fixed loses 0.3055271109.
The altered receipt replays at **626**. This isolates the importance of
the second independent cycle for this packing. A new optimum under a
rank-one restriction was not computed. The deeper receipt pays 126 terms,
65 paired and one rounded, and replays at **391384111761 / 625000000**.

## A sparse square test for the next barrier

The assignment `branch/s627.point` satisfies all 946,234 search rows and
all 993,396 deeper rows, including the auxiliary and rounded coordinates.
Pricing every pair among a sample of 12,000 tight search rows including
87 paid ones found zero cycles in 71,994,000 pairs. A different approach
**found two inequalities that each exclude this point**.

In a four-cycle choose one non-largest class C in the left projection and
one non-largest D in the right. Every cycle offers such a choice and C,D
must intersect. Index C by its exact bit mask on the 298 d10 terminals.
For each terminal u, store G(C,u), the union of the classes containing u
that co-occur with C as a distinct class of the *same* projection. Drop
singletons, which cannot belong to a square. Compute

    L = union of G(C,u) over u in D
    R = union of G(D,v) over v in C.

A square exists for this C,D if and only if C and D intersect and L and R
intersect. Pick t in the former and w in the latter. The left projection
witnessing w groups t with v and u with w. The right groups t with u and
v with w. Each side picks its own projection. Thus taking a union
separately on each side preserves the existential test. The reverse follows
by reading off any square. Only the four-cycle test is exhaustive in the
supplied menu. Longer cycles and interactions between slack rows remain
open.

The deeper prefix has 872,934 clean, positive, unit-weight supports of
width 2–32. Its 239,295 tight supports reduce to 5,243 distinct non-largest
repeated classes. The test identified 195 class pairs. Choosing a witness
for each gave 11 distinct unordered quartets. Minimizing LP slack
separately over both sides gave two support pairs in zero-based row IDs,
(152083, 859454) and (152083, 842349). Each side is tight, so each bonus
of one excludes the assignment. Both were appended at zero charge to
`quartet/proof.txt` and independently accepted by native replay. This
checks those premises without increasing the claimed 627. The comparison
to the 12,000-row sample also changes the support bank. It illustrates the
value of the exhaustive test, without estimating a speedup.

The follow-up branch run reached its 65-second limit without resolving
the edited bank. The separate [transfer study](cursors_branch.md) found
17 exact 627 replacements after adding both rows. Reprice the whole panel
under this square test, deduplicate masks, then consider higher-nullity
pairs with positive slack. The present experiments establish no 628 proof.

## Reproduction

Run from the checkout with the ATG Python environment. W is the archived
run and Y a fresh working folder at the same nesting depth. Use the
archived branch and dual artifacts from their companion studies. For
independent replay of the direct proof, only the published source,
receipt and verify script are needed.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
R=$HOME/github/ogi-phylo-results
W=$R/atg-cursors.dIplKHsI
L=$W/release/install/bin/larch3
(cd "$W/growth/search-627" && "$L" --script-mode submission --script verify.l3)
Y=$(mktemp -d "$W/reproduce.XXXXXXXX")
cp "$R/atg-alternatives.IorJGfXi/growth/audit.points" "$Y/"
cd docs/atg
python -B cursors_growth_test.py
for pair in prices:preserve_growth_metric chart:alternatives_cover cross3:cursors_growth_cross fast:cursors_branch
do
  g++ -std=c++20 -O3 -march=native -fPIC -shared "${pair#*:}.cpp" -o "$Y/${pair%:*}.so"
done
args=("$Y" "$R" "$L")
python -B cursors_growth.py "${args[@]}" final lift "$Y/audit.points"
python -B preserve_growth_profile.py "$Y/audit.points" "$Y/lift-offers.json" --output "$Y/remaining.points"
python -B cursors_growth_pairs.py "${args[@]}" lift pairs "$Y/remaining.points" --anchors "$Y/lift-offers.json" --publish
python -B cursors_growth_frontier.py "${args[@]}" lift front "$Y/remaining.points" --anchors "$Y/lift-offers.json" --rounds 6
python -B cursors_growth.py "${args[@]}" pairs anchor "$Y/audit.points" --menus "$Y/front0-offers.json" --publish
python -B cursors_growth_cover.py "$Y" "$R/atg-preserve.NpNf9xFy/growth/plain-625" "$L" --menus "$Y/"{lift,pairs,front0}-offers.json --points "$Y/audit.points" "$W/branch/panchor.point"
python -B cursors_growth.py "${args[@]}" anchor blend "$Y/audit.points" --menus "$Y/"front[1-5]-offers.json --publish
python -B cursors_growth_receipt.py "$Y/anchor" "$W/dual/joined" "$W/branch/rows-proof.json" "$Y/joined-626" --binary "$L"
python -B cursors_growth_cycles.py "${args[@]}" blend current "$W/dual/paid4.npz" "$W/branch/rows-proof.json" "$W/dual/paid4.extra" --points "$W/branch/s0.point"
python -B cursors_growth_mutate.py "${args[@]}" blend search "$Y/current" "$Y/fast.so" --points "$W/branch/"{s0,paid3,paid7}.point
python -B cursors_growth_mutate.py "${args[@]}" searchbase deeper "$Y/search" "$Y/fast.so" --points "$W/branch/s627.point" --target 627 --rounds 9 --seed 371
for set in blend:current-626 searchbase:search-627 deeperbase:deeper-627
do
  output=${set#*:}
  python -B cursors_growth_receipt.py "$Y/${set%:*}" "$Y/${output%-*}" "$Y/${output%-*}.extra" "$Y/$output" --binary "$L"
done
python -B cursors_growth_rank.py "$Y/search-627" "$Y/one" "$L"
python -B cursors_growth_target.py "$Y/search" "$W/branch/s627.point" "$W/dual/base.npz" "$Y/fast.so" "$Y/probe.extra" --extent 866387
python -B cursors_growth_cross.py "$Y/deeper" "$W/branch/s627.point" "$W/dual/base.npz" "$Y/cross3.so" "$Y/corners.npz" --extent 876707
python -B cursors_growth_corner.py "$Y/deeper" "$Y/corners.npz" "$W/dual/base.npz" "$Y/deeper-627" "$Y/quartet" "$L"
python -B cursors_branch_search.py "$Y" "$Y/quartet/pairs" "$W/branch/s627.point" replaced --start "$Y/deeper" --near --target 627 --seconds 65
```
