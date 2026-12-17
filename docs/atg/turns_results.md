# Two changes to the historical record

**d10 has a verified global minimum of either 628 or 629.** A 467-leaf split proof raised the floor by one. **The d4 tree improved twice, from 14,229 to 14,227.** Both moves changed the attachment point on each side of a cut. Six historical optima remain closed.

[Current register](turns_intervals.tsv) · [Previous register](cursors_intervals.tsv) · [189 native checks](../../../ogi-phylo-results/atg-turns.jvVVmx1v/release/register/grade/receipts.tsv) · [d10 proof kit](../../../ogi-phylo-results/atg-turns.jvVVmx1v/release/larch3-d10-628.tar.gz) · [d4 tree and proof kit](../../../ogi-phylo-results/atg-turns.jvVVmx1v/release/larch3-d4-11044-14227.tar.gz)

| Dataset | Verified global lower bound | Best verified tree | Gap | New result |
|---|---:|---:|---:|---|
| d1 | 11,015 | 11,870 | 855 | |
| d2 | 493 | 493 | 0 | |
| d3 | 7,938 | 9,364 | 1,426 | |
| d4 | 11,044 | **14,227** | 3,183 | Tree −2 |
| d5 | 392 | 392 | 0 | |
| d6 | 853 | 853 | 0 | |
| d7 | 4,247 | 4,247 | 0 | |
| d8 | 2,217 | 2,217 | 0 | |
| d9 | 1,770 | 1,770 | 0 | |
| d10 | **628** | 629 | **1** | Floor +1 |

The [register builder](turns_ledger.py) replayed all 171 prior receipts with the final public executable and required the prior table to match byte for byte. It then verified two d4 witnesses and 16 d10 receipts. The register keeps the strongest independently verified endpoints on identical observations and reference. Ties keep their previous owner. Scores include the fixed reference edge and allow free internal assignments. UA costs are zero on these trees. Each hybrid receipt also passed a separate arithmetic reconstruction in Python. Timings, fixed-grammar optima, fractional LP fits and synthetic scores cannot change these records.

## Why the d10 proof worked

The [replacement search](turns_branch.md) found new integer cost assignments after the previous ones had been cut off. These assignments carry site excesses and occurrence counts. Recomputing both after adding each batch exposed gaps in the relaxation. We used two different targets.

* For fractional gain, price constraints on the current solution and refit the packing. The strongest [direct receipt](../../../ogi-phylo-results/atg-turns.jvVVmx1v/release/larch3-d10-627-packing.tar.gz) pays 626.4567714848 and verifies at 627. Its 141 positive payments include 49 pairs and 20 triples.
* For integer exclusion, start with a surviving assignment and look for shared supports on which it is tight. [Indexed square search](turns_growth.md) and positive-slack pairs removed the first 41 replacements. Eight later assignments resisted every tight square in the tested bank. [Joining three supports](turns_triple.md) produced 884 more inequalities. Just one of these also cut the earlier pass3 LP. Adding all 884 to pass5 left the fitted objective unchanged, but eliminated all 24 final local replacements.

The new native `kind=t` verifier computes the binary rank of the distinct observed triples on three projections. It charges repeated sites at full multiplicity. On 139,770 small products, exhaustive minimum spanning tree controls found no overstated bonus. The split proof uses 2,835 inequalities, including 1,671 pairs and 246 triples. Each of its 467 leaves proves a strict lower bound above 627 after correcting for the branch box. The weakest is exactly 15675001540547/25000000000. The native verifier used 6,876,122,513 work units and reported 30,651,593 peak bytes.

### Which triples paid for the result?

[Independent analysis](turns_credit.py) · [Exact results](../../../ogi-phylo-results/atg-turns.jvVVmx1v/release/credit.json)

Hold the branch tree, leaf multipliers and site usage fixed. Replace each selected triple by the best fractional combination of its three pair bonuses and singleton premises, with each operand used once. Given pair bonuses `a,b,c`, the greatest pair contribution is `max(a,b,c,(a+b+c)/2)`. The same coefficient vector means the branch correction stays fixed. Recompute the strict test with exact fractions.

| Triples replaced | Distinct paid rows | Leaves paying those rows | Leaves that lose the strict bound |
|---|---:|---:|---:|
| All | 246 | 467 | **452** |
| Earlier discoveries only | 217 | 467 | 452 |
| Last batch only | 29 | 144 | **108** |

This shows why constraints with no final root price deserve a separate search budget. Twenty-nine rows from the last batch mattered in aggregate to the split proof. Counts overlap. This experiment leaves open whether a new pair-only optimization could prove 628.

**The next obstruction is concrete.** Adding one site unit at fixed occurrences to previous assignments yielded 1,226 distinct site vectors at 628 satisfying all 1,054,484 rows. Further splitting and valid rounding of this bank alone cannot prove 629. None of those vectors supplies a tree. The 24 last origins all accept the same 45 repair sites, yielding [1,038 distinct assignments](../../../ogi-phylo-results/atg-turns.jvVVmx1v/branch/family.json). For a candidate inequality, its deficit on an origin plus one repair is just the original deficit minus the coefficient on that site. This lets us price the whole family with 24 dot products and 45 coefficient lookups before deduplication. We need additional structural inequalities or a better witness.

### What the spectrum contributed

The [geometry study](turns_dual.md) estimates how cheaply one change of site costs can satisfy several inequalities together. For positive-price rows `P`, payments `y` and candidate matrix `M`, the site metric adds `25 Pᵀ diag(y) P` to a diagonal scale and a total-budget penalty. Selecting by residual response under `M G⁻¹ Mᵀ` beat seven initial controls in all 18 historical comparisons across two snapshots, three operand folds and three quotas. The 32 leading modes of the scaled paid term retained 95% of the aggregate fractional gain. Diagonalizing away cross-site terms lost much more. Removing the total-budget penalty had little effect.

On eight subsequent comparisons the full method beat harmonic rarity three times, tied three times and lost twice. The transferred spectrum led at 32 slots on the new triple menu. These comparisons match candidate counts on one dataset, with 298 refits and three further parity-cut refits. They support using the paid geometry to guide discovery. The 628 receipt relies on exact separation and branching. We have no controlled attribution of that record to a spectral policy.

## Which search position should survive?

[Historical search and two-sided reconnections](turns_signal.md) · [Shared cursors and conditional repair](turns_rights.md)

The [C++ tree bisection and reconnection prototype](turns_signal_tbr.cpp) treats the reference as an additional fixed leaf. Conditional Fitch sets give the exact cost of joining two candidate edges. Of 66,208,376 attachment pairs on d4, only one strictly improved 14,229. On the next sweep 15 of 66,420,228 improved 14,228. All 16 moved both ends. The seven-sweep replay reproduced 14,227, and native admission into the historical grammar checked the new tree. No other historical tree improved. This is an offline discovery experiment. The default producer does not yet search this neighborhood.

The [native controller](../../README.public.md#keep-two-search-positions-in-one-grammar) can follow an explicit schedule, race two physical trees by local score or project another turn from their last gains. All use one growing grammar. The final replay helper verifies choices against the recorded local changes.

* Over 23 previously studied synthetic founders, the shared race matched the separate race at eight jobs and used 23.2% less work. Replaying the same fixed turns reproduced the terminal grammar and tree hashes. After both positions had one turn, the next choice accounted for 13 of the remaining 20 points of hindsight regret on the earlier 14 cases.
* On ten historical openings, eight-job score sums were 46,754 merged, 46,811 race, 46,837 gain and 46,853 alternating. At each case's merged work cutoff all three two-position policies completed just 44 of 80 jobs and scored 46,887. Ordinary merged search remains the default.
* A conditional inside and outside chart of width two recovered all 72 immediate improvements across 736 small, partly repeated snapshots. Incremental width eight agreed with cold recomputation. Width-matched direct controls at four and eight missed improvements. The charts use reference-biallelic patterns and small named languages.
* Across 19 distinct checkpoints, 22 relabeled donors delivered the forecast 41 points on admission. Only two points remained at job eight. Among 17 checkpoints with actual follow-up search the repairs lost two points. Reusing the displaced cursor helped one trajectory and cost another. Retain the old tree and its verified proof separately while evaluating a repair.

## Verification timing on new founders

[Prospective study](turns_panel.md) · [Forecasts and temporal reversals](turns_race.md) · [Three attempts](../../../ogi-phylo-results/atg-turns.jvVVmx1v/final/results.tsv) · [Shortened schedule](../../../ogi-phylo-results/atg-turns.jvVVmx1v/compact/results.tsv)

On 64 disjoint synthetic founders, the locked comparison and paired controls covered 748 routes and 5,764 billed uses of native calls. Every route stayed within 256M units per founder and retained verified bounds. The table shows sums across founders using one cheap terminal attempt on the ten unresolved starts.

| Policy | Tree sum ↓ | Lower sum ↑ |
|---|---:|---:|
| Stop on predicted verification shortfall, linear ranking | 18,891 | 13,179 |
| Defer with existing proof, linear | 18,864 | 13,179 |
| Defer, distinct improving split count with price ties | 18,863 | 13,180 |
| Defer, count with linear or spectral ties | 18,863 | 13,179 |
| Exploratory fallback after both candidates fail the budget forecast | 18,839 | 13,180 |

Deferral saved 27 points over stopping, with a paired bootstrap interval of [5, 55]. The count's one upper point came from one founder. Only six equal-count choices were purchased. The spectral tie rules made the same decisions as linear. Of 93 points available from paired challengers, the count captured 56, eligibility missed 35 and ranking missed two. Ten of 21 eventual differences were tied after four jobs, and two reversed. The post hoc fallback gained 24 points against count with linear ties at an additional 153.49M work. It needs a new prospective test.

### Reuse one grammar for final attempts

Use `--final-proofs` to defer production and verification to the best checked tree and try a list of independent allowances. The [public guide](../../README.public.md) describes the work pools. Search rounds can precede these attempts. Each attempt is charged even if its verification fails. Separate proof owners survive a weaker retry.

~~~sh
larch3 joint --source winner.pb --out final --shared-grammar --unguided \
  --rounds 0 --online-work 64000000 --online-release \
  --final-proofs 128000/1000000,256000/2000000,384000/4000000
~~~

On the same ten unresolved winners, the first attempt covered all ten. The second raised the lower sum from 1,242 to 1,254 on five founders. The third improved none. The [resident replay](turns_final.py) matched all 30 outcomes, including the 18 successful receipts after ignoring three clock fields. It reduced final-stage work from 59,385,758 to 55,761,002 (6.1%). An [exploratory shorter schedule](turns_compact.py) with 128k/1M then 256k/1M preserved every endpoint in 10,438,234 units. Those same two attempts in separate invocations cost 12,250,644. The larger saving from shortening the schedule depends on choices made after examining this cohort.

## Next experiments

1. **Target 628 from both sides.** Group the 1,226 surviving vectors by the extra site that repairs them and by common projected states. Hold out entire origin families. Test longer cycles, new projections, triples and higher-order incidence against a cheap exact coverage baseline. Compare root LP gain, newly excluded families and leaf margins after refitting. Try reconstructing trees from low-cost assignments and pass candidate attachments to the optimizer. Require native verification for either endpoint.
2. **Bring two-sided search into the grammar.** Meter bit-parallel edge messages, cache unaffected components and use conditional lower costs to prune pairs. Compare a bounded shortlist with the complete scan on small cases and measure recall of both d4 moves. Test endpoint repair at publication, following a repaired cursor, keeping the prior cursor and a time-limited race. Include multiallelic controls.
3. **Forecast the cost of the proof policy actually used.** Lock the short retry sequence and guarded fallback on fresh founders. Compare against full deferral and ordinary sizing at equal hard caps. Model the value of preserving an alternative through the next two turns, conditioning on work and on which physical choices remain available. Track distinct purchases and later reversals before promoting a spectral tie rule.

## Recheck

Unpack either kit and follow its `REPLAY.md` with a public build from `d45eaa4c`. The d4 kit joins two receipts with exit code 3 for the open interval. The d10 kit uses `larch3 --script-mode submission --script verify.l3`. Both were checked after extraction. The [archive](../../../ogi-phylo-results/atg-turns.jvVVmx1v/README.md) contains the binaries, exact proof owners, inputs, forecasts and run ledgers.

All 114 public tests and 102 development certification tests passed, including one public and four development timeouts that passed on isolated reruns. Ten Python study suites passed 357 tests, 40 from this phase. The [structural audit](turns_validate.py) also checked 1,633 joint ledgers, including controls and exploratory calls. These counts differ from the per-study matched panels.

Run from the checkout root with the archived numerical environment and sibling results. The full register check reexecutes all historical and new receipts.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
D=$A/atg-turns.jvVVmx1v
J=$D/release
sha256sum --quiet -c "$J/CODE.sha256"
(cd "$D" && sha256sum --quiet -c release/EVIDENCE.sha256)
for s in turns cursors alternatives preserve bundles foundry active memory reach violation; do
  python -B -m unittest discover -s docs/atg -p "${s}*test*.py" || exit 1
done
python -B docs/atg/turns_validate.py "$D" --check
python -B docs/atg/turns_final.py "$D" --check
python -B docs/atg/turns_compact.py "$D" --check
python -B docs/atg/turns_credit.py "$D" --check
python -B docs/atg/turns_ledger.py "$D" "$J/register" --check
cmp docs/atg/turns_intervals.tsv "$J/register/grade/intervals.tsv"
M=$A/atg-memory.Vqv2L2c4
python -B docs/atg/memory_optima.py "$M" "$J/install/bin/larch3" "$M/release/optima" --check
~~~
