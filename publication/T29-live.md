# T29 · Predicting the value of a refill from the next sampled winner

**The sampled-winner rule picked a best refill in all ten fresh groups. Simply counting how many paid rights the sample would release made the same ten choices.** Taking the first matched offer hit four. The full forecast reproduced 43 of 45 immediate refill price/count pairs and 41 of 45 final pairs.

A cheaper two-offer forecast doubled the final winner count in three groups relative to direct refill and tied the other seven. Both reached a score sum of 6,297, one point better than waiting for five. The improvement depends on budget. At the exact per-group bills of direct refill the more expensive two-offer policy lost seven comparisons.

## Prospective test

[T28](T28-live.md#exploratory-release-control) suggested that the next sampled tree can reveal how much room will open for paid rights. On those observations, assuming the native call would return its input unchanged picked a best refill in ten of ten groups. The [T29 protocol](../tests/topology_family/t29_live_protocol.txt) specifies a test on [new founder groups](T29.md). The common path uses the cutoff-14 fallback, UPGMA tie seeds 54101–54140, a confirmed stall and two common probes. Only the two dormant trees already paid for supply the optional bank. Each result concerns named winners of the specified d10 grammar.

A physical grant installs every production of the donor for free. A production already paid for can release a slot without changing the grammar. Each branch has room for five outstanding new rights, within sixteen including inherited rights. It receives two physical calls, each one native TBR pass on a uniformly sampled current winner. The rank seed depends only on the group and wave. The second sample uses that branch's actual current grammar.

### Forecast and matched choices

1. Compute the [minimum price and number of ties for every exact footprint](T28-live.md#a-price-for-each-named-footprint) through four rights. Among supported four-right unions, order by lower price, higher count, then mask. Measure up to 24 exact native installations. Prefer a comparison at the best available price and count among cells matched on price, count, slots and installation cost. Favor more matches then lower cost. Take up to eight in input order. See [measurements](A29-B29/t29-live-screen.tsv) and [ancestry](A29-B29/t29-live-groups.tsv).
2. For each installed set X, draw the first winner before making any physical call. If its footprint uses k of those rights and the donor returns the same tree, every production remains active and the branch can add up to \(5-|X|+k\) rights. [Reprice the best additive purchase](../tests/topology_family/t29_forecast.py) over that installed grammar. Choose the lowest forecast price, then highest count, then earliest offer. Forecasting uses just the first draw. Evaluate the immediate refill and the final outcome after the second physical call separately.
3. [Freeze](A29-B29/t29-forecast-choices.tsv) the selected offer alongside three controls. Use the first match, the largest number of releases predicted from the draw alone, or the lowest expected price then highest expected count under the exact distribution of k. [The record](A29-B29/t29-forecast-offers.tsv) includes every chosen rank, winner key, predicted release mask, usage histogram and price/count curve. The primary comparison is the sampled forecast against first matched after two calls.
4. Execute [each distinct early choice](../tests/topology_family/t29_live_run.py), repricing after the first grant and spending the available room. Carry every remaining paid right. For an optimal refill choose the fewest additions then lowest mask. There are no withdrawals.

The [prospective receipt](A29-B29/t29-live-archive.sha256) begins `20240cfcdd5c`. It covered all 238 screened charts, 45 matched offers and 15 additional choices used by the direct and two-offer controls. The 60 distinct choices plus four other controls per group give 100 physical histories. The [founder gate](A29-B29/t29-founder-fallback.tsv) used 31 quotes and nine native fallbacks. All 40 first and second selected keys agree with the corresponding native keys.

### Less expensive alternatives

**Direct refill** makes the best unscreened purchase through four, using the least size and mask among tied optima. It refills after one actual grant. **Pair** tests the sampled forecast on the first two of those direct optima tied on price, count and size. With one candidate it simply takes the direct choice. Neither policy needs the native chart screen and both pay for the chosen installation.

**Wait** takes one call before buying through five. Controls also include two calls without purchases, buying five immediately, and keeping the direct opening without a refill.

### Costs

The [policy ledger](A29-B29/t29-live-budgets.tsv) starts after the two common probes. A full cap per group allows 4M TBR, 3M profile and 64M grammar units. Retain the last fully affordable chart. Compare quarter, half and full caps, the actual per-group vectors used by waiting and by direct refill, and unlimited answers. When all three capacities advance proportionally, one more checkpoint becomes affordable at the largest of 48 times TBR, 64 times profile and three times grammar. [Every interval](A29-B29/t29-live-frontier.tsv) uses this common clock through 192M ticks.

The matched policies pay for the complete screen, counting the selected chart once. Sampling-based policies pay for every requested first draw at installation and receive credit for reusing the chosen draw when making the first call. Grammar includes the [T28 marker tariff](T28-live.md#work-and-forecasting), native chart work, sampling and the required forecast calculations. Evaluation-only witness checks, alternate histories, allocation, sorting and I/O are outside those counters. [Individual paths](A29-B29/t29-live-endpoints.tsv) give standalone bills before matching and forecast surcharges.

## Which policy paid for its work?

The [full-cap results](A29-B29/t29-live-summary.tsv) compare each method at two calls per group. Win, tie and loss counts compare lower score first and then higher named volume. Each group contributes one comparison. No count is a global tree count or a certificate.

| Policy | Score sum | At 629 | Wins/ties/losses vs direct | TBR | Profile | Grammar |
|---|---:|---:|---:|---:|---:|---:|
| Skip | 6,298 | 5 | 0/0/10 | 6,959,441 | 11,369,083 | 38,335,236 |
| Hold four | 6,298 | 5 | 0/1/9 | 6,957,002 | 11,368,827 | 58,952,134 |
| Buy five immediately | 6,298 | 5 | 0/3/7 | 6,957,776 | 11,369,487 | 60,876,920 |
| Wait for five | 6,298 | 5 | 0/3/7 | 6,958,084 | 11,368,810 | 60,660,444 |
| Direct refill | 6,297 | 5 | 0/10/0 | 7,705,242 | 11,368,051 | 79,498,328 |
| Pair | 6,297 | 5 | 3/7/0 | 7,705,813 | 11,367,784 | 98,824,292 |
| First matched | 6,297 | 5 | 4/4/2 | 7,706,519 | 11,368,560 | 362,782,324 |
| Matched, average forecast | 6,297 | 5 | 3/5/2 | 7,706,668 | 11,368,486 | 401,994,861 |
| Matched, most releases | 6,297 | 5 | 7/3/0 | 7,706,955 | 11,368,366 | 388,652,751 |
| Matched, sampled refill | 6,297 | 5 | 7/3/0 | 7,706,955 | 11,368,366 | 427,815,448 |

At half cap, waiting, direct refill and pair completed all ten groups. The full sampled forecast did not reach the first installation in any group. Its native screen alone cost 296,923,488 grammar units in aggregate. Starting at 36,387,904 of 192M ticks on the common clock, pair always beat direct somewhere without losing in another group. The corresponding point for the full sampled forecast was 151,433,292 ticks.

Under the actual waiting vectors, direct refill beat waiting once, tied three times and lost six. Under the actual direct vectors, pair finished both calls only twice and lost one point in aggregate. The success of the forecast at full cap does not establish a saving at tighter budgets.

### Was the prediction informative?

[Forecast results by group](A29-B29/t29-forecast-results.tsv) and the [comparison](A29-B29/t29-forecast-comparison.tsv) use final outcomes of the matched choices. Nine groups had unequal endpoints. The sampled forecast and the maximum-release rule picked all nine correctly. Taking the first match picked three, and using the usage-weighted average picked two. Both leading rules had 9.5 expected hits out of ten if ties were broken uniformly. The simpler rule spent 23,731,141 additional grammar units on prediction versus 62,893,838 for full repricing.

Uniform choices from the ten fixed menus give 43/8 expected hits. The chance of ten hits is 7/24,576 under independent uniform choices within this fixed panel. This is a descriptive control. All groups share d10, several policies were evaluated and the realized answers depend on the sampled ranks.

The separate pair control had two eligible direct optima in eight groups and unequal final values in three. It doubled volume in groups 4, 5 and 6. **Retrospective follow-up.** Choosing the most sampled releases inside just this pair, taking the first on ties, would have changed only group 8 and retained all ten final prices and counts. Summing each selected standalone bill and the unselected first draw gives 84,895,049 grammar units. Freeze that cheaper pair rule on fresh groups and repeat across distinct sampling seeds before considering a learned model.

## Which part of a donor mattered?

Let M be the installed grammar, X the new outstanding rights, R the rights in X supplied by the actual donor D, and G every genuinely new production in D outside M. Let \(V(M,c)\) be the best attainable price and then winner count from buying at most c additional dormant rights while keeping M. Write \(c=5-|X|\). [Four repricings](A29-B29/t29-live-effects.tsv) separate what arrived from what became free.

| Component | Fixed grammar | Room for additions |
|---|---|---:|
| Neither | M | c |
| Release only | M | c + size of R |
| New productions only | M with G | c |
| Both | M with G | c + size of R |

The last calculation must recover the actual repair including its exact purchase mask. The [branch solver](../tests/topology_family/t29_live_run.py) treats unpaid donor rights as free and retains all newly paid obligations. The [independent component check](../tests/topology_family/t29_live_measure.py) fixes the installed rights in the grammar and varies the remaining budget instead. Removing one component while keeping the other measures whether it helped given the other component. The effects can interact. Inherited rights supplied by the same donor have a separate [grant ledger](A29-B29/t29-live-grants.tsv).

Among the 45 [matched choices](A29-B29/t29-forecast-accuracy.tsv), the first donor returned its input unchanged 43 times. All 45 predicted release counts were correct. The calls released 86 new paid rights. Removing the release component while retaining all new productions reduced volume in 30 cases and never changed the best price. The only fresh additions were the two first grants in group 1. Each introduced eight productions and improved the attainable score from 630 to 629. Both immediate prediction errors occurred here.

Group 2 explains the two additional errors at the final horizon. Offers p00 and p05 both reached the predicted 196,608 winners at 631 after refill. Only p00 acquired seven new productions on its second call and reached 98,304 at 630. The forecast tied these two and took p00 by order. The other improvement was p02, from 98,304 at 631 to 49,152 at 630. This group supplied the one-point difference between direct refill and waiting.

Of 64 within-group winning tree keys, 31 appeared under multiple grammars and 23 corresponded to different current scores or counts. Among the 119 distinct within-group grammars, 80 had multiple outstanding payment states. In **38 grammars** the first donor left all productions unchanged and changed the optimal refill value by releasing rights. Even a grammar that determines the current optimum and count can leave the next decision ambiguous.

## Replay and history exchange

The raw panel lives in `larch3-A29-B29.mhdFDpuN/live` under the results root. The sibling `exchange` directory contains the direct and two subsequent gated keys in `paths.tsv`, complete productions by grammar in `menus.tsv`, group-local bit names in `rights.tsv` and every coded history with its parent and physical proposal in `states.tsv`. Use the [group index](A29-B29/t29-exchange.tsv) to keep cohorts separate and join each path to the [native founder comparison](A29-B29/t29-founder-fallback.tsv) by group and seed. The [reader](../tests/topology_family/t29_exchange.py) reconstructs each menu and both outstanding sets from grants and purchases and independently verifies its price and count.

~~~bash
data=$HOME/github/ogi-phylo-results
live=$data/larch3-A29-B29.mhdFDpuN/live
script=tests/topology_family/t29_live.sh
bash "$script" --check "$live" "$data"
bash "$script" --audit "$live" "$data"
~~~

The check reads the [archive pins](A29-B29/t29-live-archive.sha256), verifies the tables, rebuilds summaries and histories, and checks all 192 [literal component optima](../tests/topology_family/t29_forecast_small.py) on small trees. The audit also reconstructs every forecast and branch, including winner survival and minimal blocker changes, and repeats all native jobs. For native replay alone use `--native`. To reacquire, complete the sibling `temporal` prefix first and use the same command without a mode on an empty live directory. To hold the cohort before physical continuation, use `--freeze` and then `--continue`.

Numerical replay reproduced the frozen forecasts and all 100 histories, covering 450 states and 200 grants. Native replay reproduced all 356 chart jobs in 128 batches and 135 distinct physical calls.
