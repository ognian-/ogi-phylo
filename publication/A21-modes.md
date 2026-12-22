# A21 · Which triple conflicts survive a signed refinement?

**Reprice the stored conflicts.** Of 22,081 violated rows found by disjoint support at the new feasible points, 22,061 already had a disjoint-support witness in the parent. Yet 6,278 of those were absent from the acquisition bank because the old LP point satisfied them. Newly incompatible choices explained just 20 further rows. The [separate LP test](A21-forecast.md) also shows why the new witness is only a forecast target. A policy can hit more violated rows and close fewer domains.

We sealed parent rankings over the 96 heaviest wave-nine cells before branching. Each had at least one surviving child. We kept the largest child of each. Pricing all pair conflicts closed 16 of the 96 representatives. The remaining 80, from 11 source boxes, all had strictly stronger sign sets than their parents and verified feasible witnesses for the all-pair relaxation. Only these 80 are scored below. A hit means that the offered triple excludes the child's particular all-pair witness. A strict exclusion means a separately checked certificate rules out the entire signed domain at score 628.

| Parent ranking | Hits in 640 | Strict at 8 | Hits in 2,560 | Strict at 32 |
|---|---:|---:|---:|---:|
| Unscaled deficit | 528 | — | 2,096 | — |
| Deficit × capacity | 526 | 24 | 2,068 | 33 |
| Direct support adjustment | 498 | 29 | 1,972 | 32 |
| Spectral residual | 494 | 25 | 1,957 | 32 |
| One shuffled residual | 502 | 30 | 1,968 | 33 |
| Support loss alone | 210 | — | 889 | — |
| Projected support loss | 489 | — | 1,875 | — |

The first eight direct offers excluded five more cells than capacity-adjusted deficit despite 28 fewer hits. A packing has to distribute price over site capacities. Many violated rows can compete for the same sites. At 32, the mode correction changed 475 selections from direct. It added 392 hits and lost 407, leaving the same 32 strict exclusions. It reduced summed violation size in seven boxes and tied in four. All 15 within-band shuffles scored more hits at both budgets. The local spectral adjustment did not improve this acquisition rule. The correction's direction, the truncation and the assumption that balanced disjoint supports deserve higher priority remain choices to test on another frontier.

[Complete held ranking results](A21-B21/d10-modes-summary.tsv) · [Per-parent records](A21-B21/d10-modes-ranks.tsv) · [Clustered comparisons](A21-B21/d10-modes-controls.tsv) · [Independent pricing](A21-B21/d10-forecast-grades.tsv)

The comparison of the two LP witnesses includes **both** a change of signed domain and the addition of the whole all-pairs relaxation. A row labeled as newly violated cannot be attributed to branching alone. For a cleaner temporal forecast, solve the same pair relaxation before and after the branch. Freeze a menu of option witnesses, including satisfied triples near the price threshold. Reprice the stored rows jointly with a check for newly exposed conflicts. Reserve the more expensive three-way join test for regions where the hub witness misses material exclusions.

## How much of the new bank could be anticipated?

The original parent banks held 54,045 offers on these 80 parents. They already contained 15,783 of the 22,081 future violations, accounting for 86.0% of summed positive deficit. In 35 cells the bank covered the entire future violation list. In cells 92 and 93, both in box 46, it missed all 306 and 238 respectively. All those conflicts were licensed in the parents. The only 20 rows needing a newly exposed conflict had compatible parent option triples. Eight were on parent 3 and twelve on parent 49. None of those 20 was violated at the old LP point.

How much would a wider reserve cost? The two subsequent child rerankers suggested 3,016 distinct parent-triple addresses at 32 positions each. Every one already had a parent hub witness. Widening the parent slack threshold from 1 to 1.5 would cover all but three. This would require storing **8.1 times** as many offers. The wider search checked 78,092,292 pairs of partial supports. It first rounded each gap down after scaling by two thirds, guaranteeing a superset. It then enforced the exact threshold on original integer gaps. This is a retrospective coverage curve. It does not show how to pick those offers without seeing child prices.

| Strict parent slack ceiling | Offers across 96 banks | Later choices covered out of 3,016 |
|---:|---:|---:|
| 1.00 | 65,532 | 2,790 |
| 1.05 | 275,287 | 2,898 |
| 1.10 | 307,176 | 2,938 |
| 1.25 | 402,974 | 2,964 |
| 1.50 | 530,775 | 3,013 |

[Retrospective coverage](A21-B21/d10-modes-reserve.tsv) · [Enumeration work](A21-B21/d10-modes-reserve-work.tsv)

## Keeping four older priorities

The separate exploratory [child rerank](A21-B21/d10-forecast-after.tsv) applied direct and spectral ranking again after observing the all-pairs witness, with 32 slots each. Direct closed 34 of the 80 residual domains, modes closed 35. Across these 69 certificates, **all 144 paid triple uses came from the original full parent banks**. The wider reserve improved coverage of future offers but contributed no new paid triple to these particular certificates.

The decisive example was parent 62. The [three paid triples](A21-B21/d10-modes-extra.tsv) ranked 17, 4 and outside the first 32 in the parent direct list. In the child direct list they ranked 22, outside the first 32 and 25. The child mode correction assembled all three at ranks 14, 17 and 32. The [pooled parent menu's exact witness](A21-B21/d10-forecast-complements.tsv) satisfies all of the first 31 reranked mode offers. Rank 32 alone defeats that witness. The direct child witness in turn satisfies two of the three paid rows and violates rank 17. The two direct lists supplied complementary parts of the same proof.

We tested a fixed rule retrospectively. Keep the first $k$ parent direct offers, then fill to 32 slots from the child direct list, skipping duplicates. For each of the 80 domains and every $k$ from zero through 32 we asked whether the list contained the complete set of positively priced triples in any verified receipt. All other prices in such a receipt come from the common base and pair rows. A match therefore certifies the same exclusion. A missing match leaves the question open.

**Retaining four or seven old priorities supported every one of the 35 known closures** at 32 slots. No other tested quota covered all 35 by this criterion. These are exploratory lower limits on the number of exclusions. They used child pricing before choosing the final list. The four-slot rule is a candidate for another prospectively sealed wave, along with a rule that protects older offers with distinct site loads.

[All retention quotas](A21-B21/d10-modes-mix.tsv) · [Origins of paid rows](A21-B21/d10-modes-paid.tsv) · [Subset test](../tests/topology_family/a21_modes_mix.py)

## Which alternatives changed?

For a parent and one of its descendants, the available options for every tight event can only shrink. An old disjoint support stays disjoint. A positive deficit on the child's all-pair feasible point rules out empty individual or pair support. Either would impose a unary or binary charge of at least one, consuming the whole triple deficit. Hence **every parent offer with positive child deficit still has a disjoint-support witness with the same hub**. The audit checks this identity on every feasible point.

To measure the opportunity ceiling, enumerate the whole bank of violated, hub-witnessed triples at the child. This is a sufficient certificate of joint impossibility. Some triples evade the hub test. The [coverage table](A21-B21/d10-modes-coverage.tsv) distinguishes six disjoint origins.

* `in_bank` was forecastable by the sealed candidate generator.
* `reprice` had a parent hub witness and only became violated after the price changed.
* `joined` had a complete compatible parent option triple despite a positive parent deficit. Removing a parent option exposed a new conflict.
* `hidden` already lacked any complete compatible parent triple but the hub test missed it. Some of these are recoverable by a complete three-way join test.
* The `joined_reprice` and `hidden_reprice` classes additionally had no parent deficit.

These are projected necessary conditions on trees. A compatible option triple may never be realized by a tree. The child all-pairs witness also need not be unique. Changing the LP's feasible point can change the ranking of useful rows. Every definitive exclusion in the [pricing test](../tests/topology_family/a21_forecast.py) is separately checked with integer arithmetic.

## Design

[Protocol](../tests/topology_family/a21_modes_protocol.txt) · [Forecaster](../tests/topology_family/a21_modes.py) · [Audit](../tests/topology_family/a21_modes_grade.py)

The 96 largest signed parents are fixed by the [A20](A20-proof.md) wave-nine ledger. Stable event IDs are signed integers in the A20 atlas, with negative site ordinals for singletons. A candidate is a sorted triple of event IDs, scoped to one parent. The [seal](A21-B21/d10-modes-seal.sha256), created at 15:36:46 UTC on 22 December 2026 before wave ten, binds all opportunities and scores, four primary rankings and eighteen diagnostic orders, source and inputs. Its SHA-256 digest is `748ef4b462d9e0bff2a1929fe60d1980d617942a01323349d52b7792d307c148`. The held parent sample uses one alignment and shared ancestry. The comparison tests transfer to finer signed domains.

Write $s_i$ for excess above event $i$'s tight-projection bound at the parent witness for the original 6,007 rows. The candidate generator requires

$$
d=1-s_i-s_j-s_k>0.
$$

At hub event $i$, retain options compatible with its parent's required and forbidden clades. For each neighboring event with $s_i+s_j<1$, mark the hub options admitting at least one compatible choice for $j$. For a candidate, the two nonempty marked sets must be disjoint, and the two neighbors must separately have a compatible pair. These conditions require at least one of the three integer excesses to be positive on any common tree.

Let $p,q$ be the two marked fractions. The normalized joint support loss is

$$
L=\sqrt{\frac{pq}{(1-p)(1-q)}}.
$$

It is exactly minus the centered correlation of these disjoint binary indicators. Choose the largest loss across admissible hubs, breaking ties by event ID. The single-row capacity $c$ is the smallest ratio of available site multiplicity to total demand over the row's sites. A repeated site contributes every demand. This is a heuristic scale that ignores competing rows and exact equalities fixed by the signs. The joint packing step elsewhere enforces the real constraints.

* **Primal** uses $dc$.
* **Direct** uses $b=dc(1+L)/2$.
* **Modes** uses the direct score and a bounded correction. Center and normalize each nonempty proper indicator column and form $Z$. Find the two leading left singular directions of $Z\operatorname{diag}(\sqrt{1-s_j})$, preserving any tied subspace at the cutoff. With their orthogonal projector $P$, read $-Z_j^T P Z_k$. Regress these values within the parent on an intercept, $d,c,L$, both support fractions sorted by size, log option count, log neighbor count, $dc$ and $b$. Divide each residual by the larger of 0.05 and its standard deviation, clip to $[-2,2]$, and multiply $b$ by one plus a tenth of that quantity.
* **Shuffle** reassigns those same residuals within bands of about 64 contiguous direct ranks. Fourteen more frozen draws and four ablations test raw deficit, capacity, support loss and the unadjusted projected correlation. No descendant labels enter any of these scores.

The [work ledger](A21-B21/d10-modes-work.tsv) charges all 22 orders the same acquisition. There were 7,064,751 hub-neighbor tests, 648,684 uncached exact projections and 32,364,742 pairs of surviving partial supports to check. Of 113,816 disjoint pairs below the slack threshold, 75,563 passed the remaining compatibility test. Deduplication left 65,532 parent-triple offers. The factorization used 1,593 local matrices with 5,647,613 entries total. The ledger reports the dense factorization proxy $nm\min(n,m)$ for each $n$ by $m$ matrix. The spectral methods incur this extra work. The common run took 169 seconds elapsed, 147 user CPU seconds, including bank initialization and ablation generation under variable CPU frequency.

## Replay

The [small controls](../tests/topology_family/a21_modes_checks.py) include a parity contradiction, a restored joint option, a newly exposed conflict, repricing without a structural change, row permutations and a tied singular cutoff. They compare 384 synthetic projections against the independent A20 enumerator.

From the repository root with Python and NumPy installed, run the following against the archived inputs. The acquisition used NumPy 2.5.5 with one BLAS thread. Set `PYTHON` to an interpreter containing NumPy if needed.

```sh
data=../ogi-phylo-results
run=$data/larch3-A21-B21.zMYXFzug
new=/tmp/a21-modes-replay
driver=tests/topology_family/a21_modes.sh
"$driver" check "$data" "$run" "$run/modes"
"$driver" seal "$data" "$run" "$new"
cmp "$new/lock.tsv" "$run/modes/lock.tsv"
"$driver" grade "$data" "$run" "$new"
```

Choose a fresh output directory for `seal`. The full feature hash includes floating-point scores and therefore requires a compatible numerical stack. On fresh acquisition, produce only `proof/parents.tsv` before the seal. Wave ten and child pricing come afterwards. The original grading process consumed completed child records as prices arrived, verifying exact agreement with the final control ledger. Replay reads this ledger directly. Diagnostic child orders in `after.tsv` deliberately use the child point. Keep these out of the parent forecasts.

For the retrospective diagnostics, first verify [the primary and adaptive price receipts](A21-forecast.md#reproduction), including the exact paid supports. Continue with the same variables.

```sh
for task in reserve cost paid mix
do
    "$driver" "$task" "$data" "$run" "$new"
done
```

[Held results](A21-B21/d10-modes-results.sha256) and [reserve results](A21-B21/d10-modes-reserve.sha256) use paths relative to the A21 archive root. The [forecast seal](A21-B21/d10-modes-seal.sha256) uses paths relative to the modes directory for generated files, the A21 archive for proof inputs, the wave-nine proof directory for `A20/` and `tests/topology_family` for `code/`. The solver and the ranking pipeline are independent research tools.
