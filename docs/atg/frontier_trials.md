# Signed interactions and changing donors in a finite grammar

[The generator](frontier_trials.py) tests three limitations of the [nested donor experiment](overlap_trials.md). A pair can conflict even within one root. Either root can win. An opportunity can leave the measured menu through installation or loss of the alternative itself. The archive retains all 212 founders. Forecasting and intervention results are reported separately by the [prediction](frontier_geometry.py) and [action](frontier_actions.py) studies.

## Design

Each founder has 28 named leaves. Eight disjoint triplets can each resolve as $((a,b),c)$ or $((a,c),b)$. The other four leaves form two anchor pairs with distinct pairings under root productions A and B. These are different top partitions, so an installed triplet resolution under one parent can be missing under the other. The masks below use the low bit for triplet 0. Physical names are shuffled afresh per founder.

| Time | Change | Root and resolution mask | Even founder inputs | Odd founder inputs |
|---|---|---|---|---|
| 0 | Owner and initial donor | A `00`, B `3f` | 0, 1 | 0, 1 |
| 1 | Add donor 2 | A `41` | 0, 1, 2 | 0, 1, 2 |
| 2 | Add donor 3 and retire donor 1 on odd founders | B `b9` | 0, 1, 2, 3 | 0, 2, 3 |
| 3 | Add donor 4 | A `98` | 0, 1, 2, 3, 4 | 0, 2, 3, 4 |

Each snapshot uses a fresh load of exactly the indicated trees. Retirement is an experimental intervention on that input set. It does not erase branches from a running joint session. The schedule and assignment by founder parity use no observed price.

Each interaction column samples two DNA bases. A triplet either abstains or votes against the reference at its parent. For two or three variable triplets the fixed groups and UA edge favor the reference by respectively one or two votes. Up to an additive constant the optimal parent cost for $k$ variable triplets is

$$
\min(k-1,\sum_{i=1}^{k} z_i)=\sum_{i=1}^{k} z_i-\prod_{i=1}^{k} z_i.
$$

The phase of each vote $z_i$ can be the resolution bit or its complement. Opposite phases can therefore create antagonism. Variable-site weights and phases share a random grouping. Unary columns approximately balance each bit's average marginal cost under uniform resolution choices. A small anchor bias varies by founder. The two roots share their interaction columns but admit different installed configurations.

## What was measured

For each founder, enumerate $2\times2^8=512$ coherent shapes. Score each whole shape by four-state unit-cost Sankoff with the fixed-reference UA edge. Assign each shape the set of parent-slot-child edges it would need beyond the installed grammar. Query only sets supported by the present triplet alternatives, admitting zero, one or both requested edges. A missing edge is reachable solely through its own root. Unreachable singleton prices are null and unreachable pairs are omitted at that root. The envelope still has every pair. For edges in distinct roots, it takes the better optional singleton.

With baseline $B$ and optional prices $C_i,C_{ij}$, define $I_{ij}=C_i+C_j-B-C_{ij}$. A negative value means that the two individual savings cannot both be realized in full. An enabling arrow $i\to j$ requires $C_j=B$ and $C_i>C_{ij}$. A winner switch requires disjoint sets of minimizing roots, so moving into or out of a tie does not count.

| Split | Founders | Strict baseline switches / transitions | Negative / all envelope pairs | Positive pairs | Enabling arrows | One-way arrows |
|---|---:|---:|---:|---:|---:|---:|
| Pilot | 12 | 6 / 36 | 170 / 2,478 | 128 | 173 | 45 |
| Training | 120 | 78 / 360 | 1,424 / 24,780 | 1,067 | 1,422 | 462 |
| Held | 80 | 63 / 240 | 1,071 / 16,520 | 750 | 993 | 305 |

**Within-root antagonism survives conditioning.** Of the 1,071 negative held envelope pairs, 374 shared a root. Recomputing against the corresponding root's own baseline and singleton prices gives 1,024 negative and 923 positive interactions among all 7,840 co-reachable pairs. The other 8,680 envelope pairs span distinct roots.

A strict baseline switch occurred on 39 of 80 held trajectories. Seventeen of 320 held snapshots had a tied baseline. Allowing up to two optional edges changed the baseline winner on 65 snapshots. The resulting two-edge winner switched on 24 of 240 transitions. Thus the winning parent depends on the allowance as well as time.

Across held transitions, 2,200 old contacts stayed missing and measurable, 480 became installed and 80 disappeared. There were 200 arrivals. The final addition installed three contacts per founder. Missing prices after retirement are censored. Installed contacts have no incremental cost to admit again. These states must remain distinct in forecasts. The pilot, training and held trajectories are separate founders from the same designed distribution. Their transition counts are dependent within a founder.

## Native checks and actions

The unscreened native access diagnostic agreed on **848/848 snapshots**, 8,904 singleton prices and 43,778 envelope pair prices. The check covers named observation and reference hashes, both root partitions, reachability, active contacts, installed versus absent alternatives, conditional savings and signed interactions. It uses independently computed native lineage words within each founder. Diagnostic work ranged from 149,358 to 3,494,746 units, median 442,899, within 5,000,000 per call. Peak reported allocation was 1,944,308 bytes. These figures exclude loading and admission of the donors.

The action helper takes a case, current time, list of named missing contacts and a fresh destination. It copies the earliest active literal for each affected root, changes exactly the requested triplet resolutions and writes one donor per affected root. This uses only current choices. Adding two donors for a cross-root pair creates alternatives whose benefits need not coexist in a single tree. The time-2 to time-3 interval is nested in both arms. If an exogenous addition installs the same choice, that portion of the intervention becomes redundant. Separate policy checks must price the resulting joint state and count work. This synthetic exercise alone gives no evidence of a global bound or improved runtime on natural grammars.

## Reproduction

The archived directory is `../ogi-phylo-results/atg-frontier.hFN694A2/temporal`. From the repository root with Python and NumPy installed, run the following in a fresh directory.

```bash
out=$(mktemp -d)
exe=../ogi-phylo-results/atg-obligation.yy1eJD1n/reserved/install/bin/larch3
python3 -B docs/atg/frontier_trials.py "$out" all
python3 -B docs/atg/frontier_trials.py "$out" native "$exe"
python3 -B docs/atg/frontier_trials.py "$out" verify
```

The `all` and `verify` steps also check archived evidence in place. The archive's `root_counts.py` recomputes within-root and switch counts. `series.jsonl` combines pilot, training and held rows in that order. Its SHA-256 is `f59ddb0baad2df7786100cdf5d570b7c57789c57edcdd7dd234986f3694348ab`. Match contacts by case and the complete named edge. Pair indices refer to the current stage's contacts. The `native/CASE` directories retain literal inputs, each original ledger and the initial access trace. The ledgers contain temporary paths and timings. The diagnostic uses one unit of proof work and a session shorter than a search slice. The expected unresolved status is separate from the required complete access measurement.
