# B34 · Which outside counts does a purchase need?

The [B33 purchase filter](B33-replies.md) saved time when quoting decisions, but activation and exact counting still dominated. B34 moves that filter **ahead of outside counting**. On 21 d10 history changes this reduced integer products by 48.8% and took **0.461 of the dense method's CPU time** by paired median, including ancestor marking. With unchanged permissions and expanding offers, retaining more of the previous count was cheaper.

At the initial d10 grammar the filter requests 4,500 outside coordinates. Closing them under active parents marks 189,603 of 416,104 states. The outside pass needs 18,323,999 integer product additions, down from 67,999,474, and returns all 1,572 ordered purchases.

These are queries on the constructed score-629 recombination family. They do not prove global optimality or count the whole optimum family. The available offers and purchased splits are separate inputs. Making an offer available for pricing does not pay for either of its split names.

## What to mark

A menu consists of observed pairs of lower and upper names at a physical clade. The lower split divides the clade and the upper split attaches it to its sibling. Both names must still be unpaid. The [B33 decision rule](B33-replies.md#two-different-requests) chooses a tied intact and crossed pair, requires a legal continuation for each and reserves eligible names in a fixed global order. A purchase grants four distinct names. The requested answer contains the ordered balanced purchases and their exact gains. Some ties that could not yield a purchase are omitted.

The [native query](../tests/topology_family/b34_reply_queries.hpp) first applies the degree test and retains whole components that share names. It uses no price information for this step. With a fixed bank and grants alone, menus outside the retained set stay irrelevant. Changing the available offers or withdrawing grants instead triggers a rebuild from the current complete bank, including previously retired rows.

Write $I_p$ and $O_p$ for the paid inside and outside counts. A role below a retained middle needs only the daughter inside counts. A role above it needs the outside count at every parent state where its split occurs and the sibling's inside count. The middle's own paid outside count is needed too. Mark all such requests, including coordinates currently worth zero. Always compute every inside count, including the total at the root.

For each active product $p \to (x,y)$, mark $p$ if $x$ or $y$ is marked. A bottom-up scan suffices because the graph is acyclic. The implementation stops searching a parent's alternatives at its first witness. Start the outside pass with one at the root if marked. Work top-down, adding $O_p I_y$ only for a marked $x$ and $O_p I_x$ only for a marked $y$. Every incoming product of a marked child has a marked parent. Induction therefore gives the ordinary outside count on the entire marked set.

The [static envelope](A34-B34/b34-reply-envelope.tsv) is a control. It takes all possible menu middles and their upper placements, then closes over the whole physical chart, including products not yet active. On B34 this marks 219,059 states once. It needs no further marking while the same physical chart and bank of possible roles suffice.

## How to restore an omitted value

The [differential calculation](../tests/topology_family/b34_reply_counts.hpp) stores an explicit validity mask with each partial count. On a monotone grant, carry $O_x$ only if $x$ was previously marked and is still marked. For an old product contributing to such a child, $O_p$ was necessarily available. Add

$$
(O'_p-O_p)I'_y + O_p(I'_y-I_y).
$$

For a new product add $O'_p I'_y$ directly, even when the child already had a cached value. For a newly requested child begin at zero and add the **full new contribution from every active incoming product**. Treat both daughters symmetrically. After a withdrawal start from scratch. When the grammar stays fixed but availability changes, the inside counts and surviving outside entries remain exact. The pass then needs only the contributions to newly requested children.

The [three-tip control](A34-B34/b34-reply-fixture.tsv) has possible roots AB with C and AC with B. AB can resolve and AC initially cannot. AC nevertheless has outside count one through the second root choice. Requesting A marks A, AB and the root. The full outside count of C is one, while its omitted slot stores zero. Asking for C with the same grammar must restore one. Enabling the AC split at the same time brings an omitted parent into the ancestry of A. Both A and C now have outside count two. Treating the old zero as an exact count or ignoring previously unmarked parents misses a contribution.

On the [first Y draw](A34-B34/b34-reply-requests.tsv) in B33, eleven omitted coordinates became necessary and ten had been positive before the grant. In B34 the same test brought back thirteen outside coordinates, twelve of which were positive *before* that grant. Ten new contributions to previously marked children came from previously omitted parents. This happens even with the offer bank fixed.

## The measured branches

The [locked protocol](../tests/topology_family/b34_reply_protocol.txt) uses the B33 chart as development and B34 as the new test. For each chart we filter all initial offers, try the first eight distinct permissions and the first Y draw, and exercise three changes in the quoted bank without granting rights. We then buy the same first draw while expanding the smallest bank to all offers. Both routes must recover the same grammar, inputs, reservations and purchases. The [grant checker](../tests/topology_family/b34_reply_inputs.py) reconstructs the branches from proposal order.

The 21 B34 history changes comprise [twelve individual first draws](B34-enrichment.md), three pooled first draws and six second draws on their corresponding pools. Y, R and X pay one, two or three acquisition credits when both names are new. Four separate small changes grant the first intact double alone or the first 1, 8 or 32 distinct permissions. Separate controls repeat the unchanged RR pool, grant all remaining rights and reset the union to the initial permissions.

The [availability test](A34-B34/b34-reply-answers.tsv) keeps only the first stream's offers, then reveals the first twelve streams, then all twenty. At the smallest bank 40 menus have at least two active offers, but none needs a purchase quote. The first reveal restores 181,037 positive outside entries and gives 443 purchases. The final reveal restores 8,566 entries, 8,565 positive, and returns all 1,572 initial decisions. Blindly carrying only the smallest bank's retained rows would lose the entire first round. Expanding directly from the smallest bank while granting the first Y draw gives the same 1,366 ordered purchases as granting that draw with the full bank in view.

### What happened after payment

The [first purchase alone](A34-B34/b34-reply-purchases.tsv) gave exactly its quoted gain. Paying all 1,572 initial purchases together activated 6,292 physical products with 6,288 permissions. The gain was about $1.55724 \times 10^{126}$ trees, **0.0250% above** the sum of the isolated quotes. Combining permissions from different purchases can add trees that no single purchase admits.

Repricing from that grammar found 36 more purchases. **All 36 reused a middle bought in the first round**, each with four previously unpaid names. Their combined gain of about $2.99095 \times 10^{124}$ matched the sum of the new quotes exactly. The next quote contained a single purchase at [market 4640](../../ogi-phylo-results/larch3-A34-B34.5CDG4dw9/replies/B34/choices.tsv), which already had purchases in both rounds. A rule retiring a middle immediately after its first payment would miss every one of these continuations. The two complete payment rounds end the registered study.

As a [retrospective check](A34-B34/b34-reply-extra.tsv), the independent reader paid that third purchase, recomputed all counts and [repriced every live menu](../tests/topology_family/b34_reply_extra.py). It verified the quoted gain of about $5.90701 \times 10^{122}$. It still found 10,377 live menus, 915 retained menus, 3,082 menus with ties and one purchase. The new quote was about $5.00560 \times 10^{122}$. Even these four matching totals do not justify carrying the old quote forward. We did not pay this fourth quote or include this extra branch in the timings.

## What we charged

The [driver](../tests/topology_family/b34_reply.cpp) recomputes all states natively. On every update without withdrawals it also runs the B29 difference scan. In the [work ledger](A34-B34/b34-reply-charges.tsv), **prior** uses the difference scan through eight newly enabled physical products and a full count above that, following B31. **Cache** also allows a direct copy of a dense snapshot when the grammar stays fixed. Sharing an immutable snapshot could reduce that cost further.

**Demand** recomputes all inside counts and the dynamic subset of outside counts directly. **Envelope** shares that inside pass and uses the static subset. **Restore** uses the differential calculation wherever the previous partial snapshot is valid for an update. **Selected** carries Restore through eight new products and Demand above that. Cold starts and withdrawals use a fresh count. Every branch of the selected route receives only its parent's partial count, even though a full count exists separately for verification. The local price guard checks every paid middle and every active role input it uses, and only on surviving identical offer sets.

We report integer product additions and physical product visits separately. The [timing ledger](../../ogi-phylo-results/larch3-A34-B34.5CDG4dw9/replies/reply-cpu.tsv) charges activation, filtering, intact-list and target preparation, local pricing and reservation to every method. Dynamic methods pay for all ancestor marking on each query. The static method pays for its full envelope at startup. The initial chart and bank setup are charged once at the cold start. The primary count tests rotate their starting order and alternate the two direct outside passes. Each stage supplies one observation per method. Verification, writing receipts and destroying the returned snapshots are separate. State copying, allocation and scans inside the measured passes contribute to the times. Thread CPU times on the shared machine were affected by changes in clock speed. We emphasize the exact work counts and median paired ratios across stages.

At startup, demand counting made 35,239,690 product visits inside, 13,428,688 while marking ancestors and 22,143,933 outside. These 70,812,311 visits slightly **exceed** the 70,479,380 visits of the dense count. The saving comes from avoiding large integer products. The direct demand pass took 2.753 CPU seconds plus 43 ms of marking against 6.932 seconds for the dense pass. Including 59.291 seconds for initial reading and setup plus 0.133 for shared work put the first reply at 62.221 seconds for Demand and 66.356 for the dense pass.

### Results on the 21 histories

The [arithmetic totals](A34-B34/b34-reply-summary.tsv) and [paired timings](../../ogi-phylo-results/larch3-A34-B34.5CDG4dw9/replies/reply-timings.tsv) include the 21 updates only. Each added more than eight physical products. Thus the comparison with **Cache** is against a full count and **Selected** always used Demand. Read counts include the work of marking. The last two columns compare CPU charges for the same branch, including the shared work.

| Method | Integer products | Physical visits | Median CPU ratio | Faster out of 21 |
|---|---:|---:|---:|---:|
| Full | 2,162,257,560 | 1,480,066,980 | 1.000 | — |
| Difference scan | 2,629,083,403 | 1,421,981,443 | 1.461 | 2 |
| Envelope | 1,134,080,258 | 1,265,871,222 | 0.468 | 19 |
| Demand | 1,106,979,779 | 1,486,302,070 | **0.461** | 19 |
| Restore | 1,076,240,008 | 1,486,302,070 | 0.575 | 20 |

Demand reduced the outside products from 1,441,505,040 to 386,227,259. Keeping the full inside pass brought the overall reduction to **48.8%**, even after the marking pass raised total visits by 0.42%. The static envelope made 14.8% fewer visits than Demand but used 2.45% more integer products. Demand took 0.958 of Envelope's time by paired median. The small gap needs replication. Restore used the fewest products here but also needed to check and copy old counts and form differences.

Across these updates, 908 to 3,941 requests required 178,258 to 188,788 marked states. Every update introduced new ancestors. Of 351 restored coordinates across the branches, 298 already had positive outside counts when omitted. There were 252 contributions along new products from formerly omitted parents to children that remained marked.

The 21 changes left 169,757 live menus across the branches. Pricing the 31,036 retained menus recovered all 19,807 ordered purchases. Total charges for Demand were 129.855 CPU seconds, including 1.523 for marking and 2.718 for shared preparation, local quotes and reservation. The dense charge was 249.434 seconds. Two individual comparisons favored the dense method, Y0 and XR-all. Demand was faster than Restore on 17 of 21 pairs, even though its summed CPU time was higher than Restore's 128.455 seconds. The variation in clock speed makes the exact counts more informative than small timing differences.

Including one cold start together with those 21 branches gives 192.076 seconds for Demand, 198.425 for Envelope and 315.790 for Cache. These charges start with a supplied chart. Constructing that chart is a separate [enrichment cost](B34-enrichment.md#how-much-does-recounting-cost).

### Smaller grants and changes in offers

The registered rule won all four small changes, with a paired median of 0.418 of Cache's time. It also won all three actual payment tests at a median of 0.431. The eight-product threshold left room to improve. For the 144-product second round Demand took 3.152 CPU seconds. Restore took 0.872. The difference in inside work was large, with 34,006,173 active products and only 3,372,305 inside product additions needed for the differential count.

The [local guard](A34-B34/b34-reply-local.tsv) reused 2,346 price tables on the first purchase alone. Of 2,347 retained menus with unchanged offers and middle counts, one had a changed role input. The first eight grants also left one such menu with changed inputs. Comparing only the middle would have missed both changes.

With the grammar unchanged, copying a full snapshot won on **all three** changes of available offers. The three together cost 0.462 CPU seconds for Cache and 1.903 for Selected. The first reveal alone needed 18,037,944 products to restore omitted entries. At the final reveal, retaining only earlier eligible menus would lose 1,088 of the 1,572 purchases. Restoring the complete bank let the guard keep 514 prices safely.

### Repetition, full grants and withdrawal

Reoffering the second R pool submitted 382,249 permissions but added none. The guard retained all 425 filtered price tables, preserving all 284 purchases. Granting the 488,173 remaining permissions instead left no live offers. There was then no outside work, although the dynamic marker still inspected all 35,239,690 products looking for ancestors. Withdrawing all new permissions restored the initial paid products and all 1,572 decisions.

### Next test

Keep direct demand counting for large permission changes. Compare a static envelope stored across a series of changing queries with a dynamic mask that retains previously valid coordinates whenever the grammar stays fixed. Give both an unchanged-query shortcut and skip marking when no targets remain. Predeclare where each method applies, then measure the whole sequence including the first count, changes to the offer inventory, checking validity and restoring newly requested entries. Follow actual repeated purchases until the next complete quote is empty. Test a wider range of small grants for the differential calculation, including the later payment rounds.

## Checks and replay

The [independent reader](../tests/topology_family/b34_reply_physical.cpp) uses different parsing code and locates grants by the opposite daughter. Each history has a bit in a machine word. With those bits the reader checks the [exact least ancestor set](A34-B34/b34-reply-closure.tsv) for every history together in a forward scan, independently of the early exits in the native marker. A second pass computes whether each inside and outside count is positive under each history. The reader recovers the marked and omitted support counts, the outside product counts, and each placement used for an upper request. It also recomputes the [full integer count and all menu inputs](A34-B34/b34-reply-projection.tsv) after the first Y draw on B33 and the first complete payment round on B34.

At each stage the native comparison checks every inside count, the total, all marked outside counts and every retained price, tie, legal continuation, maximum, reservation and ordered purchase against the complete unfiltered calculation. The [Python audit](../tests/topology_family/b34_reply_check.py) derives requests from offer names, recomputes the components, expands every local product and reconstructs both the filtered and complete purchase orders. It checked 56,348 price rows and 7,512 purchases on the seven B33 stages and 303,623 rows and 34,512 purchases on the 36 B34 stages. All 21 history counts matched the [acquisition](B34-enrichment.md). Damaged demands and overstated reuse are rejected in memory.

The [replay driver](../tests/topology_family/b34_reply.sh) requires Bash, gzip, GNU core utilities, a C++20 compiler with GMP, and Python 3.11 or later with its standard library. Point it at the B32 and B33 archives and the complete sibling B34 enrichment. The read-only command verifies the [protocol digest](A34-B34/b34-reply-lock.sha256), [inputs and deterministic outputs](A34-B34/b34-reply-sources.tsv), reruns the independent physical and local proofs, reconciles machine times and compares all 16 public tables byte for byte. The full command repeats native acquisition too, using a fresh or empty destination. The recorded acquisition ran in stages. Times vary by host.

~~~bash
root=../ogi-phylo-results
run=$root/larch3-A34-B34.5CDG4dw9
tests/topology_family/b34_reply.sh --check "$run/replies" "$root"
tests/topology_family/b34_reply.sh "$run/replies-replay" "$root"
~~~
