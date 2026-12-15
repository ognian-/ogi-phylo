# Root repairs on unseen synthetic donors

[Generator and grader](root_generated.py) · [Frozen cases](../../../ogi-phylo-results/atg-root.m5SE6Evt/generated/repeat/PLAN.json) · [Case scores and work](../../../ogi-phylo-results/atg-root.m5SE6Evt/generated/repeat/table.tsv)

**Unrestricted exchange found the best score in all 96 grammars and used the least total metered work.** Among the 84 cases where four or fewer contacts could improve the zero-contact baseline, degree-one repairs attained that minimum in 76 cases and degree-two repairs in 81. Both tied the baseline on the other 12. Degree two beat degree one in five cases and tied it in 91. All five gains occurred with three input trees and independent observations.

| Method | Sum of scores | Tied four-contact minimum | Tied unrestricted minimum | Native work |
|---|---:|---:|---:|---:|
| Zero contacts | 3,483 | 12 | 11 | — |
| Exhaustive through two contacts | 3,322 | 75 | 72 | — |
| Exhaustive through four contacts | 3,301 | 96 | 93 | — |
| Degree-one repairs | 3,309 | 88 | 85 | 2,602,616 |
| Degree-two repairs | 3,304 | 93 | 90 | 3,528,488 |
| Unrestricted exchange | 3,298 | 93 | 96 | 2,204,310 |

The oracle scored 40,586 trees. In 87 grammars multiple trees tied for the unrestricted minimum. A hit means equality of score. The three exchange scores differing from the four-contact minimum were all better by one. Work counts are native meter units. They exclude Python enumeration and do not establish a timing advantage on larger grammars.

| Inputs and model | Cases improvable within four | Degree-one hits among those | Degree-two hits among those |
|---|---:|---:|---:|
| Two, independent | 19 | 18 | 18 |
| Two, noisy pairs | 21 | 21 | 21 |
| Three, independent | 20 | 14 | 19 |
| Three, noisy pairs | 24 | 23 | 23 |

All 624 degree-one offers and 748 degree-two offers were priced, with no truncation, rejection or fallback. Forecasts understated actual costs 111 and 159 times respectively. Of those, 46 and 73 failed even to improve the baseline. Seven degree-one forecasts overstated costs. Degree two overstated none. These counts describe the selected offers only.

### Why degree two missed

Each of the [six misses](../../../ogi-phylo-results/atg-root.m5SE6Evt/generated/misses.txt) cost one extra change. Cases 77, 79 and 86 needed at least five contacts. Cases 16, 57 and 75 had optimal supports of size three, three and four. In case 16 a shortest optimal support at root 2 uses contacts 0, 1 and 5. The only improving component pairs are (0, 1) and (1, 5), each saving one. Neither can combine with the other under the disjointness rule. A targeted follow-up could reprice the union of two overlapping pairs at the same root, counting their common mark once. The joint price must be recomputed.

## Scope and design

Before scoring, we fixed 96 cases with seed 74219053 plus the zero-based case number. We kept every case. The four combinations of input count and observation model each have 24 cases. Each case shuffles names into triples. Two input trees have six triples and three input trees have five. Within each triple, each tree receives a different random binary resolution. Above the triples, each tree repeatedly joins two to four randomly chosen groups, keeping multifurcations hard. The first tree is the source. All inputs share observations.

* **Independent** cases draw six columns independently at the tips and the fixed UA.
* **Noisy pairs** give a random pair in each triple a shared change at a dedicated column repeated once or twice, then add two independent columns. This deliberately rewards local repairs.

Both models balance alphabet sizes two, three and four. Input count also changes the number of tips, so comparisons between those strata cannot isolate a donor-count effect.

The [Python oracle](../../tests/topology_certify/root_repair.py) enumerates every tree assembled from these partitions, matching slots by exact named cover. A contact uses a parent-to-child partition adjacency absent from all inputs. The baseline permits zero contacts, including recombinations at existing adjacencies. Every score uses a four-state Sankoff calculation over all original positions including the fixed reference edge. We reread each native witness, checked its names, tip states, topology, score and UA cost, and checked each priced repair against feasible trees with its recorded contacts and patches. All minima here apply only to this finite donor grammar.

## Reproduce

From the repository root, use an installed public binary with standalone root modes and a fresh output directory. Each repair uses a degree-one or degree-two chart, four contacts, 512 trials and one million combinations. All three native modes receive 60 billion work units, 1024 MiB and 30 seconds per case.

```sh
Q=../ogi-phylo-results/atg-root.m5SE6Evt
out=$(mktemp -d)/generated
python3 -B docs/atg/root_generated.py "$Q/install/bin/larch3" "$out"
python3 -B "$Q/generated/summarize.py" "$out/table.tsv"
python3 -B "$Q/generated/misses.py" "$out"
cmp "$out/table.tsv" "$Q/generated/repeat/table.tsv"
```

The initial run and a repeat after dictionary formatting produced byte-identical score and work tables. The repeat records the current driver's SHA-256 digest.
