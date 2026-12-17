# d10 path witnesses as reusable inequalities

The 92-row supplement passed native v6 replay and independent arithmetic audit on the original 467 leaves. **The unrestricted bracket remains 628–629.** These rows remove 52 of 58 E4 vectors and 2,081 of 3,576 sampled E5–E8 vectors in the prior residual panels. None of those vectors is a verified tree. Rejecting a panel does not exhaust the unrestricted search.

The evidence root is `../ogi-phylo-results/atg-horizons.MyeWrJQf`, denoted H below. `H/paths/all92` contains source.pb, proof.txt, replay.json and audit.json. The proof SHA-256 is `539914e43e72a452cc2f20daebf0fed2e4be9e848f45f0aafc196c87244d06c0`. Native verification consumed 10,191,098,762 work units and peaked at 35,093,959 bytes. The arithmetic audit covered 5,052 rows. Both the 81-row collection and this extension preserve the old leaf payments. The 11 additional E5-derived inequalities are optional.

## Forced equalities and path prices

For site j let fⱼ be its distinct observed state count minus one, including the reference, and xⱼ its excess score over fⱼ. For a checked unit projection U with excess lower bound bᵤ, write gᵤ = ∑(xⱼ for j in U) − bᵤ. For singleton premises bᵤ = 0. Every tree has nonnegative integer slacks.

When gᵤ = 0, terminals with identical projected words have a constant U-path. To see why, contract equal projected labels on adjacent vertices. If an observed word occurs in disconnected regions, identify those vertices and take a spanning tree of the quotient. This deletes a positive edge and preserves the observed words, contradicting the projection lower bound. Reattach terminal copies at zero cost and refine vertices if needed. This argument uses a valid unrestricted projection bound and permits unobserved internal words.

Union these constant paths separately at each site. Whenever the endpoints a,b are joined at a site with letter A, every forced constant path with a different letter at that site avoids a–b. Connect such avoiding paths across sites via common terminals. A connected subgraph of a tree contains the path between any two of its vertices. Hence c–d avoids a–b whenever c,d join in this second union. Either orientation suffices for each pair.

A packing of d mutually disjoint paths with endpoints differing at site j forces d changes if all its premises bind. Put h = d − fⱼ > 0. Then

    xⱼ + h ∑ᵤ gᵤ ≥ h.

Indeed, a single nonzero integer slack already pays h. A stronger masked row assigns a subset Mᵤ of path indices to each premise. Every pair of paths must be separated using **only** premises whose masks touch that pair. On a given tree remove all paths touched by positive-slack premises. The rest remain pairwise separated. This gives a valid row with coefficient min(h, |Mᵤ|) on each gᵤ. If any coefficient was capped, that premise alone pays h whenever it fails.

## Minimization and independent checks

[The collector](horizons_paths.py) reconstructs 4,541 distinct usable unit projections and 312 nonconstant singletons from the prior receipt and source. It uses 298 observed terminals with reference 0. Sites are zero-based in the diagnostic JSON and one-based in the wire format. A support references the zero-based weight ordinal, independent of the hybrid insertion ordinal. Each diagnostic row includes its endpoints, supporting ordinals, singleton sites, integer coefficients and right side. Layer zero records the position in a pricing guide.

For the 47 old packings, prefer premises that bind frequently across the 47 guide assignments. A [rollback union forest](horizons_paths_core.cpp) removes recursively bisected blocks while retaining sufficiency. It shrank 1,466–2,309 eligible assumptions per witness to 1–12, using 381 occurrences overall, including 273 weight rows. E3 required 11, 10 and 12. Each final support list is inclusion-minimal under these implications for those fixed endpoints. Alternative endpoints, support orders or stronger implication rules could use fewer. Discovery took 6.25 process CPU seconds in this run with 6,430 closure checks and 290,664 support insertions. CPU timings here are descriptive and host speed varied.

[An independent Python reconstruction](horizons_paths_audit.py) checked all 2,847 pair separations and all 381 single deletions, then checked the [trace masks](horizons_branch_mask.py) using 1,558 distinct premise subsets across the 47 packings. It also checked the alternative masks and the 24 supplementary witnesses. The native checker reads only the original premises and the wire claims.

Two further constructions use all subsets of the short support lists.

* [Mask optimization](horizons_paths_masks.py) computes every separation graph under omitted premises. Whenever a pair first loses separation upon omitting a set F, at least one premise in F must assign its mask to one of the two paths. This condition is sufficient by monotonicity. Binary integer covering minimizes total mask charges, offering an additional all-paths choice at cost h per premise. The solver reported optimality for all 47. We recomputed separation for the exact masks, independently of any optimality assertion.
* [Unrestricted integer charges](horizons_paths_subset.py) use the surviving graph's maximum clique size ω(F). Impose ∑(cᵤ for u in F) ≥ d − max(fⱼ, ω(F)) for every omitted set F. The code checks every constraint after integer rounding. One fit minimizes total charge, another minimizes slack cost on the preceding root and historical branch guides. These two fits are offline diagnostics outside the native mask language.

| Same 47 packs | Total premise coefficients | E4 of 58 | Higher of 3,576 | Residual of 2,335 |
|---|---:|---:|---:|---:|
| Unmasked | 4,047 | 44 | 1,053 | 260 |
| Trace masks | 1,068 | 44 | 1,069 | 270 |
| Optimized masks | 606 | 44 | 1,134 | 273 |
| General charges, total | 549 | 44 | 1,124 | 263 |
| General charges, historical price | 549 | 44 | 1,080 | 273 |

The smallest aggregate coefficient does not guarantee broader transfer. Concentrating a charge on the one premise that changes can make a new assignment affordable. Five optimized masks complemented the incumbent and new E4 packing rows on 47 additional higher vectors.

## New witnesses and transfer

[Direct pricing](horizons_paths_direct.py) tests the active or decreased sites at each guide, requiring d = floor(xⱼ + fⱼ) + 1. For each terminal retain the k nearest terminals of another letter by full Hamming distance. [The bounded clique search](horizons_paths_direct.cpp) reuses the avoiding partition per endpoint pair across charged sites. Greedy coloring bounds clique size. Exhausted searches are inconclusive. The old fractional root gave three violated rows even with zero slack tolerance beyond numerical noise, best margin 0.00885548. At the stronger refit, site 612 admitted no four-path clique across all 3,432 contrasting pairs for tested premise slack thresholds through 0.1. Increasing to 0.25, 0.50 and 0.75 yielded three distinct claims. They added no integer exclusions on these panels. The [branch analysis](horizons_branch_grade.py) tracks their shared support roles.

The 68-row base uses the 47 trace masks, 18 repriced claims and the three site-612 claims. The 14 remaining E4 assignments guided a wider search with eight opponents per terminal and 10,000 clique visits per site, yielding ten distinct inequalities in 85.77 CPU seconds. Eight added coverage. The 81-row collection includes these eight and five improved masks. E4 ids 1, 18, 24, 39, 41, 49, 54 and 57 fell. Ids 12, 13, 34, 48, 52 and 53 remain under these inequalities alone. All six share decreases at sites 328, 543 and 612 and increases at 411, 459 and 495 using one-based site labels.

The final search used 64 E5 assignments from the frozen [roster](horizons_branch_roster.py) bearing the 411 increase and 543 and 612 decreases. Three opponents and 2,000 visits yielded 35 distinct claims in 93.41 CPU seconds. [The transfer check](horizons_paths_bonus.py) retained eleven via greedy coverage. These remove another 574 higher assignments. The diagnostic root and branch sweeps were kept separate from these targeted searches.

| Cumulative path menu | E3 of 3 | E4 of 58 | Higher of 3,576 | Residual of 2,335 | Test of 64 | Late of 128 |
|---|---:|---:|---:|---:|---:|---:|
| 68 | 3 | 44 | 1,247 | 373 | 8 | 18 |
| 81 | 3 | 52 | 1,507 | 580 | 17 | 23 |
| 92 | 3 | 52 | 2,081 | 1,125 | 28 | 46 |

Residual denotes prior higher vectors surviving earlier offline tests. Test is a seeded sample excluding the target E5 group and last 128 vectors. Late is the last 128 in archive order. Both are transfer diagnostics within d10, with related assignments. The generators did not use their labels for the E5 search. Row compression used the entire panel retrospectively. The script checks exact equality of the compressed and uncompressed exclusion vectors, so the 92-row performance also describes the full source menu. No transfer estimate for the compressed menu on independent new data follows from this comparison. Old claims can continue to serve within branch refits even when the unrestricted root barely moves.

## Reproduction

Run at repository root with the archived evidence available and the project research environment. The direct claims use the prior witness list, public receipt and frozen roster. Run into a fresh output directory to preserve the evidence. Rounding, LP tie order and compiler speed may affect proposal choices. The frozen receipt replay bypasses this search.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONPATH=docs/atg
A=$(realpath ../ogi-phylo-results)
J=$A/atg-reversals.kWiz1OWq
H=$A/atg-horizons.MyeWrJQf
T=$A/atg-repairs.F9LZ0XcE/signal/site629.txt
Z=$(mktemp -d)
for name in core direct; do
    g++ -std=c++20 -O3 -march=native -shared -fPIC docs/atg/horizons_paths_$name.cpp -o "$Z/$name.so"
done
python -B docs/atg/horizons_paths_test.py -v
python -B docs/atg/horizons_paths.py "$J" "$Z" "$T"
python -B docs/atg/horizons_paths_subset.py "$J" "$H" "$Z"
python -B docs/atg/horizons_paths_masks.py "$J" "$Z" main
python -B docs/atg/horizons_paths_audit.py "$J" "$T" "$Z/main.json" "$H/branch/masked.json" "$Z/main-min.json"

price_paths() {
    python -B docs/atg/horizons_paths_direct.py "$J" "$Z" "$T" "$@"
}
price_paths "$H/branch/main.npz" root --slack 0 .002 .01 .05 .1 --all
price_paths "$H/branch/hot.npz" hotlp --neighbors 2 --slack 0 .002
price_paths "$H/branch/strong.npz" strong612 --only 612 --neighbors 298 --slack 0 .002 .01 .05 .1 .25 .5 .75 --all
price_paths "$H/branch/live.points" live --neighbors 8 --fuel 10000
price_paths "$H/branch/e5.points" e5 --neighbors 3
python -B docs/atg/horizons_paths_bonus.py "$J" "$H" "$Z" "$T"
python -B docs/atg/horizons_paths_audit.py "$J" "$T" "$Z/bonus.json" "$Z/bonus5.json"
~~~

The frozen extended receipt can be rechecked directly with the commands below.

~~~sh
cat "$H/release/final-rows.txt" "$H/paths/bonus5.txt" | cmp - "$H/paths/all92.txt"
python -B docs/atg/horizons_issue.py "$J/branch/issued" "$H/paths/all92.txt" "$H/paths/all92" "$H/release/final/bin/larch3" --check
~~~
