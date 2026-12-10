# Score-only split experiments

These private research tools consume a checked `topology_certify` receipt and
its original Source DAG. The split census reports exact support within that
DAG. The global proof checks both outcomes of proposed splits using the original
column-block constraints. The refinement chart computes the score over all
binary refinements of a chosen scaffold. It keeps numerical responses without
storing reconstruction choices. A scaffold chosen from the DAG supplies
conditional scope. Global proof stages establish any universal constraints.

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
