# A18 · d10 multistate exclusion

The d10 score interval stays **628–629**. At the conditional ceiling 628, the disjoint residual goes from **8.26862356437 × 10^592** candidate topologies to **7.37124063075 × 10^591**. Its largest estimated chart falls from **1.936855582 × 10^71** to **6.809257907 × 10^70** cells. The cover grows from 2,147 pieces to 2,231. These exact residual counts include unproved candidates. Actual chart construction at this scale remains out of reach.

## What broke the three stalls

For a fixed reference root and unambiguous DNA, a perfect site with k observed states including the reference uses k−1 changes. Contracting like-state edges gives a rooted tree with one component per state. For every non-reference component the leaves below it are the union of the observations of its descendant states, including itself. That union must be a clade. It cannot cross any required clade or equal any forbidden one.

The new native projection works on the derived states at each unresolved multistate site. Let F(S) allow a forest on S, T(S) allow one tree, U(S) be the tip union and A check the signed clades above. Set F(∅) true. For increasing nonempty masks,

* T(S) holds if A(U(S)) and F(S ∖ {x}) for some x in S.
* F(S) holds if T(B) and F(S ∖ B) for some nonempty B contained in S.

An impossible forest covering all derived states proves at least one excess change. The price computation moves that site to the positive set, preserving multiplicities. A possible forest leaves the question open. Every signed trial rebuilds these commitments. The independent audit enumerates component parent maps rooted at the reference and rejects cycles instead of using this recurrence.

For each of three A17 addresses the old full omission question was inconclusive. The new question omits **all** two-sided supports, including derived-state unions, without the 32-binary cap. Here are the first full prices and the eventual retained fractions for mass ordering with suffix search.

| Box/piece | Binary price | Newly positive sites | Projected price | Children | Retained fraction |
|---|---:|---:|---:|---:|---:|
| 32/7 | 627.99943 | 37 | 629.85654088 | 7 | 2.71754 × 10^-11 |
| 196/18 | 627.99575 | 37 | 629.36807691 | 1 | 1.11098 × 10^-7 |
| 196/13 | 627.89645 | 35 | 629.35947019 | 1 | 1.11093 × 10^-7 |

The solver repacks the 715-row bank against each signed assignment. Only a strictly verified price above 628 excludes a nonempty piece. An exclusion for omitting every pivot implies a disjunction. Removing pivots requires a new strict price. A suffix search tests shorter suffixes by bisection. A failed trial guides the search without implying anything about other prices. Recursive block deletion first tries a whole interval and descends on failure. Each retained pivot defines a child by requiring it and banning all earlier pivots. These first-presence children are disjoint, individually repriced and counted exactly.

## Matched deletion experiment

Four binary queues take the twelve heaviest A17 addresses. On the nine with strict full omissions, rank, price and blend compute the same 198 singleton receipts. They share 201 omission tests apiece including full tests, use a fixed first-presence order, and differ only in which pivots to try deleting first. Rank deletes largest presence mass first, price deletes lowest exact singleton bound first, and blend sums these ordinal ranks. Ties use mass order. Jump skips singleton tests and searches suffixes first.

| Policy | Fraction of full A17 left | Native producer work |
|---|---:|---:|
| rank | 0.764024498941 | 8,367,991,870 |
| price | 0.763934118787 | 8,193,175,166 |
| blend | 0.763930877171 | 8,286,188,859 |
| jump | 0.764024498941 | 6,053,912,317 |

The singleton advantage is small. At 5.5 billion charged units, jump finishes ten parents while the matched arms finish six apiece. The budget table is a retrospective prefix comparison. It charges full command overhead plus each completed parent and preserves all unprocessed parents. The arms have different first-presence tests and total work.

## Causal controls and extension

The wider menu alone (`bare`) gives a strict 628.71437158 on the full omission for 32/7. Both 196 omissions stay open. This control retains 34.6948% of the three parents. Adding projected commitments reduces this to **3.85612 × 10^-8**. Four projected runs give identical residual mass and peak chart. Mass-ordered linear deletion took 292 price probes, suffix search took 140, chart-ordered suffix search took 167, and suffix plus recursive block deletion took **76**. This small panel motivates the extension, with no claim of general dominance.

The remaining projected queues use block deletion. Volume targets mass ranks 13–76. Charts targets the 32 largest estimated charts outside the first 76, ranking their candidate clades by chart. All 96 addresses improve, retaining 2.88701 × 10^-6 and 4.11128 × 10^-8 of each cohort respectively.

Across **108** distinct parents, the final ledger picks one certified partition per address, minimizing mass subject to no chart increase. It breaks ties by chart, piece count and arm name. All 2,039 unaffected A17 pieces carry forward once. Summing all 134 boxes yields 0.0891471303945 of the previous count. The heaviest remaining boxes are 196 (14.98%), 193 (9.66%), 53 (9.32%) and 57 (7.80%). Next, try projection on these survivors, caching per-site unions and testing pairs of unresolved sites whose individually possible component trees always cross one another. Such a conflict could charge a disjunction of positive sites, with a fresh packing check to avoid double counting.

## Reproduction and limits

Run from the checkout with a research build and the pinned result archives.

```sh
tests/topology_family/a18_transfer.sh /path/to/larch3 /tmp/a18-new ../ogi-phylo-results
```

The opt-in native `--transfer` TSV replaces the last queue field `policy` with `projection` for the wider menu. Its modes are `bare`, `jump`, `linear` and `blocks`. The output `transfer-projection.tsv` links each signed receipt to newly forced sites. Production and verification are native. The Python research driver issues requests from pinned A17 parents, checks the A13 premise, rederives menus, all 4,181 prices (2,239 strict), disjoint children, counts and chart estimates, then reconstructs the complete ledger and checks 178 stable hashes. A17 coverage is inherited from its audited archive. This extension does not rebuild the earlier chain from scratch.

Raw run `larch3-A18-B18.gDtsiCTc/transfer` includes the checks and process metrics. Eleven staged producer/verifier pairs used successive research builds as features landed. Their hashes in `checks/builds.sha256` correspond in order to the binary controls, the initial three projections, the two extension queues, and the final bare and blocks controls. All passed individual replay and independent audits. The assembled driver uses one build. The eleven producers used 89,033,847,939 native work units in total and the verifiers 89,074,225,719. These figures include repeated setup and exclude the independent Python audits.

See the [panel](A18-B18/d10-transfer.tsv), [addresses](A18-B18/d10-transfer-queues.tsv), [work](A18-B18/d10-transfer-work.tsv), [prefix budgets](A18-B18/d10-transfer-budgets.tsv), [box ledger](A18-B18/d10-transfer-frontier.tsv) and [pins](A18-B18/d10-transfer.sha256).
