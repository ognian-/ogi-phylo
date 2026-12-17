# Which new projections travel between searches?

[Native implementation](../../src/topology_certify_growth.cpp) · [D10 joint refit](foundry_parity.md) · [D7 pair discovery](foundry_growth.md) · [Cross-checks](foundry_cross.py)

## Three native d10 searches with a common start

We continued the [same checkpoint](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/finish/) with the same checked premise, dormant catalog, active index and site hints. Each branch requested six exchanges with at most 1,024 offers per pass, up to 4,096 reactivations, basis carry, Devex and convergence. The direct branch exhausted offers in five scans. The insertion and deletion branch probes up to 30,000 neighbors per pass. The fragment branch holds back 100 slots per pass for direct exchanges and spends up to 30,000 extension checks per pass. The search received no weights or future challengers.

For each paid projection, fragment growth keeps a seeded subset, cycling through retention rates of 50%, 70% and 90%. It adds one representative site at a time, retaining the best extension for the next step even across a prefix with no immediate payoff. Every proposal uses a checked debit. The CPU column includes native search and internal verification. It excludes fresh external verification. The work column is in billions of native units. The runs shared the machine with other studies.

| Search | Scans | New rows | Active | Rational charge, decimal | Verified | Work | CPU s |
|---|---:|---:|---:|---:|---:|---:|---:|
| [Direct](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/direct/stdout) | 5 | 455 | 153 | 619.41754679 | 620 | 11.96 | 112.49 |
| [Fragments](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/regrow/stdout) | 6 | 4,593 | 157 | 619.51200647 | 620 | 27.51 | 351.79 |
| [Insert/delete](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/probe/stdout) | 6 | 2,245 | 150 | 619.95119282 | 620 | 40.42 | 465.08 |

The fragment arm spent 105,817 checks on 27 starts, offering 3,696 rows before direct exchanges. The neighbor arm spent 171,102 probes. The common pass cap leaves different work bills. All three are below the historical 621. Their value appeared when pooling proposals with another branch. Adding fragment rows raised that fit from 621.323042 to 621.451533 without violating any of five saved integer assignments. Adding insertion and deletion rows raised it to 621.584459 and excluded all five. Later connectivity pricing, paid-pair growth and rounding reached a verified charge of **621.7262259583**. The first 622 proof had already been found by the offline fragment search.

## Does the decisive d7 interaction also occur on d10?

We generalized the [subset DP](foundry_growth_pair.cpp) to both input sizes and triples of distinct positive-price focal sites. A pair has up to 16 distinct observed words. A triple has up to 64. One bit per word describes the still-open component at each subtree boundary. Cutting the child charges one forced split. Joining the child saves one unit minus the number of repeated words. When that saving is nonpositive the cut dominates, including for all future merges. For triples we store only masks reached during the recurrence. The driver independently recomputes the projected word count on every returned support with width at most 32.

[Transfer table](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/cross/transfer.tsv) · [Independent enumeration](foundry_growth_test.py)

* Repricing d7 reproduces all three prior proposal files byte for byte, including the unique remaining violation on the third assignment.
* Eight d10 assignments from successive searches cost 622 or 623 and each had 124 or 125 eligible focal sites. Over them, **62,375** singleton and pair checks and **2,503,870** triple checks produced zero violations, even before the width filter. The eight price vectors are related and need not satisfy subsequent banks. This tests each against the indicated family of projections only.
* The DP chooses which zero-price binary splits to include around the focal sites. Its objective counts distinct terminal words. It cannot see the extra cost of connecting those words, or interactions requiring other site classes, more focal sites or a different debit. Connectivity probes already improve many low-slack supports on d10. This is a reason to carry contact and distance information into the DP or to reprice its near misses before expanding to four focal sites.

## Reproduction

Run in the project root using the environment in [the main report](foundry_results.md). The first block checks the archive. The second repurchases the three searches in a fresh directory, using the same installed executable. The individual command files record all input hashes.

~~~sh
U=$(realpath ../ogi-phylo-results/atg-foundry.uqqJNBeF)
D=$(mktemp -d)
g++ -std=c++20 -O3 docs/atg/foundry_growth_pair.cpp -o "$D/pair"
python -B docs/atg/foundry_growth_test.py "$D/pair"
python -B docs/atg/foundry_cross.py "$U" --check
~~~

The cross-check uses the archived cross/pair binary. The fresh binary above can replace it in a copy of the archive. Its independent small-instance test enumerates every subset in 750 different focal comparisons, and checks 150 soft polytomies against exhaustive state subsets.

~~~sh
B=$(realpath ../ogi-phylo-results/atg-active.yHXtlBEJ/connect/finish)
L=$U/release/install/bin/larch3
for arm in direct regrow probe; do
  case "$arm" in
    direct) mode="" ;;
    regrow) mode="--regrow-connectors 30000 42 100" ;;
    probe) mode="--probe-connectors 30000" ;;
  esac
  python -B docs/atg/active_native.py "$L" "$B" "$D/$arm" "$B/bank.txt" \
    "--exchange-growth 6 1024 --connectors $mode --compact-out active.txt --reactivate 4096" \
    --active "$B/active.txt"
  for file in proof.txt bank.txt active.txt; do
    cmp "$U/release/$arm/$file" "$D/$arm/$file"
  done
done
~~~
