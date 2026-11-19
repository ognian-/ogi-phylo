# D1: tension-guided independent context restarts

## Objective and status

Implement the user's clarified plateau-break protocol independently, connect it
to the native DAG chart, and seek a freshly verified d1 witness with TOTAL at
most **11,870**, including the ordinary reference/UA attachment. The current
checked baseline is **11,875 / actual UA 0**. Implementation success and
reproduction of the numerical target are separate results; neither is assumed.

This plan implements the enrichment line in
[SPR-CHART-DIRECTION.md](SPR-CHART-DIRECTION.md). It does not restore the retired
RS controller architecture or claim full non-ML parity. The user supplied
behavioral specifications, not implementation source. Use existing Larch3/libogi
mechanisms where their representation and ownership contracts fit. No external
successful-tree artifacts or reference source are required by this plan.

The reported external experiment used 243 leaves; our independently checked d1
has 244. Preserve our original observations and record this comparison limit.
Do not remove a taxon, alter a reference or change the score convention to match
a number. Record exact inputs and generated witnesses in the external results
directory. Target clades are identified by leaf sets, not unstable integer IDs.

## What differs from the preceding experiment

The previous native jobs already used exact whole-tree Fitch scoring and allowed
exterior character states to reoptimize. Their four regional runs started from
one incumbent, used only nonworsening trajectories, and selected disjoint clades
by inside-gap density. They tested 5-, 7- and 162-leaf carriers, added one grammar
node/four edges after union, and retained 11,875. They did not test the protocol's
independent high-score starting trees or its telescoping tension ranking.

The supplied successful contexts had 52, 61, 66 and 70 taxa. They used the
incremental engine below, which itself excludes root-edge regrafting. Thus the
small/full engine's additional root slot is a coverage requirement, not an
established explanation of those four improvements.

## Exact quantities and invariants

Keep the original complete alignment, named leaf states, reference identity and
UA convention. Pattern compression retains exact weights and constant-site
contributions. Actual UA is reported separately; only whole TOTAL controls
strict improvement. Every published whole witness is reassigned and verified
independently of the local search's incremental score.

All lower bounds here apply to the **current grammar span**. No bound becomes an
unrestricted tree-space bound. A completed exact chart with optimum B and a
checked attaining witness certifies that span. An optional complete improvement
probe at B-1, with strict `lb > UB` pruning and no truncation, is an equivalent
negative certificate. An existing complete exact solve is sufficient initially;
adding a cutoff API is not a prerequisite for context search.

A no-gain sampled search is a bounded outcome, not an exhaustive neighborhood
or a proof that no useful enrichment exists. A union may enlarge the span and
invalidate all prior steering/bound metadata. A zero round is a stated policy
stop; it is not global optimality. Overlapping targets are allowed in independent
jobs; their gains are never summed without joint whole verification.

## Delivery 1: native witness-clamping tension

Bind an immutable native grammar, original observations, one checked whole
witness and its explicit witness-runtime to grammar-SOURCE embedding. Do not
infer that embedding from payload IDs. Preserve literal unary/n-ary grammar
semantics and child-group correlation.

Let F_0 be the current grammar and L_0 its per-pattern independent inside
relaxation, including all weights, invariant contributions and UA exactly once.
Visit the witness's production choices in a declared stable preorder. F_i clamps
the first i choices to the witness productions; L_i is the same relaxed root
objective after that clamp and affected ancestor propagation. Define

```
tau_i = L_i - L_(i-1)
tau_i >= 0
sum_i tau_i = U - L_0
L_final = U
```

Clamps are a private calculation, not persistent restrictions of the input
grammar. A complete first implementation may use exact four-state per-pattern
DP before adding representation compression. Existing mask-profile/aggregate
frontiers do not supply missing per-pattern costs by implication.

Expose copied carrier rows with witness/SOURCE identity, taxon count, tau and
complete/current scope. Retain the original L_0 and final equality checks.
Rank bounded eligible proper clades by tau with deterministic ties; keep
overlapping/nested carriers as separate candidates. Do not divide the initial
reproduction ranking by subtree-size squared or greedily exclude overlaps.
Apply explicit work, byte, row and output caps; partial decompositions carry no
telescoping certificate. Keep allocation failures and cancellation truthful.

## Delivery 2: exact fixed-exterior search with independent starts

Prepare one context for one selected leaf set in one fixed witness exterior.
Internal/exterior ancestral labels remain free. For unit unordered parsimony,
the incoming outside response is

```
O_p(s) = m_out,p + [s not in S_out,p]
Q(T) = constant/inactive baseline + weighted active-pattern context scores
```

Count the attachment edge exactly once. The exterior attachment location stays
fixed; whole-family placement is not a context move. A new local root still
attaches there. Root character freedom is distinct from placement freedom.
Use the existing exact four-state context machinery or the exact whole-tree
index as a qualification/control route. Avoid a new context framework. If an
old binary-fold adapter refines a hard polytomy, declare and verify that family
change; it cannot silently masquerade as the unchanged identity topology.

Start 0 is the actual witness subtree. Additional starts are independent random
binary trees on exactly its leaves: shuffled assignment and random pair
coalescence. Only real user constraints are protected; do not freeze every
incumbent internal clade. Retain explicit seeds and actual distinct topology
counts; seed labels alone are not diversity. Independent starts may score
hundreds worse than the incumbent. Each descends against **its own current
score**, with the global best witness kept separately. Do not gate intermediate
restart moves against the global 11,875 bound.

The initial protocol policies are:

| Context | Starts | Descent |
|---|---:|---|
| At most 50 leaves | 8 total, including identity | At most 20 complete rSPR sweeps per start; global best-of-sweep; strict gain only |
| More than 50 leaves | 5 total, including identity | At most 12 phases per start: NNI first improvement to quiescence, then up to 40 sampled legal destinations per source with first-improving SPR |

The full rSPR neighborhood includes the virtual edge above the post-detach
local root. Grafting there creates a new root and preserves the same exterior
attachment. The incremental engine excludes that root destination, matching
the supplied winning-context policy. Neither engine accepts neutral descent
moves. NNI is subsumed by full rSPR slots but remains a cheap incremental phase.
Explicitly define source order, random sampling, ties, legal-pair exclusions,
phase limits and complete-versus-sampled no-gain outcomes in the API/documents.

Full-engine memoization is an optional bounded optimization, not a visited-state
exclusion rule. Cache complete exact objective values within one fixed context;
a hit remains a legal candidate. Collision-check canonical topology keys.
Eviction/refusal causes rescoring or a truthful resource stop, never silently
removes a legal improving move. No cache is reused across changed contexts.

Search in mutable local/WORK structures with reused scoring state. Never emit a
whole tree per candidate. Retain a bounded number of useful structural arrivals
and final endpoints; materialize complete whole outputs only at publication.
Track preparation, local scoring, whole verification, copy costs and peak bytes.

## Delivery 3: usable integration and proportionate verification

Provide a small native interface and a thin supported caller over the same
engine, suitable for the interpreter/machine-session direction. The caller must
take explicit input/output, target/seed/work policies and expose actual scope
and termination. Reuse normal graph loading, exact witness assignment, merge,
chart and owned publication. Keep scientific orchestration out of libogi.
Avoid growing old PLAN/authority/registry/controller layers just to reach kernels.
Retire duplicate helpers when a direct replacement has a real consumer.

Root coordinates disjoint authors and one shared native-build lane, normally
two compiler jobs. Authors do not build or run real data independently. Source
review stays separate from independent oracle/test authoring; Root owns execution
and actual dataset scoring. Read-only peers can work while native jobs drain.

Build affected Release targets and test meaningful positive/negative cases.
This changes numerical bounds, topology, buffers and lifetimes, so focused ASan
and UBSan are required before qualification. Test independently:

- Exact clamping increments, weighted patterns, UA, telescoping, ambiguous
  partial results, identity/currentness, and overlapping tension carriers.
- Fixed-exterior versus whole four-state scores, root-state freedom, full root
  grafts, preserved leaf set/exterior, independent starts above the incumbent,
  strict per-restart descent and retained global best.
- Complete best-of-sweep versus sampled no-gain; cached scores remain eligible;
  zero/tiny caps, cancellation, retirement and owned endpoint reload.

Preserve actual failures with sources, executable and raw output before narrow
repairs; retry affected checks. Follow
[the shared verification policy](../ckit/VERIFICATION-POLICY.md), without an
unrelated full-conformance sweep or repeated large sanitizer runs.

## Delivery 4: d1 reproduction and subsequent evidence-driven work

Start from the latest retained native enriched family and freshly checked best
witness, preserving original d1 observations. Establish its exact span optimum
with the existing native chart and independent frozen checker. Compute the
complete tau map, select up to eight ranked proper targets including nested
ones, and run the declared context policies. Keep all caps finite and record
actual spending, not just configured maxima.

Independently verify each useful whole endpoint. Union each distinct retained
endpoint once, chart the enriched family, materialize its best witness and
independently verify TOTAL/actual-UA and original observations. Distinguish a
best-single-context gain from additional chart recombination yield.

Seek 11,870 or better; do not stop at successful compilation or one unchanged
trial. If the first round falls short, diagnose measured causes and continue
with bounded changes to target coverage, start diversity or search policy. Keep
the initial protocol results separate from later extensions. If it succeeds,
recompute tension on the enriched family and run a fresh declared round; a null
round supplies only the stated budgeted stopping evidence.

Keep native data runs isolated from compilers/timing competitors. External
non-git results hold commands, hashes, exact scopes, score traces, costs,
checkpoints, independent verification and the actual completion/failure state.
Use a concise result record, not a new evidence framework. Commit locally and
integrate reviewed source; no push. Preserve existing user modifications,
including the protected canonical PLAN/RS documents and both larch2 edits.

## Completion record

Update this document with implemented interfaces, actual verification and
measured d1 results. Completion requires useful integrated implementation and
an honest result for the score target; do not label 11,870 reproduced without a
checked attaining whole tree. Preserve remaining limitations and the next
measured frontier for subsequent work.

## Delivered result

Implemented the small native APIs
`compute_dag_witness_tension` and `search_native_context`, plus the supported
`larch3-context-search` caller. Preparation, mutable packed/local search and
whole publication are separate compiled units. The original literal identity
is retained, independent binary starts use their own current score, full rSPR
includes the root slot, and incremental search uses the stated NNI/sampled-SPR
policy. The first version rescores freely rather than excluding visited states.
See [the caller guide](docs/CONTEXT-SEARCH.md) for commands and resource policies.

The numerical target is **reproduced on our unchanged 244-leaf, 10,649-site d1**.
All four focused contexts used five total starts, at most twelve incremental
phases, forty sampled destinations/source and seed 3907:

| Context leaves | Checked whole TOTAL / actual UA | Local search time | Search stop |
|---|---|---:|---|
| 70 | 11,870 / 0 | 0.826 s | All five starts reached sampled no-gain |
| 52 | 11,870 / 0 | 0.222 s | Some starts reached the phase cap |
| 66 | 11,870 / 0 | 0.531 s | Some starts reached the phase cap |
| 61 | 11,871 / 0 | 0.399 s | Some starts reached the phase cap |

The 70-leaf invocation took 2.820 s including repeated shared chart/tension
preparation, output and verification; peak child RSS was 59,048 KiB. Its identity
start stayed at 11,875. Random start 3 began at 23,917 and ended at 11,870 after
434 strict moves (433 NNI, one SPR). This demonstrates genuine restart
diversification rather than a change to the already exact boundary objective.
These are local measurements, not a matched speed comparison with another tool.

The frozen independent raw-observation/four-state checker verifies every
published endpoint's whole score, original leaves/reference, actual UA, stored
records and collapsed exterior topology. Scalar traces also verify own-current
strict descent and the separately retained global best. Source review and
independent mathematical test review were separate. Affected Release, ASan
(leak detection enabled) and UBSan controls passed, including root-edge-only
gain, unary identity, hard-polytomy identity 2 / refinement 1, above-global starts,
weighted nested tension, caps, cancellation and owned output retirement.

The four improving endpoints were unioned into the original family once each.
The family grew from 1,162 nodes / 2,127 edges to 1,178 / 2,161. Both native and
frozen independent exact charts certify **11,870**; the checked chart witness
has actual UA 0. It equals the best single-context score: additional chart score
bonus is zero. The relaxed family bound fell from 11,733 to 11,649, so its gap
grew from 142 to 221 while U improved by 5. These bounds remain family-relative.

A fresh top-eight tension round on the enriched family retained 11,870 in all
eight outputs. Several starts reached their declared round limits; this is
budgeted no-gain evidence, not an injection-exhaustion or unrestricted optimum
certificate. The span optimum is the separate completed chart result.

### Targeting limitation and next frontier

Our initial grammar differs from the supplied run-of-record. Its initial
positive-tau top eight selected 5/7/8-leaf and 149–213-leaf contexts and retained
11,875. The successful 52/61/66/70-leaf contexts initially had zero local tau
and were selected explicitly from the supplied size-band hypothesis. Thus
`--top 8` alone did not reproduce the breakthrough on our initial family.
Runtime IDs are generation-local; the external target leaf-name tables retain
their exact identities.

The next targeting experiment should expand expensive hot carriers into
affordable descendant contexts, including zero-tau descendants, under explicit
coverage/work limits. Tension measures coupling already represented in a
grammar; it does not guarantee where absent productive topology will appear.
Keep overlapping trials and report the benefit of descendant coverage separately
from the original tau-only policy.

The current tension interface requires a completed exact native chart to obtain
its pattern basis. Decoupling that preparation for unchartable large families,
broader scaling, score memoization and interpreter/machine adapters remain
separate work. The native APIs and CLI are usable now; full RS/non-ML parity and
production/release certification are not claimed.

Full commands, hashes, checkpoints, scalar traces, independent checks and scoped
results are retained in the
[external results record](../ogi-phylo-results/d1-context-restarts.s7m_698p/RESULTS.json).
