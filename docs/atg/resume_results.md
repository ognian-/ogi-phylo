# Resuming search, choosing a tied tree and strengthening global bounds

*16 December 2026 · Native revision `d24ac45` · [Previous experiments and continuation plan](shift_results.md#recommended-continuation) · [Public interface](../../README.public.md)*

**Four historical proofs improved.** The ten best tree scores held. On the new synthetic panel, an early path checkpoint retained most of the benefit of a longer search. Giving a neutral alternative an active search helped compared with passive admission. The benefit of choosing that alternative over giving the incumbent the same search is still uncertain.

## Historical intervals

[Tree and proof identities](resume_records_intervals.tsv) · [Previous register](shift_records_intervals.tsv) · [36 native verifications](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/records/grade/receipts.tsv) · [Independent arithmetic for the 12 new publications](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/records/grade/arithmetic.tsv)

| Dataset | Best verified tree | Previous global LB | Verified global LB | Increase | Gap |
|---|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,007 | **11,015** | 8 | 855 |
| d2 | 493 | 490 | 490 | 0 | 3 |
| d3 | 9,364 | 7,935 | **7,938** | 3 | 1,426 |
| d4 | 14,229 | 11,043 | **11,044** | 1 | 3,185 |
| d5 | 392 | 392 | 392 | 0 | 0 |
| d6 | 853 | 839 | 839 | 0 | 14 |
| d7 | 4,247 | 4,208 | **4,217** | 9 | 30 |
| d8 | 2,217 | 2,213 | 2,213 | 0 | 4 |
| d9 | 1,770 | 1,770 | 1,770 | 0 | 0 |
| d10 | 629 | 604 | 604 | 0 | 25 |

The [final replay](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/check.log) checked all 24 earlier entries and all 12 new entries in one fresh pass. It compares with the strongest previous global certificate on the identical observations, reference and scoring convention. It retains separate owners for the best tree and proof, keeping the previous owner on ties. Only d5 and d9 are certified optimal. The improvements came from a separate proof search on the historical sources. No online optimizer run earned these increases.

### Where the extra proof strength came from

Projecting several characters onto **the same named tips and topology** makes their weighted joint optimum a valid inequality on full-tree costs. The convex hull of feasible excess vectors gives a way to ask which nonnegative weightings can separate an inexpensive assignment. Numerical LP prices suggest those weights. Exact reconstruction of the projected costs, rational accounting and independent receipt verification determine which inequalities earn credit. Stored internal labels and forecast values impose no constraints.

* [d1 and d7](resume_bridge.md) benefited from retaining two-, three- and four-site rows together, including rows that the initial assignment already satisfied. The native d7 charge of 421600036724/100000000 strictly exceeds 4,216 and integrality gives 4,217. On [d1](resume_points.md), adding 65 distinct projections from the four-site branch to the 11,013 bank and retaining 11 more rounded rows after two passes reached 11,015. The native simplex hit its pivot cap on the intermediate bank. The strongest d1 proof required an offline rational refit.
* [d3 and d4](resume_records.md) now have integer witnesses at the old record for all three previously unresolved banks. On each merged bank, matching rational packing and covering witnesses show that adding **every weighted two-site inequality** cannot raise its unrounded fractional optimum. Three-site projections, including weighted triples, helped raise both records. On d4 a native refit of the same 14 proposals reached 11,044 on two prior banks but only 11,043 on another.
* [d8](resume_bridge.md#a-ceiling-for-every-small-panel-extension-of-a-bank) has a checked assignment at 2,213 dominating the coordinatewise excess of one tree clipped at three. That assignment satisfies the frozen bank and **every weighted projection on up to seven sampled tips plus the reference**. The analogous d7 ceiling is 4,218. These are limits on deductions from the specified systems. A feasible assignment in the relaxation need not describe a tree.
* [Sparse pricing](resume_counter.md) and [checked rounded imports](resume_points.md) now run in native Larch3. The `--target N D` option reuses a pricing basis, minimizes mass on new rows, reweights once and compares checked supports. The `--rounded` option rebuilds each row from its primitive ingredients. On earlier fixed menus native pricing kept 5, 30 and 15 projections on d1, d7 and d8 at the tested targets. Exact minimum sizes were 5, 28 and 15. Native reimport recovered the offline 28-row solution. These are compression results at earlier targets.

## Online search

The [registered comparison](resume_policy.md) starts all schedules at the same four-job hold and wide proposal on 64 new synthetic founders. The common score was 19,963 and acquisition cost 1,301.955M units per arm in aggregate. Each continuation has a 64M allowance including bootstrap, failed attempts, publication, proof and internal verification. Totals below use one-job checkpoints. Lower scores are better.

| Schedule | Final score | Saved vs ordinary | Continuation work (M) | With acquisition (M) |
|---|---:|---:|---:|---:|
| Ordinary | 19,472 | 0 | 1,049.666 | 2,351.621 |
| Fixed 1M paths | 18,783 | 689 | 1,113.618 | 2,415.573 |
| Fixed 5M paths | **18,593** | 879 | 2,211.121 | 3,513.076 |
| Resume from 1M toward 5M | 18,606 | 866 | 1,681.053 | 2,983.008 |

The fixed rule stops at the first checkpoint if a checked offer saves at least two. Otherwise the same in-memory traversal can continue. It shares the 5M job's repair allowance, so running an independent 1M job can yield a different prefix. A saved strict prefix remains available on disk. A process restart restores the grammar and starts a fresh traversal.

Resume beat ordinary on all 64 founders, averaging 13.53 points saved (95% paired bootstrap interval 11.84 to 15.22) while consuming **60% more** continuation work. Against fixed 5M it won 13, tied 32 and lost 19, saving **24%** of continuation work or **15%** with acquisition. Changing to two-job checkpoints preserved all 256 paired fresh producer histories and scores and saved about 48M units per arm. External verification and elapsed time are separate. One d4 stage ran for 76.36 seconds against a nominal 60-second search limit.

The [integrated replay checks](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/online-check.log) reconcile work on all 512 fresh and 80 historical runs. The native controller keeps fixed lifetime reserves and stops before regional or exchange work lacking a shared meter. Two fresh runs and all 80 historical runs stopped on a reserve. The historical allowance was 512M. Those stops leave search unresolved. The online mode is currently limited to unguided shared search with one founder or restored grammar. Constructive admissions are a separate experiment.

### How much did search help certification?

No live continuation raised its prior verified floor. We separately priced 237 distinct terminal source and witness pairs with 3M production and 500M verification. On resume this initially appeared to add 159 points across 15 founders. [Repricing the same 64 pre-search grammars](resume_policy.md#which-bound-changes-belong-to-the-grammar) with the same verification allowance recovered 148 points on five expensive cases. After matching that cost, resume added 11 retained points. Its signed change was +1 across ten stronger, 45 equal and nine weaker receipts. Retaining older evidence matters even after a successful tree search.

## Which physical alternative should the grammar explore?

[Active study](resume_panel.md) · [Changed Fitch messages](resume_temporal.md) · [Directed geometry and held predictions](resume_spectral.md)

These comparisons use the same founders and arrivals with a different intervention, verification allowance and producer schedule. The ordinary totals differ from the online study. The 448 registered runs and 64 later incumbent controls all replayed independently.

* Admitting a tied five-arm donor added 1,120 grammar edges. The incumbent remained at the chart root every time. Passive intake and ordinary search had identical terminal witness bytes on all 64 inputs. Starting a bounded NNI continuation on the actual donor saved 318 points over passive intake. Giving the incumbent that same extra search reduced the advantage to 32 points (95% interval −36 to 99). A six-arm window beat active by 98 at lower total work.
* Following changed Fitch messages one layer farther recovered the known missed reply. On 2,539 earlier arrivals it matched exhaustive reply prices with 15,749 full scans against 24,153. It made no additional changes to the fresh proposals over the adjacent test. The [quartet check](resume_temporal.md#why-the-first-stability-test-never-fired) explains why all four first outgoing messages change on a strict move.
* The directed operator connects strict first moves to reachable named splits on their children. A third move is priced on the actual resulting tree. Of 2,304 predictions locked before dispatch, the saving forecasts gave slightly lower squared error for the spectral filter than direct weighting (21.994 versus 22.334). Direct scored 18,987 against 18,996. They disagreed twice and spectral lost both. With a work penalty their choices coincided. The forecast study reports quote, geometry and fitting costs separately.
* Looking beyond the registered menu exposed 6,780 distinct new terminal topologies summed within founders. Of 62 extra proposals actually continued, ten beat the previous best observed branch on their founder, adding 20 points in hindsight. Seven of the ten would fail a gate requiring a strictly cheaper admission. The frozen models did not recover this additional value.

On the real historical witnesses the [first active pass](../../../ogi-phylo-results/atg-resume.GAZBbePV/natural/history.tsv) completed seven of eight jobs on d1 and d3. The [longer run](../../../ogi-phylo-results/atg-resume.GAZBbePV/natural-long/history.tsv) used the final installation with a 180-second search allowance and completed eight on every dataset. All ten accepted a neutral donor, all ten strict continuations stalled and all ten retained their previous best score. These separate trials include regional work. On d1 the full run consumed 21.46 billion native units. They illustrate the scale gap between the fresh cohort and record witnesses.

## Recommended continuation

1. **Make regional and exchange work interruptible.** Give their subjobs a common counter, save checked prefixes, and test releasing unused reserves at a commit. Begin with the historical owners that stopped early. Pair every comparison with the current scheduler and equal verification funding. Report time overshoots, failed proposals and the last usable tree and proof.
2. **Choose the first tied tree by what it opens.** Build a directed incidence matrix from neutral parents to newly reachable splits, with costs and conditional masks on the actual children. Predict the gain left after the first publication and the cost of obtaining it. Compare direct reachability, normalized and filtered operators with identical features and candidate acquisition. Lock decisions on new founders before running the continuations. Track regret at admission and after two, four and eight jobs, especially on disagreements. The 62 extra proposals are discovery data.
3. **Separate against the surviving assignment.** Bring weighted projection generation, basis restart and sparse modular separation into the native loop. Reproduce the d1 rational refit and seek the last available d7 point on the fixed small panels. For d8, start with at least eight sampled tips plus the reference, or couple occurrence variables across panels. Reject a proposed family early if the saved assignment provably survives all its inequalities. Check any stronger claim against the register above.

## Reproduction and limits

The [archive](../../../ogi-phylo-results/atg-resume.GAZBbePV/README.md) contains the [pinned executables](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/BINARIES.sha256), launch records and raw outputs. Active, online and final installations were built at different stages. Individual studies document their exact inputs and replay commands. Final CTest results were [94/94 public](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/public-tests.log) and [82/82 development certification](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/dev-repeat.log). Three development cases [timed out under load](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/dev-tests.log) on the first attempt. The full certification rerun used unchanged timeouts. Python tests passed [18/18 new](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/python-tests.log) and [31/31 previous](../../../ogi-phylo-results/atg-resume.GAZBbePV/final/previous-tests.log).

Run from the checkout with the sibling archives present. The last two checks read the work histories and reissue the all-topology verifications respectively.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=../ogi-phylo-results
Q=$A/atg-resume.GAZBbePV
sha256sum --check --quiet "$Q/final/CODE.sha256"
(cd "$Q" && sha256sum --check final/BINARIES.sha256)
python -B -m unittest discover -s docs/atg -p 'resume*test.py'
python -B -m unittest discover -s docs/atg -p 'shift*test.py'
python -B docs/atg/resume_natural.py "$Q" --long --cpus 10,12,14 --check
python -B docs/atg/resume_check.py "$Q"
python -B docs/atg/resume_records.py "$A" "$Q/final/install/bin/larch3" "$Q/final/records" --check --jobs 3
~~~
