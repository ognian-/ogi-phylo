# R13 · Reusing checked dependencies on d4

18 December 2026 · [R12 baseline](R12.md) · [Recipe transfer](../src/topology_certify_dependencies.cpp) · [Tests](../tests/topology_certify/dependencies.cpp) · [Run archive](../../ogi-phylo-results/larch3-r13.0nYf7N7K/transfer/)

**Deduplication cut producer work by 21.53% on the historical d4
merge while preserving all 353 positive payments. Adding fast pricing
raised the savings to 47.47%.** Independent replay of the
[deduplicated](../../ogi-phylo-results/larch3-r13.0nYf7N7K/transfer/d4/dedup.verify.json)
and [combined](../../ogi-phylo-results/larch3-r13.0nYf7N7K/transfer/d4/combined.verify.json)
proofs accepted 11,055–14,227. Both leave a gap of 3,172.

| Arm | Merged rows | Pivots | Pricing work, billions | Producer work, billions | Peak MB | Exact charge | LB |
|---|---:|---:|---:|---:|---:|---:|---:|
| R12 control | 95,056 | 9,027 | 75.761 | 100.737 | 238.59 | 11,054.37376191 | 11,055 |
| Deduplicate | 56,687 | 9,434 | 59.482 | 79.052 | 189.32 | 11,054.37376191 | 11,055 |
| Deduplicate + fast | 56,687 | 10,707 | 33.342 | 52.912 | 189.74 | 11,054.37376249 | 11,055 |

The [measurements](benchmark-r13-transfer.tsv)
show 34,543 duplicate primitives and 3,826 duplicate cuts. The transfer
appended 3,555 rows and dropped no unavailable dependencies. No extra
alias copies were needed. The index consumed 2,086,753 units. The smaller
bank saved 40.36% of the rows and 20.65% of peak memory under ordinary
pricing even though the solver took 407 more pivots. Verification stayed
at 841,306,561 units.

On the smaller bank, `--fast` recovered a 1,596-entry basis including
1,248 zero-mass entries. Full scans fell from 9,030 to 286. The solver
explicitly priced 16,177,698 rows across all scans, down 96.77% from
500,304,789. The 10,707 pivots include basis installation. The combined
run saved 33.07% of producer work relative to deduplication alone.
Verification used 841,422,637 units. The new charge is higher by
0.00000058, too little to change the integer bound.

The receipts have different digests because row positions changed. The
[payment audit](benchmark-r13-transfer-support.awk) expands each paid cut
into its primitive operands, compares incidence label multisets and keeps
each exact payment. The sorted signatures of the R12 control and the
deduplicated merge match. This includes all nine directly paid donor
recipes from [R12](R12-d4.tsv). Four had no payment in the donor, even
through cuts, and had no matching recipe on the receiving side. A
positive-payment filter would have removed those four ingredients.

Under fast pricing the proof paid 361 rows. Of those, 330 matched R12
recipes and 277 matched both recipe and exact payment. The
[combined audit](../../ogi-phylo-results/larch3-r13.0nYf7N7K/transfer/combined-support.tsv)
found seven of the nine R12 imports still paid at their original masses.
Of the four previously unpaid novel imports, the pair 85264 and the
four-block incidence 86151 survived. The triple 85503 and the five-block
incidence 86347 disappeared. These are R12 ordinals. The two packings
offer a useful test for future steering. Score predictions of downstream
use across several feasible repricings, since a single selected support
can miss substitutes. Neither receipt establishes that any individual
ingredient is indispensable.

## What changes during transfer

The optional `refit --mode transfer --deduplicate` indexes complete
recipes **after** translating the donor's block, weight and operand
references. It preserves all target ordinals within the primitive bank,
then adjusts every target cut ordinal, selected mass and basis hint for
the actual number of appended primitives. The donor map also includes
reused rows. The target's own repeated inequalities stay in place.

A hash hit only nominates a candidate. The comparison checks the kind,
debit or premise ordinal, and all labels. Incidences compare multisets of
(block, first tip) labels. Rounded cuts compare the divisor and the
multiset of (translated primitive, multiplier) pairs. All other label
sequences keep their order. A connector and a weight can yield the same
linear inequality and still have different recipes.

Each donor primitive referenced by a cut, generated cycle or generated
triple reserves a separate matching row. If all matches are reserved,
the importer keeps a separate copy. This conservative rule can retain
aliases used in disjoint cuts. It avoids building a quadratic conflict
graph and prevents coalescing two multipliers whose sum may reach the
divisor. The ordinary target builder reconstructs the resulting rows and
the checker verifies the exact packing. `dedup_work` counts index setup,
hashing, probing and full comparisons inside producer work.

## Controlled comparison

The target is [d4integrated](../../ogi-phylo-results/larch3-r12.SDetaCcP/d4integrated/),
the 53,132-row historically assisted result at 11,054. The donor is
[d4late](../../ogi-phylo-results/larch3-r12.SDetaCcP/d4late/), the
41,924-row native continuation at 11,039. Both descend from the same
38,079-row portfolio and share 964 blocks. The [R12 merge](../../ogi-phylo-results/larch3-r12.SDetaCcP/d4combined/)
priced all 95,056 rows. Its exact charge of 1,105,437,376,191 / 100,000,000
rounds up to 11,055. The upper bound is 14,227.

Each arm starts from the same two checkpoints with no feedback rounds.
The cap is 400 billion producer units plus 120 billion verification units,
4,096 MiB and 1,200 seconds. Producer work includes opening both premises.
Verification and prior searches are separate. The independent R12 verifier
receives only a copy of `source.pb` and `proof.txt`. The driver checks
source, observation, reference and proof digests, the exact reduced
fraction and its ceiling. All native calls run with an empty executable
search path. This measures a historically assisted merge. It cannot
establish autonomous acquisition of the target.

The control comes from the R12 archive. The new runs shared one logical
CPU with other jobs on a host with [variable clock speed](../../ogi-phylo-results/larch3-r13.0nYf7N7K/transfer/frequency.log).
Deduplication alone took 576.84 seconds and the combined arm took 879.27
seconds, compared with 169.02 seconds for the archived control. These
runs measure charged work. Wall-time speedup and the separate contribution
of fast pricing on the larger bank still need paired trials.

## Reproduction

Run [the driver](benchmark-r13-transfer.sh) from the research repository.
Use an unused output path. The default runs deduplication alone, both
accelerators, fast pricing alone, then the unchanged path. Select any
subset by adding arm names. The `reference` arm replays only the archive.

```bash
R=../ogi-phylo-results/larch3-r12.SDetaCcP
S=../ogi-phylo-results/larch3-r13.0nYf7N7K
taskset -c 6 publication/benchmark-r13-transfer.sh "$S/core/larch3" "$R" /tmp/d4-transfer dedup combined
```

For the optional support audit, compare payments only after verifying the
common prefix. It fixes the premise catalogues behind the weight and block
ordinals. The checks below use the already replayed receipts from the run
archive. The two R12 tables are pinned in the same R12 checksum manifest.

```bash
set -euo pipefail
export LC_ALL=C
H=$S/transfer
out=$(mktemp -d)
(cd "$R" && grep -E '  \./d4(audit|payments)\.tsv$' SHA256SUMS | sha256sum --check)
for arm in d4combined dedup combined; do
    proof=$H/d4/$arm-proof/proof.txt
    sed '1d; /^topology_certify_hybrid S /,$d' "$proof" > "$out/$arm.prefix"
    awk -v signature="$out/$arm.rows" -f publication/benchmark-r13-transfer-support.awk \
        "$R/d4audit.tsv" "$R/d4payments.tsv" "$proof" > "$out/$arm-support.tsv"
    sort "$out/$arm.rows" | sha256sum
done
cmp "$out/d4combined.prefix" "$out/dedup.prefix"
cmp "$out/d4combined.prefix" "$out/combined.prefix"
cmp "$out/d4combined-support.tsv" "$out/dedup-support.tsv"
comm -12 <(sort "$out/d4combined.rows") <(sort "$out/combined.rows") | wc -l
comm -12 <(cut -f1 "$out/d4combined.rows" | sort) <(cut -f1 "$out/combined.rows" | sort) | wc -l
```
