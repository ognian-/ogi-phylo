# Independent Original construction test

`test_rs_local_construction_original.cpp` is a standalone native C++ public-API
test. `original_tree_oracle.hpp` owns the independently authored ORIGINAL trees,
the expected carve, the declared normalization model and an exhaustive
free-state oracle. Neither author read Production implementation files, private
Source packets, raw logs or executables. No native compilation or execution was
performed by the Original authors. Root owns separate review and all builds,
runs, sanitizer checks and commits. No repository test or CMake file was edited.

The frozen entry inputs are recorded in `entry-public-inputs.json`. Root's
subsequent public-dependency authorization and public semantic clarifications
are recorded in `public-dependency-extension.json`.

The Original oracle expands every full condensed name into an independent
terminal. It enumerates ORIGINAL clades, excludes the full universe and UA,
selects those without an eligible ancestor, keeps the highest equal-member
unary, and sorts by cardinality then lexical complete-name sets. It never uses
carrier IDs, normalized forms or a production extractor to compute selection.
All inclusive bands from `[2,2]` through `[N+1,N+1]` are checked on each authored
fixture/policy. This includes genuine multifurcations with no eligible original
clade even though a later comb introduces eligible-looking auxiliary clades.

For every successful construction the test checks original node indices and
external labels, exact parent/child/name order, exact reachable normalized
clade bindings, selected mandatory parts/primary and the exact frozen-member
complement. The opaque `first_rank` field is not interpreted beyond the public
contract. Lexical and input-order normalization are checked against independently
authored rooted-clade topologies. Naturally binary original trees are valid
controls. Explicit-binary checkpoint intake is outside this test's scope.

The scientific oracle enumerates every assignment of all free internal states
on the expected tiny binary tree. Each isolated terminal chooses any state in
its ORIGINAL raw mask. Whole closure includes the fixed reference UA. UA is the
documented root-argmin diagnostic, separately derived from unconstrained inside
assignments; it is not chosen to minimize UA among tied whole-tree scores.
The test compares TOTAL and UA, byte-exact full names and reference identity
(including an embedded NUL), every raw mask, and independently grouped complete
pattern/reference tuples and their weights. No production scoring recurrence
is reused by the oracle.

Liveness controls initialize a carrier-only conditional domain from selected
parts, retrieve their complete exact members, substitute unchanged part choices,
and compare the full resulting rooted topology, observations and oracle score.
Graph and source-provider retirement precede reinspection and scoring. Owning
`share_from` aliases and a conditional domain then survive construction-wrapper
retirement; joined output survives domain reset. The construction output budget
outlives every alias/domain as the public contract requires.

Resource controls check WORK 0, one below independently observed complete WORK,
and exact complete WORK; output memory 0, a cap too small for one original-node
record, and a sufficient observed peak; zero class admission and a pre-requested
cancellation token. No minimum possible memory threshold is inferred from the
observed successful peak.
Failures expose no carrier, plan, original or frozen views, and all staged
allocation charges retire at owner destruction. These are distinct operation
controls in one test process, not repeated qualification runs. A separate
FASTA/Newick public-loader control supplies an unresolved original and verifies
successful no-port construction with owned carrier after graph retirement.

Root should compile this translation unit with C++20 or the project's established
newer standard, the frozen public SDK include directory, Libogi's public
`common/include`, this directory and the reviewed Release library linkage.
The same standalone source can be qualified against Root's ASan/UBSan libraries.
There is one executable and no arguments or external datasets. Success prints
one `PASS Original construction` row with actual check, construction and
exhaustive-state-assignment counts. No runtime PASS is claimed in this packet.
