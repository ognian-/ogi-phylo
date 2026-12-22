# B18 · Updating shared products and reconstructing what changed

[Exact counts](A18-B18/b18-updates.tsv) · [Work and peak bytes](A18-B18/b18-costs.tsv) · [SHA-256 pins](A18-B18/b18-hashes.tsv) · [B17 construction](B17-rectangles.md)

The [d10 paired-offer experiment](A18-B18/d10-accept-evolution.tsv) added 49,428 named splits to J. **98.30% of the resulting child pairs belong to entirely reusable split relations. Yet 214,468 states with unchanged immediate productions now generate different sets of trees.** Carrying their old counts forward would be unsafe. We can retain the products and refresh their values separately.

The [native update](../src/topology_family_rectangle_update.inc) recovered every old J tree and gained approximately $1.830479 \times 10^{120}$ named binary trees at score 629. The output has 545,964 states, 3,872,600 products, and the same 291,723 nontrivial clade numerators as a fresh compilation. The retained physical tree is identical across P → J and J → the enlarged J. Both transitions also supply a constructive witness outside the respective base. These are counts inside supplied grammars on one alignment. The experiment establishes neither global coverage nor a new score bound.

## What survives an edit

Let a key consist of the named clade, complete Fitch response and cost below that clade. The response is derived from the source observations. A tree determines its key even when competing grammars assign different row numbers. Both grammars must have unique keys and productive states reachable from their accepting roots.

1. Match keys in increasing span order. Check the first incoming pair to establish the target key. Each further production either matches an already checked base production under this correspondence or receives a fresh Fitch and coverage check. Duplicated keys or pairs are rejected.
2. For each parent key and unordered child split, count old pairs, target pairs and matches. Equality of all three establishes a bijection. This counts every old pair, including a pair whose child key disappeared. Transport the entire disjoint product cover of an equal relation and intern each transported child sum once. Rebuild a changed split with the B17 compiler. A row can reuse most of its splits even when one changed.
3. Certify containment in each direction by induction. All productions on one side must occur on the other, and both children of each pair must satisfy the same containment. This test is exact because a tree fixes its named root split and both child keys. Every production is productive. A missing pair or a failing child therefore supplies a counterexample. Import an inside value directly only under mutual containment.
4. For common trees the exact recurrence is
   $K_i = \sum_{(a,b)\in E_i^{\rm old} \cap E_i^{\rm new}} K_a K_b$.
   An absent key has value zero and a shared terminal has value one. With one-sided containment, take the smaller language's count directly. Only overlapping, incomparable states need the sum. Add the common counts over all accepting keys, then subtract from each total to get the two differences.
5. Rerun the exterior pass over the target product tape. A changed exterior can alter a support even when the entire interior language is unchanged.

A state with identical language must have the same immediate pairs, so every imported nonterminal count belongs to a reused row. Subtracting imported nonterminal counts from reused rows gives the number of hidden language changes above. For the enlarged J this is $483967 - (269796 - 297) = 214468$. Here all old trees survive, so every changed old language increases strictly. This affects 44.3% of the rows eligible for structural reuse.

## Measurements

W, S and R denote the two-founder wave, splice and reprice from A16. P is the pooled 121-founder closure. T is the independent A17 contact grammar and J the A17 joint reprice. A in the ledgers denotes the A18 `acceptance/J-full` reprice of the complete paired-offer menu. The W/S/R labels are local to this table.

| Edit | Pairs in reused splits | Unchanged rows with changed language | Fresh work | Marginal work | Work with cold base |
|---|---:|---:|---:|---:|---:|
| W → S | 26.60% | 2,194 | 25.94M | 27.04M | 32.58M |
| S → R | 41.65% | 3,755 | 32.08M | 32.08M | 49.87M |
| R → W | 72.71% | 1,852 | 7.60M | 8.64M | 31.22M |
| R → R | 100% | 0 | 32.08M | 28.77M | 51.35M |
| P → J | 85.56% | 245,720 | 6.472G | 5.367G | 10.851G |
| P → T | 80.37% | 219,407 | 6.069G | 6.226G | 11.710G |
| J → A | 98.30% | 214,468 | 6.631G | 5.240G | 10.966G |

The incremental pass on J → A saves **20.97%** of metered work once the base compiler is available. The command currently reconstructs the base from the original TSV at each invocation. Cold use costs more than compiling the target alone, and peak managed memory rises from 848 MB to 1,132 MB. Marginal work subtracts only base preparation, validation and compilation. It includes the full target scan, exact overlap, all witnesses, reverse pass and emission. Fresh work includes target validation and supports without the two-language comparison. These comparisons use deterministic work units, independent of host timing.

P → T is instructive. It retains about $6.00069 \times 10^{121}$ trees, loses $6.76930 \times 10^{121}$ and gains $1.70856 \times 10^{121}$, exactly matching the [independent quotient intersections](A17-B17/d10-accept-transitions.tsv). Despite reusing over 80% of the child pairs, the incremental pass takes 2.58% more work than a fresh target compilation. **331,581 states require nontrivial intersection sums.** For these states the current update accumulates products for each surviving pair. A promising next step is to evaluate a second value on each reused child sum, the sum of its members' intersection counts. Then a shared rectangle contributes to the intersection in a single multiplication. Changed relations would still use the explicit pair intersection.

## How much change does a clade reveal?

Draw a uniform named tree from each family. For families of sizes $B,N$ with intersection size $K$, the total variation distance between their distributions is $1-K/\max(B,N)$. Now keep only one uniformly sampled proper, nontrivial clade from the drawn tree. Every binary tree contributes exactly $n-2$ such clades. Writing $b_m,t_m$ for the two support numerators, the projected distance is

$$
\frac{\sum_m \max(0, B t_m - N b_m)}{B N (n-2)}.
$$

This projection can only reduce total variation. The [movement ledger](A18-B18/b18-movement.tsv) records both distances as exact rational numbers. Its last two columns count occurrences of newly supported clades and all proper clade occurrences among target-exclusive trees.

| Edit | Tree distance | Single-clade distance | New supported clades |
|---|---:|---:|---:|
| S → R | 99.782% | 2.862% | 0 |
| P → J | 22.309% | 0.2074% | 9,154 |
| P → T | 53.009% | 0.6802% | 1,272 |
| J → A | 1.1014% | 0.02819% | 24,714 |

S and R have exactly the same 9,231 supported clades despite nearly complete turnover under uniform tree sampling. In J → A, 24,714 new clades account for just 0.358% of all proper clade occurrences on the newly admitted trees. This quantifies the dilution from random local sampling. A predictor with access to the full support vector or a carefully selected rare clade could recover more signal.

An inexpensive next test would compare three observations sampled at the same internal node on each tree. Keep its span, its complete child split, or its child split and sibling span. Measure how much distance each reveals per byte and whether these differences predict the value of the next edit. The current numbers involve known families only.

## Native interface and verification

```bash
args=(--source "$tree" --rectangle-base "$old" --rectangles "$new" \
      --shared-sides --memory-mib 3072 --work 80000000000 --seconds 3600)
larch3 symbolic-topologies "${args[@]}" --out edit
larch3 verify-symbolic "${args[@]}" --result edit
```

The two inputs use the B17 expansion grammar format. The target tape, dictionary and supports remain usable independently. `rectangle-update.tsv` identifies the selected state, product number, member offsets and child IDs at each internal node, all zero-based. The lost tree uses the base tape, recreated by compiling the old grammar alone with `--shared-sides`. Other addresses use the target tape. Transporting a sum can preserve the original order of members, so a fresh compilation can permute offsets.

For a retained tree both children must have positive common counts. A difference witness descends on one exclusive child and picks any sibling, or uses arbitrary children of an absent pair. Each selected pair is located on the actual product tape. The native writer prices the tree independently, serializes it and reloads the literal mutations and named observations. `witness.pb` is a common tree if possible and otherwise an arbitrary target tree. `gained.pb` and `lost.pb` exist exactly when the corresponding difference is positive. Replay checks all addresses and artifacts.

The [four-tip regression](../tests/topology_family/b18_rectangles.cmake) exercises equal counts with changed languages, a changed grandchild below a reusable root, a completely disjoint edit, identity, tampering, malformed inputs and incomplete runs. The [research driver](../tests/topology_family/b18_rectangles.py) compares the full product relations with fresh compilation up to ordering and checks each support file against the independent acceptance analysis. It also recovers the named splits of every protobuf, scores the observed sequences, checks product addresses and recognizes each tree independently in both raw grammars.

```bash
python3 -B tests/topology_family/b18_rectangles.py /path/to/larch3 new-work \
  ../ogi-phylo-results/larch3-A18-B18.gDtsiCTc
```

The driver locates prior archives beside the supplied A18 directory. Set `A14_DATA` to their parent directory when reproducing A18 in scratch space.

[Archived results](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/rectangles/) include fresh compilations and replays. The next performance experiment should keep an immutable base in the search process and pass only changed relations from the repricer. Track three affected sets separately for products, interior languages and exterior contexts. A small edit to one set can have a much larger effect on the others.
