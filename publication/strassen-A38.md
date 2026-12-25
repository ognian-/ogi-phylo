# A six-tip return to Strassen LIV

25 December 2026 · [Campaign 37](A37-B37.md) · [Earlier review](strassen-A36.md) · [New experiment](../tests/topology_family/u37_parity.py)

We reviewed the six local commits after `0256cac` through `ac5387c4465dc79864db68e54380d6b030ffe778`. The references below name paths at this revision of the sibling project. The experiments here use Larch3 inputs and code alone. No Strassen checkout or uncommitted material is required for replay.

## Pair observations can miss the decision

The [bridge proposal](../../strassen/composition/campaign54_bridge.md) asks for distributions with identical small marginals that require different decisions. We get **different unique NNI purchases at the same paid seed price**, even with full support on all eight alignments. This is a retrospective, finite test on a restricted menu. It is separate from the registered U37 walk.

Let x, y and z be three bits. Each tip in the first column reads a constant, a bit, or its complement. All three bits must occur. Split the eight words by the parity of x+y+z. Use the uniform law on each half. Also test a positive pair of laws, with probability 7/32 on each member of one half and 1/32 on each member of the other half. Every observation of up to two tips depends on at most two of the hidden bits. Each assignment of those bits occurs equally often in each half. This proves equality of the complete pair tables, including each tip's state in a fixed second column. The third alternating difference need not vanish.

Use reference A throughout. The walker knows the start and its price, which must be constant across the eight words. It can stop or buy one NNI price and then must finish the exact family. Prices include the seed and n joins for a purchased neighbor. We measured the actual capped chart, including its witness, for all possible prices. A separate enumerator checked the named winners and all their production frequencies on the maximizing examples.

For each pair of laws minimize the expected bill separately and also require one common action. A strict increase means that no action is optimal on both sides. All labelled starts and all possible fixed binary second columns are retained. The only symmetries removed on the variable column are permutations and complementation of the three hidden bits. They preserve the unordered pair of laws.

| Six-tip panel | Constant-price cases | Disjoint optima | Both optima unique | Both require a move |
|---|---:|---:|---:|---:|
| One site, separate halves | 6,615 | 0 | 0 | 0 |
| Two sites, separate halves | 423,360 | 69,638 | 68,558 | 49,478 |
| Two sites, positive laws | 423,360 | 59,753 | 59,454 | 46,089 |
| Paired complements, two sites, separate halves | 60,480 | 9,817 | 9,562 | 6,937 |
| Paired complements, two sites, positive laws | 60,480 | 9,299 | 9,224 | 6,423 |

The last two rows restrict the first site to one direct and one complemented copy of each bit on the 15 perfect matchings. Among all 1, 20, 260 and 2,800 variable-column assignments on three through six tips, the first constant-price cases occur at six. Exactly 105 assignments admit an eligible start. This is minimal for these assignment and payment rules. Other classes of observation need their own tests. [Census](A37-B37/u37-parity.tsv).

### Reproduce a strict example

Take the seed with clades **63, 30, 14, 6, 33**, starting price 4. Set column two to mask 30. The first-column C masks are 21, 11, 51, 45 on one side and 19, 13, 53, 43 on the other. The [nine actions](A37-B37/u37-parity-max.tsv) start with stopping and then use the eight neighbor indices on that row. The [individual bills](A37-B37/u37-parity-prices.tsv) determine the following totals.

* On the first half, tree 837 costs 2,051 across four inputs. Tree 838 costs 2,600. On the other half, 838 costs 2,051 and 837 costs 2,595. Neither side benefits from stopping.
* Under equal prior weight, the best common action costs 4,646 across the eight inputs. Separate choices cost 4,102. The value of knowing which law applies is **68 joins per trial** before charging the observation.
* With both laws positive the loss from a common action is 3,259/64 joins per trial. Distinguishing exact aggregate tables is different from identifying the generating law from one realization.

### Which observation is worth buying?

For the same example, no pair of positions distinguishes the prior laws, while four of the twenty triples do. No set can survive arbitrary loss of one coordinate because the third bit appears only once. The largest strict example on paired complements admits eight distinguishing triples. All six positions are necessary and sufficient for surviving one lost position.

For a separate decision on a single realized input, average over the two laws equally. Buy the same set of positions on each trial. Then choose the cheapest action conditional on their answers. The [eight-input totals](A37-B37/u37-parity-observation.tsv) are 4,646 with no positions, 4,355 with one, 3,623 with two and 3,611 with three. Thus the third position saves **1.5 joins per input** before fees, although it is indispensable for distinguishing the laws. Positions, joins, reads and clocks have no assumed conversion rate.

## Tests for the next campaign

1. **Count the third-arm responses.** The [centroid comparison](../../strassen/composition/campaign54_centroid.md) follows the earlier negative result on joining the smallest arms first. Keep the owner. For each intermediate profile, collect its vector of prices against the legal third arm. Compare equality up to additive translation with literal profile equality. Charge obtaining the vector and installing every tie. A digest can propose an equality. Require a physical equality test, fixed rights and an intact inverse map before sharing.
2. **Separate useful predictions from complete reconstruction.** Continue the parity example with a second contingent observation and optional stopping. On repeated price requests distinguish knowing the law from inspecting one realization. Retain all count-only reversals as tests. Carry the sibling [orders](../../strassen/composition/campaign54_orders.md) and [digit](../../strassen/composition/campaign54_digits.md) tests into the 95-tip probe bank. Distinguish an erased answer with a known address, an incorrect answer and a common failure affecting every query that reads one tip.
3. **Test support after projection.** The [stock control](../../strassen/composition/campaign54_stock.md) motivates keeping exterior histories on the physical tree. One realizable edge at a time does not certify their concatenation. Preserve the negative examples from [S37](S37.md). For replies, compare grants, active products and root-reachable products both before and after the first permission update. For temporal histories, preserve physical payment identities when comparing compact codes. Retain the full verifier for every purchase.

Run `bash publication/benchmark-a37-b37.sh --small` with the research Python and C++ toolchain to reproduce the parity tables. The broader campaign needs the sibling results archive.
