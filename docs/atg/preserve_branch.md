# d10 from 624 to 625 by warm branching

The strongest verified interval changed from **624–629 to 625–629**. This step uses the existing version 6 split verifier. The research driver is Python with SciPy HiGHS. It creates a standalone receipt which the public Larch3 binary checks from the original source. No improved tree was obtained by this study.

## What survives

| Bank | Inequalities | Cost tested | Outcome |
|---|---:|---:|---|
| Q1 | 378,213 | 624 | Six exact assignments |
| cap-r0 | 378,573 | 624 | Same six assignments |
| U6 | 391,632 | 624 | Complete exclusion, two native certificates |
| mult0 | 417,271 | 625 | Exact assignment |
| mult1 | 440,774 | 625 | Exact assignment |
| join | 526,409 | 625 | 64 distinct assignments checked |
| target3 | 576,169 | 625 | All 64 join assignments fail |
| target4 | 577,814 | 625 | Replacement in 69 fitted nodes |
| direct | 594,910 | 625 | Replacement in 19 fitted nodes |
| meta | 597,957 | 625 | Direct assignment survives, another in 18 fitted nodes |
| push0 | 599,364 | 625 | Another distinct assignment in 18 fitted nodes |
| pair0 | 599,916 | 625 | Both meta and push0 assignments survive |

The earlier Z assignment missed four inequalities on Q1. Branch search found two replacement vectors on cap-r0, then single-site substitutions found another four. The first replacement changed 18 site coordinates by one unit each relative to Z. The old Z proof's 143 selected inequalities are all present in Q1. The 360 extra cap-r0 inequalities are rounded cuts, and the same six vectors satisfy them. Thus Q1 and cap-r0 have integer optimum 624.

The U6 LP reached about 623.596666. Two different exact split trees excluded cost 624. Substitution of all 64 later join assignments against U6 showed that every one satisfies it at 625. This fixes the U6 integer optimum at 625. An assignment consists of site excesses and occurrence counts. It need not describe a tree. The best verified tree remains at 629.

The [growth study](preserve_growth.md) and this search exchanged both exact integer assignments and numerical branch prices. Those decimal prices can violate omitted constraints. They serve only to propose new inequalities. These adaptive stages are dependent. Neither a count of excluded historical assignments nor an LP score alone determines the final record.

The distinction became visible a second time at cost 625. Target3 excluded **every one** of the 64 join assignments, with at least 205 violated rows per vector. Its successor target4 still admitted a replacement. Meta excluded the target4 vector by three inequalities and admitted the direct vector. The U6 proof transferred to meta with all 735 required rows, proving that the meta integer optimum is exactly 625. The extra rows at push0 excluded the direct vector again, but the new meta vector survived. Using that vector for branch order produced a further distinct replacement in push0. Both of these assignments survive all 599,916 pair0 rows. A useful follow-up would rank a proposed family by how much it raises the minimum *after* rerunning the replacement search.

## Search and evidence

* Start with the positive dual support of the preceding LP. Keep the 1,441 original columns. Of these, 667 site excesses carry unit cost and 774 block occurrence counts carry zero cost. Use the same simplex instance through trial splits, recursion and backtracking.
* Scan the complete immutable bank. Add at most 32 of the most violated rows per round, with at most three rounds before splitting a fractional solution. Integral proposals undergo further separation as necessary, followed by exact substitution against every integer row.
* When the working set grows, drop only rows whose slacks are basic and carry no appreciable price. Prefer retaining rows used by earlier duals or tight at the current solution. The 470-row target applies just before adding a new batch and never forces deletion of a nonbasic row. The compact U6 run had 8,409 row removals and zero reported basis invalidations.
* Probe both integer children of up to six columns closest to a half-integer on this common LP. Prefer the larger worst-child improvement, adding 0.22 times the other child's improvement. Clip both at the target plus a numerical margin. The previous witness orders the two children after the split is selected. It never removes an alternative. Keep a successful trial dual immediately, with its original row identifiers, even when those rows later leave the LP.
* Check the complete tree using [exact signed residuals over the inherited boxes](bundles_integer.md). Each leaf pays for every overloaded coordinate at its worst allowed integer value. This includes the zero-cost occurrences bounded by their structural bridges. Then extract the union of selected rows and their dependencies, recompute the tree from the final source and receipt using independent rational arithmetic, and separately require native acceptance.

The primary U6 proof has 79 leaves. Of those, 58 came directly from probes. The minimum leaf lower value is exactly 624.00056650073. The 703 directly used rows expand to 729 primitives and six rounded rows after dependencies. The native verification used 1,919,637,768 work and 20,256,132 peak bytes. The archived proof digest is `f7ee237e35486f169f386fb07acf23a82ac5abff07ff2b7ba050a6872623f3e7`.

## Matched U6 controls

After the initial discovery we crossed the candidate count with the working-set policy. Every trial used the same saved dual support, integer seed, batch size, separation count and search caps of 105,000 simplex pivots and 80 seconds. These are exploratory controls. The pivot cap was chosen after seeing the discovery run's cost. Both limits are checked between LP calls, so the last LP can pass the nominal limit. Loading, extraction and independent replay are separate. A pivot costs more as the working set grows, and the host throttled during the panel. This design does not establish a wall-time speedup.

| Candidates | Working rows | Peak rows | Nodes fitted | Full scans | LP pivots | Outcome |
|---:|---|---:|---:|---:|---:|---|
| 6 | Evict to 470 | 502 | 99 | 274 | 98,028 | 79 leaves, verified 625 |
| 1 | Evict to 470 | 502 | 202 | 558 | 105,089 | Pivot limit |
| 6 | Retain all added | 4,207 | 46 | 127 | 78,002 | 37 leaves, verified 625 |
| 1 | Retain all added | 5,409 | 105 | 258 | 104,965 | Time limit |

Both six-candidate runs closed the proof. Keeping all added rows yielded a smaller tree with 1,063 directly used rows. With dependencies that became 1,103 primitives and 14 rounded rows, requiring 2,043,063,750 native verification work. The bounded working set yielded fewer distinct rows across its larger tree. These observations motivate separate budgets for branch exploration and final receipt replay. The controlled compact rerun reproduced the same exact tree bytes.

## Reproduction

The archive is `../ogi-phylo-results/atg-preserve.NpNf9xFy/branch`. The inputs are the preceding bundles bank, the active study's d10 source and the growth snapshots in this phase. Use the shared research environment and a fresh output directory one level below the experiment root.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
T=$A/atg-preserve.NpNf9xFy
R=$A/atg-bundles.I7Sm4FPE
B=$R/release/install/bin/larch3
G=$T/growth
O=$T/reproduce-branch
mkdir -p "$O"
S=docs/atg/preserve_branch.py
P=docs/atg/preserve_branch_points.py
F=docs/atg/preserve_branch_transfer.py
python -B -m unittest discover -s docs/atg -p 'preserve_branch*test*.py'
python -B "$S" "$O" "$R/connect/cap-r0" "$R/connect/z-624.point" "$B" pilot --near --seconds 240
python -B "$S" "$O" "$R/connect/cap-r0" "$R/connect/z-624.point" "$B" prices --rounds 80 --keep 800 --probes 4 --seconds 60
python -B "$P" "$R/connect/cap-r0" "$O/cap-r0.points" "$O/pilot.point" "$O/prices.point"
python -B "$F" "$R/connect/q1" "$R/integer/z" "$O/cap-r0.points" "$O/q1-transfer.json"
python -B "$S" "$O" "$G/u6" "$O/pilot.point" "$B" u6 --near --seconds 360
python -B "$S" "$O" "$G/mult0" "$O/pilot.point" "$B" mult0 --near --target 625 --seconds 240
python -B "$S" "$O" "$G/mult1" "$O/prices.point" "$B" mult1 --target 625 --probes 4 --rounds 5 --seconds 180
python -B "$S" "$O" "$G/join" "$O/mult0.point" "$B" join --near --target 625 --seconds 260
python -B "$P" "$G/join" "$O/join.points" "$O/join.point" --target 625
python -B "$F" "$G/u6" "$O/u6" "$O/join.points" "$O/u6-transfer.json"
python -B "$F" "$G/target3" "$O/u6" "$O/join.points" "$O/t3-transfer.json" --screen
python -B "$S" "$O" "$G/target4" "$O/join.point" "$B" target4 --near --target 625 --seconds 48
python -B "$S" "$O" "$G/direct" "$O/target4.point" "$B" direct --near --target 625 --seconds 230
python -B "$F" "$G/meta" "$O/u6" "$O/target4.point" "$O/meta-transfer.json" --screen
python -B "$F" "$G/meta" "$O/u6" "$O/direct.point" "$O/meta-direct.json"
python -B "$S" "$O" "$G/meta" "$O/direct.point" "$B" meta --near --target 625 --seconds 115
python -B "$S" "$O" "$G/push0" "$O/meta.point" "$B" push0 --near --target 625 --seconds 115
python -B "$F" "$G/push0" "$O/u6" "$O/push0.point" "$O/push0-transfer.json"
(
  printf 'POINTS2 2 1441\n'
  tail -n +2 "$O/meta.point"
  tail -n +2 "$O/push0.point"
) > "$O/pair.points"
python -B "$F" "$G/pair0" "$O/u6" "$O/pair.points" "$O/pair0-transfer.json"
python -B docs/atg/preserve_branch_trials.py "$O" "$G/u6" "$O/pilot.point"
python -B "$S" "$O" "$G/u6" "$O/pilot.point" "$B" u6-all --tree "$O/u6-6-391632.json"
```

For receipt-only checks use `python -B docs/atg/bundles_integer_audit.py "$T/branch/u6" --binary "$B"` and the same command with `u6-all`. For deterministic extraction independent of numerical search supply `--tree "$T/branch/u6.json"` on the U6 generation command. The first archived runs used a cached sparse matrix for cap-r0 and rechecked every resulting vector against fresh Q1 and cap-r0 reconstructions. The commands above read the source banks directly. The saved `.npz` files include up to 128 advisory price vectors and paths per run. Machine load and HiGHS version can change which exploratory price vectors and witnesses are produced before a time cap.
