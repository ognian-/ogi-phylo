# Original bounded grammar exactness experiment

This is a finite host prototype with an independent public-API ordinary Native
chart bridge. It is a test, not a production outside solver or a grammar-search
implementation. There is no random topology walk or real-data search.

`model.py` fixes the universe before official execution. A nonterminal's type is
its exact named leaf set. Each rooted tuple is a hard multifurcation; its child
footprints partition that type. Rules form an acyclic dependency graph. A parse
chooses one production at each occurrence, making one whole topology shared by
all sites. The fixed reference UA vertex contributes its ordinary unit edge;
all other internal states are free in `{A,C,G,T}`. Leaf observations never change.

The principal universe has six leaves `a0,a1,a2,x,y,z`. R owns the first three
and has its three binary rootings and its hard star. The four outside topologies
are `((R,x),(y,z))`, `((R,y),(x,z))`, `((R,z),(x,y))`, and `(R,x,y,z)`.
An optional bypass is `((a0,x),(a1,y),(a2,z))`. For **each** of eight fixed
multipattern panels, all 15 nonempty R subsets, all 15 nonempty context subsets,
and both bypass choices are tested: 450 grammar states and all 840 missing
single-production additions. That is 3,600 states and 6,720 additions. Raw panels
contain 4–6 columns and are listed literally by `--declare`; repeated columns
remain repeated in Native input. Their order is reference then the six names.
Every addition must preserve every old parse and add exactly its declared typed
substitutions. Its predicted delta is compared with independent full rescoring.

`oracle.py` scores each concrete complete tree and raw column with four-state
Sankoff, then independently enumerates **every** internal-state assignment and
counts changes on every actual edge, including UA. It has no outside/profile
imports. Reuse is only by identical immutable tree and exact observation input.
Every distinct complete tree/site used by the experiment gets both checks;
the assignment limit is eight free internal vertices (our fixtures are smaller).
The oracle does not compress patterns or apply a boundary mask formula.

`profiles.py` separately enumerates inside state assignments to obtain the
weighted inside baseline B and root-optimum masks M. For a single unit cut it
enumerates outside assignments conditional on attachment-parent state s,
excluding the cut edge and inside tree, retaining UA. For each outside topology
its response is `B + sum_p w_p min_s(D[p,s] + [s not in M[p]])`. H takes the
minimum **after** this sum, preserving exterior topology coherence across sites.
The compact outside representation is checked explicitly: for each coherent
context and pattern, `S_p = argmin_s D[p,s]` and `C = sum_p w_p min_s D[p,s]`.
`CompactOutside` stores this C and S-vector. Its independent query computes
`B + C + sum_p w_p [M_p intersection S_p is empty]`, then minimizes across whole
contexts. A shared optimum state gives penalty zero; otherwise the unit cut edge
permits an outside optimum at penalty one, while integral raw costs rule out a
smaller penalty. All 480 declared main response queries compare compact (C,S),
full-D contraction and independent whole-tree scores. Every one of the 6,720
additions separately compares the compact delta, full-D delta and full rescoring.
The proposed addition has delta `min(0,H_new-current_grammar_score)`, including
possible bypass winners. Strict and neutral additions, strict bypass winners and
bypass ties must each occur, rather than merely being counted. A sampled nonempty subset of outside contexts gives an
upper bound; independently choosing a context per pattern over the *entire
declared available context set* gives a relaxation lower bound. We assert both,
require strict examples, and distinguish this relaxation from the exact coherent
minimum. This bounded calculation does not supply a cheap general lower bound
for unknown contexts. Evaluating all coherent contexts collapses exact bounds.

Fifteen additional positive graphs test the Native hard-star score 2 versus
resolved score 1; a real two-site topology-coherence gap 5 versus the invalid
site-wise score 4; four nine-leaf two-port neutral-complementarity grammars with
scores `[4,4,4,3]`; a sampled-equivalence training tie `[3,3]` split by the heldout
outside topology `[2,3]`; and two equal present response profiles split after a
future descendant production addition (whole scores `[3,3]` become `[3,2]`).
The two-port example has distinct named observations at each physical port;
there is no duplicated physical leaf or fake arbitrary root-state switch.
Sampled equivalence is provisional and never used for pruning.

Eleven host refusals cover repeated/multiple holes, two typed ports, no cut
edge, unresolved or wrong types, overlapping/missing footprints, duplicate named
observations, and cycles. These are rejections, not positive formula checks.
The multiport grammars are valid whole-grammar inputs but outside the single-cut
query scope. Eight Native format/domain refusals cover bad version, trailing
input, invalid DNA, node/column limits, duplicate names, incompatible group
footprints and a cycle. A Native refusal qualifies only with input-error exit
status 1 or 2, or SIGABRT accompanied by the older fixture's explicit
`native_dag_chart:... stage=...` NC_CHECK diagnostic naming exactly
`finalize_graph(g,options(memory),err)` or `validate_semantics(g,options(memory),err)`.
Those two documented assertion aborts intentionally refuse unsupported source
semantics; other NC_CHECK aborts, including allocation/observation failures, fail.
Other signals
(including SIGSEGV) and other exit statuses fail. Stored stderr from both the
positive batch and each refusal is scanned for ASan/LSan/UBSan or `runtime error:`
diagnostics; findings fail even when the positive process returns zero or the
negative process refuses input. Pure host guard checks cover deliberate errors,
semantic abort, unexpected crashes and sanitizer findings. Native inputs and the
mathematical case universe remain fixed.

`native_probe.cpp` is authored independently against the public bridge contract;
it contains no outside formula. A single batch checks all 3,615 positive graphs
against the actual ordinary chart, then eight separate processes check refusals.
The largest main graph has 28 nodes and 63 edges, below bridge caps 32/64;
original columns are capped at 16 and the batch below 20,000. No capped,
incomplete, nonoptimal, mutated-source or unretired-owner result is accepted.
Native pattern counts are recorded within the raw-column domain, not assumed to
have the host prototype's full-column compression convention.

Build the registered `grammar_native_chart_probe_original` target, then run:

```sh
python3 -B tests/grammar_native_exactness_original/run_exactness.py \
  --native-probe /absolute/build/grammar_native_chart_probe_original \
  --evidence-dir /absolute/external/evidence \
  --report /absolute/external/evidence/release-summary.json
```

`--evidence-dir` names a parent; every invocation creates a unique child. Omit it
to use a unique system temporary directory. Inputs, Native stdout/stderr, case
index and machine-readable `summary.json` remain there on success and failure.
`--report` additionally writes the same summary at the given exact path. Source
hashes, actual state/edit counts, profile counts, context-width histogram,
assignment count, distinct compact outside profiles, compact query/delta check
counts, bridge caps, controls and failures appear in the summary.
Failures are preserved before a repair/retry; each retry gets a new directory.
CTest `GrammarNativeExactness_Original` runs serially with a 600-second limit.

`--declare` only prints the preregistered universe. `--self-check` is a pure host
author check of the fixed controls, serialization of all 450 graph shapes, and
one production addition; it does not execute the full official universe or
Native. The author ran that self-check and Python AST parsing only before
source/math review. Official Native and sanitizer execution belongs to root.

These checks establish exactness only for the reported finite universe. Width
and profile counts are measured there; they do not establish manageable general
outside width, profitable edits, startmat improvements, or search scalability.
