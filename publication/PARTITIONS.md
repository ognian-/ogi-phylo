# Reconstructing global proofs on fixed trees

17 December 2026 · [R5 controls](RECONSTRUCTION.md) · [Benchmark guide](benchmark-certify.md) · [Run archive](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/)

This experiment fixes the five R5 founder-derived trees with open d-series
proof targets. It measures the global lower bound on the same observations
and fixed reference, with the supplied tree as an upper bound and source of
search hints. Internal states remain free. None of the search methods can
charge a restriction to the supplied topology. The verifier checks the
all-topologies proof independently. No optimizer was rerun here.

**d7 reached 4,243, four points from the historical optimum.** The
[75 independently replayed results](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/portfolio.tsv)
include fixed-tree controls, experiments and longer continuations.
The [owner register](PARTITIONS.tsv) records the first proof earning
each best lower bound in that collection. The [strict gate](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/strict.code)
returned 1. All five historical lower bounds remain out of reach in these
runs. The new default also lost the five fixed-tree comparisons at matched
outer limits. Keep these changes in research pending a controlled repeat.

| Case | R5 LB | Best LB this round | Change | Historical LB | Shortfall | Tree | Gap |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 10,993 | 10,996 | +3 | 11,015 | 19 | 11,870 | 874 |
| d3 | 7,866 | 7,872 | +6 | 7,938 | 66 | 9,364 | 1,492 |
| d4 | 11,021 | 11,024 | +3 | 11,044 | 20 | 14,227 | 3,203 |
| d7 | 4,229 | 4,243 | +14 | 4,247 | 4 | 4,247 | 4 |
| d10 | 612 | 612 | 0 | 628 | 16 | 629 | 17 |

The d3 gain came entirely from the **old executable** in the new control.
On d1 it earned two of the three additional points. The gains on d4 and
d7 involved continuing existing checked banks. This table includes extra
compute and cannot attribute gains to the new code alone.

Three comparisons answer different questions.

* **Restart from the tree.** Copy the literal tree alone. Run the R5
  executable and the new one under the same outer caps. Each second pass
  receives only its own first result.
* **Continue a bank.** Start from an existing verified proof and its
  optional discovery history. This measures the benefit of spending more
  work on that lineage. It cannot isolate the effect of a generator.
* **Compare to history.** Use the [historical register](../docs/atg/horizons_intervals.tsv)
  and the [pinned R5 owners](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/R5.tsv).
  Report the difference from each separately. Shortfall measures distance
  to a historical lower bound. Gap measures distance to a verified tree.

## Native implementation

The production changes are in `55057b56`. They keep the existing proof
formats. A search interruption, price estimate, proposed network, or
surviving integer point cannot earn a lower bound. The CLI promotes an
improvement only after replay and retains the previous proof on a tie.

### Structural partitions and projection discovery

The [starter](../src/larch3_topology_certify.cpp) prioritizes partitions
on panels with 128–1,024 leaves, at least 1,536 active sites, at least two
billion starter units and sufficient memory. Explicit plans and grammar
guidance keep their previous schedules. [Six deterministic starts](../src/topology_certify_multiblock.cpp)
include multiple widths and seeds. The metric comparison includes the
counted winner. The certifier checks the best initial partition before
reserving up to 2.4 billion units to refine it. A refinement replaces this
bank only after its checked floor improves. A cheaper stage can still own
the best proof.

During discovery, the [bridge generator](../src/topology_certify_bridge.cpp)
reserves space for emitting complete inequalities while scanning a bounded
portion of the pair and triple menu. The [incidence generator](../src/topology_certify_widen.cpp)
also grows connected groups spanning 8–16 blocks and tests nested circuits.
The [13-block test](../tests/topology_certify/production_widen.cpp) checks
both a full support and a restricted one.

### Network-directed search

[Repricing](../src/topology_certify_tighten.cpp) inspects paid and dormant
supports. A repeated site pattern can have a cheaper original column at
the current prices. The alternative preserves multiplicity and uses
distinct columns. [Projection growth](../src/topology_certify_growth.cpp)
also tests changes to a support near disconnected projected components.
A stronger debit on an existing support is eligible even when its weaker
predecessor remains an operand of a cut. [Triple discovery](../src/topology_certify_wedge.cpp)
uses two observed co-occurrences sharing a site class to propose three-site
tests. The original columns and reference determine the charge. The
large-panel controller alternates these searches with direct separation.
A fresh full integer survivor can trigger repricing immediately.

The [growth fixture](../tests/topology_certify/production_growth.cpp)
charges eight changes on four sites where the fractional assignment pays
7.5. It checks that an existing weaker projection does not hide the
network and an equal one suppresses duplicates. A regression found during
integration involved proposing cuts on an enlarged recipe before its bank
had been refitted. Rounding now uses the primitive count at the last fit.
The harness treats a failed or rejected discovery as a campaign error even
if the old proof still verifies.

### Integer search

[The scheduler](../src/topology_certify_wide.cpp) reserves work and wall
time after the first fit. The default protects 25% on panels with 33–1,024
sites and at least 64 leaves, rising to 45% with saved branch work.
Intermediate discovery checkpoints respect that share. An interrupted
exploratory pass can roll back its partial bank, preserve work charges
and try the integer search on the last completed bank. When a second
fit after reactivating rows has a weaker modular consequence, proof emission
uses the packing that earned the better bound.

[The branch solver](../src/topology_certify_branch.cpp) can remap a live
basis and estimate the first simplex step in both children. These estimates
only rank splits. A saved preorder prefix is a hint. Each reused leaf
must be checked again and both children must close to certify a split.
The [kernel tests](../tests/topology_certify/production_branch.cpp) and
[CLI test](../tests/topology_certify/production_branch.cmake) cover replay,
interruption, budget controls and an instance where splitting takes the
bound from 61 to 62.

## Starter repeatability

[The first two runs](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/partition.sh)
and the [final repeat](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/confirm.sh)
used `certify --no-improve --starter-work 7000000000 --work 20000000000`.
The first two allowed 120 starter seconds within 195 seconds. The final
binary used 240 within 375 and ran the three inputs sequentially.
All three runs returned the same [proof contents](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/confirm-equality.log)
after removing four timing fields (`elapsed_ns`, `first_floor_ns`,
`multiblock_elapsed_ns` and `millis_limit`). Every individual proof was
verified before normalization. The table counts intake in production work.
For R5 the table separates the structural component from the full
starting bound in the larger-budget fixed-tree control.

| Case | Blocks | Intrinsic | New starter LB | Production work | R5 structural / full LB | R5 production work before improvement |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 343 | 10,810 | 10,958 | 4,731,192,602 | 10,961 / 10,962 | 17,374,712,435 |
| d3 | 1,621 | 7,597 | 7,786 | 4,771,308,798 | 7,787 / 7,787 | 17,120,033,392 |
| d4 | 964 | 10,751 | 10,927 | 4,195,552,893 | 10,932 / 10,933 | 18,584,118,649 |

This saves 72–77% of the metered initial work while giving up one to six
points against the full starter. Results can vary when the clock expires
first. The 100-second initial allowance in the comparison below stopped
d1 at 10,891 and d3 at 7,738. Under sustained CPU throttling, even the
final d4 repeat took about 125 seconds including replay. For reproducible
partition experiments, allow enough wall time to complete the selected
work schedule and compare both the proof and the work count.

## Fixed-tree control

[The matched driver](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/compare.sh)
used the same tree bytes, 4 GiB, 96 billion production units and 300 seconds
for each start, then 60 billion and 180 seconds for one continuation.
Verification had 120 billion units per call. Each pass was checked by a
separate process with `PATH=/nonexistent`. The [R5 executable](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/before.log)
and [final binary](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/measured.log)
ran in different time windows. The [intermediate build](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/after/comparison.tsv)
uses the corrected rounding prefix, before the final checkpoint and
duplicate handling changes. Its three structural starters all finished.
An earlier development run in `main/` hit the rounding bug on d7 and
is excluded from the comparison.

| Input | Tree | R5 binary, start → resume | Intermediate, start → resume | Final, start → resume |
|---|---:|---:|---:|---:|
| d1 | 11,870 | 10,994 → 10,995 | 10,992 → 10,992 | 10,934 → 10,934 |
| d3 | 9,364 | 7,868 → 7,872 | 7,854 → 7,860 | 7,816 → 7,816 |
| d4 | 14,227 | 11,016 → 11,021 | 11,011 → 11,016 | 11,011 → 11,015 |
| d7 | 4,247 | 4,206 → 4,209 | 4,206 → 4,209 | 4,203 → 4,207 |
| d10 | 629 | 612 → 612 | 611 → 612 | 610 → 611 |

**The new automatic schedule lost all five final comparisons.** Equal
caps did not buy equal work. For example, the new d1 continuation spent
4.61 billion discovery units versus 51.13 billion for the control. CPU
frequency varied from roughly 0.4 to 3.8 GHz while other work, including
the clean build, ran concurrently. Even with completed starters, the
intermediate build trailed the R5 binary on all three large panels.
The evidence supports keeping the original schedule available as a control.
It does not establish a speedup or a better default for official publication.

The d10 [no-branch control](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/control.log)
reached the same 610 → 611 as the final automatic policy. The protected
arm spent 6.56 and 2.57 billion work units on integer search, visited
19 and four nodes, and hit its local deadline twice. The intermediate
[no-branch arm](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/nobranch/comparison.tsv)
also tied its protected arm at 612. A [shorter d7 starter](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/small/starter.tsv)
with 2.28 billion units took the intermediate build through 4,202 → 4,204
→ 4,213. This is a reason to compare partitions beyond their initial scores.

## Continuing checked banks

The [first continuation series](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/carry.log)
ran a development build on five R5 checkpoints, each given 230 seconds
and 96 billion production units. It reached 10,993, 7,866, 11,022, 4,231
and 612 respectively. The d10 call ran out of time while rebuilding its
large bank, before it could fit or branch. The d4 and d7 improvements were
both version 5 packings. They have been independently replayed by the
final executable.

For d7, the fractional charge reached 4,230.53098787. The call screened
1,024 possible network extensions, probed 24 and proposed three. Comparing
the actual [directly paid projections](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/supports.awk)
in the previous and new proofs found 497 and 542 distinct unit-coefficient
support/debit pairs respectively. Of the [168 newly paid pairs](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/carry-novel.txt),
only two had width three. Widths four, six and nine supplied 48, 43 and
32 respectively. This count excludes indirect cut operands and previously
unpaid rows may already have existed in the bank. The receipt records the
final inequality, so it cannot identify which generator deserves credit.

The [final continuation](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/resume.log)
used 96 billion units and 300 seconds per input. It chose stronger parents
from the earlier runs. This selection favors the best known results and has
a different cumulative budget from the matched experiment.

| Input | Parent | Parent LB → checked LB | How the new endpoint was reached |
|---|---|---:|---|
| d1 | R5 executable, second fixed-tree pass | 10,995 → 10,996 | Version 5 packing on the retained partition |
| d3 | R5 executable, second fixed-tree pass | 7,872 → 7,872 | Retained the control's proof |
| d4 | First development continuation | 11,022 → 11,024 | Version 5 packing with a mod-3 correction |
| d7 | First development continuation | 4,231 → 4,236 | Version 5 charge of 4,235.52604292 |
| d10 | R5 growth pass 2 | 612 → 612 | Full discovery history, 100% branch share |

On d7, the second improvement changed the packing again. The new
[226 directly paid support/debit pairs](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/resume-novel.txt)
relative to 4,231 include 24 triples and 143 of widths four, six and
nine. The controller tried 47 network extensions and offered two. A
causal test would freeze the fitted prices, tag the source of each
candidate and re-solve after removing all proposals unique to one
generator. Merely counting rows cannot distinguish new information
from reweighting old constraints.

On d10 the restored bank left 42.24 seconds for branching. It explored
five nodes and checked two leaves. A separate [proof-only trial](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/sparse.sh)
copied only the source and proof, keeping the 100% share. It allowed
40 billion units and 150 seconds per call. This changed the relaxation.
The sparse bank had 1,102 rows and a fractional value near 611.04,
compared with 611.92 in the larger bank. The first call explored
377 nodes. The next four grew the prefix to 2,075 nodes. The fourth
restart reused 825 splits and rechecked 808 leaves.

The [d10 scaling experiment](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/prefix.tsv)
continued for 18 calls in total. The final restart reused 3,439 splits
and 3,422 leaves and explored 441 further nodes. It earned no new proof.
The final two [discovery files](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/branches.sha256)
were byte-identical. The branch payload starts at offset 41,886 in an
8,429,846-byte file. Excluding the trailing 32-byte digest, it leaves
680 bytes of headroom under the private 8 MiB prefix limit. The solver
stops recording when a complete record cannot fit. A longer call can
still make progress, but identical short calls can repeat the same suffix.

A [further d7 continuation](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/last/d7.json)
at 96 billion units and 210 seconds reached 4,241 with a fractional
charge of 4,240.41878606. It made seven network offers and retained
85,672 rows. Of 376 [newly paid projections](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/last-novel.txt),
36 were triples and 251 had width four, six or nine. An important
control is the earlier [4,229 packing](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/payments.tsv).
It already paid 354 of 497 projections at those three widths. Their
prevalence is a guide to coverage. Whether they are especially productive
per proposal or per unit of work remains open.

The 4,241 run spent 25.30 billion work units on one branch node. A
[final d7 pass](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/projection/d7.json)
used `--branch-percent 0` with 120 billion units and 245 seconds. Six
further rounds took the bank to 110,119 rows. The [retained proof](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/projection/d7/proof.txt)
earns 4,243 from a charge of 4,242.17182627. A later fit reached
4,242.69753255 but earned the same integer bound. Among 313 newly paid
projections, 20 were triples and 195 used four, six or nine sites.
This pass started from a stronger bank and had more time, so it cannot
establish a benefit from disabling branches by itself.

## Release checks and further work

The [424-file export](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/export.log)
built with Python discovery disabled, GCC 17, public libogi `35fb1a5`
and Ckit `1719a57`. Its [qualification](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/qualification.log)
passed 53 production tests, the installed smoke test and the ELF audit.
The executable matched the in-tree binary with SHA-256
`a6dfe33d4def142486ba622be58a1271f941bf12577f840123d818c5cbb07647`.
A [separate research build](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/done-tests.log)
passed 110 targeted tests. The full research suite was outside this run.
The [benchmark tests](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/bench-final.log)
covered d5 and d10, both input types, independent replay and status handling.
The [publication check](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/export-test.log)
used a temporary clone of official main `6182c00`. Both official worktrees
remain unchanged.

Local [source](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/larch3-native-source.tar.gz)
and [Linux x86-64 musl](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/larch3-native-linux-musl.tar.gz)
packages have [SHA-256 checksums](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/packages.sha256).
Both extracted directories matched their originals. The extracted binary
replayed the d6 optimum without executable dependencies on the search
path. The [archive notes](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/notes.md)
explain the files, controls and excluded runs. The
[checksum manifest](../../ogi-phylo-results/larch3-partitions.6pxRvfIZ/SHA256SUMS)
covers 2,848 files.

Before proposing a change to the official defaults, repeat the fixed-tree
comparison on an idle machine with alternating run order and fixed work
stopping points. Compare the original R5 partition, the early sealed
partition and exchanging between both banks. Score their later bound
per cumulative unit of work. For d7, measure unique paid constraints and
counterfactual refit gains at the same prices. For d10, test a compact
branch log with sparse row references, explicit saturation reporting and
a controller that changes strategy when it cannot save a longer prefix.
A compact working bank must retain the previously verified proof and
recheck any restored branches against the actual bank.
