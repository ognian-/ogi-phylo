# Which parts of the new proofs run in Larch3?

**The native refit, writer and verifier recover d2, d7 and d8 from untrusted inequality banks and rational hints.** Removing the weights and keeping the same banks still closes d2 and d8. The end-to-end search for those banks remains a research pipeline.

[Native options](../../README.public.md) · [Counted projections](../../src/topology_certify_diversity.cpp) · [Bank converter and check](reach_diversity.py) · [d2 and d8 discovery](reach_records.md) · [d7 discovery](reach_bridge.md)

## Why terminal partitions help

For a set of original sites, project every sampled leaf and the reference onto a word. If there are D different words, any connected derivation must change the word on at least D − 1 edges. Each such edge costs at least one unit across these sites. Subtract their full singleton floors to express the inequality in excess coordinates. Even if search used only some leaves, the count cannot decrease on the full input.

The native proposal generator represents a partition with up to 128 bits per cell. It scans up to 127 leaves plus the reference, rotating over longer inputs. Starting with one site, it chooses another by the number of cells it splits, subtracting its singleton cost and the current excess price. The score includes seeded jitter below 0.21, with a limited negative step allowed. It retains the best strictly violated prefix up to the requested width. The search skips some weak columns and uses raw site order. The [external generator](reach_records.cpp) can instead choose the cheapest representative among equivalent columns, use a different assignment and seed, and preserve a separate archive across support changes.

A checkpoint primitive of kind 5 holds a debit, a width and increasing one-based sites with unit coefficients. [Rebuilding the bank](../../src/topology_certify_hybrid_rows.cpp) recomputes all words on the complete source. A matching forged matrix row and recipe still fail if the debit is too large. [Writing the proof](../../src/topology_certify_wide_write.cpp) appends ordinary weighted projections only for paid rows and needed cut ingredients. An old covering dual may fail to cover the enlarged bank, so the writer drops that optional upper claim on the old packing. When the original weighted catalog is empty, the empty selection is worth the singleton floor. These cases are separate from the verified upper bound on the tree score. There is no new proof opcode.

## Separate native discovery from transfer

These exploratory native passes start with prior banks. d8 includes the 118 previously priced small projections. d7 includes the native small-panel and modular enrichment. Each command allows 160 billion work units, 4 GiB, 440 seconds and 16,384 pivots per fit. No ordinary widening rounds are requested. These runs differ in both width and search effort.

| Run | Passes × width × starts | New rows | Input receipt → native result | Native work, M |
|---|---|---:|---:|---:|
| [d2 short](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/short/d2/stdout) | 18 × 12 × 280 | 1,968 | 490 → 490 | 948 |
| [d2 long](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/long/d2/stdout) | 32 × 32 × 256 | 3,351 | 490 → 490 | 6,910 |
| [d7 short](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/short/d7/stdout) | 6 × 6 × 500 | 2,977 | 4,208 → 4,211 | 94,420 |
| [d8 short](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/short/d8/stdout) | 4 × 32 × 376 | 1,500 | 2,213 → 2,213 | 4,532 |
| [d8 long](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/long/d8/stdout) | 14 × 32 × 352 | 4,915 | 2,213 → 2,215 | 35,802 |

Only the d8 long result beat the previous register in this table. The d7 input was weaker than the established 4,217. The d7 refits spent all 114,688 available pivots. A stationary or weaker numerical objective at a cap gives no impossibility result.

For the transfer comparison take the winning offline bank, translate every additional full-terminal projection to kind 5, and keep each rounded recipe. One arm supplies just the bank. The other also gives the checked prices of the selected rows as WARM1. All three winning banks were exported byte-for-byte unchanged. The table excludes prior bank discovery, weight preparation and external verification.

| Case | Additional projections | Positive weights | Bank only, lower / pivots | With weights, lower / pivots | Work with weights, M |
|---|---:|---:|---:|---:|---:|
| [d2](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/final/d2/stdout) | 133 | 284 | 493 / 1,245 | **493** / 803 | 852 |
| [d7](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/final/d7/stdout) | 640 | 2,546 | 4,208 / 16,384 | **4,247** / 15,624 | 35,813 |
| [d8](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/final/d8/stdout) | 288 | 486 | 2,217 / 10,283 | **2,217** / 3,712 | 5,025 |

The [bank-only d7 solve](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/final-cold/d7/stdout) stopped on the pivot limit and retained its input. Fewer pivots need not mean less work. The [bank-only d2 solve](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/cold/d2/stdout) spent 468M, below the 852M with a rational hint. The [bank-only d8 solve](../../../ogi-phylo-results/atg-reach.AOhb4FEy/diversity/cold/d8/stdout) spent 5,553M. These two controls used the earlier diversity build. The final build corrected handling of empty weighted catalogs and inherited duals, neither present in these inputs. It reproduced both weighted proofs byte for byte. The earlier d7 transfer, before restoring the missing row and associated refits, is archived separately at 4,246.

## Reproduce the final transfers

Use the archive in the sibling results checkout. The converter checks each debit and exact rational load. Omit `--check` to populate absent hint files. Native output needs fresh destinations. The shell example deliberately writes to a scratch directory.

~~~sh
Q=$(realpath ../ogi-phylo-results/atg-reach.AOhb4FEy)
BIN="$Q/final/install/bin/larch3"
python -B docs/atg/reach_diversity.py "$Q" --check --final-d7 --results final --audit "$BIN"
D=$(mktemp -d)
for n in d2 d7 d8; do
  F="$Q/diversity/final/$n"
  H="$Q/diversity/hints/$n"
  if test "$n" = d7; then H="$Q/diversity/closing/$n"; fi
  "$BIN" joint --widen-counter "$F/source.pb" "$F/prior.txt" "$D/$n.txt" \
      16 24000 0 160000000000 4294967296 440000 \
      --bank-out "$D/$n.bank" --bank-in "$H/bank.txt" --warm "$H/warm.txt" \
      --converge --points "$F/points.txt"
  cmp "$D/$n.bank" "$H/bank.txt"
  cmp "$D/$n.txt" "$F/proof.txt"
done
~~~

For a discovery run use the corresponding directory in the first table as F, its `base.txt` as the input bank, and replace the warm option by the `--diversity` arguments recorded in `options`. The two executable hashes appear in the [build manifest](../../../ogi-phylo-results/atg-reach.AOhb4FEy/final/BINARIES.sha256).
