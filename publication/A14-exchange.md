# A14 · Optimal trees in the recombination grammar of binary founders

[Implementation](../src/topology_family_exchange.cpp) · [Exchange criterion](strassen-exchange.md) · [Historical panel](strassen-founders.md) · [Metered runs](A14-B14/d10-exchange.tsv)

**The native grammar for seven d10 founders has 1,115 states and 980 productions.** Exactly 2,756,148,702,220,415,328,583,680,000 of its 7,689,101,093,520,633,180,979,200,000 candidate trees attain the minimum score of 629. The output grammar represents every minimum tree exactly once. The result is confined to this recombination experiment. Unrestricted d10 remains at 628–629.

## Commands

Use the research build. Supply one to eight resolved trees with the same reference, named tips and observed sequences. Use a fresh output directory and repeat the source list and options on replay.

```bash
larch3 symbolic-topologies --exchange --source first.pb --union second.pb --out exchange
larch3 verify-symbolic --exchange --source first.pb --union second.pb --result exchange
```

Every binary split is eligible, including edges carrying zero mutations. Tip order is bytewise by name. A production may be used wherever its **exact named parent clade** is reached. This can create new trees. A physical DAG's slots have separate joint-witness requirements. The command recomputes Fitch costs with the fixed reference and permits new internal assignments.

The command writes the source hashes, mask order, individual founder scores, optimum and exact counts to `RESULT.json`. The [state table](strassen/d10-states.tsv) maps each ID to its named clade, number of raw profiles and exact subtree count. A one-bit clade is a terminal. The last state spans all tips. In the [rule table](strassen/d10-rules.tsv) a row selects two child states jointly. The child containing the smallest named rank comes first. Summing products of child counts in state order reconstructs each count. Both tables, the [exchange tests](strassen/d10-exchange.tsv) and the [interface matrices](strassen/d10-interfaces.tsv) match the published pilot byte for byte.

## How the command checks exchangeability

1. Keep one raw profile per internal cost and whole vector of Fitch sets at a clade. Enumerate each distinct split once. Named counts use checked multiword arithmetic. Compute the minimum after charging the edge to the reference.
2. Visit parents before children. For each profile record the accepting parent class at every incoming split and raw sibling profile. Two profiles at the same clade are equivalent when their answers agree, including every rejection. Every exterior begins with exactly such a choice. A differing answer lifts a distinguishing parent context to the child. Discard profiles with no accepting context.
3. Independently propagate the complete exterior profiles from the reference. Compare the rows of the acceptance matrix at each clade with the local partition. Check that the product of inside and outside counts at each common cut recovers the full grammar count and that the accepted sum recovers the optimum count.
4. For a common clade with one live class, every live subtree can be exchanged against any live exterior. End a component at each such boundary. Evaluate its number of choices by charging a single unit for each lower component. Multiply the factors. Cross-check each factor by freezing all other splits to the first and last optimal founders when available. If no input attains the grammar minimum, freeze the first and last productive choices at the remaining states.
5. The producer reads back the two saved grammar tables and requires exact equality. It re-expands the accepted rules across all live child profiles, charging the reference and recounting each raw class. The verifier regenerates the outputs from the original inputs and checks every artifact. Resource stops leave no new published result.

On d10 the 4,800 directed sibling checks and 9,908 exterior pairs gave the same partition. The grammar trims 1,678 raw profiles to 1,277 live profiles, then merges to 1,115 states. Five clades have two live classes each. Of 137 shared internal clades including the root, 135 admit arbitrary optimal exchanges. The two exceptions have 5 and 70 tips. There are 36 factors larger than one, with maximum 58,230.

## Optional locality checks

Add `--locality` to both commands to audit named triples absent from the founder history whose pairs have witnesses. The native checker propagates up to 64 requests at a time through the raw production chart. It rejects a request whenever a split cuts through a strictly contained required clade. The first score among surviving root profiles determines its category. It also checks the structural splicing guarantee and, whenever each pair occurs in some optimal founder, the splicing guarantee at the optimum.

The [d10 results](A14-B14/d10-exchange-locality.tsv) cover all 123,379 requests. Of those, 123,310 occur at 629, 19 first occur at 630 and 50 are absent. Only 398 queries lie in a single structural component and 1,438 in a single optimal component. The pilot checks every query to validate localization. An eventual scheduler can avoid the implied cases.

## Verification and cost

```bash
out=$(mktemp -d)
python3 -B tests/topology_family/a14_exchange.py /path/to/larch3 "$out/audit" \
  --archive ../ogi-phylo-results
```

The [independent small-case audit](../tests/topology_family/a14_exchange.py) enumerates 56,824 rooted binary trees across 64 inputs. It prices them by four-state Sankoff, filters by founder productions, groups subtrees by equality of the literal accepting exterior sets, and checks every output class and factor. One grammar strictly improved on all its input trees. Six common cuts failed the exchange test. The tests also exercise altered artifacts, reordered founders, changed observations, tip names, references and resource limits. Omit `--archive` to run the small cases alone. Python is used for these external checks only.

| d10 mode | Producer work | Replay work | Peak owned bytes | Artifact bytes |
|---|---:|---:|---:|---:|
| Grammar | 47,594,327 | 47,596,341 | 6,217,792 | 98,613 |
| Grammar and locality | 63,589,206 | 63,591,373 | 6,217,792 | 98,765 |

These are single runs of the isolated research arm. The [archive](../../ogi-phylo-results/larch3-A14-B14.nva7PCJK/exchange/) retains both outputs. The implementation deliberately builds the full inside and outside charts to verify the local shortcut. Large profile sets and the optional triple enumeration can still exhaust the budget. The main open scaling problem is certifying equivalence early enough to avoid generating those full tables.
