# Sparse coherent Fitch responses

The [native chart](../../src/dag_fitch_chart.cpp) accepts `dag_fitch_chart_limits::sparse_profiles = true`. The control defaults to false. It applies to ordinary, typed and fixed-exterior objectives. The [repair probe](../../tests/incremental_chart_repair/probe.cpp) exposes `--chart-sparse-profiles on` for the retained chart and always uses dense storage in its cold comparator.

## What changes in the chart

Each candidate already has one weighted inside cost and a mask for every class. For an ordinary chart, a class includes the reference and the complete named leaf column. Typed charts retain the supplied class IDs, weights and reference orientation. A packed row stores exactly the exceptions to the singleton reference in increasing class order. The unchanged mask vector and scalar baseline continue to determine numerical dominance.

* Ordinary terminal rows read one increasing genome cursor. A bit per representative coordinate and a prefix rank per 32 positions map first occurrences to class IDs. Duplicate original coordinates contribute through the existing weight. The seed releases the directory. All exception slices live in the chart owner.
* Two packed children visit the union of their exceptions. At any missing class both give the singleton reference and add zero. At an active class take the intersection if possible, otherwise take the union and add the class weight. For a higher-degree product start with one reference vote per child. Replace each exceptional child's vote by votes for every state in its mask. At a touched class with maximum count $v$, return every maximizer and add $(d-v)w$ for degree $d$ and weight $w$. A bitset orders the touched classes. The vote array is reused.
* One 32-bit entry encodes 28 bits of class ID and four mask bits. A row stays packed if $4k\le P$ for $k$ exceptions and $P$ classes. A larger response uses the dense representation. A dense child triggers a dense join with forward cursors for packed siblings. Its result can pack again. A chart with more than $2^{28}$ classes uses the dense implementation throughout. Buffer allocation and cancellation follow the existing owner and work limits.
* The output support determines storage regardless of which join produced it. Hash matches are verified by an exact comparison. Candidate ordering, first-on-tie selection, cheaper replacement, immutable versions and physical traceback use the existing paths. A packed row can share its first child's slice when unchanged. The method retains one witness per numerical minimum. Donor multiplicity and through/avoid queries still require separate provenance.
* The fixed exterior charges the default mismatch on **every original column** first. For a packed exception $i$ with mask $M_i$ and reference bit $R_i$, its correction uses the histogram of original exterior masks $O$ in that class.

$$
\sum_O n_{i,O}\left([M_i \cap O=\varnothing]-[R_i\cap O=\varnothing]\right)
$$

This retains variation within a repeated inside class. The outside constant is added once. A changed exterior, a new reference, removal or a different observation universe needs a new chart. Existing extension checks only admit additive sources under the ordinary reference objective. The relaxed independent-site pass remains unchanged.

## Measurements

[Raw replay records](native_sparse.tsv) give source hashes, scores, work, profiles, owner peaks, conversion counts and times. All 18 dense and sparse solves matched the archived total, state count and combination count. For each input the dense work reproduced the archived pre-materialization debit. The median dense/sparse work ratio was **16.84**. Peak chart ownership fell on 16 inputs.

The probe compares every proper-node dictionary from response mask vector to minimum aggregate baseline. It checks matching class descriptors and translates class order if needed. All 488,262 proper-node occurrences agreed. The comparisons inspected 16,007,270,468 mask cells across both sides, including repeated reads when matching alternatives.

A second fresh sparse run materialized the selected Source edges and reassigned states with the tree engine. All 18 witnesses verified at the chart total including UA. The script requires the two sparse solves to agree on charged work. These are exact scores within each archived grammar. The comparison gives no certificate about unrestricted tree space.

The table reports work through the coherent solve including preparation, with the optional relaxation off. Both columns use the same seed, singleton reuse and unit reductions. One unit of work is an implementation charge. Ratios in this table describe operation budgets. Owner peaks include retained storage, staging and growth overlap on the chart provider. The input graph, separate scratch provider, comparator, emitted tree and verification live elsewhere.

| Source | Total | Dense work | Sparse work | Dense / sparse work | Sparse owner peak in MB |
|---|---:|---:|---:|---:|---:|
| d4 | 14,229 | 126,601,319 | 9,871,225 | 12.8 | 11.67 |
| d9 | 1,770 | 270,437 | 216,078 | 1.25 | 0.107 |
| Startmat cold | 59,446 | 18,489,061,826 | 38,344,376 | 482 | 25.64 |
| 20C adaptive | 157,699 | 22,558,148,340 | 82,899,938 | 272 | 84.92 |
| Historical best graft union | 59,420 | 26,334,434,519 | 45,426,100 | 580 | 38.82 |

The clearest scheduling consequence concerns the repair probe's default two-billion-unit work allowance. All 18 sparse solves fit below 83 million units. Seven dense solves exceed two billion, comprising Startmat cold, both 20C snapshots and the four large union snapshots. This is a retrospective work-budget comparison under the measured settings. It excludes publication and makes no prediction about tighter memory caps or the cost of constructing those Sources.

**When to request it.** d7 and d9 increased peak owner memory. In d9 the peak grew from 97,030 to 106,662 bytes even though 18 products used the dense fallback. The per-row rule bounds the size of one stored vector. It leaves compressed terminal copies, the vote array, scratch rows and buffer growth to the provider cap. A conservative prospective screening rule for ordinary Sources is $8E \le LP$, where $E$ is the raw observation entry count, $L$ the leaf count and $P$ the weighted class count. It targets at most half the 25% packed break-even density at the tips. Repeated original columns inflate $E$, and parent responses can change density. This retrospective rule would choose 14 of the 18 cases, missing useful d1 and d8 savings. Test on independent Sources and actual caller deadlines before changing defaults.

**Timing.** Elapsed chart time fell on 17 of 18 inputs, with a median dense/sparse ratio of 5.06. On d9 the sparse run took 18.8 ms versus 9.3 ms dense. These are single runs on a shared machine with concurrent jobs. Each time covers initialization, solve and probe logging. The dense comparator follows the sparse chart in the same process, retaining the sparse owner. Input loading, exhaustive dictionary comparison and witness verification are outside both times. These measurements cannot establish end-to-end search speedups. The [earlier replay](sparse_replay.tsv) counted mathematical support visits without the native seed, storage crossover or metering. Its counters have a different scope.

## Exterior audit

The [15 archived numerical panels](exterior_width.tsv) contain 340 ports and 123,355 price cells. Only coordinates whose outside response can change affect a price relative to the first outside choice. Grouping by the multiset of pairs of inside and outside masks on those coordinates gives 9,132 distinct histograms.

For each histogram the [test helper](../../tests/incremental_chart_repair/repair.cpp) builds an artificial 12-tip star. If the desired inside mask has $k$ states, assign $12/k$ tips to each selected state. All merge votes are integral. The resulting inside mask is the requested one, with known baseline $12-12/k$ per column. Seventy-two extra singleton changes force sparse storage. Their known baseline is 72 and one of them deliberately incurs a default exterior mismatch. The helper requires sparse joins throughout and removes the known padding penalty.

For body $i$ and exterior $j$, let $g_{ij}$ be this native crossing toll and $b_j$ the stored outside cost. Reconstruct the price as $Q_{i0}+(b_j-b_0)+g_{ij}-g_{i0}$. All 123,355 tolls agree with direct counting. All 116,676 sealed Startmat prices match. The D1 and D4 panels supply first-row prices and body anchors only. The artificial stars test the numerical boundary calculation. They convey no information about legal carriers or joint availability of the archived routes.

## Reproduction

Use an existing Release build configured for the repository's tests. The replay needs the sibling results archive. The default serial invocation reduces interference. For the stored table the command used ten workers on a shared 16-thread machine. The separate fixture command prints the verified exterior counts.

```sh
cmake --build "$BUILD" --target incremental_chart_repair_probe_original test_incremental_chart_repair_original
"$BUILD/test_incremental_chart_repair_original"
python3 docs/atg/native_sparse.py "$BUILD/incremental_chart_repair_probe_original" > /tmp/native_sparse.tsv
python3 docs/atg/native_sparse.py --exterior-fixture "$BUILD/test_incremental_chart_repair_original"
```

Add `--keep NEW_DIRECTORY` to retain the comparison logs and verified trees. The archive paths and native receipts are pinned in the [script](native_sparse.py) and the input hashes in the TSV. The paired run used a Release probe linked from the same probe and chart object files as the CMake build. A subsequent correction included possible packed terminal copies in the diagnostic seed payload upper bound. It changes no score, storage decision or work debit.

The ordinary test also checks mixed representations, general and binary arithmetic, a 12-way star, ambiguous typed masks, representative bit boundaries, repeated columns with different exterior masks, capped work, paged reads, deterministic edges and additive replacement against a fresh dense chart. Cold fixtures use exhaustive enumeration where feasible. After the diagnostic correction, a fresh sparse pass reproduced the retained solve record for all 18 cases, including all printed work and memory counters. The exterior audit was repeated as well.
