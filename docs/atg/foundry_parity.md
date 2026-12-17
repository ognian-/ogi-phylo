# d10 · regrowing priced projections and rounding the remaining gap

**The verified global lower bound increases from 621 to 622.** The verified
tree still costs 629 with UA 0, leaving seven steps open. Three v5 receipts
exclude a global score of 621. They share inputs and some generated rows.
Their discovery used Python and numerical LPs. The ordinary Larch3
verifier checks each published receipt from the original source alone.

All paths below are in
[the d10 archive](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/parity/).
The SHA-256 of each `source.pb` is
`9d13e98730fb8ccc2763c34cddcee58e597ebbf23c1fe27d0d35c3a167110aee`.

| Receipt | Exact total charge before final ceiling | Primitives | Rounded rows | Replay work | Peak bytes |
|---|---:|---:|---:|---:|---:|
| [grow-622](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/parity/grow-622/verify.log) | 1552567611261 / 2500000000 | 151 | 2 | 1663570876 | 16941221 |
| [plus-622](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/parity/plus-622/verify.log) | 6210048313427 / 10000000000 | 230 | 5 | 1682652085 | 17108601 |
| [join-622](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/parity/join-622/verify.log) | 6217262259583 / 10000000000 | 190 | 6 | 1675133943 | 17012449 |

The [replay manifest](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/parity/SHA256SUMS)
includes the proof SHA-256 values. In table order they are
`e2c07987f09d1d72fa80066a04fd97af53eae7f93db5b940b6d42ec7a30e5ca0`,
`a4fadebb464c5d61c8f3ec21b6df1a030aa0189980069da6bda5b85c6a56dcf8` and
`7c0512ffba04d743dc564102658aade6a658dfe73421922558b543a2eb1ebe1c`.
Work and bytes cover proof replay only. LP values below describe exploratory
banks. Only the exact checks count toward the global record.

## Fixed start and score-621 challenge

The [earlier exchange endpoint](active_parity.md) `retest-follow/allfull`
has 155,308 rows, a constant base 375, 667 site excess columns and 774
occurrence columns. The LP total was 620.67023154. At target 621 the
remaining numerical slack of about 0.32977 bounds the use of nonzero reduced
cost columns and slack on positively priced rows. On 3,245 loaded rows,
the adjacent integer box, a wider box fixing zero coordinates and a
price-restricted search had respectively 57, 132 and 370 free coordinates.
All three returned solver status 2 in `floor.log`. The latter two restricted
occurrences to at most one. These restricted probes carry no proof credit.
The receipts above settle the 621 question even outside the search boxes.

## Grow from fragments of paid rows

[The driver](foundry_parity.py) cycles through four seed populations.
The first starts at each informative physical column. The others take a
uniform subset of each paid projection, retaining respectively 50%, 75%
and 90% of its sites rounded down with a minimum of one. At each extension
price every unused cheapest informative representative of a canonical
character pattern. The provisional debit is the number of distinct
projected words minus one, plus the required missing contact cover,
less the sum of singleton floors. Keep all novel supports violating the
current assignment by more than 1e-6. To extend each seed, add independent
uniform noise up to 0.30, 0.25, 0.50 or 1.05 respectively to the violation
and take the maximum. Continue to width 32 even across unprofitable prefixes.

Another pass substitutes the cheapest occurrence of each identical character
partition, rejecting repeated site IDs within a candidate. This changes
which site pays a projection without changing the observation geometry.
The starting prices tied across all equivalent copies. After fragment
regrowth, the third and eighth sweeps proposed 1,125 and 1,056 violating
alias rows before deduplication. No singleton restart added rows. These
are joint trajectories, so the marginal effect of aliasing remains open.

| Completed sweeps | Rows | LP total |
|---:|---:|---:|
| 2 | 160019 | 620.831299 |
| 4 | 173405 | 620.953300 |
| 6 | 179851 | 621.027045 |
| 12 | 194684 | 621.169395 |
| 14 | 198563 | 621.219211 |

After each expansion, refit from the paid rows and restore up to 256
violated omitted rows per iteration until the full scan passes its numerical
tolerance. The sixth sweep first crossed 621. Repacking the positive
support and its dependencies gave `grow-622` including 126 added weighted
projections. A fresh six-sweep rerun reproduced its proof byte for byte.

## A separate way to cross 621

Reintroducing 21,761 missing supports from six historical native banks
(`bench/{1024,full}` and `connect/{finish,direct,sampled,first}`) reached
620.823522. A complementary search took up to 1,100 distinct canonical
supports per round with slack below 0.06, including unpaid rows. Sixteen
rounds of one-site edits and bounded network checks contributed 421 more
supports after overlap, reaching 620.877079. Adding only the first four
regrowth sweeps contributed 18,095 more, reaching 620.994711 on 195,585
rows. This leaves an informative arithmetic test just below the next integer.

[Parity separation](foundry_parity_round.py) keeps the 55,771 primitive rows
with slack below 0.501. At positive LP coordinates above 1e-8, eliminate
row vectors over GF(2), carrying the right side as an extra bit. An odd
right side with even coefficients on those columns gives a candidate.
Ten row orderings, starting with highest dual mass and then perturbed
slack and price, retain up to 250 distinct candidates with total slack
below one. The restriction to positive columns only helps search. For
each candidate sum the **full signed rows**, divide by two and round
each coefficient and the right side upward. Nonnegative integer
coordinates make this valid even for negative coefficients. All 250
offered cuts violated the current LP assignment by about 0.447 to 0.500.
Four new cuts received positive mass, joining one older cut. The refit
reached 621.004832 and produced `plus-622`, including 206 added weighted
projections. The `check` stage verifies the same integer assignment against
all 195,585 inequalities, the strengthened inherited cuts, all 250 new cuts
and the 235 rows used for publication.

## How long does a compatible score-622 assignment survive?

A `POINTS2` vector supplies **one common assignment** of all 1,441
coordinates. The exact checks include 189 signed bridges, 373 incidence
rows and 3,365 inherited cuts, of which 1,633 right sides strengthen when
recomputed. A feasible vector bounds the integer optimum of the stated
relaxation from above. It does not construct an ancestral labeling or tree.

| Pool | Rows | LP total | Exact challenge outcome |
|---|---:|---:|---|
| Merged | 195585 | 620.994711 | `merge-622.point` survives here and after parity |
| Add remaining sweeps through 12 | 216864 | 621.171519 | 231 violations of that point, new score 623 |
| Challenged regrowth, step 8 | 226049 | 621.25156 | Fresh 622 |
| Step 11 | 229071 | 621.26181 | Step 8 misses 88, fresh 622 |
| Include remaining sweeps through 14 | 232950 | 621.27094 | `rescue-11-622.point` survives |
| Add paid one-site edits | 233611 | 621.32304 | Two unit deficits for that point |

The merged vector has site excess 247 and only occurrence (2,4) positive,
with value one in zero-based block and rank order. Later vectors use
(2,25). Regrowth mixed the current integer and fractional prices, perturbed
some rounds and drew extra tight seeds. Finally 585,681 paid-support
edits yielded two violations of the last integer vector and 660 of the LP,
661 unique. Five adjacent-box repairs failed the exact scan, with the last
two hitting the solver time limit.

A [fixed-cost repair](foundry_parity_repair.py) resolved this apparent
obstruction. Restrict changes to the LP floor/ceiling box and substitute
the lower endpoint into every row. Use the negative part of the free
coefficients to bound each row's worst slack. Remove rows always satisfied,
then deduplicate the remaining coefficient vectors **with** their residual
right sides. The 53 free coordinates had only 8,733 distinct nontrivial
inequalities. Fix the total at 622 and minimize squared distance to the prior
point, linear in the residual binary variables. The [replacement](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/parity/cross-622.point)
changes eight site entries, keeps the occurrence and passes all 233,611
original and strengthened checks. The repair rerun gave the identical vector.

## Native discoveries outside the offline search

The [cross-check](foundry_parity_native.py) matches the source, seed proof,
column count and occurrence order before union. Each arm first evaluates the
five saved vectors in integer arithmetic against its **entire** bank. The
cumulative LP refits import fresh unit P5 and P6 supports, retaining the
strongest available debit per represented support. The vectors in order are
the merged 622, step 0 score 623, step 8 score 622, step 11 score 622 and
the last repaired 622.

| Native arm | Native rows | Violations on five points | Added supports | Cumulative LP |
|---|---:|---|---:|---:|
| direct | 71445 | 0, 0, 0, 0, 0 | 454 | 621.323042 |
| regrow | 75583 | 0, 0, 0, 0, 0 | 4389 | 621.451533 |
| probe | 73235 | 17, 16, 16, 5, 16 | 2174 | 621.584459 |

Every observed violation here is one unit. Regrowth thus improved the
fractional fit without excluding any archived vector. The probe both
improved the fit and excluded all five. A [new score 623 vector](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/parity/native-623.point)
passes all three native arms and all 240,628 combined rows including the
strengthened inherited cuts, with occurrence (2,25) equal to one. The
fixed-622 residual search had 58 free coordinates and 11,270 inequalities.
It timed out at 60 seconds with no solution. The combined relaxation's
integer optimum remains either 622 or 623.

## Connectivity and paid-pair continuations

The [advisory screen](foundry_parity_contact.cpp) starts from components
of the observed unit Hamming graph. A missing vertex touching multiple
components must sit between two terminals at distance two. A contact mask
can participate in a minimum cover of size k only if the residual masks
cover the rest with k − 1 vertices. Among these admissible masks,
overestimate connectivity. A pair of singleton contacts can meet across
terminal distance at most three. A singleton and a known multi-component
contact need distance at most two from the terminal to the contact. Two
known contacts must be adjacent or share a component. A disconnected
overestimate nominates a support for the packed solver. The screen itself
carries no proof credit.

On step 0, 57 of 103,697 supports with slack below 1.1 were nominated.
The packed solver raised 54 by one and the LP reached 621.192218. On
the combined bank, 140 of 124,902 qualified and 126 rose by one, reaching
621.607241. In this second screen twelve probes hit their work limit,
including one with a
completed lower increment. Partial searches contribute only completed
levels. A separate diagnostic repeated a single coordinate in virtual
copies of supports of width below 32. None of the 1,973,468 trials
violated the step 0 fractional point.

A [nine-sweep continuation](foundry_parity_follow.py) on the combined
bank chose overlapping pairs of paid supports and cycled through their
intersection, a two-thirds sample of the first and the intersection plus
a sample from the symmetric difference. Regrowing these seeds reached
621.703188 on 251,491 rows. The [last refit](foundry_parity_finish.py)
takes the maximum with the connectivity improvements and recomputes
inherited and new rounded rows.

This join reached 621.704848. The previous score-623 point failed 113
inequalities. From 90,597 eligible primitives, another 250 parity proposals
gave four positively priced cuts and raised the LP to 621.726226. The
ordinary verifier accepted the resulting `join-622` receipt. The larger
fractional margin gives the same global integer bound.

A fresh [623 challenge](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/parity/join-623.point)
passes all 251,741 inequalities and the 196-row publication. Its sole
positive occurrence is now (2,4). The first adjacent solve missed eight
inequalities. Restoring those rows produced the passing vector. At fixed
cost 622, the pre-parity floor/ceiling box had 54 free coordinates with
9,407 distinct residual rows and returned status 2. A wider post-parity
probe used 361 price-restricted coordinates and 5,031 loaded rows.
It reached its 45-second time limit without an assignment.
The current score challenge stays between 622 and 623 on this finite
relaxation. The tree search gap remains seven.

For further separation, prioritize searches that attack the new vector
together with the step 11 vector and its eight-site repair. Native probe
is a useful control because it eliminated each historical challenge.
The LP gain and exact exclusions should remain separate measurements.
A paid pair intersection followed by connector completion is a concrete
next comparison against sampling a fragment from one paid projection.

## Reproduction

Run from the repository root with the archived result directories available.
Replaying the published proofs needs only the indicated Larch3 binary and
the three output folders. For a fresh numerical search the old
`parity/retest-follow` directory supplies `step1.bank`, `step1.npy`, the
`allfull` snapshot, `contacts.so` and `network`. See the [earlier build
commands](active_parity.md#reproduction) for those helpers.

~~~sh
R=$(realpath ../ogi-phylo-results)
K=$R/atg-foundry.uqqJNBeF/parity
L=$R/atg-active.yHXtlBEJ/release/install/bin/larch3
(cd "$K" && sha256sum --quiet -c SHA256SUMS)
for name in grow-622 plus-622 join-622; do
  (cd "$K/$name" && "$L" --script-mode submission --script verify.l3)
done

export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
python -B -m unittest discover -s docs/atg -p 'foundry_parity_test.py'
W=$(mktemp -d)
foundry_stage() {
  local driver=$1
  shift
  python -B "docs/atg/foundry_parity${driver}.py" "$W" "$R" "$L" "$@"
}
foundry_stage _control probe
foundry_stage '' regrow
foundry_stage '' dormant
foundry_stage '' merge
foundry_stage _round separate
foundry_stage _round check
foundry_stage '' challenge
foundry_stage _cross --rounds 2
foundry_stage _repair cross --seconds 60
foundry_stage _native direct regrow probe --regenerate
foundry_stage _repair native-probe --reference cross-622 --seconds 60
foundry_stage _finish audit
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Wpedantic -fPIC -shared \
  docs/atg/foundry_parity_contact.cpp -o "$W/net.so"
foundry_stage _control network
foundry_stage _control repeated
foundry_stage _control network --label native-probe
foundry_stage _follow
foundry_stage _finish join
foundry_stage _finish rescue
foundry_stage _finish price
foundry_stage _repair join --reference cross-622 --seconds 40
~~~

For just the first record use `foundry_stage '' regrow --rounds 6` in
a fresh directory. The two early proof reruns matched the archived
receipts byte for byte. MILP limits depend on wall time. The later
discovery scripts assume the named snapshots exist, so a changed solver
trace may require starting individual stages from copies of the archived
snapshots and points. Use a new work folder per run. Receipt publication
refuses to overwrite a proof folder. The numerical 621 probes and
the near-integer searches can miss feasible assignments. Exact full-row
substitution and the detached verifier separate those diagnostics from
certified outcomes.
