# R21 · Finding the long projections on d10

The [historical study](R21-history.md) identified two problems with
the R20 price search. Many sites in its long operands had no room
to improve on their own singleton floors. Its typical projected words
also stayed close together, missing much of the cost of connecting
more widely separated components.

The following are development comparisons on the same 629 tree,
with the R20 installed binary checking each saved proof in isolation.
The [ledger](R21-pricing.tsv) distinguishes the last fitted payment,
the last durable bank and the certificate. The [public pair](R21.md)
is the test from the original founder. Work figures below are per
continuation and exclude the price of reaching its input.

## Change the menu

Each row here starts at [R20 pass 96](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/public/cold/d10/solution/step-10/).
Each requested 16 passes with 48 billion work units. The short
schedules have no interior branch probe. See the [separate probe
control](R21-paths.md) for the effect on longer runs.

| Menu | Last fit | Issued | Work, billions | Exact probes | Pair tests |
|---|---:|---:|---:|---:|---:|
| R20 | 621.724235 | 622 | 23.719 | 18,542 | 1,766,400 |
| Wider, informative | 621.508225 | 622 | 28.431 | 45,012 | 5,895,168 |
| Also rank by debit and separated words | 623.155862 | 624 | 41.385 | 59,982 | 5,214,370 |

* Wide editing can now take 128 parents and up to 2,304 offers
  before selecting 192 edits and 192 interactions. The local work
  lease still caps a sweep. Every paid single, pair or triple operand,
  including those used through cuts, can compete for the parent list.
* For a column with only singleton exceptions, a refinement can add
  at most its own site floor in distinct words. Omit these coordinates
  from the mutation core and regrow from the cheapest informative
  representatives. A retained coordinate still pays its own price.
  The original operand remains intact. Every new row has to establish
  its full debit independently.
* Rank paid operands and edits by proved excess. The score for a
  separating pair also credits its cycle rank after both individual
  slacks. For up to 128 labels on each side, two machine words per
  left vertex deduplicate its right neighbors. Contract the first
  edge and join the rest into a forest of right labels. Every edge
  whose ends are already connected contributes one independent cycle.
  Larger alphabets retain the previous hash and forest procedure.
* The [chart-first comparison](R21-attachment.md) shows why the time
  spent establishing fresh projections matters. Rebuilding the same
  small attachment chart before attempting enumeration saves work.
  Neither nomination nor ranking can establish a certificate.

## Look beyond unit edges

The unit graph joins projected words at Hamming distance one. For
each proposed insertion, the old words split by allele. The new
versions of an old word form a clique. At distance threshold *d*,
all old edges shorter than *d* survive after contracting those
cliques. An edge exactly *d* long survives if its endpoints share
an allele. No longer edge can appear. This gives the component count
for each proposed insertion from masks computed once on its core.

The [generator](../src/topology_certify_growth.cpp) tries thresholds
one through five on up to 128 original words. It can stop after the
first connected threshold. The new count at the next threshold must
be one. The distance term is advisory. For example, two squares
separated by two changes can move a third change apart while both
the number of words and the unit graph stay unchanged. A
[regression](../tests/topology_certify/production_growth.cpp)
checks this example with actual repeated columns.

## Use the stages together

A unit sweep from [pass 64](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/public/cold/d10/solution/step-9/)
reached **623.515360** at pass 96 and issued 624. With compact
parity and final checkpoint trimming the same trial saved 306 rows
in place of 49,518 and kept the identical proof. Keep the first
whole pool for the next search to revisit. Subsequent
[compact saves](R21-continuation.md) carry the fitted payment and
basis, checked dependencies and active rows.

The following trials all start on that full pass-96 pool.

| Continuation | Passes | Last fit | Issued | Work, billions |
|---|---:|---:|---:|---:|
| Unit, longer control | 64 | 625.075941 | 626 | 83.217 |
| Reprice dormant partners in rotating batches | 32 | 624.538095 | 625 | 48.535 |
| Increase the reward for disconnection at distance one | 32 | 624.856418 | 625 | 39.775 |
| Score several distances | 32 | **625.816086** | **626** | **38.577** |

The dormant variant let older, near-tight supports compete for the
last third of the original panel after testing them against current
pivots. It ran 11,429,877 pair tests. The distance trial used
4,001,408. These comparisons change the candidates as well as their
ordering. Repricing a small rotating sample cannot reproduce the
historical exhaustive sweeps. The dormant variant stays in the archive.

From the distance trial, a further 32 passes using metric-first
pricing reached **626.535492** and independently proved **627** for
25.977 billion units. Every component in a disconnected unit graph
has a boundary. One boundary word per component is a feasible contact
cover. When the metric already pays that many hidden words, skip the
minimum-cover calculation for this offer. The checker continues to
rebuild its own bounds from the named observations.

## Reach 628 without a split

The two single-policy controls trimmed after each stage. The first
used unit contacts throughout and the second used several distances.
At pass 224 the fits were 625.428265 and 625.525477. At pass 288 they
were 625.909093 and 625.778839. Both certified 626. Starting with
the whole unit pool and changing the menu improved the fit sooner.
Trimming also changes future candidate selection, so this comparison
measures the policies in combination.

The following chain starts at public pass 64. Each call consumed the
previous call's exact bank and prior proof. Cumulative work starts
at zero there. Adding the first 121.447 billion units on the R20
path gives a projected total of **349.524 billion** through pass 320.
The [founder test](R21.md) measures the integrated controller separately.

| Pass | Ledger arm | Rows saved | Last fit | Payment in proof | Verified lower | Cumulative work, billions |
|---:|---|---:|---:|---:|---:|---:|
| 96 | pairfast-first-32 | 49,518 | 623.51536027 | 623.03235252 | 624 | 39.022 |
| 128 | distance-second-32 | 273 | 625.81608623 | 625.06100644 | 626 | 77.600 |
| 192 | metric-full12 | 444 | 626.76150704 | 626.00998694 | 627 | 127.945 |
| 256 | metric-full13 | 413 | 626.96034634 | 626.00998694 | 627 | 177.852 |
| 320 | metric-full14 | 686 | **627.00823946** | **627.00003362** | **628** | 228.077 |

The search retains the first checked proof of an integer improvement.
The later pass-256 fit kept the entire pass-192 proof. In the last
stage the [direct packing](../../ogi-phylo-results/larch3-r21.e5SIe8JE/pricing/metric-full14/run/proof.txt)
paid **31,350,001,681 / 50,000,000**, exceeding 627 by 1,681 units of
that denominator. The sum includes 27 directly paid pairs and 25 directly
paid triples. Zero-payment dependencies are excluded from those counts.
The [R20 verifier](../../ogi-phylo-results/larch3-r21.e5SIe8JE/pricing/metric-full14/replayed.json)
accepted that version 5 proof and the 629 literal tree in isolation.

Three strong split trials allowed 240 billion work units each with
revalidation, cumulative trials, a compact branch bank and branch
scale 16. Each inherited a verified 627. All finished at 627.

| Input bank | Nodes visited | Leaves | Pivots | Survivors | Added pairs / triples | Work, billions |
|---|---:|---:|---:|---:|---:|---:|
| Distance 192 | 16,368 | 2,671 | 315,201 | 0 | 0 / 0 | 36.449 |
| Metric 192 | 4,659 | 695 | 240,363 | 6 | 857 / 12 | 28.820 |
| Metric 256 | 166 | 19 | 6,145 | 6 | 296 / 0 | 7.386 |

The distance trial hit its limit. Exhausting a local search allowance
provides no infeasibility evidence. The metric trials found integer
assignments for the current inequalities. The next 64 pricing passes
after the metric-192 split reached 626.94035431 at pass 262. Continuing
straight to pass 256 had already reached 626.96034634 for less work.
With a shorter first metric batch, passes 224 and 288 reached 626.811451
and 626.879414. These outcomes motivated giving a rising fit more time.

## Audit the trials

The [pricing audit](benchmark-r21-pricing.py) checks the source, prior,
binary and bank hashes from the [development archive](../../ogi-phylo-results/larch3-r21.e5SIe8JE/pricing/).
It also compares the result with a separate verification of just the
source and proof. Of the 31 continuations, 28 used the
[pricing driver](benchmark-r20-d10.sh) and three used the
[split driver](../../ogi-phylo-results/larch3-r21.e5SIe8JE/pricing/close.sh).
The exploratory `warm10-warm-16` first used its own checker and was
rechecked on R20. The other launches used R20 for their separate replay.
The comparison uses the R20 replay in each case.

~~~bash
archive=../ogi-phylo-results/larch3-r21.e5SIe8JE
python3 publication/benchmark-r21-pricing.py "$archive" | cmp - publication/R21-pricing.tsv
~~~

The ledger distinguishes a call's last fit, the last complete checkpoint
and the issued lower. The limited `biasfast-main-64` reached 624.75908337
after 51 passes but saved only through pass 144 at 624.69894046.
The split trials have zero requested pilot passes and can still advance
the checkpoint through refits. Direct payment fields are blank for
version 6 proofs. Wall times include periods of heavy shared load.
