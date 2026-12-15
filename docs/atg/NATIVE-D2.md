# D2 contact discovery and reuse across grammar generations

[CLI and examples](../../README.public.md#price-several-changes-together) · [Plan](spectral-discovery.md) · [D1 census](d1_results.md) · [G4](NATIVE-G4.md) · [Run archive](../../../ogi-phylo-results/atg-d2.oLQh8lMS/)

**Keep both additions opt-in.** The contact pilot found useful combinations outside a short signed list. On the fresh native panel, a longer signed list consumed less request work than the spectral run and gave better final intervals in aggregate. The most effective way to recover known higher-order Startmat improvements was to retain the identity of the root alternative when pricing small repairs. Persistent profiles helped mainly when the grammar grew around a stable witness.

## Which decisions are shared?

| Experiment | Index used for each observation | What it can establish |
|---|---|---|
| [Native pilot](../../src/larch3_joint_contacts.cpp) | One assembled three-contact replacement in the current request | Pilot and full scores of a particular topology with one exterior |
| [Exact contact circuit](d2_circuit.md) | One complete parse through a named or physical expansion, grouped by the exact set of new adjacencies used | Parse counts, pilot minima, shape slices and derivatives within its declared expansion |
| [Branch repairs](d2_frozen.md) | One root alternative and a list of compatible attachment rights | Which proposed bundles survive reconstruction and full scoring in the frozen partition grammar |
| [Shape conditioning](d2_shapes.md) | One rooted triple common to a contact layout and a verified G4 price | Whether the correctly oriented shape helps predict full and hidden gains |
| [Persistent profiles](d2_profiles.md) | A numerical subtree response for an ordered tuple of exact child messages | Whether the same original-site calculation can be reused |

A native contact is a marked clade in a simultaneous layout. A D1 mark is a missing adjacency between existing named partitions. The two budgets count different events. A common direction in a matrix supplies neither an admissible tree nor an all-topology bound.

## Native proposal generation

Use `joint --shared-grammar` with `--contacts 3` or `4`. The [generator](../../src/larch3_joint_contacts.cpp) first enumerates compatible bundles under the current cut and any optional G4 triple. It retains the ordinary single replacement as a control when one exists. The following three orders use the same pilot.

1. Choose at most eight distinct original positions. Include requested and implementing patterns, two heavy protected supports when present, a seeded background position and high-excess candidate patterns. Fill remaining places from the active list. Each selected coordinate counts once.
2. Take up to 256 feasible three-contact masks, interleaving the leading signed proposals with a seeded sample of the rest. Construct each complete replacement with its prerequisites, displaced pieces, donor choices and carrier. The [pilot evaluator](../../src/larch3_joint_spectral.cpp) uses exact inside and outside messages on the incumbent. It counts every branch at a hard fork and closes the changed subtree against the opposite end of the actual carrier edge, including the reference UA.
3. For each measured triple $i,j,k$, let $w_{ijk}=\max(0,B-C_{ijk})$, with baseline $B$ the incumbent's pilot cost. Use the same weight for the three possible unordered pair rows of $M_{(i,j),k}$. Keep the measured support separate from unpurchased cells. A missing term gives no evidence that a combination is impossible.
4. `pilot` orders measured triples by raw cost, including losses. `contraction` uses $x=M^\top\mathbf1$. `spectral` starts with this vector and runs twelve normalized $M^\top M$ products on the sparse triples. For each positive term select its strongest member by $x$, a supported partner by $Mx$ and a third by actual pilot gain. Sort on these scores and use the mask to break ties. This is a fixed iteration budget with no convergence requirement.
5. The first sixteen positive terms give priority to legal subsets and four-contact extensions. Interleave sizes and price the selected layouts over **all** originals. Only a verified winner can be submitted. Fresh reassignment checks TOTAL, UA, names and clades. For a measured winning triple the [request path](../../src/larch3_joint_request.cpp) checks the pilot against the independent original-column score too.

Pilot sampling can use up to one third of remaining menu work. A separate conservative test reserves room for ordering and full prices. A partial sample can be used if the remaining meter permits. Signed fallback remains available. The detail file records eligible, measured and positive triples, positions, baseline, ranks, actual work and iterations. A null price indicates an unmeasured layout. The rank-list fingerprints are diagnostic. Interpret the exact contact IDs within their fixed owner, cut and catalogue.

The Python circuit keeps multiplicities and uses mixed derivatives with sign probes for much larger contact axes. Native search has at most 32 events and works directly with a sparse list of measured triples. It requires no numerical library, saved eigenvectors or external training data.

## Fresh end-to-end comparison

[Driver](d2_joint.py) · [Founder pins and exact optima](../../../ogi-phylo-results/atg-d2.oLQh8lMS/panel/founders.tsv) · [960 runs](../../../ogi-phylo-results/atg-d2.oLQh8lMS/panel/scores.tsv) · [Paired comparisons](../../../ogi-phylo-results/atg-d2.oLQh8lMS/panel/summary.txt)

Draw 160 founders, crossing two incidence models with random or caterpillar starting trees. Each has 12, 16 or 20 original positions on seven variable names and eleven additional reference tips. Enumerate all 10,395 rooted binary trees on the seven names with bit-parallel Fitch. Removing the reference copies cannot increase a minimum, and they can be restored at zero cost at the reference end. Check an optimal witness independently with four-state Sankoff. The solver receives only the founder.

Every arm gets at most two search slices of one ordinary producer job each, four contacts, the same G4 allowance, an 8 MiB persistent bank, and direct checks on every cached price. No job is forced after closure. The first five arms have nine full prices per request. A sixth checks how much a longer signed list can buy. Work below includes the **first request** with its checks. Final gaps include subsequent search, repair and proof discovery. The two columns measure different stages.

| Order | First strict offers | First changes saved | First full prices | First work, millions | Sum of final gaps | Certified optima |
|---|---:|---:|---:|---:|---:|---:|
| Signed | 139 | 568 | 1,422 | 15.28 | 720 | 3 |
| Random | 137 | 504 | 1,422 | 15.29 | 775 | 4 |
| Pilot | 139 | 589 | 1,422 | 26.38 | 726 | 4 |
| Contraction | 139 | 569 | 1,422 | 26.84 | 739 | 4 |
| Spectral | 141 | 575 | 1,422 | 30.35 | 737 | 4 |
| Signed, 64 prices | 147 | 653 | 9,665 | 27.14 | 677 | 5 |

All 960 final brackets contained the enumerated optimum. Replay checked 3,580 receipts. First changes saved sums positive differences between the entering literal and the verified offer, retaining zero for a missing or losing offer. Against signed at nine prices, spectral found a better first gain with an unshared set of IDs on 35 founders, and lost on 26. It tightened 28 final intervals and widened 34. Against contraction it won four first gains and lost three. The first-request comparison uses independently generated orders with cross-checks of overlapping prices after the runs. It establishes novelty within the purchased prefixes. It cannot establish that the wider grammar lacked an equivalent topology.

Only three spectral winners beat the first gains of the long signed list. The pilot and contraction controls reached the same first gains in all three. [Case 007](../../../ogi-phylo-results/atg-d2.oLQh8lMS/panel/007/spectral/LEDGER.jsonl) used a triple to move from 30 to 27 and then closed at 26. [Case 037](../../../ogi-phylo-results/atg-d2.oLQh8lMS/panel/037/spectral/request-000000.json) reached 31 with a triple. [Case 061](../../../ogi-phylo-results/atg-d2.oLQh8lMS/panel/061/spectral/request-000000.json) used a promoted quartet to reach 32 and ultimately 31. These are development results. The historical comparison and the separately sealed shape trial are independent controls on the interpretation.

### A proof replay gap found by the experiment

In [the earlier run of 007](../../../ogi-phylo-results/atg-d2.oLQh8lMS/joint/007/spectral/proof-000000/verify.stdout) the checker could reconstruct 25 of the claimed 26 points and returned unresolved. The original controller therefore had no verified upper receipt to seed a request. The [complement checker](../../src/topology_certify_verify_cutoff.cpp) now sets coordinates already charged by the retained projection to the reference, preserves original positions, and recomputes both arms of the split. This verifies 18 retained plus 8 complementary points. A larger unsupported arm claim cannot receive credit. Required Steiner replay also reports a resource stop when the exact table exceeds work or memory. A producer may still skip that optional calculation. [Tests](../../tests/topology_certify/verify.cpp) exercise both limits, changed arm costs and structural impossibility.

The entire panel was rerun after fixing split replay. Only founder 007 changed its recorded outcomes across the six arms. The current [native CLI regression](../../tests/topology_certify/joint_d2.py) also checks cold, persistent and direct prices on two successive grammar generations and verifies an incomplete pilot under a smaller budget.

## Persistent numerical profiles

With `--persistent-mib N` the [controller](../../src/larch3_joint.cpp) reserves N MiB from the existing allowance for an in-process single-writer [provider](../../src/larch3_joint_pricing.cpp). Each request rebuilds the graph and its local keys. Equal reference ID, reference sequence and multiset of sparse tip observations allow the provider to survive. At most five sampled coordinates select a bucket. The full sequence of positions and masks establishes equality. A repeated genotype has one numerical key and as many physical occurrences as the tree requires.

The bank identifies an internal profile by the complete ordered tuple of child keys. It retains the cost baseline and masks, including information needed to charge the UA. A change to a child makes its parent a different query. Reordering children can miss a reuse opportunity. Names, complete tip coverage, donor edges and membership stay with the current construction. No snapshot borrows a previous grammar's authority. Interleaved sequential clients rebind their transient keys. Storage pressure can reset the whole provider and fall back to direct calculation within the remaining work. Time and work already spent remain charged. No cache survives process exit or snapshot restore.

The [29-snapshot replay](d2_profiles.md) measured pricing work relative to a fresh per-request bank. Persistent reuse saved 57% on d1 and 46% on d4, or 3.4% and 1.7% of whole-request work. The seven Startmat witnesses all differed. There, matching the observations raised pricing work from 43.01 to 45.42 million units. Repeated hits measure opportunities for reuse. Real savings require avoiding more work than matching costs.

## Research decision

* In [78 matched historical runs](d2_qualification.md), spectral purchased 57 combinations outside the signed prefix on the nine distinct open cases. No order delivered a better final score or universal bound than its peers. Use exposure and the longer signed list as controls in future trials.
* The [exact circuit](d2_circuit.md) shows why multiplicity needs its own control. At Startmat position 28,007, availability dominated the savings-weighted direction. Selecting the best attainable pilot cost class recovered a better pilot witness. Neither enabled menu improved the full score.
* In the [held-out shape trial](d2_shapes.md), correct orientation produced no reliable advantage for the truncated spectrum over random relabeling. A shared proof question can still be useful as an opening request, as in [G4](NATIVE-G4.md).
* Give the next native experiment a different target. Keep a small number of initially losing root alternatives and their exact local improvements. Combine repairs within each root, including relocated subtrees, then reconstruct the winner before buying a full price. The [retrospective Startmat results](d2_frozen.md) motivate testing that method on unseen donors. Compare against unrestricted exchange whenever it fits.

The [next native experiment](NATIVE-ROOT.md) now implements this root comparison and adaptive retention. Its [generated cases](root_generated.md) illustrate where the additive forecast misses and how unrestricted exchange performs.

## Reproduction

Run from the checkout with a fresh output directory name. The driver uses the standard library and the repository's existing fixture routines.

```sh
out=$(mktemp -d)/panel
python3 -B docs/atg/d2_joint.py "$out" --stage generate
python3 -B docs/atg/d2_joint.py "$out" --stage run --exe "$PWD/build/larch3"
python3 -B docs/atg/d2_joint.py "$out" --stage summarize
```

The [archive](../../../ogi-phylo-results/atg-d2.oLQh8lMS/) includes the binary used by the panel, the earlier run before complement replay, and the final installation. The installed verifier also checks resource exhaustion when replaying required Steiner tables. See the separate experiment pages for costs, fixed inputs, optional Python dependencies and limits.
