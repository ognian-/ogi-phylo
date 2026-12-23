# A25 · A six-child key for conditional Fitch search

[Results](A25-B25/a25-suffix.tsv) · [Frozen choices](../tests/topology_family/a25_suffix_protocol.txt) · [Reader](../tests/topology_family/a25_suffix_source.py) · [Independent replay](../tests/topology_family/a25_suffix.py)

A17 searched for suffix permutations that separate a set of conditional prices on d6. A negative answer to a cheaper one-site question can prune a subtree of that search. The Strassen campaigns found that a complete prefix index helped on shuffled inputs and hurt on the original ones. Sampling a few keys to decide when to index cost too much. We tried a reuse trigger and a different way to represent the same DP lookup. **Packing the six observed Fitch masks into one word saved validation reads on all seven panels.** The trigger cost more than either constant policy on all seven when its own requests were included.

## What equality must preserve

A suffix adds six specific children to an existing partial tree. Let $L$ be the set of slots still available, $v$ the current Fitch mask at the target character and $u_i$ the mask of child $i$. The character must end at mask 8 on this panel. For every $i$ in $L$, removing $i$ fixes the new clade and gives state $v\\cap u_i$ when the intersection is nonempty, otherwise $v\\cup u_i$. Reject a banned clade. An unsuccessful state has no successful continuation at this character. All positive continuations still require the complete price test.

For the negative cache we need $L$, $v$, the $u_i$ on $L$, and all banned proper submasks of $L$, including the empty mask if banned. These data determine every descendant transition. No name or mode is needed in addition. This equivalence holds for this one-site decision. Joining all characters and comparing the resulting prices still uses the original named children.

Write $w=\\sum_{i=0}^5 u_i 2^{4i}$, and tabulate $M_L=\\sum_{i\\in L}15\\cdot 2^{4i}$. Then $w$ bitwise AND $M_L$ encodes precisely the needed tuple given $L$. Six four-bit masks take 24 bits. The ban list similarly fits in one 64-bit subset vector, and a precomputed mask can keep just the proper submasks. The first version uses both encodings. An additional control keeps the original ban list and packs the character alone. This isolates an important asymmetry. Most menus have very few bans.

## Reads on the same search

The [accounting](A25-B25/a25-suffix.tsv) separates suffix coordinates and index reads from the final pricing bill. Direct reads one coordinate per remaining child. Prefix caches the shorter tuple obtained by removing the highest set bit and charges both the lookup and each newly read coordinate. Switch uses direct validation up to the second repeated remaining set on the same menu, charges one collision test per request until then, and uses the prefix method subsequently. It buys no preliminary sample. The packed versions charge six input reads and then two reads per query, the data word and the lane mask. This is a count of accesses in this model. It excludes instruction costs, allocator costs and dictionary hashing.

| Menu | Menus | Direct | Prefix | Switch | Packed character | Full price coordinates |
|---|---:|---:|---:|---:|---:|---:|
| Native | 308 | 18,211 | 20,703 | 24,960 | 15,310 | 813,335 |
| Shuffled | 308 | 55,559 | 49,583 | 63,382 | 40,890 | 3,832,596 |
| Rarity | 308 | 26,145 | 26,506 | 31,772 | 18,636 | 174,668 |
| Carriers | 308 | 33,131 | 34,380 | 44,495 | 24,552 | 3,318,155 |
| Combined | 308 | 18,981 | 21,668 | 26,053 | 15,956 | 68,088 |
| XLI held | 282 | 50,935 | 45,295 | 57,575 | 37,878 | 3,566,138 |
| Additional | 291 | 53,563 | 47,572 | 60,293 | 39,742 | 3,789,677 |

On the extra menus the two-word ban test costs 38,121 accesses against just 9,146 original ban comparisons. The character-only version saves 13,821 reads while retaining the same ban comparisons. Counting the complete price coordinates too makes that saving less than 0.4% of the three categories combined. The opportunity is to exploit similar structure in the expensive final test. There is no measured end-to-end speed claim.

All five implementations traversed the same sequence of target states with identical negative-cache hits and recovered the first full separator in the original order, or certified an empty search. The source enumerates every legal permutation to form the expected first index, which is withheld from the search. The additional six-child sets are disjoint from all six preceding panels in this extraction and from one another. The underlying alignment and physical parents are shared. The results only establish the comparison for these menus.

## Reproduction

The archived 2,113 menus contain target coordinates, charged labels, legal masks and first-index controls. The main driver [checks their digest](A25-B25/a25-suffix.sha256) and replays the schedules with the Python standard library. The optional extractor reads the supplied Strassen project at revision `34e81b2`, specifically its A17 projection and campaign 41 held menu choices. Both files are pinned. The extraction uses Python assertions.

~~~sh
data=../ogi-phylo-results
src=$data/larch3-A25-B25.utnRMJaI/suffix
tmp=$(mktemp -d)
cp "$src/suffix.json" "$tmp/"
python3 -B tests/topology_family/a25_suffix.py "$tmp"
cmp publication/A25-B25/a25-suffix.tsv "$tmp/a25-suffix.tsv"
~~~
