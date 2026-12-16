# Paying for a shared topology through the original sites

[Fresh-process tests](../../tests/topology_certify/shape_cli.py) · [Independent arithmetic](response_proof.py) · [Paired study](response_proof_panel.py) · [Study archive](../../../ogi-phylo-results/atg-response.ipIBLdJA/proof/final/)

**Joint C3/G4 matched the enumerated minima on all 133 eligible historical fixtures.** This closes the five remaining differences between the earlier proof endpoints and the synthetic optima. These data have exceptionally small supports. The nine-name test below separately shows a gain even when no individual seven-tip projection suffices.

## A test where the joint proof is stronger

In the [nine-name fixture](../../tests/topology_certify/shape_cli.py), three names vary only on the first two sites and six vary only on the other eight. Independent Sankoff enumeration on these two groups gives minima of 3 and 14. Restricting any full tree to either group and the fixed reference bounds the score on its sites from below. Joining the two optimal trees realizes the sum of 17. The test supplies that tree as a witness to the native verifier.

C3 widening from the selected short structural receipt gives 16. A single projection of at most seven named tips with singleton corrections has a ceiling of 16. Any such choice omits a name from at least one group. Removing any one member of a group loses at least one point, even after charging for states that disappeared. Further restrictions cannot increase the projected excess. The two restricted optimal subtrees can be joined as before, giving an upper bound on the achievable projection value. Projecting on all six names in the second group plus one member of the first attains 16 after adding the full singleton costs.

A structural bridge on sites 1 and 2 pays one additional unit above the baseline. A shared-shape row on ranks 3 through 8 and sites 3 through 10 pays six additional units. These rows have disjoint site charges, so 10 + 1 + 6 = 17 is valid. The test verifies this explicit packing and also requires native discovery to reach 17. Another test overdraws the first two sites using both a bridge and a shape row, with a numerically correct sum still below the original bound. The verifier must reject the entire claim. It also checks equal half-payments and a rounded cut whose primitive ingredients have zero direct mass.

## Why subtracting the projected singleton matters

Consider six named observations AC, GG, CA, CC, AA and TT with reference AA. Ranks 0, 2, 3 and 4 retain only A and C. The singleton total on the full observations is 6. The four selected tips have a singleton total of 2 and a minimum joint score of 3. Taking the maximum of the full singleton total and the projected score would give only 6. Charging for the **projected excess** gives 6 + (3 − 2) = 7, matching enumeration of the six-tip optimum.

For a fixed site on a fully labeled tree, form a connected graph with states as vertices and observed changes as edges. Grow a forest from the states retained by the projection, including the reference. Map each other state to its forest root. Every forest edge becomes constant and no formerly constant edge becomes a change. At least one edge was removed per omitted observed state. Restricting to the selected tips and suppressing degree-two vertices can only reduce the cost further. This proves monotonicity of excess above the corresponding distinct-state floor. Every site uses the same restricted topology, even though its state contraction can differ. This is what permits minimizing the sum of weighted excesses over one common topology.

## Comparing the native searches

The [archived G4 panel](diverge_quartet.md) has 200 fixtures with externally enumerated optima. Every fixture has 18 names, of which only four through seven can deviate from the reference. The remaining names can be restored at zero cost. This special feature makes the panel useful for checking the complete projection rule. Large biological instances typically have many more distinct profiles.

The [driver](response_proof_panel.py) checks observation and reference identity through the original verified source and witness, reloads the same bytes across modes and invokes a fresh native process for every proof. All modes use projection width six for incidence search, 20,000 groups per pass and three discovery passes. Each command receives a cap of two billion metered work units, 256 MiB and 300 seconds. A separate fresh verification follows every publication. The tables report the producer and external verifier costs separately. The independent Python audit is additional.

* **Control** runs C3 widening alone.
* **Sampled** uses the first shared-shape build. It scores selected rank subsets and greedily constructs site weights from prices. It enumerates small rank families when the panel budget permits.
* **Joint** adds the complete projection rule. If the selected informative sites fit into 64 coordinates and at most the requested number of distinct nonreference profiles, take one representative per such profile, pad with other named ranks as needed and price the entire support with unit site weights. The solver still checks the exact packing.
* **Full** uses the same final executable and requests one seven-tip panel per pass. This isolates the value of avoiding the smaller panels on inputs that can be represented exactly.

The qualifying historical cohort contains 133 ordinary structural receipts. All 67 remaining original receipts already attained their enumerated minima and had no structural blocks. On those 67 we separately tried shorter producers at work limits of 50,000, 100,000, 200,000, 30,000 and 20,000, taking the first independently verified structural receipt. This supplied 65 sensitivity cases. Cases 036 and 042 had no eligible start in that sequence. Their already exact prior receipts remain separate. A short receipt supplies no gain over the historical record.

### Results

[Matched totals](../../../ogi-phylo-results/atg-response.ipIBLdJA/proof/final/summary.tsv) · [Per-case evidence](../../../ogi-phylo-results/atg-response.ipIBLdJA/proof/final/results.tsv) · [Reproduction hashes](../../../ogi-phylo-results/atg-response.ipIBLdJA/proof/final/manifest.json)

| Historical structural inputs | At optimum / 133 | Wins over C3 | Points over C3 | With earlier evidence | Work in billions | Extra verification in billions |
|---|---:|---:|---:|---:|---:|---:|
| Control | 64 | 0 | 0 | 128 | 4.450 | 2.094 |
| Sampled | 112 | 61 | 85 | 130 | 7.572 | 2.182 |
| Joint | 133 | 69 | 114 | 133 | 5.726 | 2.203 |
| Full | 133 | 69 | 114 | 133 | 4.714 | 2.226 |

The [old G4 comparison](diverge_quartet.md) matched 195 of 200 optima after pooling earlier evidence. The two final modes each raised the five outstanding lower bounds, going from 47 to 49 on 006, 48 to 49 on 033, 33 to 34 on 059, 31 to 32 on 099 and 39 to 40 on 189. Combining by maximum with the previously exact originals now accounts for **200 of 200 synthetic optima**. Equality here is measured against external enumeration. Only 12 of the 132 joint publications in the original group also contained a verified upper bound at that minimum.

The sampled mode illustrates the benefit of the common ledger. On [033](../../../ogi-phylo-results/atg-response.ipIBLdJA/proof/final/033/sampled.txt) it used a divisor-three cut over three ordinary weighted rows and five shape rows. All eight primitives had zero direct mass. The solver put half a unit on the cut. On [189](../../../ogi-phylo-results/atg-response.ipIBLdJA/proof/final/189/sampled.txt) a single shape row with unequal site factors supplied the only ingredient for a divisor-two cut. Both integer bounds reached the known optimum. Of the 133 sampled runs, 44 paid for shapes and other inequalities on overlapping sites and 17 used shapes in cuts. Subtracting the projected singleton strengthened 143 of 333 retained shape primitives relative to the conservative comparison below.

The final search usually avoided this complexity on these fixtures. On [006](../../../ogi-phylo-results/atg-response.ipIBLdJA/proof/final/006/joint.txt) the only selected primitive paid one unit per site on all fifteen coordinates and used seven names. One seven-tip panel per pass saved 17.7% of the joint producer work across the 133 fixtures with equal bounds. The choice of this rule was informed by the known small number of distinct profiles and initial sampled results. These comparisons test the algorithm and proof arithmetic on previously studied data.

On the 65 shorter starts, 24 began at the optimum. Control reached 25, sampled reached 52 and both final modes reached 65. In all, 792 native searches ran without a resource stop and 755 published a receipt. Each remaining run retained the verified input. A preliminary 60-second run stopped on one control on case 140, whose prior was already optimal. We extended the deadline to 300 seconds uniformly for the reported comparisons and kept the [pilot](../../../ogi-phylo-results/atg-response.ipIBLdJA/proof/trial2/summary.tsv) separate. All common starts and all other control and sampled output digests and work counts matched the pilot.

## Independent cross-check

The [Python auditor](response_proof.py) rebuilds the mixed arithmetic from a separately verified ordinary basis. It reads observations from the source graph and checks the named observation and reference digests. It reconstructs representative tips and bridges, verifies incidence nullities by sparse binary elimination, and uses the ordinary structural clauses and weighted inequalities. For every shape row it generates trees by edge insertion and computes four-state Sankoff prices. Cut coefficients, site and occurrence capacities, objective, modular bonus and final ceiling are checked with integer and rational arithmetic. The program does not validate the derivation of the original structural and weighted premises. Their separate native replay remains necessary.

In the [per-case table](../../../ogi-phylo-results/atg-response.ipIBLdJA/proof/final/results.tsv), each entry of `q_details` gives the primitive ordinal, tip count, number of sites, exact debit and a conservative debit on the same weights and tips. The latter uses the positive part of each restricted cost minus its **full** singleton. The `stronger` count gives the number of retained primitives whose debit increased under projected singleton subtraction. This diagnostic keeps the existing recipe fixed and makes no claim about refitted controls.

## Reproduction

The following command regenerates the comparisons from the archived premise bytes, including timing fields of the shorter runs. It checks all published receipt digests and compares the output tables. The scripts need Python with NumPy and the sibling results checkout.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-response.ipIBLdJA
python3 -B docs/atg/response_proof_panel.py "$Q/proof/final" --binary "$Q/build2/larch3" --sampled-binary "$Q/build1/larch3" --verify
python3 -B tests/topology_certify/shape_cli.py "$Q/build2/larch3"
~~~

To create a new study, supply a new output directory and omit `--verify`. Use `--frozen "$Q/proof/final"` to preserve the same short input receipts. Without that option the script regenerates them. Receipt timing fields can differ in that case.
