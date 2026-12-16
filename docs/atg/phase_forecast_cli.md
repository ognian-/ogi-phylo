# Forecasts on ordered trees and ambiguous refinements

The [native batch reader](../../src/larch3_joint_forecast.cpp) applies a single
[temporal bank](../../src/larch3_joint_temporal.hpp) to a set of ordered
trees sharing one alignment. This is a forecast of the two paid rounds
after pure refinement. Each tree is one post-refinement input. The output
can inform a purchase decision. An actual search, checked witness and
independent proof replay are still required to claim an improvement.

## Interface

```sh
cat >trees.txt <<'END'
forecast1 3 3 2
AAA
CCC
CAA
ACC
0 1 3 2
0 1 3 2
END
build/larch3 joint --forecast trees.txt --deeper --work 500000000 --bytes 536870912
```

The example repeats one tree. Its two predicted prices are 4 and 4 after
an initial 5. The second row reuses the first quote. The file is a regular
file of at most 512 MiB. Space, tab, CR and LF separate tokens.

1. `forecast1 TIPS SITES TREES` declares 2–1,000,000 tips,
   1–100,000,000 sites and 1–1,000,000 trees.
2. Give the reference sequence, then one sequence for each tip in
   zero-based ID order. Use exactly SITES uppercase IUPAC DNA letters per
   sequence. Each ambiguous letter denotes the set of possible bases at
   that position. The reference attaches to the root through a unit edge.
3. For each tree, give TIPS−1 ordered child pairs in bottom-up order.
   Pair number `i` defines node `TIPS+i`, counting from zero. Its
   children are distinct earlier IDs. Every node except the final root
   occurs once as a child. The file preserves physical child order and
   the original site order used by the nomination rules.

The optional work and owned-byte limits have their defaults in the example.
The read-only input mapping is counted separately. The batch validates
every tree before emitting any price. Invalid inputs and budget stops
return status 2. Require status 0 and a final `forecast_stop` before using
the results.

| Output field | Meaning |
|---|---|
| `index`, `start`, `sixth`, `terminal` | Input ordinal and scores at the pure endpoint and the two paid checkpoints. |
| `offers`, `second_offers` | Strict improving proposals in the first round and on the chosen first successor. |
| `ties`, `low`, `high`, `sum` | Number of best improving first moves and the range and sum of their terminal prices. With zero moves the last three fields all equal the terminal price. |
| `deep_gain` | Available gain on a first-round stall. Only `--deeper` deducts it from the terminal price. |
| `edges`, `hits`, `misses`, `cached` | Initial interior edges, reused and fresh subtree joins including exterior messages, and whether the entire ordered tree quote was reused. |
| `work` | Per-tree work on a price line. On the final line this equals the sum of those amounts plus `setup_work`, which includes parsing and cache construction. |
| `trees`, `unique`, `peak_bytes`, `bytes_in` | Batch size, number of distinct ordered trees, peak owned bytes and separately mapped input bytes. |

The ordinary rule examines a restricted set of moves of debit 1–3. The
deeper rule retains both supported orientations among the first 25 active
sites at debit 1–5 after a stall. See the [earlier derivation](next_paid.md)
for the binary case. With arbitrary DNA masks a four-arm resolution saves
one unit relative to the star whenever both pairs have nonempty state
intersections and no triple shares any state. Different resolutions can
share support. Gain for a particular exchange remains exact, while
eligibility and order predict the producer heuristically.

## Exploring larger sets of alternatives

The [refinement study](phase_refine.py) uses 12 synthetic alignments on
six named tips. Each alphabet gets four lengths of 13, 31, 65 and 129
sites. Letters at tips and the reference are independent uniform draws.
For each alignment we enumerated all 945 rooted binary refinements of a
six-tip star up to exchanges of siblings. We also reversed all sibling
orders. An independent four-state Sankoff calculation checked all 22,680
quotes. It verified the initial price and existence of a path with the
reported prices under at most two nearest-neighbor interchanges (NNIs).
It checked the lower and upper tied alternatives for reachability too.
This path check does not imply the producer would admit that exact path.

For each of the 11,340 original orders, we compared the forecast to the
best price attainable by any path of at most two NNIs. Each topology has
eight neighbors. To isolate the cost of restrictions, take successive
minima over the nested choices below. Every stage allows stopping.

| Additional choices relative to the preceding stage | Points gained across all original orders |
|---|---:|
| Native forecast, deeper fallback enabled, relative to no moves | 32,404 |
| Choose the best terminal among tied best first moves | 678 |
| Include every strictly improving path | 27,474 |
| Also allow a neutral first move | 1,247 |
| Also allow a worsening first move | 370 |

The [per-alignment results](../../../ogi-phylo-results/atg-directed.LnrCh2No/refine/stars.tsv)
show that the native forecast retained 52.1% of available savings on
these arbitrary starts. Its terminal price matched the two-step optimum
on 2,597 of 11,340 starts. On 761 starts, tied first moves led to
different second prices. Mirroring every node changed 87 forecasts.
The largest remaining opportunity here is to test additional profitable
exchanges. This experiment measures the limits of the modeled menu, and
its random trees have yet to undergo the ordinary pure refinement steps.

**Cache comparison.** Every thirtieth tree in enumeration order gave 32
different trees per alignment. We compared them in one shared batch
per alignment and in separate processes with identical options. All
384 answers matched. Per-tree metered work summed to 168,211 cold
and 140,479 shared, down 16.5%. Including initialization and parsing
changed the totals to 852,019 and 177,124, down 79.2%. These counters
exclude process startup time.

## Resolving the two held ternaries

The [frozen forecast panel](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/freeze.json)
kept its original fallback for unresolved trees. We separately examined
the two distinct words still containing a ternary after job four. For
each, the [diagnostic](../../../ogi-phylo-results/atg-directed.LnrCh2No/refine/unresolved.tsv)
priced all three binary shapes and both child orders at each of the two
new binary nodes. All twelve resolutions preserved the original price.
The four child orders within a shape gave the same predictions here.

| Founder, word | Actual exposures | Job four | Job six by shape | Job eight by shape | Observed jobs six and eight |
|---|---:|---:|---|---|---|
| 016, 36 | 2 | 231 | 229, 227, 227 | 228, 223, 225 | 225, 223 |
| 039, 313 | 7 | 285 | 283, 283, 283 | 283, 283, 283 | 283, 283 |

Taking the smallest predicted terminal price across shapes reproduces all
nine [observed terminal prices](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/grade/audit.tsv).
The intermediate price of 225 on 016 is still missing. On 039, choosing
a different tied first move yielded a minimum forecast of 277 among the
three shapes. Those choices were explored after the primary forecast
lock. Nine exposures are only two distinct inputs.

## Why one exchange needed five arms

The [retrospective exchange check](phase_carrier.py) read the actual
job-four and job-six witnesses for the 0-packed branch. On 016 the
producer removed the edge leading to a ternary node under a binary
parent. Releasing it gives four downward subtrees plus the exterior.
All four children can regroup in the same step. A binary exchange that
preserves the first resolution misses that move.

We enumerated the local resolutions after releasing each edge and
independently scored them by Sankoff. The
[observed choice](../../../ogi-phylo-results/atg-directed.LnrCh2No/carrier/offers.tsv)
matches one of 15 resolutions of this five-arm exchange, at debit two.
It costs 225. Another resolution costs 223 immediately.

We restored the same fourth-job snapshot for the control and for
each selected donor. Each run then received two more slices of two jobs
and a fresh proof budget, including 120 million verification units.
The three donor rules select the minimum immediate price among exchanges
whose debit lies in the listed inclusive range. Debit is the price
increase on contracting the edge before resolving the new star.
The [eight runs](../../../ogi-phylo-results/atg-directed.LnrCh2No/carrier/trials.tsv)
all passed independent snapshot and proof replay, including a verified
upper equal to the scored literal. Every intermediate witness also
passed a separate Sankoff check.

| Founder | Allowed debit | On admission | Two more jobs | Four more jobs | Best in original menu |
|---|---|---:|---:|---:|---:|
| 016 | No new donor | 231 | 225 | 223 | 223 |
| 016 | 1–3, 0–3 or 0–10 | 223 | 221 | **220** | 223 |
| 039 | No new donor | 285 | 283 | 283 | 273 |
| 039 | 1–3 | 283 | 283 | 280 | 273 |
| 039 | 0–3 | 281 | 279 | 277 | 273 |
| 039 | 0–10 | 277 | 276 | 274 | 273 |

The three rules selected the same 016 donor. Its final interval is
[97, 220]. On 039 the highest allowed debit produced the best continuation
of this branch, while another action in the original menu still scored
one point better. The 016 result demonstrates a new action outside the
original menu. It uses extra offline enumeration and a donor, on a case
selected after observing a prediction miss. It gives no estimate of the
average gain or end-to-end speed. For a prospective test, enable direct
five-arm pricing when exactly one ternary remains, with separate controls
for resolving the ternary first and for retaining ordinary four-arm
moves. Pay for the added materialization in each arm.

## Reproduction

Run in the checkout with NumPy and the archived inputs. The first
command exercises the public CLI including malformed data, exact work
and memory boundaries, reuse, and independent multistate checks. The
following two regenerate tables and replay the recorded branches.
Omitting `--check` creates fresh artifacts in empty `refine` or `carrier`
output directories.

```sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-directed.LnrCh2No
I="$Q/final/install"
python3 -B tests/topology_certify/forecast_cli.py "$I/bin/larch3"
python3 -B docs/atg/phase_refine.py "$Q" "$I/bin/larch3" --check
python3 -B docs/atg/phase_carrier.py "$Q" "$I" --check
```
