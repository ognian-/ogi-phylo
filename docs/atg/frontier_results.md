# Which measurements are worth keeping?

**The strongest practical result was a much cheaper global proof.** A compact receipt reduced d8 verification work by 99% over six matched receipts and made the low-budget run certifiable. A simpler site-loss rule also reduced repair pricing costs, but it missed a consequential repair in a new cohort. The signed temporal operator changed few physical decisions and increased terminal cost against its first correction.

These experiments follow the [four questions from the prior phase](obligation_results.md). [Native usage and invariants](NATIVE-FRONTIER.md) describe what ships in Larch3. The models and generated experiments remain research tools. Work units below are native meter debits. They do not measure equal CPU time between components. The experiments use fixed limits and distinct cohorts. None establishes a new historical best d-series floor.

## Long trajectories and proof allocation

In [eight uninterrupted 16-round pairs](frontier_natural.md), reserving work for final verification tightened the certified gap on d4, d6, d7 and d10 by 23, 9, 10 and 2 points respectively. Three other pairs tied. D8 exhausted the initial verification allowance in both arms. Every comparable lower bound tied. Reservation certified more recent witnesses while reducing guided searches from 78 to 43 across 128 opportunities. On d10 the certified upper improved from 634 to 632 but the checked tree worsened from 631 to 632. The first guide difference preceded the first changed score by five searches.

The [cutoff queue study](frontier_queue.md) evaluated the probability of exclusion and the work of replay on 54 new runs plus 60 earlier ones. All 17 complete fresh triplets tied across orders. All 21 active fresh targets stayed open, leaving little evidence for prediction. D9 at a nominal 140M production cap closed at 1,770 using 122,949,155 actual production plus verification units. The earlier 100M obligation run stopped at 1,767 and spent 148,988,313. Rank jobs by actual work and keep failures in the comparison.

Investigating the three failed d7 jobs led to a narrower, exact optimization. The single unrestricted round already paid for the whole lower bound. Giving its cover credit directly to the existing verifier and omitting redundant banks made replay affordable.

| Controlled comparison | Ordinary result | Compact result |
|---|---|---|
| d7, 60M production, 8B verification | unresolved after 8B | 3,836–4,247 in 7,265,527 verification units |
| d8, 16 rounds, 120M lifetime verification, straight | unresolved, checked 2,241 | 2,115–2,274, checked 2,227 |
| d8, same with reserve | unresolved, checked 2,241 | 2,115–2,227, checked 2,227 |
| d5, same two policies | 392–393 | unchanged, ineligible for compaction |

The d7 receipt shrank from 107,671,175 to 87,820 bytes. D8 verification on six receipts with matching source, witness and endpoints fell from 1,033,366,509 to 10,745,525 units relative to high-budget replay. Both studies independently replayed compact results with the earlier public verifier. Only two natural problems supplied positive examples. D8's search also gained access to guidance and requests after successful replay. Isolate that effect before generalizing the checked improvement.

## Can we skip a second repair measurement?

We compared five policies on 60 fresh generated founders, 30 per family, then kept 60 prior founders as a separate diagnostic. Each had up to four one-job searches, a 12M route budget, proof reserve with 30M production and 7.5M replay across the run, and at most one 3M screened singleton quote on the first request. The [plan](../../../ogi-phylo-results/atg-frontier.hFN694A2/gate/PLAN.json) fixed the transfer rule before these runs. The [audit](../../../ogi-phylo-results/atg-frontier.hFN694A2/gate/audit.json) covers 600 runs, 2,400 searches, 3,328 successful proof replays and 360 independently checked gate decisions. Each gated decision was compared with complete pricing on the same committed grammar and checked literal.

| First fresh cohort | Calls | Strict repairs | Total pricing work | Sum of checked TOTAL | Sum of verified gaps |
|---|---:|---:|---:|---:|---:|
| Exchange only | 0 | 0 | 0 | 19,500 | 4,857 |
| Always quote | 60 | 3 | 21,622,727 | 19,410 | 4,767 |
| Structural novelty | 60 | 3 | 26,081,181 | 19,410 | 4,767 |
| Transfer | 33 | 3 | 17,441,483 | 19,410 | 4,767 |
| Transfer and 10% exploration | 35 | 3 | 17,800,630 | 19,410 | 4,767 |

Every founder added three productions and a new root. Each offered four or eight new missing contacts. That made novelty alone uninformative. The [structural audit](../../../ogi-phylo-results/atg-frontier.hFN694A2/validation/novelty-audit/README.md) independently enumerated the contacts. It also checked exact work boundaries, repeated labels and 125 random DAG comparisons.

After charging both the exchange index and gate, transfer saved 4,181,244 pricing units (19.34%) versus always, with a paired 95% interval of 1,429,303 to 7,076,563. Net route savings fell to 2,588,946 [774,900, 4,547,667] as other work took up some of the freed budget. [Intervals](../../../ogi-phylo-results/atg-frontier.hFN694A2/gate/contrasts.tsv) use 10,000 paired founder resamples stratified by family. The fresh gains from buying all quotes over exchange alone were only nine points immediately, growing to 90 after search [0, 224]. In the earlier cohort the three immediate improvements summed to 22 and ended at just nine [−40, 57]. One eventually cost 17 points. Transfer bought 32 earlier quotes and saved 2,860,136 pricing units overall. The earlier seven-way family alone spent 215,817 more. Exploration added two fresh and seven earlier purchases, all unproductive.

### A cheaper control and a real miss

After inspecting those results we observed that at least four units of site loss alone would have made exactly the fresh transfer choices. We implemented that control without constructing or reading a structural index. A [new locked comparison](../../../ogi-phylo-results/atg-frontier.hFN694A2/loss-study/PLAN.json) used 60 additional founders and the same budgets. Its [180 runs](../../../ogi-phylo-results/atg-frontier.hFN694A2/loss-study/audit.json) produced 980 proof replays and 708 searches. One founder closed at 85 before a quote became eligible. It supplies no quote label.

| Replication | Calls out of 59 | Repairs | Immediate gain | Gate and quote work | All route work | Sum of verified gaps |
|---|---:|---:|---:|---:|---:|---:|
| Always | 59 | 5 | 38 | 22,814,453 | 463,047,015 | 5,096 |
| Transfer | 27 | 4 | 24 | 17,839,717 | 458,544,103 | 5,111 |
| Loss only | 27 | 4 | 24 | 13,282,676 | 456,373,856 | 5,111 |

Both gates made the same purchases and produced identical final sources, literals and floors. The direct rule spent 10,097 units on decisions versus 4,567,138 for structural transfer. It saved 4,557,041 pricing units [4,431,528, 4,674,227] and 2,170,247 route units [1,579,940, 2,793,837] relative to transfer. There is no evidence here of incremental predictive value from the structural denominator. A [repeat of all 180 runs](../../../ogi-phylo-results/atg-frontier.hFN694A2/validation/repeat-comparison.txt) matched on purchases, admissions, final grammar and literal hashes, endpoints, pricing and route debits. It uses the same founders.

**The miss matters.** On [loss7-022](../../../ogi-phylo-results/atg-frontier.hFN694A2/loss-study/targets.tsv) the checked request lost two changes at some sites while gaining 415 elsewhere. Both gates declined. The extra quote would have improved 699 to 685 for 660,432 units. After the first search the gated run actually led 662 to 670. At the end it lost 646 to 631, with common lower 442. All other final endpoints tied. The [public fixture](../../tests/topology_certify/frontier.py) also demonstrates a missed 67 to 65 improvement at zero loss, recovered by paid exploration. Simply lowering a positive threshold cannot remove this failure mode.

## Does signed geometry identify better future partners?

[Two competing roots](frontier_trials.md) produce both within-root antagonism and winning-root changes. The 212 generated founders include 12 pilots, 120 training and 80 held founders. Independent Sankoff enumeration matched all 848 native snapshots, 8,904 singleton prices and 43,778 pair prices. The held series had 63 strict root switches in 240 transitions and 1,024 negative and 923 positive within-root pair interactions. Across transitions, 480 contacts became installed, 80 disappeared and 200 arrived. Half the series retire an input through a fresh reload. Live sessions never delete arbitrary admitted branches.

### Forecast the next menu

At times 1 and 2, every currently open anchor $x$ ranks its currently open partners $y$ for the next menu. The target is the next conditional saving $C(x)-C(x,y)$ for optional contacts. An installed partner has zero further saving when the anchor is available. If either is absent its price is unknown. A failed nomination uses one common seeded fallback, then abstains. All candidates are chosen using prefix information only.

The [signed operator](frontier_geometry.py) uses two graphs, one for enabling and complete suppression, one for all signed interactions. A positive arrow preserves the sheet of a double cover and a negative arrow switches sheets. Only persistent names receive temporal edges. The edge Laplacian $L$ uses a positive metric on the cover. The difference between sheets gives signed responses. History uses prices, root margins, eligibility and temporal changes. Direct adds degree, raw responses and short signed paths. First adds the quadratic correction. Spectral adds the features of $(I+L)^{-1}$ left after projection against all earlier columns on training founders. These paths can connect quotes that cannot share a derivation.

| Forecast | Mean regret | Gain RMSE | Fallback used | Abstentions |
|---|---:|---:|---:|---:|
| Random | 1.35689 | — | 37 | 98 |
| Carry latest gain | 0.49042 | 1.01694 | 78 | 95 |
| History | 0.49195 | 0.76252 | 67 | 89 |
| Direct | 0.50294 | 0.77227 | 69 | 91 |
| First | 0.50067 | 0.77257 | 69 | 91 |
| Spectral | 0.51030 | 0.77136 | 69 | 89 |

Across 1,800 prospective queries, 16,880 of 18,560 prices were known, including 7,120 with an installed endpoint. Regret is measured against the best available choice from the prefix, allowing abstention. Each founder has equal weight. [Forecast details and controls](../../../ogi-phylo-results/atg-frontier.hFN694A2/geometry/README.md) include all 1,680 unknown quotes in support accounting.

The spectral correction worsened regret by 0.00963 [−0.01070, 0.02955] against first, improving eight founders, tying 59 and losing 13. Of 32 shuffled fits, 31 matched or beat its regret. RMSE improved by 0.00121 with an interval spanning zero. All 32 shuffles lost on RMSE, yet the simpler history forecast was more accurate. The endpoint of interest is the value of the purchase.

### Install the choices and run search

We locked [nominations](../../../ogi-phylo-results/atg-frontier.hFN694A2/geometry/choices.tsv) at time 2, supplied physical donors, added the same time-3 donor and gave every arm two unguided one-job searches with 250,000 production units per automatic proof. Packed actions used one literal per affected root. A second comparison installed the anchor and partner in separate trees, in that order. Repeating the anchor in the anchor-only arm was harmless on all 80 founders. Common ordered inputs shared execution. In total 553 distinct native runs support the two sets of 640 arm observations. Each set replayed 1,008 proof receipts across its 336 distinct inputs, including 119 shared inputs across sets.

| Arm | Packed, after action | Packed, after next donor | Packed, terminal | Separate, terminal |
|---|---:|---:|---:|---:|
| Hold | 33,285 | 33,240 | 27,143 | 27,143 |
| Anchor | 33,248 | 33,215 | 27,025 | 27,025 |
| Random | 33,233 | 33,200 | 27,059 | 27,028 |
| Carry | 33,165 | 33,140 | 26,918 | 26,961 |
| History | 33,169 | 33,143 | 26,964 | 26,993 |
| Direct | 33,171 | 33,145 | 26,977 | 26,998 |
| First | 33,176 | 33,149 | 26,964 | 26,985 |
| Spectral | 33,170 | 33,144 | 26,978 | 26,999 |

The [packed](../../../ogi-phylo-results/atg-frontier.hFN694A2/interventions/totals.tsv) and [separate](../../../ogi-phylo-results/atg-frontier.hFN694A2/interventions-split/totals.tsv) tables sum 80 scores per arm. Terminal checked scores matched verified uppers and the summed lower was 9,654 in every arm. Search allowances matched. Donor processing, proof replay and offline prediction costs differ. These totals do not establish equal-time performance.

Three effects qualify the ranking result.

1. Folding physical aliases into optional contacts predicted 229 points of immediate improvement over hold across 68 spectral cases. The committed physical charts realized 115 across 35. A physically installed donor can change which combinations a single coherent derivation supports.
2. Spectral and first differed on only five nominations. Spectral led by five points after the next donor when packed and three when separate, yet ended 14 worse under both submissions, with no terminal wins and two losses.
3. Carry's 32-point lead over history with separate submission reverses to a 17-point loss when omitting one founder, `test-030`. Packing history's donors saved 16 points immediately and cost 29 at the end. Donor packaging and future search can dominate the marginal ranking signal.

## Next experiments

1. **Separate a witness refresh from lower-bound discovery.** On a fixed observation basis, replay the previous lower independently and try a cheap fresh upper witness when the checked tree improves. Compare full, compact and witness-only refresh against the same lifetime caps. Keep proof and guide selection separate so a short sufficient proof can coexist with a useful advisory guide. Recheck all admission invariants.
2. **Measure remaining repair potential directly.** Reuse the optional per-site relaxation in the current root chart. First test how often its bound certifies that a singleton cannot improve. Keep unknowns open and sample declines under a fixed exploration budget. Include the two counterexamples here and a disjoint replication with more diverse production counts.
3. **Predict physical availability across time.** Use compatible root, named production and physical realization as the shared index. Estimate how much of a folded price survives physical installation, then the distribution of later gains conditional on packaging. Test residual signed modes only where they change actions versus carry and history. Lock the donors before execution, and include all failures, work and later tree costs.

## Reproduction

The [archive](../../../ogi-phylo-results/atg-frontier.hFN694A2/README.md) has per-study installers, manifests, inputs, receipts, version details and validation logs. The linked natural, queue and generator reports have their own commands. To repeat the gate studies and verify the archived predictions and actions, start at the repository root with Python and NumPy. Use CPU IDs available on the host.

```sh
export OPENBLAS_NUM_THREADS=1
q=../ogi-phylo-results/atg-frontier.hFN694A2
ob=../ogi-phylo-results/atg-obligation.yy1eJD1n
out=$(mktemp -d)
g=docs/atg/frontier_gate.py
python3 -B "$g" "$out/gate" --prior "$ob" --freeze
python3 -B "$g" "$out/gate" --prior "$ob" --install "$q/primary/install" --freeze
python3 -B "$g" "$out/gate" --prior "$ob" --install "$q/primary/install" --workers 4
python3 -B docs/atg/frontier_gate_report.py "$out/gate"
s=docs/atg/frontier_loss.py
python3 -B "$s" "$out/loss" --gate "$out/gate" --freeze
python3 -B "$s" "$out/loss" --gate "$out/gate" --install "$q/loss/install" --freeze
python3 -B "$s" "$out/loss" --gate "$out/gate" --install "$q/loss/install" --workers 6
python3 -B "$s" "$out/loss" --gate "$out/gate" --install "$q/loss/install" --report
python3 -B docs/atg/frontier_geometry.py check "$q/temporal/series.jsonl" "$q/geometry"
python3 -B docs/atg/frontier_actions.py "$q" --check --cpus 4,5,6,8,9
python3 -B docs/atg/frontier_actions.py "$q" --check --separate --cpus 4,5,6,8,9
```
