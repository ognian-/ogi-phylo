# When the preferred root changes, the old votes expire

On the 60 previous [rank trial](rank_trials.py) founders, **all 360 initial positive conditional gains went to zero** by the second pilot. The instructive control was to wait. All 420 original contacts, including 60 hubs, were still available to buy. A new root introduced by the ordinary proof-guided tree request had already beaten every possible combination of these contacts before the first search. That separation gives a safe screen for current grammar prices.

These are reused, designed donor pools, grouped by the original paired seeds. This retrospective study used no new test inputs. I froze the five schedules before running and added the root and edge analysis after observing the loss of gains.

## What changed

I matched all five first pilot commits, incumbent scores and proof intervals per founder. The uncommitted prefix is identical for both delayed schedules and abstention, so I count it once. Each pilot fixes the voting hub and up to eight voters in order of conditional gain. The watch follows the **original** panel into the second pilot by named parent partition, child cover and child partition. Separately, the second pilot picks a fresh panel. Local mark numbers changed on 98 of 420 missing contacts after waiting. All identities resolved uniquely.

Let $C(S)$ be the best rooted grammar score when a set of missing contacts is permitted, with the UA edge included. At a given snapshot, a voter earns $C(h)-C(h,i)$, and a singleton earns $C(\varnothing)-C(i)$. In the initial panel **every** voter's two gains were equal. The aggregate initial matrix rank was 360, with 35 negative eigenvalues across founders. I checked the native votes' prices and matrix entries on both snapshots against a Python support DP and recomputed the old matrix even where the hub changed. Its off-diagonal entries are $C(h,i,j)-C(h,i)-C(h,j)+C(h)$. All old matrices were zero at the second pilot, including their off-diagonals.

| Prefix before second pilot | Installed / still missing of 420 | Renumbered among missing | Fresh voters | Sum of fresh ranks | Cases with fresh signal | Nodes / edges summed |
|---|---:|---:|---:|---:|---:|---:|
| Immediate wide | 171 / 249 | 178 | 31 | 28 | 18 | 4,945 / 10,359 |
| Immediate exchange | 231 / 189 | 139 | 7 | 7 | 7 | 4,943 / 10,355 |
| Wait or abstain | 0 / 420 | 98 | 65 | 62 | 35 | 4,659 / 9,238 |

All three had zero voter overlap with their initial panels. After waiting, 16 hubs persisted. A recurring hub may merely provide a common reference for unrelated voters. Histories keyed only by the hub or by mark number can transfer evidence to the wrong interaction.

### Locating the change within one round

For the uncommitted prefix I reconstructed the input union at the first pilot, after admission of the request tree and after one search. I priced all subsets implicitly with a fixed-menu parsimony chart, enabling the entire original panel at once without a degree limit. For each original root partition I also gave the optimizer **all** currently available contacts, then minimized over those original partitions. New roots could reach none of the 420 watched parent partitions even with every possible alternative open.

| Stage | Unmarked | All watched allowed | Original roots, watched allowed | Original roots, every contact allowed |
|---|---:|---:|---:|---:|
| Before request | 39,294 | 37,071 | 37,071 | 36,078 |
| After request | 23,157 | 23,157 | 37,071 | 36,078 |
| After search | 21,242 | 21,242 | 37,071 | 36,078 |

Entries are sums over 60 founders. At the request snapshot the all-open original roots lost by 13–404 points per founder, median 209.5. The old panel's best price on those roots stayed constant in every case. The new alternative changed which root won the minimum. No decay constant on past gains captures this particular mechanism.

## A safe test before pricing a contact

For this **fixed grammar**, let $B=C(\varnothing)$. Permit every contact at zero opening fee. At each site allow a different topology, retaining only the same top partition $r$. The four states use unit mutation cost. For a rule $p$ with slots $j$, the inside recurrence for one site is

$$
Q_{pj}(b)=\min_{c\in j} M_c(b),\qquad
H_p(b)=\sum_j Q_{pj}(b),\qquad
M_p(a)=\min\{H_p(a),1+\min_b H_p(b)\}.
$$

A leaf sends $[a\ne x]$ for its named base $x$. Charge the fixed UA reference base $u$ with $O_r(b)=[u\ne b]$. Summing $\min_b(O_r(b)+H_r(b))$ over sites gives a lower bound for this root, because every real derivation is permitted at every site. Drop roots whose bound reaches $B$. The cheapest version then marks every contact reachable beneath any surviving root. In these fixtures the old roots already fail this test immediately after the request by 8–361 points each, measured using the best old root per founder.

For a sharper test, propagate outside costs separately for each surviving root, in reverse topological order. At a candidate edge $e=(p,j,c)$ compute

$$
D_{pj}(b)=O_p(b)+H_p(b)-Q_{pj}(b),\qquad
L_{r,e}=\sum_{\text{sites}}\min_b\{D_{pj}(b)+M_c(b)\}.
$$

For each state $a$ of $c$, update $O_c(a)$ by taking the minimum over incoming alternatives of $\min\{D_{pj}(a),1+\min_b D_{pj}(b)\}$. This includes every possible exterior for a derivation using the edge. Forcing that edge at every site keeps a shared discrete choice, even though its ancestors and other branches may differ by site. Thus $L_{r,e}$ is a lower bound for every tree at top $r$ using $e$.

**Pruning rule.** If the minimum over reachable tops is at least $B$, removing $e$ preserves $C(S)$ for every optional set $S$, simultaneously for all such edges. Any tree strictly beating $B$ uses none of them, and a tree scoring $B$ remains available without them. Consequently every mixed price difference on a fixed panel is preserved. A tie can still matter to a forced-use witness, an uphill move, neutral retention, repertoire diversity or a future grammar. Recompute the screen when the graph changes. Keep the mark catalog and hub tie rules intact if identical policy decisions matter. The bound applies only to this grammar and has no independent authority as a global topology proof.

| Stage | Missing marks | After root reachability | After forced-edge test | No surviving mark | Inside / outside pattern × edge visits |
|---|---:|---:|---:|---:|---:|
| Before request | 1,800 | 920 | 654 | 0 / 60 | 401,280 / 413,196 |
| After request | 2,060 | 128 | 115 | 33 / 60 | 464,268 / 85,276 |
| After search | 2,320 | 320 | 184 | 25 / 60 | 539,796 / 154,240 |

I recomputed the exact all-open optimum before and after the screen on all 180 snapshots. It agreed throughout. All original and fresh selected positive voters survived at their respective measurement times. The stronger screen proved 40 of the 60 original hubs irrelevant to all current optional prices. The observed empty screens accounted for every snapshot without a strict all-open gain. In general the relaxation may leave false positives.

There are $P$ distinct site patterns and $E$ alternatives including installed ones. The inside cost is $O(4PE)$ and the outside passes cost $O(4P\sum_r E_r)$ over surviving roots and their reachable edges. Python vectorizes patterns. A native implementation could stream pattern batches, store per-rule and per-slot costs, and stop after the inside pass on a large set of overlapping roots. The visit counts above describe an **offline** computation. They omit vector operations, memory traffic, input preparation and the baseline chart. They do not establish native speedup. Compare against identical unrestricted outputs with both additional work and saved chart products metered before enabling it in a policy.

## Paid schedules and global proof replay

Every arm paid for two pilots. Waiting skips the first optional producer, with ordinary request, proof and search still running. The second pilot precedes the first delayed action. The 60 cases shared a 12M lifetime routing allowance per arm, 3M per pilot, panel 8, votes, four one-job searches, 5M proof work per attempt and seed 799403361. Parenthesized triplets below count lower, equal and higher final upper bounds than abstention, paired by founder. The bound totals are sums across heterogeneous problems, so compare paired signs as well as magnitudes. Upper denotes the best verified global upper bound. In all 305 runs it equalled the checked named tree's final TOTAL, including UA. The earlier grammar prices apply only to their indicated snapshots.

| Schedule | Eligible first / second actions | Verified proofs | Final lower / upper | Upper vs abstain | Route work M | Cap reached |
|---|---:|---:|---:|---:|---:|---:|
| Wide | 60 / 18 | 374 | 14,764 / 19,459 | (34, 17, 9) | 498.26 | 15 |
| Exchange | 60 / 7 | 359 | 14,764 / 19,482 | (36, 12, 12) | 456.07 | 6 |
| Wait wide | 0 / 35 | 339 | 14,761 / 19,487 | (34, 26, 0) | 479.16 | 4 |
| Wait exchange | 0 / 35 | 338 | 14,761 / 19,511 | (33, 26, 1) | 505.30 | 14 |
| Abstain | 0 / 0 | 301 | 14,762 / 19,742 | (0, 60, 0) | 422.80 | 2 |

The first common interval summed to 14,749–39,294. At pilot two it was 14,764–20,946 for wide, 14,763–20,856 for exchange, and 14,761–21,242 for all three uncommitted prefixes. Immediate wide beat waiting wide 10 times, tied 37 and lost 13. Immediate exchange beat waiting exchange 18 times, tied 22 and lost 20. The immediate arms had better sums but more losses against abstention. The small variations in the floor came from the verified proof trajectories. Watching contacts never adds a bound.

After waiting, a positive fresh rank and a positive direct root gain picked exactly the same 35 eligible second actions in either delayed schedule. Both gained 318 points immediately on those actions. Relative to abstention, final upper totals improved by 247 for wait wide and 223 for wait exchange on these 35. The remaining 25 cases gained eight points in each arm over later rounds. These results support refreshing a cheap opportunity test. They give no evidence of extra predictive value from spectral rank over direct positivity here. The other arms’ second pilots already reflect their earlier interventions, so their fresh ranks cannot be used to select the first intervention prospectively.

All 180 direct comparisons against the previous study's fixed wide, exchange and abstain schedules matched final literal, grammar and interval. Pilot charges differed. The incremental watch component cost about 0.293M per schedule across the 60 cases. Total pilot charges including both base charts ranged from 75.74M to 78.12M per schedule. Reusing an already-paid chart changes downstream charges. Comparing to a historical binary remains a regression check.

The matched **d4** control repeated its earlier live start with two searches, 50M per pilot, 5B route work and 500M per proof attempt. Each of five runs verified the same interval 9,370–14,240 and same named tree with zero UA changes. No pilot found a hub and generation stayed at one. Both wide schedules charged 33.526M each, both exchange schedules 49.728M each, and abstention 33.230M. The edge screen was tested on the designed panels only.

## Reproduction

The [archived study](../../../ogi-phylo-results/atg-wait.5ey9ExxY/watch/PLAN.json) pins inputs from `atg-rank.Q7xS7tXe/study`, d4, the installed executable and the replay helper. The capture took about 978 CPU seconds including replay. The 305 fresh-process checks covered 1,716 verified proofs. The driver validates every charged route event and the replayed owner, grammar and interval. `trajectory.tsv` records state at entry to each decision plus the action it produced. `contacts.tsv` records original and repriced contacts, `filter.tsv` contains the three offline snapshots, `runs.tsv` the terminal reports and `prior.tsv` the comparison with the previous build. `runner.py` records the capture-stage source. The final script adds independent grading. The reports can be regenerated against the preserved paths or rerun in a new directory.

```sh
Q=../ogi-phylo-results/atg-wait.5ey9ExxY
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/wait_watch.py grade "$Q/watch"
python3 -B docs/atg/wait_watch.py run /tmp/new-watch --install "$Q/primary/install" --cpus 11,13,14,15
taskset -c 11,13,14,15 python3 -B docs/atg/wait_watch.py grade /tmp/new-watch
```

Use a Python environment with NumPy and available CPU IDs. The exact captures retain absolute paths, so use a new directory for experiments on a different checkout.
