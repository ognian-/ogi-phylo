# Scaling the native quartet cache

The [native kernel](../../src/larch3_joint_temporal.cpp) forecasts two paid rounds from an **ordered binary tree** after pure refinement. The branch order matters. Reversing two groups with equal immediate gains can change the next set of eligible improvements. The [unit test](../../tests/topology_certify/temporal.cpp) has a four-tip example. Two variants start at 14 and reach 13 after one move. The producer's tie order then leaves one at 13 and the other at 12.

## What the bank keeps

Each cache instance copies one alignment and its reference. At each site, four bit planes record the DNA states allowed by a Fitch message. Each table entry has a pair of ordered child IDs, a cumulative cost, the planes and an optional completed root quote. The table compares both IDs after hashing. An exterior message joins the reference-side message to the sibling using the same table. A rotation only creates new interior entries on the path back to the root, while the subsequent traversal checks every eligible edge again. Exterior messages can change far from the rotated edge. A complete repeat still validates and looks up the child pairs.

The cache resets on a new basis. A forecast that exceeds its work or memory allowance returns an error and clears the output. Completed joins can survive a failed forecast. The bank retains entries until reset or destruction. It has no eviction policy. The number of distinct directed subtrees, multiplied by the number of 64-site words, determines the storage required for messages.

## Four-state pricing

For one site let the arm masks be A, B, C and D, with D including the exterior. Relative to a star, the split AB|CD saves one if

* A and B intersect,
* C and D intersect, and
* no state belongs to three or more of the four arms.

To see this, group the arms by the state assigned at each endpoint. With a single state on both ends the best cost equals the star cost. Using two states adds the edge cost of one, so a saving requires serving at least two more arms than the best single state could serve. This is possible only by serving all four arms when the best single state serves two. Summing these savings gives the exact release debit. The difference between the new and old supports gives the exact improvement from a proposed interchange. Several resolutions can gain on the same ambiguous site.

For nomination the kernel excludes sites already supporting the old edge from the new-vote list. If an ambiguous site supports both alternatives, a selected vote exposes both, with AC first. Pair orientation uses the lowest common nucleotide of the exterior-sharing arm pair and the lowest common nucleotide of the opposite pair. These choices extend the biallelic nomination policy heuristically. They give no guarantee of predicting the actual multistate search order or certifying an endpoint.

The [tests](../../tests/topology_certify/temporal.cpp) enumerate all 50,625 ordered combinations of four nonempty DNA masks, including ambiguous reference masks. Four additional sites ensure a profitable AC move for each combination. Both predicted scores agree with direct minimization over the two endpoint states. Tests also cover an 8,192-tip comb without recursion, repeated and reordered trees, invalid trees, depth escalation, every work cutoff through a full small call and a memory limit one byte below the observed peak.

## Scaling experiment

The [driver](../../../ogi-phylo-results/atg-directed.LnrCh2No/scale/measure.py) generates 15 alignments. Five sizes from 8 to 1,024 tips cross three widths from 73 to 4,097 sites. The first eight sites embed the tie example. The other sites have dense four-state data with IUPAC ambiguity. Each alignment uses a balanced tree, six ways to exchange the first four leaves in pairs, and one exchange across the entire tree. These give eight distinct ordered inputs. We append the same eight in the same order to measure exact reuse. Every forecast enables the deeper fallback.

All 120 distinct starting prices agreed with an independent four-state Sankoff calculation. Of these, 66 had an improving first move. For each distinct input the isolated process, first batch evaluation and exact repeat agreed on every reported forecast statistic. This checks execution and cache equivalence. Predictive testing requires observations of the subsequent native search.

The table reports metered work for the eight **distinct** calls after setup. Isolated calls create a new bank for each tree. The batch shares the bank across all trees. The repeat column gives work for the second eight calls. Peak memory is the maximum tracked allocation across isolated processes or the whole batch. The CLI's mapped input is separate.

| Tips | Sites | Isolated work | Batch work | Repeat work | Isolated MiB | Batch MiB |
|---:|---:|---:|---:|---:|---:|---:|
| 8 | 4,097 | 43,863 | 30,952 | 486 | 0.19 | 0.55 |
| 32 | 4,097 | 176,433 | 116,031 | 2,048 | 0.69 | 2.01 |
| 128 | 4,097 | 651,072 | 437,719 | 8,198 | 2.69 | 7.86 |
| 512 | 4,097 | 2,601,152 | 1,743,796 | 32,851 | 10.69 | 31.26 |
| 1,024 | 4,097 | 5,189,994 | 3,473,591 | 65,695 | 21.36 | 62.46 |
| 1,024 | 1,025 | 1,737,819 | 1,246,966 | 65,695 | 5.68 | 16.71 |
| 1,024 | 73 | 1,026,015 | 1,034,738 | 65,599 | 0.79 | 5.28 |

On the largest input the shared bank saved **33.1%** of forecast work on distinct trees. At the same tip count and 73 sites it cost **0.9% more**. For 4,097 sites, including setup and all repeats, the batch cost 20.700 million units compared with an estimated 280.567 million for sixteen isolated invocations. We doubled the eight observed isolated charges because each tree occurs twice. Of the 280.567 million units, 270.187 million are parsing and alignment setup. Sharing those costs dominates this comparison. The [full table](../../../ogi-phylo-results/atg-directed.LnrCh2No/scale/results.tsv) includes work, peak memory, hit and miss counts. The counters omit Python input generation and cannot establish wall-clock speedups.

For larger workloads first retain the packed tip basis independently of any tree. Then compare a bounded subtree table with the current persistent bank. Root quotes and ordered topology IDs may be worth retaining even after evicting large bit planes. A separate eviction policy for exterior messages could be especially useful when a local change propagates over many paths.

## Independent ordered-tree differential

A [second driver](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/differential.py) generates 160 biallelic alignments with 2–64 tips and 1–213 sites. Each uses 40 random ordered trees plus ten repeats. Both depth settings give 16,000 evaluations. The CLI matched the previous Python calculations for prices, tied ranges and sums, offer counts, and depth gain. Across both settings 2,014 evaluations had tied first moves and 972 had ties leading to different terminal prices. The fallback improved 426 evaluations with the switch enabled. The [log](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/differential-final.log) counts repeated rows and the two settings separately.

## Reproduction

From the repository root with the archived Python environment, use

~~~sh
Q=../ogi-phylo-results/atg-directed.LnrCh2No
LARCH3="$Q/final/install/bin/larch3"
python -B "$Q/scale/measure.py" "$LARCH3" > /tmp/scale-repeat.tsv
cmp /tmp/scale-repeat.tsv "$Q/scale/results.tsv"
PYTHONPATH=docs/atg python -B "$Q/temporal/differential.py" "$LARCH3"
~~~
