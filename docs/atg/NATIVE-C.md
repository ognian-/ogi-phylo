# Joint optimizer and certifier steering in Larch3

[Public commands](../../README.public.md#joint-optimization-and-global-certification) · [Earlier best intervals](NATIVE-AB.md) · [Integration plan](IMPLEMENTATION-PLAN.md#i-integration-scale-and-release-decisions) · [Run archive](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/) · [Portable interval evidence](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/joint-evidence.zip)

**The new `joint` command alternates native search, proof discovery and verification.** It stopped before search on d5 and d9, recovered the two Startmat improvements in one invocation and retained independently verified bounds across changes of tree. The paired trials showed no score advantage for proof-guided ordering. Keep it experimental. The existing `optimize`, `topology_certify` and `topology_verify` interfaces remain independently usable.

**Next phase** · [The shared grammar plan](GRAMMAR-JOINT-PLAN.md) keeps the owner alive across search rounds and turns proof requests into candidate productions. [Phase D](spectral-discovery.md) uses the resulting derivation traces to discover complementary edits.

## What changes during a run

1. **Fix the problem.** The [controller](../../src/larch3_joint.cpp) freezes a founder TREE and up to six additional TREE or DAG inputs. [Profiling](../../src/larch3_joint_profile.cpp) compares named observations and the complete fixed reference, including its identity. For trees it records actual edge differences on original columns, including the edge to the universal ancestor (UA), the literal witness pin and an unordered named topology hash. DAGs supply structural choices. They get no invented per-site score.
2. **Replay previous evidence.** Each `--prior` names a single receipt folder. A verified source or witness on the same basis can enter the search pool. Retain the maximum lower and minimum upper over verified receipts, possibly from different sources. Reject a contradiction. A better checked tree alone changes only the search incumbent. Receipt claims are about TOTAL over **all topologies** with unit changes, free internal states and fixed reference UA.
3. **Use the optimizer to steer certification.** Run the ordinary automatic certifier on the frozen founder with the cheapest checked literal as W. Repeat after a strict improvement. A tied or costlier tree can reveal a different order for proof search. For extra attempts, skip profiles with zero distance to a previously tried one. Prefer lower TOTAL and then maximize the minimum L1 distance between the per-site vectors, breaking remaining ties by novelty of the named topology and input order. The topology hash is a ranking hint only. The optional `--diverse-proofs` maximizes distance first.
4. **Use the certifier to steer search.** The [guide](joint-guidance.md) uses one disjoint partition of the current witness's excess changes above singleton floors. Discount pressure from binding ranks and clauses by half. An independently verified version 5 prior can additionally scale each priority by its unspent original-site capacity. These are heuristic weights. Apply them only after a successful replay and only to the tree whose changes generated the guide. The [path scheduler](guided-paths.md) reorders paths, repair seeds and selected loss backtraces. The [regional scheduler](guided-regions.md) reorders selected cuts within each coverage class. All candidates still need ordinary legality and exact score checks.
5. **Preserve progress.** Native search can export a strictly better checked tree before its enlarged grammar finishes settling. In that case the next round starts a new owner from that literal, without the broad donor set. The earlier grammar remains on disk. A restart changes the search space and implies no plateau on the previous grammar. On a flat round an optional alternative proof must raise the lower bound to earn another search round. Verified equality stops the loop independently of search completion.

A [proof attempt](../../src/larch3_joint_proof.cpp) writes its own inputs and receipt. After destroying the producer workspace, a new workspace reloads the files and calls the native verifier. Partial receipts, failed replays, charts and guides cannot set endpoints. A resource stop can leave a weaker verified interval and a better exported literal. A verified upper can also come from a different attainment, such as a prior DAG. Keep `best_checked`, `upper_proof` and `lower_proof` separate. Equal TOTAL can hide different actual UA counts. Replay now preserves the UA of the receipt's named incumbent on a tie.

The native controller uses one search worker and a shared wall deadline. It reserves verification and publication time using recent durations, caps search rounds separately and checks remaining time before dispatch. The first SPR phase is optional. Defaults allow two search rounds, one extra proof profile, 12 billion production and 120 billion verification units per attempt. Scratch, resident profiles and graph storage have separate bounds. The controller retains at most 128 MiB alongside a search worker. File mappings, runtime overhead and cooperative deadline checks make these different from hard process limits. The ledger records work, times and memory counters by phase. A run need not consume the whole allowance.

## Results on d1–d10

The [pinned panel](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/paired/PLAN.json) pairs one guided and one `--unguided` run on each archived search and baseline tree pair. Each pair used the same logical CPU and alternating first arm. The two additional d4 cases reverse two tied founders. Each run allowed 240 seconds overall, 45 seconds for one search round, 4 GiB, 1.5 billion path units, 3.6 billion units per automatic proof and 120 billion per verification. Extra proof profiles were disabled to isolate search ordering. These are assisted starts. The larger-budget and supplied-plan [A and B intervals](NATIVE-AB.md#what-the-evidence-establishes) remain the reference for best known results.

| Case | Best input | Verified lower in both arms | Verified upper in both arms | Gap |
|---|---:|---:|---:|---:|
| d1 | 11,870 | 10,910 | 11,870 | 960 |
| d2 | 493 | 490 | 493 | 3 |
| d3 | 9,365 | 7,750 | 9,365 | 1,615 |
| d4 | 14,241 | 10,516 | 14,240 | 3,724 |
| d5 | 392 | 392 | 392 | **0** |
| d6 | 853 | 839 | 853 | 14 |
| d7 | 4,247 | 4,203 | 4,247 | 44 |
| d8 | 2,217 | 2,212 | 2,217 | 5 |
| d9 | 1,770 | 1,770 | 1,770 | **0** |
| d10 | 629 | 603 | 629 | 26 |
| d4, combined first | 14,240 | 10,863 | 14,240 | 3,377 |
| d4, native merge first | 14,240 | 10,516 | 14,240 | 3,724 |

[All twelve pairs](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/paired/paired.tsv) tied in both endpoints and literal hash. Two closed before any search. Across the ten guided searches including both d4 variants, the [job counters](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/paired/runs.tsv) recorded 17,472 positive-priority path openings, 79,170 promoted seed masks and 105 regional targets moved out of 172 with positive burden. These counts include repeated work. Several rounds hit time limits. One seed, shared-machine timings and repeated d4 inputs provide no evidence for a speed claim.

## What d4 teaches about proof budgets

Two literals at TOTAL 14,240 redistribute 19 changes across columns, giving distance 38. With the native-merge tree as the fixed source, [pricing the other witness](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/arms/d4-profiles/run/LEDGER.jsonl) added 347 to the lower bound at 3.6 billion units **per attempt**. [Reversing the inputs](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/arms/d4-direct/run/LEDGER.jsonl) retained the stronger first bound. The order of the individual results reverses at a larger allowance.

| Production cap per attempt | Native merge | Combined | Best after both |
|---|---:|---:|---:|
| 3.6 billion | 10,516 | 10,863 | 10,863 |
| 7.2 billion, separate single attempts | 10,902 | 10,876 | 10,902 |
| 12 billion | 10,920 | 10,885 | 10,920 |

The [single-attempt controls](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/matched/) with the same total production cap both beat the two short attempts and paid for one replay each. The 7.2 billion native-merge control reached 39 points higher and used 739 million verification units versus 1,172 million for the split. The [12 billion comparison](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/d4/d4-proof-01/diagnostic/run/LEDGER.jsonl) fixed S and varied W. None of these policies improves on the prior 11,004 supplied-plan result.

Adding two more candidates at 14,241 and 14,242 exposed a failure of distance-first selection. With one extra attempt the most distant tree (distance 72) raised 10,516 to just 10,525. The tied 14,240 tree raised it to 10,863. This motivated the default preference for score before distance and the [three-policy rerun](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/final-order/). In the rerun the new default and score-only control both reached 10,863. Distance first reproduced 10,525. Treat this choice as calibration on d4. Larger distance alone says nothing about which proof will finish within budget.

[Importing the archived d4 receipt](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/arms/d4-import/run/LEDGER.jsonl) gave a verified interval of 11,004–14,229 before search. Its version 5 prices modulated the fresh guide on 1,319 positive sites. Its DAG supplied donor material. Starting from the literal at 14,240, search exported 14,229. The new proof alone gave 10,544–14,229. The final interval comes from the supplied receipt. That run does not isolate a contribution from price modulation.

## Startmat

Both the [guided](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/start-guided/run/LEDGER.jsonl) and [control](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/start-unguided/run/LEDGER.jsonl) runs started with the two archived 59,408 trees. Clade exchange found 59,407. After an incomplete chart repair, the controller restarted on the checked literal. Indexed repair reached **59,406** with UA 1. All three upper endpoints per arm replayed against a 52,243 lower bound. Each run had a 660-second deadline, two 150-second search caps, 8 GiB, 1.5 billion path units and 3.6 billion proof units per attempt. The shell guide had 7,811 then 7,806 positive sites. Neither arm reached a terminal enrichment plateau.

The final trees have different named topology hashes and identical original-site cost vectors. The controller skipped a duplicate proof profile. Running each separately with a 120 billion cap recovered **52,783–59,406**, gap 6,623, on [one tree](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/cross/replayed.json) and [the other](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/cross/second.json). Each used about 18.02 billion production and 2.02 billion verification units. [Exchanging those trees](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/cross/exchange.log) and [adding the earlier best](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/cross/plus.log) both tied 59,406. Preserve different topologies for exchange even when their proof priorities coincide.

## Reproduction and safeguards

From a build with the optional Python tests enabled, run the focused checks, an archived paired trial and an independent replay as follows. Choose available CPUs and a fresh output directory.

```sh
ctest --test-dir build -R 'Joint|joint_|PlateauRegions|PlateauProducers' --output-on-failure
python3 -B docs/atg/qualify_joint.py --larch3 build/larch3 --out /tmp/paired \
  --cpus 0,1,2,3 --seconds 240 --search-seconds 45 --path-work 1500000000
python3 -B tools/larch3_joint_replay.py /tmp/paired/d4-01/guided/run --larch3 build/larch3
```

The [panel driver](qualify_joint.py) pins both tools and inputs. The [independent checker](../../tools/larch3_joint_replay.py) stages data in private folders, generates its own commands and verifies each admitted receipt in a fresh process. It reconstructs the interval, checks observation and reference identity and compares the ledger and summary. Its scope is the certificate evidence. The [CLI tests](../../tests/topology_certify/joint_cli.py) separately recompute exported literal scores. They cover exhaustive small-tree closure, mismatched observations, stale witness pins, oversized receipts, exhausted proof and replay budgets, optional version 5 prices and guide refresh.

The initial Startmat runs preceded the final prior-import changes. The paired panel preceded resource handling refinements and the new extra-profile order. Both used zero extra profiles and no prior. [Final-binary replay](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/final-external.json) covers these runs and the separate proof diagnostics. Together with the three final policy comparisons this accounts for 55 independently replayed receipts in 39 runs. The [archive notes](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/REPORT.md) identify builds, commands and exclusions.

**Next test.** On new owners, compare one long proof with two short ones, including both verification costs. Record which proof stage consumed the last work and whether it was near completion. Try reusing common observation and partition computations across alternative witnesses while rechecking all witness-dependent rows. For search, test different named clades among tied cost profiles and record exclusive admitted improvements under a short deadline. Promote a policy only after it changes verified endpoints or consistently reduces cost.
