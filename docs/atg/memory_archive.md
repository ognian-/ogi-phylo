# Exact recovery from a dormant projection archive

The native d7 cold replay recovered the 4,247 certificate after admitting one recipe from 24,364 historical proposals. The sorted support at zero-based ordinal 11,613 was the only one violated by the surviving integer assignment. **81 proposals had a strictly larger fractional deficit.** Exact screening and fractional pricing answered different questions even after simplex convergence.

[Cold replay](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/archive/cold/stdout) · [Warm replay](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/archive/carry/stdout) · [Source and arithmetic checks](memory_archive_d7.py) · [Historical explanation](reach_bridge.md) · [Audit log](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/archive/audit.log)

## Recheck a pool before generating additional rows

The optional arguments follow any `--diversity` in `joint --widen-counter` and precede growth, carry and pricing options. A valid input receipt, an output checkpoint and the final points file remain required.

~~~sh
larch3 joint --widen-counter SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS \
  --bank-out NEW --bank-in OLD --archive CATALOG LIMIT --archive-out HISTORY \
  --carry --pivots 65536 --converge --points POINTS
~~~

Both the input bank and history output are optional. The first repack defines a pricing vector on the active bank. One archive pass follows. Selected rows are merged before fresh discovery, rebuilt by the ordinary hybrid checker and jointly repriced. Only accepted rows can retire points. Repeat on the next checkpoint to obtain a chronological sequence of signed responses.

The whitespace-delimited catalog contains site keys alone.

~~~text
DORMANT1 SITES COUNT
WIDTH SITE_1 ... SITE_K
~~~

Use one through one million entries, each with two through 32 strictly increasing one-based sites, at most 64 MiB total. LIMIT is zero through 65,536. Zero only observes the archive. Original ordinals are preserved at first occurrence. The hash table compares full keys on collision. A site set already present at equal or greater strength with equal positive coefficients is marked active, including equivalent weighted rows or cuts.

The [native implementation](../../src/topology_certify_archive.cpp) reconstructs the count of distinct words across every named tip and the fixed reference. A two-bit encoding of differences from the reference leaves unchanged tips at zero. Traversing only deviations and touched leaves avoids an all-tip scan for every projection. A hash hit requires equality of the complete packed word. Subtract one and the sum of singleton floors from the distinct count, clamping negative excess to zero. This last operation uses nonnegativity of the excess variables.

For every unique support, record signed deficits against each full POINTS2 assignment. Eligibility uses only the mask of points still feasible by exact integer substitution. Compute a separate signed LP deficit and require a positive margin over 1e-8 for LP eligibility. Order inactive positive-debit proposals by count of violated live points, summed positive exact deficits, decreasing LP deficit and then original order. POINTS1 provides only site hints, selecting LP-only mode for this scan. Unsupported occurrence normals, cuts and basis information remain in their original banks and receipts.

### History and persistence

A separate optional file, up to 256 MiB, preserves the pre-insertion responses.

~~~text
MARGINS1 SITES UNIQUE POINT_COUNT LIVE_MASK LP_CONVERGED
R ORDINAL DEBIT ACTIVE SELECTED HIT_MASK PRICE_BITS WIDTH SITE_1 ... SITE_K DEFICIT_1 ... DEFICIT_N
~~~

ORDINAL starts at zero in the raw input stream. Masks have the first assignment in the least significant bit. POINT_COUNT is zero for POINTS1. Signed values use debit minus activity. PRICE_BITS serializes the LP deficit's binary64 bits as an unsigned decimal integer. A nonconverged price remains advisory. Retired assignments keep their signed margins and cannot vote. SELECTED describes admission before refitting. It says nothing about final payment. Published proof files are ordinary receipts independently replayable without these sidecars.

Use [memory_archive.py](memory_archive.py) to carry dormant site sets forward and add native diversity discoveries from BANK1. Preserve the original bank and history snapshots to retain timing, point order and provenance. The converter reads explicit diversity primitives, MARGINS1, DORMANT1 or the historical JSON list of zero-based columns and debit. It drops all prices and debits.

~~~sh
python -B docs/atg/memory_archive.py NEXT 15585 HISTORY NEW
~~~

## d7 recovery

The replay begins at the 4,208 structural receipt and the 21,203-row bank immediately before the historical last discovery. The archived all-terminal additions were stored using 639 appended weighted premises. Their recipes were translated to native diversity records. All cleared integer rows, primitive ordinals and 512 cut recipes are preserved. The native decoder regenerates each row and requires a byte match. A surviving integer relaxation point costing 4,246 limits the original bank.

The four raw JSON pools yield 23,014 distinct rows, including 597 active ones. On the [diagnostic run](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/archive/finaldiag/stdout), three earlier assignments were retired on this bank after violating 607, 17 and two rows respectively. The current assignment remained live. The recovered row has signed deficits (+1,+1,−1,+1), covering only live bit 3. Scanning and serializing this four-point history took 15,688,990 metered units within the 2,101,919,751-unit one-pivot diagnostic. Its unconverged LP prices are excluded from ranking comparisons.

All three converged one-slot runs saw 146 LP-positive rows. The exact hit scored about one, ranking 82–146 at absolute tolerance 1e-8. Three rows scored about four. Any one-row LP maximum therefore leaves the 4,246 assignment feasible. The six-site row, with sites 3760, 5834, 6392, 7046, 10955, 11660, has debit 11 against payment ten. Its restoration excludes the assignment. The new bank differs only by that primitive and its recipe.

| Start and selection | Pivots | Native work | Checked packing | Verified floor |
|---|---:|---:|---:|---:|
| [Cold, LP alone](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/archive/lp/stdout) | 44,399 | 53,051,413,431 | 4,245.99999048 | 4,246 |
| Cold, live assignment | 47,941 | 63,231,857,367 | 4,246.01665140 | 4,247 |
| Previous WARM1, live assignment | 16,207 | 46,081,118,716 | 4,246.01665131 | 4,247 |

The two cold runs use no external weight or basis hints. Both see bit-identical LP deficits on all 23,014 supports. The LP control receives the same site values under POINTS1, disabling exact voting. Its maximum at ordinal 15,975 had eight sites and a debit of 11. The actual integer survivor paid all 11, and independent substitution confirms it survives all 21,204 updated rows. The comparison fixes the admission count, pivot limit and work cap. Actual work differed by 10,180,443,936 units. The warm comparison imports the checked 4,246 solution of the prior bank. All three preserve the simplex basis across insertion. The cold exact-hit run restored 1,085 basic variables including 37 at zero. An exploratory 16,384-pivot cold prefix had stopped at the prior receipt. A separate 1,048-variable external basis attempt failed native rational reconstruction. The 65,536-pivot allowance supported both complete cold fits. CPU contention differed, so the primary comparison uses charged work.

The original proof source tree scores 4,291. A [separate verified tree](reach_optima.tsv) attains 4,247 on the same observations. These runs reproduce the historical optimum. They do not predict the unseen row or establish gains on other datasets.

## Reproduction

The archived solver runs used the basic build. The final build also reports archive_work. Its four-point diagnostic produced byte-identical history and bank outputs. The checker recomputes every pool debit from the source, verifies all four historical points on their originating banks, checks the selected recipe and integer substitution, replays issued proofs in a fresh native process and cross-checks hybrid arithmetic in Python.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
Q=$(realpath ../ogi-phylo-results/atg-reach.AOhb4FEy)
M=$(realpath ../ogi-phylo-results/atg-memory.Vqv2L2c4)
L=$M/final/install/bin/larch3
python -B tests/topology_certify/archive_cli.py "$L"
python -B docs/atg/memory_archive_d7.py "$Q" "$M/archive" "$L"
python -B docs/atg/memory_archive_d7.py "$Q" "$(mktemp -d)/new" "$L" --issue
~~~
