# What an exact projection buys on d7

A stronger price and a different set of charged sites have different effects. In this d7 replay, 93 stronger prices still admitted the common integer challenge. Three substitutions of observationally equivalent sites eliminated it. **All controls verified 4,245**, below the established optimum of 4,247. The challenger costs 4,246. Its elimination removes one obstruction without proving that every competing assignment or topology pays more.

[CLI and resource limits](../../README.public.md#extend-a-verified-certificate) · [Native selection](../../src/topology_certify_tighten.cpp) · [Recipe checks](../../src/topology_certify_hybrid_rows.cpp) · [Alias search](../../src/topology_certify_growth.cpp) · [Tests](../../tests/topology_certify/networks_cli.py)

## Native methods

**Network exclusion.** Consider the distinct observed words on a support, including the reference. Expand multichange edges into unit changes, then identify equal words. A tree of score at most L on D distinct words must admit a connected unit graph with at most L − D + 1 additional words. Connectors touching every component can still leave this graph disconnected. A complete negative decision for this budget therefore raises the checked floor L to L + 1. Repeat until a network is possible or a limit intervenes. A failed search at an incomplete level has no evidentiary value.

With `--connectors --networks WIDTH LIMIT WORK`, Larch3 considers supports with three to twelve components at the checked floor and at most ten additional words. It orders them by smallest nonnegative slack on the current points, then ordinal. Exact full points are screened against the whole current bank before ranking. Probes spend a common count allowance across batches and a separate local work limit per projection. The global work, memory and elapsed limits remain binding. The projected rows are reconstructed again for every probe. If the local limit is reached, only previously completed exclusions count.

The `P 7` recipe stores the stronger integral excess in the same site coordinates. Import checks it from the observations and reruns the decision at **each** intervening floor. Rounded cuts retain their multipliers and receive recomputed right sides. A paid projection is written as an ordinary weighted v5 row. The [weighted verifier](../../src/topology_certify_weighted_plan.cpp) knows nothing about probe scheduling, checkpoints or the new recipe.

**Equivalent representatives.** Site partitions are unchanged by renaming alleles consistently within a column. Match complete named patterns with the reference assigned state zero. Hashes only locate candidates. Compare all deviations and canonical states on a hit. For any one full challenger, a support charging a given pattern k times can use its k least costly distinct representatives. This minimizes its price over all such substitutions. Each site still has its own global capacity. The original and proposed rows can therefore participate differently in a packing.

`--equiv LIMIT` performs this scan once on the current all-terminal projections before the first solve. It offers only strict violations on live `POINTS2` vectors and revalidates the resulting rows from scratch. Site ordinals break ties. At a fixed challenger, moving one debit to another occurrence of a pattern may be decisive even when the genotype geometry is identical.

## Matched experiment

All five controls use the same historical [wider snapshot and challenge](active_growth.md), 71,086 inequalities, 1,038 initially active rows, and a 4,208 structural premise. Each uses one restricted Devex solve with 8,192 pivots, zero additional discovery rounds and no external warm restart. Every run reached its numerical pivot limit. Compare the checked charges, without inferring an ordering of fully optimized relaxations.

| Intervention | Stronger prices | Added rows | Challenge survives | Checked charge | Native work |
|---|---:|---:|:---:|---:|---:|
| [Unchanged](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/base/stdout) | 0 | 0 | Yes | 4,244.27020645 | 12,795,958,233 |
| [Two million units per support](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/growth/target/stdout) | 85 | 0 | Yes | 4,244.27020645 | 13,261,849,774 |
| [Six million units per support](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/deep/stdout) | 93 | 0 | Yes | 4,244.27020645 | 13,537,017,269 |
| [Equivalent sites](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/alias/stdout) | 0 | 3 | No | 4,244.79782367 | 12,322,190,014 |
| [Two million plus equivalent sites](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/growth/equivalent/stdout) | 85 | 3 | No | 4,244.79782367 | 12,788,595,085 |

Both network budgets tried all 1,308 eligible rows. Raising the budget reduced local work interruptions from 102 to 44. Three searches reached internal caps at either budget. Each successful increase was one unit. The six-million run’s bank replayed byte for byte with probing disabled, forcing reconstruction of all 93 network prices. None of the 93 rows belonged to the initial active set. Since none excluded the challenger, integer recovery also left them dormant. The network runs emitted the same receipt as the unchanged control. The two equivalent-site runs also emitted identical receipts. These are restricted fits with the historical active index. A full refit could assign different weights to the upgraded rows.

The substitution search examined 51,102 projections. The challenge pays one at site 14 and zero at its equivalent site 17. Replacing the former with the latter excludes the challenge by one in each of three tight supports, at zero-based primitive ordinals 45,235, 48,566 and 68,553. Their widths are 9, 9 and 13. Native tie breaking additionally maps 5,444 to 1,001 on the first and 11,861 to 2,879 on the second at equal prices. This detail matters when comparing against variants that change only strictly cheaper sites.

## What if all 93 supports are active?

To isolate the effect of working set selection, force all 93 repriced rows into both masks. The two expanded sets contain exactly the same 1,131 ordinals. Reconstruct the bank and solve with the same pivot cap. Separately, bound the best attainable fractional packing on each set from both sides with exact arithmetic. A feasible packing supplies the lower endpoint. A feasible cost assignment supplies the upper endpoint for this linear program only.

| Working set | Native charge after 8,192 pivots | Verified integer lower bound | [Rational interval for the LP optimum](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/values.json) |
|---|---:|---:|---:|
| 1,038 original | 4,244.27020645 | 4,245 | [4,244.8674807737, 4,244.86748105645] |
| [1,131 original prices](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/forced-base/checked.json) | 4,239.17145019 | 4,240 | [4,244.8674807669, 4,244.86748105637] |
| [1,131 network prices](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/forced-deep/checked.json) | 4,243.65916150 | 4,244 | [4,244.8674807665, 4,244.86748105636] |
| 1,041 with substitutions | 4,244.79782367 | 4,245 | [4,244.8677596625, 4,244.86775994375] |

At the pivot limit, network pricing appears to gain four integer points within the larger set. Yet the LP optimum can improve by at most **0.00000028946**. The different prices changed what the numerical solver accomplished within its budget. The three substitutions yielded a genuine LP increase between **0.00027860605 and 0.00027917005**, a small fraction of the 0.52761722 observed gain in the bounded solve.

The [fixed-weight calculation](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/forced.json) gives a second way to see the effect. The 4,244 receipt paid for four upgraded projections. Each gained one unit, and no cut changed. Their combined weight was 0.05715367. Holding the weights fixed and reverting the prices preserves all capacity constraints. The charge becomes 4,243.60200783 and still rounds up to 4,244.

Finally, reuse one checked packing from the original 1,038-row fit as a [common restart](foundry_native_active.py) on both 1,131-row sets. This packing uses 964 rows, none of the 93 additional ones. Both [original](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/warm-base/checked.json) and [upgraded](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/warm-deep/checked.json) fits verified 4,245 from the same charge of 4,244.8674807737. Their proof files were byte identical. The single-pivot runs still consumed 20,540,844,482 and 20,604,278,829 native work units, excluding the offline packing. All six modular DP attempts in each run were incomplete. This establishes that retaining the previous packing protects the verified endpoint here. To reduce work, measure how often the solver evaluates exactly the same packing twice, once on import and again after solving. Any reuse would need to check the bank, selected ordinals and rational masses.

The [historical half-integral cover](../../../ogi-phylo-results/atg-active.yHXtlBEJ/growth/wider/cap-full.json) of value 4,245 still satisfies every inequality in the full original bank, every increased debit and the three new rows. Consequently even an unrestricted fractional packing on this union cannot cross 4,245. This ceiling applies to these inequalities. More separation or integer cuts can change it.

## Checks and replay

The tiny regression enumerates binary trees on each disjoint five-tip group. Each group has six distinct words including the reference. The contact and distance floors allow seven steps, while the connected network and the independent optimum require eight. One probe raises the combined bound from 14 to 15. Two reach 16. Tests cover stale points, a limited probe, a global work stop, rounded dependencies, malformed prices, index binding, renamed alleles and standalone verification after deleting the sidecars.

The [previous release](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/install/bin/larch3) predates the new recipe. It [accepted both detached receipts](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/legacy/verify.stdout) as v5 with the original upper endpoint 24 and UA cost zero. It also [verified the d7 receipt paying for four network projections](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/legacy-d7/verify.stdout), reporting 4,244 against the source tree's 4,291. The separate historical witness costs 4,247.

The [audit](foundry_native.py) checks the source, masks, commands, row changes, exact challenger, canonical substitutions and detached verifier output. The [ledger](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/native/verified.json) deduplicates identical receipts. Use the archived binaries for matching work counts.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
F=$(realpath ../ogi-phylo-results/atg-foundry.uqqJNBeF)
L=$F/native/combined
python -B tests/topology_certify/networks_cli.py "$L"
python -B docs/atg/foundry_native.py "$F"
python -B docs/atg/foundry_native_active.py "$F/native" --check
python -B docs/atg/foundry_native_active.py "$F/native" --warm --check
python -B docs/atg/foundry_native_active.py "$F/native" --report --check
for test in legacy legacy-d7; do
  (cd "$F/native/$test" && sha256sum --quiet -c SHA256SUMS && \
    "$F/../atg-active.yHXtlBEJ/release/install/bin/larch3" --script-mode submission --script verify.l3)
done
cd "$F/native/deep"
tmp=$(mktemp -d)
"$L" joint --widen-counter source.pb prior.txt "$tmp/proof" 16 24000 0 \
  240000000000 4294967296 440000 --bank-out "$tmp/bank" --bank-in bank.txt \
  --pivots 1 --points points.txt
cmp bank.txt "$tmp/bank"
~~~

To issue new controls, run the [trial driver](foundry_growth_native.py) from the checkout with a fresh destination below the archive root.

~~~sh
D=$(mktemp -d "$F/repeat.XXXXXXXX")
cp "$L" "$D/combined"
python -B docs/atg/foundry_growth_native.py "$D" "$L" base --point
python -B docs/atg/foundry_growth_native.py "$D" "$L" alias --point --equiv 65536
python -B docs/atg/foundry_growth_native.py "$D" "$L" deep --point --connectors --networks 32 100000 6000000
python -B docs/atg/foundry_growth_native.py "$D" "$F/native/networks" target --point --connectors --networks 32 100000 2000000
python -B docs/atg/foundry_growth_native.py "$D" "$L" both --point --connectors --networks 32 100000 2000000 --equiv 65536
python -B docs/atg/foundry_native_active.py "$D" --stage
python -B docs/atg/foundry_native_active.py "$D"
python -B docs/atg/foundry_native_active.py "$D" --warm
for mode in base deep; do
  python -B docs/atg/foundry_growth_native.py "$D" "$L" "forced-$mode" --base "$mode" --active forced --point
  python -B docs/atg/foundry_growth_native.py "$D" "$L" "forced-$mode" --check
  python -B docs/atg/foundry_growth_native.py "$D" "$L" "warm-$mode" --base "$mode" --active forced --point --warm --pivots 1
  python -B docs/atg/foundry_growth_native.py "$D" "$L" "warm-$mode" --check
done
python -B docs/atg/foundry_native_active.py "$D" --report
~~~
