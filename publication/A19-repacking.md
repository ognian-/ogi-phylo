# A19 · d10 projected rows and disjoint split search

The supplemental calculation reduces the A18 upper cover from **7.371241 × 10^591** to **4.812045 × 10^569** possible trees at score 628, a factor of **1.532 × 10^22**. Its largest estimated chart falls by a factor of **663.7**. The residual still contains 199 signed domains across 21 boxes. **The score interval stays 628–629.** These are counts of all named binary refinements satisfying the retained clade decisions. A qualifying tree must belong to this set, and many counted trees may cost more. The score-629 construction is separate.

The [two-history continuation](A19-pressure.md#intersecting-two-search-histories) starts from these verified controls and takes the overall cover further.

[Exact totals](A19-B19/d10-repack.tsv) · [134-box ledger](A19-B19/d10-repack-frontier.tsv) · [Research archive](../../ogi-phylo-results/larch3-A19-B19.eMcgLgLA/repacking/)

## From a weighted block to a named cut

The [independent pressure check](../tests/topology_family/a19_repack.py) starts at the 2,231 signed A18 pieces. It authenticates the R21 proof, rebuilds all 151 positive hybrid terms, and checks their unrounded objective 62,700,003,362/100,000,000. For tree cost at most 628 the unused numerator is 99,996,638. An impossible perfect single-site projection consumes residual site capacity and raises any positive slack on paid rows. A block whose unit-coefficient row equals the observed projected state count minus one after restoring singleton floors has a further test.

A tight block must connect all its observed projected genotypes by a spanning tree of Hamming-one edges. Removing one edge identifies a clade oriented away from the reference. Each alternative retains all such clades jointly. A forbidden cut or crossing with a required clade eliminates that alternative. If none survive, the row must spend at least one unit of slack. Take the **maximum** of this and its site-based slack before multiplying by the row weight. A still undecided block too expensive to loosen must be tight. Require every cut common to its surviving trees. Contradictions or strictly overspent budgets exclude the domain. After learning new clades, recompute from the original rows.

The [five controls](A19-B19/d10-repack-pressure.tsv) include graph bridges, the A19 planning pilot and its fixed point, then the larger family and its fixed point. An integer Laplacian cofactor admits five more graphs at 5,000 actual trees than the former edge-subset limit. These include two cases with different trees inducing identical proper cuts after trivial clades drop out. The 47-family fixed point retains 65.033% of A18. It excludes 285 pieces by budget and 64 by crossing and narrows 475 more. At most three evaluations per piece suffice on this panel. The one-pass 42-family arm matches the pilot and its closest strict failure, 716,419/100,000,000 above budget on 96/52.

## Repacking outside the paid support

[Pricing stages](A19-B19/d10-repack-bank.tsv) · [Same first 64 addresses](A19-B19/d10-repack-panel.tsv) · [Reusable premises](A19-B19/d10-repack-cores.tsv)

The search uses 180 informative partitions on the tips and reference. Identical partitions admit the same site excess on each topology by relabeling states. Their objective coefficients retain all 199 physical site copies. A site with at most one repeated state can always attain its floor by assigning that state to every internal vertex. A projected component tree all of whose cuts are required also certifies zero excess, because labeling the nested components realizes the site on every binary refinement.

1. Refit the 151 paid R21 rows on each fixed-point survivor. This closes 79 of 1,882.
2. Admit all 2,478 original weighted terms, including unused terms individually checked in the [R21 bank verifier](../src/topology_certify_verify_banks.cpp). This closes 1,730 further domains. Conditioning and refitting an existing bank produced most of the exclusions.
3. For each compatible multistate pair, enumerate simultaneous perfect component maps. A small set of signed literals hitting every joint map proves at least one unit of excess across the pair. Both minimum hitting sets and deletion found 33 one-literal proofs with 5,740 reuses. The same ban on 196/193 suffices for pairs 624/656 and 588/656. Pair-only prices excluded no additional domains. The cache experiment measured proof sharing after scanning the pairs.
4. Add 2,341 projected graphs from incompatible pairs and selected supports of three to five sites. Use their distinct-state floor even when the pair already requires excess. A failed tightness test now demands **another** change. Enumerate at most 500 spanning trees per graph, falling back to bridges on overflow. A disconnected graph also rules out tightness. This stage closes 17 more domains.

Every level is tried on the first 64 addresses by decreasing mass. Their strict counts are 0, 51, 51 and 52 respectively. For later addresses stop on first strict exclusion. The total ledger is cumulative. The [generator](../tests/topology_family/a19_repack_fit.py) uses a warm linear programming basis per menu. Floating point proposes weights only. The [checker](../tests/topology_family/a19_repack_check.py) restores each integer inequality under the named assumptions, shifts by established site floors, and checks the common denominator and every site capacity with integers. A non-strict price leaves the domain open.

## Stalls and split experiments

On the 56 unresolved domains, 210,673 pairwise-compatible triples of multistate sites admitted joint projections. Four [cut controls](A19-B19/d10-repack-cuts.tsv) each received up to 24 extra rows per address. The search found 56 triangle covers, 22 parity cuts, 33 rounded cuts and 33 directed residue cuts. None closed a whole domain. The [directed construction](../tests/topology_family/a19_repack_cuts.py) uses the Campaign 35 residue cost. Write each integral row with a nonnegative integer slack. Multiply by integer weights and shift excess variables by their known lower bounds. For right side residue r modulo d, the shortest directed cost to t is

\[
f(t)=\min\{(t\bmod d)(d-r), ((-t)\bmod d)r\}.
\]

Subadditivity bounds the sum of the coefficient costs times the shifted variables and slacks below by r(d−r). Substitute the original rows back for their slacks. Every cut receives a fresh nonnegative packing check.

[Physical split search](A19-B19/d10-repack-branches.tsv) had a larger effect. Rank all two-sided component cuts by the exact size of the presence branch in the current signed domain. Test their joint absence. Use prefix bisection and recursive interval deletion to reduce the disjunction. Every successful deletion has a fresh strict receipt. Reprice each nonempty first-presence child with all preceding cuts forbidden. This logs both the rejected absence alternative and the disjoint presence cases. Failure to prove an omission leaves the previous domain intact.

| Wave | Parents visited | Marginals counted | Signed tests | Outgoing pieces | Fraction of previous count |
|---|---:|---:|---:|---:|---:|
| 1 | 56 | 6,098 | 815 | 82 | 2.85021 × 10^-11 |
| 2 | 64 | 6,915 | 1,482 | 179 | 6.13152 × 10^-8 |
| 3 | 24 | 2,627 | 465 | 199 | 4.08038 × 10^-4 |

Waves two and three target decreasing mass with address tie breaks, carrying the exterior unchanged. The third was an extension after inspecting wave two. The controls compare matched opportunities or row caps. The branch and cut campaigns used different work budgets, so their gains do not establish relative efficiency per unit of work. Recorded simplex pivots measure proposal work and are not proof premises. Next, target the still-heavy cases in boxes 43–46 and separately prioritize the chart in box 57.

## When pairs started to matter

The [ablation](A19-B19/d10-repack-ablation.tsv) tracks how the value of the pair rows changed with the signed domain. Positive conditional pair weights appear in 12 of the initial 3,933 fits, nine in wave one, 17 in wave two and 46 in wave three. Holding every multiplier and denominator fixed, dropping the positive conditional perfect-pair contributions invalidates no strict price before the third wave. In wave three 14 of the 25 strict prices using them cease to be strict. All 14 were interval-deletion tests and all positive pair terms there involved site 335.

For each such signed trial a fresh fit withheld all 1,037 conditional perfect-pair rows while retaining graph tests and previous signed decisions. An exact rational primal point cost at most 628 and passed every remaining inequality. Each point still passes after restoring every conditional pair except 30/335, 66/335 and 335/624. This rules out strict separation by reweighting that reduced LP alone. These exploratory post-selection diagnostics do not establish physical realizability at 628 or whether another branch policy could reach the same cover.

## Reproduction

The supplemental verifier uses Python integers and the existing Larch3 audit modules. It assumes the earlier verified R21 proof and disjoint A18 ledger. Rebuild the five pressure panels and check the frozen solver proposals from the research checkout with

~~~sh
tests/topology_family/a19_repack.sh /tmp/a19-prices-new ../ogi-phylo-results
~~~

For fresh numerical proposals set `A19_REFIT=1` and `A19_FIT_PYTHON` to an interpreter with SciPy 1.17.1 and NumPy 2.4.6. The generator uses SciPy's bundled HiGHS interface and a single solver thread. Choice of basis can affect proposal bytes. The [stable hashes](A19-B19/d10-repack.sha256) include proposal fields. This is a separate Python research extension beyond the native pressure pass. No numerical library is linked into Larch3.

The staged run includes integer replay and seven mutation controls. A redundant root path field in the cut pilot was removed to match its header before replay. The scripts use the corrected schema. The three waves used the same menu, restarting the solver basis before wave three. A second full numerical refit from an empty directory has not been run.
