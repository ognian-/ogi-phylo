# U35 · Minimal obstructions for the unified walk

[Campaign 35](A35-B35.md) · [Registered walk](U35.md) · [Small tests](../tests/topology_family/u35_obstructions.txt) · [First witnesses](A35-B35/u35-first.tsv)

A tree at a good price, a proof of that price, a complete count and enough rights for the next move can pull the walk in different directions. We now keep a small regression for each interaction. The largest of the first registered cases has five named tips plus the fixed ancestor. An additional six-tip example needs a genuine uphill SPR move.

## Short replay

From the checkout use Python with NumPy and a C++20 compiler. The first command needs no results archive. It recompiles the chart, checks the first cases in every nonempty size class and deletes each tip or site in turn on the smallest examples. The second command repeats both censuses in temporary storage and checks the published files. Its argument is ignored in audit mode.

~~~bash
export PYTHON=/tmp/st34/venv/bin/python
"$PYTHON" -B tests/topology_family/u35_examples.py
bash tests/topology_family/u35_obstructions.sh --audit /tmp/u35-small
~~~

[Preorder numbers](../tests/topology_family/u29_region.py) give the descendant masks of internal nodes. Bit zero denotes the first listed tip. The children are ordered by increasing mask. For example `15,13,12` means `(2,(1,(3,4)))` on one-based labels. Repeated sequences on different labels remain distinct. A column mask records C tips, all others including the ancestor carry A. Use one unit per changed edge and include the edge to the ancestor. A full physical price takes n vector joins.

## Registered search

The [census](A35-B35/u35-census.tsv) covers all 24,784 multisets of one to four informative binary columns on three to five named tips. Each column has at least two C tips and at least one A tip. We kept every named starting tree, giving 2,508,852 alignment and start combinations. The [search](../tests/topology_family/u35_census.py) uses literal two-state Sankoff prices. The [native batch](../tests/topology_family/u35_census.cpp) prices the plain and conflict-cover charts at every relevant ceiling. Both counts must agree with the literal trees.

| Event | First tips × sites | Affected alignments | Affected starts |
|---|---:|---:|---:|
| Better seed, worse continuation | 4 × 3 | 11,957 | 47,798 |
| More paid joins, worse continuation | 4 × 3 | 7,454 | 19,855 |
| All highest clade priorities fail | 5 × 2 | 5,090 | 25,740 |
| All highest rule priorities fail | 5 × 2 | 5,090 | 25,860 |
| Strict proof consumes room for ties | 3 × 2 | 23,492 | 150,210 |
| Quote and cover jointly cheapest | 5 × 2 | 18,059 | 281,983 |

These events overlap. The temporal test has a different denominator below. “First” means fewest tips, then fewest sites, then mask tuple and physical start in the registered order. This establishes minima within the tested box. The [standalone replay](../tests/topology_family/u35_examples.py) builds the NNI fan by a one-clade difference, recovers exact support and verifies the [payments](A35-B35/u35-replay.tsv). All 40 [one-step tests](A35-B35/u35-deletions.tsv) lost the selected event.

### Seed and budget reversals

Use ancestor `AAA`, tips `CCC CCA AAC AAA`, start `15,13,12`. Reserve one complete rooted NNI fan and spend the remaining whole prices on an initial sorted fan. Keep the earlier tree on ties and never charge twice for a name.

| Allowance | Initial offers | Chosen score | Final NNI score | Paid | Final SPR score | Paid with SPR |
|---:|---:|---:|---:|---:|---:|---:|
| 28 | 2 | 6 | 4 | 20 | 4 | 44 |
| 32 | 3 | 5 | 5 | 24 | 4 | 44 |
| 36 | 4 | 4 | 4 | 28 | 4 | 52 |

The third offer selects `15,13,5`. The next fan misses all three winners. The larger allowance changes how the walk divides its work. A longer prefix of one fixed history with a retained incumbent cannot make that incumbent worse. One full SPR fan repairs this example. The replay also preserves the [seven-tip U31 reversal](A31-B31/u31-shrink.tsv), where three paid SPR rounds leave the better initial seed at 32 and the other at the optimum 31.

### Misleading exact counts

Use ancestor `AA`, tips `CC CA AC AA AA` and start `31,29,21,20` at 4. Omitting tip five leaves six projected winners. Sum their nontrivial clade frequencies or whole rule frequencies on each projected NNI proposal. Both queues put `31,23,21,20` first with weights 5 and 6. It costs 4. The third proposal `31,29,21,5` has weights 4 and 5 but reaches 3, the physical optimum with 30 names. Projection and one trial cost 75 joins. Refunding the projection pays for the full six-name fan and finds 3. Exact support on a restriction can steer a physical test. It cannot certify that a proposal is safe to omit.

### Score before count

For ancestor `AA`, tips `CC CA AC` and start `7,5`, two winners cost 3 against the independent-site floor 2. A strict fill proves the price in nine joins. A direct equality fill needs 18. Spending those same 18 on proof first leaves the score certified and the family unavailable. Full recovery needs 27 in this order. A refused count carries no partial mass.

### Complementary search and proof

Use ancestor `AA`, tips `CC CA AA AC AC` and start `31,29,21,17` at 4. The first quote `31,29,25,17` costs five joins and lowers the entry to 3. All four fills recover the same 14 winners with ample budget.

| After the known start | Plain | Conflict cover |
|---|---:|---:|
| Direct | 284 | 284 |
| Buy first quote | 218 | **184** |

Only the combination completes at 184 joins. The cover still incurs scalar work. This is the small counterpart of the [U33 examples](../tests/topology_family/u33_example.py), replayed with all final deletions.

### Same grammar, different next purchase

Use ancestor `A`, tips `C C A A` and start `15,14,12`. Let X be `15,14,10` and Y be `15,14,6`. Grant X and buy Y's two missing rules, or grant Y and buy X's two missing rules. In either case all three active names win at 2, both slots are occupied and the entire grammar is identical.

Now grant X to both. The first history still owes both Y rules. The second releases both X payments. Only the second can buy `3 → 1,2` and `15 → 3,12` together and reach the unique active winner at 1. Removing either new rule prevents the gain. Every held rule occurs in the active language. No withdrawal or dormant production explains the difference. Keep the [actual payments](A35-B35/u35-time-history.tsv) in the state key.

The [literal temporal search](A35-B35/u35-time-census.tsv) stopped after the first successful size. With three tips, three distinct initial and donor names already cover the entire language, at any width. At four tips and one site 765 of 1,365 start and donor pairs give equal positive payments. Across ten alignments, 14,640 of 66,840 offers that passed the availability, score and asymmetric-room filters lower the price and need every added rule. This denominator counts offers by target topology after choosing an unordered donor pair. Two target trees can request the same missing set.

A [second implementation](../tests/topology_family/u35_time_box.py) covers the [whole three-to-five-tip box](A35-B35/u35-time-box.tsv). It recovers those literal counts and finds 92,697,610,620 successful offers among 548,833,622,160 candidates. Simultaneously permuting the seed and both donors permutes the alignments bijectively. We weight each representative by the number of such triples in its orbit and use one bit per alignment. An improving tree must use the entire requested set. If any cheaper tree uses a strict subset, at least one requested rule can be omitted. This gives a check against the literal per-rule deletions.

### When two released slots double a count

The [local d10 repairs](T35.md#payment-identity-and-verification) give a physical test of this mechanism. We followed **all 57 pairs** with the same grammar, the same room and different payments after the second grant. Within each pair, the next purchase and the third physical draw agreed. The third grant left different room in 33 pairs. The [extra quote](../tests/topology_family/u35_refill.py) asks how many winners the next available purchase would buy in each actual bank. It leaves the filed T35 histories intact.

| [Pairs](A35-B35/u35-refill.tsv) | Same price and count | Same price, 1.5 times the count | Same price, double the count |
|---|---:|---:|---:|
| Same room after release | 24 | 0 | 0 |
| Different room after release | 1 | 1 | 31 |

These are paired comparisons from 33 repairs. Some pairs share a history. The 32 count changes came from 19 repairs. On `fresh-0-0-2`, attempts 1 and 3 both have 32,768 winners at 631. The third grant leaves one slot in attempt 1 and three in attempt 3. Only the latter can buy the two names needed to reach 65,536. In the one negative control with different room, `fresh-5-1-0`, two and three slots both suffice for the best offer.

For each of the [86 distinct states](A35-B35/u35-quotes.tsv), we priced additions at the actual remaining capacity. A second calculation removed the paid optional permissions and required them in the optimal purchase. The two calculations agreed exactly on the new rights, score and count. We also priced each resulting grammar directly and tried removing each new permission. All 199 deletions changed the result. The first calculation took 61,724,583 grammar work units and the second 67,342,818. This retrospective test makes no new grant and enters no funded policy result.

The [small replay](../tests/topology_family/u35_examples.py) checks a corresponding four-tip example. Keep the same alignment, start and X above, but use the former request `15,3,12` as Y. This is the only winner at 1 in the active grammar. Grant Y to both histories. Only the history that bought Y releases both payments. It can add `11 → 3,8` and `15 → 4,11` to admit `15,11,3`. Neither rule alone changes anything. Together they double the count at 1. This is a follow-up example outside the registered score test.

## An SPR barrier with six tips

The [additional census](A35-B35/u35-spr.tsv) ignores all schedule choices. It asks whether an entire connected component of equal-price rooted SPR neighbors sits above the optimum with no improving exit. The search covers three through six named tips at widths one through five, plus seven tips through width four. There are no such traps anywhere through four columns in this box. The first occur at six tips and five columns. Among 5,161,128,840 named starts there are 10,620 trapped starts, including 2,700 in nonsingleton components and 1,440 in nonsingleton components exactly one point above a unique winner.

The [enumerator](../tests/topology_family/u35_barrier.py) uses sorted rows and one representative per column permutation because this property is invariant under every relabeling. It enumerates all starting trees of the representative. To recover the named multiplicity multiply n! by the factorials of equal-column multiplicities, divide by the factorials of identical-row multiplicities and by the number of column permutations preserving the row multiset. The weights recover the full multiset denominator in each size. Ordered queue tests above retain every physical label.

Here is the [two-tree obstruction](A35-B35/u35-spr-examples.tsv).

~~~text
UA  AAAAA
1   CAAAA
2   ACCAA
3   ACCAC
4   CCACC
5   CACCC
6   ACCCC
~~~

The seed `63,62,54,38,6` scores 9. The sole winner `63,62,60,56,24` scores 8. The [independent neighborhood replay](A35-B35/u35-spr-replay.tsv) finds a path of three moves with peak 10. Every one-tip or one-column deletion loses the trap from the restricted seed, even allowing ties. A test that spends its entire budget on neutral moves can never solve this example from that seed.

## Why the paid U34 walk stopped at 117

The U34 random input `new-12-20-1` has 13,749,310,575 named trees. The [literal oracle](../tests/topology_family/u35_band.py) retains branch ancestry and holds the cap at 118. It emitted every tree through that cap. Repricing and [building the induced SPR graph](../tests/topology_family/u35_routes.py) gives the following [levels](A35-B35/u35-band.tsv).

| Price | Names | Equal-price edges | Edges down | Connected to the winner through 118 |
|---:|---:|---:|---:|---:|
| 116 | 1 | 0 | 0 | 1 |
| 117 | 124 | 246 | 11 | 124 |
| 118 | 1,982 | 6,360 | 1,898 | 1,929 |

Only one of the [16 components at 117](A35-B35/u35-components.tsv) touches the winner. The 18Q and 54Q blind continuations from U34 both missed it. Q is n times 2^(n−1) joins. Both need a peak of at least 118. Here are the [shortest routes at that peak](A35-B35/u35-routes.tsv).

| Paid continuation | Tied component | Winning clades at start | Distance | Routes | Distinct first moves |
|---|---:|---:|---:|---:|---:|
| 18Q | 65 | 0 | 8 | 18 | 4 |
| 54Q | 2 | 1 | 9 | 6 | 1 |

The unique optimum gives an exact binary support indicator for each nontrivial clade and whole rule. We checked all [shortest path layers](A35-B35/u35-layers.tsv), including the alternatives at each step. After 18Q, three of the four possible first moves have zero overlap and one briefly gains the clade with mask 5. All are back at zero on moves two and three. The first mandatory winning cherry has mask 24 on move four. Cherry 640 follows on move five. The final SPR move takes support from two clades and two rules to ten and eleven.

After 54Q, the sole [shortest first move](A35-B35/u35-first-moves.tsv) loses cherry 24, the only winning clade and rule at the seed. [Insisting on keeping it](A35-B35/u35-constraints.tsv) permits a ten-move route at the same peak. Monotone support can cost a move even with the true winner in hand. This is diagnostic information. It never entered an offer queue.

### Paying for an escape

The [intervention](../tests/topology_family/u35_escape.py) replays each blind U34 history from its original boundary. At the checkpoint, freeze the current seed. Continue to prefer the cheapest unexpanded tree and break ties by fewer shared clades or fewer shared whole rules **with that seed**. The blind control retains its U34 draw order. Stop after the first complete neighborhood that improves the price or a total search spend of 108Q. Finish with the nine-row chart inside 216Q. Independent insertion and restriction reconstruct the moves and all fresh payments.

| Switch | Queue | Total scans | Search joins including PR | Feature reads | Entry | Completed with all ties |
|---|---|---:|---:|---:|---:|---|
| 18Q or 54Q | Blind | 870 | 2,557,968 | 0 | 116 | No |
| 18Q | Fewer clades shared | 416 | 1,274,076 | 1,060,260 | 116 | Yes, 4,146,244 joins |
| 18Q | Fewer rules shared | 599 | 1,737,000 | 1,590,633 | 116 | Yes, 4,609,168 joins |
| 54Q | Fewer clades shared | 505 | 1,512,888 | 1,256,230 | 116 | Yes, 4,385,056 joins |
| 54Q | Fewer rules shared | 554 | 1,650,036 | 1,507,572 | 116 | Yes, 4,522,204 joins |

All five distinct histories reached 116 without reading the goal. The same [chart](A35-B35/u35-cap-cost.tsv) needs 2,872,168 joins at 116 and 7,133,073 at 117. The blind history can still certify 116 with a strict pass. Spending the proof fee of 1,087,328 first leaves enough for equality only in the 18Q clade intervention. These are [paired retrospective tests](A35-B35/u35-interventions.tsv) on a single selected alignment. The fresh U35 input reuses the case label with a different seed and has 38 winners at 117.

### Reducing the actual stall

After each deletion, restrict the original seed, retain the ancestor and U34 draw key, execute PR and rerun the blind 18Q continuation. Keep an edit only when the endpoint is exactly one above a unique winner and has at least one neutral neighbor but no improving exit from the entire neutral component. Two neighborhood implementations check reachability. Seven deletions leave [12 tips and 13 sites](A35-B35/u35-stall.tsv). PR gets 74, continuation gets 73, the [28 tied trees](A35-B35/u35-stall-component.tsv) cannot escape on ties and the [independent optimum](A35-B35/u35-stall-oracle.tsv) is 72. All 25 final deletions lose the predicate. The [trials](A35-B35/u35-stall-edits.tsv) and [paid path](A35-B35/u35-stall-path.tsv) distinguish this result from simply restricting a stalled tree.

## Preserving an intrinsic fill failure

Start with the eight earlier PR and conflict-cover refusals. Charge the same prefix even when substituting a perfect entry price. [Seven](A35-B35/u35-minima.tsv) still fail both ceilings. The eighth, `test-11-20-2`, costs 2,600,251 joins at the paid price but only 1,687,299 at the optimum against a limit of 2,433,024. It drops out before shrinking.

Each retained edit must exceed the ceiling under **both** prices. Try sites in descending order, then tips, and restart on success. The smallest remaining width is ten at 12 tips. Even with the paid seed already optimal at 48, completing all 116 winners takes 5,914,015 joins against 5,308,416. All 170 final single deletions across seven survivors lose at least one of the failures. The [stages](A35-B35/u35-intrinsic.tsv), [edit log](A35-B35/u35-edits.tsv) and [literal answers](A35-B35/u35-oracles.tsv) certify local deletion minimality for this policy and order. The stronger screens in [U35](U35.md) have a separate cost model.

## Keep this line recurring

Freeze the question and the start order before each search. Record negative cells, every paid action, the smallest survivor and one counterfactual that removes the obstruction. Keep true minima in a finite box separate from deletion minima on larger inputs. Recheck old cases whenever the policy changes. The next comparison should cross strict descent, equal-cost exploration and a one-point uphill allowance with and without diversity among ties. Include the six-tip barrier, both U34 seeds, the 13-site reduction and fresh blind starts. Report score, proof, complete family, support and payment ownership separately.
