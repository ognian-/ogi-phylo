# T25 · Why packet usage persists

**Eight of ten delayed purchases kept their usage proportions through the last donor.** For these eight, every block carrying one of the purchased permissions retained exactly its original local winning topologies. The two exceptions each lost one local choice set. Free grants alone explain seven of the nine changes to outstanding charges.

This is a retrospective cross-check of [B25's native packet counts](B25-packets.md) on [T25's physical histories](T25.md). It uses the [Cartesian cut test](T25-response.md) on the actual combined policy at purchase, just after the next physical donor before further purchases, and at stop. All four original bits remain attached to their named splits. No extra donor calls were made.

## Separate structural usage from payment

The [group table](A25-B25/t25-factor-groups.tsv) reports actual usage and charged counts by bit mask. If a set of bits \(G\) has become free, a winner using \(J\) still uses those original production choices. It owes only \(J\setminus G\). The column `grant_only` tests whether applying that projection to the original usage proportions reproduces the later charged proportions.

| Comparison to purchase | Same usage proportions | Same charged proportions | Later charge explained by projecting original usage | Marked blocks retaining the identical local language |
|---|---:|---:|---:|---:|
| Next physical grant | 10/10 | 7/10 | 10/10 | 16/16 |
| Stop | 8/10 | 1/10 | 8/10 | 14/16 |

Across the ten groups, 1,991 blocks survive the common cut test. Sixteen carry at least one of the four bits, twelve with positive usage at purchase. The [full history replay](A25-B25/t25-factor-waves.tsv) checks 222 menus, separating each donor's grant from any subsequent purchase. Seven groups change their charged proportions while keeping usage fixed. Group 9 changes twice as different rights become free. Group 4 never uses any purchased bit. No changed distribution returns to its opening proportions.

* In group 1 the usage change begins at wave 20. The [163-tip block](A25-B25/t25-factor-blocks.tsv) originally had two projected choices. One used all four rights and one used none. At stop it has a single different choice using none.
* In group 7 the usage change begins at wave 21. An eight-tip block loses the half using mask 3 and replaces both previous choices with a single new one. The separate nine-tip block retains its three choices, one using mask 12 and two using none. Neither group 1 nor group 7 receives a free grant of any packet bit.

The first-change waves concern global usage. The block intersection calculation compares the three designated checkpoints.

## An exact test and its converse

A cut is a mandatory clade at which the number of distinct winning interiors times the number of distinct winning exteriors equals the entire winner count. In a finite named grammar, the injection from complete winners into compatible pairs is then a bijection onto the Cartesian product. Use only cuts valid at all three checkpoints. Nested replacements at these cuts permit independent choices in the blocks between successive cuts.

Assign each marked production to the smallest cut containing its parent. A split that is absent from winners has zero usage. Let \(H_b\) be the histogram of original bits across the local winning choices of block \(b\). Write \(p_b=H_b/\sum H_b\). Disjoint sets of bits \(I_b\) then give

\[
\Pr(J)=\prod_b p_b(J\cap I_b)
\]

under uniform counting of distinct named winners. Blocks with no marks contribute one after normalization. Consequently **global usage proportions persist if and only if each normalized local factor persists**. Sufficiency follows by multiplication. Necessity follows by marginalizing back to \(I_b\). The same statement applies after each local factor is projected onto its outstanding rights. It requires the same bit partition on both sides.

The [audit](../tests/topology_family/t25_factor.py) fixes one reachable Fitch profile at each contracted outlet. The product test ensures this preserves all projected local choices. With a fixed profile per outlet, each projected topology determines one Fitch trace. A second dynamic program matches the old and new named splits while allowing different state profiles. This yields their exact intersection count. The local counts multiply back to the full packet histograms and their grant projections agree with the native B25 ledger.

## Identical local winners are sufficient, sometimes unnecessary

**A real change of interface.** In group 5 a [common fixed-profile partition](A25-B25/t25-factor-profile.tsv) attaches the four bits to a 286-tip block with 49 contracted outlets. The local counts are 512, 1,024 and 16. The later sets have zero overlap with the original winners, yet half of each set uses all four bits and half uses none. The finer Cartesian partition isolates a six-tip block with one outlet and the same two choices at all three checkpoints. This reduces the amount of surrounding change that matters to the packet.

| Policy | Usage persists to stop | All marked languages identical under fixed profiles | All identical under Cartesian cuts |
|---|---:|---:|---:|
| Combined | 8 | 7 | 8 |
| No clock | 8 | 7 | 8 |
| No local | 7 | 6 | 7 |
| Immediate | 7 | 6 | 7 |

The [other policy controls](A25-B25/t25-factor-controls.tsv) use the same founders. The [two partitions](A25-B25/t25-factor-interfaces.tsv) disagree on group 5 in all four policies. These are repeated comparisons on ten groups.

**A counterexample even with every Cartesian cut.** Take four named tips A–D and two binary sites 1110 and 1101 in that order, with reference 00. Tag the cherry AB. Start with `((A,B),(C,D))` and `((A,C),(B,D))`. Both cost four. Add `(((A,B),C),D)` and `(((A,D),B),C)`. Only these two win, at cost three. Then add `(((A,B),D),C)` and `(((A,C),B),D)`. All four cost-three trees now win. No proper internal clade was mandatory in the initial pair. The common partition has only the root. Despite total winner turnover followed by a doubling of the count, the [tagged proportions](A25-B25/t25-factor-toy.tsv) remain exactly one half. Neither unchanged named winners nor unchanged absolute multiplicities are necessary.

These observations give a reuse rule at known checkpoints. Preserve a certified normalized factor when its local language is unchanged. If local choices change, recompute that histogram and test proportionality. A future donor may invalidate the cuts themselves. This retrospective replay provides no advance guarantee about a new wave or online speedup.

## Reproduction

Run after T25 paths and B25 packets. The full audit reuses the T25 response environment with NumPy. Its counting and intersection operations use integers. It also checks the four-tip example and 32 five-tip grammar sequences against literal enumeration and Sankoff scores. The quick check needs only the Python standard library.

~~~sh
data=../ogi-phylo-results
campaign=$data/larch3-A25-B25.utnRMJaI
tables=publication/A25-B25
"${T25_PYTHON:-python3}" -B tests/topology_family/t25_factor.py run "$data" "$campaign" "$tables"
python3 -B tests/topology_family/t25_factor.py check "$data" "$campaign" "$tables"
~~~

The archive under `factors/` includes the seven compact tables and a manifest of their inputs, scripts and outputs. The run command writes those tables to the requested destination.
