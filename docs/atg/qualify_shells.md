# Replaying native shell certificates

The [historical exchange](exchange.json) is a fixed control. It tests whether
the native certifier can reconstruct **52,738** from site IDs and conflict
groups alone. The automatic search can choose a different partition. Keep
the supplied and automatic comparisons separate.

## Generated controls

Run either command from the repository root with the corresponding executable.
These tests need only Python and a build from this checkout.

```sh
python3 -B tests/topology_certify/shell_replay.py "$private_binary"
python3 -B tests/topology_certify/shell_replay.py "$public_binary" --public
```

Both use the public plan-free grammar on 4,100 named observations. The UA
completes a six-coordinate four-state cube. Five more points form a star at
minimum Hamming distance three from the cube on the retained projection.
The two components require two unseen points. Two additional binary columns
show all four pairs, forcing three changes on the complement. This gives
4,100 + 2 + 3 = **4,105**, up from the initial 4,104. A separate Sankoff
calculation checks the selected tree's score 5,204 and UA 1. The input
deliberately stores the reference at every internal vertex.

The private grammar also accepts supplied plans. Seven fixtures enumerate
all 15 rooted binary trees on four names. They exercise touching shells,
odd distances, repeated observations and a fixed UA. A doubled binary cube
checks all 10,395 rooted trees on seven names, yielding exact minimum 14
and a shell improvement from 10 to 11. The tests exercise weaker evidence,
changed names, reference or witness, overlapping groups, missing rows,
bad counts, corrupted arithmetic and resource stops. A producer interrupted
before sealing the shell keeps its earlier floor. A verifier interrupted
by its limits reports unresolved.

## Historical controls

The [driver](qualify_shells.py) checks manifests and input hashes in the
[sibling results archive](../../../ogi-phylo-results/topology-native-port.XbBPZMJT/REPORT.md).
Each output directory must be new. It keeps the binary hash, staged inputs,
scripts, raw responses and child-process measurements. Verification runs in
a fresh process with the supplied plan temporarily moved away.

```sh
out=$(mktemp -d)
for mode in startmat startmat-witness
do
    python3 -B docs/atg/qualify_shells.py "$private_binary" "$out/$mode" --only "$mode" --work 5000000000
done
python3 -B docs/atg/qualify_shells.py "$private_binary" "$out/legacy" --only legacy
```

The generated plan is 71,139 bytes with SHA-256
`2f4532bd9a408a2d833c13f782f2d0f7331c711c8bafa25890b3c48ad9fc54d3`.
It combines the archived 6,105 complementary sites with 1,052 additions,
1,073 disjoint pairs and 47 disjoint triangles. Both inputs must reproduce
31,759 distinct projected points and 11,204 charges. The complement costs
8,609 + 1,073 + 94 = 9,776, hence 42,962 + 9,776 = 52,738. The archived
Source alone supplies upper 59,423. The archived literal supplies 59,420.
Both have actual UA 1. These are historical upper controls.

The two supplied runs passed on the private Release executable with SHA-256
`cd67d796d4ed7268938cb2b5e4e00d73db1528190caf9037a36367161e1cf3fe`.
Each command had 5 billion work units, 4 GiB and 120 s. Peak bytes are
native accounted bytes. The receipt size includes the load messages in
stdout. Timing on this shared host is descriptive.

| Input | Command | Work | Peak bytes | Wall seconds | Receipt bytes |
|---|---|---:|---:|---:|---:|
| Source | Produce | 2,911,724,916 | 146,642,622 | 88.53 | 3,753,013 |
| Source | Verify | 1,947,922,913 | 39,414,164 | 23.29 | |
| Source and archived literal | Produce | 2,259,476,715 | 146,642,622 | 31.62 | 472,218 |
| Source and archived literal | Verify | 1,947,955,809 | 34,560,505 | 28.63 | |

The smaller work cap limits chart exploration before the supplied proof.
The default 120 billion work units can spend considerably longer on that
stage. Use `--millis 600000` for a slower host and record the changed
deadline. Historical replay retains 120 billion work units and the archived
per-case memory caps. All 12 v2/v3 receipts, including both Startmat modes,
reproduced their original endpoints, availability, UA and optimality flags.
The exact cases remain d5 at 392 and d9 at 1,770.

## Automatic discovery and independent replay

Use `--only auto` to run both archived input modes, or `--only auto-startmat-witness`
for the archived literal alone. To check a new automatic receipt named
`S` on the same observations, use the commands below. Set `receipt` to
the producer's raw stdout and `floor` to the expected shell lower bound.

```sh
out=$(mktemp -d)
python3 -B docs/atg/qualify_shells.py "$receipt" "$out/export" --only extract
g++ -std=c++17 -O3 docs/atg/check_shells.cpp -o "$out/check-shells"
python3 -B docs/atg/qualify_exchange.py --check "$out/check-shells" \
    --proof "$out/export/auto.exchange.json" --expect "$floor"
```

Extraction checks the named basis and original partition, then records
added sites, optional restored sites and the pair or triangle supports.
The [independent driver](qualify_exchange.py) applies those edits to the
archived partition. It rebuilds the points from the pinned Source, checks
cycles by both sparse union-find and dense allele supports, reconstructs
the selected layers with integer bitsets and passes their labels to the
[standalone pairwise checker](check_shells.cpp). Its total uses integer
rounding within each triangle. This check covers the global lower bound.
Run native `topology_verify` as well for the actual receipt and upper witness.

For the [integrated receipt](../../../ogi-phylo-results/atg-native.BSPHH5Oj/native/certify.stdout)
the independent check found **52,783**. Adding 1,091 coordinates to the
old complement and restoring 119 leaves 7,077. The separate state counts
give 8,546. The 1,009 pairs and 88 triangles raise this to 9,731. On the
retained side 31,825 distinct points and charges of 8,857, 1,688, 442,
151, 58, 20, 7, 3 and 2 give 43,052. The two sides add to 52,783.
The [fresh native verifier](../../../ogi-phylo-results/atg-native.BSPHH5Oj/native/verify.stdout)
also authenticated the newer literal at 59,418 with UA 1. The gap is 6,635.
