# Tracking access to coherent constructions

[Experiments and reproduction](directed_results.md) · [Previous routing study](NATIVE-WAIT.md) · [Initial scope review](../../../ogi-phylo-results/atg-directed.myNed8cQ/REPORT.md) · [Public commands](../../README.public.md#measure-grammar-changes-and-repair-after-a-named-request)

All options are off by default. A pilot measures the current checked tree, the committed source and eligible donors on one named observation basis. The writer, witness check and proof verifier retain their existing roles. The named request itself uses the committed source and owner. Its narrower input set matters when comparing offers.

## P0. Price the same grammar at successive stages

~~~sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out measured --rounds 4 --slice-jobs 1 --route discover --route-work 12000000 \
  --neutral-mode slots --neutral-triples 0 --access-work 3000000 \
  --access-panel 40 --access-rounds 1 --post-request new
~~~

The [controller](../../src/larch3_joint.cpp) first records the committed state before routing. It measures the state after the producer phase even if the producer abstained, after a named request if attempted, and after search. The search result also serves as the next initial observation. These are controller barriers after ordinary proof and recovery processing. A later barrier can have the same committed grammar. A pending chart, unaligned owner, closed proof interval or exhausted allowance can prevent measurement. An incomplete observation invalidates the transition. A measured stage that contains no useful alternative still has a price.

For each named root r let Aᵣ(k) be the best original-column parsimony score among coherent derivations using at most k missing contacts under r. Include the fixed reference edge. The [access chart](../../src/larch3_root_access.cpp) collects absolute minima at k = 0, 1, 2 and a representative support at each degree before taking the envelope A(k) = minᵣ Aᵣ(k). It records tied-root counts on the envelope, winning local root IDs and the margin Aᵣ(k) − A(k). Allowing every contact can improve beyond k = 2. A(0) is for this pilot basis and can differ from the committed score when additional donors participate.

A contact identity combines named parent partition, child cover and child partition. Local mark numbers can change across charts. The prior catalog stores installed edges as well as missing ones, so reopening an already known edge does not label it new. Two 64-bit fingerprints provide advisory matches. A collision, disappearance or missing price is masked. A still-installed edge has zero marginal cost when reachable. Keep a separate history for each uniquely matched root and for the winning envelope.

For optional permissions S let C(S) denote the coherent minimum with all other missing contacts closed. The sidecar includes matched singleton and pair prices for up to `--access-panel` contacts (1–64, default 32). It carries previous panel identities first, then fills remaining places in mark order. Each measured pair carries its signed interaction and both conditional gains. No unavailable entry participates as a zero. The curve and candidate search use the entire chart regardless of panel width.

The [optional screen](../../src/larch3_root_screen.cpp) groups identical columns, relaxes the topology separately at each pattern under a fixed top, then propagates exterior costs for surviving roots. It permits every contact and charges the reference. For each missing edge it bounds the cost of requiring that same edge across all sites. A score at least the checked source TOTAL at every reachable top excludes strict improvements through that edge. The unmarked menu contains the source tree, so this preserves the value of every optional envelope price. See the [derivation](wait_watch.md#a-safe-test-before-pricing-a-contact). The retained catalog is unchanged. Individual root curves and tied-root counts can change, so the trace censors affected entries. Forced use, neutral retention, uphill candidates, future grammars and global proof claims are outside this argument.

Each observation pays at most `--access-work` from the lifetime routing budget. `--access-rounds` limits the number of initial routed rounds covered. At a request barrier, `--post-request new` permits a singleton missing from the preceding complete catalog, `single` allows any singleton and `pair` permits up to two contacts. The optional proposal must improve both A(0) and the checked owner. It then goes through native traceback, publication, independent TREE intake, the shared writer and ordinary proof processing. An incomplete quote cannot be published. Observation alone makes no offer. For a lower-cost experiment add `--access-request-only` to skip the initial, producer and search measurements. It is incompatible with `new`, which needs a pre-request catalog.

## P1. Direction and timing

For fixed optional context H, measure i → j if C(Hj) = C(H) and C(Hij) < C(Hi). This distinguishes a newly useful neutral contact from two individually profitable contacts. For fixed H, the difference between the two conditional gains equals the difference between singleton gains. A useful directional residual needs additional information such as stage, context, competition or the costs of interventions.

The native controller records stage prices. The [offline analysis](directed_geometry.py) matches completed identities and evaluates signed changes, edge births, deaths and persistence. It computes a local edge Laplacian on bounded neighborhoods in a directed graph, with ordinary regular path chains and one marked vertex. Its event graph represents measured relations. Any claim of simultaneous realizability requires an independent coherent chart price.

Write L with diagonal blocks A,D and cross blocks −Wᵀ,−W in incoming and outgoing coordinates. For a path x → v → y through the marked vertex, W is −1 on a return to x, zero with a direct shortcut for distinct endpoints, and otherwise the reciprocal of the number of two-step paths between the endpoints. Matching across time is directed forward. Compare W with the first correction −(DW+WA) and the corresponding block of (I+τL)⁻¹/τ. Preserve edge orientation, separate measured absence from unknown support and cap enumeration before solving. The [reversal and locality results](https://arxiv.org/html/2611.41682v1#S3.SS2) motivate testing the directional block separately from spectral summaries. The analysis tests every four-vertex loopless digraph and reversal, temporal squares, return paths, missing measurements and overlapping examples. There is no learned steering coefficient in this round.

## P3. Directed discovery and collective retention

The [native discovery pass](../../src/larch3_root_neutral.cpp) reuses the ordinary degree-two chart. Both new policies first price the full positive prefix under the optional hub as a protected fallback. This prevents a neutral seat from silently discarding an already priced improvement. If optional exploration stops, inspect the completed winner, cap flags and final verification status.

* `--neutral-mode parent` keeps positive voters and fills spare seats with neutral contacts under the hub's parent. It prefers distinct child slots before filling with additional alternatives up to the panel limit.
* `--neutral-mode context` reserves up to two places. It evaluates retained local voters and up to 24 local zero-gain alternatives using one additional incremental chart with an optional hub and two other contacts. Existing lower-degree prices cover collisions. It checks positive–neutral and neutral–neutral partners, ranks targets by strongest incoming gain, and fills any unused reservations from the slots policy. A final panel chart allows the hub and up to three other permissions in one derivation. The measured arrow alone never establishes joint use of all three contacts.

The neutral trace records fallback prices, support, charges, local candidate and check counts, targets and up to 32 arrow records. Each record contains i, j, C(hi), C(ij), C(hij). A context cap signals limited local coverage. The independent [flat triple search](NATIVE-WAIT.md#independent-flat-triples) remains useful when there is no profitable hub. Family-wide deletion homology and an unbounded contact counter are deferred.

The [small-family deletion check](directed_families.py) uses the exhaustive chart oracle. It retains the full degree-two fallback plus the hub, positive voters and same-parent neutral choices with at most three non-hub permissions per panel derivation. It groups coherent supports by the neutral contacts each requires. At a given threshold it discards strict supersets of an already sufficient neutral set. The intersection of the remaining sets identifies permissions whose individual deletion would lose the opportunity. An empty intersection with no empty sufficient set identifies a collective dependency that survives every individual deletion.

## Initial P5. Schedule proof work from changed covers

Use `--proof-priority changed` or `shuffle` on a guided shared grammar. For each fresh proof, the [scheduler](../../src/larch3_joint_priority.cpp) compares the current frozen source to its immediately preceding committed source using exact named descendant sets. It deduplicates aliases and preserves the explicit request cut. Changed covers are prioritized by balance and a deterministic hash. The seeded control uses an equal number of current eligible covers. Both orders are computed for matching selection cost. The previous grammar and temporary storage are released before ordinary proof production.

The scheduler spends at most 1/32 of the proof allowance and at most 256 MiB of scratch. Large descendant sets use sparse nonempty words. A capped comparison publishes no partial list. The [proof bridge](../../src/larch3_joint_proof.cpp) debits actual work and passes nominated nodes to existing grammar pricing. The ordinary limit is 32 masks including any explicit proposal, or 12 for more than 4,096 names. Inspect `proof_priority` in the proof event and individual origins in `grammar.jsonl`. A probe, changed cover, root minimum or proof scheduling statistic has no independent authority over the global optimum. Receipt coverage and independent replay remain necessary.

## Lineage and costs

`LEDGER.jsonl` joins each access event to its exact snapshot, checked candidate and round. A complete `access-NNNNNN.json` contains the catalog, panel, roots, envelope and optional chosen support. `post_request` publications link back to the access and named request IDs. The outer mode `new` is spelled `new_single` inside the trace. Access work is included in route work. Proof work includes cover selection. Keep the separately reported proof verification, profile, writer, search and replay costs when comparing complete schedules.

[Lineage extraction](temporal_lineage.py) checks budgets and sidecars and exports access, priority and neutral measurements. The [independent oracle](directed_oracle.py) separately checks coherent derivations on generated menus. The [public test](../../tests/topology_certify/access.py) exercises cap failures, ties, screening, directional nomination, charged publication and proof replay.
