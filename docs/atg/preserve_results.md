# Which grammar alternatives warrant more work?

**d10 advances from 624–629 to 625–629.** A complete integer split proof and a separate packing of 126 primitive inequalities certify the same gain. Six global optima remain closed. No historical tree improved. On new synthetic founders, the most promising use of the temporal spectrum was deciding which paid challenger to keep. How much work the verifier could consume before the next tree publication had a larger effect on the scores.

[Verified intervals](preserve_intervals.tsv) · [Compact d10 proof](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/larch3-d10-625-plain.tar.gz) · [Split proof](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/larch3-d10-625.tar.gz) · [Kit hashes](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/KIT.sha256) · [Study archive](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/)

## Global comparisons and short native trials

The new binary reissued the [129 historical receipts](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/historical/grade/receipts.tsv). The [138 receipts](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/final/grade/receipts.tsv) preserve that prefix byte for byte and append four split and five conventional proofs. Each new claim passed the public verifier and a separate exact charge calculation. The [selection rule](preserve_ledger.py) preserves historical owners on ties, then minimizes verified work among new records. All intervals concern unit parsimony across all topologies with free internal assignments and the fixed reference edge. UA is zero on all recorded best trees.

The last two columns report [new four-job runs](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/history/scores.tsv) on the original DAGs under the [previous protocol](bundles_results.md). Each received its own bootstrap witness as the donor. These short trials test construction and admission. The best verified tree column includes the full history.

| Dataset | Prior global LB | Global LB | Best verified tree | Gap | Complement | Priced |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 11,015 | 11,015 | 11,870 | 855 | 12,374 | 12,374 |
| d2 | 493 | 493 | 493 | 0 | 496 | **495** |
| d3 | 7,938 | 7,938 | 9,364 | 1,426 | 9,405 | 9,405 |
| d4 | 11,044 | 11,044 | 14,229 | 3,185 | 14,495 | 14,495 |
| d5 | 392 | 392 | 392 | 0 | 394 | 394 |
| d6 | 853 | 853 | 853 | 0 | 853 | 853 |
| d7 | 4,247 | 4,247 | 4,247 | 0 | 4,261 | 4,261 |
| d8 | 2,217 | 2,217 | 2,217 | 0 | 2,220 | 2,220 |
| d9 | 1,770 | 1,770 | 1,770 | 0 | 1,809 | 1,809 |
| d10 | 624 | **625** | 629 | **4** | 632 | 632 |

### Sparse paired Sankoff and conditional exchange prices

The [native constructor](../../src/larch3_joint_pair.cpp) traverses the union of paths from tips that differ from the reference at a column. A constant child subtree contributes exactly one change if its parent differs from the reference. A matched child in both donors pays twice. To reproduce the original deterministic labels, traceback carries the parent state down uniform unary chains and switches at the first non-unary vertex. At a shared vertex both trees have to agree on the label. After admission the chart may freely reassign states on the chosen derivation.

Across d1–d10, the sparse complement reproduced **both donor files, final grammar and winning tree byte for byte** on every dataset. Coordination fell from 559.32M to 82.55M native units, a factor of 6.78. Total work including search, proofs and internal replay fell from 1,226.43M to 749.66M, a 38.9% reduction. These are metered work counts. External validation and construction of the initial menu are separate expenses.

The additional opt-in mode `--coordinate-donors priced` uses inside and outside messages to calculate each of the two rooted triplet exchanges on the original donor with all ancestors reoptimized. Ties prefer larger total favorable conditional savings over parent states, then the original order. Individual gains can overlap. Only the complete admission determines the score. This reversed 96 of 245 choices, with five favorable single exchanges. The four-job total went from 46,939 to 46,938 at 765.33M work. The one-point change came from d2. There is little evidence here for making the extra pricing the default.

## A · Paying for openings and challengers

The [precommitted trial](preserve_panel.md) used 64 unseen original founders, seed 7719322, and the previous release. Training used seed 7719321 only. After one shared opening, the choice was whether to buy compensation, no donor and independent labels in turn. Each purchase includes two jobs. The [temporal model](preserve_race.md) separately forecasts the change in best affordable continuation from opening another branch and from keeping a second survivor. The prediction uses observed grammar features, normalized positive, negative and zero incidence channels and off-diagonal interactions fitted to linear residuals. Every step conditions on the same founder and paid history.

The policy was sealed before buying the alternative starts and its schedules before the continuations. All four branches were actually purchased for evaluation. At 256M units per founder the following are sums of the lowest affordable published scores. Intervals use 5,000 paired whole-founder resamples. A positive saving favors residual.

| Comparator | Total | Residual saving | 95% interval |
|---|---:|---:|---:|
| Shared for 20 jobs | 19,002 | 66 | 26 to 111 |
| Buy four, keep cheapest two | 18,999 | 63 | 30 to 100 |
| Fixed shared and compensation | 18,944 | 8 | −24 to 42 |
| Linear | 18,946 | 10 | −21 to 40 |
| Shuffled residual | 18,956 | 20 | −14 to 57 |
| Residual | **18,936** | | |

Residual lost 30 points to linear at 64M. The forecast errors for individual margins and costs also favor simpler estimators. In an exploratory crossed comparison, holding two, three or four openings fixed and changing only linear to residual retention saved 9, 10 and 9 points respectively. Exactly three openings with residual retention scored 18,929. These are dependent comparisons. They motivate a prospective test of survivor selection after matching acquisitions.

The best tree and best proof are retained independently. At 256M the residual rule covered 59 founders. On test-027 it discarded the compensation branch but kept its verified 239 over the surviving 238. The order and timing of menu construction matter. See the [planning and replay sensitivities](preserve_panel.md) before translating work into seconds.

### Running the controller live

The [fitted model](preserve_fit.py) stores a ridge intercept and coefficients for the linear and incidence terms plus a triangular quadratic form for each residual output. The 175,930-byte file reproduced all 4,602 predictions within numerical tolerance, every purchase and all 1,280 registered schedules. The [stateful planner](preserve_online.py) checks one execution receipt at a time. Recomputing the first live run's decisions from cached coefficients used 1.13 CPU seconds versus 46.38 seconds of repeated feature extraction and fitting during dispatch. Those timings were taken under different host loads.

The [sequential trial](preserve_live.py) used the new binary and native complement for the first supplied donor. Each opening was written to disk before dispatch. Only previously paid results were available for the next decision. All imports, solver runs and independent replays were recorded. The same 64 founders were used again, so these runs are exploratory. The 256M allowance is a **publication deadline**. Calls launched before it finish and are fully charged, including overrun. Only timely publications can improve either endpoint. Planning, upstream menu generation and external replay CPU are separate. The original bootstraps are unchanged.

The first live run charged an additional 13.70M for native coordination across the founders. On test-005, 015, 041 and 050, the first two-job checkpoint missed the deadline by 219,560, 202,450, 136,509 and 17,108 units. These four misses explain the entire 67-point difference from the earlier panel. On each, the bootstrap and first opening had each spent approximately 120M in verification. A [60M total replay limit](preserve_guard.py) per new invocation recovered those publications. It also exhausted the verification allowance before a cheap second attempt on test-026 and test-041. The [reserve experiment](preserve_reserve.py) uses the existing native options `--verify-work 59000000 --verify-total-work 60000000` so 1M remains after a first attempt that hits its cap. All attempts still require independent verification.

| Live policy | Calls | Jobs | Tree sum | Proof coverage | Full work (B) | Overrun (M) |
|---|---:|---:|---:|---:|---:|---:|
| Residual, original verification | 319 | 808 | 19,003 | 58 | 10.840 | 365.16 |
| Residual, 60M total | 326 | 824 | 18,894 | 57 | 10.688 | 213.19 |
| Residual, 1M reserve | 326 | 824 | **18,894** | 59 | 10.670 | 195.18 |
| Linear, 1M reserve | 315 | 800 | 18,904 | 59 | 9.966 | 128.89 |
| Fixed, 1M reserve | 342 | 894 | 18,904 | 59 | 10.969 | 252.40 |
| Price, 1M reserve | 422 | 1,014 | 18,959 | 59 | 13.771 | 426.09 |
| Shuffled residual, 1M reserve | 325 | 828 | 18,914 | 59 | 10.329 | 148.61 |

[Full expenses](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/live.tsv) · [Paired comparisons](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/live-paired.tsv) · [Independent settlement](preserve_settle.py)

The reserve preserved every tree score from the 60M experiment and restored proofs of 98 and 112 on the two affected founders. Their second checks cost 84,308 and 95,504 units. Compared with original live verification, the reserve saved 109 points across seven winning founders with no losses. All 58 jointly covered proof endpoints tied. Thirteen residual calls still overran the deadline. The reserve is an exploratory choice informed by those same trajectories.

With the reserve held constant, residual saved 65 versus price on 20 wins and three losses, with a paired interval of approximately 32 to 102. The intervals for its savings against linear, fixed and shuffle were −21 to 40, −22 to 45 and −14 to 57. Linear used about 7% less total work. The research controller can now execute these decisions from paid observations. These results leave the case for changing the default scheduler open.

## B · Does preserving more productions change future search?

The [controlled intervention](preserve_rights.md) held the published ordered winner, donor topologies, optimal orientation set and total label debt fixed within each founder. The broader grammar increased the total number of accessible named topologies from **408 to 1,780**. Every founder tied on score through eight jobs. Both arms finished at 18,921, with a retained lower sum of 12,258 over the same 59 owners. The broader version saved 21.95M of 10.86 billion native units, mostly verification. Restarts changed child ordering on many founders and the tied topology on one. The two arms stayed matched. Continuous and restarted jobs need separate controls.

The [incremental chart experiment](preserve_signal.md) tracks which required edges are absent from each parent. A derivation using an edge missing from each parent is genuinely mixed. With exact parent prices cached, only this class needs new pricing. Across 512 fresh offers, the mask DP reduced 10,660 root occurrences to 143 mixed derivations. Deduplication by named topology left 91 prices and reproduced every settlement. It also kept the historical gain on test-030. Counting paths can still be expensive and enumeration is bounded. The zero-difference predictor was strongest on the fresh access contrasts.

**New opportunities emerged when the producer itself could start from another derivation.** Exhaustive nearest-neighbor interchange (NNI) scans found 607 additional improving trees on 62 founders. The best single exchange improved by a further 14 points on eight founders, all from sources one to four units worse than the incumbent. On those eight selected founders, native admission and two jobs retained five points with five wins and three reversals. These are exploratory results. The retrospective [position screen](preserve_rights_nni_screen.py) took the four highest-ranked exchange positions on the incumbent and applied them to alternative sources within two points. It captured 9 of 14 points at 3,868 prices, versus 3,328 for incumbent-only and 89,232 for exhaustive scanning. The price counts exclude source acquisition and proposal generation.

## C · Ruling out 624, then looking for replacements at 625

1. **Find the actual surviving assignments.** The previous Q1 bank and 360 extra rounded inequalities admitted the same six integer assignments at 624. [Multi-assignment projections](preserve_growth.md) combined deficits at a fractional optimum with capped deficits across integer survivors, discounting examples already separated many times. The U6 relaxation still had LP value 623.596666.
2. **Prove the step exactly.** [Warm branching](preserve_branch.md) reused the simplex basis and successful probe duals, separated proposed solutions against the complete bank and checked each integer leaf with signed residual arithmetic. Probing up to six variables gave verified trees with 79 and 37 leaves. The bounded working set peaked at 502 rows versus 4,207 when retaining all additions. Single-variable controls hit their pivot or time budgets. The smaller working set used more leaves and fewer distinct inequalities in the proof.
3. **Reuse earlier payments.** [Joint minimax and compression](preserve_dual.md) found an exact example where none of 378,439 dormant rows can individually improve a particular LP. Two together do, both outside the 95-row proposal menu. On the fixed 79-leaf proof, favoring previously paid rows reduced distinct payments from 648 to 448. Shuffled histories gave 653 and 640. With dependencies and final reverse deletion the receipt shrank from 735 to 327 rows, reducing verification work from 1.920B to 1.746B. Deletion alone took 165 CPU seconds. This is a trade between discovery effort and repeat verification.
4. **Distill a conventional proof.** Later growth and dropping cuts retained an exact charge of 3,120,292,446,477 / 5,000,000,000 = 624.0584892954. Rounding up gives 625. This [126-primitive receipt](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/plain.log) uses 1,671,599,734 verifier units and 16,951,338 peak bytes. Both the current binary and a release predating split proofs verified the extracted kit. Five cuts in a larger receipt raise the charge to 624.0877150654, with the same integer conclusion.
5. **Check the ceiling of the relaxation.** A [transfer search](preserve_cover.md) gave a second family of survivors. Target4 eliminated both saved 64-assignment panels. Fresh branching nevertheless found a replacement. Finally [two distinct assignments](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/branch/pair0-transfer.json) satisfied every one of the 599,916 pair0 inequalities at 625, and the U6 proof still applies. That finite relaxation has integer optimum exactly 625. These assignments adjust site excesses and occurrence counts. They do not reconstruct trees.

## Next experiments

* **Search from alternatives.** Implement bounded native NNI on distinct near-optimal sources. Start with four incumbent-ranked positions and slack two. Keep a randomized control and a larger slack-four exploration arm. Compare with equal total paid work, count newly nominated trees, and track retention through jobs two, four and eight. Use canonical subtree identifiers to reuse prices while keeping physical label rights separate. Measure enumeration cost.
* **Decide which challenger survives.** On new founders cross a one-versus-three opening policy with price, linear, spectral residual and within-founder shuffle on the exact same paid set. Include a repeated-cost baseline, route-aware deadline prediction, charged menu generation and a budget for a final inexpensive proof. Report both endpoint owners, all overruns and a hard-stop control. Fit any rule before the new starts.
* **Target replacement cost.** Search simultaneous site changes and shared occurrence restrictions around both surviving 625 assignments. Use the incidence of violations across successive replacements and difficult leaves to propose complementary projections outside the current menu. Compare with direct max-deficit and minimax bundles. Score proposals by the cheapest replacement after reseparation, retaining exact counterexamples or complete split proofs. Unchanged pair0 can never establish 626.

The shared index behind these experiments is the whole derivation on the optimization side and the complete hypothetical assignment on the certification side. A forecast may choose where to search. Each published tree still has to exist in its grammar, and a global proof must cover every possible topology. The spectral rules, enumerators and branching drivers remain research tools. The paired constructor and proof verification run in native Larch3.

## Recheck

Native revision `5e176aa` passed [108 public tests](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/public.log) and [96 development certification tests](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/release/dev.log). The linked reports contain the component experiments. For a standalone check, extract either linked proof archive into a fresh directory, enter `d10-625`, run `sha256sum --quiet -c SHA256SUMS` and then `larch3 --script-mode submission --script verify.l3`. Require verified status, acceptance, lower 625, upper 629 and UA zero. The split kit needs version 6 support.

The archived studies use absolute paths. From the repository root with the neighboring results checkout and research environment available, run the following to validate the history, fitted model, purchases and final selection. The live checks read saved solver invocations and recompute decisions, charges and publications. The ledger commands rerun the native proof verifier.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
T=$A/atg-preserve.NpNf9xFy
F=$T/release
L=$F/install/bin/larch3
python -B -m unittest discover -s docs/atg -p 'preserve*test*.py'
python -B docs/atg/bundles_ledger.py "$A" "$L" "$F/historical" --check
python -B docs/atg/preserve_ledger.py "$T" "$F/final" --check
cmp docs/atg/preserve_intervals.tsv "$F/final/grade/intervals.tsv"
python -B docs/atg/memory_optima.py "$A/atg-memory.Vqv2L2c4" "$L" "$A/atg-memory.Vqv2L2c4/release/optima" --check
python -B docs/atg/preserve_history.py "$T" --check
python -B docs/atg/preserve_fit.py "$T" --check
for name in live guard; do
  python -B docs/atg/preserve_$name.py "$T" "$T/$name" --count 64 --check
done
for name in residual linear fixed price shuffle; do
  python -B docs/atg/preserve_reserve.py "$T" "$T/reserve-$name" --method "$name" --count 64 --check
done
python -B docs/atg/preserve_settle.py "$T" --check
(cd "$F" && sha256sum --quiet -c KIT.sha256)
~~~
