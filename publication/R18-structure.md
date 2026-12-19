# R18 · Starting partitions, active rows and separation on d1 and d3

On the same saved trees, changing the opening and the continuation raised
d1 from 10,995 to **10,997** and d3 from 7,941 to **7,996**. The d1 result
is three short of the native 11,000 and eighteen short of the strongest
11,015. The d3 result is 27 above the frozen mark of 7,969.

These warm trials use the literal trees from the first [R17 launches](R17-cold-runs.tsv),
with the same observations, fixed reference and zero UA cost. Historical
supports enter only the offline analysis. The [qualification gate](R18-gate.md)
requires two runs from each original founder. The [call ledger](R18-structure.tsv)
separates producer work, internal checks and [independent replay](R18-extra.tsv).
Each alternative starts at its named parent.

## Which partition survives a small budget?

Each screen used `--no-improve`, 6 billion starter units within 6.1 billion
producer units, 2 billion verification units, 90 seconds and 8 GiB. Both
columns report checked lower bounds. Costs cover both screens together.

| Saved tree | Early | Challenger | Producer work | Internal checks |
|---|---:|---:|---:|---:|
| d1 · 11,870 | 10,958 | **10,967** | 9,763,805,507 | 635,460,963 |
| d3 · 9,364 | 7,786 | **7,835** | 9,871,626,279 | 1,086,889,413 |
| d4 · 14,227 | **10,927** | 10,886 | 8,442,926,953 | 1,088,281,037 |

The d1 challenger had a smaller intrinsic sum, 10,805 against 10,810.
Comparing that sum alone would miss the gain from the structural proof.
On d3 the challenger raised the intrinsic sum from 7,597 to 7,612 and
the structural lower bound from 7,786 to 7,834. A cutoff supplied one
more point. The [controller](../src/larch3_solve_cli.cpp) charges both
screens and selects the challenger only on a strict win in checked lower bound.

The ordered site assignments from all three early screens matched their
R17 automatic openings. Both winning challenger partitions also matched
their larger openings. Each larger opening had 40 billion producer units,
including a 19.2 billion starter cap, with branching disabled. Producer work
below is in billions. The screen costs are separate. Wall allowances differed
and R17 reported limited discovery on d3.

| Case | R17 automatic lower | Work | Challenger lower | Work |
|---|---:|---:|---:|---:|
| d1 | 10,992 | 33.673 | **10,996** | 28.110 |
| d3 | 7,854 | 37.811 | **7,909** | 33.691 |

At the same larger cap with discovery disabled, the d1 classic starter
reached 10,962 in 17.376 billion units. Early and challenger repeated
their screens in 4.733 and 5.031 billion. The first classic invocation
exited 2 before solving because it combined a branch percentage with
`--no-improve`. The retry omitted that option.

## d1 · Which rows become payable?

A full continuation of the challenger with two incidence sweeps per refit
added 6,562 incidence rows across 16 passes. Of the 359 new wide rows,
none earned a positive payment in the reported fits. The packing stayed
at 10,995.5. We then held the opening bank of 17,486 rows fixed, allowed
one round and 24 billion units per call, and changed two choices.

* **Restart.** Basis retained 1,859 active rows, 300 selected payments
  and 1,546 basis keys. Rows activated the whole bank and cleared both
  selection and basis. Both reset pass history. Startup took 1,563 pivots
  and 1.241 billion units with basis, 7,649 pivots and 15.532 billion with rows.
* **Separation.** Ordinary portfolios added 512 shapes in each arm, with
  zero direct payments on the new shapes. Two sweeps added incidence
  rows alone. Startup is included in producer work.

| Restart | Separation | New incidence rows | Last packing | Lower | Work, billions |
|---|---|---:|---:|---:|---:|
| Basis | Ordinary | 241 | 395,842 / 36 | 10,996 | 8.009 |
| Rows | Ordinary | 244 | 43,983 / 4 | 10,996 | 18.294 |
| Basis | Two sweeps | 457 | 43,982 / 4 | 10,996 | 1.658 |
| Rows | Two sweeps | 446 | 109,965 / 10 | **10,997** | 16.413 |

The [support audit](R18-structure-d1.tsv) follows the seven payments
removed and six added in the [R17 exchange](R17-complement.md). The R15
and R17 exchange controls reproduce both sides. None of the thirteen
supports appeared in any saved R17 cold bank. The challenger contained
all ten weighted projections and the clause. All its continuations
still lacked both four-tip shapes on site pairs 944/3437 and 432/560.

With the retained basis, only p2829 of the eleven was active after either
one-round fit. Both restarts from the full set of rows kept five of the
eleven active and paid p258, p229 and p267 in their saved banks.
Only the two-sweep run raised the integer bound and included
those payments in its proof. The other kept the opening proof. The gain
therefore depended on how the available rows were fit and separated.
Reconstructing the earlier exchange would also need the missing shapes.

## d3 · What improved after the new opening?

We started four calls from the same 7,909 proof with 44 billion producer
units each. Full restoration reused the 14,922-row bank. Proof restoration
rebuilt from the receipt. Two sweeps with portfolios gained 40 points
over default separation with full restoration and 43 with proof alone.

| Restore | Separation | Passes taken | Lower | Work, billions |
|---|---|---:|---:|---:|
| Full | Default | 1 | 7,915 | 29.712 |
| Proof | Default | 2, limited | 7,917 | 41.268 |
| Full | Two sweeps | 8 | 7,955 | 37.767 |
| Proof | Two sweeps | 12 | **7,960** | 39.032 |

The caps matched, while work and completed passes varied. Only the full
two-sweep path was extended. It reached 7,972 at pass 20 after 111,243,417,503
producer units and 4,247,409,160 checks through that call, including the
opening. It reached 7,984 at pass 29 and 7,995 at pass 38. A [12 billion
unit restart](../../ogi-phylo-results/larch3-r18.5ojYkZo9/recovery/checked/resume-check/)
reached **7,996 at pass 40**. A final limited call failed to restore
the bank and the controller kept pass 40. Including that last call,
the path used 199,262,710,708 producer units and 9,922,733,808 verification
units. The latter includes 709,644,630 to check the restart input outside
the stage counters. These totals exclude screens and standalone replays.

The [d3 audit](R18-structure-d3.tsv) compares each saved bank with R16's
7,969 proof. R17 shared none of its 169 multi-site blocks with R16. The
challenger reproduced the entire ordered R16 partition, including all
156 multi-site blocks. Its eventual proof used a different mix of rows.

| Proof | Lower | Paid incidence | Of which wide | Shared with R16 | Paid shapes |
|---|---:|---:|---:|---:|---:|
| R16 reference | 7,969 | 208 | 45 | 208 | 109 |
| R17 step 5 | 7,941 | 148 | 90 | 0 | 0 |
| Challenger opening | 7,909 | 195 | 0 | 37 | 0 |
| Pass 38 | 7,995 | 236 | 130 | 26 | 0 |
| Pass 40 | **7,996** | 232 | 122 | 26 | 0 |

R17 step 5 had 103,441 saved rows, including 94,829 incidence rows.
Its next three calls saved the same row count at pass 65. A failed
restore later replaced that bank with 9,230 rows at the same score.
Pass 40 had 40,557 rows, including 30,593 incidence rows and 1,733
shapes. Of the 208 R16 paid incidence recipes, 77 were present, 26
active and 26 paid. Only one of the R16 paid shapes was present and
it was unpaid. Bank size and reuse of old payments both give a poor
account of the gain.

## Reproduction and definitions

The [d1](benchmark-r18-d1-step.sh) and [d3](benchmark-r18-d3.sh) drivers
used the installed R17 executable. The [research archive](../../ogi-phylo-results/larch3-r18.5ojYkZo9/)
retains the arguments under `d1/*/producer.cmd` and `d3/*/produce.cmd`.
The screens in `screen/*.cmd` and `recovery/checked/resume-check.sh`
used the checked R18 pilot. Regenerate the tables offline with Perl,
Digest::SHA, JSON::PP and GNU awk.

~~~bash
set -euo pipefail
root=$HOME/github/ogi-phylo-results
out=$(mktemp -d)
publication/benchmark-r18-d1-d3.pl \
    "$root/larch3-r15.yQd8R5mf" "$root/larch3-r16.ukqoVen2" \
    "$root/larch3-r17.beSc2vA4" "$root/larch3-r18.5ojYkZo9" "$out/report"
for table in R18-structure{,-d1,-d3}.tsv; do
    cmp "publication/$table" "$out/report/$table"
done
~~~

The [reader](benchmark-r18-d1-d3.pl) checks source and proof hashes,
lineage, observation and reference pins, work caps and replay records.
The partition digest covers the exact ordered structural site lines.
The call ledger reports passes taken and the last attempted fit. The
profiles use saved checkpoints, which can retain an earlier pass. A
dash means unavailable or inapplicable. Both profiles count direct
payments. The [portfolio counters](../src/topology_certify_portfolios.cpp)
`wide_paid` and `shape_paid` in the call ledger also count newly admitted
rows that contribute through a paid cut in any observed fit.

* The [d1 reader](benchmark-r18-d1-profile.pl) and [matcher](benchmark-r18-d1-support.awk)
  compare unit site coefficients and debit for weights, block site sets
  and floors for the clause, and unit site pairs on four tips for shapes.
  The shape test accepts any tip identities. Sites are one-based here.
  The flags distinguish presence, explicit activity, a basis entry,
  payment in the bank and payment in the proof. The `q` line counts
  all shapes. Absent activity masks are marked with a dash.
* The [d3 reader](benchmark-r18-d3-profile.pl) identifies incidence
  recipes by debit and the set of block site sets and representative
  tip ranks. Wide means at least eight distinct blocks. Shape matches
  include tip identities, sites and factors. The `m` and `q` counts
  describe distinct paid incidence and shape recipes in the proof.
  The `ref_` counts give overlap with R16's paid sets. Checkpoint
  totals include cuts, and a missing mask leaves all rows active.
