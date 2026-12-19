# R21 · Where the two d10 continuations diverged

**The first interior integer probe changed the next price.** From the same
pass-96 receipt, using just the opening and closing probes
raised the pass-160 fit by 0.52822048 and the checked lower bound by one.
Both paths used the same tree of cost 629 including UA 0.

## One starting bank, two schedules

The [R20 public](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/public/cold/d10/solution/step-10/)
and [development](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/d10/pivot/run/)
pass-96 banks are byte-identical. Their SHA-256 begins `c9eeb0d5`.
Their proof files differ. Both R21 continuations read the **public** proof
and bank, allowing 64 rounds, 160 billion producer units, 75% for restore
and 384 operand slots. Both started from 620.81651866 after refitting
the saved 620.81507685 packing.

| Pass 96 to 160 | Probes | Fit | Verified lower | Work, billions |
|---|---:|---:|---:|---:|
| [Live](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/live/replayed.json) | 4 | 622.94266814 | 623 | 79.331 |
| [Boundary](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/boundary/replayed.json) | 2 | 623.47088862 | 624 | 77.026 |

The first run reproduced the R20 public proof and bank byte for byte.
Suppressing just the interior probes reproduced the R20 development
bank byte for byte. Both probes reached their limits on that second
path. Its bound came from a version 5 packing. The public path's
version 6 certificate used an integer split.

## The first change was at pass 99

The [four-pass diagnostic](R21-paths-probes.tsv) enabled the usual
long-batch check at a shorter horizon. The price reached 620.95428051
at pass 99, within 1/16 of 621. The compact integer search proved
622. Success [cleared the challenger panel](../src/topology_certify_wide.cpp),
including eight rounded site assignments. These were pricing hints
without a full occurrence assignment. The next
[complement search](../src/topology_certify_complement_search.cpp)
could use them to score edits even though they supplied no proof.
The trace records the panel just before the probe takes effect.
The next incidence sweep generated a fresh set of eight after
the complement search.

| Four rounds from pass 96 | Pass 100 fit | Work, billions | Verified lower |
|---|---:|---:|---:|
| Clear the panel | 621.01176334 | 9.360 | 622 |
| Retain site-only hints | 620.99077370 | 9.416 | 622 |

Both experiments produced exactly the same split certificate. Changing
only the clearing rule recovered the [boundary run's pass-100 fit](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/first-watch.tsv).
That fit initially trailed. By pass 116 the boundary run led
622.15614588 to 621.81767075. Keeping the earlier split can also
affect the rows retained at a later fit. The four-pass test isolates
the first difference without asserting that the longer trajectories
would stay identical.

The [automatic rule](../src/topology_certify_wide.cpp) defers interior
probes during wide edits while the checked tree is more than two units
away. The opening and closing probes remain eligible. The rule only
changes when an integer search starts. Every issued proof still
requires ordinary replay.

The [next 64 passes](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/through/replayed.json)
with this rule reproduced the pilot's pass-224 bank, fit 624.12499090
and verified lower **625**. The second call took 84.366 billion units.

## Which new operands earned weight?

[The payment ledger](R21-paths-paid.tsv) counts distinct sorted physical
site sets. New means absent from the entire preceding bank. The direct
column counts operands of a primitive with positive packing weight.
The remaining paid sets occur only as dependencies of positively
weighted rounded rows. A support can play several roles. Totals deduplicate
across singles, pairs and triples.

For an ingredient with multiplier `m` in a cut with divisor `d` and weight
`w`, the ledger adds `w × m / d` to any direct weight. Charge multiplies
this effective weight by the primitive right-hand side. It includes the
individual debits and any pair or triple rank bonus. The columns ending
in `with_new` count a whole row if any operand is new. These diagnostic
charges precede rounding and omit the singleton floor and other row
families. The exact packing and the replayed lower bound are reported
separately.

| R20 path and ending pass | Added sets | New paid | New direct | Charge on rows using new sets | Of which rank bonus |
|---|---:|---:|---:|---:|---:|
| Shared 96 | 15,248 | 120 | 120 | 181.964 | 7.927 |
| Public 160 | 26,229 | 166 | 166 | 194.378 | 7.887 |
| Pilot 160 | 27,247 | 149 | 149 | 208.808 | 8.990 |
| Public 224 | 21,021 | 116 | 82 | 149.872 | 7.083 |
| Pilot 224 | 21,681 | 135 | 123 | 146.191 | 5.604 |
| Public 288 | 13,238 | 62 | 30 | 22.078 | 0.836 |
| Pilot 288 | 12,954 | 123 | 39 | 44.771 | 1.604 |

The stronger pass-160 packing used fewer newly paid supports. Its 52
triples containing at least one new support carried 131.836 units,
compared with 119.460 across 53 such public triples. At pass 224 the
pilot still paid 123 new sets directly. By pass 288 only 39 new sets
were direct and 392 of the 565 paid sets depended entirely on cuts.
The same accumulation occurred on the public path. At pass 350 it
had 696 paid sets, 541 reached only through cuts.

## Can 384 slots still supply paired edits?

An isolated [reduced-menu trial](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/reduced/)
started from the same R20 pilot pass-224 tree, receipt and bank as the
[earlier comparison](R20-d10.md). At the first overflow the ordinary
fallback still ran. For the remaining passes in that call, only direct
primitive payments received mandatory slots in the mutation menu.
The experiment restored all payments before the next fit. Every cut and
ingredient remained available for optimization and replay.

| Menu | Overflows | Explicit pair seeds | New direct sets | Final fit | Work after subtracting restore, billions |
|---|---:|---:|---:|---:|---:|
| R20 full closure | 56 | 96 | 39 | 624.19882936 | 94.684 |
| R21 reduced after overflow | 1 | 756 | 65 | 624.26108266 | 103.687 |

Both ran 64 passes. The refitted opening price and the first two
round prices agreed. Total work fell from 133.821 to 106.490 billion
because the newer producer spent 2.803 billion on restore compared
with 39.137 billion previously. After subtracting restore the reduced
trial used 9.003 billion more. The older producer and slightly
different wall and verification caps make this a comparison with an
archived control.

The fit rose by 0.06225330 relative to that control. Triple rows
using new supports increased from 10 to 32. The earlier 768-slot
trial had already reached 624.29394410, and all three passed
verification with the same 625 certificate. The reduced menu
remains experimental.

## Reproduction

The [results directory](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/)
contains the control build, isolated variants, inputs and outputs, command
lines, compilation logs and file digests. The control was the R20 research
build. The [private relink helper](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/variant.py)
replaced one translation unit against its saved objects. The
[diagnostic variants](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/prototypes.py)
include the four-pass trace, the conditional schedule and the reduced
menu. A [further edit](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/hints.py)
kept only the rounded hints on split success. These comparisons predate
other R21 changes to pricing and checkpoint storage.

The [cost and verification ledger](R21-paths.tsv) reports each call
separately. Timings include load on the shared machine. Each producer
had 1,800 seconds, 160 billion work units, 115 billion verification
units and 8 GiB. Separate processes ran the installed R20 checker on
fresh directories containing only the tree and receipt. These are warm
diagnostics. The [two-launch check](R21-gate.md) has its own budget
and uses the original founder for each launch.

To regenerate the three ledgers offline from the project root, choose
a fresh output directory and run

```sh
old=../ogi-phylo-results/larch3-r20.Dx7Dhp29
study=../ogi-phylo-results/larch3-r21.e5SIe8JE/d10
python3 publication/benchmark-r21-paths.py "$old" "$study" fresh-report
```

The [runner](benchmark-r21-paths.sh) also accepts the saved variants.
For example, the following repeats the boundary comparison in a new
directory on CPU 6.

```sh
publication/benchmark-r21-paths.sh "$study/edges/larch3" \
  "$old/final/install/bin/larch3" "$old/public/cold/d10/solution/step-10" fresh-boundary 6
```

I shortened the launch script while two producers were running. Their
shell exit codes are marked `unrecorded`. For both
[retain](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/finish-retain.sh)
and [through](../../ogi-phylo-results/larch3-r21.e5SIe8JE/d10/finish-through.sh)
the complete bounded JSON matched the run directory and the input
hashes passed. I ran the receipt-only checks separately. The independent
verifier accepted 622 and 625 respectively.
