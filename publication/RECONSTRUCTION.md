# Reconstructing the Larch3 frontier from a single founder

17 December 2026 · [Commands](../README.production.md) · [Earlier qualification](QUALIFICATION.md) · [Run archive](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/)

**The optimizer recovered every d-series tree target starting from one
founder per case.** The cold d4 tree reached 14,227. The certifier
proved optimality on d2, d5, d6, d8 and d9. Startmat matched its historical
lower bound and missed the tree target by 126. No historical endpoint
was surpassed. The strict release gate still fails.

The [owner register](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/R5.tsv)
combines only independently checked results from these founder lineages.
The best columns include all the additional experiments below. A proof
shortfall compares lower bounds. The unresolved gap instead measures
the distance between the recovered lower bound and tree.

| Input | Best cold LB | Best cold tree | Historical LB | Historical tree | Proof shortfall | Unresolved gap |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 10,993 | 11,870 | 11,015 | 11,870 | 22 | 877 |
| d2 | 493 | 493 | 493 | 493 | 0 | 0 |
| d3 | 7,866 | 9,364 | 7,938 | 9,364 | 72 | 1,498 |
| d4 | 11,021 | 14,227 | 11,044 | 14,227 | 23 | 3,206 |
| d5 | 392 | 392 | 392 | 392 | 0 | 0 |
| d6 | 853 | 853 | 853 | 853 | 0 | 0 |
| d7 | 4,229 | 4,247 | 4,247 | 4,247 | 18 | 18 |
| d8 | 2,217 | 2,217 | 2,217 | 2,217 | 0 | 0 |
| d9 | 1,770 | 1,770 | 1,770 | 1,770 | 0 | 0 |
| d10 | 612 | 629 | 628 | 629 | 16 | 17 |
| Startmat | 52,783 | 59,532 | 52,783 | 59,406 | 0 | 6,749 |

## What changed in R0–R4

All search and verification code runs in the native production profile.
The research-only [benchmark](benchmark.md) and [continuation harness](benchmark-resume.md)
supply the experimental controls. The defaults use properties of the input
and the available budget. They do not read dataset names or benchmark targets.

- **R0 preserves discovery work.** [The serializer](../src/topology_certify_discovery_state.cpp)
  keeps the full recipe, active mask, basis indices, fractional price history,
  integer candidates, search position and unfinished branch hints in
  `discovery.bin`. Restore checks problem identity and framing, reconstructs
  the inequalities, checks their digest and replays the selected packing.
  Restarts rebuild the numerical basis. Loading a saved inverse would make
  numerical errors persist across calls. An invalid or missing file allows
  discovery from the verified proof alone. Checkpoints are optional and
  metered. The verifier ignores them.
- **R1 gives the cold founder time to escape.** The [SPR controller](../src/larch3_plateau_spr.cpp)
  runs a longer leading trajectory with a stopping rule for repeated neutral
  failures. Independent searches retain distinct checked endpoints. The
  [optimizer](../src/larch3_production_optimize.cpp) can test two-sided K32
  reconnections before enrichment, revisit the settled grammar and probe
  alternatives after a stall. Up to seven calls share 500 million units of
  work. Large inputs can use named-clade exchange and indexed path repair.
- **R2 explores several projection sizes.** [Growth](../src/topology_certify_growth.cpp)
  rotates starting patterns, retains violated prefixes from several size
  ranges and reuses paid supports after proof reconstruction. On restart
  the [restricted fit](../src/topology_certify_wide.cpp) retains basic
  rows even at zero weight. [Recovery](../src/topology_certify_recover.cpp)
  brings back every dormant exclusion of a live full integer assignment,
  closes dependencies and separately ranks additional rows by violation
  at the supplied binary64 prices. These rankings guide discovery only.
- **R3 searches higher-order incidence groups.** [Widening](../src/topology_certify_widen.cpp)
  reserves both group and emission budgets for different sizes, including
  groups of up to 16 blocks. It combines rank pairs, extensions of paid
  groups, overlapping seeds and jumps to wider groups. On sufficiently
  large partitions an occurrence-only fit starts from unit bridge weights.
  Its selection must survive exact replay on the original bank.
- **R4 attacks the remaining integer assignments.** Component-aware
  substitutions and [complementary pairs and triples](../src/topology_certify_complement_search.cpp)
  are priced against fractional solutions and full challengers. Temporary
  operands become ordinary weighted premises when written to a proof.
  [Branch search](../src/topology_certify_branch.cpp) can save up to 8 MiB
  of split and leaf hints, rebase earlier row references and check each
  reused leaf again. The controller can target up to six successive
  assignments per broad search. A single surviving relaxation point says
  nothing about whether a phylogenetic tree realizes it.

A stronger global lower bound always requires an independently checked
certificate. A complete split proof uses version 6. An incomplete split
tree earns no increase. A grammar-specific minimum cannot supply a global
bound. Every tree endpoint is checked against the named observations and
fixed reference.

## R5 experimental design

The d-series targets come from the [historical register](../docs/atg/horizons_intervals.tsv).
[Startmat has separate pins](bench-select.awk) for both endpoints and the
named observation and reference hashes.
The [founder list](benchmark-founders.tsv) pins the input bytes. A cold trial
starts with one original tree, without historical donors, discovery files,
price vectors, proof plans or prior evidence. Each subsequent proof call
receives only the preceding result for that lineage. An independent native
process rechecks each result with `PATH=/nonexistent`. The strict gate fails
if either historical endpoint is missed. Replay, prior-assisted and warm
runs have separate gates.

| Campaign | Search workers | Seconds per solve | Memory per process | Proof / verification work in billions |
|---|---:|---:|---:|---:|
| [Short d1–d10](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/cold/metrics.tsv) | 1 | 90 | 4 GiB | 12 / 24 |
| [Long d1, d3](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/larger/metrics.tsv) | 4 | 420 | 4 GiB | 64 / 120 |
| [Cold d4](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/founder4/metrics.tsv) | 4 | 540 | 16 GiB | 64 / 120 |
| [Startmat](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/large/metrics.tsv) | 4 | 720 | 12 GiB | 120 / 120 |

The machine ran several jobs concurrently and CPU frequency varied sharply.
Wall time limits sometimes ended a search well before its work limit.
The tables describe attained scores. They cannot establish a speedup or
a causal effect of any one policy.

## Solve and continuation results before follow-up experiments

The short run recovered seven tree targets. The longer solves recovered
the remaining three. All ten d-series trees have UA 0. Startmat has UA 2
in this campaign and UA 1 in the historical register. Its reported total
already includes the reference edge.

The middle columns show the strongest tested founder-only solve
before extra proof work. The last two columns separate the result of the
main continuation schedule from the historical target. For d4 there was
also a separate restart on the new tree, described below. The comparison
excludes all warm and prior-assisted evidence.

| Input | 90 s LB / tree | Selected solve LB / tree | Continued LB | Historical LB / tree |
|---|---:|---:|---:|---:|
| d1 | 10,870 / 11,875 | 10,993 / 11,870 | 10,993 | 11,015 / 11,870 |
| d2 | 493 / 493 | 493 / 493 | closed | 493 / 493 |
| d3 | 7,784 / 9,366 | 7,824 / 9,364 | 7,851 | 7,938 / 9,364 |
| d4 | 9,370 / 14,242 | 10,544 / 14,227 | 10,560 | 11,044 / 14,227 |
| d5 | 392 / 392 | 392 / 392 | closed | 392 / 392 |
| d6 | 848 / 853 | 848 / 853 | **853** | 853 / 853 |
| d7 | 4,202 / 4,247 | 4,202 / 4,247 | 4,226 | 4,247 / 4,247 |
| d8 | 2,213 / 2,217 | 2,213 / 2,217 | **2,217** | 2,217 / 2,217 |
| d9 | 1,770 / 1,770 | 1,770 / 1,770 | closed | 1,770 / 1,770 |
| d10 | 607 / 629 | 607 / 629 | 612 | 628 / 629 |
| Startmat | — | 52,783 / 59,532 | — | 52,783 / 59,406 |

The [first panel](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/extended/stages.tsv)
allowed two more calls on d6, d7, d8 and d10, each capped at 155 seconds
and 48 billion units. It reached 852, 4,205, 2,217 and 612 respectively.
d8 stopped after its first call. The second d7 call read the bank but
ran out of time before a new snapshot. This prompted the change to retain
the last validated frame before starting a refit. We also added an exact
recheck of live challengers after extending a bank. A newly excluded
challenger must stop directing the next round.

The [larger growth panel](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/growth/stages.tsv)
restarted the d6, d7 and d10 chains from their **original 90-second
outputs**. It allowed two calls of 230 seconds and 96 billion units each.
The [wide panel](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/wide/stages.tsv)
continued the longer d1, d3 and d4 solves once, with 210 seconds and 72
billion units. Both panels used the corrected executable. Each continuation
had 4 GiB, an internal verification cap of 120 billion units and an
independent replay. All nine calls restored and retained the bank. See
[growth state](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/growth/state.tsv)
and [wide state](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/wide/state.tsv).
The larger work allowances and machine load differ from the first panel.

### What the runs tell us

**Cold d4.** The [optimizer record](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/founder4/fresh-d4/run/optimization/RESULT.json)
shows 14,513 → 14,229 after 49 full passes, 30 completed neutral pulses
and 14 escapes. Four distinct SPR donor trees were retained. The early
K32 pass was flat. A regional search exhausted the enrichment window
before the exchange. Two K32 calls on the settled grammar then accepted
14,228 and 14,227. The search used 211,052,520 reconnection units.
The [earlier pilot and informed control](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/lead/README.md)
both reached 14,227. The pilot had a neutral exchange between its flat
and successful calls. The integrated run shows that this exchange was
unnecessary for at least one successful path. Preserve the two opportunities
to reconnect when comparing exchange schedules.

**Startmat.** The [leading trajectory](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/large/fresh-Startmat/run/optimization/RESULT.json)
took 59,946 to 59,541. Indexed repair supplied the last nine points. No
distinct internal donor was available. Reconnection consumed 499,999,715
units without finishing a pass. Trying a second indexed repair and
diversifying the scout radii are concrete alternatives to test at that
scale. The integrated projected partition independently recovered the
historical floor of 52,783. Both this run and the earlier separate proof
needed more than the default 12 billion proof units.

**d6.** The [second pass](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/growth/s0-d6/pass-2/run/RESULT.json)
closed 848 → 851 → 853 with a version 5 proof. The final fractional
charge of 852.00434824 crosses the integer threshold by less than 0.005.
A stopping rule based only on integer gains would obscure such progress.
This pass started at round 20, restored 5,120 price violations over its
refits and saved 75,210 rows. The [complete chain](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/growth/results.tsv)
used 55,267,254,650 production units, 592,153,444 internal verification
units and 190,805,546 separately metered certificate replay units. The
opening solution checks have separate timings. The historical optimum
was already 853.

The [proof-only control](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/blocked.tsv)
used the same opening, the same executable and the same two caps, copying
only `source.pb` and `proof.txt` to each restart directory. It reached
848 → 852 → 853 with 42.81 billion additional production units compared
with 44.85 billion for the saved-state route. An [earlier small-budget
pilot](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/state/README.md)
had favored persistence by one point. The final d6 control gives no
evidence of an endpoint advantage from persistence at the larger caps.

**d7.** The second growth pass went from 4,207 to 4,226. It reported
four successful network strengthenings and 18 component offers. An
[additional pass](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/further7.checked)
at the same cap reached 4,229. A useful next test would compare the
first violated inequality found by each generator at the same fractional
prices, then remove that generator and reprice. A count of generated
inequalities cannot establish the contribution to the bound.

**d10.** The growth panel reached 612 on its first continuation. Its next
call tested over 165,000 pairs and 15,000 triples, with a final fractional
charge of 611.92008461. It ran out of search time before attempting
another split. Three [smaller passes](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/branch.tsv)
at 10 billion units and 115 seconds each exposed two different limits.
Reconstructing the large bank exceeded the first pass's private intake
allowance. Starting again from the sparse proof put an ordinary premise
after a labelled projection. The reader incorrectly gave it the preceding
label offset and declined two subsequent restores. Each pass still checked
the original proof and retained 612.

The corrected reader sets the offset of every empty slice to zero. A new
[regression test](../tests/topology_certify/discovery_state.cpp) covers
this ordering. Starting with that same first smaller checkpoint,
[three further calls](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/fix.tsv)
all restored successfully. The first two reused seven and nine splits
respectively. None completed a stronger split proof. The remaining gap to
the historical LB is 16. The historical version 6 proof itself remains one
point short of the best tree. Work-aware scheduling needs a corresponding
time allowance for branch search on this case.

**d1, d3 and d4.** Continuing the saved relaxation is only one possible
purchase. A fresh certification can change the entire starting partition.
The [first d4 restart](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/root4.checked)
on the new 14,227 tree returned just 9,238 during heavy CPU throttling.
The [repeat](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/steady4.checked)
with the same 320-second, 96-billion-unit cap produced a starting structural
bound of 10,932 and a checked version 5 result of 11,016. This large spread
makes a reproducible work-limited starter a priority. The final [additional
210-second passes](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/final-wide.tsv)
kept d1 at 10,993, moved d3 to 7,866 and raised this new d4 bank to 11,021.
All three used 72 billion units as the production cap. The d1 and d3
parents were the wide-panel outputs. d4 used the separate restart.

## Qualification and reproduction

[Cold solves](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/fresh.sh),
[long d1 and d3 solves](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/larger.sh)
and the [historical campaigns](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/history.sh)
used `b3fd4dbd`. The first continuation panel also used this build.
`a2316347` added the refit and challenger fixes and produced the larger
growth and wide panels, the follow-up continuations, the independent d4
restart and the matched d6 control. `173fd3fa` corrected the empty-slice
offset in the reader and ran the d10 restoration experiment. These
revisions share the same optimizer and independent proof verifier.
The three binaries in the archive are `larch3`, `next` and `release`,
respectively. The complete search campaign was not repeated for each
revision.

For a new campaign, specify empty output paths. The following commands
illustrate the d6, d7 and d10 path on a single build. The last flag is
expected to fail until every selected case meets both historical targets.
This still leaves the results on disk.

~~~sh
L=/path/to/installed/larch3
publication/benchmark.sh --binary "$L" --results-root "$HOME/github/ogi-phylo-results" \
    --mode fresh --cases d6,d7,d10 --seconds 90 --threads 1 --out /tmp/first
publication/benchmark-resume.sh --binary "$L" --suite /tmp/first \
    --out /tmp/continued --passes 2 --seconds 230 --memory-mib 4096 \
    --work 96000000000 --verify-work 120000000000 --require-frontier
~~~

The [historical replay](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/replay/gates.tsv)
checked all 19 receipts. All 11 [prior-assisted cases](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/checkpoint/gates.tsv)
retained their intervals. The separate [warm d4 DAG](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/warm/gates.tsv)
again reached 14,227. None of these inputs supplied rows or trees to the
founder-only runs.

The exported [source](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/larch3-native-source.tar.gz)
and [Linux x86-64 musl package](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/larch3-native-linux-musl.tar.gz)
have [SHA-256 checksums](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/packages.sha256).
Both extracted trees compared byte for byte with their originals. The
unpacked program verified the d6 optimum with an empty executable search
path. This is a local release candidate. Both official worktrees remain
unchanged.

The 419-file clean export compiled 405 native source and header paths.
The [standalone qualification](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/native-build.log)
used GCC 17 with reflection, public libogi `35fb1a5` and Ckit `1719a57`.
Python discovery was disabled. The executable's only dynamic dependency on
this host is `libc.so`. It passed 50 production tests, the installed smoke
test and the ELF audit. The executable matched the in-tree release build
with SHA-256 `aaf3f8811245f0b3c23e4ea99f17989f58e2173872b280abeb42dcf338129311`.
The [temporary synchronization test](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/published-test.log)
produced the same tree from official main `6182c00`. The separate research
build passed [110 targeted tests](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/research-tests.log)
and [four additional checks](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/final-research-tests.log)
after rebuilding with the final reader change. The full research suite
was outside this qualification.

The final executable rechecked [41 founder-lineage results](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/release-founders/verified.tsv)
and [31 historical, warm and prior-assisted results](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/release-history/verified.tsv).
The [owner check](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/register.sh)
matches each named problem, original founder hash and checked tree total
before comparing the selected lower and upper owners to the target.
It returned 1 for the remaining misses. A malformed or incomplete table
would return 2. The archive's [checksums](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/SHA256SUMS)
cover the recorded inputs within the campaign, commands, outputs and
packages. The original founders and historical receipts live in their
separate archives and are pinned by the benchmark plans.
