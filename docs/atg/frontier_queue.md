# Which proof is worth replaying?

**The useful intervention was to simplify the proof.** Across 54 fresh d-series jobs, choosing a cutoff order from predicted exclusion probability and replay cost improved no verified endpoint. On d7, asking for exactly the unconditional cover credit needed made a previously unaffordable receipt verifiable. This was an exploratory follow-up selected from failures, separate from the forecast test.

## A sufficient cover on d7

All three 60M production runs on d7 exhausted 8 billion verification units. The ordinary receipt also [failed to finish at 32 billion](../../../ogi-phylo-results/atg-frontier.hFN694A2/queue/diagnostic/stdout). Its strongest claim came from a single unrestricted mixed round, with 3,076 distinct-state changes and 760 further changes forced by conflicts. The large weighted proof reached only 3,684. No block, forced split or case was necessary for 3,836.

On copies, dropping unused banks alone still exhausted 8 billion. Requesting the 760 credit while retaining the banks timed out after 45 seconds, so that comparison is inconclusive. Doing both allowed the [existing verifier](../../../ogi-phylo-results/atg-frontier.hFN694A2/queue/cover/stdout) to establish 3,836–4,247. The top-level cover field tells the checker when it has proved enough. Reconstructing the unrestricted conflict graph and proving the requested credit remain verifier obligations.

We then tested [native compact emission](../../src/larch3_joint_proof.cpp) on fresh jobs from the same committed source and checked witness. Each published result also passed separate replay with the **previous** public binary and helper. New and old executable hashes start with `39c99a06` and `aefa04e9`.

| d7 treatment | Production work | Verification work | Receipt bytes | Published interval |
|---|---:|---:|---:|---:|
| Ordinary, same new build | 60,000,000 | 8,000,000,000 | 107,671,175 | unresolved |
| Compact, each of three orders | 60,000,000 | 7,265,527 | 87,820 | 3,836–4,247 |
| Compact, verifier cap 1 | 60,000,000 | 1 | 87,818 | unresolved |
| Compact requested, ineligible at 140M | 135,748,033 | 20,194,264 | 736,207 | 4,156–4,247 |

The [three compact receipts](../../../ogi-phylo-results/atg-frontier.hFN694A2/queue/compact/runs.tsv) each omitted one cutoff, 147,802 structural clauses and 153,717 weighted rows. Their combined work was 67,265,527 each. The 140M job kept its evidence and achieved a stronger bound. These observations support testing a direct sufficient proof before training a more elaborate cost model. They give no license to transfer conditional credit to an unrestricted cover.

## Fixed schedules and realized spend

We reused the [earlier controls](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/proofs/README.md) at 100M and 500M across all ten d-series problems. All six problems with a previous competitive round received three additional caps and three orders each. Each used a fixed founder and donor, no optimization rounds, one proof attempt, a separate 8 billion verifier cap and a fresh process audit. The [114 jobs](../../../ogi-phylo-results/atg-frontier.hFN694A2/queue/runs.tsv) match on source, witness and observations within each problem. The original and fresh cohorts used different pinned builds.

| Problem | 60M lower | 140M lower | 300M lower | Common checked tree |
|---|---:|---:|---:|---:|
| d2 | 480 | 481 | 484 | 493 |
| d4 | 3,498 | 8,406 | 9,031 | 14,240 |
| d6 | 826 | 826 | 831 | 853 |
| d7 | unresolved | 4,156 | 4,160 | 4,247 |
| d8 | 2,198 | 2,202 | 2,205 | 2,217 |
| d9 | 1,765 | 1,770 | 1,770 | 1,770 |

Ordinary, obligation and shuffled obligation agreed on all 17 completed fresh triplets. At each [spend threshold](../../../ogi-phylo-results/atg-frontier.hFN694A2/queue/envelope.tsv), we took the strongest single verified receipt affordable by each policy. Spend counts actual production plus one native verification. External audit CPU is recorded separately. Unresolved jobs remain in cost analysis and supply no floor. These are retrospective alternatives, with no free reuse of work between runs.

The forecast queue never improved the [mean floor](../../../ogi-phylo-results/atg-frontier.hFN694A2/queue/areas.tsv) over ordinary on a fresh problem, weighting all integer thresholds on common support equally. Its worst loss was 0.0091 on d8. On d9 the ordinary 140M setting reached exact refinement at 1,770 for **122,949,155** combined units. That was cheaper than the earlier 100M obligation run reaching 1,767 for 148,988,313. The nominal cap changes the algorithm's allocation.

## Held-problem forecasts

We fixed the [model](frontier_queue_model.py) before grading. Each fold excluded the entire test problem across both cohorts, caps and orders. Each training problem had unit weight. A ridge logistic model predicted exclusion at target K, requiring both a recorded exclusion and independently verified lower above K. A log-linear ridge fit predicted verifier spend once at the first target. The queue maximized predicted probability divided by production cap plus predicted verification work using the ordinary first target and probe, defaulting to ordinary without a target.

| [Model](../../../ogi-phylo-results/atg-frontier.hFN694A2/queue/scores.tsv) | Earlier Brier | Fresh Brier | Earlier absolute log cost error | Fresh error |
|---|---:|---:|---:|---:|
| Smoothed prevalence and geometric mean | 0.170 | 0.053 | 0.924 | 1.213 |
| Grammar dimensions and cap | 0.146 | 0.072 | 1.962 | 2.777 |
| Also probe prices, slack and order | 0.148 | 0.069 | 2.852 | 3.723 |

Only 12 of 33 earlier targets and **zero of 21** fresh targets were excluded. The latter span only four problems and include targets with zero cases. Fresh discrimination is therefore untested. Verification failures were charged at the cap, censoring completion cost. The unbounded regression extrapolated above two trillion units for d4. In a separate [post-emission diagnostic](../../../ogi-phylo-results/atg-frontier.hFN694A2/queue/postemission.tsv) on all receipts, clipped predictions using byte count reduced fresh log error from 1.195 to 1.011. Even this model estimated just 562 million for the original d7 failure.

## Reproduction

The [capture plan](../../../ogi-phylo-results/atg-frontier.hFN694A2/queue/PLAN.json) pins inputs, installations, commands and protocol. Use Python with NumPy and the sibling results checkout. The compact script uses the archived d7 inputs and requires CPUs 10 and 11.

```sh
export OPENBLAS_NUM_THREADS=1
ob=../ogi-phylo-results/atg-obligation.yy1eJD1n
q=../ogi-phylo-results/atg-frontier.hFN694A2
out=$(mktemp -d)
python3 -B docs/atg/frontier_queue.py "$out" --prior "$ob/proofs" --install "$ob/reserved/install" --cpus 10,11
python3 -B docs/atg/frontier_queue_grade.py "$out"
python3 -B "$q/queue/compact/study.py" --binary "$q/compact/install/bin/larch3" --out "$out/compact"
```
