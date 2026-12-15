# When does a common rooted shape pay for itself?

**Four of 200 panels gained one point from enforcing agreement on three shared tips.** Two of those four also beat the previously stronger of the ordinary and G4 lower bounds. The distinction matters. Two four-tip panels improved on one in 16 cases, but 12 of those gains were already available by splitting the paid blocks and ignoring agreement across the panels.

This is an exhaustive development study of the [archived G4 synthetic cohort](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/shape/README.md), using its original partitions. It supplies Python arithmetic checks on finite fixtures. It makes no new native certificate claim and changes no d-series record. The original instances favor triple conflicts. The expensive search used the same exhaustive score matrix that also supplies the optimum.

## Which part produced the gain?

Each original coordinate can pay once. The labels below refer to rooted binary shapes, with 3 possible configurations on three names and 15 on four. Each number counts cases. The last column takes the maximum of the method and the archived ordinary native lower. Equality to the independently enumerated optimum does not imply the archived run had an attaining witness.

| Pricing rule | Equals optimum alone | Beats ordinary native | Beats prior native + G4 maximum | Equals optimum with native |
|---|---:|---:|---:|---:|
| Independent block minima | 2 | 0 | 0 | 131 |
| Original G4 anchors | 73 | 11 | 0 | 136 |
| Best single triple | 73 | 11 | 0 | 136 |
| Different triples linked by a free four-tip factor | 74 | 12 | 1 | 136 |
| Best single four-tip panel | 90 | 21 | 10 | 142 |
| Two panels with independent minima | 93 | 23 | 13 | 143 |
| Two panels agreeing on their shared triple | 93 | 24 | 15 | 143 |

See [all outcomes](../../../ogi-phylo-results/atg-geometry.ymScrxGV/shapes/results.tsv) and [integer messages](../../../ogi-phylo-results/atg-geometry.ymScrxGV/shapes/messages.json). Rechoosing a single triple lifted G4 in nine cases. On the same triple price tables, assigning each block to one of the four triples displayed by a four-tip connector beat the best single triple in twelve cases. Only 033 beat the previous combined lower this way, from 46 to 47. Conditioning each block directly on four tips was stronger still, beating original G4 on 72 cases. Comparing these methods separates the information in a larger table from the effect of connecting smaller tables.

### A one-point example

[Case 010](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/shape/measured/synthetic/010/run/proof-000001/proof.txt) has eight paid blocks. Give blocks 2, 4, 6, 8 to tips (0,1,2,5) and the rest to (1,2,4,5), using zero-based tip ranks. Condition each side on the shared triple (1,2,5) in native order. Its three minima are (20,19,19) on the first side and (27,28,28) on the second. Independent minima give 46. Every common choice costs 47. With denominator 2, add (7,9,9) to the doubled first prices and subtract it from the doubled second prices. Every reweighted minimum is 47, yielding 94/2. The exact optimum is 48. Cases 034, 087 and 190 also gained one over the best independent pair. Only 010 and 190 exceeded the prior native + G4 maximum through this extra agreement.

## Why the arithmetic works

For any full rooted tree, restrictions agree on overlaps. For a common positive integer denominator, multiply the paid floors by that denominator, then add a signed integer message at one end of an edge and subtract the identical entry at the other. The actual tree sees total message zero. Minimizing each factor separately can only reduce the sum. Add the scaled singleton floors of unassigned sites and round up **once** after dividing. Rounding each factor separately fails even on two zero factors with opposite constant messages of magnitude one and denominator two.

The [replayer and optimizer](geo_shape.py) rebuild complete shape maps. On the star, sending each leaf's negative table moves the entire objective to the connector. On two neighboring factors with current restricted minima p and q, doubling the denominator and all messages and adding q−p on that edge equalizes both conditioned prices. A single step realizes the exact common-interface minimum on this pair. Repeated dyadic updates on a cycle give valid lower bounds without a convergence claim. Message vectors in JSON use recursive tree order, which on three ordered tips is bc|a, ab|c, ac|b.

The [unit fixtures](geo_shape_test.py) include the inconsistent preferences ab|c, ac|d, ad|b. Each pair can be displayed. All three cannot. With one free four-tip connector every isolated edge update starts with zero gain, while one full sweep proves 4/8 and hence one. Two free connectors sharing all three paid leaves form cycles and prove 48/64 in one sweep. Further checks cover 40 seeded pairs against exact five-tip enumeration, Sankoff scoring, exhaustive block assignment, tampering and signed rounding.

## Scope and reproduction

The archived inputs have 18 names, of which the first four to seven carry all departures from the reference. Deleting the other reference copies cannot increase cost. Reinserting them directly below the fixed reference by duplicating its state preserves cost and the foreground shapes. Multifurcations can be refined at zero extra cost in this unrestricted scoring problem. The [native G4 rules](NATIVE-G4.md) describe the distinction from a fixed grammar witness.

I checked source bytes and the named observation and reference digests, enumerated 568,740 rooted trees in total, and recomputed all 4,647 archived cells on 1,549 blocks and all 200 archived optima. Every block's conditional price is the minimum cost of its sites over full foreground trees displaying the chosen shape. The connector assignment search prunes only when the pointwise best possible completion cannot improve the incumbent. The two-panel search covers all pairs of four-tip sets overlapping on a triple and all 2,739,360 allocations of whole blocks to their sides. A single panel remains eligible throughout. The checker recomputes prices and verifies the selected signed certificates without rerunning allocation search. Rerunning the optimizer also reproduces the baseline columns and checks maximality in the stated menus.

Run from the checkout with NumPy and the adjacent results repository.

~~~sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/geo_shape_test.py -v
out=$(mktemp -d)
python3 -B docs/atg/geo_shape.py "$out"
python3 -B docs/atg/geo_shape.py "$out" --check
~~~

For a scalable follow-up, first retain four anchors and the same small projected leaf budget per block as G4, then use an independent enumerator to validate every table cell. Screen candidate overlaps by the exact common-triple gain and compare against allocating the same blocks to the same panels without agreement. These measurements favor testing the richer local prices before investing in larger cycles.
