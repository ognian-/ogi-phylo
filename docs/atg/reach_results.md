# Three new global optima and a test of what the grammar opens

*16 December 2026 · [Prior plan](resume_results.md#recommended-continuation) · Native revision `c68dacd` · [Public interface](../../README.public.md) · [Experiment archive](../../../ogi-phylo-results/atg-reach.AOhb4FEy/README.md)*

**d2, d7 and d8 are globally optimal.** Together with d5 and d9, five of the ten historical cases now have matching verified trees and all-topology lower bounds. No historical tree score improved. The largest advance was on d7, where a single previously discarded six-site constraint closed the last point.

[Five standalone proofs](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/larch3-optima.tar.gz) · [Standalone receipt hashes](reach_optima.tsv) · [Current register](reach_intervals.tsv) · [Prior register](resume_records_intervals.tsv)

| Dataset | Best verified tree | Previous global LB | Verified global LB | Increase | Gap |
|---|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,015 | 11,015 | 0 | 855 |
| d2 | 493 | 490 | **493** | 3 | 0 |
| d3 | 9,364 | 7,938 | 7,938 | 0 | 1,426 |
| d4 | 14,229 | 11,044 | 11,044 | 0 | 3,185 |
| d5 | 392 | 392 | 392 | 0 | 0 |
| d6 | 853 | 839 | 839 | 0 | 14 |
| d7 | 4,247 | 4,217 | **4,247** | 30 | 0 |
| d8 | 2,217 | 2,213 | **2,217** | 4 | 0 |
| d9 | 1,770 | 1,770 | 1,770 | 0 | 0 |
| d10 | 629 | 604 | 604 | 0 | 25 |

The [register replay](reach_ledger.py) rechecked [all 36 prior receipts and 18 new publications](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/records/grade/receipts.tsv) on the final installation. The earlier roster replayed byte-for-byte. The [arithmetic checks](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/records/grade/arithmetic.tsv) independently evaluated all 18 new mixed packings. We keep the original tree owner and compare with the strongest previous global bound under matching observations, reference and scoring. The score is unit parsimony with free internal states and a fixed reference edge. Each winning tree has actual UA cost zero.

## What closed the gaps

A projected genotype is the word at a specified set of sites. D different observed words, including the reference, require at least D − 1 changes in total. Subtract the single-site floors and price this excess against the current assignment. One count can couple many sites on all tips without enumerating tree shapes. Combining such inequalities requires accounting for overlapping sites and all signed occurrence variables. The verifier reconstructs each premise and checks the final rational load.

* [d2](reach_records.md) used 133 added projections. The exact charge reached 492.091551459. The 24-pass intermediate bound was 492. The 48-pass output proved 493.
* [d8](reach_records.md) had an assignment at 2,213 that survived every tested family covered by the nine-terminal ceiling argument. All-terminal projections increased the integer floor to 2,216. A single cut from 138 tight ingredients, recomputed on the full integer coefficients after parity elimination, raised the charge to 2,216.0469748745.
* [d7](reach_bridge.md) benefited from short projections. A late assignment paying 4,246 satisfied 21,203 rows. The [archive check](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/d7-survivor.log) found **one violation among 24,364 earlier proposals**. Sites 3760, 5834, 6392, 7046, 10955 and 11660 required 11 units of excess. The assignment paid 10. Restoring this row and refitting gave 21,230,083,386,061 / 5,000,000,000, strictly above 4,246. The integral score is at least 4,247.

These are global proofs, independent of the current DAG language. The [native runs](reach_diversity.md) recovered all three endpoints with a reconstructed bank and a rational restart. d2 and d8 also closed with the banks alone. d7 exhausted the cold pivot allowance. Preparing the winning banks still used offline discovery and LP refits. With native generation from earlier banks the best tested d8 run reached 2,215. The d2 and d7 trials fell short of the new records. The online optimizer produced none of the three closures.

The original proof sources on d7 and d8 scored 4,291 and 2,311. For convenient standalone replay we [combined the verified lower evidence with the best source derivation](reach_optima.py), including its production choices and target. On d8 the matching legacy split uses the new cutoff with identical branch floors. The complete files passed independent native replay with the [final build](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/optima-check.log) and the [previous build](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/backward.log), each reporting `globally_optimal=1` on all five inputs. The original evidence remains separate.

### What stayed open

On d1 the [full basis restart](reach_counter.md) reconstructed a rational packing from 1,190 row and column IDs. Retaining 310 zero-mass basic variables reduced native work by 69.1% against the matched positive-only basis. External LP preparation is separate. A rational covering point proves fractional optimality for that fixed bank. New cuts and projections followed by a fresh basis moved the raw value from 11,014.054 to 11,014.105. [Standalone modular separation](reach_points.md) also recovered 11,015 from an earlier checkpoint. Neither beat the record. The full-terminal control generated many violated rows but no gain in the completed refits. d10 discarded 4,254 generated rows with zero final mass. d7 shows why it is worth retaining their recipes. There was no new proof record on d3, d4 or d6.

## What the shared grammar learned

[Regional and exchange trials](reach_policy.md) · [Exact topology counts](reach_policy_language.py) · [Temporal enumeration](reach_temporal.md) · [Held decisions](reach_panel.md) · [Spectral study](reach_spectral.md)

The new opt-in online controls cap regional and exchange work, preserve checked prefixes and let unused intake and producer work move at slice boundaries. All 84 historical runs replayed within their declared limits. At 512M units per case, jobs on the ten singleton trees rose from 60 to 138 with regions and 148 with release. On the original DAGs they rose from 58 to 134 and 158. The release arm spent 2,633M across those DAGs against 348M for the base schedule. It admitted 13 neutral proposals. Twelve of 13 regional jobs reached a resource stop.

On d3 the exchange added 55 incidences between existing productions. It multiplied the number of distinct named rooted topologies by about **17.5 million** without adding a clade or partition. The d4 ratio was about 717. No single site improved its minimum on any of the ten DAGs. Counting shapes by the exact set of physical nodes that can derive them preserves correlations across alternatives. This gives a way to ask which *joint* response became feasible even when every independent minimum stayed fixed.

### Can a directed spectrum forecast the right neutral move?

Training used 62 earlier choices. The fresh synthetic panel fixed seed 7719317 and a common post-wide score of 20,340. We froze 2,844 forecasts over 474 eligible parent and child pairs on 63 binary founders. One ternary input took ordinary search. Each legal matrix entry prices a strict move from a neutral parent plus its best strict reply on the actual child. The spectral operator filters the singular values of the degree-normalized incidence matrix by $s/(1/4+s^2)$, then restores the legal mask. It shares information across legal continuations and does not implement a sheaf Laplacian.

| Frozen decision | Score at eight jobs ↓ | Savings | Native work, M |
|---|---:|---:|---:|
| Ordinary | 19,843 | 497 | 2,225.5 |
| Incumbent strict | 19,461 | 879 | 2,834.6 |
| Native active | 19,486 | 854 | 2,712.6 |
| Six-arm | **19,339** | 1,001 | 2,567.5 |
| Cheapest quote | 19,403 | 937 | 2,461.5 |
| Direct | 19,399 | 941 | 2,462.7 |
| Normalized | 19,406 | 934 | 2,509.1 |
| Spectral | 19,420 | 920 | 2,475.2 |
| Shuffled | 19,408 | 932 | 2,458.5 |

The 730 main continuations all replayed. Native work excludes common acquisition and external proposal generation. Six arms led by 60 over direct, with a paired 95% interval of −4 to 125. Spectral changed nine direct decisions, tying five and losing four. The best observed parent in hindsight would have trailed six arms by 201 at four jobs and beaten it by 57 at eight. Selecting it required seeing all outcomes.

Three controls changed the interpretation.

1. In 117 exploratory reruns, moving paths first with a 5M cap brought direct and spectral to **18,825 each**. Direct spent 3,088M and spectral 3,109M. The original hindsight winner now lost to the cheapest quote by 27. Timing and spending both changed. An equal-work comparison is still needed.
2. Across 83 child-only controls covering 88 pairs, removing the intermediate neutral admission preserved every final witness byte. On 174 pairs related by a common equal-sequence permutation, scores agreed throughout while work always differed. Symmetry may allow sharing forecasts across 357 classes. This panel has repeated observations by design.
3. Repricing 64 pre-search and 721 terminal owners at equal proof and verification allowances explained 63 of 70 apparent lower-bound gains for both direct and spectral. Each retained seven matched points and had signed change +2. These are aggregate synthetic results.

## Recommended continuation

1. **Keep a searchable archive of dormant inequalities.** Index original site sets and occurrence supports separately from active LP rows. Rescore against every new integral survivor and changed fractional support. Restore separating rows before generating new ones. Test exact rediscovery of the d7 row, the d8 parity cut and the full d2 endpoint with no external weight hints. Carry the basis through insertions, including zero-mass variables. Record discovery, refit and replay costs separately.
2. **Target d6 and d10, then the larger open cases.** Start from the best certificates, price several width ranges per anchor, and compare terminal partitions, weighted small panels and combined cuts. Keep the unproductive d10 pool as a control. Seek explicit surviving assignments to identify family limits. On d1, d3 and d4 test whether growth over more than 127 tips changes the active inequalities. Preserve prior evidence through every budget stop.
3. **Predict the marginal response at a fixed producer clock.** Cross early and late paths with the same two path budgets on fresh founders. Compare at matched cumulative work and matched jobs. Condition on the next available producer, and record which replies it consumes. For each admitted production compute the change in joint feasibility of small site blocks by coherent DP, using the same physical incidence index as the counting algorithm. Couple those changes to the temporal parent–child–reply operator. Compare direct counts, normalized weights, filtered spectra and shuffled controls with frozen choices. Share score forecasts across observed symmetries and retain separate named work forecasts. Use new strict witnesses and held regret to decide how to steer.

## Reproduction

The [archive](../../../ogi-phylo-results/atg-reach.AOhb4FEy/README.md) contains exact [binary pins](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/BINARIES.sha256), runs, histories and verification logs. The fresh panel used the preceding installation to preserve schedule semantics. The first test run exposed an argument-order error in the new test harness. Exercising that test also found the initial empty weighted catalog issue. After both fixes the full suites passed [97 public](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/public-repeat.log), [85 development certification](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/dev-repeat.log), [33 new Python](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/python-tests.log) and [18 prior Python tests](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/previous-tests.log). The revised work checker also accepted [592 prior online runs](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/older-online.log).

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
Q=$A/atg-reach.AOhb4FEy
BIN="$Q/final/install/bin/larch3"
sha256sum --check --quiet "$Q/final/CODE.sha256"
(cd "$Q" && sha256sum --check final/BINARIES.sha256)
(cd "$Q/final" && sha256sum --check OPTIMA.sha256)
cmp docs/atg/reach_optima.tsv "$Q/final/optima/receipts.tsv"
cmp docs/atg/reach_intervals.tsv "$Q/final/records/grade/intervals.tsv"
for n in d2 d5 d7 d8 d9; do
  (cd "$Q/final/optima/$n" && "$BIN" --script-mode submission --script verify.l3)
done
python -B -m unittest discover -s docs/atg -p 'reach*test.py'
python -B docs/atg/reach_bridge_check.py "$Q"
python -B docs/atg/reach_optima.py "$Q" "$BIN" "$Q/final/optima" --check
python -B docs/atg/reach_ledger.py "$A" "$BIN" "$Q/final/records" --jobs 3 --check
~~~
