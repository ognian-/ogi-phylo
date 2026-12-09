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

The [score-only certification plan](TOPOLOGY-CERTIFICATION-PLAN.md) describes
the proposed DAG-derived upper bound, connector proofs, and target-directed
shared splits.
