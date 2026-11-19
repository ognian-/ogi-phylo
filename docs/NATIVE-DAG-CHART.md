# Native DAG free-label chart

`chart_free(OUT, INPUT)` runs a synchronous coherent chart over an ordinary
native DAG in the existing Larch3 workspace. It uses the original native
child-clade groups: each reached group selects one source-qualified alternative,
and groups combine as a product. Original internal genomes identify grammar
nodes; the objective freely reassigns internal characters. Unary and N-ary
topology remain literal. No binary refinement or per-site topology mosaic is
introduced.

The first native implementation accepts concrete A/C/G/T reference and leaf
observations, unique singly named uncondensed leaves, and an ordinary reference
UA with one child group. Unsupported representations return an explicit
unsupported result before publishing. Nonreference UA, ambiguity and condensed
sample expansion require a separate extension of this contract.

```larch3
load(grammar, "merged.pb");
chart_free(winner, grammar);
stats(winner);
save(winner, "winner.pb");
drop(grammar);
validate(winner);
```

The command works in ordinary scripts, submissions and framed machine sessions.
It uses the same authored syntax and semantic grammar in each path. Machine
transport is documented in [MACHINE-SESSION.md](../MACHINE-SESSION.md).

A reported chart value and a checked whole-tree witness are separate results.
Only a published witness is a whole-tree upper bound. An exact chart value
certifies this DAG's family optimum, without claiming an unrestricted optimum.
An incomplete chart with a verified witness reports an upper bound without
claiming closure; incomplete work without a witness publishes no tree.

Witness construction first emits one attaining original-CG parse. The existing
native sampler independently verifies source embedding, selected child groups,
payload and original genomes. Fresh `tree_fitch` then reassigns that topology
against its preserved original observations and actual UA boundary, and its
independent verifier checks the resulting TOTAL including UA and actual UA
contribution. The final tree owns its reference, observations, topology and
labels, and remains usable after the input is dropped.

The public workspace entry point is `workspace::chart_free`; its copied report
retains native chart work, output and verification observations on return.
Workspace reservation includes the transient chart, original-CG witness,
verification scratch and final output limits. Actual allocated peaks are
reported separately. Cancellation is cooperative at the kernel's documented
work boundaries and between workspace phases; publication has a final stop gate.

Finite chart state, combination, work, memory and output limits are captured
when the workspace is created. Output cap zero requests a score-only query.
Output failure can leave a valid exact chart value available while publishing
no owner. A failed command stops its submission's suffix; any earlier committed
commands remain committed. No partial output is published on an invalid input,
unsupported input, allocation failure, cancellation or verification failure.

The six numeric core bounds must be positive and finite; zero is invalid.
`--chart-outputs 0` remains a supported score-only request. The CLI captures
these limits; values are used literally:

| Option | Default | Scope |
| --- | ---: | --- |
| `--chart-work` | 100000000 | Cumulative chart preparation, search and materialization work |
| `--chart-combinations` | 100000 | Coherent child-state combinations |
| `--chart-states` | 100000 | Retained chart states |
| `--chart-patterns` | 100000 | Reference-aware observation patterns |
| `--chart-max-nodes` | 1000000 | Source nodes |
| `--chart-max-edges` | 4000000 | Source edges |
| `--chart-outputs` | 1 | Zero for score-only, one for a checked winner |

The existing `--controller-bytes`, `--score-bytes`, `--working-bytes` and
`--output-bytes` bound chart ownership, transient scratch, the one original-CG
parse and final output respectively. Their conservative simultaneous reservation
must fit `--aggregate-bytes`; it is separate from actual allocated peaks.
Score-only queries reserve the controller and scratch limits. The existing
`--tile-sites`, `--max-active-sites`, `--max-node-site-work`, genome access and
emission policies control the fresh Fitch phases. Source and output graph bounds
also obey the workspace's ordinary node and edge limits.

For example, an explicit larger chart query can use:

```sh
larch3 --script query.larch --chart-work 600000000000 \
  --chart-combinations 1000000 --chart-states 1000000 \
  --chart-patterns 1000000
```

The tagged response contains `outcome`, `stop`, `accepted`, `exact`,
`materialization_stop`, `score_available`, `chart_score`, `native_witness_available`, `published` and
`whole_total_available`. `total` and `actual_ua` describe the independently
verified whole output only when `whole_total_available=1`.
`chart_closure_gap` is a numerical chart diagnostic; it is not actual UA and
supplies no whole-tree witness authority. An output cap or emission
failure can therefore leave `exact=1` and `published=0`.
An independent semantic or whole-score contradiction instead reports
`outcome=invalid`, `score_available=0` and `exact=0`; the literal native chart
fields remain diagnostic observations.
