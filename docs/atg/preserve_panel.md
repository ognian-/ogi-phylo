# Buying the shared pair first on fresh starts

**Opening fewer starts helped at 256M. The extra benefit of the spectral residual remains uncertain.** On the same 64 founders it saved 63 points against buying all four starts and continuing the two cheapest, with a paired interval of 30 to 100. Its eight-point gain over the fixed pair had an interval of −24 to 42. The [forecast analysis](preserve_race.md) separates the opening and survivor decisions.

## Held comparison

Each entry sums the best published upper score across the 64 founders. Lower is better. The primary comparison assigns 256 million native work units to each founder. The last two columns allow that route to finish, including the cost of abandoned starts.

| Policy | 64M | 128M | 256M | 512M | Uncapped | Bill in billions |
|---|---:|---:|---:|---:|---:|---:|
| Shared only | 20,335 | 19,179 | 19,005 | 18,937 | 18,932 | 8.92 |
| Shared, 20 jobs | 20,335 | 19,176 | 19,002 | 18,934 | 18,926 | 14.08 |
| Compensation only | 20,581 | 19,967 | 19,085 | 18,955 | 18,949 | 9.36 |
| No donor only | 21,129 | 20,253 | 19,074 | 19,011 | 18,982 | 10.03 |
| Independent labels only | 20,431 | 19,217 | 19,110 | 18,965 | 18,959 | 9.26 |
| Price, previous order | 21,207 | 20,354 | 19,018 | 18,920 | 18,875 | 23.02 |
| Price, shared first | 20,473 | 19,332 | 18,999 | 18,905 | 18,875 | 23.02 |
| Fixed shared and compensation | 20,449 | 19,211 | 18,944 | 18,893 | 18,862 | 16.89 |
| Linear | 20,335 | 19,165 | 18,946 | 18,853 | 18,873 | 12.04 |
| Residual spectral | 20,365 | 19,151 | 18,936 | 18,846 | 18,857 | 12.87 |
| Shuffled residual | 20,335 | 19,161 | 18,956 | 18,865 | 18,883 | 12.46 |
| All four continued | 20,473 | 19,326 | 18,983 | 18,852 | 18,789 | 33.39 |

The [paired comparisons](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/contrasts.tsv) give residual spectral six wins, 56 ties and two losses against linear at 256M. The net ten points have an interval of −21 to 40. Against shuffled residual it saved 20 with an interval of −14 to 57. Against eight jobs of shared alone it saved 69 with an interval of 30 to 113. Against price, even the fixed pair saved 55 with an interval of 12 to 102. At 512M the learned routes can beat their own uncapped 256M route because routing is budget-specific.

The [20-job control](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/long-totals.tsv) spent 5.16 billion additional units on shared after job eight. Only two founders improved, by six points combined. At 256M residual spectral beat this longer control by 66 points with an interval of 26 to 111. Fixed beat it by 58 with an interval of 26 to 94. All original results matched after loading the extended audit, which covers 960 invocations after bootstrap, 2,752 checkpoints, 2,816 jobs and 1,373 proof records.

**The purchase order mattered most near a publication threshold.** Only one founder could finish four prefixes at 64M, 32 at 128M, 52 at 256M and 56 at 512M. At 64M and 128M the shared-first price portfolio saved 734 and 1,022 points over the previous order. Its 256M saving was 19 with an interval of −41 to 74. At full completion both orders gave exactly the same score, work and lower bound per founder.

Adding the up-front donor menu to both orders made the apparent 256M advantage grow to 838. Seven founders in the previous order then missed their first two-job publication. A [supplementary replay](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/delay.tsv) defers that fee until the first donor is requested, allowing the no-donor arm to run first. This recovered 899 points, giving 19,021 for the previous order and 19,082 for shared first. At 64M and 128M shared first still saved 765 and 224. Payment timing can reverse this comparison without changing any tree.

## Independent proof retention

Initial evidence covered 57 founders at a total lower bound of 12,009. At 256M residual spectral kept all 57 and raised 17 by one point each. It added certificates at 98 on test-026 and 112 on test-041. On test-027 it continued shared and no donor, yet a [discarded compensation certificate](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/branches/test-027/compensation/step0/run/proof-000000/proof.txt) raised the available endpoint from 238 to 239. Counts in the [owner audit](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/owners.tsv) compare the best paid proof with the best paid proof confined to survivors and the bootstrap.

At 256M the previous price order retained 61 endpoints versus 59 for shared first. Both improved 15 baseline owners by 16 points total. The old order also reached test-005 and test-050 and obtained 123 on test-026. A better upper score need not imply better proof coverage. These are fresh synthetic owners, separate from historical d1–d10 records.

The [eight-job acquisition](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/segments.tsv) after the initial 64 bootstraps comprised 768 independently replayed invocations, 2,176 checkpoints, 2,048 jobs and 1,201 proof records. Of the 12.87 billion units in the residual rule's completed 256M route, 1.15 billion went to proof search and 8.77 billion to internal verification. This route spent 1.48 billion on discarded prefixes, including 1.00 billion for their proofs and checks. Price spent 6.04 billion on discarded prefixes, including 4.84 billion for proofs and checks.

## Prospective design

The [64 founders](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/roster.tsv), seed 7719322, are distinct by observation identity from each other and 2,304 earlier founders. We used the first unoptimized physical tree for each, with bootstrap scores totaling 26,851. The previous [four-start trial](bundles_panel.md) suggested buying the complementary donor pair with shared internal labels first. We tested the order prospectively on this new panel. The [plan](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/plan.json) holds donor identities, branch funding and acquisition costs fixed.

The four alternatives start from the same verified singleton grammar. Each purchases two jobs. The shared and independent pairs use the same donor topologies, and differ in their stored internal genomes. The [physical menu](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/paired/lock.json) was frozen before any of these purchases.

| Acquisition order | At admission | After first two jobs | Founders leading after two jobs |
|---|---:|---:|---:|
| Shared labels | 20,282 | 19,248 | 29 |
| Compensation | 20,546 | 19,329 | 21 |
| No donor | 26,851 | 19,533 | 10 |
| Independent labels | 20,522 | 19,318 | 4 |

Ties for leadership use lexical arm names. All 384 donor offers were accepted. The fixed pair policy continues shared then compensation. Price buys all four and continues the lowest two scores, leader first. For the order control, price buys no donor, compensation, independent and shared in the previous order. Its survivors, continuation order and final work are identical to price. Continuing a single arm uses eight job slots, the fixed pair uses 16, and price uses 20. The extended control gives shared 20 jobs via three extra four-job restarts.

We locked the [opening policy](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/race/opening.json) after shared and before buying any other two-job prefixes. The model was fit on the previous trial. The [decisions](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/race/decisions.tsv) for five policies at four budgets were [sealed](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/race/lock.json) before the first continuation. Linear, residual spectral and shuffled residual policies use only already purchased observations to decide whether to add the next prefix. On stopping they keep the current leader and can retain one other purchased arm. At 256M the residual rule stopped after one, two, three or four starts on 21, 19, 9 and 15 founders. It retained two arms on 32 founders.

## Payment and replay

Each purchased survivor receives two further jobs in continuation order, then four further jobs in that same order. Every arm was paid through job eight for counterfactual evaluation. Only the prefixes and continuations selected by the policy count toward its receipts. Reused grammar snapshots pay import again, and the original bootstrap is charged once. Each restart uses the previous bundles release with unguided seed 788039, paths first at 5M, two jobs per slice, 3M proof work and a 120M verifier allowance per attempt. We independently replayed each invocation and reconciled physical observations, donor order, import commits, literal prices, producer visits, proof certificates and charged work.

A cut credits the lowest witnessed score and the highest replayed lower endpoint independently, including publications from prefixes later discarded. Before bootstrap fits, only the original score is credited. A policy can spend on a branch that does not reach its next publication. These are replayed cuts on [publication boundaries](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/checkpoints.tsv). They do not measure interruption overhead inside a call.

The [cost sensitivity](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/panel/schedules.tsv) charges the entire Python menu, 24.38 CPU seconds across 64 founders, before the first paid arm in every donor portfolio. Learned policies also pay the 4.79 CPU seconds of fitting and forecasting, spread over all 64, at the first decision after shared. A further sensitivity includes external replay for each reached invocation. Native work is the primary clock. The historical conversion of 12.5M units per CPU second is a proxy and machine frequency varied during measurement. Each cap uses its own frozen route. Uncapped totals continue the route chosen at 256M, the primary allowance. Intervals use 5,000 paired whole-founder resamples with seed 7719322.

## Reproduction

From the repository root with the archived sibling directories at the pinned paths, run these checks.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
T=$(realpath ../ogi-phylo-results/atg-preserve.NpNf9xFy)
python -B docs/atg/preserve_panel_tests.py
python -B docs/atg/preserve_panel_prefix.py "$T" --check
python -B docs/atg/preserve_rights_panel.py "$T" --check
python -B docs/atg/preserve_panel_starts.py "$T" shared --check
python -B docs/atg/preserve_race_lock.py "$T" opening --check
python -B docs/atg/preserve_panel_starts.py "$T" donors --check
python -B docs/atg/preserve_race_lock.py "$T" lock --check
python -B docs/atg/preserve_panel_continue.py "$T" suffix --check
python -B docs/atg/preserve_panel_audit.py "$T" --check
python -B docs/atg/preserve_panel_grade.py "$T" --check
python -B docs/atg/preserve_panel_owners.py "$T" --check
python -B docs/atg/preserve_panel_delay.py "$T" --check
python -B docs/atg/preserve_panel_continue.py "$T" long --check
python -B docs/atg/preserve_panel_audit.py "$T" --long --check
python -B docs/atg/preserve_panel_grade.py "$T" --long --check
python -B docs/atg/preserve_panel_owners.py "$T" --long --check
~~~

For a fresh purchase with this seed, run [generation](preserve_panel_generate.py) on a new sibling directory, copy the [forecast design](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/race/plan.json) to its `race/plan.json`, then follow this order without `--check`. The scripts support `--cpus` for concurrent purchases. The original acquisition used CPUs 8 through 11.
