# Topology bounds in the private Larch3 REPL

```text
load(source, "/path/to/source.pb");
load(witness, "/path/to/witness.pb");
topology_bound(source, 100000000, 67108864);
topology_bound(source, witness, 100000000, 67108864);
```

`topology_bound` bounds the unit-cost parsimony `TOTAL` over every topology
on the Source's named observations. It uses every original column, free
internal states, and a fixed reference on the unary ancestor. The Source
can be a tree or a DAG. An optional witness can come from outside the DAG.
It must be one whole tree with identical names, reference and leaf states.
The command recomputes its score from the states on each edge, including
the unary ancestor edge.

`WORK` bounds charged operations and `BYTES` bounds peak command-owned
storage. Both accept positive finite integer expressions. Load the inputs
before running the command. The loaded objects have their own workspace
allowances. The command leaves the loaded objects available for reuse.

The lower bound starts with the obligatory distinct-state floor. Disjoint
incompatible column pairs and weighted cover on the grouped conflict graph
can strengthen it. The command uses the larger of those two conflict
debits. The typed floor and pair engine also accepts ambiguous leaf masks,
taking only singleton observations as obligatory. The native graph adapter
currently requires concrete alleles and one unique name per terminal.

Read `lower_available` and `upper_available` before using their values.
`globally_optimal=1` means the lower bound met the verified witness. A
`work_limit` or `memory_limit` stop can return a certified floor with an
open gap. `cover_complete` describes the cover solve. Check
`conflicts_complete` for the scope of its graph. An interrupted search can
still strengthen the floor using its bound on all unfinished branches.

Keep the `topology_bound` header and its `topology_bound_pair` and
`topology_bound_group` rows as the receipt. Site coordinates are one-based.
The header identifies the observation and reference hashes, score model,
proof version, measured scope, allowances and stop. For a deterministic
replay, reload the same pinned inputs and rerun with the recorded allowances
and proof version. Pair evidence can also be independently checked by
forming the bipartite graph of observed state intersections, checking
for a cycle in each pair, and checking that no column appears twice.

Proof version 1 hashes the domain `larch3-topology-bound:v1` with a trailing
NUL, then the length-prefixed reference ID and exact reference bytes. The
observation hash extends that prefix with the leaf count and rows ordered
by name bytes. Each row has a length-prefixed name, a count of nonreference
observations and its coordinate-ordered entries. Each entry has a one-based
coordinate and one byte for the state, with A, C, G and T encoded as 0–3.
Lengths, counts and coordinates use little-endian 64-bit integers. Weighted
cover version 1 orders groups by descending weight, then by their smallest
original coordinate. It uses witnessed conflict edges for a capacity bound
and weighted coloring to bound unexplored compatibility cliques.

## Score-only global certification

```text
topology_certify(source, 2000000000, 268435456);
topology_certify(source, witness, 2000000000, 268435456, 10000);
topology_certify(source, witness, 2000000000, 268435456, "proof.plan");
```

The private `topology_certify` query keeps the same original observation
and scoring contract. It can obtain a checked upper bound by verifying
one complete derivation of the loaded Source, even when the Source chart
is interrupted. A literal `witness` can supply another upper bound. With
a checked witness on a large Source, the command spends the remaining
allowance on the global proof. An exact small Hamming connector solve can
establish attainment directly.
The command saves compact proof records and publishes no tree object or
file. The [certification plan](TOPOLOGY-CERTIFICATION-PLAN.md) gives the
proof scope and acceptance controls.

The proof combines full-basis connector and column floors, tries a bounded
portfolio of disjoint column projections, and checks whether the current
target forces shared splits. Every reported bound covers all topologies
on the original observations. Source derivations provide feasible scores.
The Source can include candidate connector alternatives from upstream.

Automatic certification also searches for disjoint blocks of original
coordinates. It counts distinct projected observations and the unseen
vertices needed to connect their one-step components. It charges an extra
change for disjoint pairs of blocks whose required splits are incompatible.
Exact conditional connector charts can add a change when all minimum
contact covers fail to connect. A checked Source derivation or literal
witness orders the conditional work by block score headroom.

`WORK` and `BYTES` bound charged operations and peak owned storage. The
optional `MILLIS` sets a monotonic deadline. The chart and proof phases
share the allowance. `stop` describes the request's outcome, and
`stage_stop` and `limited_phase` identify the last limited phase even
when other phases continued. A bounded result can have one or both
endpoints available. A closed result reports `status=optimal` and
`globally_optimal=1`. Read `ua_available` before using `actual_ua`.

The optional plan file specifies proof proposals in whitespace-separated
text. Blank lines and `#` comments are allowed. Each coordinate and round
is one-based. `complement` can span multiple directive lines. The retained
projection uses the other original coordinates. Blocks and split proposals
apply to this complementary domain or to the full input when no complement
was supplied. Each block contains two to four original columns and blocks
must be disjoint.
Every split request is checked against the preceding rounds under the
current target. Use `count_block` for the whole-input disjoint partition
proof with two to 32 original coordinates per block. Unlisted coordinates
receive their individual floors. A plan containing only `count_block`
directives runs the supplied disjoint partition after intake and attainment.
Combining directives also runs the other requested proofs, and the final
bracket uses the strongest independently certified floor.

```text
topology_certify_plan 1
complement 7 11 19 23
block 3 7 11 19
split 1 23
```

```text
topology_certify_plan 1
count_block 5 3 7 11 19 23
count_block 3 4 8 12
```

Keep the machine rows from `topology_certify` through
`topology_certify_end`. They pin the observation and reference hashes, the
Source selection and any checked literal witness, the optional plan, and
the charged checkpoints. Pair, connector, block, split, and branch rows
carry the original proof domains. The independent replay checker takes the
saved receipt and its pinned native Source. Supply the literal witness and
plan with `--witness` and `--plan` when applicable. It reports an unresolved
replay if its own allowance is too small to verify the claimed bound.
[Replay checker](tests/topology_certify/replay.py)
