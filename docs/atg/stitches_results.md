# Which combinations survive a change of target?

*17 December 2026 · [Previous phase](repairs_results.md) · [Experiment archive](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/README.md) · [Register](stitches_intervals.tsv) · [Portable d10 proof](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/release/larch3-d10-628-cover.tar.gz)*

**No d1–d10 endpoint moved.** On d10 we can exclude every one of the 861 recorded integer assignments at 628. We can also exclude every two-step binary tree bisection and reconnection (TBR) route from the registered tree through a first score of at most 631. Both searches have explicit boundaries. A different 628 assignment or a longer route remains possible.

**The opening that won after eight jobs was behind after four.** On 64 fresh synthetic founders a race between two physical trees in one grammar saved 41 points over starting from the same merged winner. It spent an extra 504M work units. On a separate 64 founders, moving most proof work to the end retained every tree score and saved 13.73% of work, with two weaker individual lower bounds. Keeping the earlier physical witnesses available for proof is valuable even after a different trajectory wins the tree search.

## Global evidence

The [212 native checks](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/release/register/grade/receipts.tsv) include 200 prior receipts, ten version-five controls at 627 with new zero-price premises and two version-six challengers at 628. Match observations, reference, unit costs, free internal states and UA cost zero before combining independently verified owners. All bounds below cover all topologies. The [final binary replay](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/release/final-replay.tsv) includes every current endpoint owner and all twelve challengers. Six exact optima also passed separate joint replays.

| Dataset | Global lower bound | Best tree | Gap |
|---|---:|---:|---:|
| d1 | 11,015 | 11,870 | 855 |
| d2 | 493 | 493 | 0 |
| d3 | 7,938 | 9,364 | 1,426 |
| d4 | 11,044 | 14,227 | 3,183 |
| d5 | 392 | 392 | 0 |
| d6 | 853 | 853 | 0 |
| d7 | 4,247 | 4,247 | 0 |
| d8 | 2,217 | 2,217 | 0 |
| d9 | 1,770 | 1,770 | 0 |
| d10 | 628 | 629 | 1 |

### How d10 escaped the first 60 assignments

[Replacement search](stitches_branch.md) found 167 nearby assignments, then enumerated 823 in their 24-site coordinate box. Relative to the 629 tree, one upward step and two downward steps suffice to reach 19 different feasible assignments in the intermediate relaxation. For example, raise site 11 and lower 39 and 57, counting from one. The new vectors need neither of the formerly common increases. The 15-site box around the 19 yielded 35 assignments. Three other assignments complete the roster of 861. These are vectors of site costs. Realizability on one tree would be a further condition.

Three complementary constructions mattered.

* [Projection fibers](stitches_triple.md) enforce the same split of a repeated projected genotype in two tight incidence graphs. Observations linked by equality on either partner must use the same copy. Eleven inequalities exclude the original 60. Four menus cover all 823 box members but only two of the 19 closest alternatives. Exhaustive small checks covered 200,700 observation sets, including 40,899 positive charges.
* [Hidden genotypes](stitches_growth.md) require both levels of a weighted site budget to use the same completion of a one-mutation graph. The native checker handles zero or one unobserved genotype at the projection floor and charges slack if that premise fails. Nine two-level cuts add 294 exclusions beyond 36 from 924 single-level cuts in the 823 panel. The ten formerly common change sites alone admit a 42-change topology under the joint caps.
* [Adaptive pair generation](stitches_dual.md) retargets the search after exact separation. Eleven pairs exclude all 19 nearby alternatives and all 31 later survivors, with overlap. They exclude zero of the original 60. At 32 nominations the historical violation spectrum reached 44 of 48 neighbors and 348 of 763 further assignments, ahead of direct coverage at 34 and 132. Uniform draws had medians of 44 and 372. These are transfer tests within one explored problem. There is no demonstrated spectral edge over sampling.

The final bank holds 1,211,872 inequalities. The numerical root rose from 626.490590 to 626.498086. One batch eliminated 146 witnesses with no measurable root change. The 15-claim cover consists of six fiber, eight pair and one triple claim. Its premises pass native verification alongside the 467-leaf split proof. The finite coverage count comes from checking the recorded vectors separately. The verifier establishes the global floor of **628**.

### Did the new claims contribute to the proof?

Refitting 77 leaves improved 43 by more than 0.000001, at most 0.038761. None of those payments excludes 628 at the corrected 253-unit cap. In the reissued proof before adding the cover, eight fiber claims and one hidden-genotype claim received positive mass. The [exact ablation](stitches_credit.py) keeps all masses and branch corrections fixed. Replace each fiber bonus by the best of fractional pair packing, triple and disjoint-center bonuses on the same operands. For the hidden row, keep the projection premium and use singleton floors or price the two levels independently. [All nine claims help](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/release/credit.json). Eighteen leaves weaken by up to 0.095776 and all still exclude 627. Refitting and ablation measure different effects.

| d10 certificate | Verified lower | Verification work |
|---|---:|---:|
| Prior owner | 628 | 6,876,122,513 |
| Repriced branches | 628 | 7,844,062,646 |
| Repriced branches and finite cover | 628 | 7,952,082,966 |

The older owner stays in the register. Unrestricted splitting ran for 300 seconds, reaching 230 nodes and 334,291 pivots without completing a proof or finding a fresh assignment. Two distance-two integer candidates failed on two and one omitted rows respectively. The 115-second follow-up ended unresolved.

### Could the known tree realize a different combination?

The [two-edit search and coherent chart](stitches_signal.md) retained 127,894 distinct named physical topologies after 129,499 qualifying first moves. Safe lower screens reduced 365,113,075,932 possible second moves to 82,288,145 pair evaluations. None reached 628. In a separate experiment, 35 beam runs retained 19,776 trees counting repeats. Adding a layer of rotations to their pooled grammar grew 24,910 observed partitions to 888,903 on 357,613 internal clades. Exact profile DP took 64,496,496 joins, with 6,301,245 distinct local messages before dominance and at most 168 surviving profiles per clade. The best derivation used 76 generated rules and still scored 629. The chart minimum applies only to this grammar.

## Paying for construction, continuation and proofs together

[Native options and example](../../README.public.md#move-both-ends-of-a-connection) · [Constructor](../../src/larch3_joint_tbr.cpp) · [Budget controller](../../src/larch3_joint.cpp) · [Independent replay](../../tools/larch3_joint_replay.py)

The online controller reserves proof work and accounts for donor admission and readbacks. It charges actual construction work once, even for an interrupted scan. With `--online-release` the controller can transfer up to half of unused producer work to intake. `--tbr-smaller` applies the shortlist only to the smaller attachment side, breaking ties toward the child. `--tbr-reuse` reserves 64 MiB inside the memory limit for directed messages across passes of one call. It checks the reference and exact variable-column deviations in leaf order and interns unordered child identities recursively. It reclaims stale rows and can fall back to cold evaluation. Both options are opt-in. The [CLI tests](../../tests/topology_certify/tbr_cli.py) include cold versus warm four-state scans, partial payment, one-slice release and ledger tampering.

### Historical starts

[Restored d1–d10 runs](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/history/outcomes.tsv) start at a pooled 47,279. Each case gets 256M, including up to 80M for construction, four two-job slices, seed 788039, immediate paths up to 5M and terminal proof budgets 3M/12M. These are continuations from historical grammars. Compare literal scores separately from completed chart admissions.

| Opening | Final literal sum | Jobs | Scan work | All work |
|---|---:|---:|---:|---:|
| Ordinary | 47,114 | 80 | 0 | 683,047,765 |
| K32 | 46,696 | 72 | 85,237,702 | 733,498,389 |
| Smaller side K2 | 46,696 | 72 | 84,765,052 | 733,083,507 |
| K32 up to three passes | 46,622 | 72 | 170,618,395 | 1,105,952,799 |
| Same with reuse | 46,622 | 72 | 170,858,478 | 1,106,166,144 |

d1 accounts for 353 of the 418 points saved by K32, and 412 of 492 with three passes. Excluding d1 leaves 65 and 80 points. On d10 ordinary search finished at 630 and the TBR arms at 634. On d4 each TBR arm published a 14,483 literal while the chart stayed at 14,510 pending repair and no subsequent job ran. Excluding both d1 and this 27-point literal difference leaves 38 and 53 points. The archive retains the initial grader that flagged the pending admission and the corrected grader on unchanged calls.

The warm historical runs reused 6,868 rows including 3,019 internal messages. Indexing added a net 240,083 scan units. On a separate [d4 repeat](../../../ogi-phylo-results/atg-stitches.OhN7cZKH/release/ledgers.json) from 14,229 every tested arm reached 14,228 then 14,227. K32 with reuse kept identical witnesses and 238,700 pair prices while cutting scan work from 105,161,877 to 104,728,262. The bank used 19,816,696 bytes. Smaller-side K2 used 214,089 prices and 102,007,285 work. Uncapped search used 23,947,876 prices and 330,588,376 work. Cache reuse depends on the ratio of avoided site operations to indexing cost.

### Fresh openings

[Opening comparison](stitches_rights.md) used 64 founders and 16 paired four-allele controls, seed 7719462. The 832 continuations include a tighter-budget rerun. All 160 integrated checks matched their corresponding standalone purchases through the final witness and grammar. Each main policy had a 256M ceiling per founder. Actual spend varies. The table totals separate synthetic instances from the same 20,819 starting score. A lower tree sum and higher verified lower sum are preferable. Intervals below are unadjusted paired 95% resampling intervals across founders for a fixed optimizer seed.

| Purchase | Job 4 | Job 8 | Lower sum | Work M |
|---|---:|---:|---:|---:|
| Ordinary | 19,171 | 18,982 | 12,858 | 2,096.5 |
| Conditional relabeling | 19,058 | 18,992 | 12,856 | 1,975.4 |
| Integrated K32 | 19,007 | 18,934 | 12,857 | 1,906.2 |
| Buy both, pick winner | 19,010 | 18,941 | 12,857 | 2,011.8 |
| Merge and follow winner | 19,004 | 18,936 | 12,857 | 2,032.7 |
| Merge and race both | 19,152 | **18,895** | 12,856 | 2,536.9 |
| Relabel then K32 | **18,958** | 18,935 | 12,854 | **1,795.7** |

Integrated K32 saved 48 points [−22, 117] and 190.3M work over ordinary. It matched the uncapped one-pass optimum on all 80 small inputs, though the shortlist itself cost work. The race saved 87 points [29, 147] over ordinary, with 34 wins, 15 losses, 15 ties and 440.4M extra work. Against the identical merge its lead progressed from −148 to −8 to +41 [7, 82] over jobs four, six and eight. In retrospect, all 41 points came from the 17 founders that took one TBR slice then three label slices. That order is observable only after decisions have been made. On the four-allele supplement, serial relabeling then K32 saved 45 [15, 74] over ordinary and used 1.73M less work. The verified lower sum fell by one.

### Forecasts and proof timing

[Terminal proof schedules](stitches_panel.md) and [temporal forecasting](stitches_race.md) share a second fresh cohort of 64 founders, seed 7719461. We priced 960 search policies and 576 proof timing runs under 256M per founder and policy. Fourteen founders lacking an initial lower owner share a common fallback. Observations from discarded branches are usable only after paying for them.

| Policy | Tree sum | Lower sum | Work B |
|---|---:|---:|---:|
| Guarded, earlier combined verification | 19,300 | 12,936 | 11.394 |
| Guarded, conditional terminal verification | 19,300 | 12,935 | 9.830 |
| Keep two branches with no extra probe | 19,290 | 12,935 | 9.918 |
| Probe third and use summed strict gains | 19,286 | 12,934 | 10.346 |
| Dynamic physical features | 19,290 | 12,933 | 10.350 |
| Spectral residual on disagreement | 19,291 | 12,933 | 10.355 |
| Shuffled residual | 19,292 | 12,933 | 10.355 |

Delaying verification under guarded search preserved all 64 trees, raised one lower bound and lost two. The job-four strict probe saved four points [−14, 22] over keeping two branches. The spectral adjustment changed the score by one point against either neighboring control, in opposite directions. There is no basis yet for enabling that selector by default.

Two **post hoc** replays deserve prospective tests. On 42 guarded founders, checking the losing branch at the checkpoint preceding the winning score recovered both weaker proofs. The resulting 19,300 / 12,937 used 9.967B, saving 12.52% against combined verification. Separately, finishing two tails before buying a third with a protected verification reserve improved eight founders and harmed none. Keeping the proof from the previous winner yielded 19,270 / 12,935 at 10.733B, roughly 815M more than keeping two. Both rules recombine measured calls after seeing outcomes.

## Recommended continuation

1. **Find the next d10 assignment or certify its absence in a defined domain.** Split the distance-two domain by the pair of increased units, allowing repeated sites. Carry forward separating rows and warm-start the restricted integer solver. For every replacement, combine fiber, hidden-genotype and adaptive pair proposals, then measure exact branch payments at cap 253. Keep unrestricted search running separately. A solved distance layer alone cannot certify 629.
2. **Cross the observed tree barrier.** Extend the first-move ceiling to 632 or add a third edit with exact dominance and physical topology identity. Prioritize residual costs around the near-tree assignments. Preserve different resolutions that share a site vector. Reuse directed messages only where predicted saved work justifies the index.
3. **Test retention at equal spend.** Freeze a forecast of the value of buying a label challenger before paying for the probe. Compare racing, delayed third tails and spending the same allowance on the current winner. Retain the best tree and price an independently selected predecessor for proof. Use fresh base and multiallelic founders. Test a spectral correction specifically on the survival of a displaced opportunity against direct, shuffled and uniform controls. Report paired endpoints and actual work separately.

## Verification

118 public tests, 106 development certification tests and 468 Python tests across twelve suites passed. The [ledger audit](stitches_validate.py) checked 2,709 calls with the final replay helper. The prospective panel report keeps the import layout recorded in its manifest. Run Ruff for that script in `docs/atg`, where its local imports are recognized. Start the following commands at the repository root with the archived numerical environment and sibling results. The full register command rechecks all 212 receipts.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
S=$A/atg-stitches.OhN7cZKH
K=$S/release
C=$K/final/bin/larch3
sha256sum --quiet -c "$K/CODE.sha256"
(cd "$S" && sha256sum --quiet -c release/EVIDENCE.sha256)
for s in stitches repairs turns cursors alternatives preserve bundles foundry active memory reach violation; do
  python -B -m unittest discover -s docs/atg -p "${s}*test*.py" || exit 1
done
for s in validate credit history replay; do
  python -B "docs/atg/stitches_${s}.py" "$S" --check || exit 1
done
python -B docs/atg/stitches_ledger.py "$S" "$K/register" --check
cmp docs/atg/stitches_intervals.tsv "$K/register/grade/intervals.tsv"
M=$A/atg-memory.Vqv2L2c4
python -B docs/atg/memory_optima.py "$M" "$C" "$M/release/optima" --check
tmp=$(mktemp -d)
tar xzf "$K/larch3-d10-628-cover.tar.gz" -C "$tmp"
(cd "$tmp/d10-628-cover" && sha256sum --quiet -c SHA256SUMS && "$C" --script-mode submission --script verify.l3)
~~~

To repeat the historical d4 scan with the final executable, use a fresh destination. A stopped joint run may return 3. Check its ledger and witnesses before using its output.

~~~sh
"$C" joint --source "$A/atg-ab.AcpRA1PF/proofs/d4/lower/source.pb" \
  --out "$tmp/d4" --shared-grammar --construct tbr --tbr-positions 32 --tbr-reuse \
  --construct-passes 3 --construct-work 600000000 --unguided --rounds 0 \
  --online-work 1800000000 --online-release --final-proofs 24000000/100000000 || test "$?" = 3
~~~
