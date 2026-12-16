# Moving a window along changed conditional Fitch messages

**A neutral edit can expose a cheaper second edit.** On 64 fresh four-job trees, this happened 38 times beyond the best single five-arm edit. Eight of these successes crossed at least one intervening vertex. A single six-arm scan won on aggregate. The two neighborhoods found different winners. Adding only a neutral tree to the grammar left all 64 terminal witness files unchanged in the separate continuation test.

[Source](../../src/larch3_joint_window.cpp) · [CLI](../../README.public.md) · [Prices and counters](../../../ogi-phylo-results/atg-shift.vh99z6DD/window/prices.tsv) · [Inputs](shift_panel.md) · [Historical controls](shift_ordinary.md) · [Distant SPR](shift_spr.md)

## What the kernel optimizes

Fix one binary completion of the named tree, using stored comb order for fans. The reference is an additional terminal. For each oriented cut store the conditional Fitch sets on its near side and the sum of its internal costs. Two tree passes compute both directions. Each block contains four 64-bit planes of state membership. When two messages join, disjoint sites add a change and take the union. Other sites take the intersection. This prices a shared topology across all sites, including ambiguous observations.

* `window` enumerates connected sets of three internal vertices. Keeping one exterior arm fixed leaves 15 binary reconnections of five arms. `larger` takes four vertices and all 105 reconnections of six arms. A subset chart shares intermediate joins. Every local price includes the other side of the anchor edge.
* `shift` retains the best strict single five-arm edit and tests a second, disjoint window after a first edit tied with the original total. For each directed separator it carries at most two distinct changed profiles with their originating edits. Diversity uses the number of sites with different minimizer sets. The slots favor a large change and separation from the other retained candidate. An unchanged message can be dropped. Its join charge to the fixed other side has stayed the same, so the global tie forces its internal total to be unchanged too.
* To advance one edge, join one changed child with the unmodified sibling. At the next cut the opposite window can use that profile as its exterior. A span of one means adjacent windows, two means one intervening vertex. Replies count oriented evaluations, including repeated topologies. Only a strict final improvement authorizes a shifted donor. `neutral` explicitly requests a single equal-price donor with maximal profile change. It pays for publication and admission, and does not require the chart to select that witness.

For fixed neighborhood size and slot count, the number of joins scales linearly with tree size and each takes one pass over the packed sites. The storage bound has the same dependence. The slot limit is heuristic. The scan omits overlapping pairs, first moves with positive excess, and alternative completions of the starting fans. The six-arm control can cover overlapping changes. Only the winning tree needs full reconstruction. The ordinary physical traceback, basis check, shared chart and independent replay remain in force.

## Standalone prices

| Starts | Count | Initial sum | Five arms | Six arms | Shift | Shift vs six, wins / ties / losses |
|---|---:|---:|---:|---:|---:|---:|
| Historical d1–d10 | 10 | 46,064 | 46,064 | 46,064 | 46,064 | 0 / 10 / 0 |
| Seed 7719314, job four | 64 | 21,012 | 20,332 | 20,055 | 20,232 | 5 / 8 / 51 |
| Same cases after wide admission | 64 | 20,280 | 19,902 | 19,732 | 19,821 | 12 / 10 / 42 |

Before wide, 30, 7 and 1 shifted winners had spans 1, 2 and 3. After wide the counts at spans 1 through 4 were 20, 9, 1 and 1. Standalone charges after wide were 5.75M for five arms, 8.28M for six and 7.01M for shift. Comparing all three on the same starts exposes the differences in coverage. Exact paired budget comparisons below use the paid continuation.

On d1–d10, the corresponding work totals were 34.33M, 94.70M and 65.02M. Shift made 6,870 slot insertions including 605 propagated entries and tested 147,150 replies. No strict move emerged. Explicit neutral pricing and publication used 124.77M. See the [50 historical runs](shift_ordinary.md) for admission, restarting the donor alone and ordinary search, and the [SPR study](shift_spr.md) for a separate offline neighborhood with its own operation counts. The SPR and native work counters use different units.

## What survived eight jobs

Each fresh case above starts from the same post-wide snapshot for all five branches. Four donor policies and an integrated ordinary rerun use seed 788039, unguided search, paths after five other jobs in a generation, four rounds of two jobs, 3M total proof production and 120M verification per attempt. All 256 donors entered the grammar at their quoted cost. No immediate chart recombination lowered that price. Every branch passed independent replay.

| Branch | Admission | Job 2 | Job 4 | Job 6 | Job 8 | Wins / ties / losses vs ordinary at job 8 | Native work, billions | Sum of live lower changes |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Ordinary | 20,280 | 20,119 | 20,025 | 19,904 | 19,803 | — | 2.506 | 0 |
| Five arms | 19,902 | 19,770 | 19,693 | 19,595 | 19,491 | 50 / 7 / 7 | 2.314 | 0 |
| Six arms | 19,732 | 19,616 | 19,548 | 19,441 | 19,353 | 59 / 2 / 3 | 2.385 | −7 |
| Shift | 19,821 | 19,704 | 19,630 | 19,516 | 19,415 | 54 / 3 / 7 | 2.290 | +2 |
| Neutral | 20,280 | 20,119 | 20,025 | 19,904 | 19,803 | 0 / 64 / 0 | 2.342 | +1 |

The [per-founder deltas](../../../ogi-phylo-results/atg-shift.vh99z6DD/survival/deltas.tsv) record reversals at each checkpoint. Of 31 initial shift wins over five arms, 19 remained wins, two tied and ten reversed. Of 12 initial wins over six arms, nine survived, one tied and two reversed. At job eight shift won 17, tied 16 and lost 31 against six arms, trailing by 62. A selector given the lower initial quote would still miss later reversals.

The lower column compares the strongest replayed live evidence on 60 matched founders. Four missing proofs per arm are excluded. Shift improved seven lowers and weakened four. Neutral changed just one, from 186 to 187 on test-041. In all 64 neutral runs the final witness bytes matched ordinary. The new grammar and proof attempts can differ despite that match. Keep the stronger proof receipt separately from the newest witness.

Native work includes restart, construction, profile intake, search, chart, publication, proof production and internal verification. It excludes the common acquisition and wide prefix and external replay. The apparent neutral saving depends on proof cost. Verification alone fell from 1.624B to 1.430B, with about 180M of this difference in test-042, test-044 and test-005. The [same-build ordinary rerun](../../../ogi-phylo-results/atg-shift.vh99z6DD/survival/ordinary.tsv) matched all producer charges, checkpoint scores and final tree bytes of the earlier clock control. Total verification differed by just 208 units across the two installations.

| Per-founder suffix allowance | Ordinary | Five arms | Six arms | Shift | Neutral |
|---|---:|---:|---:|---:|---:|
| 16M | 20,072 | 19,796 | 19,646 | 19,704 | 20,051 |
| 64M | 19,881 | 19,576 | 19,464 | 19,536 | 19,875 |
| 256M | 19,803 | 19,491 | 19,353 | 19,415 | 19,803 |

[Completed checkpoints](../../../ogi-phylo-results/atg-shift.vh99z6DD/survival/limits.tsv) count only stages fully affordable, including the proposal before crediting admission. A case unable to pay keeps the incoming tree. All runs actually executed in full. These retrospective totals depend on checkpoint granularity.

## Immediate paths on historical owners

The integrated installation also ran 30 separate eight-job controls from the ten historical best trees. None changed the witness score. The [immediate 1M](../../../ogi-phylo-results/atg-shift.vh99z6DD/caps/1/outcomes.tsv), [immediate 5M](../../../ogi-phylo-results/atg-shift.vh99z6DD/caps/5/outcomes.tsv) and [ordinary](../../../ogi-phylo-results/atg-shift.vh99z6DD/caps/ordinary/outcomes.tsv) runs completed 73, 76 and 80 of 80 scheduled jobs within their respective producer limits. They charged 5.310B, 5.328B and 5.518B native units. The short proofs were incomplete on d1 and d4 and weaker than the incumbents on the other eight. Local failure to find improvements gives no global optimality certificate.

## Checks

The independent [subset solver](construct_windows.py) matched both single-window policies on counts and prices for all 138 inputs. Reissuing all 552 standalone requests reproduced the donor bytes, skips and counters. The [small-tree tests](../../tests/topology_certify/window.cpp) use independent scoring. The [CLI tests](../../tests/topology_certify/window_cli.py) include a forced shift and fan completion. A [sanitizer run](../../../ogi-phylo-results/atg-shift.vh99z6DD/window/sanitizers.log) also passed.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-shift.vh99z6DD
python -B docs/atg/shift_windows.py "$Q" --check --oracle
python -B docs/atg/shift_survival.py "$Q" --cpus 10,11,13 --check
python -B docs/atg/shift_window_control.py "$Q" --cpus 1,3,5,7 --check
python -B docs/atg/shift_window_grade.py "$Q"
python -B docs/atg/shift_window_limits.py "$Q"
python -B docs/atg/shift_caps.py "$Q" --cpus 7,9,15 --check
~~~
