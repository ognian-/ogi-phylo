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
