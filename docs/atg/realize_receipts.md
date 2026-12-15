# Refreshing a witness and retaining a structural guide

A better checked tree only changes the upper endpoint. With `--proof-refresh`, the [joint controller](../../src/larch3_joint.cpp) can retain its earlier independently replayed lower and buy a small proof for that tree. With `--proof-compact --proof-keep-guide`, a full proof can retain structural priorities for search while transmitting only sufficient evidence for verification.

## Independent receipt checks

The [refresh producer](../../src/larch3_topology_certify.cpp) stops after validating the source, taking the per-site distinct-state census, matching the named observations and checking the literal witness. Its ordinary v2 receipt pins the reference, observations and literal. Its lower counts each distinct nonreference state once at each site, since the fixed UA supplies the reference. The upper counts actual edge changes including the UA. There are no stronger lower stages or guide work. A separate verified receipt can supply a larger lower on the same basis.

The [native harness](../../../ogi-phylo-results/atg-realize.tKbsBRi2/proof-dev/test.cpp) ran the ten fixed founder–donor inputs from the [obligation study](../../../ogi-phylo-results/atg-obligation.yy1eJD1n/proofs/README.md). Every refresh replayed under the previous public binary `d7469a11`. A separate [Python audit](../../../ogi-phylo-results/atg-realize.tKbsBRi2/proof-dev/audit.py) reconstructed the sparse states, identity hashes, literal totals and UA. Work counts cover production and one native replay. Independent audits are additional.

| Input | Refresh alone | Production work | Replay work |
|---|---:|---:|---:|
| d1 | 4,934–11,870 | 3,946,205 | 4,438,733 |
| d2 | 316–493 | 214,270 | 254,392 |
| d3 | 3,995–9,365 | 1,747,929 | 1,907,767 |
| d4 | 3,427–14,240 | 4,737,381 | 5,290,712 |
| d5 | 381–392 | 346,274 | 431,026 |
| d6 | 527–853 | 314,474 | 370,075 |
| d7 | 3,076–4,247 | 1,533,730 | 1,759,715 |
| d8 | 1,823–2,217 | 633,079 | 747,652 |
| d9 | 1,582–1,770 | 417,313 | 507,452 |
| d10 | 375–629 | 180,501 | 212,040 |

[Controls](../../../ogi-phylo-results/atg-realize.tKbsBRi2/proof-dev/checks.log) included a distinct d10 witness at 644 with UA 1, exact scores 0 and 3, and two score-1 trees with different UA assignments. The old verifier rejected all six alterations targeting UA, upper, distinct floor, witness digest and two stale trees. Missing and mismatched witnesses failed production. A one-unit production or verifier cap supplied no endpoint.

## Does compact emission preserve the same priorities?

On the [natural d8 initial tree](../../../ogi-phylo-results/atg-frontier.hFN694A2/natural/compact/README.md), each mode spent 19,999,999 production units and certified 2,115–2,311.

| Mode | Positive sites | Guide work | Replay work |
|---|---:|---:|---:|
| Full structural | 363 | 190,802 | 172,159,671 |
| Compact, pair guide | 330 | 151,353 | 1,722,410 |
| Compact, retained structural guide | 363 | 190,802 | 1,722,410 |

Full and retained priority arrays were byte-identical across 15,585 sites. The [producer](../../src/larch3_joint_proof.cpp) exposes omitted rows only to the advisory ranker after publishing the receipt. Exhausting guidance left a valid compact interval and no guide. Failed replay also cleared provisional priorities. These checks establish equality of the initial rankings. Later search trajectories depend on budget and scheduling.

## Reproduction

The [20-arm table](../../../ogi-phylo-results/atg-realize.tKbsBRi2/proof-dev/runs.tsv) contains the guide hashes. The [archive](../../../ogi-phylo-results/atg-realize.tKbsBRi2/proof-dev/README.md) includes the private driver and build instructions. To repeat with the archived driver, use Python 3 with assertions enabled and a sibling results checkout.

```sh
study=../ogi-phylo-results/atg-realize.tKbsBRi2/proof-dev
export PROOF_DEST=$(mktemp -d)
python3 -B "$study/run.py"
python3 -B "$study/audit.py"
```

A fresh private rebuild reproduced the endpoints and priority hashes. In that run, three verifier debits rose by six units as the decimal timing fields added three bytes to each receipt.
