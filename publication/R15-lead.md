# How d4 found the late incidence rows

On the frozen d4 opening, **four consecutive calls to the native incidence
separator reproduced the 296 incidence admissions in order**. All 21 incidence
rows that first received positive mass in the fourth recorded fit were among
them. The separator used one price vector, one slate and no intermediate fits.
The important state was each paid parent's position in the ranked list of
single-block extensions. Changing the pass number alone repeated the opening.

This is a retrospective test on a selected success. We knew which fit improved
and chose the four-call horizon accordingly. The extraction rule includes the
entire unique incidence menu over those calls. It does not select by later
admission, payment, row identity, or historical score.

## Inputs and comparison

The R15 archive is `~/github/ogi-phylo-results/larch3-r15.yQd8R5mf`.
The original trace `growth/d4-more/HISTORY.tsv` starts from `growth/d4-base`.
Its opening F0 and subsequent fits F1 through F3 maintained a packing of
788232542/71358 with ceiling 11,047. F4 reached 1104824043889/100000000
with ceiling 11,049. Of 2,860 additions across all generators, 296 were
incidence rows.

[The native probe](benchmark-r15-lead.cpp) reopens and checks the base proof
and discovery state. It reads only F0 price bits and positive payments from
a separate text file. The original extraction stopped before F1. The
subsequent standalone `growth/d4-frozen` run produced a **byte-identical**
input file (SHA-256 `09b1265eceb4767390b9c53f0dbb19b49e3525d144c5de48236ef2c96b120a09`).
The driver now reads that single-frame run. It supplies 12,951 prices and 370
payments. Visiting paid rows and 21 operands of paid cuts gives 176 incidence
seeds with 168 distinct block sets. No new seeds or prices enter later calls.

The probe calls [discover_widen](../src/topology_certify_widen.cpp) with
width 16, 12,000 groups, 1,500 emissions, stratified search and the usual
bootstrap from paid widths. The incidence lease is 900,000,000 work units per
call. All five persistent calls exhausted it. The table counts exact debit
and ordered block/tip labels. The last column compares only to the 21 new
positive F4 rows. Fresh counts against F0 can include repeats across calls.

| Call | Pass | Raw offers | Fresh vs F0 | First seen in this sequence | Paid F4 hits |
|---:|---:|---:|---:|---:|---:|
| 1 | 39 | 262 | 4 | 4 | 0 |
| 2 | 40 | 262 | 15 | 12 | 0 |
| 3 | 41 | 262 | 94 | 92 | 0 |
| 4 | 42 | 323 | 188 | 188 | 21 |
| 5, diagnostic | 43 | 276 | 160 | 158 | 0 |

Fresh queues at passes 39 through 43 each emitted the same 262 offers in
the same order and recovered none of the 21 targets. Keeping the queue and
fixing the pass at 39 retained all 21 hits on call four.

## Which state mattered?

The paid-width bootstrap starts at stage 5, already at width 16. The lease
expired during the traversal of active parents, before the later routines
that use the pass number. The native queue visits parents in turn. Each
visit can try one fresh block in descending order of summed conflict rank,
an overlapping parent and a pair among the top 25 blocks. Ties in the
single-block order favor more distinct patterns, then lower ordinal.

To isolate the useful state, copy the paid parent list and index after three
calls at pass 39. Reset the queue position, generation and all per-parent
positions except one family. A separate control retains the opening parent
list with every position zero. Each row still runs the full separator.

| Positions retained | Fresh vs F0 | Exact F4 admissions | Paid F4 hits |
|---|---:|---:|---:|
| All reset | 4 | 0 | 0 |
| Single-block extensions | 212 | 186 | 21 |
| Ranked pairs | 6 | 2 | 0 |
| Overlapping parents | 14 | 0 | 0 |
| All positions and queue state | 188 | 188 | 21 |

Uniform zero-based single-block starts of 64, 72, 80 and 88 on the opening
parent list recovered 7, 10, 21 and 17 targets, respectively. These offsets
are exploratory. They suggest testing rank intervals prospectively across
other openings. A hit from offset 80 does not justify using that constant
in production. The result establishes sufficiency of the single-block cursor
state here. A wider group can also emit a subset, so it does not identify a
unique generating path per row.

## Catalogue and work

[The catalogue builder](benchmark-r15-lead-bank.awk) uses only the frozen
catalogue, its single-frame history and the unscreened offers from calls one
through four. It reconstructs the mapping from ordered occurrence labels to
private columns from original incidence rows, rejecting absent or conflicting
mappings. It drops exact duplicates against F0 and earlier offers and inserts
the remaining rows before the old cuts. The catalogue grows from 48,722 to
49,018 primitives with 3,859 cuts unchanged. The SHA-256 of `lead/BANK1` is
`27b5df27ab9796a75c424e700918623b85520031f2a469d853569f2b009f5dab`.

The driver seals the catalogue and offers before [scoring](benchmark-r15-lead.awk)
against the later trace. This also checks the entire ordered sequence of new
incidence identities against F1 through F4. The production `refit --append`
independently reconstructs the supplied rows and checks the catalogue.
The [subsequent checked fit](R15-carry.tsv) reached 11,049 with 16 positive
new rows, of which 15 match the historical cohort. Its packing is smaller
by 11/100000000. Regeneration and pricing are distinct tests. An exact
identity match alone establishes no bound. This recovers the native d4
endpoint and leaves the stronger [11,055 historical result](R15.md) intact.

| Step from d4-base | Work | Additional verification work |
|---|---:|---:|
| Standalone F0 and catalogue | 10,523,882,639 | 841,469,997 |
| Probe opening and replay | 9,087,507,412 | included |
| First four incidence calls | 3,600,000,000 | — |
| Checked append and fit | 21,482,959,538 | 841,570,621 |
| **Total** | **44,694,349,589** | **1,683,040,618** |

These are native meter counts for reconstructing the four-call path.
Offline parsing, seed extraction, catalogue formatting and file handling
outside the native meter are uncharged. This excludes separate diagnostic
calls and the original experiment used to choose the horizon. The main probe
also runs five diagnostic calls costing 4.5 billion additional work units.
The cursor ablations separately repeat intake and run twelve calls. Their
individual charges are in `lead/cursors/sweeps.tsv`. The same-version
four-round control consumed 46,348,220,145 work plus 841,588,124
verification. Reopening the input three times limits the saving. A native
trial could keep the checked state in memory from the opening through the
final fit. No wall-time comparison is implied.

## Reproduction

Use the release Ninja build with its static libraries, Bash and GNU awk.
`E` is the R15 archive root, `BUILD` the build directory and `OUT` a new
directory. The four-call producer requires only `growth/d4-base` and
`growth/d4-frozen` inside the archive. To recreate the latter in a fresh
archive, run the first line of the archived `d4-frozen.cmd` with `E` set.
The fit uses `refit --fast --history --catalog` on d4-base without rounds.
The producer finishes without opening a later trace or running a control.

```bash
publication/benchmark-r15-lead.sh "$BUILD" "$E" "$OUT" run produce
(cd "$OUT" && sha256sum --check SHA256SUMS)
```

For the separate diagnostic runs, include the reference `growth/d4-more`
and use the following commands after producing the four-call catalogue.

```bash
publication/benchmark-r15-lead.sh "$BUILD" "$E" "$OUT/main"
publication/benchmark-r15-lead.sh "$BUILD" "$E" "$OUT/cursors" run cursors
cmp "$OUT/BANK1" "$OUT/main/BANK1"
(cd "$OUT/main" && sha256sum --check SHA256SUMS)
(cd "$OUT/cursors" && sha256sum --check SHA256SUMS)
```

The archive uses `lead/` for the main diagnostic, `lead/cursors/` for the
ablations and `lead/produce/` for the standalone reproduction. It holds
the native calls in `sweeps.tsv`, all offers in
`offers.tsv`, exact hits by target in `targets.tsv`, and summary counts in
`recovery.tsv` for the diagnostics. Executable hashes differ because
the modes were added in stages. The code hashes in the diagnostic
manifests identify the final collection scripts and combined source.
The archived `d4-carry.cmd` fits the full unscreened catalogue
against the original d4-base using the final native executable.
