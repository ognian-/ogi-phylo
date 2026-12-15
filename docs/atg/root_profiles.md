# When does retaining numerical profiles pay?

[Native driver](root_profiles.cpp) · [Replay](root_profiles.py) · [Archived sessions](../../../ogi-phylo-results/atg-root.m5SE6Evt/profiles-final/) · [Earlier direct checks](d2_profiles.md)

An adaptive bank waits for the same incumbent to appear twice in succession. It prices the first request with a fresh bank, populates a persistent bank on the second and can reuse those rows from the third request on. A changed incumbent starts again. The incumbent digest only schedules caching. Reuse still checks exact numerical messages, tip multiplicities and reference identity. Each full trial checks leaf coverage and each published winner undergoes independent reassignment.

## Matched trajectories

We replayed the same 29 Source and witness pairs as the previous direct checks. They comprise 11 d1, 11 d4 and seven Startmat snapshots. Successive Source files differ. On 17 transitions the incumbent file stays identical. On nine it changes. Every request starts from the historical witness. None of the proposals generated here affects the next request.

Each session used signed ordering, at most four contacts, 16 trials per request, generation-specific cutoff one below the incumbent, ten billion work units and a two-GiB allowance. Persistent and adaptive sessions reserve 64 MiB from that allowance. The fresh arm uses a local bank for each request. The persistent arm retains profiles even when the incumbent changes.

Values in each cell follow **fresh / persistent / adaptive** order and cover the whole session.

| Case | Pricing work, millions | Whole-request work, millions | CPU seconds | Wall seconds |
|---|---:|---:|---:|---:|
| d1 | 11.26 / 4.82 / 6.63 | 188.46 / 182.02 / 183.83 | 5.06 / 4.61 / 3.69 | 5.06 / 4.61 / 3.69 |
| d4 | 11.50 / 6.23 / 6.75 | 306.53 / 301.26 / 301.78 | 3.73 / 3.94 / 3.95 | 3.74 / 3.94 / 3.95 |
| Startmat | 43.01 / 45.42 / 43.01 | 11,488.05 / 11,490.46 / 11,488.05 | 77.62 / 77.12 / 78.49 | 77.64 / 94.14 / 78.50 |

These are single sessions on a shared host. d1 and d4 ran on logical CPU 12. Startmat fresh and check ran on CPU 10, persistent and adaptive on CPU 12. Timings include intake through publication. Differences in timing cannot establish a speed advantage. [Deterministic counters](../../../ogi-phylo-results/atg-root.m5SE6Evt/profiles-final/summary.tsv) compare work within this build.

## Count repeated requests per incumbent

On d1 and d4, adaptive pricing took 41% less work than fresh pricing. This saved 2.46% and 1.55% of whole-request work respectively. Keeping the bank across every incumbent change saved more on both trajectories. Adaptive pricing cost an additional 1,811,815 units on d1 and 517,882 on d4 compared with that policy.

On Startmat every historical incumbent changed. Adaptive pricing retained zero rows and used 43,007,840 units, exactly 231 above a fresh bank. Always retaining profiles used 45,417,252 units despite 896,343 hits on earlier rows. Here the scheduling decision avoided 2,409,412 units of extra work. That amounts to 0.021% of the whole request sequence.

The [individual transitions](../../../ogi-phylo-results/atg-root.m5SE6Evt/profiles-final/changes.tsv) explain why. Deltas below are adaptive pricing work minus fresh pricing work. Negative values are savings. The first request on every incumbent cost 33 extra units.

| Unchanged incumbent | Consecutive requests | Second request | Third request | Entire run |
|---|---:|---:|---:|---:|
| d1 generations 1–8 | 8 | +124,531 | −839,963 | −4,750,104 |
| d1 generations 9–10 | 2 | +123,363 | — | +123,396 |
| d4 generations 1–10 | 10 | +199,032 | −618,217 | −4,746,671 |

In both long runs the third request repaid the cost of promotion. The last two d1 snapshots illustrate the risk of paying for a bank that never gets used. A controller that knows the current request is its last should skip promotion. A controller with uncertain horizon can compare the extra work of promotion with expected savings from future hits. These three runs are too few to estimate a reliable stopping probability.

### Even perfect reuse takes time to repay

A [separate control](root_profiles_repeat.py) issued the same first Startmat request four times. This deliberately fixes both the Source and the incumbent. It adds no independent search observations. Compared with fresh pricing, the four [measured deltas](../../../ogi-phylo-results/atg-root.m5SE6Evt/profiles-final/repeat/verified.tsv) were +33, +701,730, −551,290 and −551,290. The third and fourth requests each hit all 187,675 internal rows. Cumulative cost was still 150,473 units above fresh after the third request. **The fourth request repaid promotion**, bringing total savings to 400,817 units.

The controller should treat incumbent stability as evidence for reuse and also estimate the likely savings after rebinding. A useful next test would allow promotion only if the expected number of further matching requests times the measured savings per matching request exceeds the promotion cost. Estimate both costs on earlier runs, then test on separate trajectories. None of the three trajectories here is held out from policy development.

## What matched

The three bank arms and a separate adaptive check arm completed 116 requests, each pricing 16 proposals without falling back. Check mode also recomputed every price directly. All 464 snapshot and trial combinations matched the previous direct-scoring archive on recorded trial fields including TOTAL and UA, excluding work. Winner indices and serialized winning TREE hashes matched throughout. Each of the 116 normalized advisory traces matched the [previously pinned direct SHA-256](../../../ogi-phylo-results/atg-d2.oLQh8lMS/profiles/runs.tsv) for that snapshot. Normalization excludes pricing policy and instrumentation. Only the adaptive arms emit the scheduling fields.

The earlier independent rescoring covered these same winning files. None beat its incumbent. This replay measures the cost of unchanged proposals and makes no claim about better endpoints or global lower bounds.

## Reproduce

Use the sibling results archive and a public Release build with a compile database. Replace the CPU numbers with two available to the process.

```bash
OUT=$(mktemp -d)
python3 -B docs/atg/root_profiles.py --build build --out "$OUT" --cpus 10,12
python3 -B docs/atg/root_profiles_repeat.py "$OUT" --cpu 10
python3 -B docs/atg/d2_profiles.py --build build --out "$OUT/d2-compat" --cpus 12 --cases d1 --rounds 1 --trials 1
```

The archive includes [binary and script hashes](../../../ogi-phylo-results/atg-root.m5SE6Evt/profiles-final/build.json), [input pins](../../../ogi-phylo-results/atg-root.m5SE6Evt/profiles-final/inputs.tsv), [per-call results](../../../ogi-phylo-results/atg-root.m5SE6Evt/profiles-final/runs.tsv), all advisory traces and all 29 adaptive winners. The last command checks [trace compatibility](../../../ogi-phylo-results/atg-root.m5SE6Evt/profiles-final/d2-compat/summary.tsv) using the unchanged D2 script over 11 d1 snapshots with one trial each.

The [release cross-check](../../../ogi-phylo-results/atg-root.m5SE6Evt/validation/release_profiles.py) relinked against the final public build after a guard for stale pricing clients changed. All 116 [per-call counters and hashes](../../../ogi-phylo-results/atg-root.m5SE6Evt/profiles-release/runs.tsv) agreed apart from CPU assignment and elapsed times. The [four repeat deltas](../../../ogi-phylo-results/atg-root.m5SE6Evt/validation/release-repeat.log) were identical.
