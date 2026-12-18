# R15 · What could a new d4 partition send back?

[R14](R14-selective.md) examined the price of leaving the original
partition. The best of four rejected d4 exchanges put about 110 units
of payment at risk. That screen left two open questions. Could the
new partition supply an inequality that the original can use? Could
another packing make up the lost payment on the new partition?

The [native selector](../src/topology_certify_rotate.cpp) tests these
questions separately before opening a new certificate. Use
`refit --resume PARENT --out NEW --rotate 1 --selective --directional`.
The original selective policy remains available by omitting
`--directional`. Both retain the option to stay. Each requires a
freshly priced parent with a checked positive slate.

## Candidate generation

Keep the R14 panel, local census, 48 local repricings, four full
rebuilds, per-block floor checks and exact gross loss calculation.
For the directional arm remove the outgoing debit from the first two
rankings. For each changed block subtract the sum of singleton costs
and original site prices from the proposed absolute block floor. Take
the larger signed difference across the two blocks and add the capped
split pressure. Floor preservation has priority. The final gate tests
actual packings, so a large estimated violation alone cannot authorize
an exchange.

Only site coefficients are portable without a dependency map. For each
changed block propose its full new support and the following subsets.

* Pair the incoming site with each retained site.
* Pair it with consecutive retained sites in cyclic lane order to form
  triples.
* For blocks wider than four, drop each of the first four retained
  lanes in that order, one at a time.

Include the two displaced original blocks for recovery only. The
width limit of 32 bounds this menu by 136 projections before duplicate
and zero-excess removal. Sort each support, independently count its
projected tuples and compute its metric floor. The excess is the
larger of the count and metric floors minus the singleton sum. A
positive excess produces a connector recipe. Rebuild the inequalities
with the ordinary hybrid checker. No old block floor or occurrence
ordinal serves as a transferred premise.

## Two restricted pricing problems

Let \(Q\) be the exact parent objective, including its singleton
baseline. Both probes use a fresh simplex search and integer capacity
repair. The packing checker validates the final nonnegative rational
masses. No statement about optimality follows from an unsuccessful
probe.

**Return to the parent.** Discard projections already matched or
dominated by a bank row with the same site support and proportional
positive coefficients. This test includes permuted supports and
integer rescalings. It does not attempt to detect combinations of
several rows. Price the remaining proposed new projections together
with just the positive parent support, using all original capacity
columns. The parent support supplies a feasible control of value
\(Q\). Start cold with projections first so the incumbent's tie
preference cannot hide another solution.

* A strict encounter requires an exact objective above \(Q\) and
  positive payment on a new projection.
* A substitute requires equality with \(Q\) by integer cross
  multiplication and positive payment on a new projection tight at
  the original price vector. Tightness uses tolerance
  \(10^{-7}\) per site and is advisory. Neither a tie nor an
  improvement that stays under the same ceiling earns an integer gain.

A strict encounter demonstrates feasibility of the new charge in
the enlarged parent bank. Its attribution to a specific inequality
is still open unless an old-bank cover proves the old optimum or a
controlled omission shows necessity.

**Recover the outgoing debit.** If the R14 score would reject a
floor-preserving exchange, separately ask whether the proposed donor
can reach \(Q\). Use its own verified block structure and weights.
Remap retained paid parent terms and their cut ingredients. Rebuild
the terms and integer cuts on the donor's occurrence coordinates.
Omit cycle and triple terms that could require an absent transient
prefix and omit cuts missing any ingredient. Add the two new bridges
and all portable projections. A checked packing attaining at least
\(Q\) provides an exact substitute for the outgoing objective as a
whole. A payment with no remapped recipe still counts toward gross loss.

Reserve two rescue attempts. Allow the first for diagnosis even
without a successful return. Reserve the other for a paid encounter.
A candidate must pass the floor test and the return test, then either
pass the R14 score or demonstrate recovery. Among qualifying candidates
prefer a strict gain to a substitute, then the higher exact return
objective, then the R14 score. With no qualifier, continue from the
parent. For an accepted exchange, append the same portable recipes
to the independently opened donor before ordinary transfer and fit.
The final fit can choose a different packing.

## Budgets and diagnostics

Each probe has at most 2,048 pivots. A return gets at most one billion
work units and a recovery at most two billion. Each allowance is capped
at one eighth of remaining work when issued. At most four returns
and two recoveries can run. Charge actual use against the outer meter,
including unsuccessful trials. A local hard work limit or allocation
failure supplies no positive evidence. An outer stop or malformed
premise aborts the operation. As elsewhere, a bounded simplex search
can return an exactly checked partial packing without converging.

| Fields | Meaning |
|---|---|
| `directional_rows` | Portable menu size including recovery-only rows for the winner or reported rejection |
| `return_rows`, `return_pivots`, `return_work` | Aggregate novel projections offered, simplex pivots and work across parent probes |
| `return_hits`, `return_ties`, `rejected_return` | Strict gains, paid tight substitutes and exchanges failing the return gate |
| `return_n`, `return_d`, `return_paid` | Reported candidate's checked parent objective and number of paid novel projections |
| `rescue_attempts`, `rescue_hits`, `rescue_work` | All recovery attempts, successes and work |
| `rescue_n`, `rescue_d` | Reported candidate's checked donor objective |
| `return_limited`, `rescue_limited` | Local work or memory interruptions of each kind |

A zero denominator means no measured objective for that candidate.
The reported best rejection can differ from the exploratory rescue.
Probe work is part of acquisition and total producer work. No probe
publishes a certificate. Only the ordinary, independently replayed
endpoint changes the interval register. Compare the same parent,
growth and limits against staying and R14 selection. Charge any actual
return transfer to the same path.

[Regression cases](../tests/topology_certify/rotate.cpp) exercise a
7 to 9 return on two site inequalities, a gross 4/2 debit recovered
in donor coordinates, an equal-charge substitute, an already available
projection, local and outer work exhaustion, and idempotent appends
with rollback.
