# Which proof ingredients changed the d-series records?

[Verified intervals and owners](adapt_intervals.tsv) · [Earlier records](diverge_intervals.tsv) · [Replay driver](adapt_records.py) · [All replay results](../../../ogi-phylo-results/atg-adapt.WyorJsxv/records/receipts.json)

**The strongest verified global lower bounds rose by seven points on d1 and by three each on d3 and d4.** All three have new version 5 receipts. The verifier uses the original named observations, unit costs, free internal states and fixed reference. The upper endpoints are the best earlier verified trees. This study did not run another d-series tree search.

| Dataset | Verified tree | Prior global LB | New global LB | Gain | Gap |
|---|---:|---:|---:|---:|---:|
| d1 | 11,870 | 10,999 | [11,006](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/long-d1/d1/checked.json) | +7 | 864 |
| d2 | 493 | 490 | 490 | 0 | 3 |
| d3 | 9,364 | 7,931 | [7,934](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/long-d3/d3/checked.json) | +3 | 1,430 |
| d4 | 14,229 | 11,039 | [11,042](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/long-d4/d4/checked.json) | +3 | 3,187 |
| d5 | 392 | 392 | 392 | 0 | **0** |
| d6 | 853 | 839 | 839 | 0 | 14 |
| d7 | 4,247 | 4,208 | 4,208 | 0 | 39 |
| d8 | 2,217 | 2,213 | 2,213 | 0 | 4 |
| d9 | 1,770 | 1,770 | 1,770 | 0 | **0** |
| d10 | 629 | 604 | 604 | 0 | 25 |

The [baseline check](diverge_records.py) reopens the strongest receipt and tree for every case and checks the published digests, replay work, reference, observation identity, scope and score. This matters for d7 and d8 where the strongest proof holder has a worse upper endpoint. The [native verifier](../../src/topology_certify_verify.cpp) checks the entire proposed certificate in a fresh process. An [independent calculation](response_proof.py) reconstructs the new hybrid terms from the verified premises, including the Sankoff debit for every projected topology, nullities, negative bridge coefficients, cuts and exact fractional allocation. Ties leave the previous record intact.

## Pair witnesses and integer closure

For a triangle of sites with pairwise conflict, let $x_i$ be integer excess over the distinct-state floor at site $i$. Each edge certifies $x_i+x_j\ge 1$ on a small set of named observations. Add the three inequalities, divide by two and round up. The resulting row requires $x_i+x_j+x_k\ge 2$. The pairs can have different sets of named witnesses. Original site coordinates link them. After rounding, the entire row consumes one unit of each of the three sites per unit of mass. It competes with the other paid proof ingredients through the same capacity checks.

The [five-pass full-face experiment](adapt_face.md) established exact LP ceilings matching the previous endpoints on 15,519 adaptive shape proposals added to the historical banks. The [spread pricing](adapt_separate.md) and [conflict searches](adapt_pack.md) then used different ways of exposing an old optimum's weak coordinates. The former produced a minimal complementary triple of shape rows on d1. The latter deliberately introduced cheap pair witnesses for subsequent cuts, including witnesses that were never paid directly.

### Holding the selected support fixed

We [reoptimized](adapt_ablate.py) the historical constraints and the five-pass adaptive shape pool after restoring just the missing primitive pairs in each winning long-run receipt. We then restored its new triangles. Existing historical cuts remained in both stages. Every entry below gives the **ceiling of an exact LP optimum** on that finite bank. An exact packing and a nonnegative rational price vector satisfying every inequality gave equal objectives at both stages. Only the complete winning receipts are being used to update the global records.

| Bank | Initial | Added pairs | With pairs | Added triangles | With triangles | Exact final objective |
|---|---:|---:|---:|---:|---:|---:|
| [d1](../../../ogi-phylo-results/atg-adapt.WyorJsxv/ablate-final/d1/stages.tsv) | 10,999 | 125 | 11,002 | 23 | **11,006** | 187089/17 |
| [d3](../../../ogi-phylo-results/atg-adapt.WyorJsxv/ablate-d3/d3/stages.tsv) | 7,931 | 68 | 7,931 | 17 | **7,934** | 1748958453/220450 |
| [d4](../../../ogi-phylo-results/atg-adapt.WyorJsxv/ablate-final/d4/stages.tsv) | 11,039 | 31 | 11,040 | 12 | **11,042** | 3113695/282 |

**Nine of the thirteen additional rounded points appeared when restoring triangle cuts.** On d3 the pairs alone reached about 7,930.976, just short of an improvement. The triangles raised the rational objective to about 7,933.583. Each earlier rounded point had to be earned again from the same ledger. A different choice of pool or ordering could change the attribution.

A separate [d3 merged-pool control](../../../ogi-phylo-results/atg-adapt.WyorJsxv/ablate-final/d3/stages.tsv) reached 7,931 after adaptive and spread pricing, 7,932 with 28 more pairs and 7,933 with six triangles. Six other cuts bought fractional margin at the same rounded objective. In this treatment the triangle stage has a tight rounded sandwich. The rational packing and dual need not agree exactly. The stronger 15-pass receipt above wins on the historical standard.

### Other datasets and cost

The [transfer sweep](adapt_transfer.py) repriced all underpaid pair conflicts and up to 2,500 violated triangles per pass on the other five open structural panels. It started with the older mixed incidence seeds. Their [final proposal floors](../../../ogi-phylo-results/atg-adapt.WyorJsxv/transfer.log) were 488, 838, 4,202, 2,206 and 602 on d2, d6, d7, d8 and d10, respectively. All fell short of the published records, so none was promoted. The traces describe these particular starting banks and a limited search. They do not prove a ceiling for stronger banks. The already exact d5 and d9 only needed replay.

The winning d1, d3 and d4 searches used 12, 15 and 18 passes and different price initializations. The endpoint improvements are verified. No equal-work speedup follows. Generating new rows and solving LPs uses research code in Python and an untrusted native pricing helper. All published proof arithmetic is accepted by the existing native shared-shape verifier. No change to proof semantics was required.

## Reproduction

Run from the checkout with the companion research archives. The first command checks the old receipts, the new candidates and the exact records against the committed table. The other commands reconstruct the ablations and transfer study from saved inputs. Use an empty output directory. The [face](adapt_face.md), [alternative prices](adapt_separate.md) and [integer packing](adapt_pack.md) reports give the discovery commands.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=../ogi-phylo-results/atg-adapt.WyorJsxv
B="$A/final/install/bin/larch3"
D=$(mktemp -d)
python3 -B docs/atg/adapt_records.py "$A" "$D/check" "$B" --check
python3 -B docs/atg/adapt_ablate.py "$A" "$D/long" \
    "$A/pack/long-d1/d1/round-11.json" "$A/pack/long-d3/d3/round-14.json" \
    "$A/pack/long-d4/d4/round-17.json"
python3 -B docs/atg/adapt_ablate.py "$A" "$D/union" "$A/pack/union/d3/round-1.json" --spread 2
python3 -B docs/atg/adapt_transfer.py "$D/transfer" "$B"
~~~
