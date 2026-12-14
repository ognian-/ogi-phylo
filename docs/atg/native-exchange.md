# Bounded named-clade exchange in Larch3

[Native API](../../src/larch3_plateau_exchange.hpp) · [Solver](../../src/larch3_plateau_exchange.cpp) · [Tests and driver](../../tests/larch3_plateau/exchange.cpp) · [Method and contact experiment](paired-clades.md) · [Public replay](../../../ogi-phylo-results/atg-ab.AcpRA1PF/exchange/)

**The public native driver recovered both Startmat totals, 59,412 and 59,409, with actual UA 1.** Each run used frozen inputs. The first combined the 59,416 path result, historical graft DAG and 59,434 portfolio. The second used the three published single-arm offers and their original 59,412 parent. That parent and the first native output can have different topologies at the same score.

| Donors | Verified TOTAL | Products evaluated | Rows admitted | Peak width | Peak bytes¹ | Wall seconds² |
|---|---:|---:|---:|---:|---:|---:|
| [F + H + B](../../../ogi-phylo-results/atg-ab.AcpRA1PF/exchange/FHB/result.json) | 59,412 | 38,857 | 64,868 | 4 | 213,671,260 | 30.85 |
| [Four-tree portfolio](../../../ogi-phylo-results/atg-ab.AcpRA1PF/exchange/portfolio/result.json) | 59,409 | 12,380 | 45,411 | 2 | 140,286,956 | 28.12 |
| [Fresh d4 pair](../../../ogi-phylo-results/atg-ab.AcpRA1PF/exchange/d4pair/result.json) | 14,240 | 1,099 | 2,058 | 2 | 43,464,061 | 0.66 |
| [Fresh d3 pair](../../../ogi-phylo-results/atg-ab.AcpRA1PF/exchange/d3pair/result.json) | 9,365 | 990 | 1,659 | 2 | 20,574,660 | 0.46 |

¹ Sum of peak owned allocations across four domains, excluding separately capped file mappings. Rows count admissions, including those subsequently dominated. Width is the largest live frontier of one named cover.

² Single runs under concurrent load. Includes loading, chart, materialization, independent reassignment, validation and saving. Excludes production of donors. The [final public rerun](../../../ogi-phylo-results/atg-ab.AcpRA1PF/exchange/summary.tsv) reproduced all 16 repeated witnesses byte for byte. Timings varied.

Replacing the original 59,412 parent with the first native output and keeping the same three frozen offers [still reaches 59,409](../../../ogi-phylo-results/atg-ab.AcpRA1PF/exchange/chain/result.json). The three offers were generated on the earlier parent. This tests transfer between tied trees. A [nine-input union](../../../ogi-phylo-results/atg-ab.AcpRA1PF/exchange/union-all/result.json) including the 59,409 result did not improve further.

The fresh d4 pair improves on 14,242 and 14,241. Ordinary stored merge already achieves 14,240. Both fresh d3 inputs cost 9,365. Adding every intermediate in the two runs changes neither result. All ten broader [d1–d10 pools](../../../ogi-phylo-results/atg-d-series.LJznLdHb/exchange/summary.tsv), 276 distinct files counted within datasets, match the historical scores. There is no evidence for adding exchange to every search by default.

## Implementation boundary

The first input must be an ordinary native TREE with at least two tips. It supplies reference identity, sequence, ordered sample aliases, names and observed states. Up to 63 further TREEs or DAGs may contribute. Validate every donor including unused alternatives. Match sorted primary names and compare the other observations exactly. Reject internal unary productions, overlapping slots and alternatives disagreeing on a slot's named cover.

Intern named covers by exact sorted leaf ranks after hash lookup. Each production is one whole partition copied from an input. An admissible child is any production on the complete required set of names. Choosing across covers enlarges the language. This is a candidate generator for the live owner. The new family has no authority over the stored Source optimum or the unrestricted lower bound.

Use one sparse response per common topology over original positions with a scalar cost and reference-relative deviations from singleton masks. A universally cheaper response can dominate another at every possible concrete parent assignment. Before evaluating products above 128, compute lower and upper vote counts over each sibling pool. A base whose guaranteed count beats every rival's possible count is fixed. Group each slot on its remaining masks and retain the least adjusted cost. Then recompute the ordinary join from those original rows. This sufficient vote test may leave more combinations than the pairwise margin test in the Python probe. Neither test compromises correctness. Ties need only one backpointer. The native implementation has no secondary optimization of contact count.

Default limits are one million evaluated products, one million admitted rows, width 4,096, 60 billion metered work units and 2 GiB of owned memory. The work counter includes input bytes, cover preparation, profile operations and publication work. File mappings and output are capped separately at 512 MiB per file. Each input has at most 200,000 nodes, 400,000 edges and one million original positions. Memory is divided 1:2:1:1 across the incumbent, scratch, staging and output. Cancellation and the monotonic deadline are cooperative. Long individual validation or scoring phases can outlast the deadline. The final save follows a fresh check and uses an exclusive atomic destination.

Traceback reconstructs the whole root connector using the incumbent's original tips. Independent assignment, native verification, literal transition counts and observed states must agree before publication. A successful output may be tied. Admission stays with the owner. Caps, invalid inputs or a discrepancy leave the destination unpublished.

## Standalone check

With a release build containing `test_plateau_exchange`, run from the checkout. The zero-argument test covers a strict improvement checked against exhaustive ancestral assignments, an exclusive destination, mismatched observation and reference cases, capped calls, repeated donors, and two 256-tuple products. The forced case reduces to one root join. The unforced control requires the full product under this implementation.

```bash
R=../ogi-phylo-results
D="$R/atg-native.BSPHH5Oj"
out=$(mktemp -d)
driver=build/test_plateau_exchange
"$driver"
"$driver" --out "$out/fhb.pb" "$D"/host/record-far/verify/witness.pb \
    "$R"/startmat-hamming-one.js9vnYuf/historical-best-graft-source-union/source.pb \
    "$D"/donors/both-combined/witness.pb
"$driver" --out "$out/portfolio.pb" \
    "$D"/alternate/round-1/{current-pairs,current-portfolio,wide-portfolio}.pb \
    "$D"/donors/clade-all/verify/witness.pb
```
