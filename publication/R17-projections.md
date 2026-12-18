# R17 · Reopen unpaid operands and control the mutation schedule

The [R16 experiment](R16-projections.md) identified a projection in a
verified d10 proof at 618 that participated in interactions at rounds 16
and 32 while receiving no payment. Can repeated participation help choose
parents *before* they pay? A second question concerns restarts. Are the
results sensitive to the extra numerical fit, to resetting the sequence
of mutation draws, or to both?

## What the controls do

The [complement search](../src/topology_certify_complement_search.cpp)
always builds its ordinary panel first. With `certify --operands`, an
optional `--operand-reserve` changes the last quarter of the mutation
parents. For d10 this retains the first 18 of 24 parents and reserves up
to six places. The full panel still holds at most 192 old operands and
96 new edits. An operand already in the panel moves into the reserved
slot. One outside it displaces the last entry. Each policy keeps at most
24 extra candidates in scratch memory and charges indexing, ranking and
reordering. If the shortlist cannot supply enough different supports,
ordinary parents fill the rest.

| Value | Eligible projection operands | Rank, lowest first |
|---|---|---|
| omitted | Ordinary d10 search | Existing priority, including payments, challengers and width |
| 1 | In the current paid closure | Direct slack |
| 2 | Outside the paid closure, present in a retained pair or triple | Direct slack minus a participation discount |
| 3 | Same eligibility as 2 | Direct slack |

Both catalog and transient projections qualify. Payment through a
selected cut, pair or triple counts. Direct slack is the positive part
of the sum of nonnegative dual site prices minus the checked projection
debit. For policy 2, the [discount](../src/topology_certify_growth.cpp)
is

\[
  \frac14\frac{d}{d+1}+\frac34\frac{h}{h+1}.
\]

Here \(d\) counts incident pair and triple rows, clipped at 15. The
second count \(h\) measures how many separate batches of admitted
interactions use the operand. The constants express a hypothesis that
repeated participation at successive prices deserves more weight than
many variants from one batch. The discount stays below one unit.
The history is reconstructed from the growing primitive array with up
to 31 recent boundaries between complement calls. All earlier rows,
including restored history, share the oldest batch. Reopening retains
the graph and its degrees but loses the separation between past batches.
The existing fingerprint buffer doubles as a temporary bit mask.
An equal support fingerprint can suppress a reserve nomination. A proof
still uses the exact coordinates and ordinary independent checks.

`--operands --stagger-widths --mutation-cursor N` starts the mutation
sequence at \(N\), advancing once per call to the mutation kernel.
An optional `--mutation-period P` wraps that sequence after \(P\) calls.
This controls deletion draws, mutation noise, the alternation of
challenger guidance and the intermediate width. The ordinary parent
ranking, challenger rotation and other generators remain on the actual
pass. Omitting both options preserves the pass-based R16 behavior.
Neither knob resets the LP. A true restart also reloads the bank,
rebuilds the basis and resets other per-invocation counters. The
segmentation comparison therefore estimates the combined restart
effect.

The [kernel tests](../tests/topology_certify/complement_search.cpp)
exercise paid cut dependencies, unpaid interactions and unchanged panel
size. The [growth tests](../tests/topology_certify/paid.cpp) cover
bounded history, cursor wrap and the ranking formula. The [CLI
tests](../tests/topology_certify/production_branch.cmake) include
invalid combinations, default behavior and independent receipt replay.

## What survives a restart

The [experiment](benchmark-r17-projection.sh) pins the R16
`compact-repeat-long-stagger` checkpoint at 616, with 10,896 rows
after 16 rounds. Every continuation gets eight more rounds, with a
48 billion discovery cap. Segmented runs split this into two calls of
four rounds and 24 billion units each. Each invocation gets a separate
120 billion verification cap and 4,096 MiB. No new historical data
enter any generator. All arms use staggered widths and zero branch work.

**Every path crossed to 617 in its first round.** The independent R16
verifier checked all eight outputs. Each newly emitted receipt contains
the exact reduced charge reported at its first crossing. Both segmented
children retain their parent's proof bytes. The last charges describe
later packings in the search checkpoint. Work in the [trajectory
table](R17-projections.tsv) includes generation and integrated
verification. The common initial checkpoint is outside this comparison.
Independent replay is recorded separately. During one segmented run the
host reported CPU frequencies near 400 MHz, so elapsed times should not
be used for ranking.

| Reserve | First charge | Final charge | Path work, billions | New supports | Previously unpaid interactions now paid |
|---|---:|---:|---:|---:|---:|
| Ordinary | 616.03411472 | 616.49403382 | 7.441 | 1,612 | 22 |
| Paid closure | 616.03083567 | 616.31360842 | 7.130 | 903 | 10 |
| Participation and slack | 616.03094175 | 616.31682031 | 7.002 | 2,096 | 14 |
| Slack alone | 616.03094105 | 616.35806306 | 7.212 | 1,303 | 16 |

Each active policy allocated all 48 reserve slots across the eight rounds.
Participation discovered 793 more physical supports than slack alone.
Of the new supports, 28 and 27 respectively entered the final paid
closure. Among 403 initially unpaid supports participating in at least
one pair or triple, ordinary ranking converted the most. These counts
track the whole trajectory. A conversion can arise through another
generator, and a selected parent can supply useful children while
remaining unpaid itself. This panel supports keeping the ordinary
schedule on a productive bank. A better test of the reserve is to
intervene only when a fractional gain stalls.

The [offline forecast](R17-forecast.md) asks which records to retain
across passes. Its direct score includes the deficit of interacting
rows and their bonuses. Our slack-only comparator measures the
standalone projection. The offline result that joint scores preserved
the 617 receipts suggests a second test here. Reopen small bundles
involving previously unpaid supports, scoring the existing bonus
against the joint price before allocating a mutation slot. Compare
those bundles with independently chosen parents at the same slot cap.

### Cursor and refit

The continuous cursor uses mutation draws 16 through 23. The repeated
cursor uses 16 through 19 twice. The uninterrupted reset uses
`--mutation-cursor 16 --mutation-period 4`. Both restarted variants read
the same 12,614-row checkpoint and use either 20 or 16 for the second
call's cursor. All four carried the same verified 617 proof.

| Fits | Cursor | Final charge | Path work, billions | Paid supports | Shared paid supports with uninterrupted continuous |
|---|---|---:|---:|---:|---:|
| Uninterrupted | Continuous | 616.49403382 | 7.441 | 202 | 202 |
| Uninterrupted | Repeated | 616.49809174 | 7.230 | 179 | 127 |
| Restart after four | Continuous | 616.48812813 | 9.149 | 197 | 146 |
| Restart after four | Repeated | 616.47550472 | 9.297 | 186 | 125 |

The effect of repeating the draws changes sign. It added 0.00405792
without a restart and cost 0.01262341 after one. The [support
ledger](R17-projections-support.tsv) exposes larger changes beneath
these close scores. Only 127 of the ordinary 202 paid supports
survived an uninterrupted cursor reset. The R16 width-29 support
labelled 1804 was unpaid at 16, 20 and 32. At 24 it entered the paid
closure under **every continuous cursor**, across all three reserve
policies, ordinary and restarted. Both repeated cursors left it unpaid.
These are related snapshots from the same parent. The R16 round-32
observation comes from a separate 16-round call. The pattern warrants
checking intervening checkpoints before classifying a late contributor
as consistently unpaid.

The support comparison uses sorted original site identities and ignores
debit. No arm reached any of the 92 historical paid supports. Three
of the six interaction supports identified by the R16 ablations were
present in the common parent and all eight outputs. The historical
bound of 628 and the verified upper bound of 629 remain the d10 targets.

## Starting from a witness

The [source-only driver](benchmark-r17-projection-cold.sh) begins
with the frozen R5 tree at 629 and no certificate or discovery state.
This tests cold certification of a given witness. The optimizer's cost
and ability to find that tree are separate questions. The
[trajectory](R17-projections-cold.tsv) repeats search only on its own
outputs. A paid preflight gets two billion units and an ordinary branch
fallback. If repricing does not promote a proof, the next growth call
continues the preceding full bank. This keeps productive rows even if
the fallback had too little work to reload them. The path charge
includes every rejected preflight and its fallback.

The 12-billion opening used a 2.4-billion starter with
`--probe harvest --branch-percent 0`. It reproduced the 2,163-row R11
Held10 checkpoint byte for byte, including the discovery state SHA-256
`0bcf1d458f7625e526588b8097060790777454280863d7be060dd36c8cdefaf5`.
The receipt hash differs. A 20-billion continuation with
`--branch-bank compact --branch-percent 40 --early-challenger --operands`
then reached 613 after 18 passes, for 14.516 billion total work from
the witness. Repricing the 260-row paid closure raised the charge
from 612.68735796 to 612.81726459. The ceiling stayed at 613.

Sixteen staggered rounds from the 20,378-row operand bank reached 615.
Six improvements in the 325-row paid closure raised the charge from
614.72076875 to **614.97557172**. The second ceiling also stayed fixed.
At this point the test had spent 31.976 billion units. Seeing the
distance to the next integer prompted a shorter, exploratory two-round
follow-up before a further normal 16-round interval.

Two more rounds raised the charge to 615.07382094, producing a
verified 616 for 38.821 billion cumulative work. Repricing again
raised the fractional charge, this time to 615.37261590. Including
that call, the seven independently replayed outputs cost 40.550
billion units. The next 16-round continuation was interrupted by
the external host-time cap during a second low-frequency interval.
It published no result, has no trustworthy final work meter and
receives no credit. Set `TAIL=1` for that additional growth and
pricing attempt on a fresh run.

None of these three paid preflights crossed an integer. The first
of the two exploratory rounds reported 614.93183060. A useful next
comparison is to stop after that one round and reprice immediately.
If the gain observed on the prior packing persists on this one, a
verified 616 could then carry a small paid bank into later growth.
This hypothesis remains untested. The cold path above reached 616
through ordinary operand growth and retained 29,531 rows there.

## Reproduction

The pilot executable is the R17 centralized build with SHA-256
`91ffd2cde2fcc70d7a9a6657e7ddf856e636d04f20387efc52ed9df0a6b20332`.
The [audit script](benchmark-r17-projection-audit.sh) pins the R16
checker and compares receipts using only source and proof. It checks
input and output digests, work caps, cursor settings, calls and support
identities. The R15 operand comparison ledger and R16 ablation table
are opened only in the audit. The scripts use Bash, GNU coreutils,
GNU awk and taskset. The native processes have an empty executable
search path. The default CPU is 0.

~~~bash
A=$HOME/github/ogi-phylo-results
R=$A/larch3-r17.beSc2vA4
E=$A/larch3-r16.ukqoVen2
P=$A/larch3-r15.yQd8R5mf
L=$R/pilot/larch3
W=$(mktemp -d)
publication/benchmark-r17-projection-audit.sh "$L" "$E" "$P" \
  "$R/projections/main" "$W/check"
for f in R17-projections.tsv R17-projections-support.tsv; do
  cmp "publication/$f" "$W/check/$f"
done
publication/benchmark-r17-projection.sh "$L" "$E" "$W/panel"
publication/benchmark-r17-projection-audit.sh "$L" "$E" "$P" \
  "$W/panel" "$W/repeat"
S=$A/larch3-reconstruction.NDxMK0g2/cold/fresh-d10/run/witness.pb
PANEL="$R/projections/cold" publication/benchmark-r17-projection-cold.sh \
  "$L" "$E" "$S" "$W/cold-check"
cmp publication/R17-projections-cold.tsv "$W/cold-check/R17-projections-cold.tsv"
publication/benchmark-r17-projection-cold.sh "$L" "$E" "$S" "$W/cold"
~~~
