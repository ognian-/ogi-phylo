# All-terminal genotype growth in Larch3

**Native generation from the older banks reproduced the known optima on
d2 and d8.** A seeded run on d10 reached 605. Continuing its bank with
additional separators reached 606, two above the previous register.
The input receipts, intermediate banks, complete commands and verifier
checks are in [growth](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/growth).
The [previous register](reach_intervals.tsv) keeps tree owners separate
from proof owners.

## What was available before search

Use `records/dN/inputs/{prior.txt,source.pb,points.txt}` and
`records/dN/expanded/bank.txt` from `atg-shift.vh99z6DD`. On d8 use
`records/tie/d8/staged.txt` from `atg-reach.AOhb4FEy`. This is the
old 4,900-row bank plus 118 previously priced small projections, before
any full-terminal growth, giving 5,018 initial rows. The site-only
`POINTS1` file satisfies the counter interface. These runs generated
against the native fractional prices. None imported an external solution,
a winning projection, a parity recipe, or a full assignment. Continuations
read the previous native output bank alongside the unchanged premise
receipt. They refit on startup and carry basis information across rounds
within the invocation.

## A bounded all-terminal search

[Implementation](../../src/topology_certify_growth.cpp) ·
[CLI test](../../tests/topology_certify/growth_cli.py) ·
[Earlier discovery study](reach_records.md) ·
[Forecasting context](violation_results.md)

Use `--growth PASSES WIDTH STARTS SEED` with `joint --widen-counter`
and a bank output. Passes range from 1 to 128, width from 2 to 32, starts
from 1 to 65,536. The seed is an unsigned 64-bit integer. Each pass
chooses the cheapest site for each pattern after canonical allele
renaming, breaking equal prices by original order. Hash collisions get
an exact comparison against the full named pattern. The fixed reference
is always a terminal. A site with k states and at most k−1 terminals
outside its largest class cannot increase a partition's word count by
more than its obligatory floor and is skipped.

A start grows a partition of all terminals by successively extending
their joint words. To score a candidate, visit its non-reference entries.
Within each touched cell count new non-reference alleles and subtract
one if no reference allele remains. This gives the exact increase in
word count. Only the chosen extension needs to remap the full terminal
array. Each cell keeps a count, temporary allele information and four
child indices. No sampling window, dense site-by-tip matrix or topology
enumeration is needed.

At a step the merit is that gain less the singleton floor and current
excess price, with seeded noise below 0.21. Permit a small loss to expose
complementarity. Evaluate prefix violations without noise. Seed zero
starts in canonical pattern order and keeps the best strictly violated
prefix. Positive seeds rotate the starts and also retain each distinct
best prefix through widths three and six. Each stream depends on the
round, seed and anchor. Skipping another anchor does not change it.
Cap starts at the number of eligible patterns. With live, rechecked
`POINTS2` challengers, a second scan prices one such challenger.
Independent replay still derives the debit from observed joint words.
The parity separator uses the full coefficient matrix.

## Local substitutions around paid supports

The later `--exchange-growth PASSES LIMIT` option starts from the
all-terminal rows with positive mass in the current packing. It allows
1–16 passes, each capped at 1–65,536 distinct new proposals. Each paid
row supplies one context per single-site deletion and, below width 32,
one context retaining every site. Encode the current terminal words in
two bits per site. Masking a deleted pair of bits and regrouping the
words recovers the exact partition. Scan all eligible canonical patterns
at their cheapest current prices and offer a row when its debit exceeds
the sum of excess prices by more than 0.000001. The width-32 case allows
all 32 possible deletions. Contexts and proposed rows are deduplicated
with exact equality checks. The cap follows scan order, with the first
paid row determined by a rotation through the selection list.

The public test supplies a one-pass, width-four, eight-start prefix on
four separate incompatibility triangles. One exchange pass raises the
verified bound from 17 to 18. Capping the same search at one offer
retains a proper subset of the full batch. Every claimed diversity
debit in both checkpoints is checked directly against the observations.

## Same starting banks and pass caps

The previous diversity generator uses up to 127 sampled tips plus the
reference. Both arms use `--carry --converge`, zero ordinary widening
rounds, a 16,384 pivot limit per fit, 160 billion work units, 4 GiB and
440 seconds per command. The columns give the last reported raw charge,
retained verified lower bound and total native work in billions.
The old and new searches use different jitter, grouping and terminal
coverage, so the comparison does not isolate a single change.

| Case | Passes × width × starts | Earlier diversity | All tips, seed zero |
|---|---:|---:|---:|
| d2 | 32 × 32 × 169 | 488.4093 / 490 / 2.32 | 491.8994 / 492 / 7.15 |
| d6 | 24 × 32 × 300 | 845.2739 / 846 / 19.93 | 845.8930 / 846 / 15.37 |
| d10 | 24 × 32 × 180 | 602 / 604 / 3.34 | 603.9978 / 604 / 6.12 |

These are matched caps. On d6 growth ran 263 unique anchors per pass.
The number of rows and time spent in the refit varied between arms.
For d10 a higher fractional charge on this run left the prior endpoint
unchanged. A second seed with short prefixes changed that outcome.

## Longer searches and branch costs

* **d2** used the same setup with 48 allowed passes and stopped on
  pass 40 when the bound met 493. It admitted 4,636 rows, restored the
  basis 40 times with no fallback and spent 9.218 billion work units.
  The exact mixed charge was 49200823704/100000000.
* **d8** admitted 5,378 rows across 28 passes at width 32 with 340
  starts per pass. The charge 221562950170/100000000 yielded 2,216.
  Reopening this bank with three rounds of modular and parity separation
  at [parity/d8-wide](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/d8-wide)
  produced 221612291943/100000000. The two stages cost 27.219 and
  24.121 billion work units. The earlier 2,217 tree supplies the
  matching upper endpoint. The proof source itself scores 2,311.
* **d8, separate branch** continued from the same 5,378 rows. Twelve
  additional seed-19 passes admitted 741 more, reaching
  221599999536/100000000. Joint parity and growth with Devex reached
  221669023691/100000000, also closing at 2,217. All three stages
  together cost 72.701 billion work units. This run changed the pivot
  rule, seed and row families together.
* **d6** seed 19 reached 848 from 839 in 12 passes at width 16 with
  180 starts. Continuing with other separators reached 850. The separate
  [parity experiments](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity)
  obtained stronger evidence.
* **d10** changing to seed 19 on the same initial bank and pass caps
  yielded 60456817622/100000000, closing at 605 after 2,687 rows.
  A second invocation added 124 growth rows together with 79 small
  projections and 384 rounded cuts. The exact charge rose to
  60513367549/100000000. The two stages cost 6.794 and 9.935 billion
  work units. The branch leaves a gap of 23 to 629. An extra Devex
  refit with further generation reached 60524590951/100000000, still
  606. The earliest proof at that endpoint is retained.

The branch costs count native commands including internal verification,
excluding external audit and other trial branches. Seeds and follow-ups
were exploratory. A rough comparison of signed supports and prices can
guide search, but only checked arithmetic and actual replays grant credit.

## Reproduction

The driver copies immutable inputs into new trial folders. Each
`command.json` records the exact argument order, executable hash and
input hashes. To rerun, choose new trial names and point each continuation
to the corresponding new bank. To audit the archived trials, use
`--audit` on their original names. Audit also recounts the distinct
words of every kind-5 row in each checkpoint, including rows unused by
the final proof. Earlier diversity rows may be conservative.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
M=$(realpath ../ogi-phylo-results/atg-memory.Vqv2L2c4)
T=docs/atg/memory_growth.py
B=$M/basic/install/bin/larch3
D=$M/devex/install/bin/larch3
F=$M/final/install/bin/larch3
G=$M/growth
python -B tests/topology_certify/growth_cli.py "$M/release/install/bin/larch3"
python -B "$T" "$M" "$B" replay-main d2 d6 d8 d10
python -B "$T" "$M" "$B" replay-baseline d2 --passes 32 --lane diversity
python -B "$T" "$M" "$B" replay-baseline d6 d10 --lane diversity
python -B "$T" "$M" "$B" replay-matched d2 --passes 32
python -B "$T" "$M" "$B" replay-multi d10 --seed 19
python -B "$T" "$M" "$B" replay-multi d6 --seed 19 --passes 12 --width 16 --starts 180
for name in d6 d10; do
  passes=16
  if test "$name" = d10; then passes=24; fi
  python -B "$T" "$M" "$B" replay-extend "$name" --coupled --input "$G/replay-multi/$name/bank.txt" \
      --passes "$passes" --width 16 --starts 180 --seed 73 --pivots 48000
done
python -B "$T" "$M" "$B" replay-late d8 --input "$G/replay-main/d8/bank.txt" --passes 12 --seed 19 --pivots 65536
python -B "$T" "$M" "$D" replay-parity d8 --input "$G/replay-late/d8/bank.txt" --parity --pivots 65536 --devex --passes 4 --seed 430
python -B "$T" "$M" "$F" main d2 d6 d8 d10 --audit
python -B "$T" "$M" "$F" extend d6 d10 --audit
python -B "$T" "$M" "$F" parity d8 --audit
~~~
