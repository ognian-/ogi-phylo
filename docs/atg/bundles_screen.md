# Connectivity pricing before exact network probes

The widening path accepts
`--connectors --networks WIDTH LIMIT WORK --screen-networks CHECKS`.
The two limits are independent positive integers up to one million.
`CHECKS` counts supports inspected across all batches. `LIMIT` counts
metered packed decisions launched. Scheduling stops at either limit.
Screening is optional and has no proof authority.

The [native scheduler](../../src/topology_certify_tighten.cpp) orders
eligible projections by minimum slack on current surviving assignments,
then ordinal. With no surviving vector it retains ordinal order. The
screen examines that prefix and passes only nominated supports to the
ordinary packed verifier. Each probe retains the per-probe work limit.
Global work, time, cancellation and memory stops apply throughout.
Only completed exact exclusions advance a P7 recipe. The standard BANK1
reader repeats the exclusions from source observations.

## Two useful tests

Contract each connected component of the observed unit Hamming graph.
With `n` distinct observed words and checked floor `L`, attaining that
floor requires at most `k = L - (n - 1)` unseen words. The screen
reprojects only the ordered candidates. Up to 128 distinct words use
a dense packed distance census. Larger cases use the existing unit
neighbor census.

**Four components with a separated pair.** If the minimum Hamming
distance between some two components exceeds `k + 1`, no path between
them can have only hidden internal vertices. An observed component must
be internal on their path in the contracted tree. Cutting at an internal
observed component decomposes the four-terminal tree into a pair and
a triple that share the component and use disjoint hidden words. Try
each pendant terminal. The pair pays its minimum distance to any other
component minus one. The triple can branch at an observed component,
possibly using different attachment words, or at a hidden median.
The first price is the sum of two component distances minus two. The
second minimizes the three-word median sum minus two over actual
attachment triples. A nonconstant DNA coordinate contributes one to
that sum, plus one if all three states differ. If even the cheapest
decomposition exceeds the budget, nominate the support. This shortcut
uses at most 128 words. It also works when the metric already charges
more than a minimum contact cover.

**Pairwise compatible contacts.** As in the
[earlier experiment](foundry_parity.md#connectivity-and-paid-pair-continuations),
generate both midpoints of each distance-two pair between components.
Merge masks by actual hidden word. A residual subset DP gives the
minimum number `C(S)` of these masks or permissive singleton contacts
needed to cover `S`. When `C(full) = k`, every unseen word must touch
an observed component. Two candidate masks A and B can co-occur only
if `2 + C(full minus (A union B)) = k`. Apply this condition before
joining any components. Two concrete contacts can share a component
or be one step apart. A singleton and a concrete contact need
terminal-to-contact distance at most two. Two singleton contacts
need terminal distance at most three. For k at least two, a connected
solution leaves no isolated contact. Join components only through
admissible pairs, then nominate a disconnected union. The union can
still mix mutually impossible completions, so this filter can miss
useful supports.

The screen skips more than eight components (the packed decision
chart's hard cap), more than 256 distinct midpoint words and unresolved
cover budgets. One hidden word needs no connectivity test.
`network_screened` counts the examined prefix, `network_screen_tight`
the zero-slack subset and `network_screen_skipped` the domain and
cover-budget skips. `network_nominated` counts exact referrals.
`network_screen_work` and `network_probe_work` are already included
in `network_work`. The latter also covers the point scan, ordering
and any inherited cut repricing.

The [CLI tests](../../tests/topology_certify/networks_cli.py) include
an even-parity example where two co-occurring contacts lack any link,
an attainable pair of overlapping contacts, and a four-component case
with cover three, metric four and exact minimum five hidden words.
Exhausting a probe after nomination alone grants no increase.

## d10 development measurement

Inputs are the [foundry probe bank](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/release/probe)
and its source and seed receipt, plus the later
[join 623 challenge](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/parity/join-623.point).
Each batch reconstructs all 73,235 rows, freezes the surviving challenge
and gives each exact probe up to two million work units. One pivot
isolates row generation. All runs retain the seed floor 604, well below
the strongest known proof. No stronger global receipt comes from this
experiment.

| Schedule | Exact probes | Rows raised | Extra levels | Network work | All work | CPU seconds |
|---|---:|---:|---:|---:|---:|---:|
| Direct prefix | 1,200 | 0 | 0 | 1,229,805,271 | 11,170,946,554 | 85.14 |
| Direct prefix | 1,600 | 0 | 0 | 1,685,267,878 | 11,626,409,161 | 199.36 |
| Direct full | 11,866 | 610 | 614 | 11,296,208,681 | 21,237,349,964 | 270.07 |
| Compatible contacts only | 443 | 337 | 341 | 834,950,030 | 10,776,091,313 | 115.12 |
| Contacts and four-component separator | 704 | 598 | 602 | 1,354,969,988 | 11,296,111,271 | 88.64 |

The final screen retained 98.03% of the full scan's strengthened row
ordinals using 5.93% of its probes, with an 8.34-fold reduction in
network work and a 1.88-fold reduction in total work. The exact menu
is bounded. Direct full hit 2,675 local work stops and 2,265 structural
caps. The final screen hit 405 and seven, respectively. Completed
lower levels can survive a later stop. Screen work alone was
217,426,390. Common import costs dominate in the shorter runs. CPU
times are single measurements with concurrent jobs on the machine,
so use charged work for comparisons. The full control and earlier
contact-only pilot used previous builds on the same input. The direct
schedule is unchanged. The separator was designed after observing
missed width-23 supports on this bank. Its recall is a development
result that needs a fresh panel.

With discovery disabled, a fresh process reconstructed all 598 P7
upgrades from their recipes and source and wrote the identical bank.
Its SHA256 is `3acde843c0852aa16c80560338e15099a178b5e880b1ca2c1b69ec095216108b`.
This separate check took 10,243,969,085 charged units and 85.70 CPU
seconds. It is excluded from all generation times above.

**Pricing limits.** None of the 610 upgrades was initially tight at
the join challenge, among 2,339 tight eligible rows. Only two newly
touch the challenge. None exclude it. On the changed rows both the
earlier native 623 and the later bundles challenge 623 remain feasible.
The saved join LP vector (621.726226) passes within numerical tolerance
and the f2 vector (622.403551) has at least 0.261173 slack. Exact
network scheduling is effective at finding local increments here.
To attack the remaining gap, prioritize new supports or combinations
that cut into these feasible vectors. A sum of local increments cannot
be claimed against the global tree score.

### Reproduce

The [archive](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/screen)
has the full control under `probe/all`, the contact-only test under
`final/screen` and the final runs under `median`, plus `upper/prefix`
for the higher direct work bracket. Each command records
SHA256 pins for the binary and all inputs. Replaying a bank omits
network discovery entirely. The script requires byte-identical bank
output after the loader verifies every P7 recipe. The price audit
compares changed unit rows by full ordinal, requires identical levels
for each retained direct upgrade, and evaluates the three integer
vectors exactly. LP diagnostics use a tolerance of 1e-7.

~~~sh
R=$(realpath ../ogi-phylo-results)
F=$R/atg-foundry.uqqJNBeF
B=$R/atg-bundles.I7Sm4FPE
L=$B/screen/median/larch3
W=$(mktemp -d)
python -B tests/topology_certify/networks_cli.py "$L"
python -B docs/atg/bundles_screen.py "$L" "$F" "$W" prefix all screen replay --prefix 1200
python -B docs/atg/bundles_screen.py "$L" "$F" "$W/upper" prefix --prefix 1600
python -B docs/atg/bundles_screen_price.py "$F" "$B/connect" "$W/all" "$W/screen"
~~~
