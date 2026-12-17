# Square search on changing d10 witnesses

A pair can exclude every observed replacement without moving the integer
lower bound. We therefore track three different outcomes here. First we
count exact assignments excluded by each proposed pair. Then we replay
selected premises as extra, unpaid claims on the prior 627 proof. Finally
the [branch pipeline](turns_branch.sh) refits the enlarged bank, recomputes
occurrences and looks for replacements. Only a paid receipt or a checked
split proof can advance the record.

## Two ways to index a square

The [earlier experiment](cursors_growth.md) saved a concrete quartet for
each compatible pair of repeated minority classes. We now expand those
quartets back to **multiple pairs of supports**, retaining the twelve
cheapest projections on each side under the historical Deeper LP price.
Take the observed tip quartet t,u,v,w. A left support can contain no site
that distinguishes t from v or u from w. It must include some site that
distinguishes t from u. On the right exchange u and v. These tests are
independent until the two choices are joined. In particular, finding a
cheap left does not require the right support to be present in the same
historical packing. Shared sites still consume capacity twice.

The second index in [turns_growth_index.cpp](turns_growth_index.cpp) uses
unordered tip pairs. Each projection partitions the observed tips by its
tuple of states. Omit one largest class from consideration as the anchor.
For a repeated remaining class C and u outside C, let G(C,u) be the union
of the other repeated classes containing u that occur with C in some
projection. Build H(t,v,u) by uniting G(C,u) over C containing t and v.
The bits common to H(t,v,u) and H(t,u,v) are exactly the possible w for
this orientation with both anchor classes off the largest class. A square
always admits such an orientation because both sides have two incident
classes. Each side picks its own projection. The common tip w ensures
that the selected classes intersect. We support both a scan over site
masks and an inverted posting list of projections containing each site.
The latter stops after the requested number of hits. The archived lengths
for this arm count only returned entries.

## Repricing and replacement

All inputs are exact vectors of site excesses and occurrence counts on
the 1,441 original columns. The 667 site coordinates sum to 252 at score
627, with a base charge of 375. They do not reconstruct trees.

| Discovery panel | Distinct nominations | Coverage after deduplication |
|---|---:|---|
| Six seeds individually, union of six and union of all 17 | 9,034 | 17 of 17 and 41 of 41 next replacements |
| Union of 41 | 10,575 | 41 of 41, nine of the earlier 17 |
| One new point after the triple extension | 1,084 | All 11 of its local panel |
| All 11 | 1,794 | All 11 |
| One replacement after the next refit | 2,912 | Six of its 14 local points |

The first menu has twelve nonempty response masks on the 17. A minimum
cover uses two. All twelve representative claims replayed on native
Larch3. The second menu has eighteen masks on the 41 with a one-row
cover. The third menu needed a single row to reject all 11. The archive
includes these unpaid controls in `tight-proof`, `known-proof` and
`coarse-proof`. They preserve 627. The reversal across the first two
menus is a reason to keep earlier constraints in the accumulated bank.

## Positive slack

For a paid operand, compute the full cycle rank against each near-tight
partner. The required bonus is strictly greater than the **sum** of their
slacks. A rank-two witness with slack one tests information lost by a
binary compatibility flag.

| Parent | Pivots | Candidates including pivots | LP violations | Full rank at least two among emitted hits |
|---|---:|---:|---:|---:|
| Union | 169 | 483,255 | 33,444 | 5,154 |
| Pass 2 | 158 | 466,586 | 37,576 | 6,035 |
| Pass 3 | 153 | 302,293 | 11,515 | 5,103 |

Pivots are paid site-only rows and operands of paid pairs. Triple terms do
not nominate pivots here. The first pass included candidates within 1.10
of binding and tested 81,655,730 pairs. It returned 48,827 rows violated
by the fractional solution or one of the 41 integer points. Among those,
2,155 excluded some integer point despite its positive combined slack.
Seven representative rows cover all 41 through positive slack alone.
Native replay is in `power-proof`. The two later scans used windows 1.12
and 0.66. Pass 2 selected only LP violations. In the other passes we
favored violations on the integer panel, especially with positive slack.
The 12,000-row cap is a shortlist after rank evaluation. The [ranking
study](turns_dual.md) tests smaller budgets.

The Union numerical optimum was 626.239025. Adding triple constraints,
the next square searches and the first paid sweep raised it to
626.363523. The next 12,000 paid proposals raised it to 626.447338.
These are price diagnostics. Attribution of the first change is joint.

## Limit of the square family

After contributors appended wedges, further square claims and 11,503 new
rows from the third paid sweep, the bank reached 1,053,600 rows at
626.456772 numerically. **Eight of the 14 late replacements remain.**
Here we can say exactly what the square family missed.

Consider the 872,934 clean site-only premises in the Deeper prefix, of
width 2–32 and strictly positive integral debit. Of these, 325,829 were
tight for at least one of the late 14. They yielded 19,532 distinct
non-largest repeated classes. The tip-pair index returned 38,638
oriented square witnesses. For each, the inverted lookup scans both sides
with a bit mask of assignments tight on each support. It retains the
first eligible support per assignment on each side, or scans to exhaustion
when none exists. The twelve-offer cap is absent in this test. Each side
of a square needed for an individual assignment occurs in the union, with
the same anchor labels. A positive hit therefore exists exactly when some
orientation has both sides available for that assignment.

All eight survivors had **zero** witnesses. Repeating the older class
intersection test separately on the first residual assignment also found
zero squares on its 301,488 tight supports. The per-assignment enumeration
selected 30 distinct pairs. All 30 replayed as unpaid claims. On the
later 24-point panel these rows exclude indices 18 and 22 only. The other
22 have not been exhaustively checked against all their own tight squares.

The conclusion applies to tight-tight four-cycles within this finite menu.
Longer cycles, higher rank with positive slack, triple relations and new
supports remain open. These pairs alone leave 628 unproved. The [subsequent split proof](turns_branch.md) closes 627 using additional triples. A separate diagnostic including
all supports within one of tight on the historical 17 admitted 606,709
supports. Both the class-pair and tip-pair indices hit the two-million
output budget there. We made no coverage claim from these runs. A useful
next step is to accumulate maximum independent cycle rank by operand
instead of exporting every possible square.

## Reproduction

Run in `docs/atg` with the archived Deeper owner and the successive
branch snapshots. The files with extension `.pool` are shortlist unions.
`.extra` holds one representative per observed nonempty response or a
paid shortlist for the slack experiments. Branch refits remove duplicate
rows. The independent replay commands below use the original 627 owner
plus the selected premises.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
R=$HOME/github/ogi-phylo-results
W=$R/atg-cursors.dIplKHsI
D=$R/atg-turns.jvVVmx1v
Y=$W/growth
A=$W/dual/base.npz
B=$D/branch
L=$W/release/final-install/bin/larch3
P=$W/branch/transfers.points
G=$(mktemp -d)
python -B turns_growth_test.py
for src in cursors_growth_cross cursors_branch turns_growth_picks turns_growth_invert turns_growth_index
do
  g++ -std=c++20 -O3 -march=native -fPIC -shared "$src.cpp" -o "$G/$src.so"
done
U=$G/cursors_growth_cross.so
V=$G/turns_growth_picks.so
I=$G/turns_growth_index.so
J=$G/turns_growth_invert.so
F=$G/cursors_branch.so
K=("$Y/deeper" "$A")
python -B turns_growth.py "${K[@]}" "$P" "$U" "$G/all"
python -B turns_growth.py "${K[@]}" "$B/seeds.points" "$U" "$G/seeds" --indices -1 0 1 2 3 4 5
python -B turns_growth_picks.py "${K[@]}" "$P" "$V" "$G/tight" "$G/"seeds[0-5].npz "$G/seeds-1.npz" "$G/all-1.npz"
for panel in known.points coarse.point broad.points
do
  out=$G/${panel%.*}
  python -B turns_growth.py "${K[@]}" "$B/$panel" "$U" "$out"
  python -B turns_growth_picks.py "${K[@]}" "$B/$panel" "$V" "$out" "$out-1.npz"
done
python -B turns_growth_slack.py "$B/union" "$A" "$B/known.points" "$F" "$G/union"
python -B turns_growth_power.py "$B/union" "$G/union.npz" "$Y/deeper-627" "$L" "$G/power-proof"
python -B turns_growth_slack.py "$B/pass2" "$A" "$B/broad.points" "$F" "$G/second" --window 1.12 --lp-only
python -B turns_growth_slack.py "$B/pass3" "$A" "$B/full2.point" "$F" "$G/third" --window .66
python -B turns_growth.py "${K[@]}" "$B/full2.point" "$I" "$G/full"
python -B turns_growth_picks.py "${K[@]}" "$B/full2.point" "$J" "$G/full" "$G/full-1.npz"
python -B turns_growth.py "${K[@]}" "$B/late.points" "$I" "$G/grand"
python -B turns_growth_picks.py "${K[@]}" "$B/late.points" "$J" "$G/grand" "$G/grand-1.npz"
python -B turns_growth_exact.py "${K[@]}" "$B/late.points" "$J" "$G/grand-1.npz" "$G/grand.exact"
python -B turns_growth.py "${K[@]}" "$B/pass5.points" "$U" "$G/react" --indices 0
verify=(--binary "$L" --source "$Y/deeper-627")
python -B turns_growth_check.py "$G/tight.extra" "$P" "$B/seeds.points" "$B/known.points" --out "$G/tight-proof" "${verify[@]}"
python -B turns_growth_check.py "$G/known.extra" "$B/known.points" "$P" "$B/seeds.points" --out "$G/known-proof" "${verify[@]}"
python -B turns_growth_check.py "$G/coarse.extra" "$B/broad.points" --out "$G/coarse-proof" "${verify[@]}"
python -B turns_growth_check.py "$G/grand.exact" "$B/late.points" "$B/pass5.points" "$B/final.points" --out "$G/exact-proof" "${verify[@]}"
```
