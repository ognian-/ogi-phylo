# Predicting when two branches will share a continuation

Two actions can select the same tree today and admit different trees after a common donor arrives. A useful way to decide whether to simulate both actions is to ask how they would respond to **every possible next donor** in this small experiment. This can be done from the four known trees, the proposed physical packages and the specified donor distribution.

**On 240 fresh founders, 949 of 2,880 branches sufficed to recover every best four-job score in the tested menus.** This is a retrospective evaluation of a prefix-only grouping rule. It estimates the benefit for a process that simulates all available branches and chooses the best final result. A policy allowed a single submission still needs to rank representatives.

## What the label means

Each founder in the [four-job experiment](diverge_actions.md) has twelve branches, including hold. The training roster comprises 60 founders from seed 7719303 and 120 from seed 7719304. The independent panel uses seed 7719306. Join tables by `uid` and `candidate_id`. The seed in the identifier separates repeated case names. It is never an input to donor selection or pricing.

[The extractor](diverge_labels.py) checks the grade pins and reads literal TREE totals including the fixed reference edge. The earlier cohort uses the [audited native commitments](flow_lineage.md). Fresh labels come from the native ledger, checked witness digests, cumulative work and verified proof sequence. Hold's action endpoint is the last prefix commitment. Other actions use their last physical admission, including both admissions for a two-tree submission.

| Label | Observation |
|---|---|
| `prefix`, `action`, `arrival` | Scores after the four initial trees, the proposal, then the common external donor |
| `search1` through `search4`, `literal` | Scores after each completed job, with literal equal to job four |
| `action_topology`, `topology` | SHA-256 of sorted internal named clades in the selected tree before and after the external donor |
| `action_witness`, `arrival_witness` | Exact witness file digests including physical encoding |
| `floor`, `upper` | Final replay-checked global bracket |
| `work`, `search_work` | Total native work and search-only delta from arrival, respectively |

The clade digest excludes the universal ancestor and the biological root's trivial all-leaf cover. It includes the two named anchor cherries. A topology match permits different stored genomes, latent alternatives and proof obligations.

## Predicting the selected topology

The [prefix simulator](diverge_labels_prefix.py) represents a topology by one parent bit and eight triplet bits. For each of the 512 words it computes the four-state parsimony score under free internal states and fixed reference. A word is available if a **single** physical parent with the required named partition and stored genome offers all eight of its choices. Taking a union across physical parents before forming these products would introduce spurious words.

Simulate the ordered admissions one at a time. [The owner](../../src/larch3_plateau_owner.cpp#L396) retains a still-optimal witness. If a strict improvement is attained by the newly supplied literal itself, use that tree. Otherwise resolve a chart tie by following [the incremental product order](../../src/dag_fitch_chart.cpp#L1351). The changed parent is known because a single added tree can add alternatives only at that parent in this family. Sort its slots by the first leaf name. Choose the first possible newly added edge as pivot. Earlier slots must be old, later slots visit old choices first. Break remaining ties by the ordered child genomes and partitions, with the rightmost digit advancing fastest. Carry the selected word through subsequent equalities.

The full minimizer set matters. The [historical predictions](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/train_prefix.tsv) had 538 ambiguous minima among 2,160 actions. Using the smallest code for unresolved chart ties missed 82 selected topologies, counting downstream carries. Following the chart cursor matched all 2,160. This method was developed on the historical cohort. The [fresh prefix predictions](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/prefix_lock.json) were frozen before opening the new branch outcomes.

This is a predictor specialized to the two-root triplet family. Subtree state deduplication, richer child productions or several simultaneously changing physical parents can require a full chart. The empirical agreement does not prove a general tie rule.

## A deterministic response under each hypothetical donor

[The shared-donor control](diverge_exact.py) integrates over the [same donor law](diverge_donor.py) used to generate this family. Choose a root uniformly, then an unordered pair of exposed slots uniformly on that root. Flip both in the earliest template. Assign equal mass to the free and template-matching top genomes. Keep multiplicity when two choices give the same physical donor. There are 50 scenarios with unequal weights in general. No realized donor, seed, case ID or continuation label is consulted.

A single scenario applies to all twelve actions. For each action retain its predicted current winner on ties. For a strict drop price only the altered parent product, then test literal attainment and resolve chart ties. The donor's literal pays its prescribed genome, while the chart can reassign internal states. The [frozen scenario tables](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/scenarios.json) include every selected word. On the first four founders of each cohort a slower check materializes each donor and prices the entire resulting support, checking legality and optimality for all 4,800 responses.

For two actions, sum the probability of scenarios in which their predicted words differ. The result is a 66-entry vector in the strict upper triangle of the twelve-action order with hold last. The calculation exactly integrates the **specified discrete law** for this deterministic predictor. The simulator still needs evaluation against actual native selections. In particular, finding a matching scenario among the fifty is a support check, not identification of the realized donor.

[The post-lock check](diverge_labels_replay.py) therefore reads the actual external TREE **only after grading**, matches its bytes against the donor used by every sibling branch, and indexes the previously frozen scenario table by its partition, eight bits and stored top genome. Physically identical scenarios must have identical predictions. This stronger check matched all [2,160 historical arrival topologies](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/train_replay.tsv).

On the [fresh graded branches](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/test.tsv), all 2,880 pre-donor selections and scores matched the locked predictions, including 768 ambiguous minima. The [realized-donor check](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/test_replay.tsv) also matched every fresh arrival topology. These tests cover the realized donor per founder. They do not establish native tie equivalence for every hypothetical donor.

## Can one representative preserve a useful rollout?

Use the first available representative of a class, prioritizing hold, then the published action order. Count a miss when the best retained four-job score is strictly larger than the minimum over the full twelve-action menu. Sum those shortfalls across founders. A current class uses only the simulated pre-donor topology. A scenario class requires equality of all fifty predicted arrival words, position by position. The observed arrival class is an after-the-fact reference and unavailable to a pre-donor policy.

[Historical outcomes](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/train_audit.json) show the cost of grouping too early. Current-topology groups had 192 differing score paths in 8,097 sibling pairs. One representative per current topology retained 483 branches and lost 43 points on four founders. Scenario grouping retained 730 branches. Its 6,184 sibling pairs had identical score paths and different total bills. No founder lost the menu minimum.

The [fresh grouping results](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/test_audit.json) and [measured CPU](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/test_cpu.json) are sums across all 240 founders.

| Rule | Retained branches | Founders missing best | Total shortfall | Native work, billions | Solve CPU seconds | Replay CPU seconds |
|---|---:|---:|---:|---:|---:|---:|
| All branches | 2,880 | 0 | 0 | 27.235 | 2,174.55 | 2,592.94 |
| Current topology | 670 | 4 | 25 | 6.609 | 493.13 | 608.16 |
| All 50 responses | 949 | 0 | 0 | 9.479 | 699.47 | 860.15 |
| Observed arrival, retrospective | 610 | 0 | 0 | 5.992 | 449.22 | 556.21 |

All 8,640 fresh sibling pairs grouped by the fifty scenarios had equal scores at arrival and after each job. Every pair had a different native work bill. Grouping by current topology alone put 70 pairs with different terminal scores in the same class. The four affected menu minima were on founders 054, 071, 133 and 193, with losses of 4, 8, 7 and 6 respectively. These pair counts share founders and are descriptive.

For example, [test-071](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/test_compression.tsv) had one unique pre-donor optimum, word 317 at 491, under every package. The fifty responses split this class into three, represented by hold, 0-graft and 1-graft. Only 1-graft reached 490 on arrival and 429 on the first job. The other actions scored 491 and 443. It finished at 383 against 391 for each other submission.

The retained bills sum the actual native costs of the chosen branches. They include proof production and verification. Offline feature construction, training, shared-state caching and external verification are outside these counters. The simulated grouping does not alter any native trajectory. Unequal work can change the best affordable continuation even if all fixed-depth scores agree. No authority to transfer membership, proof or replay between branches follows from grouping.

The [single-core timing pass](../../../ogi-phylo-results/atg-diverge.J37CS3H5/labels/test_timing.json) took 20.82 CPU seconds to capture and validate the 240 fresh menus and 8.21 seconds to simulate all donor scenarios from those records. It checked the predicted words against the frozen tables outside the timed sections. The calculation uses Python and NumPy. It excludes process startup, training and any native solve.

## Reproduction

Run from the checkout root with NumPy and the result archives mounted. Before test grading, run the three commands below. The simulation scripts read only the allowlisted prefix and proposal files in the new cohort.

```sh
export OPENBLAS_NUM_THREADS=1
P=/tmp/larch-atg/env/bin/python
Q=../ogi-phylo-results/atg-diverge.J37CS3H5
"$P" -B docs/atg/diverge_labels.py "$Q" train
"$P" -B docs/atg/diverge_labels_lock.py "$Q"
"$P" -B docs/atg/diverge_labels_scenarios.py "$Q"
```

For a separate timing pass, run `"$P" -B docs/atg/diverge_labels_audit.py "$Q" time`. Timings vary with the machine. With the independent prediction freeze and completed external grading in place, run the remaining commands. Append `--check` to any command for bytewise comparison with archived evidence.

```sh
"$P" -B docs/atg/diverge_labels.py "$Q" test
"$P" -B docs/atg/diverge_labels_audit.py "$Q" train
"$P" -B docs/atg/diverge_labels_audit.py "$Q" test
"$P" -B docs/atg/diverge_labels_replay.py "$Q" train
"$P" -B docs/atg/diverge_labels_replay.py "$Q" test
```
