# R19 · Startmat exchange after qualification

**Both mixed orders reached 59,405, one point below the 59,406 tree
target.** The [fresh certificate](../../ogi-phylo-results/larch3-r19.FpyeaYQr/postpair/issue/run/)
verified **52,783–59,405** with UA 1. This assisted result uses two
separately acquired R19 witnesses. It leaves the original qualification
results at 59,416 and 59,408. Neither cold launch met the tree target.

Each row starts on saved output from the [R19 paired test](R19-gate.md).
**C** denotes the first cold launch and **R** the repeat. In a pair,
the first letter is the source. The second is the donor. Direct rows
use the indicated tree alone. All scores include the edge from the
reference. Each UA cost was one.

| Trial | Source | Donor | Exchange | Indexed | After four calls | Wall s | CPU s |
|---|---:|---:|---:|---:|---:|---:|---:|
| C | 59,416 | – | – | 59,416 | 59,416 | 22.183 | 22.121 |
| R | 59,408 | – | – | 59,408 | 59,408 | 21.674 | 21.674 |
| CC | 59,416 | 59,416 | 59,416 | 59,416 | 59,416 | 59.603 | 59.601 |
| RR | 59,408 | 59,408 | 59,408 | 59,408 | 59,408 | 58.183 | 58.182 |
| CR | 59,416 | 59,408 | **59,405** | 59,405 | 59,405 | 57.602 | 57.526 |
| RC | 59,408 | 59,416 | **59,405** | 59,405 | 59,405 | 57.964 | 57.943 |

Exchange supplied the full three-point gain over R. The two mixed
orders each considered 13,050 products and gave distinct trees. Indexed
repair examined 26,145 quotes on CR and 29,080 on RC. No repair
improved any of the six paths.

## What the exchange retained

The [named-leaf census](R19-postpair-partitions.tsv) compared the
division of each shared set of leaves into child sets. After contracting
internal edges with no changes, C and R disagreed at 207 shared sets.
The [R18 pair and the historical prepared pair](R19-startmat.tsv)
disagreed at 66 and 180 respectively. The two new 59,405 children
still disagreed at 158 sets after contraction.

| Contracted partitions | In parent only within the pair | Also in CR | Also in RC |
|---|---:|---:|---:|
| Specific to C | 954 | 61 | 471 |
| Specific to R | 931 | 876 | 480 |

The [presence masks](../../ogi-phylo-results/larch3-r19.FpyeaYQr/postpair/partitions/parents.tsv)
show that both children share 61 C-specific and 480 R-specific
contracted partitions. These counts describe the trees. They do
not assign price changes to individual choices. In the ledger,
parents 1 and 2 are C and R.
Children 1 and 2 are CR and RC. The two presence columns refer to
members 1 and 2 of the opposite panel. Count work once per panel.

## What each trial paid

Both [parent solves](R19-postpair-parents.tsv) together cost
5,177.515 job-seconds and 12,456.367 CPU seconds. These include the
original certificate production. Fresh replays of the two published
solutions appear separately. Timings are sums of job durations. The
following assisted work ran on four concurrent lanes after both
replays finished and both result directories passed checksum validation.

The installed R19 executable used one thread, 8,192 MiB, seed 799403361
and a 1,200-second limit per optimizer. We repeated the [earlier
comparison](R19-startmat-comparison.md) on the new parents.

* Direct continuation paid for reassignment and kept the supplied tree
  on a tie. Its single round ran indexed, pairs, current and wide
  repairs under 12 billion work units including the audit.
* Pair trials paid for compact exchange and indexed repair with zero
  TBR passes. The exchange column records the saved tree before repair.
  A second invocation ran the direct menu from that tree. Its indexed
  call reproduced the first call's quotes, work and outcome. All 28
  repair calls across the ten jobs exhausted their menus without a gain.

The [trial ledger](R19-postpair-comparison.tsv) counts both optimizer
processes in each pair. The first and final gain columns count menu
work against the better input on that row. The [event ledger](R19-postpair-events.tsv)
keeps unsuccessful calls. The [job costs](R19-postpair-costs.tsv)
separate profile, repair, audit and verification charges.

## Checks and reproduction

An independent [R12-based checker](benchmark-r14-startmat-check.cpp)
reopened [all distinct trees in each lane](R19-postpair-checked.tsv)
against the original source. It checked the fixed labels, UA,
33,039 named leaves and 29,903 reference sites. The 13 readbacks
covered nine distinct files. Within each lane, byte-identical files
shared a check.

The driver issues a new certificate only for an improvement over
both inputs. CR came first in the fixed comparison order and tied
for best. Its exchange cost 1,393,273,978 units. The first optimizer
completed in 34.639 s including indexed repair. The continuation
used 22.963 s. Certification against the original founder with
`--no-improve` took 54.731 s. A [fresh native replay](../../ogi-phylo-results/larch3-r19.FpyeaYQr/postpair/verify/stdout)
took 10.709 s and confirmed the [v4 proof](R19-postpair-proof.tsv)
and a gap of 6,622. RC has an independent literal check.

The ten optimizer jobs, four independent checks, issuance and fresh
verification summed to 349.639 job-seconds and 349.456 CPU seconds
after the parent solves. The separate partition census used another
11.683 job-seconds and 11.684 CPU seconds.

The [archive](../../ogi-phylo-results/larch3-r19.FpyeaYQr/postpair/)
holds the commands, checksums and receipts. From `publication/`, run
the following with CPUs 0, 2, 4 and 6 available. It reads the sealed
qualification directories without writing to them.

~~~bash
set -euo pipefail
A=$(realpath ../../ogi-phylo-results)
O=$(mktemp -d "$A/postpair-r19-recheck.XXXXXXXX")
./benchmark-r19-postpair.sh "$A" "$O/run"
./benchmark-r19-postpair-partitions.sh "$A" "$O/run"
cat "$O/run/report/R19-postpair-comparison.tsv"
~~~
