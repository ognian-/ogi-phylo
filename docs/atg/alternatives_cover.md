# Terminal attachments and smaller projections on d10

An old 28-site projection became strong enough to exclude all 16 of the
starting integer assignments. Changing one debit on the original bank
raised its fractional price from 624.08771544 to 624.15421571. All proof
replays in this experiment leave the **global lower bound at 625** with
a tree at 629. The subsequent replacements explain why covering the
first panel alone gives an optimistic picture.

## Which terminal can be used?

Project all tips and the reference onto a set of sites. Let $n$ be
the number of different words, and $m$ the number of components of
the graph connecting words at Hamming distance one. An edge of a tree
can be subdivided into unit substitutions. Identical words can then be
identified, cycles removed, and each observed component spanned by
its own unit edges. A tree with $h$ further distinct words costs
$n-1+h$. Thus a projection with previous debit $b$ above the
singleton floors $s$ should be probed for an upgrade if it could
exclude $K=b+s-(n-1)$ hidden words.

The attachment chart contracts observed components and works on subsets
of at most eight components. For a singleton the cost is zero. For two
components it is their minimum distance minus one. For each larger
subset take the minimum over two possible shapes.

1. An observed component is an articulation. Split the tree there. Add
   the two chart values for subsets meeting exactly at that component.
   The two pieces can use different words of the shared component.
2. Every observed component is a leaf. Enumerate one attachment word per
   component. For $r$ selected words, let $L$ be the sum of their
   singleton floors. For each quartet count the informative sites with
   each of the three preferred splits. At most the largest split group
   can be satisfied together. Let $E$ be the maximum, over quartets,
   of the sum of counts minus their maximum. Use the hidden count
   $\max(1,L+E-r+1)$. A site incompatible with a quartet cannot be
   convex on the complete tree, even when other tips carry more states.
   We take one largest quartet penalty to avoid sharing the same debit
   across several quartets.

These cases exhaust the contracted trees. In the second case the same
concrete words have to support all the local distances simultaneously.
When seeking fewer than $B$ hidden words, each such distance is at most
$B$. This prunes the search before evaluating any quartet. A local
enumeration cap returns the weak bound one for the unfinished leaf
case. The chart saturates at $K+1$. The default 30,000 visits count
individual word trials per projection. Pair0 limited joint attachments
to six components. Wide allowed eight. Larger subsets are still split
at articulations. The helper is an advisory C++ experiment. Only
successful native weighted replay receives credit.

## What changed on a frozen bank?

Both scans use the current debit in the round snapshot, never the older
value paired with the support in JSON. They filter to $4\le m\le8$,
$K\le10$ and slack below 0.99999 at the LP point or any panel point.
They then ask the existing packed network solver to check each referral
with a budget of 300 million units. The scan clock runs after input loading,
including pricing and packed checks on a shared machine.

| Parent | Unit projections | Charts | Referrals | Packed upgrades | Packed work | Seconds |
|---|---:|---:|---:|---:|---:|---:|
| pair0 | 476,778 | 109,505 | 22 | 10 | 254,623,569 | 32.15 |
| wide | 667,022 | 158,689 | 232 | 8 | 482,793,621 | 34.74 |

On pair0, zero-based full row 123132 has 72 words and seven components.
Contact cover and metric both give five extra words. The prior disconnected
cover flag is zero. Attachment pricing nominated six. Native network
pricing returned 77 in 61,727,735 units. With singleton floor 35 this
raises the debit from 41 to 42. Every starting point paid 41 and the LP
paid 41.27611736. The other nine upgrades hit only the LP in that panel.

| Full bank | Rows | LP | Starting points excluded | Verified global |
|---|---:|---:|---:|---:|
| pair0 | 599,916 | 624.08771544 | 0/16 | 625 |
| isolated, lift 123132 | 599,916 | 624.15421571 | 16/16 | 625 |
| ten, all lifts | 599,916 | 624.16834528 | 16/16 | 625 |
| wide | 790,160 | 624.26190121 | 0/4 | 625 |
| carries, lift 8 and add 152 | 790,312 | 624.26190121 | 3/4 | 625 |

The last comparison uses the later four live points. None of the ten early
lifts excludes any of them. The 215 wide referrals which could hit a live
point all have eight components and hidden budget nine or ten. The
packed helper confirmed none of those at full width. Its eight successful
upgrades affected only fractional prices.

## Finding a descendant that replays

Delete one site and rebuild the components, metric and chart. Price the
child against the minimum actual load across the panel. Keep it as a
parent only if it can still exclude an assignment. The question is
whether a smaller projection preserves a violation and also reduces
the hidden budget enough to complete exact checking.

* Two exhaustive deletion levels among qualifying parents inspected
  43,299 supports including the 215 roots. Depth two produced 64
  candidates at budget five and 270 at six. The first 100 cheap
  candidates in lexicographic order yielded 20 native upgrades
  (446,593,158 packed work), all missing the same fourth assignment.
* Grouping parents by the **set of assignments excluded** before
  truncation retained diversity. Keep up to 32 per signature in order
  of increasing hidden budget, width and site IDs. Ask for the first
  four per signature within budget six and at most 100 per depth.
  Through depth 14, 30,715 screened supports yielded 5,712 candidates.
  Of 144 probes, 133 upgrades replayed (1,651,089,437 packed work).
  At depth four, 13 upgrades already excluded three of four.
  These experiments vary depth and probe budget. They do not isolate
  the causal contribution of grouping.

| Replayed family | live | net | nfocus | pjoint |
|---|---:|---:|---:|---:|
| Two levels | 1/4 | 1/64 | 0/64 | 0/64 |
| Grouped through depth 14 | 3/4 | 20/64 | 11/64 | 0/64 |

Panel columns measure coverage by the stated offers alone. The panels
are related and the runs exploratory. The combined wide refit gave
84, 84, 0 and 112 negative slacks by assignment, with no change in
fractional optimum. Replacements can avoid an entire family even when
many individual violations appear.

One unresolved wide row, 449519, illustrates the next opportunity. It
has 94 words, eight components and hidden budget nine. Increasing its
debit from 63 to 64 would exclude 15 pjoint assignments. The advisory
chart nominated it. The native solver returned only the earlier 102
absolute score, and the verifier rejected a direct request for 103.
On the pjoint panel, 5,607 supports including the roots yielded 256
chart candidates but none below hidden budget eight. **No credit** for
this row. A useful next experiment is a separately reviewed, metered
chart fallback for weighted proof replay when the packed search cannot
finish, with this specific case and an independent exact check first.

## Cross-checks

[Independent reference](alternatives_cover_reference.py) reconstructs row
449519 from the source with SciPy connected components. Their sizes
are 87 and seven singletons. It tests all 11,169 concrete attachment
choices over subsets with two or more components, without pruning,
quartet charges or word packing. The leaf-only bound is just
$\max(L-r+1,\mathrm{diameter}-1)$. At the full set the best split
costs ten hidden words, as does the leaf-only case. This gives
$94-1+10=103$, or 64 above the singleton floor 39. This independent
calculation strengthens the case for extending replay. The current
verifier failure still stands.

[Exhaustive tests](alternatives_cover_test.py) check every nonempty
terminal subset of two full 16-word Hamming spaces, binary width four
and DNA width two. Exact additional counts are computed by adding each
possible missing word until connected. Among the 8,982 and 912 cases
with three through eight components the chart never overcharged at
budgets 0, 1, 3 or 10, including a separate single-visit fallback test.
It matched the truncated optimum for all 9,452 panels with three or four
components when uncapped. At budget ten it missed the exact value on
16 larger binary panels.

The four emitted menus give 170 distinct weighted claims. Appending all
as additional unused rows to an earlier d10 receipt makes native replay
validate every claim independent of the refit support. Verification
accepted all 170 (2,830,054,987 units, peak 17,723,043 bytes). Increasing
the first debit by one and requesting the unresolved row separately
both failed with code 6 and the weighted projection replay diagnostic.
Evidence lives under `atg-alternatives.IorJGfXi/cover`. The three
refit proof directories are `isolated-625`, `ten-625` and `carries-625`.
See `audit/replays.log` for the combined positive and negative tests,
`pair0survey.log`, `widesurvey.log`, `repro/down2.log`, `recheck.log` and
`live.log` for generation, and `reference.log` and `repro/test.log`
for independent checks.

## Reproduction

Run in Bash from the repository root with the archived results tree.
The historical `atg-active.yHXtlBEJ/parity/retest-follow/network`
helper supplies packed estimates and the preserve release performs
the final independent replay. All panel IDs and site IDs in the
research scripts are zero-based. The published recipes use native IDs.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
R=$(realpath ../ogi-phylo-results)
T=$R/atg-preserve.NpNf9xFy
A=$R/atg-alternatives.IorJGfXi
B=$T/release/install/bin/larch3
C=$(mktemp -d)
D=docs/atg
g++ -std=c++20 -O3 -march=native -fPIC -shared "$D/alternatives_cover.cpp" -o "$C/chart.so"
g++ -std=c++20 -O3 -march=native -fPIC -shared "$D/preserve_growth_metric.cpp" -o "$C/prices.so"
python -B "$D/alternatives_cover_test.py" "$C/chart.so"
python -B "$D/alternatives_cover_reference.py" "$R" "$A/branch/pjoint.points"
python -B "$D/alternatives_cover.py" "$C" "$R" "$T/growth" pair0 "$A/branch/pair0.points"
python -B "$D/alternatives_cover.py" "$C" "$R" "$A/growth" wide "$A/dual/live.points" --arity 8
python -B "$D/alternatives_cover_reduce.py" "$C" "$R" "$A/growth" wide "$A/dual/live.points"
python -B "$D/alternatives_cover_reduce.py" "$C" "$R" "$A/growth" wide "$A/dual/live.points" \
    --depth 14 --beam 32 --prefix recheck
python -B "$D/alternatives_cover_reduce.py" "$C" "$R" "$A/growth" wide "$A/branch/pjoint.points" \
    --depth 14 --beam 64 --prefix live
python -B "$D/alternatives_cover_replay.py" "$C" "$T/growth/pair-625" "$B" \
    --menus "$C"/{pair0-network,wide-network,down2,recheck}-offers.json \
    --points "$A"/{branch/pair0,dual/live,branch/net,branch/nfocus,branch/pjoint}.points \
    --challenger "$A/branch/pjoint.points"
python -B "$D/alternatives_growth_merge.py" "$C" "$R" "$B" pair0 isolated \
    "$A/branch/pair0.points" --menus "$C/pair0-portal-offers.json" --publish
python -B "$D/alternatives_growth_merge.py" "$C" "$R" "$B" pair0 ten \
    "$A/branch/pair0.points" --menus "$C/pair0-network-offers.json" --publish
ln -s "$A"/growth/wide{,-round}.{json,npz} "$C/"
python -B "$D/alternatives_growth_merge.py" "$C" "$R" "$B" wide carries \
    "$A/dual/live.points" --menus "$C"/{wide-network,down2,recheck}-offers.json --publish
```
