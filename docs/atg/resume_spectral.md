# Predicting the return from a different child

## Registered comparison

The [design](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/plan.json)
preceded generation of the 64 founders at seed 7719316. At each committed
hold-and-wide prefix, price the literal candidates without opening the
subsequent eight jobs. The [launch](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/launch.json)
pins 2,304 predictions through digest
`7668480ce01f0dc2f5b56d7eee79304524b4b63566701288d3b438ddf09010a3`.
The [active study audit](resume_panel_audit.py) independently checks physical
admissions and subsequent jobs.

The nomination menu in tie order is passive neutral, active-band,
active, shift, larger. The two active choices price a strict two-step
reply from the exact published neutral alternative. Band uses adjacent
reply checks for excluded moves. Active propagates changed conditional
messages farther. Shift prices a disjoint window and larger uses a
single six-arm window. Keep active-wide out of the nomination menu to
measure what an exhaustive two-step reply on the same initial neutral
can add. The ordinary branch without any construction is an external
control. An opportunity here is defined relative to these named branches
at the same horizon.

**Targets.** The baseline is the physical passive-neutral run. Positive
saving means a lower eight-job score. Positive extra work means a higher
native charge including proposal, restoration, publication, search,
proof and internal verification. Work differences are in millions.
The secondary utility subtracts one score point per five million
incremental units. The signed difference in verified live lower endpoints
is a separate forecast on complete pairs. No prediction changes a proof.

**What the predictor sees.** The [historical study](shift_windows.md)
provides 64 matched passive, five-arm, six-arm and shifted runs at seed
7719314. The acquisition-only control fits arm-specific ridge models on
the pre-offer score and the two sunk charges. No historical active run
at this protocol was available. For active the acquisition control
borrows the five-arm fit. The price control predicts just the immediate
donor saving and the extra standalone proposal work.

For the other four models, pool the three historical contrasts per
founder and fit the remaining score and work differences plus the signed
proof difference. Each standardized regression has an intercept and
ridge penalty 25. Include acquisition context, immediate saving and
changes from the incumbent in reachable moves and clade counts. Score
the actual child that a strict proposal would install. Passive intake
uses the unchanged incumbent. The unresolved test-062 falls back to
price for all four geometry variants. It remains in the comparison.

## Directed geometry

A row is one physically improving NNI on the child. A column is a
new named split attainable by a second improving NNI. For each
legal arc, $A_{ij}$ is that second gain and $Y_{ij}$ adds the best
strict third gain available **on the resulting tree**. Price every
legal third menu. Incompatible edits cannot contribute by being
profitable on a sibling. This is a forecast feature for ordinary
search and has no lower-bound interpretation.

* Direct assigns unit weight to each legal reply. Raw uses
  $B=D_r^{-1/2} A D_c^{-1/2}$ with row and column sums and unit
  denominators for null rows.
* For $B=U S V^T$, the spectral version uses
  $U [S/(1/4+S^2)] V^T$ on singular values. The maximum response is
  at singular value one half. This keeps both directions of the
  rectangular operator. Shuffle permutes both row and column labels
  of the filtered matrix while preserving its singular values.
* For every variant clip negative weights, restore the actual legal
  mask, add a small uniform mass to each legal edge and normalize
  rows. Calculate the maximum, mean and spread of first gain plus
  weighted reply value, the concentration of mass on shared reply
  columns and the within-row variability of attainable payoffs.
  Common inputs also include exact best gains at depths one through
  three and counts of first moves, reply columns and legal arcs.

The [operator](resume_spectral_geometry.py) is a heuristic motivated
by shared indices. The [prediction script](resume_spectral.py) keeps
all controls and the tie order fixed.

## Held choices

**The spectral filter slightly reduced average prediction error.
Direct weighting made the better choices.** The two disagree on
test-015, where shift scored 330 and larger scored 329, and test-028,
where larger scored 319 and shift scored 311. Spectral chose the
higher score in both. The net nine-point difference rests entirely
on these two cases.

The [paid selections](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/grade/summary.tsv)
sum the actual neutral-relative gain nominations over 64 founders.
Lower arrival and terminal scores are better. Regret is the gap to
the sum of the best observed scores per founder in the five-way menu.
Native charge includes the chosen proposal. The proposal column shows
the amount within it. Common acquisition and wide are sunk and cost
another 1,301.95M for each row.

| Choice rule | Arrival | After eight jobs | Regret | Charge, M | Proposal, M |
|---|---:|---:|---:|---:|---:|
| Passive | 19,963 | 19,453 | 512 | 2,162.36 | 6.85 |
| Active-band | 19,515 | 19,135 | 194 | 2,479.29 | 12.49 |
| Active | 19,515 | 19,135 | 194 | 2,479.29 | 12.50 |
| Shift | 19,490 | 19,111 | 170 | 2,128.07 | 6.94 |
| Larger or acquisition-only | 19,422 | 19,037 | 96 | 2,291.07 | 8.24 |
| Price | 19,378 | 19,011 | 70 | 2,398.97 | 9.37 |
| Direct | 19,395 | 18,987 | 46 | 2,350.71 | 8.86 |
| Raw | 19,397 | 18,993 | 52 | 2,332.91 | 8.86 |
| Spectral | 19,398 | 18,996 | 55 | 2,332.95 | 8.86 |
| Shuffle | 19,401 | 19,006 | 65 | 2,337.60 | 9.07 |
| Best per founder in hindsight | 19,434 | 18,941 | 0 | 2,726.31 | 9.22 |

These are branch charges. A selector also pays to see alternatives.
With a shared neutral proposal, the five standalone quotes cost
33.316M, or 38.974M including active-wide. Add the entire quote bill
to the branch if rerunning the chosen proposal and subtract its
proposal column if reusing the quote. The Python geometry and
regressions are outside those counters. A [component replay](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/replay.tsv)
took 15.12 CPU seconds for all quote calls, 7.36 for fresh geometry
and 2.78 for model fitting, prediction and checking. Those timings
include reading and validating evidence.

Direct, raw and spectral each chose active-band 14 times, shift 15 and
larger 35. Active and active-band offered the same final donor on this
panel, so the declared order resolves ties. Relative to price, spectral
changed 17 physical choices with ten wins, two ties and five losses.
Relative to shuffle it changed eight with four wins, one tie and three
losses. The [pairwise table](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/grade/disagreements.tsv)
gives all disagreements, topology counts and case IDs.

### Forecast quality

Average squared errors across the four non-reference arms use one
mean per founder. The verified lower endpoints yield 236 contrasts
on 59 founders, with 24 increases and 14 decreases. The other targets
have 256 contrasts.

| Target | Acquisition | Price | Direct | Raw | Spectral | Shuffle |
|---|---:|---:|---:|---:|---:|---:|
| Saving | 23.628 | 27.406 | 22.334 | 22.164 | 21.994 | 23.705 |
| Extra work in millions | 540.09 | 535.35 | 546.49 | 547.58 | 547.66 | 557.35 |
| Lower endpoint | 0.2087 | 0.1992 | 0.2104 | 0.2099 | 0.2105 | 0.2023 |
| Utility | 18.862 | 24.404 | 16.234 | 16.025 | 15.708 | 17.804 |

Using 5,000 resamples of whole founders, the central 95% interval
for spectral minus direct saving error is [−1.37, 0.53]. Against
price it is [−10.79, −0.25] and against shuffle [−6.07, 1.26].
The [full losses](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/grade/loss.tsv)
include separate active, window and excluded-wide comparisons.
Neither work nor proof forecasts improved on price. The utility error
difference against shuffle is [−4.73, −0.18], but against direct it
is [−1.29, 0.14]. These are descriptive intervals across several
comparisons on one synthetic panel.

For utility, direct, raw and spectral chose exactly the same arm on
every founder, yielding 19,013 and 26.65M extra work over passive,
or 434.67 points of utility. Price achieved 418.71, shuffle 407.10
and the hindsight maximum was 485.13. There is no evidence here of a
distinct spectral scheduling benefit.

## Looking beyond the registered menu

The [opportunity table](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/grade/opportunities.tsv)
shows that the six models together nominated 109 distinct child trees
across founders for gain, compared with 251 in the six-arm manifest.
On 25 founders every model chose the same physical child. Even taking
the best nominee afterward gives 18,968, missing 27 points on nine
founders. Adding active-wide to all five options adds zero points.
This motivates changing the first neutral donor.

The active-wide control expands replies to one fixed neutral donor.
An additional [exploratory screen](resume_spectral_broad.py) varied
the neutral donor itself. The [supplemental design](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/broad-plan.json)
was added after observing how often proposals coincided. One launch
ledger was inspected to check schema. No terminal prices enter this
screen. Its [nominations](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/unseen.json)
were fixed before its own physical trials.

Enumerate every single neutral NNI on each binary incumbent. On each
tied child, enumerate every strict first move and every strict reply.
Allow one strict step if no further improvement is possible. Exclude all
terminal topologies already in the six-arm manifest using rooted named
clades, then keep one cheapest remaining tree per founder. Among 63
binary founders there were 440 neutral moves, 10,741 strict continuation
paths and 6,780 distinct new terminal topologies summed within founders.
Test-061 had no eligible continuation and test-062 was unresolved.
The 62 selected trees were checked by Sankoff rescoring on the original
basis, then the neutral and strict literals entered the same restored
grammar in sequence. Both prices were attained in every trial.

The [paid study](resume_spectral_pay.py) used the same eight jobs and
ordinary paths schedule. Import can reserialize a fixture. The first
two records showed that a byte comparison to the reserialized donor
was too strict. The audit now checks exact input hashes and separately
requires identical named topology, observations, reference and price
on import. The first audit script and lock were preserved. All 62
external replays passed. These extra runs consumed 2.330 billion native
units, including 806.65M producer work. Proposal enumeration and
materialization cost another 12.22 CPU seconds outside that counter.
Solver and independent replay CPU totals were 63.99 and 64.78 seconds.

### Where the extra branches helped

On 62 matched founders these new proposals scored 18,905 at arrival
and 18,537 after eight jobs. Against active-wide alone they saved 48
terminal points, winning 31, tying nine and losing 22. Active-wide used
2.390B native units on this subset. The proposals were enumerated
externally and have a separate cost.

Against the best of all six, the new branches won ten, tied eight and
lost 44, trailing by 155 points in aggregate. Expanding the hindsight
menu lowers its score by 20 to 18,921. Seven of the ten gains would
be invisible to a gate requiring a strictly cheaper donor.

| New arrival vs best of six | Founders | Terminal wins / ties / losses vs best of six | Extra points available |
|---|---:|---:|---:|
| Cheaper | 7 | 3 / 0 / 4 | 9 |
| Equal | 14 | 1 / 4 / 9 | 2 |
| Costlier | 41 | 6 / 4 / 31 | 9 |

Including ordinary and [propagation from the original incumbent](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/direct/history.tsv)
among the controls still leaves eight terminal wins and 18 available
points. This comparison is exploratory.

Could the existing model select the extra proposals? After the trials,
[apply the unchanged coefficients](resume_spectral_transfer.py) to the
new literal child. Compare its gain forecast against the best original
forecast and keep the original on ties. Use the existing active mapping
for acquisition-only. Leave both unavailable cases unchanged. Only the
score target is comparable because the Python search has no native
proposal charge. The [supplemental results](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/transfer/summary.tsv)
show that direct and spectral each switched 15 times, won twice, tied
five times and lost eight. Direct lost six points overall and spectral
lost five. Price switched seven times and saved ten points to reach
19,001. No model beat the original direct choices.

Try a separate model of **which neutral parent to expand** before
raising the reply budget. Retain the identity of the incoming neutral
production in the row index, share reply columns only across compatible
named clades and forecast the extra return relative to the already
priced best window. Evaluate it against a uniform sample of distinct
neutral parents and a direct count of their strict continuations.
Reserve some expensive-looking proposals for independent evaluation.
They account for nine of the 20 extra hindsight points here.

## Reproduction

The following checks use the archived active installation and sibling
results directories. Run them from the repository root. Replace the
CPU list with two available CPUs as needed. The proposal checks
recompute the donors. The paid checks audit saved jobs and receipts.

~~~sh
Q=$(realpath ../ogi-phylo-results/atg-resume.GAZBbePV)
P=/tmp/larch-atg/env/bin/python
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
"$P" -B docs/atg/resume_spectral_test.py
"$P" -B docs/atg/resume_spectral_donors.py "$Q" --cpus 12,13 --check
"$P" -B docs/atg/resume_spectral_data.py "$Q" --check
"$P" -B docs/atg/resume_spectral_data.py "$Q" --fresh --check
"$P" -B docs/atg/resume_spectral.py "$Q" --check
"$P" -B docs/atg/resume_spectral_broad.py "$Q" --check
"$P" -B docs/atg/resume_spectral_pay.py "$Q" --cpus 12,13 --check
"$P" -B docs/atg/resume_spectral_grade.py "$Q" --check
"$P" -B docs/atg/resume_spectral_transfer.py "$Q" --check
~~~
