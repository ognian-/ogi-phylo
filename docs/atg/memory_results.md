# A sixth global optimum and the value of remembering constraints

*16 December 2026 · [Phase plan](violation_results.md#integration-into-the-next-phase) · Native revision `fe8767b` · [CLI](../../README.public.md) · [Experimental archive](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/README.md)*

**d6 is globally optimal at 853. The global lower bound on d10 rose from 604 to 610.** The ten best tree scores stayed unchanged. d2, d5, d6, d7, d8 and d9 now have matching trees and all-topology lower bounds. The native search on d6 needed two rounds of single-site exchanges on paid projections to cross the last threshold. Both new endpoints were reached by native discovery from earlier expanded banks. Independent experiments using offline LP selection also reached both endpoints.

[Six standalone proofs](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/larch3-optima.tar.gz) · [Proof hashes](memory_optima.tsv) · [d6 and d10 native reproduction kit](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/larch3-native-proofs.tar.gz) · [New register](memory_intervals.tsv) · [Previous register](reach_intervals.tsv)

| Dataset | Verified tree | Prior global LB | Global LB | Increase | Gap |
|---|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,015 | 11,015 | 0 | 855 |
| d2 | 493 | 493 | 493 | 0 | 0 |
| d3 | 9,364 | 7,938 | 7,938 | 0 | 1,426 |
| d4 | 14,229 | 11,044 | 11,044 | 0 | 3,185 |
| d5 | 392 | 392 | 392 | 0 | 0 |
| d6 | 853 | 839 | **853** | **14** | **0** |
| d7 | 4,247 | 4,247 | 4,247 | 0 | 0 |
| d8 | 2,217 | 2,217 | 2,217 | 0 | 0 |
| d9 | 1,770 | 1,770 | 1,770 | 0 | 0 |
| d10 | 629 | 604 | **610** | **6** | **19** |

The [register](memory_ledger.py) checks observation identity, fixed reference, free internal states, global scope and source identity. The [54 previous native replay records](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/records/grade/previous.tsv) reproduced byte for byte. All [28 additional publications](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/records/grade/receipts.tsv) passed native verification and an [independent arithmetic check](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/records/grade/arithmetic.tsv). The register keeps a historical tree owner even when a different source carries a better proof. For standalone replay we [bind the new proofs](memory_optima.py) to the matching optimal trees, including their production choices. All six report `globally_optimal=1` and actual UA cost zero on the [new installation](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/optima.log) and the [previous installation](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/backward.log).

## Native exchanges

[Growth](memory_growth.md) · [Parity and offline controls](memory_parity.md) · [Native implementation](../../src/topology_certify_growth.cpp) · [End-to-end driver](memory_native.py) · [Comparison trials](memory_exchange.py)

A paid projection is a set of named sites whose joint terminal words require extra changes. If a set has \(D\) distinct words including the reference, the total changes are at least \(D-1\). Removing one site leaves a partial partition of the terminals. For a candidate site, sum the number of distinct states in each retained cell less one. This is the exact increase in \(D\). The separator compares the resulting excess debit with fractional prices, using the cheapest named copy of each allele-equivalent pattern. It also tries pure additions where width permits. The bank retains the actual named support and checks its integer debit. The global verifier needs none of the grouping, pricing or selection machinery.

The native operator encodes up to 32 sites in two bits each, masks one site at a time, and deduplicates deletion contexts and candidate supports by full equality. It prices additions using only sparse deviations within cells. Each pass considers positively weighted `P 5` primitives in the current selection. The limit caps distinct proposals. A subsequent fit can change which supports are paid. The pass can be composed with growth, short weighted projections and both modular families. It runs before new growth in each fit, so an initially empty bank needs another pass for exchanges to act on newly paid supports.

### A complete native route on d6

Start at the earlier expanded bank with verified premise 839. Each invocation uses the **same** premise and the previous bank. No offline LP solution, weight hint, new projected recipe, or winning bank is supplied between stages. The [driver](memory_native.py) uses only the Python standard library to call the installed Larch3 executable. The [clean rerun](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/native-d6.log) reproduced every intermediate proof and the [final receipt](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/exchange/autonomous/d6/proof.txt).

| Search stage | Exact charge in the final fit | Verified floor | Cumulative work, billions |
|---|---:|---:|---:|
| 12 passes at width 16 | 847.02420566 | 848 | 5.876 |
| 12 passes at width 6 | 849.21424425 | 850 | 18.596 |
| 10 passes at width 12 | 850.69134323 | 851 | 34.910 |
| 20 passes at width 9 | 851.14315810 | 852 | 61.729 |
| Two paid exchange passes | **852.19682249** | **853** | **73.608** |

The first four stages also separate weighted panels, modular and parity cuts. The [last invocation](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/exchange/autonomous/d6/stdout) examined 974,152 extensions of 333 paid supports and admitted 9,001 new constraints. The exchange scans consumed 28.65M of 11.88B work including fits and proof production. Peak tracked memory of that invocation was 45.9 MB. Only 262 rows received positive final weight. Total work excludes the historical checkpoint construction, exploratory attempts and a separate verification. The schedule was designed adaptively on d6. This is a reproducible construction, with no claim that these width choices transfer.

Two additional controls help explain the closure.

* On a sparsified pooled bank, native exchange retained 16,050 rows and reached 852.23412168 in [6.05B units](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/exchange/mini/d6/stdout), excluding offline preparation. Offline screening followed by a native refit gave 852.24011096.
* With the 118 offline-selected neighbors but 11 late cuts removed, the charge was 851.98070672. **One four-ingredient parity cut** sufficed to reach 852.22741713. This isolates what closed the gap on that particular bank.

### d10 and the limits of transfer

The [native d10 route](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/native-d10.log) uses the same driver and a 604 premise. The first stage uses seed 19 to retain intermediate widths. The second mixes shorter growth, small panels and cuts. Each subsequent stage combines exchange with four modular and four parity batches. Peak tracked memory reached 138.4 MB in the last invocation.

| Stage | Exact charge in the final fit | Verified floor | Cumulative work, billions |
|---|---:|---:|---:|
| 24 growth passes at width 32 | 604.56817622 | 605 | 6.794 |
| 24 growth passes at width 16 | 605.13367549 | 606 | 16.730 |
| [12 exchange passes, limit 1,024](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/exchange/extend/d10/stdout) | 607.04455474 | 608 | 27.622 |
| [14 exchange passes, limit 2,048](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/exchange/autonomous/d10/stdout) | 608.79614060 | 609 | 53.773 |
| [8 exchange passes, limit 1,024](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/exchange/repeat/d10/stdout) | **609.49119952** | **610** | **82.925** |

The last bank has 48,117 rows, with 169 receiving positive weight. A cold start on this large bank is expensive. The three exchange stages alone admitted 42,383 rows. Their exchange scans and merges consumed 0.229B of 66.195B native work. The dominant costs lie outside the generator.

On the [separate pooled branch](memory_parity.md#transfer-to-d10), 15 offline exchange rounds generated 39,837 candidates. Only 118 earned positive final mass. Native growth and cuts on the selected bank yielded **609.08148348**. A [further native pass sequence](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/exchange/advance/d10/stdout) reached 609.47332957. Both prove 610. Costs of the native refits alone omit the offline LP. The native-only and pooled trials spent different budgets.

## What memory buys

* [Carry and Devex](memory_carry.md). Preserve zero-mass basic decisions, basic slacks and the inverse across appends, remapping cuts and split columns. Recheck the state and fall back when necessary. The d1 trial with an initial basis hint took 195 subsequent pivots and 47.6% less total work than restarts from paid rows. The integer bound stayed 11,015. On the full d7 bank, without weight hints, ordinary pricing needed 45,727 pivots and Devex 21,433. Work fell from 57.20B to 40.57B. The basis cache is local to one invocation. Durable checkpoints store the exact bank and recipes.
* [Dormant constraints](memory_archive.md). From 24,364 d7 proposals, a signed scan retained 23,014 unique supports. Only one excluded the last live 4,246 assignment. Of the 146 LP-positive dormant rows, 81 had strictly larger fractional violation than that row. With the same LP prices, pivot cap and **one slot**, LP priority verified 4,246, while integral priority verified 4,247. The latter spent 19.2% more total work. The native archive holds site sets for all-terminal unit projections. General weighted recipes, other primitive kinds and cut lineage remain in the full bank.
* [Recovery versus generation](memory_growth.md). d2 and d8 closed from earlier checkpoints without external LP hints or winning growth recipes. d8 also closed with one native 127-input parity cut after removing the historical 138-input cut. d7 still needed its prior proposal pool or the complete bank. The [ordinary](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/d7/plain/stdout) and [multi-width Devex](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/d7/mixed/stdout) searches from an earlier bank reached 660-second deadlines under concurrent load. Neither published evidence. A reported intermediate charge at a stop earns no credit.

## What the spectral tests established

The common index has a different meaning on the two sides. A grammar must choose one physical derivation consistently across characters. A certificate action must be priced on one compatible assignment, including the correct auxiliary coordinates. [One shared estimator](memory_shared.py) fits prefix features to future responses on either side. Its spectral variant normalizes signed incidence channels, lifts pair interactions, and applies a regularized singular-value filter. The residual variant forecasts errors of the direct model. The empirical operator is a research policy. Production defaults, the global proof rules and optimizer admission semantics are unchanged.

### Constraints and time

The [autonomous comparison](memory_spectral.md) ran 123 trajectories over 2,250 prospective rounds. Each policy selected starts before observing their new supports, retained its own bank, and used independent random streams per anchor. At equal query counts the mean d8 fractional value was 2,215.240 for spectral versus 2,215.000 for history. At matched discovery CPU the order reversed to 2,213.810 versus 2,214.786. Paid mass led the short d2 trials. Rare hits and positive history led on d6. The smaller d1, d3 and d4 pilot budgets showed no objective change. Three seeds on the small cases and one on the larger cases do not establish a general ranking.

Three observations change the proposed training target.

1. **Check the whole current face.** All fourteen sampled batches excluded their generating point. Only four raised the LP. Minimizing the largest signed deficit over the same bank's optimal face identified those four. Clipped violation erased feasible cancellations. Historical assignments from different faces can train a forecast but cannot prove exclusion.
2. **Measure delayed use.** Every short d10 arm finished at 602 with zero payment on all its new rows. After identical growth budgets, all five extended prefixes verified 605, including random. Every final certificate directly paid four to eight previously unpaid adaptive rows. Removing the earlier additions while holding the suffix fixed cost as much as 1.055 fractional points. This is evidence for retention. It does not distinguish spectral selection from exploration.
3. **Separate debit prediction from batch value.** In the [six-tip panel experiment](memory_debit.md), the direct and spectral models each found 64 violations with 64 calls on both held datasets. Adding all 512 rows to each bank gave zero immediate gain. After growth, residual's d6 prefix verified 848 against direct's 847. This single exploratory comparison motivates forecasting the future paid support and improvement after a refit.

### Grammar and time

The [physical block study](memory_shared.md) found changes invisible to every proper subblock. On d3, 666 four-site blocks could newly attain all singleton minima and beat the better of the two unmerged languages, despite all proper subsets already attaining their minima. On d4 there were 117 analogous triples. All sampled witnesses beating the literal union used a new incidence. Full scores of those block-optimal choices stayed above the best trees. A predictor needs the cost paid elsewhere in the alignment.

The [prospective optimizer panel](memory_panel.md) crossed early and late path scheduling with 1M and 5M work per path job on 64 fresh synthetic founders. The study froze 11,232 forecasts over 468 choices and replayed all 1,172 continuations. With no added donor, early 5M beat late 5M on all 64 founders. It saved 1,018 more points after eight jobs and 768 more at 64M suffix work. Repeated path visits accounted for 863 of its 1,480 points saved. Scheduling affected which previously opened choices ever received a search.

The registered spectral selector lost to direct on all four clocks. The [exact physical overlay](memory_temporal.md) reproduced 495 native admission stages while recomputing 13.4% of the internal messages needed from scratch. Pooled clade profiles disagreed on 1,876 of 2,970 stage-by-triple cells. With physical profiles the exploratory spectral selector beat registered direct by 15 on late 1M and two on late 5M, losing nine and 23 on the early clocks. A simpler direct ablation remained close. These secondary rules chose from a menu selected by the primary rules. They require a new prospective test.

Repricing 64 prefixes and 899 distinct terminal proof owners also exposed a funding effect. Of 218 apparent positive points on the direct early 5M arm, 203 were recovered by giving the starting grammars the same proof budget. The remaining positive credit was 15, with 11 additional points after retaining live evidence. This comparison concerns synthetic founders. No d1–d10 tree record changed.

## Recommended continuation

1. **Make active banks smaller while keeping their history.** On d10 and d7, carry a compact set of paid and zero-basic rows plus the dependency closure of retained cuts. Keep the remaining recipes in a separately indexed store. On every new integer challenge, scan that store exactly. Compare compact and full solves from identical states, including refit and replay work. Prioritize a cold native d7 construction from the earlier bank.
2. **Forecast a change in achievable score.** For the certifier, learn the effect of exchanging one site in a paid core, conditioning on the adversarial signed margin and subsequent payments. For the optimizer, retain physical slot identity and forecast a block gain together with whole-alignment compensation and the chance of a relevant producer visit. Include an explicit exploration budget.
3. **Freeze the physical feature comparison.** Collect crossed training clocks, then use new founders with an independently sampled comparison menu. Compare direct without reply summaries, normalized, spectral, residual, shuffled and no-donor arms. Preserve both equal-query and equal-work views, including acquisition and verification. Promote a change only on replicated decision gains or stronger verified endpoints.

## Reproduction

The [reproduction kit](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/larch3-native-proofs.tar.gz) includes the starting inputs, five-stage driver, final receipts and checksums for d6 and d10. Both runs begin with the expanded checkpoint from the earlier study. The kit omits the optimizer binary. Use an installation built from `fe8767b` and an empty destination for each run. Each stage has its own wall, work and memory limits. The commands below run from the project root using the original sibling archives.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
M=$A/atg-memory.Vqv2L2c4
F=$M/release
BIN=$F/install/bin/larch3
D=$(mktemp -d)
for n in d6 d10; do
  P=$A/atg-shift.vh99z6DD/records/$n
  python -B docs/atg/memory_native.py "$n" "$BIN" "$P/inputs" "$P/expanded/bank.txt" "$D/$n"
  cmp "$D/$n/proof.txt" "$F/native-$n/proof.txt"
done
~~~

For the aggregate studies, the individual reports list input files, solver versions or dependencies, seeds, locks and grading commands. The [archive](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/README.md) distinguishes study binaries from the release. The first concurrent public run had four timeouts and the first development run used a binary predating the exchange CLI test. The complete rebuilt runs passed [102 public tests](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/public.log) and [90 development certification tests](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/dev.log) with the original timeouts. All [33 new](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/memory-tests.log), [33 previous](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/reach-tests.log) and [five violation](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/release/violation-tests.log) Python tests passed.

~~~sh
sha256sum --check --quiet "$F/CODE.sha256"
(cd "$M" && sha256sum --check --quiet release/BINARIES.sha256)
(cd "$F" && sha256sum --check --quiet OPTIMA.sha256)
cmp docs/atg/memory_intervals.tsv "$F/records/grade/intervals.tsv"
cmp docs/atg/memory_optima.tsv "$F/optima/receipts.tsv"
for suite in memory violation reach; do
  python -B -m unittest discover -s docs/atg -p "${suite}*test.py"
done
python -B docs/atg/memory_ledger.py "$A" "$BIN" "$F/records" --jobs 3 --check
python -B docs/atg/memory_optima.py "$M" "$BIN" "$F/optima" --check
~~~
