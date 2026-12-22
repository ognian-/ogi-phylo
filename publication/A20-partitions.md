# A20 · What a single moved column proves outside Chai

22 December 2026 · [A19 control](A19-chai.md) · [Native implementation](../src/topology_family_partition_exchange.hpp) · [Frozen tests](../../ogi-phylo-results/larch3-A20-B20.Y4qyDlQF/partitions/protocol.md)

**A one-site exchange can fix an exact site cost even after its topology signal has disappeared.** In the 1,165 signed wave-eight d10 domains, 34 acquire a stronger lower bound on site 500, and 33 of those also on site 564. In each relevant domain, any tree scoring at most 628 pays exactly three at the indicated site. This is conditional on the signed domain. No remaining domain disappears under the original A19 pressure objective alone.

## Local identity

Write d(B) for the number of observed rows on support B including the fixed reference. Suppose D and R are tight on the same tree, so each costs its own d−1. For a site s in D and absent from R,

    d(R+s) − d(R)  ≤  c(s)  ≤  d(D) − d(D−s).

The left inequality prices the enlarged receiver. The right prices the reduced donor. Equality of the endpoints fixes the site cost and makes both changed supports tight. Reversing the inequality disproves the simultaneous premises. The unchanged columns may overlap, since the argument preserves their multiplicities. No overlapping lower bounds are summed.

The new opt-in plan command takes a tab-separated header of kind and value. Each tight row contains 1–32 increasing, one-based coordinate numbers separated by commas. Optional require and forbid rows give proper clades in lowercase hexadecimal, without a prefix, in bytewise name order. Each trial is conditional on **its own two** tight supports and the shared signed clades. The input file supplies hypotheses. A successful verify-plan replays their consequences. The authority for those hypotheses is checked separately below.

The planner scans all ordered movements with a nonempty reduced donor and at most 32 receiver sites after insertion. It reuses original row groups for the price scan. It selects a deterministic reservoir of at most 128 equalities with cost above the singleton floor and another 128 remaining equalities. It retains the first strict price contradiction separately. Each retained equality is checked on fresh projected supports, cached on repeated use.

First close the two old supports against the signs. Then retain both old supports and add the two new ones. Each Hamming-one graph gives bridge clades. At most 16 vertices and 1,024 spanning trees admit a complete option census by the A19 matrix-tree method. Wider graphs contribute bridges only. Remove joint cut sets crossing a requirement or containing a ban, propagate common cuts, and at most 128 total options require compatible partners across all active enumerated supports. Old eliminations persist if the second stage exceeds that limit. The receipt reports new mandatory cuts and exclusions of **previously live old alternatives**. Neither measure counts trees. The native preference orders new contradictions, additional cuts, then exclusions.

## Clade and option tests

[Inputs](A20-B20/chai-inputs.tsv) · [Outcomes](A20-B20/chai-results.tsv) · [Independent replay](../tests/topology_family/a20_chai_audit.py)

| Premises | Equal offers | Projected | Distinct added cuts | Beyond union of all old bridges | Old option exclusions across trials |
|---|---:|---:|---:|---:|---:|
| d7 all tight | 2,996 | 216 | 17 | 8 | 43 |
| d8 all tight | 95,958 | 256 | 8 | 1 | 21 |
| d9 all tight | 1,207 | 199 | 0 | 0 | 30 |
| d7 with hierarchy | 2,996 | 216 | 0 | 0 | 0 |
| d8 with hierarchy | 95,958 | 256 | 3 | 0 | 0 |
| d9 with hierarchy | 1,207 | 199 | 0 | 0 | 0 |
| d2 witness | 27,292 | 256 | 23 | 4 | 469 |
| d6 witness | 60,858 | 256 | 28 | 0 | 204 |
| d10 witness | 2,482 | 256 | 17 | 6 | 1,644 |

The first six cases use every [A19 always-tight support](A19-tight.md). The common clades of the previously verified optimum DAGs independently include every new cut. The three d8 additions after applying the hierarchy are already available from the bridges of other tight supports, IDs 7, 119 and 125. No new cuts remain beyond the combined previous hierarchy and all these bridge sets. There is no change in optimum scores or complete family counts.

The last three cases select supports paid at their floor by the literal witness at 493, 853 and 629. These are witness-based conditions, insufficient to transfer to other trees. The two individually pinned d6 supports alone have four movements and no equality. The old d10 stable pressure comparison, one largest-mass representative per eligible number of forced blocks, tested 2,318 exchanges in 23 domains. At 102/5 and 108/2 site 477 costs three, adding the same cut. Both domains were already gone from the stronger A19 repacked ledger.

### Matched selection after scanning

All policies pay for the same scan, complete projection set and verification. Retain up to eight offers in each case. Count distinct new masks and distinct old option identities per case, then sum across cases. No outcome is held out from these selectors. This is a retrospective retention test. It provides no evidence that a pre-scan forecast would save work.

| Policy | d7–d9 cuts / options | d7–d9 with hierarchy | d2, d6, d10 witness cases |
|---|---:|---:|---:|
| Enumeration | 3 / 0 | 1 / 0 | 13 / 812 |
| Shuffle | 2 / 2 | 0 / 0 | 4 / 13 |
| Site cost | 0 / 0 | 1 / 0 | 19 / 454 |
| Raw bridges | 8 / 0 | 0 / 0 | 11 / 0 |
| Additional bridges | 17 / 0 | 2 / 0 | 43 / 929 |
| Added cuts first | 19 / 37 | 3 / 0 | 41 / 1,067 |
| Exclusions first | 16 / 90 | 3 / 0 | 22 / 1,264 |
| Greedy unique additions | 21 / 49 | 3 / 0 | 50 / 1,097 |

[Full policy table](A20-B20/chai-policies.tsv) · [Ordered offers](A20-B20/chai-ranking.tsv) · [Command costs](A20-B20/chai-runtime.tsv). The 74 primary native commands used 1,121,514,051 work units, at most 16,295,018 managed bytes and 12.36 aggregate seconds. The offline ranking is shared diagnostic work. Try cumulative distinct cuts when selecting a compact collection early, and retain site prices separately after most compulsory clades are known.

## Transfer under the wave-eight d10 cover

Reindex the 1,165 signed pieces retaining the original box, piece and path for transfer. The fixed A19 pressure planner checks the mass and chart size of each signed domain against the original exact objective. It leaves all pieces unchanged. [Active counts](A20-B20/chai-wave-counts.tsv) give 875 with zero and 192 with one forced support, leaving 98 eligible pieces. The [2,655 offers](A20-B20/chai-wave-results.tsv) produce no added clades or contradictions.

The [price table](A20-B20/chai-wave-prices.tsv) preserves one exact price per domain and nonconstant pattern owner. Of 512 locks, 444 repeat an already paid excess of one and one repeats a known perfect site. The remaining **67** upgrade a lower excess of one to an exact excess of two. For instance, at box 37, piece 2, path 0YYYNYYNNY/0.0, moving site 500 from {434,497,500} to {144,334,496,564,576} gives three at both ends of the interval. Moving 564 from that second support to {373,375} gives the same price. The matching proof for each row uses the recorded prior tight supports, with no dependence on earlier exchanges.

The [independent verifier](../tests/topology_family/a20_chai_reprice.py) reconstructs the original 151 positive hybrid terms, pressure slack and compulsory support IDs, checks both marginal row differences and verifies simultaneous pattern renaming including the reference. Recomputing residual capacities and nonnegative slack from the original objective with the extra prices [improves 34 residuals](A20-B20/chai-wave-reprice.tsv), leaving at least 18,550,133 scaled units on each changed piece. A different packing can test whether these exact marginal prices become decisive. The [pressure commands](A20-B20/chai-wave-runtime.tsv) used 10,295,278,674 work units including replay, followed by 1,286,244,898 for [98 native exchange plans and verifications](A20-B20/chai-wave-scan-runtime.tsv).

## Reproduce

Use the A20 research build and sibling archive root. The [driver](../tests/topology_family/a20_chai.sh) uses Python only for research controls and independent checks. Production and receipt verification are C++ with the existing libraries.

~~~bash
data=../ogi-phylo-results
leaves=$data/larch3-A20-B20.Y4qyDlQF/proof/leaves-8.tsv
out=$(mktemp -d)/partitions
tests/topology_family/a20_chai.sh "$tool" "$out" "$data" "$leaves"
source=$data/larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d8/solution/witness.pb
"$tool" plan-topologies --source "$source" --pivot-blocks "$out/test/d8-hierarchy.tsv" --out "$out/demo"
"$tool" verify-plan --source "$source" --pivot-blocks "$out/test/d8-hierarchy.tsv" --result "$out/demo"
~~~

The [manifest](A20-B20/chai-check.sha256) binds the stable summaries and 544 raw files. Timing columns remain outside it. A known Chai p4 pair gains seven distinct cuts. Three miniature alignments independently exhaust all named rooted binary trees, including duplicate observations and incompatible premises. [Negative controls](A20-B20/chai-controls.tsv) reject malformed hypotheses, edited artifacts, stale signs and deliberate stops. The [archive](../../ogi-phylo-results/larch3-A20-B20.Y4qyDlQF/partitions/) records the staged run.
