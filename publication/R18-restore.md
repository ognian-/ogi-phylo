# R18 · Restoring d10 checkpoints and selecting projection supports

**At a fixed producer budget, both 50% restores continued from pass 80.**
Both default restores repeated earlier work. In a separate comparison
starting from pass 64, selecting whole groups of interacting projections
reached the same verified 619 lower bound as ordinary ranking, using 2.5%
less producer work. These six trials began with saved banks. All verified
619–629. The [cold qualification target](benchmark-r18-release.tsv) is
628–629.

## What did a larger restore share buy?

R17's [restart experiments](R17-restore.tsv) mixed two effects. Increasing the
producer cap also raised the allowance for reconstructing an optional search
checkpoint. We isolate the second effect at a **48 billion unit cap** on each
of four calls. The comparison is within each policy. Both use the same
verified d10 proof and tree at 619–629. Ordinary ranking and participation
ranking have different pass-80 banks.

| Ranking | Share | Load work, billions | Producer work, billions | Passes | Rows at exit | Final fractional packing |
|---|---:|---:|---:|---:|---:|---:|
| Ordinary | ⅓ | 14.907 | 28.548 | 0 → 16 | 9,790 | 618.29003989 |
| Ordinary | ½ | 15.919 | 34.674 | 80 → 96 | 32,439 | 618.87972148 |
| Participation | ⅓ | 14.906 | 30.890 | 0 → 16 | 10,067 | 618.21935409 |
| Participation | ½ | 16.552 | 37.984 | 80 → 96 | 34,597 | 618.71367127 |

The [restore ledger](R18-restore.tsv) records 44,722,526,231 units
remaining at entry for all four calls. The default allowance was
14,907,508,743. The completed loads needed another 1,011,213,662 and
1,644,855,935 units respectively. Half the remaining budget allowed
22,361,263,115 units. The two successful restores reproduced the
checkpoint bytes of the earlier 120-billion calls. Both unsuccessful
loads produced the same pass-16 bytes as their R17 counterparts.

Compared with their own pass-80 starting positions, the
[ordinary](R17-next-ordinary.tsv) and
[participation](R17-next-participation.tsv) continuations gained
0.05925653 and 0.04366522 in fractional packing. The verifier checked
the same proof digest for all four calls. Each producer spent
277,757,914 additional units verifying that proof. A separate replay
spent the same amount again. The benefit here is preserving the
trajectory at a smaller cap than R17's successful loads.

## What changes in the solver

The default still allows exactly one third of the remaining discovery work,
rounded down. The native `certify --resume DIR --restore-percent 50` instead
allows half. Explicit percentages range from 1 through 100. In the native
API and JSON, zero denotes the original one-third rule. The share applies
after input, proof reconstruction and the publication reserve, so half of
48 billion is an overestimate of the actual allowance.

The [restore meter](../src/topology_certify_restore.hpp) inherits cancellation
and deadline, and charges actual work against the existing discovery budget
even on a failed load. A denied operation has no debit. Unused allowance
stays available to discovery. The prior proof is checked separately.
Reconstructing a bank supplies search hints. The verifier never consumes
`discovery.bin`.

The discovery object in `RESULT.json` reports `restore_remaining` at entry,
`restore_limit`, `restore_work` and `restore_ns` for loading and selecting
state. Loading includes the optional copy of the validated checkpoint.
`restore_limited` records a refused work request on the local meter.
A corrupt checkpoint or a missing file can also leave `restored` false.
`restore_fit_work` measures a subsequent fit, and `state_work` includes the
load and subsequent snapshots. These counters overlap with total producer
work and must not be added to it.

## Can whole interactions survive a bounded shortlist?

The second experiment starts one step earlier, from the
[R17 extension](R17-d10-path.tsv) at 618 with 23,970 rows. Each call
uses the original one-third restore policy. Both paid 11,784,938,535
units to load pass 64 and took 16 rounds. The only change to search
was `--bundle-slots 384`.

The [native selector](../src/topology_certify_complement_search.cpp)
groups eligible projections by their exact ordered site lists. One
physical support occupies one slot, represented by the strongest debit.
The selector first retains the supports in the current payment and its
dependencies, including selected cuts. If these exceed the limit it
falls back to ordinary discovery. It ranks candidate pairs and triples
by their combined slack after the interaction bonus, rewarding previous
participation and reuse. It reserves a quarter of the free slots,
rounded down, for single supports. The shortlist guides which parents
generate edits. All rows remain available to the full packing and
duplicate checks. The slot count therefore limits advisory selection,
while the process still has an 8,192 MiB memory allowance.

| Quantity | Ordinary | 384 slots |
|---|---:|---:|
| Charge in the verified 619 proof | 618.01461577 | 618.04612660 |
| Final fractional packing | 618.16355208 | 618.40720085 |
| Final bank rows | 28,519 | 28,963 |
| Pivots | 5,264 | 4,889 |
| Producer work | 30,156,091,189 | 29,402,346,384 |
| Internal verification work | 491,594,610 | 468,313,717 |
| Standalone verification work | 277,757,914 | 254,477,021 |
| Producer elapsed seconds | 170.86 | 270.33 |
| Of which, load seconds | 116.15 | 213.03 |

The [cost ledger](R18-bundle.tsv) includes 23,444,424 units of bundle
selection in producer work. All 16 selections filled 384 slots, with no
fallback. Of 6,144 placements, 3,597 covered mandatory supports. The
largest mandatory set during selection had 269 members. The incoming
checkpoint had 270 before the initial refit. Of 5,760 placements after
the first round, 5,011 reused a support from the preceding selection.
The ordinary run reproduced the R17 pass-80 state and proof exactly.
The host was shared and both arms paid identical load work despite
the different load times. The lower work count gives no wall-time
advantage in this pair.

### Two different proofs at 619

The solver saves the proof when the integer bound rises and can
continue refining its fractional packing afterward. The
[support census](R18-bundle-support.tsv) separates those observations.
It matches supports by the same sorted physical site lists across
both runs, independent of weight ordinals and debit.

* The parent held 8,881 supports. The final banks shared 8,906,
  including the entire parent. Only **25** of the 1,235 new ordinary
  supports also occurred among the 1,456 new bundle supports. The
  final paid sets shared 135 supports out of 259 and 230 respectively.
* The ordinary proof directly paid pairs or triples involving 95
  distinct supports. The bundle proof used 99. They shared 59.
  At pass 64, respectively 79 and 82 were already paid, eight in
  each arm were present but unpaid, and eight and nine were absent.
  Every previously unpaid contributor had an earlier interaction.
  Only **two** of those contributors were common to both proofs.
* Summing each directly paid interaction bonus once if it used any
  previously unpaid support gives 0.16437738 and 0.35805358. For five
  ordinary and two bundle supports, removing that support's incident
  bonuses alone would erase the crossing margin under the
  [fixed-payment substitution](R17-forecast.md#exact-receipt-test-and-its-limitations).
  This is a calculation on the saved payments. Alternative packings
  could compensate. We did not reoptimize or replay altered proofs.

These are different pass-80 banks from those in the restore experiment.
The bundle comparison started from the earlier 618 proof, whereas the
restore trials started after additional growth on a 619 proof.

## Reproduction

The [driver](benchmark-r18-restore.sh) accepts the executable, the R17
research archive and a new directory. Each call uses 16 rounds, no branching,
8,192 MiB, 750 seconds and 120 billion verification units. The participation
arm additionally sets `--operand-reserve 2`. Within each pair, the only
search parameter changed is the restore share. Each input proof, literal and
checkpoint is hash-pinned. Each output is independently verified in a fresh
directory containing only the source and proof with an empty executable
search path.

The [bundle driver](benchmark-r18-bundle.sh) uses a 1,200-second limit,
48 billion producer units, 120 billion verification units and CPU 2.
The [audit](benchmark-r18-bundle-audit.sh) replays each receipt with
the pinned R17 checker and runs the [support comparison](benchmark-r18-bundle-support.awk).
It uses Bash, GNU awk, coreutils and taskset. The archived prequalification
binaries for these studies differ. From the research checkout, check
the existing results with

~~~bash
set -euo pipefail
r17=../ogi-phylo-results/larch3-r17.beSc2vA4
r18=../ogi-phylo-results/larch3-r18.5ojYkZo9
out=$(mktemp -d)
(cd "$r18/restore/controls" && sha256sum --check --quiet SHA256SUMS)
cmp publication/R18-restore.tsv "$r18/restore/controls/result.tsv"
publication/benchmark-r18-bundle-audit.sh "$r18/pre/comparison" "$r17" \
    "$r18/bundle/paired" "$out/check"
for name in R18-bundle.tsv R18-bundle-support.tsv; do
    cmp "publication/$name" "$out/check/$name"
done
~~~

For fresh trials using the same binaries and inputs, run

~~~bash
taskset -c 0 publication/benchmark-r18-restore.sh "$r18/pre/larch3" "$r17" "$out/restore"
(cd "$out/restore" && sha256sum --check --quiet SHA256SUMS)
publication/benchmark-r18-bundle.sh "$r18/pre/comparison" "$r17" "$out/pair"
publication/benchmark-r18-bundle-audit.sh "$r18/pre/comparison" "$r17" "$out/pair" "$out/audit"
~~~

The [native tests](../tests/topology_certify/production_restore.cpp) cover
rounding, near-maximum 64-bit inputs, depleted budgets, invalid shares,
unused allowance, and charging on failure. Seven CLI checks rejected zero,
101, duplicate percentages, proof-only restart, a restart race,
`--no-improve`, and a fresh source without creating an output directory.
The [bundle tests](../tests/topology_certify/complement_search.cpp)
exercise whole pairs and triples, aliasing, cut dependencies, a failed
work charge and fallback with an overfull mandatory set.
