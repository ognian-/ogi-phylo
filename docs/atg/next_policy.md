# Buying mixed continuations with the native scheduler

**On an independent 64-founder confirmation panel the native scheduler reached every menu minimum in 73 purchases.** Forecasting paid moves with the [quartet simulator](next_paid.md) saved 18 verified points over stopping the model at job four, at a cost of three additional calls. Observing which slots changed helped reduce purchases. The strongest evidence for score improvement came from forecasting the longer producer.

The initial panel and the confirmation tested different hypotheses. Both used complete native outcomes to replay a locked decision rule. The [live study](next_live.md) separately checks whether the public scheduler buys the same actions when it executes the branches itself.

## Initial panel

The [policy lock](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/policy/freeze.json) precedes the [launch](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/schedule/producer/start.json). We generated 64 disjoint synthetic menus with seed 7719310, four original trees, twelve offers including hold and one common external arrival per founder. Each alternative receives four rounds of two jobs. The first four jobs use pure refinement. The last four allow paid moves. All scores below sum the lowest verified job-eight price purchased per founder. The best of the [768 checked branches](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/schedule/producer/actions/held.tsv) sums to 20,337. This measures a finite menu under a particular producer and donor law.

The [primary comparison](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/policy/paired.tsv) used the direct paid forecast. Adding the physical slot observation changed 24 first decisions and 27 purchased sets. Two scores improved, three worsened and 59 tied. The paired score saving was −2 points [−15, 9]. The slot policy saved 11 calls [4, 18], 149.56 million charged units [39.65, 260.09] and 13.17 seconds of branch CPU [5.14, 21.23]. The 95% percentile intervals resample complete founders 5,000 times with seed 27092. Only score saving was primary. The intervals condition on the measured costs.

The [allocation ledger](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/policy/allocations.tsv) and [totals](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/policy/summary.tsv) include every policy. Bellman and greedy have a two-call cap here. Lower coverage counts founders with at least one independently replayed lower proof. Only 62 of 64 had one anywhere in the menu.

| Strategy | Calls | Score | Missed minima | Lower coverage | Charged millions |
|---|---:|---:|---:|---:|---:|
| Hold | 64 | 20,623 | 29 | 53 | 1,001 |
| Cheapest immediate quote | 64 | 20,513 | 25 | 59 | 1,002 |
| Direct single | 64 | 20,371 | 12 | 58 | 996 |
| Direct fixed pair | 101 | 20,356 | 6 | 59 | 1,570 |
| Pure Bellman with slots | 70 | 20,366 | 11 | 60 | 1,107 |
| Direct greedy with slots | 91 | 20,362 | 9 | 58 | 1,438 |
| Direct Bellman | 102 | 20,360 | 8 | 59 | 1,586 |
| Direct Bellman with slots | 91 | 20,362 | 9 | 60 | 1,436 |
| Raw features, Bellman with slots | 91 | 20,357 | 8 | 60 | 1,440 |
| Spectral features, Bellman with slots | 92 | 20,357 | 8 | 60 | 1,455 |
| Shuffled features, Bellman with slots | 92 | 20,357 | 8 | 60 | 1,455 |

The spectral policy tied the shuffled and raw controls on total score. The fixed pair scored six points better than the direct slot policy but used ten more calls. Allowing a third score-seeking call raised the direct slot allocation from 91 to 108 calls without improving the total. The insurance variant added four further calls and recovered one more lower bound. None of these comparisons shows a stronger global proof.

## Why extra information saved fewer calls than expected

The [Bellman pilot calculation](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/policy/pilot.tsv) predicted 83.73 calls without slots and 70.62 with slots. Its expected losses above the simulated menu minima were 0.33 and zero. The actual calls were 102 and 91. A shared error in the absolute paid forecasts can explain some extra purchases. The pilot estimates the difference between two forecasts. The next decision compares the actual incumbent with a forecast. A pessimistic forecast for every offer can suppress a useful second trial. Optimism can induce redundant calls.

An [exploratory replay](next_policy_offset.py) kept the first purchase and priced the second by the predicted difference on each surviving donor. A shared additive error then cancels. [On these same observations](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/policy/offset/offset_pairs.tsv) this removed 21 slot calls at a cost of three points, and 18 plain calls at a cost of seven. A better stopping rule would estimate the error in the *gap* between the untried action and the incumbent. It should include trials on which continuing was expensive or unhelpful.

## Exploratory quartet replay

The [paid quartet simulator](next_paid_probe.py) had its own [post-launch forecast lock](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/paid/quartet/freeze.json). We [replayed](next_policy_quartet.py) its forecasts after seeing initial results. The [path audit](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/policy/quartet/matching.tsv) matched all 768 job-six and 766 job-eight prices. The [two-call Bellman results](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/policy/quartet/summary.tsv) were 20,339 in 69 calls with slots, or 79 calls without. Both the three-price and five-price matching rules gave those totals. Slot-aware greedy needed 70 calls for the same score. The fixed pair reached 20,345 in 102 calls. Five extra insurance calls recovered two more missing proofs.

Both incorrect job-eight predictions occurred on test-023. Slot-aware Bellman bought 1-packed, reached 342 and stopped. The omitted 1-split reached 340. This illustrates a failure that even exact feedback matching cannot detect. A wrong forecast for an unpurchased continuation can survive every check on the chosen branch.

## Independent confirmation

For seed 7719311 we [froze](next_confirm_policy.py) both the action order and forecasts again, on a separate roster of 64 founders. The [confirmation lock](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/policy/freeze.json) was pinned in the [launch record](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/schedule/producer/start.json). The [primary comparison](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/policy/paired.tsv) kept the slot signal and two-call Bellman scheduler fixed. It changed the modeled objective from job four to job eight and extended feedback matching from the first three prices to all five. Both variants were evaluated on the same job-eight outcomes. The full [confirmation results](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/policy/summary.tsv) include the intermediate and static controls.

| Strategy | Calls | Score | Missed minima | Lower coverage | Charged millions |
|---|---:|---:|---:|---:|---:|
| Pure, slots | 70 | 20,558 | 6 | 58 | 1,737 |
| Direct, slots | 99 | 20,559 | 8 | 60 | 2,445 |
| Direct, slots, full feedback | 99 | 20,559 | 8 | 60 | 2,446 |
| Quartet single | 64 | 20,572 | 6 | 59 | 1,529 |
| Quartet fixed pair | 100 | 20,540 | 0 | 59 | 2,371 |
| Quartet, slots | 73 | 20,540 | 0 | 59 | 1,801 |
| Quartet, full feedback | 78 | 20,540 | 0 | 59 | 1,902 |
| Quartet greedy, slots, full feedback | 72 | 20,540 | 0 | 59 | 1,689 |
| Quartet Bellman, slots, full feedback | 73 | 20,540 | 0 | 59 | 1,802 |
| Quartet Bellman, slots, full feedback and insurance | 78 | 20,540 | 0 | 61 | 1,901 |

The menu minima summed to **20,540**. The quartet policy saved **18 points** [3, 38], with 6 wins and 0 losses. Removing any one founder left savings between 11 and 18 points. This cost three additional calls and 22.36 million additional native branch units. On this second panel only the comparison to pure was primary.

Three secondary checks help identify which components mattered.

* Keeping quartet forecasts but observing only the first three prices yielded exactly the same purchases. With all five prices, test-063 fell outside the modeled terminal responses. The [replay](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/policy/receipts.jsonl) retained four matching observations and stopped at 220, the verified menu minimum.
* Slot feedback saved five calls [−1, 11] at equal score versus full price feedback alone. A fixed pair reached the same score with 27 more purchases [19, 35]. Greedy used one fewer call than Bellman and also attained the menu minima. The panel provides no evidence that the extra Bellman computation is necessary for this result.
* Insurance recovered the last two available proofs in five extra calls, giving full coverage on the 61 founders with any menu proof. Spectral, raw and shuffled Bellman models with slots all scored 20,555 in 100 purchases. The learned spectral features did not separate these controls here.

A period of host throttling affected the confirmation run. The maximum measured external verification CPU was 7.72 seconds for one action. Interpret charged totals and time comparisons with that variability in mind. The [native branch counters](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/policy/allocations.tsv) are reported separately.

## Decision and accounting rules

The [prefix builder](next_policy_prefix.py) reads only the prefix and offered trees. The [model generator](next_policy.py) joins the [paid forecasts](next_paid.py) to the same 50 donor rows. Integer weights sum to 120 for each founder. Ties follow the published action order, with hold last. The policies use integer forecasts rounded to the nearest point, ties to even. With this order, units and optional second purchase, the fixed pair can differ from a simultaneous purchase of two distinct actions using floating prices.

1. For a hypothetical donor, find the alternatives installed under its exact physical parent after the chosen action. The [slot signal](next_slots.md) describes the donor partition and the positions that gain a new choice. It omits the identities of those new choices. All 768 corresponding initial observations matched the native implementation.
2. Greedy starts with the lowest expected price. Bellman groups hypothetical donors by each first action's observable information. In each group compute the minimum expected price possible after either stopping or adding one common second action. Rank first actions by total expected price, then expected calls. Every donor retains its original weight across all offers. This avoids treating sibling successes as independent.
3. Filter the surviving donors by the acquired slot signal when enabled, and by the observed arrival, job-two and job-four prices. The full-feedback variants also match jobs six and eight. If the intersection is empty, shorten the common price prefix. Ignore slots only when no donor matches the accumulated slots.
4. Reprice the next offer using its positive improvement over the best observed price at the modeled horizon, weighted over remaining donors. Bellman buys the largest positive expected savings on its second call. Greedy and subsequent choices divide savings by expected work. Historical rates use the [previous 48 mixed menus](../../../ogi-phylo-results/atg-adapt.WyorJsxv/schedule/producer/actions/held.tsv). Insurance can make one final purchase when no gain remains and no lower proof is available. It ranks actions by earlier proof frequency per unit expenditure. One proof cannot validate a different branch.
5. The [native replay](next_policy_replay.py) invokes the installed scheduler over completed action receipts. Only selected observations enter its decision state. [Independent calculations](next_policy_choice.py) check every decision, support mask, mass, fallback, returned score and proof flag. The [feedback audit](next_policy_feedback.py) rechecks inputs, witness and receipt ownership, per-branch work and prices. The [live runs](next_live.md) additionally execute only the branches purchased in that portfolio.

The call caps are identical within each paired comparison. Realized work varies. Charges include selected native branch work, native policy and slot counters, and external verification at 12.5 million units per CPU second. Static comparisons exclude offline selection. Branch CPU measures solving and external verification. The figures exclude forecast generation, training, process-launch overhead for the scheduler and completing unused branches. They estimate selected-branch costs using the measured menu and do not establish end-to-end speedups.

The initial [decision receipts](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/policy/receipts.jsonl) cover 6,144 policies by founder. The subsequent quartet replay added 1,536, and confirmation added 3,072. We extended the Python reader to allow matching all five prices in addition to the initial three. Rechecking the original policies after this change reproduced every receipt.

## Reproduction

Run from the checkout with NumPy, SciPy, the sibling archives and their installed binaries. Verification preserves the measured execution records.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-native-adapt.VO62Qkr5
python3 -B docs/atg/next_policy_prefix.py "$Q" --check
python3 -B docs/atg/next_policy.py "$Q" --check
python3 -B docs/atg/next_policy_replay.py "$Q" --check
python3 -B docs/atg/next_policy_offset.py "$Q" --check
python3 -B docs/atg/next_policy_quartet.py "$Q" --check
python3 -B docs/atg/next_confirm_policy.py "$Q" --check
python3 -B docs/atg/next_confirm_grade.py "$Q" --check
python3 -B -m unittest discover -s docs/atg -p 'next_policy_test.py'
~~~
