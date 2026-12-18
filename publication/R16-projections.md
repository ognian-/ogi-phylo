# R16 · Reprice selected projections before splitting

**The native d10 continuation reached 618 without branching.** Two
checkpoints moved from 615 to 616 with their existing payments and zero
LP solves. Staggering mutation widths then delivered 617 on compact-new
within 16 rounds and 618 on compact-repeat within 48. Both receipts
passed the independent R15 verifier. The [historical bound](R15-operands.md)
remains 628, against a verified tree of 629. These are native restart
results. Producing the input checkpoints costs extra. The two compact
checkpoints share their prior receipt and lineage, so the repeat measures
sensitivity to a different bank within one dataset.

## Two separate controls

`certify --resume DIR --paid-projections` uses up to half of remaining
search work on the [selected rows](../src/topology_certify_paid.cpp)
before ordinary checkpoint restoration. The checkpoint must be present.
Its checksum, instance identity, extents and dependencies are checked.
The stored prices, full bank hash and numerical basis supply no proof.
The shortcut omits reconstruction of dormant rows. Starting from all
positive payments, it includes the premises of rounded cuts and the
earlier transient projections used by pairs and triples. It rebases
ordinals and reconstructs and checks this original packing exactly.

For each distinct ordered list of physical sites in these projections,
recompute the all-terminal contact and metric bounds. Eligible immutable
weights must be integral unit projections. The [attachment
chart](../src/topology_certify_attachment.cpp) also runs for 3–8
components and at most 512 distinct words. Equal site patterns at
different coordinates remain distinct. A strict increase over the old
debit proposes a replacement. Immutable operands acquire a fresh virtual
projection. The implementation reorders composition operands, reconstructs
every resulting constraint with the normal connector or network checks,
and replays the *unchanged* rational multipliers. This whole batch
must validate and its charge must not decrease.

Only a strictly higher integer endpoint that passes ordinary v5 receipt
verification ends the search early. It gets a fresh compact checkpoint
containing checked rows. Save the original directory to revisit the larger
bank. If the hint is malformed, the work slice runs out or no better
receipt verifies, the ordinary path retains the verified prior and the
remaining budget. [Unit tests](../tests/topology_certify/paid.cpp) cover
immutable and transient operands, a paid cut, excess debit, overspending,
self-reference, a spent work cap and an idempotent second repricing.
[CLI tests](../tests/topology_certify/production_branch.cmake) include
absent and truncated sidecars. Additional star trials in
`projections/private-test/invalid-*` used a corrupted checksum, a zero
denominator and an oversized payment. The last two carried regenerated
checksums. All three skipped the state and independently replayed the
original floor of 61.

`certify --resume DIR --operands --stagger-widths` changes the [width
schedule](../src/topology_certify_growth.hpp) in a separate call. The fixed
schedule examines the first insertion and multiples of eight. Both
schedules preserve that first insertion, widths 8, 16 and 32, and
saturation. In place of the usual width 24 probe, choose one intermediate
width from 27–31 above the first insertion. With starting size \(s\)
after any deletion and \(a=\max(27,s+2)<32\), it is

\[
a + (\text{parent ordinal}+\text{trial}+\text{pass})\bmod(32-a).
\]

Parent ordinals start at zero. No intermediate probe is added for
\(a\ge32\). Some long parents therefore get an extra evaluation.
Candidate scoring, admission, composition and proof checking remain fixed.
The [width counters](R16-projections-widths.tsv) separate completed
censuses, offers and appended edits. Each vector runs from 27 to 32.
Counts include repeated supports. Mutation work is a subset of search work.

## Repricing evidence

The [reconstruction ledger](R16-projections-paid.tsv) separates
accepted debit increases from verified promotions. Each row here had a
2 billion work limit and a 100% branch setting for ordinary search.

| Native checkpoint | Closure rows / payments | Supports / charts | Offers accepted | Charge before → after | Verified bound |
|---|---:|---:|---:|---:|---:|
| Held | 191 / 191 | 0 / 0 | 0 | 601 → 601 | 601 |
| Prefix | 247 / 155 | 198 / 11 | 2 | 611.97820176 → 612.15521115 | 613 |
| Compact new | 307 / 164 | 177 / 24 | 2 | 614.95450627 → 615.09611670 | 616 |
| Compact repeat | 295 / 161 | 176 / 23 | 2 | 614.90743413 → 615.04707185 | 616 |

The prefix already had a v6 proof of 613. Its stronger fractional
packing does not improve the prior. Compact new reproduces the [R15
manual proof](R15-operands-payments.tsv) byte for byte. The automatic
closure considers the indirect dependencies too. Generation plus
integrated verification cost 490,654,472 and 483,642,696 units for the
two compact promotions. Both plain split controls skipped the large state
under the same limit and finished at 615 for 1,533,604,118 units apiece.
The controls measure the end-to-end effect of enabling the option
including the cost and consequences of checkpoint restoration.

A second application to each of the four 16-round banks found no
further offers across 28, 26, 25 and 26 chart queries. The compact
preflight took 51.5–65.8 million units before continuing to ordinary
search. These follow-ups are separate diagnostic calls, excluded from
the growth trajectories.

## Matched growth from each promoted closure

The 3- and 16-round pilots start independently from identical bytes
within each pair, under limits of 16 and 48 billion respectively.
All growth arms restored the checkpoint, with no branching. The longer
pilot followed the short experiment. These horizons are exploratory.
The charges are the last exact search packings. The [replay
ledger](R16-projections.tsv) also records the charge actually written in
the verified receipt, which can retain an earlier crossing. An absent
hybrid field is recorded as zero over zero.

| Parent | Rounds | Fixed charge | Staggered charge | Fixed / staggered verified LB | Retained edits at widths 27–31 |
|---|---:|---:|---:|---:|---:|
| New | 3 | 615.24989539 | 615.22489635 | 616 / 616 | 0 / 78 |
| Repeat | 3 | 615.14983127 | 615.17211049 | 616 / 616 | 2 / 92 |
| New | 16 | 615.75633076 | 616.08592513 | 616 / 617 | 7 / 357 |
| Repeat | 16 | 615.89453921 | 615.94663528 | 616 / 616 | 5 / 405 |

The new bank reverses its short-horizon ranking. Its staggered 617
receipt carries 15,400,669,213 / 25,000,000. Through 16 rounds the new
fixed and staggered pilots took 11,706,549,243 and 11,620,616,238 units
including integrated verification. With the shared paid step the staggered
path cost 12,111,270,710. Repeat took 11,068,256,291 and 11,276,671,394
for growth. These tests match caps and round counts. Total work and the
number of edits can differ. The measurements alone cannot attribute a
gain to a particular width or individual row.

The `tail` runs continue each staggered 16-round checkpoint for another
16 rounds. The corresponding `tail-fixed` controls continue the fixed
checkpoints. Each adds a fresh 48 billion allowance. All four final
receipts verify at 617. The comparison suggests earlier crossing on
compact new and a higher fractional charge on both. It establishes no
persistent difference in the integer bound at round 32.

| Parent | Final fixed charge | Final staggered charge | Additional fixed / staggered work with verification |
|---|---:|---:|---:|
| New | 616.26620174 | 616.53303137 | 14,514,654,164 / 14,244,195,873 |
| Repeat | 616.19826459 | 616.73671354 | 14,768,574,077 / 14,150,647,416 |

### Extensions through 80 rounds

The staggered repeat had the highest fractional charge at round 32. We
extended it first, then ran the paired control. The verified v5
[receipt](../../ogi-phylo-results/larch3-r16.ukqoVen2/projections/compact-repeat-explore/run/proof.txt)
carries 15,425,228,857 / 25,000,000 = 617.00915428. Its SHA-256 is
`16f9f9aa890f4e3db312697bf95d9bdbe373e81139cc7d53fab3bd9477775400`.
The fixed schedule attained 616.44431651, retaining 617. Total work
from the R15 checkpoint, including repricing, three 16-round calls and
all integrated verification, was **42,661,131,051 staggered versus
43,162,271,922 fixed**. This excludes separate audits, short pilots,
and exploring other lineages. The controls match inputs and caps.
The bank and horizon choices use previous outcomes.

On compact new the additional call kept both endpoints at 617.
The final fixed and staggered charges were 616.53869848 and 616.63954260,
respectively. This pair does not replicate the 618 crossing.

The staggered repeat continued alone for two more 16-round calls. At round
64 it retained the same proof at 618 and the selected fractional charge
reached 617.45972055. The 21,702-row restart and initial solve took
6,512,163,488 units. The whole extension cost 23,059,254,594 with
verification. At round 80 it retained 618 at a final charge of
617.61229918. The 28,920-row opening took 9,545,801,721 units and
the extension cost 27,522,724,543. The cumulative cost through 80
rounds, including the initial paid step, was 93,243,110,188.
The increasing cost of reopening the bank motivates testing longer
in-process intervals with the same final replay and checkpoint checks.

## Support diagnostics

[Physical support overlap](R16-projections-overlap.tsv) is computed only
after search and verification. It compares unique sorted one-based site
sets of eligible immutable weights and transient projections. The
`new` view excludes supports in the common paid checkpoint.
`interaction` requires occurrence in a pair or triple. `paid_closure`
follows positive payments and their dependencies, including cuts. These
are support identities irrespective of debit. The reader checks the
sidecar digest and independently recovers the paid support counts for
both promoted parents and all four 16-round banks. Only the native
receipt verifier establishes a bound.

The exposure change survives composition. At 16 rounds, distinct
interaction participants of widths 27–31 increase from 3 to 139 on
compact new and from 3 to 128 on repeat. In the paid closure the same
counts move from 3 to 8 and 2 to 12. Among 3,921 and 4,299 newly
available supports on compact new, just 819 coincide. Its paid closures
share 86 of their respective 182 and 157 supports. Repeat shares 79
of 175 and 192. Neither policy recovers any of the 92 historical paid
operands or adds any of the 1,620 historical operands through 32 rounds.
One of the 1,620 was already present in each compact parent.

At round 48 the repeat arms still have only that one historical match.
Fixed has three interacting supports at widths 27–31, staggered 263.
This narrows to one versus eight in their respective final paid closures.
Across *all* widths these closures share 51 of their respective 202 and
186 supports.

## Do the new interactions pay for the crossing?

For each paired endpoint at rounds 16, 32 and 48, inspect the **emitted
receipt**. Mark a directly paid pair or triple if at least one of its
supports has width 27–31 and is absent from both the common parent and
the other schedule's bank at the same horizon. The
[counterfactual](benchmark-r16-projection-bonus.awk) keeps that row
available to all existing cuts. It replaces its direct payment of
\(q\) by a payment of \(q\) on each constituent projection. The
site loads, including shared sites, stay identical. Only the direct
bonus of \(q\) times the verified nullity debit disappears. All
arithmetic uses integral units of \(10^{-8}\) for these receipts. The
R15 verifier independently checks each rewritten proof.

| Staggered receipt | Removed pairs / triples | Direct bonus removed | Charge after replacement | Verified LB before → after |
|---|---:|---:|---:|---:|
| New at 16 | 3 / 2 | 0.23046762 | 615.79630090 | 617 → 616 |
| Repeat at 32 | 2 / 3 | 0.16690593 | 615.86720879 | 617 → 616 |
| Repeat at 48 | 4 / 2 | 0.37524953 | 616.63390475 | 618 → 617 |

On the 48-round repeat the six affected rows use six different new
supports. We also [replayed each substitution alone](R16-projections-bonus.tsv).
Every one drops the endpoint to 617. The smallest reduction, row 211,
is 0.01748450, greater than the 0.00915428 margin over 617. This
establishes dependence on each bonus for this particular packing.
Reoptimizing all payments might recover the loss. Another generator
might find the same support. No statement about necessity across
all proofs or the global optimum follows.

### A delayed contributor

The [operand timeline](R16-projections-timeline.tsv) follows every
constituent of these six interactions by physical coordinates. An
absent support gets a dash. `S` means present alone, `I` means used
in an interaction and `P` indicates membership in the paid closure.
`IP` means both. `trigger` marks the width and novelty filter used
above. Weight ordinals refer to the 48-round receipt only. The 3-round
pilot is a separate run. Snapshots at rounds 16 through 80 are linked
by verified restarts.

Three of the six new supports already interacted at round 16, including
two in its paid closure. Weight 1804 of width 29 participated at rounds
16 and 32 while absent from both paid closures. Its later triple in
row 127 contributes the largest direct bonus tested, 0.13960104.
The other three new supports appear only after round 32 in this panel.
All six belonged to the paid closure at round 48. Three dropped out at
round 64 and all three reappeared at round 80. This tracks support
identity. A support may return with a different partner or via a cut.

A follow-up can reserve a small set of previously interacting but
currently unpaid supports. Compare against keeping the most recently
paid set and against a width-matched random draw. Track conversion
into paid combinations and time to the next verified crossing with
all policies charged for storing, reopening and rescoring their rows.

## A sibling bank as a donor

The [transfer test](benchmark-r16-projection-join.sh) takes the
21,702-row staggered repeat as recipient at round 48 and the 21,543-row
fixed repeat as donor at the same horizon. It uses
`refit --mode transfer --fast --deduplicate --history`. Both sides
pay for checkpoint reconstruction. The refit translates dependencies
onto the recipient partition, rebuilds the resulting rows and prices
the merged bank without a new growth round. It receives 96 billion
work units, 4,096 MiB and 1,200 seconds, with a separate 120 billion
verification allowance. This follow-up has the cost of producing both
parents in addition to the transfer itself. Counting the shared
repricing once, that prior cost is 85,339,760,277 units. The transfer
audit uses the recorded row mapping to distinguish direct payments
on pre-existing recipient rows, those with a donor alias, and newly
mapped donor rows. An unpriced row can still supply an operand to an
interaction or a rounded cut.

The [transfer ledger](R16-projection-join.tsv) records 39,810 distinct
rows after eliminating 3,295 duplicate primitives and 140 duplicate
cuts. The 168 positive payments include 73 recipient-only rows, 49 with
a donor alias and 46 imported rows. The charge rose to 617.09647463
from 617.00915428. Independent replay confirmed **618**. Transfer and
verification cost another 33,236,850,237 units. The staggered continuation
at round 64 already exceeded this charge without the second parent.
The archived producer completed in 1,172.68 seconds, close to the cap.
Its initial shell wrapper failed during postprocessing after publication.
The separate readback in `projections/join-audit` checks the pinned inputs,
native report, history and proof against the independent verifier.

## Reproduction

The archived generators are in `larch3-r16.ukqoVen2/integration` and
the independent checker in `larch3-r15.yQd8R5mf/final/build`, both under
`~/github/ogi-phylo-results`. The generator SHA-256 is
`775144fe6fa1706b0b6ca9489e3168792bb62e4c580d0bc5e48429c0d4472ec1`.
The [driver](benchmark-r16-projection.sh) pins the R15 checker, the four
[input triples](R15-operands-inputs.tsv) and the historical comparison
ledger. Only native checkpoints go to the producer. Each process runs
with an empty program search path, 4,096 MiB, 3,600 seconds and a
120 billion verification allowance. Independent replay receives only
the source and proof. Its work is listed separately. The harness
uses Bash, GNU coreutils, taskset and GNU awk.
Set `HORIZON` to 16, 32, 48 or 64 for a shorter audit or fresh panel.
Only staggered repeat continues beyond 48 in this design.

~~~bash
R=$HOME/github/ogi-phylo-results
E=$R/larch3-r16.ukqoVen2
P=$R/larch3-r15.yQd8R5mf
W=$(mktemp -d)
PANEL="$E/projections" publication/benchmark-r16-projection.sh \
  "$E/integration/larch3" "$P" "$W/audit"
for f in publication/R16-projections*.tsv; do cmp "$f" "$W/audit/${f##*/}"; done
# For fresh searches omit PANEL and choose a new output directory.
CPU=0 publication/benchmark-r16-projection.sh "$E/integration/larch3" "$P" "$W/fresh"
# Audit the separate transfer, or omit JOIN for a fresh refit.
JOIN="$E/projections/join" publication/benchmark-r16-projection-join.sh \
  "$E/integration/larch3" "$P" "$E/projections" "$W/transfer"
cmp publication/R16-projection-join.tsv "$W/transfer/join.tsv"
~~~
