# Which grammar alternatives warrant more search?

**A worse parent sometimes supplies the best next move. Keeping it as the sole starting point can still lose the subsequent search.** The new native constructor found 214 improving neighbors outside the incumbent neighborhood on 64 fresh synthetic founders. Its nine wins at nomination saved 11 points over incumbent-only. At the 256M publication deadline the estimated saving was 19, with a paired 95% interval spanning −6 to 51.

The strongest scheduling result came from changing **when we verify**. A follow-up using a small final proof covered all 64 founders. It used outcomes from the experiment to choose the rule and needs a fresh test. The strongest certification result was an exact limitation on d10. The entire one-hot incidence family for the current structural partition reduces to two rectangle constraints, and 61 distinct assignments still survive the expanded bank at 625.

All ten [historical intervals](alternatives_intervals.tsv) are unchanged. Six remain closed. The new native search is opt-in. The forecasting, projection discovery and branching experiments remain research drivers.

## A · From physical derivations to checked proposals

Native revision `98fe6b5` adds [standalone and shared search](../../README.public.md#search-from-other-grammar-derivations). For example, with a binary witness and an additional compatible tree, run

~~~sh
build/larch3 joint --source tree.pb --out trial --shared-grammar \
  --donor other.pb --construct alternatives --nni-mode ranked \
  --nni-slack 2 --nni-positions 4 --nni-sources 4096 --rounds 0
~~~

The [constructor](../../src/larch3_joint_alternatives.cpp) chooses one child per required physical slot and visits only decisions reachable in that derivation. It reprices complete sources, caps enumeration before deduplication and transfers selected nearest-neighbor interchange positions from the witness. A root represents a single topology for every site. Subtrees are interned using exact child identifiers in canonical order. Sparse Fitch masks and costs can then be reused across multiple derivations and changed ancestor paths. The fixed reference contributes at the root. Reconstructing the winner assigns internal states anew. The shared controller checks admission separately and records work, novelty and truncation in its ledger.

A topology can share a price with another physical encoding while conferring different future rights. In two [crossed trials](alternatives_signal.md#labels-order-and-the-actual-suffixes), changing the internal labels of the same donor topology changed which tied witness the chart chose. Swapping child order with those labels fixed did not. The suffixes finished at 312 versus 314 and 170 versus 169. These cases were selected after observing a difference.

### New synthetic founders

The [paid study](alternatives_rights.md) used 64 founders with observation identities disjoint from the previous 2,368. All arms started from the same broad openings, total 20,058. Scores are sums across founders, with lower better. The 256M column credits completed publications by that many native units per founder. The other columns compare fixed stages.

| Selection | Exchange prices | Novel improvements | At nomination | Job 2 | Job 4 | Job 8 | 256M |
|---|---:|---:|---:|---:|---:|---:|---:|
| Incumbent only | 3,328 | 0 | 19,792 | 18,894 | 18,663 | 18,619 | 18,793 |
| Random four, slack 2 | 3,860 | 43 | 19,791 | 18,896 | 18,666 | 18,619 | 18,795 |
| Ranked four, slack 2 | 3,860 | 214 | 19,781 | 18,878 | 18,658 | 18,602 | 18,774 |
| Ranked four, slack 4 | 4,640 | 347 | 19,779 | 18,879 | 18,664 | 18,608 | 18,780 |
| All binary sources and positions | 111,280 | 589 | 19,773 | 18,890 | 18,680 | 18,622 | 18,794 |

* The unrestricted winner led on 14 founders initially. Seven of those leads became losses by job eight. When the two branches were continued separately, the two-job race switched back to the incumbent-derived branch in eight of the 14 cases. Merging both donors in either order reached the single unrestricted trajectory's scores and missed **58** topologies found by the separate incumbent trajectory. This motivates keeping two active search positions in one grammar.
* The [independent oracle](alternatives_signal.md) matched 768 original and 128 additional native receipts. With slack four the prospective spectral shortlist, a shuffled operator and a direct control all achieved 19,773. Ordering children by size and minimum name also reached that score in the final native build. On the prior cohort the latter rule missed five points. Recomputing the three local branches and borrowing the incumbent exterior recovered both cohorts' full one-step scores with just two exchanges per nearby source in a retrospective test. Ranking still examined all 52 positions.
* On the fresh exhaustive workload, reusing sparse profiles reduced calculations from 3,064,068 to 143,828. Python path-only evaluation already took 0.650 seconds versus 0.657 with caching. These counts establish reuse. They do not measure a native speedup.
* [Integrated replay](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/integrated/fresh.tsv) with the final binary reproduced all 64 ranked slack-two prices and all 63 strict donor files byte for byte. One founder had no gain. The controller charged 9,895,299 proposal units. The table uses the earlier frozen standalone producer and the actual paid branches, with the original 9,950,480 quote units. Additional controls for planning cost, verification ownership and the offline spectral producer are in the paid study.

### Historical openings

All ten historical witnesses had fans. The [integrated trial](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/integrated/history.tsv) adds a single `refine` pass with four positions, slack two and 128 physical sources to the previous complementary pair. Input grammar, witness and donor bytes were checked against the prior run before the new proposal. Both trajectories receive four search jobs. The global columns retain the strongest independently checked owners from the entire history.

| Case | Previous four jobs | With construction | Global lower | Best tree | Gap |
|---|---:|---:|---:|---:|---:|
| d1 | 12,374 | 12,328 | 11,015 | 11,870 | 855 |
| d2 | 496 | 495 | 493 | 493 | 0 |
| d3 | 9,405 | 9,405 | 7,938 | 9,364 | 1,426 |
| d4 | 14,495 | 14,484 | 11,044 | 14,229 | 3,185 |
| d5 | 394 | 394 | 392 | 392 | 0 |
| d6 | 853 | 854 | 853 | 853 | 0 |
| d7 | 4,261 | 4,259 | 4,247 | 4,247 | 0 |
| d8 | 2,220 | 2,220 | 2,217 | 2,217 | 0 |
| d9 | 1,809 | 1,799 | 1,770 | 1,770 | 0 |
| d10 | 632 | 635 | 625 | 629 | 4 |

The total fell from 46,939 to 46,873, with five wins, three ties and two losses. Work rose from 749,659,125 to 936,954,474 (+25.0%), including 105,976,210 for construction. This is a fixed-job comparison. It cannot establish an equal-cost improvement. The d6 and d10 regressions both followed strict initial gains.

A [separate control](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/integrated/limits.tsv) repriced all ten starting snapshots under four standalone policies. **Every policy achieved the same best immediate price on each dataset**, totaling 47,186 from a literal 47,279. Nine of ten admissions improved. The standalone command also exports the unchanged d5 winner.

| Rule | Physical paths scanned | Eligible including witnesses | Novel neighbors | Truncated cases | Quote work |
|---|---:|---:|---:|---:|---:|
| Refine incumbent only | 0 | 10 | 0 | 0 | 104,974,870 |
| 128 sources, slack 2 | 1,172 | 38 | 4 | 9 | 106,777,841 |
| 4,096 sources, slack 2 | 33,796 | 214 | 11 | 8 | 147,371,623 |
| 4,096 sources, slack 4 | 33,796 | 467 | 21 | 8 | 147,510,645 |

All three alternative scans exported identical files per dataset. The incumbent control uses stored traversal order and differed in tied donor bytes on d2 and d4. Only the 128-source arm received the four-job continuation here. Even the widest scan found no eligible second source on d1, d3, d4, d6 or d7. A larger prefix of the same enumeration appears inefficient for finding competitive alternatives on these grammars.

## B · Choosing a challenger and funding verification

The [separate scheduling experiment](alternatives_panel.md) used the same synthetic founders starting at the singleton. The previous installed release ran the three original openings. It uses different proof budgets and paid continuations from part A. We fixed the forecasts before acquiring openings and sealed 2,816 schedules before buying suffixes. Each policy pays for every start it uses. The best checked tree and strongest verified proof can come from different branches.

At 256M, starting once scored 18,631. After paying all three openings, continuing only the leader scored 18,614. Keeping a second by price scored 18,593, linear ranking scored **18,579**, spectral residual scored 18,590 and a shuffled residual scored 18,585. Linear saved 35 points over the three-start leader (paired 95% interval 10 to 64). The estimated saving for the residual over linear was −11 (−30 to 3). The one-start arm was preferable at 64M and 128M. These are publication cutoffs. The original implementation charged invocations that finished late.

The [temporal analysis](alternatives_race.md) localizes the reversal. On 13 founders the two models picked distinct challengers. Those switches explain all 11 lost points. A normalized incidence correction alone saved four on the earlier cohort and two here. The quadratic term alone reproduced the swing from +10 to −11. At one quarter of the fitted correction, gains were three on each panel, with only four and two non-tied outcomes. These ablations were selected retrospectively.

**Timing transferred more reliably.** A forecast conditioned on the next solver call reduced mean absolute error for finishing both continuations from 101.82M to 21.35M. Rechecking before each continuation avoided all continuation overruns at 256M with the same endpoints for linear and residual. Ten founders still fell short during opening purchases. All ten had reported unresolved verification at bootstrap. One stopped 59 work units below its allowance, so a test for exact exhaustion would miss it.

In a [follow-up](alternatives_panel.md#combining-the-two-diagnostics) we deferred repeat attempts on those ten, continued all three arms, then bought a proof on the winning literal with 128k production and 1M replay units. All ten acquired a verified floor. Among 25 distinct saved literals, 25 verified at 128k, nine at 256k and none at 512k or higher with the same replay budget. The proof selected by a larger search can be more expensive to verify.

Combining this rule with linear selection and continuation checks on the other 54 gave **18,512 upper and 12,924 lower** with all 64 covered, versus 18,523 and 12,922 for residual. With planning charged before dispatch, linear spent 10.972B and peaked at 249.103M per founder. No bill exceeded 256M in this replay. These are sums of independent synthetic intervals. The trigger and caps were chosen after looking at outcomes. This remains a measured combination of actual reruns and saved prefixes, with no guaranteed live cap.

## C · What does it cost to replace a defeated assignment?

Each proposed assignment specifies the entire site vector and any auxiliary occurrence counts. The response of each prospective inequality can be scored across those same complete assignments. We measured which responses were genuinely different and then searched for a new assignment satisfying the enlarged system.

1. **Project out redundant variables.** In [the fixed d10 partition](alternatives_branch.md), a checked elimination order after splitting one label bounds every one-hot nullity by one. Additional elimination orders localize all dependent sets to two observed rectangles. Writing `C_i` for the slack in block i before paying occurrences, nonnegativity and the two inequalities `C_0 + C_2 ≥ 1` and `C_1 + C_2 ≥ 1` suffice for an integral lift through every such incidence and bridge. This removes 774 auxiliary variables from search. Mixed rounded cuts omitted during search are checked after lifting. For the earlier U6 proof, the projected search reduced pivots from 98,028 to 87,330 and leaves from 79 to 63. Native verification slightly increased from 1.920B to 1.923B. The public verifier receives the expanded original inequalities.
2. **Strengthen individual projections.** The [attachment chart](alternatives_cover.md) considers observed articulations and terminal attachments across component subsets. A single upgrade on 28 sites excluded all 16 starting points. Ten upgrades raised the pre-ceiling charge to about 624.1683. Later replacements survived. On wide row 449519 a separate unpruned calculation supports score 103, enough to exclude 15 of 64 later challengers. Native replay rejected 103. We gave this row no credit.
3. **Separate coverage from fractional price.** Across [188,896 offers](alternatives_dual.md), the best single row excluded 110 of 132 tested points. Two rows together excluded 128, equaling the entire pool. The second doubled the cheapest repair from one site transfer to two for one prior witness with no further LP gain. This is a minimum pair for that finite panel. One row came from direct generation and the other from the shuffled generator. In a subsequent targeted search, 104 useful rows yielded only three distinct binary response profiles. A spectral advantage remains unestablished.
4. **Reseparate and reprice.** [Joint two-site additions, attachment upgrades, regrowth and parity cuts](alternatives_growth.md) raised the strongest verified charge from 624.0877150654 to **1,560,811,256,613 / 2,500,000,000 = 624.3245026452**. The latter uses 900 primitives and 42 cuts. The final larger bank's refit lost 0.0000000007 in exact conversion. Both round up to 625. The previous [126-primitive proof](preserve_results.md) remains sufficient for the integer result.
5. **Find the new obstruction.** Of 195 site-distinct assignments on the wide bank, 57 still passed every one of the final 821,415 inequalities. Four other branch solutions also passed. Two independent audits agreed on all coordinates of the resulting **61** assignments. The finite relaxation therefore has integer optimum exactly 625. More branching or valid rounded combinations of these same rows cannot establish 626. None of the assignments establishes that a tree of score 625 exists.

## Next experiments

* **Two active search positions in one grammar.** Let the incumbent-derived donor and a nearby challenger each initiate priced moves, even when the shared minimum stays put. Compare with one merged position and two separate trials. For larger grammars, try visiting low-excess sources near the current traceback before taking a long physical prefix. Compare against identical child order and fan resolution. Count exclusive proposals surviving admission at jobs two, four and eight and measure total paid work. Test the direct local-branch rule before increasing exchange quotas.
* **Prospective scheduling.** Freeze the bootstrap status trigger, 128k/1M final allowance and per-call admission check on new founders. Charge planning before dispatch and enforce a hard remaining budget within calls. Compare price, linear, incidence only, a shrunk challenger contrast and within-founder shuffle. Retain the full spectral model as a diagnostic. Report missing proofs, overruns, loss of a previous endpoint and future proposals acquired only through the second position.
* **Change the d10 relaxation.** First test a metered, independently verified attachment fallback on row 449519 and exhaustive tiny controls. Find a second partition where the 61 witnesses have little slack and new rectangles occur away from the original shared block. Tie site costs across partitions, give each separate occurrence variables and enforce a common payment budget. Price connectivity before shortlisting paired site additions. Deduplicate identical violation responses for steering, retain the exact inequalities for verification and evaluate the cheapest new replacement after each batch.

## Recheck

The [native replay register](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/release/full/grade/receipts.tsv) contains the original 138 receipts byte for byte followed by 23 new d10 receipts. A second full replay matched. The six closed optima also passed their separate check. All 109 public tests and 97 development certification tests passed across the initial runs and retries. Discover in both builds and Realize in the public build exceeded their time limits on the first run and passed separately. The [new native test](../../tests/topology_certify/alternative_nni_cli.py) includes a six-tip case with prices 24 and 25 where the second parent alone reaches 23. The eight Python study suites listed below passed 276 tests including 43 new ones.

The [archive](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/README.md) keeps the executables and original absolute paths. The component reports give their own generation and check commands. From the repository root with the archived research environment available, use

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
V=$A/atg-alternatives.IorJGfXi
G=$V/release
M=$A/atg-memory.Vqv2L2c4
sha256sum --quiet -c "$G/CODE.sha256"
for s in alternatives preserve bundles foundry active memory reach violation; do
  python -B -m unittest discover -s docs/atg -p "${s}*test*.py" || exit 1
done
python -B docs/atg/alternatives_native.py "$V" fresh --check
python -B docs/atg/alternatives_native.py "$V" history --check
python -B docs/atg/alternatives_limits.py "$V" --check
python -B docs/atg/alternatives_ledger.py "$V" "$G/full" --check
cmp docs/atg/alternatives_intervals.tsv "$G/full/grade/intervals.tsv"
python -B docs/atg/memory_optima.py "$M" "$G/final/bin/larch3" "$M/release/optima" --check
~~~

The integrated checks validate stored calls, independent replay records, prices, files and costs. The limits and ledger checks execute new native processes. No prediction, projected LP, search cap or unverified row supplies a published global endpoint.
