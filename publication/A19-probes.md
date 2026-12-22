# A19 · d6 suffix probes

The [native lazy solver](../src/topology_family_probe.hpp) reproduced all 308 first answers from the two [A17 panels](A17-B17.md), including byte-identical named witnesses and price vectors. A separate marker-based policy found a separator in one price check in every tested menu. It changed 195 first answers. These are matched replays of a previously explored d6 panel. They do not establish forecasting performance on new boxes or improve the count upper bound.

| Panel | Policy | Menus | Changed first answers | Full price checks | Search work | Whole stem work |
|---|---|---:|---:|---:|---:|---:|
| Palette | A17 count | 154 | 0 | 507 | 41,552,396 | 541,843,540 |
| Palette | Lazy first | 154 | 0 | 507 | 40,773,034 | 541,064,178 |
| Palette | Any witness | 154 | 93 | 154 | 40,497,576 | 540,788,720 |
| Reroot | A17 count | 154 | 0 | 434 | 32,611,532 | 490,356,853 |
| Reroot | Lazy first | 154 | 0 | 434 | 31,829,643 | 489,574,964 |
| Reroot | Any witness | 154 | 102 | 154 | 31,571,557 | 489,316,878 |

Lazy search saves 1.88% and 2.40% of search work. Any-witness search saves 2.54% and 3.19%. The whole stem reduction is only 0.14–0.21%. Most work still goes into the moment audit and the compulsory final replay of named trees. The [full measurements](A19-B19/d6-probes.tsv) include producer and verifier charges and exact A17 count upper controls. Stronger later count filters are separate experiments.

## Three different answers

1. The original `--condition-probes` tabulates every legal suffix order and every order attaining the proved gate on site 166. It retains all count columns.
2. Adding `--lazy-probes` keeps the A17 descending traversal order. A memoized Boolean query tests whether any completion reaches the gate. The query may stop at its first positive successor. A positive answer only permits the [full price test](../src/topology_family_stems.hpp). Accepted witnesses still undergo scalar replay on all stored coordinates. Counts of legal or admissible orders and the count-based direct rank are unset in this mode. They appear as `-` in the table and are absent from the JSON report.
3. Adding `--any-probe` to lazy mode first checks for the exact named child mask `80400000000` in a six-child suffix. With marker slot $d$, swap digit 0 with $d$ in the order `542130`. Check each resulting clade against the bans, the final gate, all price classes and the scalar witness. An absent marker or an unsuccessful trial falls through to the lazy solver. This dataset-specific shortcut follows the [Strassen metasearch experiments](../../strassen/composition/thirtyseven/_guard.py). It is only suitable when any separator suffices.

Each menu fixes a prefix and disjoint children. Given the remaining index set $S$, the current named clade is the cut minus the union of those children. Lazy evaluation builds the exact mask only for a queried subset, charges each word and scanned prohibition and caches that membership result within the menu. A failed one-step continuation can be reused across menus. Its full signature consists of the current gate mask, the last child label, the target and legality of the completed clade. The caller has already checked legality of the current clade. A wider failure would also need every reachable intermediate prohibition.

| Panel | Eager reachable edges | Lazy uncached | Lazy cached | Validation probes | Negative hits | Named subset reads | Ban comparisons |
|---|---:|---:|---:|---:|---:|---:|---:|
| Palette | 30,575 | 3,636 | 3,594 | 811 | 42 | 3,677 | 68,210 |
| Reroot | 30,709 | 3,668 | 3,613 | 822 | 55 | 3,652 | 67,554 |

The first two columns independently reproduce the [XXXV comparison](../../strassen/composition/campaign35.md) of 61,284 versus 7,304 reachable decision edges. Eager visits every reachable child of each existential query. A17's count chart additionally handles every subset for its multiplicities. The native negative guard saves 97 one-step edges at the cost of 1,633 validations. Its benefit is diagnostic. At this width recomputing the single transition is cheaper. Any-witness execution reads 1,078 named subsets and scans 20,720 prohibitions per panel, including all 154 final gates.

## Replay and checks

```sh
A14_DATA="$PWD/../ogi-phylo-results" tests/topology_family/a19_probes.sh /path/to/larch3 /tmp/a19-probes
(cd /tmp/a19-probes && sha256sum -c /path/to/ogi-phylo/publication/A19-B19/d6-probes.sha256)
```

The [driver](../tests/topology_family/a19_probes.sh) uses the pinned A13 and R21 inputs with A17 capacity, exact-mark, moment and witness options. Both A19 policies ran through native production and verification. The count baseline uses the [archived A17 receipts](benchmark-a17-b17.sha256). To run both panels concurrently, invoke the driver twice with a third argument of `palette` or `reroot`, then run `python3 -B tests/topology_family/a19_probes.py ../ogi-phylo-results /tmp/a19-probes`. Only the audit uses Python.

The [independent audit](../tests/topology_family/a19_probes.py) recovers each prefix and exact child menu from A17, verifies the original regional tables and re-enumerates all 720 permutations per active menu. It reconstructs both native decisions, prices, legality, memo charges and changed named clades. All 308 marker trials happened to succeed, so the counterfactual checks separately hide the marker in every menu and forbid a distinguishing shortcut prefix on each changed answer. The first valid order must survive both interventions. The [C++ control](../tests/topology_family/a19_probes.cpp) checks every binary mask tuple of width one through six, all three target masks, all current masks and three prohibition patterns against the original count DP. It also checks failed membership reads.
