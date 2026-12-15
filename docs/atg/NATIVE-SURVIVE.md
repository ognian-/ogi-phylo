# Choosing a proof after the writer finishes

The [results](survive_results.md) compare complementary discovery with refreshing witnesses, repeating the ordinary producer and making the first proof longer. All new choices are opt-in. The public CLI also offers a [local donor planner](survive_native_companion.md). The [survival forecast](survive_predict.md) runs offline on features prepared before the next arrival. Neither output can certify a global parsimony bound.

## Usage

From a built Larch3 installation, use a literal TREE as the cold source. Choose a new output directory per run.

~~~sh
larch3 joint --shared-grammar --source A.pb --out discover \
  --rounds 16 --slice-jobs 1 --search-seconds 16 --seconds 420 \
  --proof-candidates 0 --proof-work 20000000 --proof-total-work 65000000 \
  --verify-total-work 120000000 --proof-refresh --proof-reserve \
  --proof-compact --proof-discover
~~~

`--proof-discover` requires `--proof-refresh`, shared grammar and both lifetime work limits. Reserve and compact are independent options. [Refresh](NATIVE-REALIZE.md) keeps the strongest verified lower on its original evidence and gives an improved checked tree its own short receipt. Compaction can make the first replay affordable. A failed first replay leaves no verified basis for discovery unless another proof succeeds.

## When and what to buy

The [controller](../../src/larch3_joint.cpp) finishes search, requests, optional repairs, extra candidate probes and any final reserved attempt first. Discovery needs an open interval with both endpoints verified and a certified upper at least as good as the best checked literal. Its inputs are the final committed source, a checked literal and still available work. There is no new search slice. It can run with zero search rounds if reserve is off.

The scheduler retains a few measurements from the first verified full producer and replaces them on a new full lower gain. Imported proofs participate in the verified interval. They do not initialize producer diagnostics. In the absence of measurements the scheduler treats block coverage as unknown and tries a witness partition.

| First applicable observation | First discovery method |
|---|---|
| More than 4,096 named leaves in the measured basis | `complement` |
| No counted blocks retained | `witness_blocks` |
| The measured basis used the current best candidate | `support_blocks` |
| A counted partition exists and the candidate changed | `ordinary` on the final source and current best |

The second attempt requires a verified first attempt, room for another intake and an open gap. After an unsuccessful witness partition, try a full conflict cover unless that method already set the ordinary lower. After support pricing or a complement, try the witness partition. In other cases try support pricing. A verified floor below an existing floor counts as zero gain.

The `--proof-discover-ordinary` control requires `--proof-discover`. It uses ordinary producers on the same terminal budget schedule. Its second attempt can use another checked literal, preferring the greatest sum of absolute site-score differences from the best among affordable candidates. If none differs it retains the best. This compares two complete schedules. The candidate, cost of selecting it, receipt size and number of affordable calls can differ.

## Why these partitions are admissible

For column \(i\), let \(d_i\) be the number of distinct observed states including the reference, minus one. For a common checked literal \(W\), the excess \(c_i(W)-d_i\) is a proposal signal. For disjoint blocks \(B_j\), the lower certificate has the form

\[
  \sum_{i\notin\cup_j B_j} d_i + \sum_j L(B_j).
\]

Every tree restricts to a feasible assignment on each block. This proves the sum when every block floor is independently valid. A sealed split or chart exclusion can strengthen this starting bound through the existing verifier. Two different receipts may charge the same columns, so the joint controller takes the maximum verified lower. It never adds their gains as independent credits.

* **Witness blocks.** [Recount](../../src/larch3_topology_certify.cpp) every actual difference on the literal including the reference edge. [Order](../../src/topology_certify_block_partition.cpp) positive-excess sites by decreasing excess, decreasing nonmajority support and increasing coordinate. Start from the first available site. Among the first remaining candidates, maximize the increase in distinct projected tuples minus the new site's singleton floor. Retain the first tie and stop the block on negative gain. The width is 12 and the shortlist is 128. Above 3,000 active columns or 512 leaves they fall to 8 and 24. These are pilot-informed settings. The scheduler charges inspection, ordering, tuple refinement and proof production. No post-selection plan file is needed.
* **Interrupted counts.** The [counting stage](../../src/topology_certify_multiblock.cpp) can retain a complete prefix of counted rows. It updates the floor after a valid disjoint row is stored and before adding any paired-split credits. The remaining columns still receive their singleton floors. A partial proposal or an unfinished block receives no extra credit. The verifier still checks every claimed row.
* **Support blocks.** Start from the full set of active sites including zero-excess columns. Try the support-ordered width-eight proposer with a sample cap scaled by sparse input size and remaining work. For a stopped proposal use the singleton partition. Spend the rest on structural constraints and integer surplus. These are alternative full-domain proofs.
* **Cover and complement.** The cover method gives the mixed full-domain conflict calculation the remaining allowance. The large-panel alternative first tries the other genome-preserving projection, then shell construction if the component proof sealed. Contributions on either side of a projection require disjoint original coordinates.

All methods use the [ordinary proof producer and verifier interface](../../src/larch3_joint_proof.cpp). Focused methods skip the source chart, grammar cut nominations and subsequent guidance. Their witness upper comes from the separately checked literal. An ordinary producer can also supply an upper from its source chart. The fresh verifier reloads the files and validates the observation and reference pins, basis, claimed score and every lower premise. A partial replay supplies neither endpoint.

## Accounting and checks

Each discovery debits scheduling, production and replay against the existing per-call and lifetime caps. One unit selects a schedule. The ordinary control can additionally spend at most one percent of that allowance comparing profiles. The final implementation leaves the previous intake estimate plus at least one production unit before spending on comparisons. A deadline reached during selection still records its charge. This estimate cannot guarantee a completed intake on a different source.

`RESULT.json` reports `proof_discoveries`, `verified_discoveries`, `discovery_gain` and `discovery_work`. The latter is the scheduling part of production alone. In `LEDGER.jsonl`, select proof events with reason `discovery`. Inspect `basis_blocks`, `block_width`, `block_shortlist`, `proposed_blocks`, `previous_lower_proof`, `lower_gain`, `work` and `verify_work`. Count all attempts. The selection fields `discovery_work` and `discovery_ns` are already included in production. `proposed_blocks` can exceed the number of completed counts. Only the published receipt and successful verification authorize a floor.

The [lineage exporter](temporal_lineage.py) reconciles evidence ownership, gain, terminal ordering and budgets. The [public regression](../../tests/topology_certify/discover.py) covers all five methods, meter exhaustion, forced truncation after a successful gain, independent replay and forged claims. The [donor regression](../../tests/topology_certify/companion.py) checks plans against small enumerations and rejects incomplete results. The [archived independent verifier](../../../ogi-phylo-results/atg-realize.tKbsBRi2/final/install/) predates both new commands and the scheduling changes.
