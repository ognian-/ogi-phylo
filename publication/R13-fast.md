# Fast fixed-bank repricing

**Fast refitting preserved all three d3 integer lower bounds and used 4.5% to 48.2% of R12's pricing work.** The largest reduction came from recovering a previously discarded basis. The strongest frozen endpoint remains 7,944 against a verified tree of 9,364. Four subsequent generation rounds raised the lower bound to 7,947. A [further two rounds](R13.md#d3--keep-the-bank-reprice-it-then-grow-it) reached 7,951.

The experiment compares the archived R12 `larch3-rounds` executable with the R13 pilot using `refit --fast` on identical archived inputs. There was no separator feedback in these paired runs. Both arms converged numerically on each entire bank and reported zero final price violations. Work below is in billions of solver units. The [run register](benchmark-r13-fast.tsv) includes exact numerators, denominators, proof hashes and memory measurements.

| Frozen input | Decisions | Restored keys (zero basic) | Verified LB in both arms | R12 pricing | Fast pricing | R12 total | Fast total |
|---|---:|---:|---:|---:|---:|---:|---:|
| R11 retained | 19,755 | 2,131 (1,628) | 7,918 | 10.777 | 5.192 | 11.993 | 6.424 |
| R12 feedback | 24,024 | 2,326 (1,842) | 7,937 | 44.307 | 2.523 | 45.725 | 3.957 |
| R12 continuation | 26,830 | 2,485 (2,007) | 7,944 | 76.468 | 3.429 | 78.024 | 5.001 |

Across the three inputs, pricing work fell from 131.55 billion units to 11.14 billion. Total work fell from 135.74 billion units to 15.38 billion. **A runtime speedup remains unmeasured under matched load.** The R12 refits took 149 seconds in total and the fast runs took 300 seconds while sharing the assigned CPU with a concurrent growth campaign.

On feedback and continuation the recovered basis needed exactly one full scan. On the earlier retained bank, 38 full scans and 1,140 screened passes recomputed 758,482 decision dot products. The retained bank had the same rational objective in both arms. With different rounding and pivot paths, fast repricing changed the feedback objective by approximately +0.00000135 and the continuation objective by −0.00000001. These comparisons describe a finite packing problem.

## Separate growth experiment

Starting from the R12 continuation checkpoint, each new process repriced the previous bank, generated one new batch and priced the enlarged bank. The R12 verifier replayed the source and proof separately after each step. The gain is relative to the frozen R12 endpoint. The experiment does not establish that the acceleration caused the gain.

| Round | New incidence rows paid / added | New shapes paid / added | Repricing work after growth, billions | Checked packing | Checked LB | Gap |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 11 / 111 | 0 / 512 | 76.685 | 7,944.43536370 | 7,945 | 1,419 |
| 2 | 14 / 92 | 2 / 512 | 83.966 | 7,944.99967595 | 7,945 | 1,419 |
| 3 | 12 / 84 | 3 / 512 | 75.714 | 7,946.31982078 | 7,947 | 1,417 |
| 4 | 3 / 50 | 0 / 512 | 67.840 | 7,946.84350212 | 7,947 | 1,417 |

The second and fourth steps each raised the rational objective by more than half a point without changing the certified integer bound. The third step crossed two integer thresholds. New incidence inequalities were more often paid than new shapes. Those counts describe direct positive payments. They do not measure each family's marginal value in a counterfactual fit.

**Some initially unpaid rows became useful later.** Among the 1,024 shapes added in rounds 1 and 2, two received positive weight immediately and five more received it for the first time by round 4. Of 203 incidence inequalities from those same batches, 25 were paid on arrival and eleven more first appeared in a later packing by round 4. Of the 7,770 incidence rows already present in the starting bank, 118 were unpaid at that checkpoint and then appeared in at least one of the four packings. Exact row ordinals remain comparable because every extension preserves the full primitive prefix and the cuts. The [payment history](benchmark-r13-fast-cohorts.tsv) records those transitions. The small number of shape activations warrants a longer test before using these frequencies for scheduling.

In that table, `born` groups rows by the round they entered the study, with 0 for the frozen input. `seen` is the round being scored. `newly_active` counts rows paid now and absent from the previous packing. `first_ever` counts first payments within this study and `first_later` excludes payments on arrival. `returned` counts renewed payments after a gap. `immediate_retained` counts rows paid both on arrival and now, regardless of intermediate gaps.

Pricing the additional rows required many more pivots than recovering the initial stationary basis. This distinction matters for budgeting a campaign. The reduction in fixed-bank work cannot be extrapolated to a full round of discovery.

## What changes with `refit --fast`

The checkpoint holds two independent descriptions of an LP solution. One is a checked rational packing. The other names the basic rows and the binding capacity columns of a numerical solution. When weights land on a finite grid, some formerly tight capacities acquire tiny positive slack. R12 then discarded the whole list of basis indices. That can discard thousands of zero-valued basic decisions along with the positive ones.

Fast pricing retains these indices as hints after the usual checkpoint and packing checks. It builds a new inverse, tests its product against the current matrix, reconstructs the basic values from the original capacities, and checks residual capacities outside the basis. A singular or numerically infeasible restart falls back to the ordinary warm-support fit. After a successful restart, a new Devex reference avoids replaying a steepest-edge update for each installation pivot. Without a usable basis the solver keeps steepest-edge pricing.

Reduced costs are cached between full scans. For the entering gain \(g\), normalized pivot row \(z\) and decision column \(a_j\), the edge-weight calculation already uses \(z a_j\). Reusing this dot product gives the inexpensive update \(r'_j = r_j - g(z a_j)\). Each promising decision is repriced from the current sparse coefficients. A full numerical scan refreshes the cache after at most 31 screened passes and before accepting a stationary basis. A separate final scan tests all rows on the expanded dual prices.

The pricing counters describe the first fit. Full scans test all eligible nonbasic decisions. Partial scans include warm-only passes and passes screened by the cache. Priced rows count recomputed decision dot products. The final residual audit is separate. Installation pivots count toward total pivots even when a single scan confirms stationarity. Follow-up generation and repricing work are reported separately.

Only the rational packing and the independently replayed proof supply bound credit. Numerical convergence on a fixed bank says nothing about completeness of that bank or global tree optimality. Partial pricing can change a pivot sequence, a payment slate and subsequently generated rows. The usual active basis size and budget limits still apply.

## Reproduction

The archived study used `larch3-r13.0nYf7N7K/pilot/larch3`, SHA-256 `dcfa1969a7b3a5b01f57f3ce22d11f1548fdbb9e23f2236c194de1fa81deb74b`. This was a private release build with the same solver sources as the study. For each frozen source, proof and discovery file, the [paired driver](benchmark-r13-fast.sh) checks a pinned digest before refitting. Each invocation gets 200 billion work units and 1,800 seconds. An isolated copy of the source and emitted proof must replay under the R12 binary with the reported interval and source hash. The binary runs without programs on PATH.

From the research checkout, choose an unused output directory and run

~~~bash
A=$HOME/github/ogi-phylo-results
S=$A/larch3-r13.0nYf7N7K
publication/benchmark-r13-fast.sh "$S/pilot/larch3" "$A" "$S/fast-repeat" 9 \
    d3continue,d3retained,d3feedback fast,r12
publication/benchmark-r13-fast.sh "$S/pilot/larch3" "$A" "$S/growth-repeat" 9 \
    d3step,d3step2,d3step3,d3step4 fast
cmp "$S/growth-repeat/fast-cohorts.tsv" publication/benchmark-r13-fast-cohorts.tsv
~~~

For another build, replace the first argument with its absolute path. `default` runs the new binary without acceleration. The optional `d3cold` control suppresses both warm inputs and uses a shorter 32 billion work limit. `d3step` requests one generation round after the initial solve. Each subsequent step resumes the previous step's replayed checkpoint.

Raw R12 runs are in `$S/fast/bench/<case>/r12`, fast runs in `$S/fast/fast/<case>/fast`. The two arms ran in separate batches on CPU 9 with varying host load. The fast runs overlapped a growth trial. The register includes wall time for transparency. Use pricing and total work for the comparison. A pilot of unaided cold pricing was stopped after 282 seconds without a result and is excluded.

The first growth run is in `$S/fast/growth/d3step/fast`. Follow-on runs are in `$S/fast/follow`. The register counts warmed decisions as active, so the number of awakened rows depends on which basis indices the loader recovered. Newly paid rows in a growth round are counted separately.

The [cohort audit](benchmark-r13-fast-cohorts.sh) needs Bash, GNU core utilities and AWK. It checks the discovery digest, original primitive prefix and unchanged cuts. To reproduce the transition counts directly from the archived checkpoints without rerunning the solver, use

~~~bash
publication/benchmark-r13-fast-cohorts.sh "$A/larch3-r12.SDetaCcP/d3continue" \
    "$S/fast/growth/d3step/fast/run" "$S/fast/follow/"{1,2,3}"/run" \
    | cmp - publication/benchmark-r13-fast-cohorts.tsv
~~~
