# Topology bounds in the private Larch3 REPL

`topology_certify` is the primary REPL command for the combined lower-bound
proof. With no plan, it discovers proof candidates from the loaded Source
and writes a version-2 receipt. The [combined REPL implementation plan](TOPOLOGY-BOUND-REPL-PLAN.md)
records the design and migration. `topology_bound` remains available for
existing scripts and receipts.

## Combined score certification

```text
load(source, "/path/to/source.pb");
load(witness, "/path/to/witness.pb");
topology_certify(source, 2000000000, 268435456);
topology_certify(source, witness, 2000000000, 268435456, 10000);
topology_certify(source, witness, 2000000000, 268435456, 10000, "proof.plan");
```

`topology_certify` bounds unit-cost parsimony `TOTAL` over all topologies
on the Source's named observations. It uses every original column, free
internal states and a fixed reference on the unary ancestor. The Source
can be a tree or a DAG. Its completely checked derivations supply upper
bounds and can guide the proof search. An optional literal witness can
come from outside the DAG and must be a whole tree with identical names,
reference and leaf states. The command recomputes its score including the
unary ancestor edge. A complete small Hamming connector solve can also
establish attainment. The command is read-only and writes its receipt to
the normal REPL result stream.

The combined proof searches disjoint partitions of the original columns,
checks projected block floors, and prices full incidence ranks and
connector obligations. The surplus solve combines these constraints in
one integer model. Weighted proofs combine overlapping terms using an
exact capacity of one per original coordinate and round a checked
rational lower bound upward. A supplied exact dual can close the finite
weighted portfolio, and a checked congruence can exclude an integral
score. Each global contribution competes with the current lower bound.

The cutoff stage starts at the current checked lower bound. It reprices
both cases of candidate splits with original-coordinate floors, selected
weighted terms, and bounded palette and connector checks. A complete
exclusion at cutoff `T` can raise the bound to `T+1`. Every new cutoff
starts with its own split scope. A complete exact-floor connector check can
rule out a projected score by checking the cuts together on a single spanning
tree per case. The score-only refinement stage checks a proved scaffold over
all original columns. For larger scaffolds it shares responses across local
subsets independently of the total number of refinements. A complete chart
can also establish an attainable score without constructing a tree. The
receipt identifies this upper endpoint as `incumbent=refinement` and leaves
the actual UA contribution unavailable.

`WORK`, `BYTES` and optional `MILLIS` accept positive finite integer
expressions. They limit charged operations, peak command-owned storage,
and monotonic proof time respectively. Intake, attainment, proof stages
and receipt preparation share the command allowance. Streaming the
sealed receipt to the caller follows proof execution. Check the header's
endpoint and scope fields before using a result.

The loaded Source supplies the observations used by proof discovery and
receipt replay. The command keeps promising original-column partitions,
deepens their verified block floors, and chooses which weighted constraints
and cutoff cases to check next within the allowance. The qualification calls
use one of these two resource profiles with the dataset loaded as `source`.

```text
topology_certify(source, 12000000000, 1073741824, 40000);
topology_certify(source, 120000000000, 4294967296, 120000);
```

The first profile is for d1–d10 and the second is for Startmat. Smaller
allowances can return an earlier sealed floor. A reported lower and upper
bound can still enclose an open interval after the request finishes.
[Source-only qualification results](../ogi-phylo-results/topology-independent-discovery.1YLaNJsN/REPORT.md)

| Field | Meaning |
|---|---|
| `lower_available`, `upper_available` | Read `lower_bound` and `upper_bound` only when their respective flags are set. A stopped request can have either or both endpoints available. |
| `gap_available`, `ua_available` | Read `gap` or `actual_ua` when the corresponding quantity has been checked. The unary ancestor contribution is included in `TOTAL`. |
| `status`, `globally_optimal` | `optimal` with `globally_optimal=1` certifies equal lower and attained upper bounds. `bounded` has at least one endpoint, `unavailable` has neither, and `invalid` reports a command failure. |
| `stop`, `stage_stop`, `limited_phase` | The request's stop reason and the last limited phase. A stage can hit its work or memory slice and leave later stages able to continue. `completed` describes the bounded work schedule. |
| `lower_phase`, `first_floor_ns`, `intake_peak_bytes` | The phase that established the reported floor, elapsed time to the first sealed floor, and peak owned bytes through that first floor. Each stage row also gives charged work, elapsed time, peak owned bytes, and the strongest floor available at its end. |
| `chart_exact`, `structural_exact`, `weighted_optimal` | Exactness within the Source DAG chart, the frozen integer surplus model, and the finite weighted portfolio respectively. A model allocation represents change counts and an attained tree score comes from a verified witness or complete exact connector solve. |
| `target` and `topology_certify_reprice` rows | The header's available target is `upper_bound-1` for a positive upper bound. Each repricing row gives the cutoff actually tested, its case coverage and its exclusion result. |

### Version-2 proof plans

The optional plan file is whitespace-separated text with blank lines and
`#` comments. Its first directive chooses the version. A version-2 plan
supplies candidate proof coordinates or terms. The command verifies them
against the loaded observations. `discover` also enables automatic
structural and Source-cut discovery and, without explicit weighted
terms, weighted candidate discovery.

```text
topology_certify_plan 2
count_block 2 7 11
count_block 1 19
cutoff_site 23
```

Site coordinates are one-based. Structural block IDs start at zero in
`count_block` order, followed by singleton blocks for unlisted active
coordinates in coordinate order. Named cuts are hex masks with an
`0x` prefix. Bit zero denotes the first terminal in bytewise name order.
The mask names the side away from the unary ancestor and must contain
at least two terminals and omit at least one.

| Directive | Operands and use |
|---|---|
| `count_block` | `WIDTH SITE...` supplies 1–32 disjoint original coordinates. |
| `floor` | `BLOCK MINIMUM` requests a block-floor check. |
| `rank` | `LEFT RIGHT RANK` requests a positive incidence rank on two blocks with `LEFT < RIGHT`. |
| `clause` | `RULE LEFT LEFT_DEBIT RIGHT RIGHT_DEBIT LEFT_CUT RIGHT_CUT` supplies two different blocks and positive debits. `opposite` and `crossing` require both named cuts. `repeat` and `network` use `- -`. `bridge` accepts both cuts or `- -`. |
| `cutoff_site`, `cutoff_split` | An original binary site or a named hex cut to test during repricing. |
| `weight_group` | `WIDTH SITE...` proposes 2–32 increasing original coordinates. |
| `weight_markers` | `ANCHOR WIDTH SITE...` proposes 1–32 increasing original binary coordinates outside the specified structural block. A marker term supports at most three distinct named cuts. |

Explicit weighted terms provide finer control. The term's zero-based row
ID is its order among the `weight_term` directives. Use increasing
member IDs wherever a term accepts a list.

```text
weight_term block BLOCK FLOOR
weight_term rank LEFT RIGHT RANK LEFT_FLOOR RIGHT_FLOOR
weight_term clause LEFT LEFT_FLOOR LEFT_DEBIT RIGHT RIGHT_FLOOR RIGHT_DEBIT
weight_term projection FLOOR WIDTH SITE...
weight_term markers ANCHOR ANCHOR_FLOOR FLOOR WIDTH SITE...
weight_term triangle SITE1 SITE2 SITE3
weight_term component EXCESS COUNT BLOCK...
weight_pick SLATE ROW NUMERATOR DENOMINATOR
weight_dual SITE NUMERATOR DENOMINATOR
weight_parity MODULUS ROW MULTIPLIER
```

Explicit terms define the weighted portfolio. Without `weight_pick`, the
command chooses an allocation from the checked terms. Supplied picks
use positive rational weights, slate IDs starting at zero with no gaps,
and increasing row IDs within each slate. Dual prices use positive
rationals in increasing site order. Congruence rows use one modulus of
at least two, increasing row IDs and nonzero signed multipliers. Both
dual and congruence directives require supplied picks. The exact checker
reports an arithmetic error if the reduced ratios exceed its 64-bit
numerator or denominator representation.

### Version-1 proof plans

A plan headed `topology_certify_plan 1` selects the legacy certification
path and receipt format. `complement` can span multiple directive lines.
The retained projection uses the other original coordinates. `block` and
`split` apply to the complementary domain when supplied and the full
original domain otherwise. Each `block` uses two to four disjoint original
columns. Each split request is checked under its target against the
preceding rounds. Sites and rounds are one-based.

```text
topology_certify_plan 1
complement 7 11 19 23
block 3 7 11 19
split 1 23
```

A version-1 plan containing only `count_block` directives uses the
supplied disjoint partition after intake and attainment. Each block has
two to 32 original coordinates. Unlisted coordinates receive their
individual floors.

```text
topology_certify_plan 1
count_block 5 3 7 11 19 23
count_block 3 4 8 12
```

## Replay a certification receipt

Save the result rows from `topology_certify` through
`topology_certify_end`. They pin the observation and reference hashes, the
Source selection and any checked literal witness, the optional plan, and
the charged checkpoints. The verifier dispatches version-1 and version-2
receipts. Pass the original Source and its text identifier, and pass the
original witness and plan when applicable.

```sh
python3 -B tests/topology_certify/replay.py certificate.stdout /path/to/source.pb \
  --source-name source --witness /path/to/witness.pb --plan proof.plan
```

For machine sessions, concatenate a request's data frames to recover its
normal result rows and retain the complete receipt through the end row.
[Machine-session protocol](MACHINE-SESSION.md)

The checker prints `VERIFIED` with checked endpoints and exits 0 on
success. `INVALID` exits 2 for a malformed or contradicted receipt.
`UNRESOLVED` exits 3 with independently checked endpoints when the
verifier lacks allowance or evidence for a remaining claim. Its
`--work` is separate from the REPL work budget. [Replay checker](tests/topology_certify/replay.py)

## Legacy quick bound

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
