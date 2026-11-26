# Grammar SPR and additive Source unions

Use `--spr-engine grammar --grammar-union-trace CAPTURE_DIR` with the ordinary
whole-tree `merger_optimize` loop. An existing, fresh directory holds the
capture. The productive `--spr-neutral-*` options enable drift. Each sampled
baseline and admitted endpoint goes through the ordinary canonical merger.
For each sealed donor, the trace connects the verified sampled tree, every
accepted SPR production rewrite and zero-edge contraction on its WORK IDs,
and the verified endpoint. The endpoint is added in the ordinary ingestion
order. The trace stores intermediate edits as arcs using the same WORK IDs.

An explicit `merger_add` uses the same bounded capture with ordinary complete
TREE or DAG donors in a merger with no staged or retained root intents. Run this submission with
`--grammar-union-trace CAPTURE_DIR`:

```larch3
load(base,"base.pb");
load(donor,"donor.pb");
merger_begin(builder,base);
merger_add(builder,donor);
merger_publish(enlarged,builder);
merger_retire(builder);
chart_free(best,enlarged);
save(best,"best.pb");
```

For a retained chart, use `chart_begin`, `chart_extend` after an additive merge,
and `chart_advance` through the affected products. `chart_finish` also captures
the source edges of its verified witness. A prior optimum supplies an upper
bound while the enlarged Source is under repair. Check completion and exactness
on the new Source before comparing optima. [Retained chart updates](NATIVE-ENRICHMENT.md#retained-additive-source-updates)

## Replay and attribution

- Each sealed `union-N.tsv` names the exact prior Source, actual donor and
  merged Source protobufs. It includes old and donor edge projections and
  preimage counts for every resulting node, child group and edge. The checked
  mappings establish production coverage and the exact named leaf observations
  and reference sequence. The input artifacts retain their original reference
  identifiers. The canonical merger can omit that identifier from its snapshot.
- `trace.tsv` binds each edited donor to its baseline and endpoint artifact.
  Move arcs carry physical IDs and parent/child IDs. Contraction rows identify
  the retired WORK child and the sequence preserves reparenting order. Strict
  and neutral edits carry their before and after TOTAL and actual UA.
- Each sealed `chart-N.tsv` binds the chart Source and owned witness to the
  actual Source edges used, with exactness, TOTAL, UA and repair work fields.
  This establishes edge use. To test whether a donor or edit bundle was needed
  for a score, replay the union from the same prior Source with that bundle
  omitted, then solve the resulting chart under the same objective.

Run `python3 tools/grammar_union_fingerprint.py CAPTURE_DIR report.json` to
check captured topology and extract the winning edges' old, donor and shared
production origins. The Source, donor and chart receipts can seed a subsequent
comparison of signed attachment responses or spectra on matched contexts.

`--grammar-union-trace-bytes N` bounds cumulative artifact bytes (default
2 GiB). `--grammar-union-trace-memory N` reserves the private capture owners
against the workspace aggregate limit (default 512 MiB). The trace uses
exclusive output names. A failed capture stops the request and can leave an
already accepted merger prefix. An optimizer's private suffix is discarded if
its trace fails. Treat an unsealed journal as a partial episode and use sealed
command receipts when inspecting that prefix.
