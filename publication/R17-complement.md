# R17 · Releasing saturated capacity before another incidence batch

**The d1 exchange recovered the native 11,000 bound in one round.**
The [R15 complementary packing](R15-contacts.md) started at 10,999.
One direct incidence sweep stayed there. The exchange found a different
way to pay for the pair that raised the [R16 bound](R16-complement.md).
Production used 4.314 billion work units. Independent R16 replay checked
the interval [11,000, 11,870]. The historical lower bound of 11,015
still leads by 15.

This is a reconstruction test on a known successful continuation.
The producer gets the R15 certificate, source and discovery state.
No support names, future rows, final prices or history enter it. In
three additional tests from the R16 single-founder checkpoints the new
search found no payable pair. It fell back to the ordinary sweep, giving
identical proofs **and** discovery checkpoints to the matched controls.
The important unresolved issue is which earlier decisions make a
profitable release possible.

## Native search

Use `certify --depth-sweeps 1 --release` for one sweep per ordinary
batch. Other supported depths are two and four. The [solve controller](../src/larch3_solve_cli.cpp)
enables the option on a wide gap after the integer lower bound stalls and
the fractional packing fails to gain more than 1/100, including a missing
fractional comparison. Within a selected campaign the
[portfolio](../src/topology_certify_portfolios.cpp) tries immediately.
A repeat takes two consecutive fits with no new packing ceiling and
at most 1/16 fractional gain each. Comparisons use exact integer products.
There is no case or coordinate test.

The [exchange](../src/topology_certify_release.hpp) starts by replaying
the whole opening packing. Think of one paid inequality as occupying all
its site capacities. Only unit payments with unit site coefficients, unit
divisor, positive debit and width 2 through 64 qualify for removal.
All other payments stay in place, including every fraction and every
signed occurrence constraint. Record which sites are completely free,
which have a removable owner and which are unavailable.

1. For each unused inequality of the same form, find at most two
   blocking owners. Join two alternatives through a shared owner.
   Keep single or paired alternatives when their disjoint supports
   buy exactly the debit of the owners they replace. Index each
   move by the sites it frees. A paired move can replace three payments.
2. Allow one further step through an unused unit-debit pair. If a
   move frees one endpoint and the other belongs to a different
   unit-debit owner, try moving that owner's payment to the pair.
   Check disjointness again. Relays cannot initiate further relays.
3. Look for an incompatible pair of columns that can be paid after
   one or two such releases. One endpoint may already be free.
   Test zero-priced pairs first, taking site prices at most 1e-7 as
   zero. For a common choice of alternative alleles, seek observations
   of both single changes and the joint change. The fixed reference
   supplies the fourth combination. Pick a fourth distinct named tip
   as well, so the ordinary four-tip shape checker can evaluate all
   topologies. Prices affect order only.
4. Stage one new shape, shift cut ordinals, rebuild it with the native
   row checker and replay every mass and signed capacity. Require the
   exact packing charge to increase. Clear the obsolete numerical basis,
   protect paid rows, run the usual modular tests and emit a better
   receipt if warranted. The previous dual can guide the next sweep.
   It supplies no certificate. A hit saves the feedback solve in this
   round. The next fit must price the changed bank.

The index retains up to eight routes per site and 65,536 moves total.
Two routes can drop up to eight owners and take up to six old rows before
adding the new pair. Duplicate drops and overlapping replacement sites
are excluded. The first proposed exchange stops the scan. Duplicate
recipes, a miss or local exhaustion leave the ordinary sweep available.
The exploratory lease is one eighth of remaining work capped at 500
million. Reconstruction and checking draw on the outer budget.
`release_work` covers the search, admission and exact acceptance tests.
Bank reconstruction, full receipt emission, snapshot and verification
are charged outside that counter. `release_saved` counts skipped feedback
solves. `release_pairs` counts witnessed conflicts visited before stopping.
The [unit test](../tests/topology_certify/production_portfolios.cpp)
rebuilds the whole expanded bank, including a displaced cut, and checks
the trigger, short lease and invalid price extent.

## What changed on d1?

Both arms took 4,191,020,713 units through startup on 27,432 rows with
2,445 opening pivots. The control added 22 incidence rows and took 12
feedback pivots. The treatment retained 106 neutral moves and witnessed
one zero-price pair before stopping. It admitted the single new row and
used no feedback pivots. The [receipt](../../ogi-phylo-results/larch3-r17.beSc2vA4/complement/d1-release/run/proof.txt)
uses named ranks 0, 28, 30 and 228 to prove the same unit inequality
on sites 432 and 560 as R16's ranks 0, 28, 29 and 225. This is a new
witness to the same inequality.

The [exchange audit](benchmark-r17-complement-audit.awk) identifies the
payments by matching the receipt recipes to the R15 history, translating
cut references and checking the old masses. It freezes unchanged
payments and allows each changed row its initial or final mass.
Every change here is zero to one or one to zero, on site-only rows of
divisor one. Both the dropped supports and the added supports are
internally disjoint. A replacement needs the corresponding drop on each
occupied coordinate. These prerequisites suffice to test every corner
exactly. Among the 8,192 combinations, 610 are feasible, eight have
the original charge and **only the complete exchange gains**. R16 used
ten changes. This time there are thirteen.

| Remove | Insert | Charge |
|---|---|---:|
| p258, p2820, p6572 | p2829, p3422 | 10,999 |
| p229, p3982, p4440 | p4019, p4368 | 10,999 |
| p267 | p19161 | 10,999 |
| — | New pair | 11,000 |

A [subset dynamic program](R17-complement-exchange.tsv) minimizes
the largest simultaneous move over nondecreasing paths with each
payment changing once. Five changes in one step are necessary and
sufficient, as in R16. The displayed ordering is one possible path.
The native code applies the transaction atomically. No minimum over
other supports or intermediate fractional masses follows.

## Matched trials

Each [trial](benchmark-r17-complement.sh) ran one pilot round, one
incidence sweep if needed, no branching, 4 GiB, 1,200 seconds and
120 billion verification units. The d1 reconstruction had a 60 billion
producer cap. After seeing that result we added three paired tests at
30 billion each, starting from the final R16 cold-run checkpoints.
These are continuations. The [cold qualification](R17-gate.md) starts
afresh. Each matched pair differs only by `--release`. A separate R16
binary verified fresh directories containing only source and proof.

| Parent | Opening | Control | Release | Neutral moves | Release work | Control producer | Release producer |
|---|---:|---:|---:|---:|---:|---:|---:|
| R15 d1 complements | 10,999 | 10,999 | 11,000 | 106 | 16,434,820 | 4,554,843,852 | 4,314,018,982 |
| R16 cold d1 | 10,994 | 10,994 | 10,994 | 43 | 1,931,855 | 917,513,147 | 919,445,002 |
| R16 cold d3 | 7,854 | 7,870 | 7,870 | 2 | 747,726 | 4,602,830,343 | 4,603,578,069 |
| R16 cold d4 | 11,045 | 11,045 | 11,045 | 0 | 1,307,240 | 2,741,607,873 | 2,742,915,113 |

[Full work, replay and digest table](R17-complement.tsv). At each
fallback the producer difference equals the release scan to the unit,
under 0.22% overhead. D3 retained all 760 new incidence rows and the
16-point gain. D4's continuation witnesses a tree of 14,234. The
global tree record remains 14,227.

On the successful d1 opening, including producer verification costs
5,035,303,701 units versus 4,915,485,977 for the matched control. The
extra verification of a new receipt outweighs the reduced search cost.
The independent replay adds 360,642,594 and 360,642,125 respectively.
For context the successful R16 refit used 190,447,286,035 producer
units, admitting 2,514 rows and taking 27,230 feedback pivots. That
is a different command, menu and pricing protocol. The new result
demonstrates a cheaper route to this particular bound. It gives no
general speed ratio.

## Could the same payment have worked earlier?

Yes, on a particular earlier **fit**. A [retrospective restriction](benchmark-r17-complement-earlier.sh)
takes only the 24,821 original rows from the R12 d1 portfolio checkpoint
as recorded in the R15 mixed and complementary histories. It takes
the 317 opening payments after R15 repricing, before either contact
batch was generated. These records agree across both histories. All
twelve changed old terms already exist, and the same new pair completes
the same 8,192-corner audit. Thus the R15 contact additions are
unnecessary for this payment. The original R12 payment vector differs.
Reconstructing the useful face of the packing efficiently remains
important. This restriction does not show that the producer would find
the move directly on a cold bank.

Two [restart diagnostics](../../ogi-phylo-results/larch3-r17.beSc2vA4/complement/restarts.tsv)
began independently at the new 11,000 proof. The 12 billion cap restored
27,433 rows, spent 11,250,549,668 units and reached the limit after
5,424 pivots. It retained the original proof and checkpoint without
completing a round. At 40 billion, startup alone used 11,668,765,141
units and 5,546 pivots. The search found 82 neutral moves and no
witnessed pair. The fallback added 588 incidence rows. The total was
18,415,546,660 units at the same endpoint. Both independent R16
replays verified 11,000.

A useful next test would compare a small active set grown from the
released payments against full restart pricing. In parallel, track
whether earlier fits admit **two available endpoint releases for a
specific incompatible pair**. A count of neutral moves alone conflates
43 unproductive options with the much more specific pair that the d1
continuation needed. Fit alternatives at the same objective are a
natural source of changes in this statistic.

## Reproduction

The [archive](../../ogi-phylo-results/larch3-r17.beSc2vA4/complement/)
records commands, digest pins and independent checks. The R17 pilot
SHA-256 was `91ffd2cde2fcc70d7a9a6657e7ddf856e636d04f20387efc52ed9df0a6b20332`.
The first harness attempt called a missing external timer and exited
before launch. The replacement uses Bash timing. The first release
receipt was replayed separately after recognizing bounded exit status
3. The current script handles that status directly.

Set `R12`, `R15`, `R16` and `R17` to the corresponding result
archive roots, `OUT` to a new directory and `CPU` to one logical CPU.

~~~bash
run=publication/benchmark-r17-complement.sh
bin=$R17/pilot/larch3
verify=$R16/final/install/bin/larch3
for arm in release control; do
    "$run" "$bin" "$verify" "$R15" "$OUT" "$CPU" "$arm"
done
for track in cold-d1 cold-d4 cold-d3; do
    for arm in release control; do
        "$run" "$bin" "$verify" "$R16" "$OUT" "$CPU" "$arm" "$track"
    done
done
publication/benchmark-r17-complement-collect.sh "$R15" "$R16" "$OUT" "$OUT/audit"
cmp "$OUT/audit/summary.tsv" publication/R17-complement.tsv
cmp "$OUT/audit/r17.tsv" publication/R17-complement-exchange.tsv
publication/benchmark-r17-complement-earlier.sh "$R12" "$R15" "$OUT" > "$OUT/earlier.tsv"
cmp "$OUT/earlier.tsv" "$OUT/audit/r17.tsv"
~~~

The two diagnostic scripts in `restart/` and `restart40/` take their
inputs from the original archive. To repeat them use new output paths,
the new d1 release directory as parent and the same single-round flags
with the two work caps above.
