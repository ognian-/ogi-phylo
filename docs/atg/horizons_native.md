# Horizon-aware continuation on a shared grammar

A continuation can make its local tree cheaper and still leave the published witness unchanged. The new native policy estimates a gain over the last committed grammar TOTAL. Both positions use the same target. Each keeps its own physical starting tree, repairs and history.

The [operator](../../src/larch3_joint.cpp) is available through `joint --shared-grammar` with two `--cursor TREE` arguments, `--slice-jobs 2` and `--cursor-horizon TOKEN`. The [public guide](../../README.public.md#estimate-remaining-gains-and-stop-early) gives the token format. The existing `--cursor-model`, fixed plans and simple race policies remain available as separate choices. No model is enabled by default.

## Paid decision state

The first two slices run in order 0, 1. Before opening the next slice the controller reads the most recent committed TOTAL and both positions' most recent paid slices. No later tree or end-of-run proof enters this decision. The remaining horizon is twice the number of unstarted rounds. It denotes requested jobs. Producers can still run out of work or time.

For a proposed position, form the following 27 entries. Each scalar is clipped to ±1,000,000 after any signed subtraction.

| Index | Quantity |
|---|---|
| 0–2 | Constant 1, cursor index, last committed TOTAL |
| 3–4 | Local price minus committed TOTAL, own then other |
| 5–6 | Number of intervening slices since each last ran, own then other |
| 7–16 | Own last two jobs in chronological order |
| 17–26 | Other position's last two jobs in chronological order |

Each job supplies local improvement, strict repairs, open repairs, quotes and debit, in that order. For example, the age pair for position 0 after `01` is (1, 0). After `01000` it is (0, 3). The token uses separate probability and conditional gain coefficients at 2, 4, 6 and 12 jobs. The largest supported horizon no greater than the request is used. At 8 remaining jobs this selects 6.

Both heads use signed integer dot products with weights of absolute value at most one billion. The maximum possible magnitude of a sum is below 27 × 10¹⁵. Clip probability into [0, 10⁶] and gain at zero. Multiply in unsigned 128-bit arithmetic and divide by 10⁶, rounding down. The result is a nonnegative expected reduction in millionths. Rank higher returns first, then lower current local prices, then position 0.

With `--cursor-review N` the controller repeats the computation every N additional slices. With `--cursor-stop 1000000` it stops cursor search if neither position offers more than one expected point of improvement. Equality stops. Omitting that flag permits a zero-valued choice to continue. Missing probes or a missing commit produce a local price race and disable the stop. A voluntary stop still allows the configured terminal proofs. It has no mathematical authority over the bracket.

## Independent checks

The [replayer](../../tools/larch3_joint_replay.py) rebuilds the two probes from the accepted offers and paid job traces. It checks each decision against the preceding commit before processing the next settlement. It checks clipping and integer arithmetic, model selection, vote timing, fallback, chosen cursor, voluntary stopping, remaining search count and the ordinary publication and verification meters. These checks audit policy consistency. Independently verified receipts establish global endpoints.

The [generated fixture](../../tests/topology_certify/horizon_cli.py) exercises exact threshold equality, early and late stops, the no-stop control, clipped signed coefficients, off-grid horizons, periodic reassessment and one-shot commitment. Negative controls include duplicate or conflicting flags, malformed tokens, changed repair counters, wrong snapshot prices, stale or missing decisions and an attempt to hide voluntary stopping behind a shortened round-limit report. Run from the repository root with

~~~sh
python3 -B tests/topology_certify/horizon_cli.py /path/to/bin/larch3
~~~

The [held dispatch](horizons_dispatch.md) compares paid native policies against forecasts fitted on earlier subjects. Decision inference remains controller work under the existing cursor accounting convention. The held runs reserve common planning funds outside the native online limit.
