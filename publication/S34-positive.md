# S34 · Conditional access and variable excess at a junction

A clade or a whole rule can be counted in the [positive index](S33-positive.md) by changing just the junctions it touches. The same hierarchy also lets us remove the global ten-tip guard on exact variable-excess pricing. The remaining difficulty depends on the number of children that still need to be resolved together.

## Local conditioning

Each positive cell specifies compatible required clades including the physical root, together with forbidden pairs of incident ports. Its count is a product of the numbers of permitted resolutions at its vertices. [Index each vertex](../tests/topology_family/s34_positive.py) by its parent mask. For a requested proper clade, find its smallest required superset. Its incident children inside the request must have exactly the requested union. A partial overlap with a child would cross a required edge.

A new split replaces one junction by two. Reject a banned split. Retain every forbidden pair whose endpoints still meet at a junction. Pairs separated by this split cannot become cherries. Divide the old product by the replaced count and multiply by the two new counts. Further queries can touch either new junction. Conditioning on the two disjoint daughters and their union fixes a whole binary rule. No reorientation of the physical ancestor is needed.

For a count alone we use the appropriate double factorial at a free vertex and the positive completion recurrence for constrained local bases. For a rankable section we also construct the two replacement programs and retain the untouched ones. This provides a way to ask follow-up questions of a previously restricted family. All counts concern named, unordered rooted trees. A joint floor of zero mass does not identify the next attainable score.

## Which representation to query

The [35 replicated grids](A34-B34/s34-grids.tsv) cover 8 through 127 tips. Of 1,112 queries, 420 have positive mass. Every answer agreed under the signed expansion, rebuilding the positive section and changing the affected vertices locally. The signed cache of refinement counts starts empty for each first batch and survives the identical repeat. The local index retains its small table of special-port completions. All methods reuse their compiled skeletons for queries.

| Operation | Calls | Signed, ms | Rebuild positive, ms | Local positive, ms |
|---|---:|---:|---:|---:|
| Build index | 35 | 589.8 | 719.4 | 718.8 |
| Clade count, first batch | 553 | 286.7 | 502.8 | 78.3 |
| Clade count, repeat | 553 | 22.2 | 499.8 | 78.7 |
| Rule count, first batch | 559 | 315.3 | 554.2 | 98.6 |
| Rule count, repeat | 559 | 62.7 | 551.9 | 99.4 |
| Rankable clade section | 553 | — | 499.6 | 172.1 |
| Rankable rule section | 559 | — | 548.4 | 225.0 |
| Retrieve by rank, through 12 tips | 27 | 1,779.2 | — | 1.3 |
| Inverse rank, through 12 tips | 27 | 1,776.5 | — | 6.3 |

These are summed [process clocks](A34-B34/s34-time.tsv) on a shared machine. Signed counting is attractive for repeated questions. The local positive form was faster on the first batch and provides direct access to conditioned names. The signed rank comparator scans candidate splits of each required clade, using signed support on the full prefix to measure their intervals. It needed 26,218 reads across both rank operations and explicitly refuses beyond twelve tips. The rank orders differ. We checked membership and inversion within each order. The comparison only covers this implementation of signed access.

The [small controls](A34-B34/s34-fixtures.tsv) check 162,115 support requests on 2,137 alignments, including empty families, nested conditions and 13,938 conditioned rank probes. Splitting a host was necessary 64,403 times across the count queries. A single query may touch several cells or several vertices.

## Paying only for the variable children

[LocalFilter](../tests/topology_family/s34_excess.py) keeps the S33 exact partition into failure sets. For each complement cell, traverse its mandatory hierarchy from tips to root. A child returns a table of dropped-column Fitch profiles and cost vectors. The value in a row is an exact count with rankable productions on physical names. The local subset mask now ranges over immediate children. A banned clade still rejects that local subset. At a join, combine every pair of incoming rows and multiply their counts. Preserve each cost component through the final join with the ancestor. Keeping only the smallest weighted total could lose the exact failure allocation.

A junction admits a useful shortcut when each child has just one row and the child sets have a common state in every dropped column. Every binary reduction then returns the same intersection and adds zero changes. Its rank block is the product of the child intervals and the permitted local junction program. This argument also works for nonsingleton Fitch sets. The implementation charges the intersection work separately and verifies each outgoing mass against the product over children and local resolutions.

The [exhaustive tests](../tests/topology_family/s34_trials.py) recovered the same 23,623 optimal names, prices, allocations and inverse ranks as before. On the 158 fixtures requiring a filter, profile joins fell from 20,163 to 19,213. Of these, 136 used fewer joins and 22 tied. There were 6,162 additional intersection steps. Of 5,389 junctions, 936 used the common-state shortcut. The small comparison gives little evidence of a net speed gain. The main gain is the size of the inputs we can now handle.

## Large controls

Take four small, exhaustively scored problems. Replace each named row by distinctly named copies. In the first version require a clade for each group. In the second, enforce those clades by new binary characters, each repeated one more time than the original total excess. Any tree breaking a group pays more than the best resolution respecting all groups. The latter is feasible by replacing each original tip by an arbitrary binary resolution of its copies. Thus the original optimal count multiplies by the product of the rooted double factorials of the copy-group sizes. Only the added columns increase the optimum, one step apiece.

All [48 cases](A34-B34/s34-large.tsv) passed in both versions through 1,024 tips. The largest count has 2,220 digits. First, middle and last names invert and collapse to an optimum of the original problem. Through 127 tips each sampled name was also repriced on every column. For 1,024 tips, the largest variable junction had four children and the four underlying problems used 36, 72, 18 and 411 profile joins respectively. The intersection work still grows with the number of incoming observations.

These are deliberately structured alignments. The default guards remain twelve distinct informative partitions in a failed-floor search, ten children at a variable junction, six constrained ports and explicit bounds on skeleton products and profile joins. Refusal makes no statement about feasibility. A useful next test would vary only a few child rows at a very wide junction and measure how much of the remaining symmetric structure can be counted directly. See also [optional separators](S34-separators.md) for a different source of large coupled junctions.
