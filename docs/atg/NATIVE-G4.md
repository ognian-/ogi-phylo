# Multi-contact construction, shared topology proofs and D1 controls

[Public commands](../../README.public.md#price-several-changes-together) · [Earlier controller](NATIVE-G.md) · [Paired historical runs](bundle-qualification.md) · [Frozen contacts](d1_results.md) · [Response experiments](d1_responses.md) · [Physical labels](d1_labels.md)

The native controller can now propose several dependent edits, verify one complete tree and ask a separate checker for the minimum over a shared topology. Discovery and proof meet at the **named choices**. The optimization side can ask whether to retain a clade, move a subtree, or realize an induced triple. The proof side must account for every possible answer, including trees the grammar cannot yet express.

For the subsequent [D2 orders and cross-request bank](NATIVE-D2.md), see the [reuse measurements](d2_profiles.md). The batch bank described here remains the default with contacts enabled.

The extensions are opt-in. The [historical comparisons](bundle-qualification.md) have not established an advantage for the new default ordering within a batch. The strongest evidence for using the bank is repeated pricing on the same literal. The strongest evidence for shared shapes is a [controlled synthetic experiment](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/shape/README.md).

## What happened when both engines ran

The [four-arm comparison](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/loop/README.md) starts each of 200 generated founders without an optimal tree. Every arm has one search slice with at most one ordinary producer job. All 800 final intervals passed independent replay and contained the independently enumerated optimum.

| Enabled features in shared search | Closed intervals | Exact lower | Exact upper | Sum of gaps |
|---|---:|---:|---:|---:|
| Original named requests | 90 | 132 | 90 | 493 |
| Contact batches | 103 | 132 | 116 | 384 |
| Triple panel | 90 | 137 | 90 | 482 |
| Both | 104 | 138 | 122 | 323 |

The combined arm tightened 73 intervals against ordinary shared search. Compared with contact batches alone, adding the panel improved 21 upper bounds and worsened two. These experiments use extra proof work on a synthetic distribution favoring anchor conflicts. The historical d-series and Startmat search trials did not show an endpoint gain.

**A weaker proof enabled a winning construction.** In [case 017](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/loop/panel/017/both/run/LEDGER.jsonl), the ordinary proof gave 34–38. The three shape prices were 33, 32 and 34. Their minimum could not raise 34, but a preferred shape gave the optimizer a request when no ordinary named cut had been selected. A two-contact layout reached 34. The controller admitted the tree and verified a fresh receipt, closing the interval. Each of the other three arms ended at 34–38. The [regression test](../../tests/topology_certify/joint_g4.py) checks this whole loop.

## G3.1–G3.4 on a committed grammar

**Define the object being changed.** In the [native generator](../../src/larch3_joint_contacts.cpp), one marked contact introduces a named clade into a particular incumbent layout. A bundle carries the concrete enclosing node, incoming edge, displaced nodes, parent and child relationships among new clades, and any borrowed donor edges. Ancestor labels are free during scoring. A donor supplies a physical fragment only when all of its obligations fit, with one edge selected per visited child slot. Other subtrees can be taken from the literal. Named covers, donor IDs, layout indices and observation positions have separate identities. A matching hash still requires a full equality check.

**Create simultaneous replacements.** The [request path](../../src/larch3_joint_request.cpp) retains its original proposal as a control when available. Starting at the smallest enclosing clade, consider up to three further ancestors, complementary sides, intersections and differences with displaced supports, alternative donor resolutions and compatible patterns. The bounded menu retains at most 32 distinct candidate clades. For a common induced triple, both an exact pair and larger groups containing the pair but excluding the third tip can satisfy the request. A named clade already selected for the trial takes precedence over an inconsistent triple.

Enumerate laminar sets of size one through four and interleave sizes. No price on a proper subset eliminates a larger set. Attach each intact piece at its smallest retained parent. A child cover can require a new enclosing production. Realize all prerequisites in one layout before scoring. A new clade and a join in a particular binary encoding are different units of work.

**Pay for losses.** Signed ordering credits observed excess on selected demands and charges a protected one-change original once when one or several selected contacts cross its clade. This misses changes on multistate sites and other disrupted edges. An additional `exposure` order counts mutations entering every displaced fork, propagating those counts along adjacent displaced ancestors. At a fork with $d$ children, it charges $d-1$ times the cumulative count. This estimates the replication cost if the parent state is propagated to surviving branches. It can overstate losses when changes cancel or free reassignment helps. Direct and seeded random orders remain controls.

**Reuse a coherent response.** The [batch bank](../../src/larch3_joint_pricing.cpp) keys rows by the full ordered tuple of child identities. A leaf key belongs to a single immutable literal. A row holds a scalar baseline and every original position whose minimizing mask differs from the reference singleton. To join $d$ children at a site, count how many masks contain each base, keep all bases with maximal count $m$ and add $d-m$. Unstored child entries each vote for the reference. The root pays once when its minimizing mask omits the UA state. This is the unit-cost hard-polytomy recurrence. Refining a hard polytomy during a quote could lower the price.

The bank can reuse an unchanged subtree or an exterior join across layouts. It is local to one request and occupies at most the smaller of 64 MiB and one quarter of initially available scratch. Its fallback and setup share the allowance. The older [physical-port bank](../../include/larch3/native_grammar_profile_bank.hpp) uses an immutable full chart with a restricted kind of patch. This new literal bank handles arbitrary-arity replacements under one fixed exterior. It does not minimize over interchangeable Source exteriors or carry prices across epochs. The [historical timing tests](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/pricing/README.md) include cold single trials.

**Admit a tree.** Copy the winning layout while the trial is live. Reassign all originals, check topology, any requested clades, actual UA and branch prices, then reprofile the exported bytes. A checked winner can enter the additive owner. Only a settled chart can advance the committed grammar. A screened tree can still supply an advisory cut to ordinary proof search. The ledger reports both the checked literal and the committed chart.

**Keep an unforced clade.** The first trials repeatedly proposed dissolving a useful clade. The optional `--preserve-clade` control keeps the original proof question but changes the attempted construction when both advisory floors remain at or below the cutoff. It identifies maximal intact pieces of an excess pattern, orders directed reattachments by exposed path cost per unit of excess, removes duplicate moves and rejects any move that would destroy the clade. It reuses the same pricing and publication checks. This is a separate single-reattachment menu on applicable requests. A successful alternative still has to preserve the original named clade on readback.

Across eleven historical requests including two additional d4 orders, eight of these alternatives tied their incumbents. Seven advanced the grammar at unchanged TOTAL. That is five distinct inputs after removing the repeated orders. The other three proposals missed by one, three and one change. The earlier signed batches produced no ties. Additional grammar rights are useful for testing recombination, but the cost of chart repair is real and subsequent search has yet to demonstrate a strict gain here.

On the four 64-trial controls, the 256 prices agreed across cached, direct and comparison modes. Reuse reduced pricing work from 45,849,159 to 6,483,254 units and total request work from 89,014,393 to 49,648,488. These relative savings apply to the same batch. The previous single-proposal strategy can cost less than either batch.

## D1 and the distinction between two kinds of contact

The [D1 calibration](d1_results.md) prices a different expansion. There a contact is a missing adjacency between two **existing** named partitions in a fixed three-input Startmat pool. In the native batch search new partitions can be created. Equal contact counts in the two experiments do not specify equal languages. D1 is an offline research harness. The installed optimizer and proof checker have no Python or numerical-library dependency.

A response carried by a subset of the required rights can dominate one carried by a larger set if it costs no more in every exterior. This preserves minima for all enabled menus up to the declared degree. It can discard tied histories. A subsequent spectral experiment based on counting physical derivations would have to retain their multiplicities separately.

The exhaustive small tests compare every permitted menu with a four-state assignment oracle. In the frozen Startmat benchmark, 116 root entries sufficed to describe every enabled menu through size three among 18,377 missing adjacencies. The direct computation located **68** improving triples with flat proper subsets. The partial pilot traces did not expose a complete one of these triples. For future comparisons, distinguish absence from the sampled menu, a wrong ranking on a complete menu, and a failure to decode a proposed combination. Exact feasibility and a whole-tree price are required at every step.

The [four-contact run](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/quartets/README.md) became tractable by counting the degree of a sibling combination before joining it. Only 15,859 of the largest 1,308,608 raw combinations fit the budget. The root needed 455 entries. There were **216** improving quartets with all smaller subsets flat and eight quartets reaching 59,412. The eight minimizers all had the same pivot contact. After seeing the outcomes, a pair-based rule suggested 20 triples among the pivot's neighbors. Eight were flat-subset winners. The relation between these triples and the eight minimizers is a testable discovery hypothesis for another donor pool.

## G4. Check the same topology across blocks

A clade can be missing from the incumbent and absent from a globally optimal tree. A rooted triple of distinct names occurs in every rooted binary tree. Thus a three-valued index can be shared across proof blocks **without assuming that the winning tree belongs to the grammar**. A multifurcating tree can be refined by copying its internal states onto new edges at zero cost. This justifies binary coverage for the global minimum. A fixed multifurcation in a price query still has its original hard score.

The [panel producer](../../src/larch3_shape.cpp) starts on the frozen Source after initial admissions. It considers at most 32 names and 64 active originals to select three anchors by conflict votes. A block uses one through three original positions. Keep the anchors individually, including repeated genotypes, then the first representative for each uncovered projected genotype until seven named tips. Suppressing other tips and paths cannot increase cost. The version fixes the representative order, so replay can reconstruct every reduction.

For each shape, the producer runs subset DP over joint ancestral genotypes. Every coordinate in a block takes the same split. The first descendant join spanning all three anchors determines the induced shape. The fixed reference contributes one root transition. The larger of the projected minimum and the sum of singleton floors on that block is a lower bound. Merges are greedy. A completed merge must strengthen at least one branch without weakening the others.

The [independent verifier](../../src/larch3_shape_verify.cpp) inserts each extra name on every edge of each of the three anchor trees, including the reference edge. This permits arbitrary other descendants beneath the distinguishing fork. The verifier checks Fitch costs, original-coordinate disjointness and the singleton sum on unselected sites. It sums each branch separately, then takes the minimum once. The result is combined by maximum with the other replayed lower bounds. The index of a cheapest branch guides construction, with the first index chosen on a tie. A tie conveys no preference between the tied shapes.

| Control | Result |
|---|---|
| d1–d10 plus Startmat | Nine shared panels improved over independent minimization of the same blocks. Zero beat the earlier joint endpoints. |
| 200 generated 18-tip cases | 180 shared panels improved on their own independent controls. Eleven beat the ordinary native proof. The number of lower endpoints equal to the true optimum rose from 131 to 136. |
| Eleven repeat runs supplied with optimal trees | Three additional intervals closed. On case 027 the ordinary proof gave 31–33, the independent blocks gave 29 and the common shape gave 33. |

[Full results and selection history](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/shape/README.md) include all starts, the verification costs and the independent optimum oracle. The synthetic distribution favors anchor conflicts, has 4–7 informative rows and fills the remaining tips with reference copies. The extra panel buys additional work. These are strength comparisons. There was no new closure on the original synthetic founders. The [end-to-end control](../../tests/topology_certify/joint_g4.py) also checks case 010, where a batch with four contacts improved the checked tree from 52 to 50. Its best trial could decline the preferred shape.

### Exact coverage on tiny grammars

The [coverage DP](../../src/larch3_coverage.cpp) partitions all binary trees on up to 12 named tips. For a subtree it keeps its complete pattern response, the exact set of Source roots that can derive it, its multiplicity and a cheapest realization. Two numerical ties with different accepting roots remain separate. A physical parent must realize both children in different actual slots in a single join, allowing either orientation and internal unary closure. The root needs a genuine UA alternative. Multifurcations give no implicit refinement rights. Counts refer to distinct named topologies. The two counts must sum to $(2n-3)!!$.

| [Input](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/coverage/) | Inside count | Inside minimum | Outside count | Outside minimum | Recovered TOTAL / UA |
|---|---:|---:|---:|---:|---:|
| [Five tips](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/coverage/XYW/replay.json) | 3 | 7 | 102 | 6 | 6 / 0 |
| [Ten tips](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/coverage/dag/replay.json) | 2 | 48 | 34,459,423 | 43 | 43 / 3 |

In both cases the missing language supplied a better literal. The [receipt checker](../../src/larch3_joint_g4.cpp) recomputes the two languages and independently checks the global minimum by unrestricted refinement. The controller can materialize the minimizing traceback, reassign all original sites and admit the checked tree. A reconstruction limit may leave a gap between the verified minimum and the best exported tree.

This exponential check is a reference implementation. The ten-tip case used 792,816 states, 8,448,189 transitions and about 101 MiB of charged memory. All historical d-series inputs exceed the tip cap. Proving narrow residual regions in larger problems still needs checked scaffold premises and the correct exterior. The optional experiments with residual proof prices in the [design](shared-topology.md) are separate work.

### Proof transport and replay

A G4 v1 package consists of a private `source.pb` and a canonical `proof.txt`. The latter begins with `LARCH3-G4-1 shape` or `LARCH3-G4-1 coverage`, followed by the byte digest, observation digest and reference digest. The version fixes the scoring model and scope to the unrestricted binary universe. No cutoff or inherited proof assumption is consumed.

* A shape receipt stores the sorted anchor ranks and block count, then the singleton and independent sums, three totals, lower and first minimizing index. Each block gives a width, three one-based site slots with zero padding, and the three cell floors.
* A coverage receipt also pins the physical Source. It records the dimensions, counts, both minima, global minimum, UA costs and postorder joins with subset and possible-root counts. An empty side has count zero and minimum UINT64_MAX. The global trace is followed by the missing trace if that language is nonempty.

Only a complete successful replay on the same basis can enter the joint interval. The parser regenerates the canonical bytes and rejects missing branches, trailing records, noncanonical numbers and stale inputs. A failed or incomplete attempt never proves a branch empty. The [external checker](../../tools/larch3_joint_replay.py) stages its own copies, replays in a fresh process, checks the snapshot binding for local attempts and reprofiles the exported literal. The original topology receipts v1–5 retain their existing reader.
