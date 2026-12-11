# Score-only split experiments

These private research tools consume a checked `topology_certify` receipt and
its original Source DAG. The split census reports exact support within that
DAG. The global proof checks both outcomes of proposed splits using the original
column-block constraints. The refinement chart computes the score over all
binary refinements of a chosen scaffold. It keeps numerical responses without
storing reconstruction choices. A scaffold chosen from the DAG supplies
conditional scope. Global proof stages establish any universal constraints.

## Replay the latest cutoff proofs

Native `topology_certify` emits the Source receipt, its checked interval and
the cutoff scope it proved. The private tools below independently replay that
receipt and use it to start additional proof steps. Use the same Source file
that the receipt names. Each tool writes a fresh receipt. A cutoff exclusion
establishes an unrestricted lower bound of at least one above the tested
score. A work or size cap can leave the cutoff open.

These commands use the pinned Source and native receipt for the dataset on
each row. Set `proof` to an external output directory before running them
from the repository root.

```sh
tools=tools/topology_score_only
# d2
python3 -B "$tools/cutoff_one_spend.py" "$receipt" "$source" "$proof/d2.json" \
  --cutoff 489 --lock 265,532 --lock 427,780
# d3 or d4
python3 -B "$tools/cutoff_residual_caps.py" "$receipt" "$source" 7770 "$proof/d3.json"
python3 -B "$tools/cutoff_residual_caps.py" "$receipt" "$source" 10564 "$proof/d4.json" \
  --residual-probes 150
# d7 or d8
python3 -B "$tools/cutoff_split_propagation.py" "$receipt" "$source" 4198 "$proof/d7.json" --pairs 0
python3 -B "$tools/cutoff_split_propagation.py" "$receipt" "$source" 2210 "$proof/d8.json"
# d10
python3 -B "$tools/laminar_branch_cutoff.py" "$receipt" "$source" 603 "$proof/d10.json" \
  --block 7 --prior-cutoff 602 --joint-cover --skip-shared-cover
# Startmat with its separately pinned upper-bound witness
python3 -B "$tools/cutoff_complement_components.py" "$receipt" "$source" "$proof/startmat.json" \
  --witness "$witness"
```

The d2 proof enumerates the owner of the last available change and uses
required clades to fix repeated named attachments in the final connector
test. D3 and d4 infer necessary splits from the residual threshold graph.
D7 and d8 price the checked scope and then optional paired binary split
cases. D10 composes complete projected arrangement covers with an exact
search over the named attachment constraints. Startmat independently
rechecks the original disjoint column split and improves the complementary
component charges. The recorded inputs, endpoints, caps and timings are
linked from the [research frontier](RESEARCH-FRONTIER.md).

## Reproduce the d1 baseline

Set `control` to the directory containing the DAG-only `d1.l3` and `d1.stdout`
receipts. Set `evidence` to an external output directory. Commands run from the
repository root. The private control used for the reported results is under
`topology-certify.lD1gEaw1/native-multiblock/dag-only` in the results directory.

```sh
python3 -B tools/topology_score_only/census.py "$control/d1.l3" "$control/d1.stdout" "$evidence"
python3 -B tools/topology_score_only/split_proof.py --source --joint-cutoffs 5 \
  --source-splits "$evidence/source-splits.tsv" "$control/d1.stdout" "$source"
python3 -B tools/topology_score_only/refinement_chart.py "$evidence" consensus \
  --retain-extra 10 --dominance 4 --label=-plus10
```

`source` is the original DAG path in the first `load` command. The first
command checks its attained score. The second reproduces the global interval
[10,741, 11,870]. The third attains 11,870 after 19,042 response joins under
the 169 assumed split constraints. Budgets leave an open result when chart
coverage is incomplete. External outputs retain input pins and proof details.

## Cutoff pruning and split cases

Use an inclusive `--cutoff` with `--prune cost`, `demand`, or `group`.
The chart compiles a safe outside price for every visited cell over all
refinements of its scaffold. `cost` orders pairs by the scalar costs, `demand`
prices individual pairs against the outside, and `group` also checks blocks
of responses before enumerating pairs. Bounds permit different refinements
across columns only in the outside relaxation. Each retained chart row uses
one shared topology across the columns.

```sh
chart=tools/topology_score_only/refinement_chart.py
python3 -B "$chart" "$evidence" consensus --cutoff 11869 --prune group \
  --dominance 16 --label=-target-group
for branch in present omitted; do
  python3 -B "$chart" "$evidence" consensus --cutoff 11869 --prune group \
    --dominance 16 --split-site 3389 --branch "$branch" --label="-3389-$branch"
done
python3 -B tools/topology_score_only/check_refinement.py
```

The two split cases cover the original scaffold. Presence adds the clade
identified by the binary site. Omission forbids the corresponding subset in
its owning chart cell. `target_excluded` means every case in that chart is
above its cutoff. `target_feasible` reports the exact conditional minimum.
A work or storage stop leaves the case open. The d1 conditional minimum is
11,870 on the 159-split scaffold. Site 3389 presence attains 11,870 and
omission attains 11,914. These scores are conditional on the scaffold.

## Release a scaffold split

`--release-mask` removes one retained clade using the named-leaf bitmask in
`source-splits.tsv`. Add `--omit-release` to require its absence. The other
scaffold splits still apply. The unrestricted score interval uses a separate
proof over all topology cases.

Use `--coherent-owner` with the bitmask of a retained connector and a cutoff
to try complete exterior response banks. The chart builds a bank when a
pair survives the relaxed exterior test. `--coherent-complement` limits
how many child groups may lie outside the cell. The bank retains one
topology across all columns. If preparation or probing reaches its own
cap, the chart keeps searching with the relaxed bound. The output reports
both the coherent and relaxed work.

`check_coherent_outside.py` compares the exterior banks to an independent
exhaustive oracle and checks the release and budget semantics. The d1
release experiment is preserved in the external results directory under
`topology-certify.lD1gEaw1/native-multiblock/join-pruning-3389/widening-dec10`.

## Cumulative release

Pass `--release-mask` repeatedly to widen a chart by an ordered sequence.
With `--omit-release`, only the final split is required to be absent.
Earlier released splits can appear or be absent in any combination.

```sh
python3 -B tools/topology_score_only/cumulative_release.py "$evidence" "$ledger" \
  --max-releases 159 --max-attempts 256 --wall-seconds 180
```

The driver verifies the starting attainable Source score and closes its
scaffold at one point below it. Each successful omission trial seals a
wider scaffold from two exhaustive cases. A lower exact attainment updates
the cutoff for subsequent trials. The driver raises the cap that stopped
a case and can defer it while testing another release. It starts new trials
with allowances informed by the work of the last sealed case. Run again
with the same inputs, engine and ledger to continue with different limits.

The ledger pins the original observations, code, admitted limits, split
scope and result at every step. An interrupted attempt leaves the prior
sealed scaffold available. A global result requires all remaining assumed
splits to be released, unless a zero score already proves the global floor.
Cache entries are reused only when the local constraints, score cutoff and
pruning context match. The cache holds complete numerical frontiers without
tree reconstruction data.

```sh
python3 -B tools/topology_score_only/check_cumulative_release.py
```

## Raise the unrestricted d1 floor

`near_cutoff.py` reconstructs each original-column block and checks its
native certificate against the Source observations. Earlier split trials
can order guesses. Each admitted split comes from a new proof of its
opposite case at the current cutoff. Propagation records the exact
assumptions of each case for independent replay.

```sh
proof=tools/topology_score_only/near_cutoff.py
python3 -B "$proof" "$receipt" "$source" "$census/source-splits.tsv" \
  --hints "$prior" --target 10741 --near 28 --rounds 4 --output "$result"
python3 -B "$proof" "$receipt" "$source" "$census/source-splits.tsv" --verify "$result"
```

`$prior` is the earlier `split_proof.py` output on the same receipt.
`--metric-work` enables bounded original-block improvements before split
propagation. It uses exact small connector problems and disjoint Hamming
shells. Add `--shell-portfolio` to try multiple orders for choosing safely
disjoint shells. Use the same metric options when replaying. Each proof
replaces a lower bound for its original block, and the residual conflict
cover is recomputed after the replacements.

```sh
python3 -B tools/topology_score_only/forced_block_bounds.py \
  "$receipt" "$source" "$census/source-splits.tsv" --work 25000000 \
  --repartition > "$block_result"
```

The repartition pass tests bounded exchanges and merges of original
coordinates. It checks full coordinate coverage and recomputes conflict
edges for changed blocks before publishing a floor.

`proof_case_chart.py` checks large cases through disjoint projections.
Required splits make the induced within-cell trees edge-disjoint. A local
chart can strengthen one projected cell and a pair of completed charts
can also price their common cut. A matching keeps the paired charges
disjoint. If a local chart hits its cap, the remaining verified terms
still contribute to the branch floor. Both sides of a pivot are priced
before the proof combines their bounds.

```sh
python3 -B tools/topology_score_only/proof_case_chart.py \
  "$receipt" "$source" "$census/source-splits.tsv" "$prior" \
  --target 10741 --pivot-site 704 --output "$case_result"
python3 -B tools/topology_score_only/check_near_cutoff_proof.py
python3 -B tools/topology_score_only/check_proof_case_chart.py
```

## Search and replay stronger d1 proof components

Use `partition_search.py` to continue from a complete, replayed partition.
It screens swaps, combined exchanges and three-block cycles. Each accepted
partition owns every original active coordinate once and recomputes its
residual conflict cover. With explicit branch scopes, the search can also
rank each partition by its weakest branch floor.

```sh
search=tools/topology_score_only/partition_search.py
python3 -B "$search" "$receipt" "$source" "$census/source-splits.tsv" \
  --seed "$block_result" --work 100000000 --output "$partition_result"
python3 -B "$search" "$receipt" "$source" "$census/source-splits.tsv" \
  --verify "$partition_result"
```

`exact_connectors.py` contracts connected observed genomes in one original
coordinate block and checks whether the remaining components can connect
through a bounded number of unseen genomes. A complete exclusion can raise
that block's floor. A cap preserves the last verified floor.

`block_surplus.py` derives relations between the extra changes in disjoint
blocks. The solver accounts for those relations and the original bridge
conflicts together. It accepts a prior d1 scope file and optionally replays
a newer complete partition for an unrestricted run.

```sh
python3 -B tools/topology_score_only/block_surplus.py "$scope_result" \
  --partition "$partition_result" --proposals 128 --output "$surplus_result"
python3 -B tools/topology_score_only/check_d1_proof_frontier.py
```

The split-frontier recorder replays all branch prices under the same
cutoff and starting scope. It ties those prices to the observation pins
and coordinate partition. New implications narrow only that cutoff's
search, and the promoted lower bound is capped at the cutoff plus one.

## Overlapping column proofs and connector signatures

`weighted_column_proof.py` evaluates groups crossing the original column
blocks. Each term charges the excess above its singleton costs. The
replayer checks the original coordinate capacities and the final total
with exact rational arithmetic. A solver can propose weights. A saved
certificate replays with the checked inputs and Python arithmetic.

```sh
weights=tools/topology_score_only/weighted_column_proof.py
python3 -B "$weights" "$receipt" "$source" "$census/source-splits.tsv" \
  "$partition_result" --solver glpsol --integer-compare --work 80000000 \
  --output "$weight_result"
python3 -B "$weights" "$receipt" "$source" "$census/source-splits.tsv" \
  "$partition_result" --verify "$weight_result"
```

`connector_signatures.py` enumerates complete unseen-genome families at a
verified intrinsic block floor. `signature_case_proof.py` restores each
family's full projected unit-edge graph and checks it against splits
proved for the same cutoff. It keeps the actual alternatives in the
receipt. A capped search leaves the incomplete family open. The
repeated-genome bound also gives a numeric conditional debit when one
required cut straddles several observed genotypes.

```sh
signatures=tools/topology_score_only/signature_case_proof.py
python3 -B "$signatures" "$partition_result" "$near_result" "$closure_result" \
  --output "$signature_result"
python3 -B "$signatures" --verify "$signature_result"
python3 -B tools/topology_score_only/check_weighted_signature_proofs.py
```

## Frozen integer surplus and joint original-column proofs

`structural_surplus_proof.py` reconstructs the original-column ownership,
the unrestricted intrinsic floors and the archived split inequalities.
It rechecks every admitted incidence rank and complete connector claim.
The optional pair scan proposes additional full ranks on the same
ownership. The frozen model records only the archived lower bound that
was reconstructed here. Use independent proof receipts for later
inherited floors.

```sh
research=tools/topology_score_only
python3 -B "$research/structural_surplus_proof.py" \
  "$partition" "$archived_surplus" "$network_receipt" --output "$model"
python3 -B "$research/integer_surplus.py" "$model" --output "$optimum"
python3 -B "$research/integer_surplus.py" "$model" --verify "$optimum"
python3 -B "$research/integer_surplus_bindings.py" "$model" "$optimum" \
  --output "$bindings"
python3 -B "$research/integer_surplus_bindings.py" "$model" "$optimum" \
  --verify "$bindings"
```

Use `--connectors` when the separate connector receipt supplies
intrinsic gains. A solver may propose an integer allocation using
`--candidate`. The proof itself uses exact integer flow and bounded
branching. An open search preserves the checked lower bound. The binding
checker requires equality between the exact threshold relaxation and a
checked integer allocation. It records allowed individual surplus values
at that model cutoff.

`joint_column_proof.py` replays the original-site packing and its exact
dual from the pinned coordinate inputs. When several packings are tight
at one integer cutoff, `--parity` checks a modular contradiction among
the implied equalities. A separate verified feasible allocation can
close the model optimum using `structural_surplus_proof.py --verify`
with `--weighted` and `--allocation`.

```sh
python3 -B "$research/joint_column_proof.py" "$packing" --parity "$parity"
python3 -B "$research/check_integer_surplus.py"
```

## Reprice the proof at a fresh cutoff

`cutoff_column_proof.py` prices the selected integral weighted slates
on the original observations. It starts with an empty split scope
and replays implications at the given target. A scoped connector
exclusion can strengthen a term with the same original coordinate
domain. Explicit binary-site cases enumerate all presence and
omission combinations. The saved receipt includes the conditional
term prices and bounds.

```sh
python3 -B "$research/cutoff_column_proof.py" --receipt "$receipt" \
  --source "$source" --source-splits "$source_splits" --partition "$partition" \
  --weighted "$weighted" --target "$target" --exact-block "$block" \
  --output "$cutoff"
python3 -B "$research/cutoff_column_proof.py" --verify "$cutoff"
```

`near_floor_signatures.py` also checks the next score above a
verified intrinsic floor. It accounts for distinct projected genotypes
and one repeated-vertex occurrence. A complete exclusion can increase
the scoped floor. A graph that passes every individual cut check
leaves the case open because each cut can use a different spanning
tree.

`cutoff_hybrid_proof.py` retains the exact original-site coefficients
of the selected hybrid terms, including opposite-split disjunctions.
The old slate is available with `--frozen-only`. Use `--reserve` to
replay a saved scope and spend a fresh bounded palette allowance at
that same cutoff.

```sh
python3 -B "$research/cutoff_hybrid_proof.py" "$weighted" \
  "$archived_hybrid" "$ranked_hybrid" "$hybrid_cutoff"
python3 -B "$research/cutoff_hybrid_proof.py" "$weighted" \
  "$archived_hybrid" "$ranked_hybrid" "$replay" --verify "$hybrid_cutoff"
python3 -B "$research/check_cutoff_column_proof.py"
python3 -B "$research/check_near_floor_signatures.py"
```

The [research frontier](RESEARCH-FRONTIER.md) lists the measured
intervals, integer allocation results and private evidence.
