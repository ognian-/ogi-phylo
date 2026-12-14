# Alternating the Startmat projection

A **52,783** lower bound comes from moving original sites in both directions. The first two forward passes find 52,759. Restoring selected sites raises the floor to 52,774, then refreshing the forward offers adds nine. This improves the [one-pass result](shells.md#changing-the-projection) by 45 and the archived 48,615 by 4,168. The archived panel witness at 59,420 leaves a gap of 6,637. All passes use the same observations, reference UA and unrestricted unit-change model.

The [separate automatic run](../../../ogi-phylo-results/atg-native.BSPHH5Oj/native/result.json) using a newer 59,418 witness reproduced exactly the same 7,077 sites and 1,097 groups after sorting. The verifier accepted the resulting gap of 6,635.

The [ATG connection](papers.md) is the question of what information two projections share. When projected observations coincide, restoring one coordinate can distinguish several pairs at once. Count the resulting classes directly. Real sequence panels need not form an affine code, so the Gaussian cut-rank formula has no role in the certificate. Every score term below follows from finite Hamming distances or allele incidences.

## Where the gain comes from

Here $C$ is the complement and $P$ its retained projection. The retained payment is the number of distinct projected rows including the UA, minus one, plus the [nested shell charges](shells.md). Each complementary site pays its number of observed nonreference states. Beyond that singleton sum, each disjoint incompatible pair buys one and each disjoint triangle buys two by integer rounding. The [incidence argument](incidence.md) establishes the pair inequalities. The choices in the table are alternative whole proofs.

| Trial | Sites in $C$ | Distinct on $P$ | Shells | Retained | Singletons | Group excess | Total |
|---|---:|---:|---:|---:|---:|---:|---:|
| Previous one-pass proposal | 7,157 | 31,759 | 11,204 | 42,962 | 8,609 | 1,167 | 52,738 |
| Repack only those same sites | 7,157 | 31,759 | 11,204 | 42,962 | 8,609 | 1,174 | 52,745 |
| Fresh forward pass from 6,105 sites | 7,167 | 31,749 | 11,204 | 42,952 | 8,619 | 1,174 | 52,745 |
| Second forward pass | 7,194 | 31,717 | 11,195 | 42,911 | 8,661 | 1,187 | 52,759 |
| Control from pass two, restore only positive gains | 7,183 | 31,736 | 11,208 | 42,943 | 8,650 | 1,178 | 52,771 |
| From pass two, also restore unused ties | 6,918 | 32,102 | 11,262 | 43,363 | 8,233 | 1,178 | 52,774 |
| Forward again after restoring unused ties | 7,077 | 31,825 | 11,228 | 43,052 | 8,546 | 1,185 | **52,783** |

The first two rows isolate the price of complementary grouping. The two middle restoration rows are alternatives. The final row sacrifices 311 on the retained side and earns 320 on the complement. Its [saved proposal](projection.json) contains 1,009 pairs and 88 triangles, all site disjoint. Thus $43{,}052+8{,}546+1{,}009+2\cdot88=52{,}783$. None of these trials proves a best partition.

The independent reconstruction selected 8,857, 1,688, 442, 151, 58, 20, 7, 3 and 2 sets at the nine nontrivial radii. Its positive-label digest is `ad2556b20573cf4b248acdb98e733150c18caa1fd51cac7ffb27953cfe6934c9`. The standalone C++ checker validated the resulting retained floor of 43,052, and explicit allele-subset checks gave 9,731 on the complement.

The [supplied-plan replay](../../../ogi-phylo-results/atg-native.BSPHH5Oj/projection/README.md) verified the same 52,783 with both historical inputs. The source alone supplied upper 59,423, and the archived witness supplied 59,420, both with actual UA cost one. The native version 4 verifier reopened each receipt independently with no plan in its working directory.

| Input | Producer work | Verifier work | Peak verifier bytes |
|---|---:|---:|---:|
| [Source](../../../ogi-phylo-results/atg-native.BSPHH5Oj/projection/startmat/result.json) | 25,440,151,242 | 1,959,350,568 | 39,493,480 |
| [Source with archived witness](../../../ogi-phylo-results/atg-native.BSPHH5Oj/projection/startmat-witness/result.json) | 9,454,569,710 | 1,959,383,446 | 34,639,812 |

These runs used a 120 billion work cap, 4 GiB and 600 seconds per command. An initial 120-second source-only trial on a busy host stopped during chart exploration and returned an earlier version 2 receipt. The table covers completed version 4 runs. Timing and the amount of work spent before evaluating the supplied proposal depend on the build and budget.

## Three small proposal rules

1. **Pair or triangle.** In the conflict graph of original sites choose a minimum positive degree site, its least-degree neighbor, then their least-degree common neighbor if present. Resolve ties by original coordinate. Remove the chosen sites and update degrees. [Native code](../../src/topology_certify_shell_groups.cpp) compresses repeated partitions and counts their remaining original sites in the degrees. The [Python reconstruction](projection.py) uses a heap over the uncompressed sparse graph. Both are deterministic. Every credited cycle is checked again on the observations.
2. **Forward.** Use the [tight-pair exposure](shells.md) of each retained site. Enlarge the pool by sites whose exposure is at most their nonreference state count. Construct groups on this pool. Move each offered site with at least two nonreference states or a place in a group. Recompute the groups on the actual new complement.
3. **Reverse.** Bucket all rows, including the reference, by equality on $P$. For every $s\in C$ let $a_s$ count its nonreference states and compute

   $$g_s = \sum_{B\text{ bucket}} (|\{x_s:x\in B\}|-1)-a_s.$$

   The sum counts exactly how many new projected rows appear if $s$ alone is restored. Restore all sites with $g_s>0$. At equality restore only sites unused by the current pair or triangle packing. For the native implementation, refine the row partition once by the retained columns. Then probe each complementary column against that frozen partition. A bucket with deviations contributes the number of its distinct deviation states, minus one when no reference remains. Untouched buckets contribute zero. This uses linear work in sites, names and sparse deviations and linear additional space in sites and names. The [fixture test](../../tests/topology_certify/shell_groups.cpp) compares this computation to explicit buckets over every subset of seven sites.

The reverse score omits changes in shells and groups. Simultaneous returns can split the same bucket redundantly. Exposure also misses interactions between jointly removed sites. Both estimates serve only to propose partitions. Rebuild and check both payments on each candidate. Keep a previously verified whole partition if the next trial is weaker or stops early. A second reverse and forward cycle tied the best total in this experiment.

## Reproduction

Run in the repository root with the archived `topology-native-port.XbBPZMJT` panel next to the repository in `ogi-phylo-results`. The [driver](projection.py) checks the source, receipt and observation bindings. The default runs the independent allele-subset cycle checker and the [standalone C++ shell verifier](check_shells.cpp). No numerical solver is required.

```sh
out=$(mktemp -d)
g++ -std=c++17 -O3 -Wall -Wextra -Wpedantic docs/atg/check_shells.cpp -o "$out/check-shells"
python3 -B docs/atg/projection.py --check "$out/check-shells"
```

Add `--discover` to rebuild the original-coordinate choices and group list from the 6,105-site starting set. Add `--ablations` instead to recheck the intermediate partitions and controls as well. These runs repeat the expensive all-pairs scans. The optional command below also emits and verifies native receipts on the source and witness cases. Supply a build with shell support and an unused output path.

```sh
python3 -B docs/atg/projection.py --check "$out/check-shells" \
    --binary "$LARCH3" --out "$out/native" --millis 600000
```

This last command supplies the saved site and group choices to a private build. The [native qualification procedure](qualify_shells.md) separately exercises automatic discovery with resource limits. A limited automatic run may retain an earlier complete trial.
