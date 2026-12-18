# Preserving pairs and pricing complementary triples on d1

**Both expanded banks have an exact packing optimum of 10,999.**
The new selector changed 280 triples. Neither bank could have earned
even a fractional increase from repricing its current rows. The
stronger historical global bound remains 11,015 against a tree at 11,870.

## Native menus

[R14](R14-contacts.md) recovered two paid historical triples but dropped
the extra pair sweep. Both triple hits were in the first 688 emissions.
We [fixed the comparison](../../ogi-phylo-results/larch3-r15.yQd8R5mf/contact/design.txt)
before the new refits. This is the same d1 lineage, so recovery here
measures reproducibility on familiar data.

* `refit --rounds 1 --projections --mixed` retains every pair from the
  standard projection sweep in emission order. The remaining places
  take up to 688 of the R14 contact triples. Both ordinary menus stay.
* Adding `--complements` retains the first half of the contact allowance.
  For the rest it considers up to 2,048 contact candidates. It rebuilds
  the named panels and their exact debits before comparing scores.
  Each step maximizes the lowest accumulated **signed** deficit of the
  selected triples over the checked prices. Ties use the sum over prices,
  then the original contact order. This greedy policy uses equal weights.
  The final joint packing can choose any valid weights.

The price panel begins with the opening full dual rounded to units of
\(10^{-11}\). Repair occurrence-only rows first, then rows with site
coefficients. The algorithm rechecks every signed inequality. Seven
deterministic sweeps independently restart from that repaired vector.
A site giving up price must transfer it to a site sharing each binding
row. The search tries up to four destinations from a short nearly tight
row. Every affected row limits the transfer, and a site participates at
most once per sweep. Shifts smaller than about 1/4,096 are skipped.
Keep distinct vectors only after checking all old inequalities and
exact equality of total site prices. Occurrence prices stay fixed.
These are covers of one partition. They grant no credit in a tree proof.

An unavailable second cover or a local ranking limit leaves the direct
prefix available. Local exhaustion during the contact sweep preserves
the original mixed-width projection menu. Failed work is charged.
A constrained test checks the latter path against the original generator
down to the named tips. Both production pilots completed the contact
sweep. The low-budget fallback was hardened after the pilots.

## Matched full fits

Both commands started with the [same R12 parent](../../ogi-phylo-results/larch3-r12.SDetaCcP/portfolio/trials/d1/retained/portfolios/run/).
The opening mass, prices and charged first fit matched each other and
the R14 control. Each received 200 billion producer units, 120 billion
checker units, 4 GiB and 1,800 seconds. Neither used partial pricing or
incremental basis reuse. The R13 checker independently replayed both
published proofs with only source and proof available.

| [Measurement](../../ogi-phylo-results/larch3-r15.yQd8R5mf/contact/results.tsv) | Direct mixed | Complements |
|---|---:|---:|
| Extra pair / triple offers | 1,360 / 688 | 1,360 / 688 |
| Doubled triple offers | 98 | 59 |
| Rows admitted / paid | 2,611 / 0 | 2,611 / 0 |
| Generation work, billions | 2.691 | 2.872 |
| Feedback pivots | 7,093 | 6,907 |
| Feedback pricing work, billions | 56.915 | 54.784 |
| Producer work, billions | 70.229 | 68.279 |
| Verification work | 360,642,125 | 360,642,125 |
| Lower bound | 10,999 | 10,999 |

The [selector](../../ogi-phylo-results/larch3-r15.yQd8R5mf/contact/menus.tsv)
used 154 repairs and 3,933 transfers across eight retained covers with
a common charge of 10,999.00000000254. Of the 344 reranked places, 280
went to proposals outside the direct prefix. The measured reduction
in pricing effort is one paired observation.

The [direct](../../ogi-phylo-results/larch3-r15.yQd8R5mf/contact/mixed/support.tsv)
and [complementary](../../ogi-phylo-results/larch3-r15.yQd8R5mf/contact/complements/support.tsv)
menus each recovered two historical pairs and both historical triples
exactly. Among the 143 historical triples, all three sites appeared
somewhere in new triples for 28 direct targets and 16 complementary
targets. At least one edge appeared for 11 and 6 respectively. The
shared first half retained both exact hits, so their recovery does
not establish an advantage for the new ranking.

The [cross-pricing check](../../ogi-phylo-results/larch3-r15.yQd8R5mf/contact/cross.tsv)
found 138 of the 1,008 direct triples and 152 of the 1,008 complementary
triples violated both the opening prices and the other arm's updated
prices. Each arm's own updated prices covered all its triples to a
\(10^{-7}\) tolerance. Neither cross-pricing count measures proof gain.

## Independent finite-bank arithmetic

The [archived witnesses](../../ogi-phylo-results/larch3-r15.yQd8R5mf/contact/exact/)
provide exact prices for the opening bank and each terminal bank.
Their construction proposed tight rows from the numerical dual,
eliminated sparse integer equations, assigned a decimal grid to
free variables and back-substituted with a growing common denominator.
Construction is offline. The standalone C++ audit reads the resulting
integers with a checked capacity of 144 decimal digits. It verifies
every nonnegative coordinate and all 24,821 opening or 27,432 final
inequalities. Negative occurrence terms move to the opposite side.
Each cover has objective exactly equal to the replayed signed packing
charge 21,998/2. The [direct](../../ogi-phylo-results/larch3-r15.yQd8R5mf/contact/mixed/exact.tsv)
and [complementary](../../ogi-phylo-results/larch3-r15.yQd8R5mf/contact/complements/exact.tsv)
checks therefore bracket both finite optima with equality by weak
duality. This claim concerns the inequalities in the recorded histories.
Only the independent certificate checks establish global bounds on trees.
The verifier also rejected a witness with a changed opening coordinate.

A useful next test would take the common surviving prices of several
menus after fitting, and search for rows that cut those prices while
preserving coverage of earlier ones. The eight sampled prices shared
one occurrence vector. A new search should diversify occurrence prices
too and measure each batch against a withheld near-optimal cover.
These two exact optima give no result for the union of the banks.

## Reproduction

The driver reruns generation and independently replays the proofs. It
also evaluates each frame with fixed-denominator repair. Supply the
archived exact witnesses as the final argument to check equality on the
recorded menus. No witness enters generation.

~~~bash
A=$HOME/github/ogi-phylo-results
E=$A/larch3-r15.yQd8R5mf
D=$(mktemp -d)
publication/benchmark-r15-contacts.sh "$E/pilot/larch3" \
    "$A/larch3-r12.SDetaCcP" "$A/larch3-r13.0nYf7N7K" "$A/larch3-r14.Gf6cTdtK" \
    "$D/run" "$E/contact/exact"
~~~
