# Another exchange with Strassen LIV

[Campaign 38](A38-B38.md) · [Earlier review](strassen-A38.md) · [Independent tree study](../../strassen/composition/campaign54_trees.md) · [Local regraft replay](../tests/topology_family/u38_spr.py)

The [previous comparison](strassen-A38.md) ended at `ac5387c`. This review includes the next sixteen committed changes through `190315db8fdba76f9545101c870bd86e21513537`. We tested the tree findings on our own data and retained the adverse examples. The replay has no dependency on the Strassen checkout.

## What survives a different topology edit?

Strassen used our five named 95-tip templates, kept 26 questions, and repaired a seven-question extension on exchanges, rooted NNIs and subtree prune and regraft moves. One template changes. Each other template stays fixed. A minimum Hamming distance of three on binary answers tolerates one wrong answer. All addresses below use the original bit positions. Template indices start at zero.

Our [physical enumeration](A38-B38/u38-spr-union.tsv) recovers **184,350 different outcomes** across these five edit classes after exclusions and deduplication. Retain all descendants of a pruned clade, suppress its old parent, and try every node of the remaining tree, including its root. We independently recover the [58 misses on cherries and 376 on larger clades](A38-B38/u38-spr-physical.tsv). Both of the proposed repairs work on this domain.

* `old33` keeps the original questions.
* `new33` replaces the fourth addition $60,96\mid98$ by $3,60\mid7$.
* `append34` retains everything and also asks whether $\{9,57\}$ is a clade.

Now allow three tips to be gathered and resolved even where they originally shared no cherry. The [U38 protocol](U38.md#five-templates-on-95-tips) counts edit events. Its denominator differs from the number of distinct regrafted trees above.

| [On 374,588,190 no-cherry events](A38-B38/u38-spr-gather.tsv) | Exact collisions | Events at distance below three |
|---|---:|---:|
| old33 | 0 | 963,213 |
| new33 | **3** | 559,912 |
| append34 | 0 | 258,916 |
| U37 repair39 | 0 | 859 |
| [U38 repair43](A38-B38/u38-gather43-summary.tsv) | 0 | 0 |

All three [exact collisions](A38-B38/u38-spr-equal.tsv) gather tips 3, 9 and 128 from template 4 and attach them at residual node 148. All three resolutions agree with template 3 on `new33` despite a symmetric difference of 52 clades. The replaced question distinguished them. Buying the additional clade preserves this particular distinction.

The converse also fails. Our [24-question gather solution](U38.md#compact-physical-tests) loses distance three on an exchange and a larger regraft. Two exchanges become confusable after a known damaged tip is removed. [Three physical counterexamples](A38-B38/u38-spr-misses.tsv) suffice because one exchange fails both tests.

## A minimum common panel in the 61-question pool

A pair requires at least three differing answers. After suppressing all questions naming any one **known** failed tip, it must retain at least one difference. These are alternative damage models. A receiver facing both errors together needs a separate guarantee.

Start with 179,216 different masks of differing answers from gathers and 6,970 from the regraft comparison. Delete redundant supersets. This leaves [3,335 constraints](A38-B38/u38-spr-joint.tsv) before expanding the known-tip condition. Add missed constraints as needed, retaining the witness for each change. [Twelve rounds](A38-B38/u38-spr-rounds.tsv) finish with 172 active requirements. The [search trace](A38-B38/u38-spr-proof.tsv) rules out 24 questions in 55,356 calls. A panel of **25** passes both domains. The minimum refers to this pool.

The [panel retaining 23 old questions](A38-B38/u38-spr-panel.tsv) is easy to install. Drop index 31 and add 45 and 51 in the `union` block of the [pool](A38-B38/u38-guards-panels.tsv). This replaces $7,60\mid128$ by $3,7\mid60$ and $3,60\mid7$. It has a hardware weakness. Both new questions refer to one physical triple. If that address can corrupt both answers, the minimum number of differing addresses on the regraft domain is two.

**Use the first of two distinct-address solutions as the next frozen control.** Both keep 22 of the original 24. Read all indices from the same zero-based `union` block. The [exchange search](A38-B38/u38-spr-common-search.tsv) found no solution with a single removal and two additions. It found exactly two with two removals and three additions.

| [Drop](A38-B38/u38-spr-common.tsv) | Add | Different addresses | Minimum distance on gathers | On regrafts |
|---|---|---:|---:|---:|
| 50, 56 | 0, 40, 51 | 25 | 3 | 3 |
| 50, 58 | 0, 39, 51 | 25 | 3 | 3 |

The [common-address test](../tests/topology_family/u38_blocks.py) counts a triple once across all orientations. The [physical rescore](A38-B38/u38-spr-checks.tsv) checks the selected panels against the full gather family. The 25-question lower bound still applies since common-address protection also protects against a single wrong bit.

For an **unknown** failed tip, even the 269-question diagnostic leaves 85 larger regrafts, nine single moves, three NNIs and six exchanges ambiguous within their classes. Deduplication across classes is necessary before totaling them. The next comparison needs the same unrestricted clade-and-triple test that proved [five intrinsic gather failures](U38.md#what-changes-if-an-entire-tip-fails).

## Which response should the chart buy?

The [independent third-arm experiment](../../strassen/composition/campaign54_trees.md#the-exact-recipient-and-a-cheap-implementation) reprises the U35 control and adds twelve new ten-tip inputs at six, eight and ten sites. On third mask 55, profiles 748 and 932 both have minimum ten and three physical winners. Against right row 43088 their costs are eleven and ten. Neither the scalar minimum nor its multiplicity suffices as a reusable key.

Across unrestricted partitions, projected keys with writes reduce 32,338,802 literal units to 25,235,284. After price pruning, PROJECT takes 1,278,814 against 1,261,961 for BLOCKS. The U35 partial filter takes 296,209 against Eight's 314,250, with shared catalogue requirements. The [U38 comparison](U38.md#responses-to-the-third-arm) also found redundant responses after filtering. Pricing the full vector, preserving every physical tie and installing it consumed the gain. Compare projection only at the same stage, with the same support obligations and the same catalogue lifetime.

In Strassen's [refund test](../../strassen/composition/campaign54_trees.md#spending-the-fee-on-additional-attempts), ranking by matching site splits at eight offers wins five of twelve against blind order. When blind search can spend the same fee on additional offers, ranking wins zero and loses seven. [U38](U38.md#paid-steering-cues) separately prices refunds across queues. Keep the queue boundaries, permission reads and pool transfer explicit.

## What can be learned from the cheap failures?

The [minimum-release observation](../../strassen/composition/campaign54_trees.md#which-site-floors-may-be-forgotten) eliminates all optimum names on five of fourteen inputs. On draw 6-2 it preserves the minimum and only 168 of 1,128 names. [Our reduction](S38.md#smallest-loss-from-insisting-on-the-most-site-floors) reaches the first complete failure at five tips and four columns and gives unbounded additive loss with distinct sites.

[Joint budgets](S38-vectors.md) give a more useful certification test. At the same size, an infeasible vector can lie halfway between two feasible ones. The full four-site census distinguishes 291 such allocations from 55,572 failures separated by [21 fixed prices](S38-vectors.md#the-sharp-price-bound-without-a-coefficient-limit). On d10 one weighted row recurs in seventeen proposals. The [target-score calculation](A38-prices.md) reduces all midpoint tests to just two necessary disjunctions. Each catches an explicit 628 allocation that escapes every local linear price. The d10 setup and the 6,007 unconditional rows are part of this statement.

## Implications for the next comparison

1. **Ask for the actual decision.** The [sender experiments](../../strassen/composition/campaign54_sender.md) find 1,665 first readings that detect a change of prior but fail to separate at least one required pair in every case. In 30 instances each sign separately needs three ternary digits and a shared set needs four. Apply this test to the [five-tip target switch](U38.md#a-smallest-target-switch). Compare a shared set of questions with a shared answer code and with an instruction book allowed to depend on the paid history. The [public sensor study](../../strassen/composition/campaign54_sensor.md) distinguishes a single transient error from a persistent address fault. Keep access fees for repeated reads even if a repeated answer conveys no new information.
2. **Preserve the next physical edit.** The [edit study](../../strassen/composition/campaign54_edits.md) distinguishes answering a bounded sequence from restoring the original service after each update. The [Jones triples](../../strassen/composition/campaign54_jones.md) and [time cuts](../../strassen/composition/campaign54_chronology.md) give higher-order conflicts and repeated charge controls. Repeat the test on zero-edit changes around the [three anchors](B38.md#a-zero-edit-change-matters). Reuse must retain enough state for the next operation.
3. **Choose memory and reuse together.** The [page selection](../../strassen/composition/campaign54_cuts.md) and [shared execution orders](../../strassen/composition/campaign54_memory.md) motivate measuring peak live bytes on a fixed sequence of paid histories. The [T38 lifetime test](T38.md#what-if-the-price-is-needed-more-than-once) already separates a useful price label from a profitable purchase. Test repeated service at the observed intervals with explicit eviction, realized reads and independent replay.
4. **Record when the next address becomes known.** In the [editable mask experiment](../../strassen/composition/campaign54_masks.md#why-an-optimal-action-can-be-cheaper-just-once), two histories on reversed menu 1 allow a common decision until slot nine is inserted. On menus 18 and 22 a 13-bit linear observation can suffice with a subsequent log. Updating those readings after each insertion without the log requires all 14 bits when the original rows must be retained. The [late address experiment](../../strassen/composition/campaign54_splices.md) also distinguishes knowing the edit before storage from learning it later. Apply this to sibling quotes. Freeze the same paid records, announce the next grant either before or after selecting the retained state, then test a new insertion and a withdrawal separately. Price both log replay and direct updates.
