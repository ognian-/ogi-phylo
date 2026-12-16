# Rounded cuts and projection reuse on d1

**The verified global floor rose from 11,007 to 11,015.** The new interval is [11,015, 11,870], leaving 855 open. The [v5 receipt](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/merged/d1/proof.txt) was issued with an offline rational refit. The public native verifier accepted it in 571,608,037 work units on the [original source](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/merged/d1/source.pb). The [separate arithmetic audit](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/merged/d1/checked.json) agrees. This is one dataset and an exploratory search. There is no speed or generalization claim.

## What earned the increase

Start with the [17,204-row continuation](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/refresh/round-2/result.json). An integer assignment capped that bank at 11,007. Adding more mathematical consequences of those same inequalities cannot exclude it. New shared-topology observations are essential.

| Bank or change | Unrounded LP estimate | Verified floor |
|---|---:|---:|
| [422 projections on the continuation](../../../ogi-phylo-results/atg-resume.GAZBbePV/bridge/rational/d1plus/run.json) | 11,011.4224 | 11,012 |
| Further rounded separation | 11,011.7616 | — |
| [Keep 24 new rounded rows and 35 complementary projections](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/issued/d1/run.json) | 11,012.0879 | 11,013 |
| [Separate four-site branch on the continuation](../../../ogi-phylo-results/atg-resume.GAZBbePV/bridge/rational/d1star/run.json) | 11,013.2989 | 11,014 |
| Add 65 distinct projection rows from that branch to the 11,013 bank | 11,013.8059 | — |
| One modular elimination pass | 11,013.9551 | — |
| [Two passes, retain 11 more rounded rows](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/merged/d1/run.json) | **11,014.0544** | **11,015** |

The 422-row and four-site branches came from the [projection experiments](resume_bridge.py). The starting comparison is the [previously verified d1 result](shift_points.md). Dashes indicate search diagnostics with no separate receipt. The final unrounded charge is exactly 519724206301/47187365. The mod-5 residual adds 127144/47187365. The raw charge already crosses 11,014.

The [proposal code](resume_points.py) combines sparse tableau reduction with modular elimination on integer-scaled rows. Search uses the current numerical LP assignment to restrict attention to tight or nearly tight constraints. Each proposed combination is then reconstructed on **every** column. The final selection may change sharply after imposing new projection inequalities. In the 11,013 step we retained 24 of 37 previously active new cuts after adding more pair and triple candidates, keeping 35 of those projections. These include weighted triples. The extra 65 projections then changed which modular combinations were useful. On the merged bank, [two rounds](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/iter-union.log) generated 278 distinct candidate images. Eleven received positive mass on the last numerical basis. All ingredients of the final rounded rows are primitive. No rounded row depends on a previous rounded row.

A parallel search for another large batch of pair and triple projections on the merged bank did not report an optimum under a 60-second solver budget. Its outcome remains unresolved.

The [11,013 run](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/endorse/stdout) also exercised joint native import of 35 projections and 24 rounded proposals. Its emitted checkpoint matched the independently constructed 17,685-row bank byte for byte. The native solver hit 16,384 pivots and issued 11,008. The 11,013 and 11,015 results both use offline refitting with exact replay. The remaining engineering opportunity is to exploit an external sparse basis or restart after the native pivot cap.

## Checked proposals

Supply `--rounded FILE` after any projection or target selection and before `--converge --points FILE` in `joint --widen-counter`. An output bank is required. The header and two records per proposal are whitespace separated.

~~~text
ROUNDED1 SITES COLUMNS BASE PRIMITIVES COUNT
K DIVISOR N PRIMITIVE0 MULTIPLIER0 ...
R RHS 1 WIDTH COLUMN0 SIGNED_VALUE0 ...
~~~

Primitive ordinals refer to the current post-selection bank. Primitive and column indices are zero-based, strictly increasing within a row. Each multiplier lies strictly between zero and the divisor. Supply 1 through 65,536 proposals in at most 64 MiB. The native reader charges work and scratch memory and compares the entire claimed sparse image. Header dimensions alone cannot identify a bank. The numerical row is always rebuilt from the checked ingredients. A failed import restores all four appended buffer lengths. Successful checkpoints retain the recipes. Existing `cuts` counts fresh discovery while `round_read`, `round_terms` and `round_bytes` describe the import.

For integer-scaled primitives \(a_i z\ge b_i\), sum their integer numerators with nonnegative multipliers \(m_i\) and divide by \(d\). Replacing each coefficient by \(\lceil\sum_i m_i a_{ij}/d\rceil\) can only increase the left side because all coordinates of \(z\) are nonnegative. It is now integral and therefore at least \(\lceil\sum_i m_i b_i/d\rceil\). This applies to negative occurrence coefficients as well. A primitive's original divisor has already been cleared. The importer calls the same checked arithmetic as v5 replay. Publication requires independent verification of the resulting receipt.

## A finite cardinality result

The earlier [five-offer study](shift_points.md) found four possible completions on a fixed historical menu. Two, numbered 20 and 58, failed to cross 11,006 under ordinary exact LP pricing. The other two succeeded. We revisited the two weaker cases on the original 15,799-row checkpoint, importing the same four mandatory projections and one of the disputed offers in each arm.

The [finite menu](resume_points_cover.py) combines all 2,433 triangles of the pre-import unit conflict graph with 547 other distinct rounded images from the two six-pass searches. The latter use only pre-import primitive ingredients. No choice-dependent recipe is eligible. The pools were mined on both cases. This is a joint diagnostic, with no held-out claim.

For these 2,980 additional inequalities, the **minimum number required to raise the raw LP above 11,006 is three for 20 and two for 58**. These counts apply to unrounded LP packing on this fixed system. A modular correction or an enlarged menu can change them.

* Search minimizes the sum of unpaid violations on the candidate menu at a site budget of 11,006. Convert each proposed point to integer numerators and a common denominator. Check every original inequality and recompute all violations exactly. A sufficient menu must hit every resulting violation set.
* On [choice 20](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/mass/cover20.json), three points with denominators 5, 2 and 6 violate disjoint sets of sizes 2, 2 and 48. On [choice 58](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/mass/cover58.json), the last two points violate disjoint sets of sizes 50 and 2. These fractional assignments are LP upper certificates only.
* The matching [three-row menu](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/mass/common.txt) consists of triangles on one-based sites (2438, 3437, 8105), (2747, 5675, 5705) and (3534, 5675, 6785). Its first two rows suffice for 58. Each cut sums three old pair conflicts and rounds after division by two.

Native results use zero fresh discovery rounds. Each [arm](../../../ogi-phylo-results/atg-resume.GAZBbePV/points/native) has the same five projections and pricing points, a 16,384-pivot limit and exact receipt replay on publication. Active and full pools may include completion-dependent ingredients. Work excludes offline proposal generation.

| Completion | Extra rows | Exact packing | Residual | Endpoint | Native work |
|---|---:|---:|---:|---:|---:|
| 20 | 0 | 55029/5 | 1/5 | 11,006 | 1,008,745,031 |
| 20 | 2 | 11006 | 0 | 11,006 | 1,010,203,121 |
| 20 | 3 | 132073/12 | 1/6 | 11,007 | 1,614,614,526 |
| 20 | 7 active | 44025/4 | 1/4 | 11,007 | 1,683,640,023 |
| 20 | 285 full | 44025/4 | 7/80 | 11,007 | 2,776,178,991 |
| 58 | 0 | 88047/8 | 1/24 | 11,006 | 1,218,836,791 |
| 58 | 2 | 198109/18 | 1/9 | 11,007 | 1,791,137,477 |
| 58 | 3 | 132073/12 | 1/6 | 11,007 | 1,651,734,779 |
| 58 | 6 active | 33019/3 | 2/3 | 11,007 | 1,616,941,290 |
| 58 | 547 full | 33019/3 | 2/3 | 11,007 | 1,724,482,143 |

The same 11,007 integral assignment survives all ten banks. This controlled recovery equals the previous record. On choice 20 the sparse and full pools obtain the same raw charge but different modular residuals. Tracking the price distribution matters even at equal LP value.

## Reproduction

The archived proposal files fix the numerical search choices. The first three checks reconstruct the banks and witnesses or exercise native publication. The fourth replays the ten pilot arms and compares the archived ledger. The last reconstructs the final extension, refits and issues a fresh receipt in a new directory. Solver tie breaking may affect regeneration.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-resume.GAZBbePV
P=../ogi-phylo-results/atg-shift.vh99z6DD/points
A="$Q/points"
L="$Q/final/install/bin/larch3"
python -B tests/topology_certify/round_cli.py "$L"
python -B docs/atg/resume_points_extend.py "$Q" --check
python -B docs/atg/resume_points_cover.py "$P" "$A" "$A/mass" --check
python -B docs/atg/resume_points_run.py "$P" "$A" "$A/native" "$A/larch3" --check
python -B docs/atg/resume_points_extend.py "$Q" --out "$(mktemp -d)" --binary "$L"
~~~

To regenerate the earlier controls, run `resume_points.py BANK NEW/deep20 --rounds 6` and the corresponding 58 arm on the archived choice banks. Use the resulting directory as the study argument to `resume_points_cover.py` and `resume_points_run.py`, omitting `--check`. The [native regression](../../tests/topology_certify/round_cli.py) includes malformed arithmetic, a nested cut, a late failure after valid rows, signed rounding, work and memory limits, and replay after deleting the discovery artifacts.
