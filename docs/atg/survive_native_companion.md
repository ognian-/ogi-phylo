# Minimum donor sets for one named parent

`larch3 companions` finds the fewest complete donor vectors needed to expose prescribed choices and entire tracebacks under existing physical parent labels. It can handle multiple simultaneous tracebacks, multiple new choices in one slot and more than two alternatives per slot.

The result concerns **one local union of Cartesian products**. It assumes that the writer only adds choices, a donor selects exactly one value per slot at one label, and slots at that label combine independently. A slot value must identify a compatible child realization for the intended traceback. If a deeper subtree still needs a compatible label or two slots compete for a shared resource, the local result alone does not establish feasibility. The minimum is a count of donors. It provides no global parsimony bound.

## Running the command

Save this [two-slot example](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion-native/pressure.txt) as `pressure.txt`.

```text
c2 2 2 2 1
1 0
1 0
1 1
1 1
0 2 0
1 0 1 0
0 1 1 1
```

```sh
larch3 companions --input pressure.txt --work 100000000 --memory-mib 64
```

Label 0 starts with only `[0,0]` and label 1 with only `[1,1]`. The two targets require `[1,0]` at label 0 and `[0,1]` at label 1. Each needs a different transfer into slot 0. A further request for value 2 in slot 0 needs a third donor, whichever label receives it.

The result has `minimum=3`, `assignments=[0,1]`, `request_labels=[0]` and `donors=[[0,1,0],[0,2,0],[1,0,1]]`. The first entry of each donor is its physical label. The remaining entries give its slot choices. The two labels receive `counts=[2,1]` donors. The three distinct additional label, slot and value triples give `new_rights=3`. Only one choice was globally new.

## Input and output contract

The input must be a nonempty regular file. Separate tokens by spaces, tabs or line breaks. Numeric fields are unsigned decimal integers through 4,294,967,295. Slots and labels start at zero. Choice IDs are local to a slot.

1. The header is `c1 S L T R` or `c2 S L T R`. The numbers are slots, existing physical labels, full targets and requests. Both `S` and `L` must be positive. Empty request and target lists are allowed.
2. Give `L × S` installed sets in label-major order, with slots increasing within each label. Each set is `n v1 ... vn`, nonempty and strictly increasing.
3. Give `R` distinct requests as `slot value`. Each must be absent at **every** existing label of this slot.
4. Give `T` complete target vectors of length `S`. Every entry must be installed somewhere in that slot or explicitly requested.

In `c2`, append a label set `k label1 ... labelk` to **each request and each target**. Labels must be strictly increasing and in range. A zero count means all labels. Each request must be exposed at some permitted label. Every slot of a target must be jointly attainable at one permitted label. An alternative may also occur elsewhere. The simpler `c1` format omits the label sets and allows all labels.

The JSON response lists the witnessing labels in input order. By default assignments are selected lexicographically among minimum solutions, first by target and then by explicitly constrained request. Unconstrained requests use any compatible exposure. The solver checks every demand against the emitted donor vectors. It reports charged `work`, `search_nodes` counting attempted label assignments, and `peak_bytes` including the charged input mapping and owned dynamic storage.

| Exit code | Meaning |
|---|---|
| 0 | Exact optimum and valid donor vectors, possibly zero donors |
| 3 | Capped, with `minimum=null` and no donor plan |
| 2 | Invalid input, I/O failure or internal consistency error |

The defaults are 100 million work units and 64 MiB. The memory setting accepts 1–4,096 MiB. The positive work limit must be below the maximum unsigned 64-bit integer. Check the exit status before accepting any output.

## Why the count is exact

Fix one witnessing label for each target and each request with a nonempty label list. Write \(D_{hs}\) for the **distinct** values those demands still need at label \(h\) in slot \(s\), after removing choices already installed there. Let \(U_s\) contain the remaining unrestricted requests in slot \(s\) that no such deficit already supplies. Then the exact count for that assignment is

\[
N=\max\left\{
   \sum_h\max_s |D_{hs}|,\quad
   \max_s\left(\sum_h|D_{hs}|+|U_s|\right)
\right\}.
\]

The first term counts compulsory donor rows at separate labels. The second counts seats required in a common column. A single donor has one seat per column. Both are necessary.

To attain the bound, allocate \(\max_s |D_{hs}|\) rows to each label, placing surplus rows at label zero. Fit each local deficit set into its own column in its label's rows. In each column the second bound leaves enough free seats for every unplaced global request. Those requests can go anywhere. Fill the remaining seats from the first assigned target at that label, or from locally installed choices when no such target exists. This last step introduces no extra physical rights.

The [native implementation](../../src/larch3_companion.cpp) searches only the label assignments. Adding an assignment can raise a local maximum. A newly covered unrestricted value converts a reserved global seat into a local seat without decreasing total column demand. Both bounds therefore hold for every completion of a partial assignment. The search tracks the distinct deficits during iterative depth-first traversal and rolls them back on return. A branch that cannot beat the first best solution can be skipped. A plan reaching the maximum number of requests in any single slot is already minimal. The search can still be exponential in the number of demands requiring independent label choices.

## Minimize labelled product volume

`--volume-extra 0` first proves the minimum count \(N\), then selects the lowest-volume plan with \(N\) donors. `--volume-extra 1` permits up to \(N+1\) donors. The second pass minimizes

\[
 V = \sum_h\prod_s |I_{hs}\cup D_{hs}|,
\]

where \(I_{hs}\) is the original installed set. Each physical label contributes separately, including overlaps. This is a local measure of the number of combinations available to the chart. The actual work also depends on profile reduction, and the score of a later search may depend on combinations left out of the selected plan.

For example, suppose two physical labels each have only choice 0 in four slots. Request choice 1 in every slot. One donor exposes all four choices at one label and yields \(2^4+1=17\) combinations. Two donors can split the choices into two pairs and produce \(2^2+2^2=8\).

Every request now has an explicit assignment, including those with unrestricted placement. Assigning additional demands never lowers the current volume or the count bound. The solver prunes by both bounds and skips alternative witnesses when an eligible label already covers the full demand. This is safe because extra writes cannot reduce volume. Any useful write is needed by some remaining demand and can be added when that demand is processed. At a complete assignment, all global requests are covered, so the sum of local maxima suffices. The construction uses exactly the required rights.

On equal volume the solver prefers fewer donors, keeping the original plan on a full tie. For a strict improvement it processes demands in decreasing number of entries, then by increasing number of eligible labels, keeping input order within each tie with targets first. It visits labels in ascending order, assigns each slot's new values in sorted order and fills spare positions with the smallest locally installed choice. It checks the resulting volume directly from the donor vectors.

`minimum` remains the proved minimum count, while `placed` gives the number actually used. `before_volume` describes the count-only plan and `volume` the returned plan. `refine_nodes` counts visited second-pass states and `refine_work` is part of total `work`. Both passes share the same memory and work limits. Any work or memory cap or unsigned 64-bit volume overflow returns code 3 without a plan. The default count-only solver does not compute products and is unaffected by volume overflow.

The [native cross-check](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion-native/volumes.tsv) matched all 1,504 ordered donor plans from the [Python implementation](survive_companion_volume.py). It ran two ceilings on 720 small cases and 32 joint ternary instances. The 32 ternary inputs produced the following totals. Work includes the initial minimum count search and final validation.

| Donor ceiling | Total volume | Instances reducing volume from the count-only plan | Extra donors used | Solver work |
|---|---:|---:|---:|---:|
| Count-only plan | 550,157 | — | 0 | 47,343 |
| Minimum | 306,575 | 17 | 0 | 115,314 |
| Minimum plus one | 19,585 | 32 | 31 | 259,522 |

## Extra restrictions on individual writes

A writer may permit only certain additional values for each label and slot. The same solver applies when these permissions are independent and installed choices remain available. Precompute the label list of each target or request by intersecting its original list with the labels where **every** needed entry is already installed or writable. Pass each resulting nonempty list explicitly in `c2`. An empty intersection proves infeasibility and must be rejected before serialization because `k=0` means unrestricted.

Every valid constrained plan must have such witnesses. Conversely, every deficit inserted for an explicit list is writable, and all filler values are either installed or part of these deficits. Thus the reduction preserves both feasibility and minimum count. The [reduction script](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion-native/write_reduction.py) checks the returned vectors against the original write permissions.

## Validation and limits

- The [public CLI test](../../tests/topology_certify/companion.py) exhaustively enumerates donor sets on 50 seeded small inputs and several explicit cases. It checks assignment ties, one-unit-short work budgets, memory exhaustion, malformed files, 71 labels and 80 requests in one slot.
- Across the [independent breadth-first checks](survive_companion_check.py), all [720 ordinary cases](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/cross.tsv) agreed with the native minima. The [180 write-restricted cases](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion-native/write_reduction.tsv) yielded 60 correctly excluded inputs and 120 matching exact native solutions after reduction.
- For actual TREE submission the [physical driver](survive_companion_trials.py) assigns genomes, writes protobufs, submits donors and checks the resulting physical chart. The [96 ternary trials](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/native.tsv) exercise that additional step. The standalone command returns the local plan only.
- In the [larger stress inputs](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion), 16 slots and nine targets took [280,344 charged units](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion-native/stress-16.json) for the exact six-donor optimum. Cases with 64, 128 and 512 slots and 32, 100 and 128 targets respectively exhausted the 100-million-unit cap. In larger studies, keep the distinction between a checked feasible plan and a proved minimum.
