# Live portfolio checks

A dry policy can be evaluated against all previously completed branches. The [live driver](next_live.py) instead executes the public `joint --portfolio` command with only the frozen model, input paths and common donor. Each purchased branch starts a fresh grammar. All branches use the same four input trees and append the selected zero, one or two trees before observing the last donor. The continuation has four rounds of two jobs each. A branch can establish its own proof interval. There is no portfolio certificate.

## Checks

1. The driver validates the model and all input digests before each invocation. It verifies the ordered donor copies in each purchased directory, and that no other branch was published. The [branch checker](next_live_branch.py) obtains the exact named states from the original observations, checks every continuation witness and compares the reported terminal score and reference edge with the exported tree.
2. A fresh process runs the installed joint replayer for each branch. The checker reconciles the credited proof files, actual verification charges, profile work, session counters, candidate sequence and all five prices with the branch ledger. It separately recovers the slot fingerprint from the literal genomes and their available child partitions. For plain models the signal and its charge must both be zero.
3. The first `--portfolio-replay` receives just the purchased observations, with zeroes in every unused row. The [comparison](next_live_grade.py) rereads the separate full-menu solver and replay records, reconstructs all twelve actions per founder, and runs a second dry replay with their complete feedback. Both traces must match the live actions, insurance indicators, support bit masks, posterior mass, match depth, stalls, proof availability, slot observations, stage scores and decision work. An independent [integer decision calculation](next_policy_choice.py) checks the choices and posterior states. The sum of the standalone slot charges must equal the corresponding live total.
4. [Public CLI tests](../../tests/topology_certify/portfolio_cli.py) include a two-donor example with a distinct optimal Bellman first choice, malformed models and feedback, exhausted and ample verification budgets, an off-model observation, a late insurance purchase, differing named observations and rejection of altered identity digests.

## Direct forecasts on the first 16 founders

The [initial run](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/live/summary.json) uses the first 16 founders in order, two candidate menus per founder with identical actions and score forecasts, and a three-call limit including at most one final insurance purchase. A Bellman first decision looks ahead two calls. The posterior matches the arrival and the first two continuation prices. It may also use the observed slot. The last two prices are forecasts of paid search. The best checked score over all twelve actions sums to 5,511.

| Direct model | Calls | Total score | Founders missing menu best | Credited receipts | Branch work | Policy work | Slot work |
|---|---:|---:|---:|---:|---:|---:|---:|
| Scores | 33 | 5,513 | 1 | 146 | 240,754,927 | 158,247 | 0 |
| Scores and slots | 26 | 5,519 | 3 | 124 | 183,759,131 | 619,011 | 4,744,906 |

All 59 [purchased branches](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/live/calls.tsv) matched the independent runs in witness bytes, arrival and continuation scores, credited receipt counts and final proof brackets. The [meter differences](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/live/comparison.tsv) were confined to internal replay. The 57 differences totaled 802 units, with maximum magnitude 28. Timing fields can change the byte length of the proof text. No attempt count changed.

The [action sequences](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/live/founders.tsv) differed on eight founders. After the last call the mean surviving donor count was 34 without slots and 6.06 with slots. A narrower posterior still left some score improvements unpurchased. On founder 015 the slot policy bought 1-graft and stopped at 328 while 0-packed attained 323. On 011 both policies reached 325. Without slots the first two branches yielded no certified lower bound. The insurance call to 0-split established a verified 116–325 interval. With slots a single call to 0-packed established the same interval. Both variants obtained at least one verified lower bound on every founder.

These are checks of execution on a subset. The work counters exclude external replay CPU and model construction. They support no claims of a new global record or of equal wall time between policies.

### What the direct model missed

The [retrospective diagnosis](next_live_residual.py) identifies the actual donor by its top partition, eight slot rights and complete top genome. The [surviving support](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/live/residual.tsv) contained the actual donor in all 32 runs. Each of the four misses came after one purchase. Even with the actual donor known, the model ranked the purchased action above the first menu optimum.

* On 010 the slot policy reduced support to the sole actual donor, row 32. It predicted 412 for 0-packed and 416 for 0-split. Search reversed their order to 407 and 405.
* On 015 all ten surviving rows priced 0-packed at 335 or above, so none justified a second purchase against the observed 328. Its realized 323 would have gained five.

A useful follow-up would price the probability of reversing the measured incumbent under held-out terminal forecast errors. Even a perfectly identified donor can leave uncertainty over the continuation. This diagnostic used the complete menus after launch and supplied no feedback to the live policies.

## Independent confirmation with quartet forecasts

A [separate launch](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/live/summary.json) used the first 16 founders of the independent seed 7719311 panel. Both policies used the quartet forecast, matched all five prices, allowed two calls and disabled insurance. Both attained the best observed score on every twelve-action menu, summing to 5,088. The different cohort, forecast, match depth and call policy prevent attributing the change from the first study to any single factor.

| Quartet model | Calls | Founders with a lower bound | Credited receipts | Branch work | Policy work | Slot work |
|---|---:|---:|---:|---:|---:|---:|
| Scores | 19 | 13 | 72 | 140,985,398 | 157,475 | 0 |
| Scores and slots | 18 | 13 | 67 | 134,301,936 | 849,114 | 3,000,453 |

All 37 branches matched their independent controls, including proof counts. Twenty replay charges differed, adding 36 units in total. The [slot policy](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/live/founders.tsv) saved one call on 002. Both started at 1-graft and attained 370. The plain policy also bought 0-graft, which tied. Across 16 founders the summed branch, slot and decision charges fell by 2,991,370 units.

The [192 independently verified controls](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/live/controls.tsv) distinguish two causes of missing lower bounds. On 001 and 015 no action supplied one under these caps. On 012 the two policies stopped at 0-packed with a checked 264. All three split actions and cross also gave 264, with verified lower 101. This is a concrete opportunity to select an extra proof-bearing representative among actions with equal predicted scores. The control evidence does not establish that a prospective policy could recognize that opportunity.

## Reproduction

The commands below check the saved results. The driver requires the installed public binary, installed helper, sealed model inputs and independent control runs. Use `--launch` followed by `--grade` on an archive with a fresh `live` directory to repeat execution. Use `--cpus` to select available host CPUs. Confirmation grading can begin once all twelve controls are present for every selected founder. When available, it also compares the complete cohort table and scheduler feedback files.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-native-adapt.VO62Qkr5
I="$Q/final/install"
python3 -B tests/topology_certify/portfolio_cli.py "$I/bin/larch3" --helper "$I/share/larch3/larch3_joint_replay.py"
python3 -B docs/atg/next_live.py "$Q" "$I" --check
python3 -B docs/atg/next_live.py "$Q/confirm" "$I" --confirm --check
python3 -B docs/atg/next_live_residual.py "$Q" --check
~~~
