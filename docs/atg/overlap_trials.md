# Overlapping contacts under nested donor additions

[The generator](overlap_trials.py) creates a stress test for [delayed prediction](overlap_geometry.py) with persistent, named, jointly useful contacts. It prices complete parsimony trees. Its finite grammar makes contact identities and future measurements unusually clean. Predictive comparisons belong to the separate forecast study.

## What changes

Each founder has 45 named leaves in ten focal triplets, three context triplets and three anchor pairs. A triplet can resolve as $((a,b),c)$ or $((a,c),b)$. The source top has one child per group, with every triplet in its first state. Two initial donors have a different top with the contexts and anchors expanded to singleton tips. These donors supply both choices for every focal triplet under that second top. Only the first choice is installed at the corresponding slot under the source top. This leaves precisely ten missing parent-slot-child edges.

Three successive donors with the source top each install the second choice at a different context, leaving all focal contacts missing. The four observations are separate native loads of nested 3, 4, 5 and 6 tree inputs. Each shares the same tips, reference and focal slots. Donor order is fixed in advance. No branch decision uses a future price.

All 212 founders are retained. The PRNG seed uses the split and case ID. The 12 pilots, 120 training and 80 held founders share the construction but no trajectory. The delayed predictor sees two observed stages per example. The held evaluation has two forecast times per founder, with all ten possible conditioning contacts at each time. The 240 held transitions below include the initial transition used to form features.

## Why the contacts overlap

Each three-triplet site uses two randomly chosen DNA letters. On the source top, the 13 unaffected groups give seven reference votes and six contrary votes. The fixed-reference UA edge supplies another reference vote. Each of three variable triplets either abstains or votes for the contrary state, depending on its resolution. Write $z_i$ for the vote indicator. Apart from a site constant, the best parent cost is

$$
\min(2,z_1+z_2+z_3)=z_1+z_2+z_3-z_1z_2z_3.
$$

Focal votes equal the resolution bits. Context votes may be reversed. Sites sharing a focal pair and one context create a bonus that switches on or off as the context changes. Sites combining a focal contact and two contexts can change the singleton gain. Unary characters compensate the varying vote loads and give each admitted context a net improvement of at least one. Indeed, each forward vote can cost at most one per copy and reversing a vote cannot increase its cost. A latent random grouping biases which pairs share sites. Anchor columns favor the source top.

For fixed contexts, forcing a focal vector $x$ on that top gives cost $B-\sum_i d_i x_i-\sum_{i<j} w_{ij}x_ix_j$ with $w_{ij}\in\{0,1,2,3\}$ switching at most once per pair. This is a deliberately attractive model. The generator checks the context optimum and weight restrictions against enumerated scores. The competing top never tied or won on these inputs.

Let $C_i,C_{ij}$ be optional prices, allowing any subset of the listed rights, and $s_i=B-C_i$. The nonnegative interaction $I_{ij}=C_i+C_j-B-C_{ij}$ is symmetric. The directed conditional saving is $g(j\mid i)=C_i-C_{ij}=s_j+I_{ij}$. A conservative enabling arrow $i\to j$ requires $s_j=0$ and $g(j\mid i)>0$. Thus one-way links reflect unequal singleton opportunities. There is no antisymmetric pair bonus. A useful further control would permit reversed focal votes, competing roots and disappearing rights.

## Exact pricing and coverage

Four-state Sankoff scores include the fixed-reference UA edge. The script enumerates all $2^{10}$ installed combinations under the expanded top and $2^3(1+10+45)$ context and focal settings under the original top. This is 1,472 distinct trees per founder. Each coherent tree is scored across all sites before minimization. A root that cannot reach the focal rights has null singleton prices and no priced pairs.

| Split | Stages | Stages with any arrow | With a contact linked to ≥2 others | Linked to ≥3 | ≥3 strictly one-way neighbors | Arrows | One-way |
|---|---:|---:|---:|---:|---:|---:|---:|
| Pilot | 48 | 48 | 43 | 26 | 12 | 354 | 166 |
| Train | 480 | 472 | 427 | 256 | 112 | 3,640 | 1,458 |
| Held | 320 | 316 | 272 | 178 | 78 | 2,430 | 1,030 |

On held founders, 75/80 had overlap with at least two neighbors on multiple stages and one never had overlap. For 52/80 the **same** contact linked to at least three others on multiple stages. The arrow set changed on 232/240 transitions with 738 arrivals, 748 departures and 1,100 persisting arrows counted across adjacent pairs of stages. All 14,400 held pair prices were available. Of those, 2,033 had positive interaction and none had negative interaction.

The independent unscreened native measurements agreed on **848/848 snapshots**, including 8,480 singleton and 38,160 pair prices on the envelope, both roots' identities, availability, all reachable prices and signed and directed gains. Each initial access call used 340,621 to 1,053,615 charged units of its 5,000,000 allowance and at most 2,861,296 reported peak bytes. These figures exclude loading and admission of the donor grammar.

This design evaluates conditional prediction within a known family. It supplies no evidence for a global score bound, speedup, successful donor selection or gains on naturally evolving large grammars.

## Reproduction

The archived directory is `../ogi-phylo-results/atg-obligation.yy1eJD1n/overlap`. The reference run used Python 3.14.10 and NumPy 2.5.5. From the repository root, run the following with a fresh output directory.

```bash
out=$(mktemp -d)
exe=../ogi-phylo-results/atg-directed-native.3Ugjqv0r/final/install/bin/larch3
python3 -B docs/atg/overlap_trials.py "$out" all
python3 -B docs/atg/overlap_trials.py "$out" native "$exe"
python3 -B docs/atg/overlap_trials.py "$out" verify
```

The `all` and `verify` steps can also recheck archived data in place. `series.jsonl` concatenates the three splits in order. Its SHA-256 is `d02c21f9377af72ea7b5512105353e45562d09249cf2e8512cb47e4abe0c8f05`. Contact and slot names are founder-local. The optional pair field stores zero-based indices into the stage's contacts. The native run pins its executable, retains each literal input, ledger and initial unscreened access trace, and discards temporary run directories. The short wall allowance excludes the 16-second minimum search slice. The single unit of proof work deliberately leaves the global interval unresolved. Exit 3 is expected. Verification requires a complete initial measurement, checked observation and reference hashes, all donor admissions, unambiguous lineage identities, exact root and envelope curves and every singleton, pair, signed interaction and directed saving. The ledger contains transient paths and timings. Use `native.tsv` for the diagnostic comparison.
