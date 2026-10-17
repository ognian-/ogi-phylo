# ogi-phylo campaign results

Latest: [planned multiway construction](#fifth-campaign-planned-multiway-construction).

## First campaign: implementation and measurements

Completed 2026-10-17. Implementation measured at commit
`f7a5d918a8b0d2e8f0a00d8a97e03c679d6a5fff`.

The first campaign in [PLAN.md](PLAN.md) is complete: a checked native/UShER
protobuf importer, minimal planned MADAG representation, chain and CDRA backing
policies, bounded input transport, independent comparisons, and initial
application measurements. Build/use instructions and semantic limits are in
[README.md](README.md).

### Verification

| Configuration | Result |
| --- | --- |
| Release, gzip and independent larch2 reference | 7/7 CTest entries pass |
| Debug, reference disabled | 6/6 pass |
| Release, zlib and reference disabled | 6/6 pass |
| AddressSanitizer, reference disabled | 6/6 pass |
| UndefinedBehaviorSanitizer, fail-fast, reference disabled | 6/6 pass |
| ThreadSanitizer, native importer | Targeted test passes, including actual three-worker decoding on both backends |

The Release integration entry contains ten end-to-end test groups. Together
with the unit tests, they cover
both backends, serial/parallel equivalence with actual four-worker decoding,
shared DAGs and clade alternatives, condensed UShER samples, source payload
preservation, real fixtures, stdin/FIFO/gzip transport, corruption, and explicit
memory/input/spool/record/worker-stack limits. Separate tests cover wire
overflow/reordering/packed fields, deterministic native byte corruption, graph
invariants, quoted/scientific Newick syntax, and deeply nested topology.

The independent comparator checks an exact edge-preserving bijection, including
clade groups and DAG sharing, not just counts, hashes, or unfolded subtrees.
Its regression suite distinguishes regular DAGs with equal unfolded types but
different sharing and fails as unproven when its exact-search bound is exhausted.

Real positive fixtures include native `data/testcase/full_dag.pb.gz` (228 nodes,
2,308 edges) and UShER `data/20D_from_fasta/1final-tree-1.nh1.pb.gz` with that
directory's `refseq.txt` (5,436 nodes, 5,435 edges). Both pass differential and
semantic checks. Native `data/madag/fluC_PB2_10taxa.pb` is deliberately retained
as a negative semantic fixture: source topology/payloads match, but inconsistent
incoming genomes make reconstruction traversal-dependent. `--validate` rejects
it on both backends; it is not used for performance-equivalence claims.

Default core builds use `-nostdinc++` and explicit runtime linkage. The CLI's
dynamic dependencies are libc and optional zlib; the no-zlib CLI depends only
on libc. The separate larch2 executable and development sanitizer runtimes do
not define the core dependency contract. No libogi or larch source was changed.

### Measurement conditions

Release builds used GCC trunk 17.0.0, C++26 reflection, and `-O3 -DNDEBUG` on
Linux x86-64/musl, AMD Ryzen 7 7730U, 8 cores/16 hardware threads. This was an
ordinary shared development host, not a specially qualified benchmark machine.

Each dataset was compared exactly against larch2 for chain/CDRA with one/four
requested workers before timing. Each configuration then received one warmup
and three measured runs, with configuration order reversed every other round.
The file cache was warm; no cache flushing was attempted. The Python oracle was
released before measurements. A small native fork/exec launcher measured the
loader's peak RSS without inheriting the Python driver's RSS high-water mark.

Load time includes input/reference I/O, decompression/spooling, planning,
materialization, structural checks, and compact-genome reconstruction. Full
optional leaf-set semantic validation and graph dumping are outside this timed
work. Process wall time, including startup and teardown, is retained separately.
larch2 uses its existing native-loader default thread pool, labeled `default`;
this is an application comparison, not an equal-worker-count control.

All numbers below are medians of three observations. These are initial
development measurements, not statistical confidence claims or universal
speedup guarantees.

### Complete load and peak RSS

The ogi-phylo columns request four workers. Native decoding actually uses four;
UShER remains serial, and its `workers_used` is one. Raw results also retain
every one-worker observation.

| Input | Nodes / edges | larch2 load ms / RSS MiB | chain load ms / RSS MiB | CDRA load ms / RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| Synthetic native balanced, 100k leaves | 200,000 / 199,999 | 1,246.91 / 222.0 | 232.41 / 76.1 | 235.39 / 76.8 |
| Synthetic native star, gzip, 100k leaves | 100,002 / 100,001 | 591.13 / 154.6 | 157.44 / 52.5 | 154.75 / 53.0 |
| Synthetic UShER balanced, 20k leaves | 40,000 / 39,999 | 94.70 / 40.1 | 42.17 / 17.0 | 42.42 / 17.4 |
| Real UShER 20D fixture, gzip | 5,436 / 5,435 | 30.47 / 18.0 | 18.99 / 5.4 | 19.03 / 5.9 |
| Real native full DAG fixture, gzip | 228 / 2,308 | 11.66 / 4.2 | 1.41 / 1.3 | 1.49 / 1.7 |

On the largest synthetic input, chain/four-worker loading is approximately
5.37× faster than larch2 with 65.7% lower peak RSS. The valid real fixtures also
favor this loader, but they are small; especially the sub-2-ms native result
should not drive fine-grained allocator decisions.

The generated trees use two terminal mutations per leaf and no internal-edge
mutations. They exercise planned loading, sparse IDs, broad topology, and gzip
transport, but intentionally avoid cumulative inherited-genome growth. They
are not representative evidence for inheritance-heavy DAGs or extreme scale.

### What the measurements say about storage and parallelism

Both policies use the same libogi chain tables and bump suballocation. CDRA
provides whole dyadic backing reservations; it is not being used as an
arbitrary-byte chain allocator or as a different graph container.

On the 200,000-node input, one/four-worker chain load medians are 262.41/232.41
ms; CDRA medians are 256.43/235.39 ms. Four workers improve complete loading by
only 1.13×/1.09×. Chain materialization falls from 142.49 to 115.28 ms, while
scanning stays around 44 ms, structural checking around 44 ms, and genome
reconstruction around 30 ms. Materialization includes serial table setup and
other work, not just parallel edge decoding.

CDRA's timing difference changes sign between configurations/workloads, and
the balanced-input timing ranges overlap. No useful allocator speed ranking
has been established here. Its reservation cost is clearer: on that input,
peak owned-budget usage is 89.21 MB versus chain's 67.18 MB, with 80.74 MB versus
59.23 MB of table backing. CDRA's resident RSS increases by less than 1 MiB
because much of its rounding slack is untouched. Its arena reserves 4 GiB of
virtual address space, not 4 GiB of resident memory. Keep chain as the default
and retain CDRA for subsequent growth/lifetime experiments.

The compressed star input uses a 10,403,571-byte temporary spool and 39,960
bytes of peak codec allocations. This demonstrates bounded extra input
buffering, not an out-of-core graph: the final graph and compact genomes still
reside in RAM. Tracked copying, owned budgets, stage timings, codec/spool bytes,
and virtual/reserved/metadata bytes are retained in the raw observations;
tracked copies are not a hardware memory-traffic counter.

### Reproduction and retained evidence

Each TSV retains all 15 timed observations (reference plus four ogi-phylo
configurations, three rounds). Its adjacent `.manifest.json` records source,
compiler, build-cache, executable and input hashes, complete commands, cache
policy, and CPU affinity. Later manifests correctly show untracked result
artifacts from earlier collections; the hashed implementation sources are
unchanged at the commit above.

- [Native balanced observations](results/native-balanced-100k.tsv)
- [Native gzip star observations](results/native-star-100k-gzip.tsv)
- [UShER balanced observations](results/usher-balanced-20k.tsv)
- [Real UShER observations](results/usher-real-20D.tsv)
- [Real native observations](results/native-real-full-dag.tsv)

Generated inputs are not committed. Their expected counts and identities are
retained in `results/workloads/`. Recreate them with the committed generator:

```sh
mkdir -p build/workloads
python3 tools/generate_workloads.py --format native --leaves 100000 \
  --output build/workloads/native-100k.pb
python3 tools/generate_workloads.py --format native --shape star --leaves 100000 \
  --gzip --output build/workloads/native-star-100k.pb.gz
python3 tools/generate_workloads.py --format usher --leaves 20000 \
  --output build/workloads/usher-20k.pb
```

The benchmark commands are recorded verbatim as argument arrays in the
manifests. Choose fresh output paths when repeating them; collection refuses
to overwrite existing evidence.

### Frontier at the end of the first campaign (historical)

The next campaign remains section 3 of the plan: useful mutable MADAG and
incremental MergeDAG storage with exact canonicalization. The first workload
should add inherited-mutation lineages and alternative-heavy DAG motifs,
alongside real datasets, rather than extrapolating from terminal-only trees.
Use those operations to drive shared/interned compact genomes, owned string
interning, stable append/growth handles, and chunk-oriented table/payload
operations. Replace quadratic leaf-set workspace when larger validation or
merging actually needs it. Resolve hash collisions by exact equality.

Shared lock-free allocation is not the immediate constraint demonstrated by
these imports. MergeDAG, appendable dagbin, out-of-core caching, full ambiguity
semantics, and contextual parent/reference nucleotide consistency remain
explicit later work; none is claimed by this first campaign.

## Second campaign: shared genomes and incremental merge

Completed 2026-10-17. Implementation: `697cdde`; final measured implementation,
including the alignment correction below: `b79f27b`.

Three subagent workstreams delivered persistent genome storage, appendable
merge ownership/canonicalization, and independent larch2 evidence. Integration
adapts all graph consumers to genome handles and provides the multi-input CLI.
[README.md](README.md) describes the APIs, ownership and supported-input domain.

### Verification and delivered contracts

| Requirement | Current evidence |
| --- | --- |
| Shared inherited state rather than copied prefixes | `test_genome`: independent branching-version oracle, unchanged inheritance, recurrent mutations/reversions, equivalent histories and maximum trie depth; measurements below |
| Stable growing records and owned lifetimes | `test_merge`: 1,100-alternative growth preserves node/edge addresses; sources are destroyed before use; snapshots survive both source and merger destruction and still materialize, validate and dump |
| Exact canonicalization and distinct samples | Both backends/modes with forced index collisions; exact string/genome/clade/node/edge predicates; equal-genome/different-sample cases |
| Useful incremental merging | API/CLI additions, order/idempotence, append after snapshot, minimum duplicate/root weights, signed-zero first-source tie behavior, deterministic fixed-input snapshots |
| Failure/resource behavior | Budget exhaustion, fresh snapshot destinations and retry after failed snapshot; reference/sample/universe conflicts; nonfinite weights and canonical self-edge/cycle rejection; failed additions poison only their owner |
| Independent scientific agreement | Actual larch2 merge executable; 14 integration groups comparing exact topology, clades, sharing, samples, genomes, mutations and weights; represented-tree checks |
| Dependency and instrumentation checks | Release 10/10 CTest entries; Debug, no-zlib, ASan, fail-fast UBSan and TSan each 8/8 after the final correction |

The reference's single-input behavior still passes the original ten integration
groups. Merge tree counts include 2 for convergent mutation histories, 8 for
quartet alternatives, 818 for the real native full-DAG duplicate, and 32,768
for the real UShER pair. The real native `test_5_trees` pair is a negative
sample-conflict case: larch2's own tests coerce its names to genomes, while this
campaign preserves sample identities and rejects the conflict.

Default CLI dependencies remain libc and optional zlib; no-zlib remains libc
only. Core sources contain no hosted C++ standard-library usage. libogi and
larch reference sources are unchanged. Application-local interning indexes
store owner IDs with prehashed heterogeneous exact predicates; they are not
being presented as an upstream general-purpose map replacement.

### Preserved adapter correction

The implementation is recorded at `697cdde`. An initial collection completed
four load matrices (15 observations each), retained as
`results/campaign2-load-{inheritance,repeated,terminal,alternatives}.tsv`, with
adjacent manifests and raw JSONL. These are **pre-alignment-fix** evidence, not
the final allocator comparison.

Source review found that append chunks always added alignment padding despite
both backing pools already guaranteeing 16-byte alignment. An 8,192-byte
genome-entry chunk requested 8,195 bytes and consequently reserved a 16-KiB CDRA
region; 32-KiB edge/member chunks similarly crossed a dyadic boundary. The
correction uses exact sizes for types meeting the pool guarantee and preserves
the checked alignment fallback for over-aligned types. Regression tests cover
the exact 8-KiB reservation and 64-byte-aligned records on both backing policies.

The initial batch was deliberately stopped during pre-timing validation of its
fifth dataset to apply this source-level correction. No fifth timing rows were
produced, and the remaining two acquisitions had not started. All four completed
matrices are preserved, with their original source/binary identities. Fresh
post-fix matrices use distinct `campaign2-aligned-*` filenames. No rows or
rounds are selected by favorable performance.

On the repeated-genome input, the correction reduces CDRA copied-mode table
reservations from 171,483,136 to 89,563,136 bytes without changing graph payloads.
That is adapter request sizing, not an inherent allocator-space difference.
The original four matrices remain useful evidence of why explicit geometry
matters, but are not mixed into the final medians.

### Final measurement conditions and workloads

The ordinary shared host, compiler and warm-cache policy are the same as in
the first campaign. Each final configuration is exactly compared against the
reference before one warmup and three alternating-order measured rounds.
There are 117 final timed observations plus 60 pre-fix observations. All
warmups and timed runs are retained in adjacent `.runs.jsonl`; source/build,
binary, input, commands and verification identities are in the manifests.

Copied/shared modes use the same new appendable chunk facility. Copied mode
retains a complete inherited genome per reconstructed non-UA node, using its
first incoming edge and batching mutations in scratch;
it is a controlled representation baseline, not a claim that every byte of the
first campaign's moving-buffer implementation is unchanged. Shared mode uses
owned persistent Patricia paths and encoded leaves, with explicit owner-lifetime
retention of versions. larch2 uses its actual loader and merge code, one merge
worker, and its existing default native-loader thread pool. The adapter checks
the compatible-input policy using one owned copy per exact sample genome,
avoiding artificial per-sample prefix copies. Adapter work is included in time.

The synthetic inputs are deliberately more demanding than terminal-only trees:

- Inheritance: a 1,000-leaf caterpillar, 2,000 nodes, 1,509,245 logical genome
  entries, cumulative changes, recurrent sites, repeated positions and reversions.
- Repeated: 10,000 leaves, 20,000 nodes, a 512-site inherited prefix and
  10,239,488 logical entries, but only two source states including empty UA.
- Alternatives: 4,096 leaves, 10,242 nodes, 14,337 edges, a 256-site inherited
  prefix and 2,625,792 logical entries across compatible quartet alternatives.
- Terminal control: 10,000 leaves, 20,000 nodes and only two mutations per leaf,
  with no inherited prefix.
- Overlap merge: four ordered inputs `a,b,a,b`, each on the same 4,096 taxa with
  differing quartet topologies. The result has 10,242 nodes and 14,337 edges.
- Real UShER merge: `1final-tree-1.nh1.pb.gz` and `1final-tree-2.nh1.pb.gz`
  from `data/20D_from_fasta`, with its `refseq.txt`; result 5,502 nodes/5,876 edges.

Input identities/counts are in `results/workloads/`. Generator commands use
`--format native --workload inheritance|repeated|alternatives|overlap`, the leaf
counts above, and `--inherited-sites 256` (512 for repeated). Overlap uses
`--variant 0` and `--variant 1`. Terminal uses the default workload. Complete
measurement commands, including the real input/reference paths, are preserved
as argument arrays in each manifest.

### Loads: median milliseconds / peak RSS MiB

All ogi-phylo columns below request/use one decoder worker. Complete load time
includes genome reconstruction, but not optional dense semantic validation or
dumping. RSS comes from the native helper, not Python's inherited high-water mark.

| Input | larch2 | chain copied | chain shared | CDRA copied | CDRA shared |
| --- | ---: | ---: | ---: | ---: | ---: |
| Inherited caterpillar | 163.89 / 102.01 | 11.41 / 15.06 | 2.68 / 2.22 | 17.42 / 13.86 | 2.87 / 2.65 |
| Repeated genomes | 1,337.50 / 677.11 | 83.94 / 96.71 | 14.53 / 6.88 | 408.91 / 86.02 | 13.75 / 7.14 |
| Quartet alternatives | 372.82 / 181.90 | 28.03 / 28.15 | 10.30 / 5.04 | 47.78 / 25.68 | 10.57 / 5.45 |
| Terminal-only control | 118.15 / 22.96 | 23.07 / 8.58 | 22.17 / 8.84 | 20.93 / 8.99 | 23.34 / 9.31 |

On the inherited caterpillar, chain/shared is 4.25× faster than chain/copied,
with 91.6% lower owned peak memory. Tracked copying falls from 24,464,255 to
131,303 bytes. Instead of 1,509,245 copied entries, the shared store retains
6,660 internal branches; 999 nonempty child versions directly reuse a parent.
These branch/entry counts describe different record layouts, not equal-sized
objects; budgets and RSS provide the actual memory comparison.

On repeated genomes, sharing gives a 5.78× load improvement over chain/copied
and 94.0% lower owned peak memory. Tracked copying falls from 165,992,403 to
720,339 bytes, and 19,998 nonempty node versions reuse their parents. The
terminal-only control has little sharing opportunity and a slightly larger
shared footprint; there is no general speed win to infer there.

### Complete load + incremental merge + snapshot

Values again are median milliseconds / peak RSS MiB, with one decoder and one
merge worker. Total time includes sequential input load/add/destruction and
the final independent snapshot. The optional dense validator and dump remain
outside timing. Process startup/teardown wall time is also retained separately.

| Inputs | larch2 | chain copied | chain shared | CDRA copied | CDRA shared |
| --- | ---: | ---: | ---: | ---: | ---: |
| Inherited caterpillar, twice | 1,304.58 / 268.29 | 526.87 / 33.74 | 516.00 / 7.90 | 548.45 / 30.61 | 508.88 / 8.22 |
| Overlapping quartets, `a,b,a,b` | 2,622.42 / 187.31 | 288.57 / 69.26 | 172.03 / 9.21 | 400.00 / 62.54 | 173.40 / 9.58 |
| Real UShER pair | 220.44 / 46.12 | 103.16 / 10.82 | 112.10 / 13.06 | 101.02 / 11.20 | 113.09 / 13.55 |

The repeated overlap merge demonstrates a useful complete-operation benefit:
chain/shared is 1.68× faster than chain/copied, with 86.9% lower owned peak
memory and 86.7% lower RSS. Tracked copying falls from 264,608,740 to 2,427,236
bytes. There are 4,096 unique owned strings, 4 canonical genomes, 18,435 duplicate
source nodes and 14,339 duplicate source edges. These counts preserve input
multiplicity without multiplying represented graph alternatives.

Memory improvement does not imply proportional whole-operation speedup. The
caterpillar's add phase still takes about 420 ms and its snapshot about 88 ms
in shared mode; its complete time is effectively close to copied mode despite
much less copying. Exact flat leaf-set canonicalization and snapshot comparisons
remain substantial work. This motivates representation/algorithm work, not
more fine-grained host qualification.

The real UShER pair is an important counterexample: chain/copied is faster and
smaller than chain/shared (103.16 versus 112.10 ms, owned peak 8.92 versus 11.46
MB). Persistent branches, indexes and retained intermediate versions can cost
more than copying short, varied genomes. Keep the explicit `--genomes` choice;
do not declare the shared representation universally superior.

### Backing policies, parallelism and resource interpretation

The same appendable records are used on both pools. `chain` means the existing
exact malloc-backed pool policy for growing chunks, not internally different
chain-shaped merge algorithms. CDRA uses complete dyadic tokens; no subrange
return contract is invented.

After correcting alignment, CDRA's copied repeated-genome load still takes
408.91 ms versus chain's 83.94 ms on this many-chunk path. Shared mode largely
removes that allocation/copying workload and both pools are close there. These
are application/backing-policy observations, not proof of an intrinsic universal
allocator ranking. Chain remains the default; both policies remain useful
experimental controls. No strict prepared-host tiebreaker is required.

Four actual decoder workers were also measured on the overlap merge. Shared
chain complete time is 172.03 ms with one versus 171.88 ms with four; CDRA is
173.40 versus 171.47 ms. The source decode is a small part of this pipeline,
and reconciliation remains serial. No meaningful scaling claim is made from
these small differences.

Aggregate backing/index/virtual metrics include the live merger and final
snapshot; owner-local fields isolate the canonical store. For example,
chain/shared overlap uses 8,427,938 peak owned bytes, 5,402,824 live backing
bytes and 2,392,576 index bytes. CDRA's corresponding owned peak is 11,248,586
bytes; its two live arenas reserve 8 GiB of address space, not resident RAM.
With an overlapping source and `--snapshot-each`, peak arena reservation is
12 GiB, as checked during integration. The memory budget is not an RSS ceiling.

### Retained final evidence

- [Inherited load](results/campaign2-aligned-load-inheritance.tsv)
- [Repeated-genome load](results/campaign2-aligned-load-repeated.tsv)
- [Terminal control](results/campaign2-aligned-load-terminal.tsv)
- [Alternative-heavy load](results/campaign2-aligned-load-alternatives.tsv)
- [Inherited merge](results/campaign2-aligned-merge-inheritance.tsv)
- [Repeated overlapping merge](results/campaign2-aligned-merge-overlap.tsv)
- [Real UShER merge](results/campaign2-aligned-merge-real-usher.tsv)

Every final CSV/JSONL observation and source identity was checked against its
manifest; implementation/harness files match `b79f27b` and binaries match their
retained hashes. These are three-round
warm-cache development measurements on a shared host, not confidence bounds,
universal speedup promises or evidence about datasets larger than RAM.

### Frontier after the second campaign

This campaign delivers the shared-genome and whole-input incremental-merge
slice of plan section 3, not every future mutable graph operation. The next
useful work is:

1. Persistent/compressed exact leaf sets and efficient canonical union. Current
   sorted-member sets avoid the dense validator but still require
   O(sum of descendant memberships) storage, quadratic on caterpillars.
2. Prefix-aware genome ordering/diffs and cheaper snapshot assembly. Repeated
   whole-prefix traversal and parent-clade lookup/sorting still consume time;
   exploit shared subtrees and explicit chunk/range operations where useful.
3. Application-driven region/batch planning and candidate upstream primitives:
   stable append chunks, owned interning and heterogeneous exact lookup. Measure
   them before upstreaming; retain allocator and representation choices.

Fragment/forest grafting, arbitrary deletion, per-version collection, shard
scaling beyond the current per-owner CDRA arena, shared lock-free allocation,
full ambiguity/contextual nucleotide semantics, dagbin and out-of-core caching
remain explicit later work. There are no production/release qualification gates
attached to this completed development campaign.

## Third campaign: persistent sets and cheaper snapshots

Completed 2026-10-17. Frozen comparison: `1588d15`; leaf-set/clade-plan
stage: `23a7f2c`; final measured implementation: `c94aa92`. Changes are in
ogi-phylo; libogi and both larch reference checkouts remain unchanged.

### Delivered behavior and correctness

Merge-owned leaf sets now use immutable exactly interned Patricia branches and
encoded singleton ranks. The first complete input establishes sample-byte lexical
ranks. Exact union detects overlap across clades, alternatives require exactly
equal sets, and semantic comparisons skip shared subtrees instead of enumerating
every ancestor's descendant list. Arrival-order/source IDs are not lexical keys.
Partition sequences remain explicit; no general graph deletion or version GC
was introduced.

Genome ordering and ordered differences align Patricia prefix ranges and skip
only identical same-owner canonical subtrees. Copied and foreign-store operations
retain exact scans. Presence flags remain separate from bases: the adapter maps
missing entries to the reference, including non-A reference bases and reversions.
Snapshot plans compute clade assignments once per edge with partition binary
search and cache remapped integer sort keys. Mutation count/write use allocation-
free ordered differences; no complete duplicated mutation staging is needed.
Normal structural finalization and independent owned genome reconstruction remain
in the complete snapshot time. Stable merge records, independent snapshots,
canonical output/weights, failure poisoning and retry contracts are unchanged.

| Configuration | Current result |
| --- | --- |
| Release, gzip and actual larch2 reference | 12/12 CTest entries pass |
| Debug, reference disabled | 9/9 pass |
| Release, zlib/reference disabled | 9/9 pass |
| Debug ASan, reference disabled | 9/9 pass |
| Debug fail-fast UBSan, reference disabled | 9/9 pass |
| Debug TSan, reference disabled | 9/9 pass |

The frozen baseline builds independently and passes its original 8/8 core/
comparator entries. Default CLI dependencies remain C libc plus optional C zlib;
the no-zlib CLI needs only libc. No hosted C++ runtime/header dependency was added.

New set tests use an independent exact oracle for every pair of six-rank subsets,
random unions, overlap, union order, forced collisions, both pools, old handles,
rank 0/INT64_MAX, maximum depth, exhausted budgets and cleanup. Genome tests
compare ordering/differences against flat entries, randomized versions and foreign
stores with coincident IDs; cover empty/prefix/boundary/reversion/unequal-shape
cases; and check allocation-free queries and structural prefix skipping.
A complete one-site difference traversal across 64/512/4,096/16,384-entry genomes
visits at most 62 branches and two leaves while skipping at least N−1 equal entries.
Ordering can stop at its first difference and need not skip that many. Foreign equality
instead scans 2N leaves with zero ID-based skips.

Four new integration groups compare the actual larch2 merge, including NUL/UTF-8/
proper-prefix sample names, permuted source IDs/clades, addition order, quartet
alternatives, long-prefix high fanout and a small lineage series. They require
byte-identical canonical snapshots across policies/orders as well as semantic
equivalence. Existing 10-group importer and 14-group merge checks, represented-tree
counts, lifetime/growth/conflict/exhaustion tests remain green.

### Measurement scope and stage separation

There are eight final matrices: four inherited caterpillars (250/500/1,000/2,000
leaves, each added twice), a 2,048-leaf high-fanout input added twice, the prior
4,096-taxon overlap sequence a,b,a,b, the prior 10,000-leaf terminal input added
twice, and the same real UShER pair from campaign 2. The final real matrix includes
both genome modes; other matrices use shared genomes. All use one actual decoder
worker and serial reconciliation, both backing policies, one warmup and three
alternating-order measured rounds. This is 108 timed runs plus 36 warmups.
An additional isolated stage-1 matrix retains six runs and two warmups.

Every final configuration passes actual larch2 exact scientific comparison and
byte-for-byte frozen-baseline dump equality before timing. Raw observations,
commands, source/compiler/build/binary/input/reference identities and all reported
metrics are retained. No failures or performance-selected reruns occurred.
Generated inputs remain outside git; their five new count/hash sidecars are in
[results/workloads](results/workloads). Overlap, terminal and real inputs retain
their previous identities. Large-size oracle costs are not included in child
measurements. The ordinary shared host, warm process-independent file cache and
native RSS measurement helper are the same development setup as earlier.

The [stage-1 matrix](results/campaign3-stage1-inheritance-1000.tsv) separates
persistent sets/cached clade plans from genome-query integration. Chain/shared
add time falls from 392.44 to 3.71 ms, while snapshot time is essentially unchanged
(81.18 to 80.70 ms); complete time is 481.35 → 90.34 ms. Final query integration
reduces the corresponding snapshot to 7.37 ms and complete time to 17.74 ms.
These are separate acquisition epochs (their baseline medians differ); do not
subtract independently measured medians to claim an exact causal time budget.

### Final chain results

Medians, baseline → current. Times are milliseconds; memory is MiB. Complete
time includes all input loads, add/reconciliation and the final independent
snapshot. Stage medians need not sum to the median complete time.

| Inherited leaves | Add ms | Snapshot ms | Complete ms | Owned peak MiB | Peak RSS MiB |
| --- | --- | --- | --- | --- | --- |
| 250 | 19.40 → 1.12 | 9.06 → 1.85 | 32.39 → 5.35 | 1.09 → 0.92 | 1.98 → 2.07 |
| 500 | 87.31 → 2.16 | 25.84 → 3.73 | 116.38 → 9.74 | 2.22 → 1.40 | 3.37 → 2.54 |
| 1,000 | 411.15 → 4.39 | 85.89 → 7.37 | 504.53 → 17.74 | 6.07 → 2.51 | 7.81 → 3.64 |
| 2,000 | 1779.45 → 7.99 | 300.49 → 15.87 | 2088.67 → 33.33 | 19.62 → 4.92 | 23.01 → 6.12 |

The 2,000-leaf case is 62.66× faster overall, with 74.9% lower owned peak and
73.4% lower RSS. This is an algorithm/representation improvement on an inherited
caterpillar, not a universal library or allocator speedup. The 250-leaf case
uses slightly more RSS despite lower owned storage.

| Workload | Genomes | Complete ms | Snapshot ms | Owned peak MiB | Peak RSS MiB |
| --- | --- | --- | --- | --- | --- |
| Fanout, 2,048 leaves | shared | 94.96 → 19.64 | 79.81 → 4.55 | 2.40 → 2.97 | 3.52 → 4.15 |
| Overlap, a,b,a,b | shared | 175.48 → 73.22 | 109.42 → 24.47 | 8.04 → 8.73 | 9.16 → 9.55 |
| Terminal, 10,000 leaves | shared | 200.76 → 126.80 | 34.23 → 45.17 | 18.03 → 18.30 | 20.86 → 20.58 |
| Real UShER | copied | 93.79 → 77.74 | 16.01 → 17.73 | 8.50 → 9.87 | 10.79 → 12.38 |
| Real UShER | shared | 105.27 → 85.66 | 22.68 → 23.29 | 10.93 → 12.22 | 13.27 → 14.48 |

High fanout improves complete time 4.84×, mostly in snapshot work, but raises
owned peak 23.7%. Overlap improves complete time 2.40× while raising owned peak
8.6%. Terminal-only total improves 1.58× through cheaper addition, but snapshot
time regresses (34.23 → 45.17 ms). No genome entries can be skipped in that
terminal workload. Real chain snapshot medians also regress modestly, despite
better complete merges. Current copied UShER remains faster and smaller than
shared (77.74 versus 85.66 ms, 9.87 versus 12.22 MiB owned). Keep both modes.

### CDRA control

The logical operations and records are identical; this remains a backing-policy
comparison, not a distinct chain-versus-dyadic merge algorithm.

| Workload | Genomes | Complete ms, baseline → current | Owned peak MiB, baseline → current |
| --- | --- | --- | --- |
| Inherited 250 | shared | 32.35 → 5.97 | 2.38 → 2.24 |
| Inherited 500 | shared | 120.32 → 9.59 | 3.62 → 2.88 |
| Inherited 1000 | shared | 509.75 → 17.94 | 7.85 → 4.34 |
| Inherited 2000 | shared | 2117.71 → 34.89 | 21.99 → 7.42 |
| Fanout 2048 | shared | 96.35 → 20.75 | 4.03 → 4.80 |
| Overlap | shared | 175.45 → 76.19 | 10.73 → 11.57 |
| Terminal | shared | 205.88 → 125.91 | 23.23 → 23.79 |
| Real UShER | copied | 93.31 → 77.39 | 10.98 → 13.09 |
| Real UShER | shared | 105.71 → 87.48 | 15.66 → 17.69 |

Both policies benefit from the representation changes. Current shared timings
are generally close; CDRA has larger claimed/metadata charges on these cases.
Chain remains the default, without a host-qualified tiebreaker or a universal
replacement decision. CDRA still reserves 4 GiB virtual address space per owner,
not resident RAM; the normal final merger/snapshot coexistence reserves 8 GiB.

### Structural scaling and resource interpretation

Integrated inherited inputs retain the following exact counts (same for both
backing policies). Logical memberships sum the sizes of distinct complete sets;
they are counters, not stored member arrays.

| Leaves | Logical memberships | Retained set branches | Branch payload bytes | Set index bytes | Union node visits |
| --- | --- | --- | --- | --- | --- |
| 250 | 31,624 | 1,013 | 40,520 | 16,384 | 2,526 |
| 500 | 125,749 | 2,276 | 91,040 | 32,768 | 5,552 |
| 1,000 | 501,499 | 5,052 | 202,080 | 65,536 | 12,104 |
| 2,000 | 2,002,999 | 11,104 | 444,160 | 131,072 | 26,208 |

Memberships grow quadratically, whereas retained branches and union visits track
changed bounded-depth paths; no set members are enumerated by these merge/
snapshot operations. Separate store tests extend the series to 1,024/2,048/
4,096/8,192 members with 5,120/11,264/24,576/53,248 retained branches. This
establishes the targeted caterpillar improvement, not a complexity guarantee
for every arbitrary DAG union.

At 2,000 inherited leaves, sorting plus the two difference passes skip
31,508,981 equal genome entries while inspecting 57,920 leaves. Skips count one
side of equal pairs and accumulate across comparisons/passes, not unique sites.
The snapshot assigns 3,999 clades once, uses 199,072 bytes of requested plan
capacity and reaches 295,264 bytes of tagged owned workspace (including headers/
growth overlap). Normal snapshot genome reconstruction takes 1.14 ms and
structural finalization 0.36 ms, both included in its 15.87 ms snapshot time.

Memory counterexamples are expected consequences of this initial persistent
construction, not hidden allocator faults. A 2,048-leaf fanout has only 4,096
logical complete-set memberships but retains 11,264 branches: successive unions
leave intermediate versions until owner destruction. Overlap retains 10,240
branches for 20,480 memberships; flat member storage was already economical
there. Branch/index overhead and retained versions can outweigh sharing.

`snapshot_plan_bytes` describes completed plan-buffer payload capacity, excluding
allocation headers/transient growth. `scratch_owned_peak_bytes` measures tagged
temporary importer/genome/merge/finalization allocations, including overlapping
old/new buffers and headers. It is an opt-in subset, not all temporary process
memory: retained index growth, stacks, codecs, mappings and allocator bookkeeping
have their separately documented accounting. Owned peak still includes all
charged storage; neither measure is an RSS ceiling.

### Retained evidence and current frontier

- [Inherited 250](results/campaign3-merge-inheritance-250.tsv),
  [500](results/campaign3-merge-inheritance-500.tsv),
  [1,000](results/campaign3-merge-inheritance-1000.tsv),
  [2,000](results/campaign3-merge-inheritance-2000.tsv)
- [High fanout](results/campaign3-merge-fanout-2048.tsv)
- [Overlapping alternatives](results/campaign3-merge-overlap.tsv)
- [Terminal control](results/campaign3-merge-terminal.tsv)
- [Real UShER, copied/shared](results/campaign3-merge-real-usher.tsv)
- [Isolated leaf-set/clade-plan stage](results/campaign3-stage1-inheritance-1000.tsv)

Adjacent manifests and flushed JSONL retain every configuration/observation.
All final rows, warmups, commands, source/build/binary/compiler/input hashes and
table medians were independently audited. Three rounds on a shared host are
development evidence, not confidence bounds or production/greater-than-RAM
qualification.

This completes the bounded persistent-set/snapshot campaign, not all of section 3.
The next concrete implementation opportunity is planned multiway/batch set
construction: avoid retaining unnecessary singleton-union intermediates, especially
at high fanout, without introducing per-version GC or weakening overlap checks.
Region/chunk planning and owned interning/heterogeneous exact lookup remain
candidate upstream primitives only after application evidence. Further isolated
timing tiebreakers are not a prerequisite. Broader graph operations, shard/arena
scaling, parallel reconciliation, dagbin and out-of-core/Bloom caching remain
separate later campaigns.

## Fourth campaign: 20B validation and exploratory SPR

Implementation began at `bb03025`, with the plan committed as `353b96e`.
The scalable validator, stable mutable working tree, native writer and neutral
conversion tools are implemented in `3ab7be7`; independent replay/hardening and
the retained measurement harness are in `cff2878`, the frozen measured source.
The full 20B campaign and real-clade controls are complete. This is development
evidence, not release/production qualification.

### Scientific workload and conversion

The authoritative input is
`/home/ogi-agent/matsen/larch/data/20B/20B_start_tree_no_ancestral.pb.gz`, with
that directory's `ref_seq_noancestral.txt.gz`. It is a real MAT with 588,825
samples, not a twenty-billion-record workload. Including UA it contains
772,581 nodes and 772,580 edges, maximum depth 65 and maximum fanout 2,738;
323 nodes have at least 100 children. No implicit binarization is required.
There are 1,010,591 source mutations and 32,674,154 logical compact-genome
entries against a 29,903-base reference.

[Full conversion evidence](results/campaign4-convert-20b.json) retains original
compressed/decoded hashes, reference preparation, source/build/compiler/binary
identities, commands, caps and process measurements. The original 14,252,216-byte
gzip decodes to 104,530,448 bytes. Direct larch2 load/save produces a
56,181,107-byte **plain** native protobuf, without the utility's implicit merge,
trimming or binarization. The 369,553,350-byte streamed scientific inventory
independently records every mapped topology/clade, sample, reference, genome
entry, weight and projected mutation. Both chain and CDRA importers pass exact
record-by-record comparison, including all 32.7 million genome entries.

This is scientific compatibility, not archival equivalence. larch2's native
saver projects first alleles, renumbers nodes/edges and omits MAT-only metadata
and mutation reference-nucleotide fields. The original files remain unchanged;
the generated native data and inventory stay under ignored `build/workloads`.
The inspected full input has no condensed groups or annotations. Explicit
smaller derivatives select complete original clades and retain inherited state
via a new UA/reference anchor; they do not replace full-data acceptance.

### Validation and edit contract

The normal exact validator verifies actual structure before taking a tree
shortcut; it needs no descendant matrix for a valid tree. A dense matrix for
this full input alone would require about 53 GiB. General DAG validation uses
exact persistent runtime-leaf sets, retaining alternative equality and clade
disjointness checks. Genome validation uses normalized last-write-wins changes,
read-only point lookup and exact differences; it does not materialize every
inherited parent or mutate the input genome store. The independent dense
checker remains bounded by a default 64 MiB matrix cap for fixture tests.

The serial working tree copies topology once and borrows frozen base genomes.
Stable IDs/addresses and tombstones avoid relocation; rejected proposals do not
clone a graph. Seeded SPR supports original polytomies, unary suppression after
binary-parent pruning and root-adjacent grafts. It rejects cycles, illegal
attachments and binary sibling/removed-parent no-ops. All existing ancestral
and leaf genomes remain fixed; a new graft inherits the destination parent's
state. Changed edges get unit weights and endpoint-derived mutations. These
are exploratory unscored variants, **not** Fitch/parsimony or likelihood
optimization. Unique nonempty explicit binary sample names are a separate SPR
precondition, not a change to validator runtime-leaf identity semantics.

Each configured emission is a complete independently owned snapshot, checked
against all working-node genomes/topology/samples/weights and semantically
validated. Optional whole-input merging adds the original plus emitted genuine
variants, then snapshots and validates the final DAG. No full snapshot is
created per proposal. Periodic working checks traverse topology; scientific
checks run for every emitted graph regardless of `--validate`.

### Correctness and dependency checks

| Configuration | Result |
| --- | --- |
| Release, zlib and hosted larch2 tools | 17/17 CTest entries pass |
| Debug, reference tools disabled | 12/12 pass |
| Release, zlib/reference tools disabled | 12/12 pass |
| AddressSanitizer, reference tools disabled | 12/12 pass |
| Fail-fast UndefinedBehaviorSanitizer, reference tools disabled | 12/12 pass |
| ThreadSanitizer, reference tools disabled | 12/12 pass |

Commands were `cmake --build build[-PROFILE] -j2` (Release integration used
`-j3`) and `ctest --test-dir build[-PROFILE] --output-on-failure`. The latter
five profiles cover the core and exact-comparison tests; hosted differential
and preparation/SPR integration entries are registered only in the first.
No instrumentation diagnostics or sanitizer-startup failures occurred.

New checks cover scalable/dense equivalence on valid and invalid fixtures,
forced hash collisions, both genome modes/backing policies, malformed
post-finalization metadata and handles, last-write-wins/reversion cases,
inherited-genome sharing and allocation cleanup. An independent parent-array
and full-sequence SPR oracle checks seeded operations, binary suppression,
root moves, polytomies up to fanout 2,738, illegal/cycle/no-op proposals,
stable records, allocation-failure retry, snapshots outliving their source and
working owners, and exact binary/UTF-8/prefix sample identities.

Five new end-to-end groups check every emitted native variant by a separate
parent/degree/provenance replay with complete cursor-based genome and mutation
comparison; it does not call the SPR or genome-difference helpers. Actual
larch2 merges of the original plus exported alternatives match by the existing
exact edge-preserving DAG bijection on bounded inputs. Additional checks reject
corrupt move history, samples, weights and reference IDs, exercise zero/final-only
controls and exclusive outputs, and verify successful/failed measurement
evidence. Normal successful CLI logs have contiguous appended graft IDs; replay
is not a general recovery protocol for API retries that retained unpublished
slots after exhaustion.

The default executable still has no hosted C++ runtime: `nm -u` contains C/POSIX
and optional zlib symbols, and the no-zlib executable links only musl libc.
Reference conversion/merge tools are separate optional hosted targets.
libogi, larch2 and older larch checkouts remain unchanged.

### Measurement method and real-clade controls

Acquisition uses frozen `cff2878`, GCC trunk 17/C++26, Release `-O3 -DNDEBUG`
on the same ordinary shared Ryzen 7 7730U Linux/musl host as previous campaigns.
No benchmark-host qualification or percentage-win gates are imposed. Each
configuration gets one warmup and three measured fresh processes, alternating
listed/reversed order across rounds. The file cache is warm; it is not flushed.
The native fork/exec/wait4 helper excludes the Python driver's inherited RSS
history. Raw observations retain command, phase/round/order, stderr/exit status,
CPU/process wall time and every CLI metric. `total_seconds` covers the complete
application operation before reporting/destruction; process wall time also
includes startup, reporting and cleanup.

Preparation and exact prevalidation are outside the timing window. The harness
freshly rechecks each retained scientific inventory for every requested
storage/genome policy, independently replays **every** exported tree variant,
and compares same-seed move logs and protobuf exports byte-for-byte across
policies. The small matrices additionally compare actual larch2 merges of the
original and exported variants. Full mode explicitly omits that large hosted
merge/text-dump oracle; it retains complete independent tree replay plus exact
runtime validation of the merged DAG. No hash, sample or count-only check is
substituted for these comparisons.

Timed runs disable move logs and protobuf export. They still run full base,
emitted-snapshot and final-DAG validation and exact working-snapshot checks.
Both clade derivatives use seeds 1979 and 2718, 32 accepted moves, snapshots and
periodic topology checks every 16 moves, and original-plus-two-variant merging.
Pooled medians below contain six observations per policy, three per seed;
individual seeds/rounds and growth are retained in the raw evidence.

| Complete source clade | Backing | Genomes | Total ms | Owned peak MiB | RSS MiB | Tracked copies MiB |
| --- | --- | --- | --- | --- | --- | --- |
| 996 leaves | chain | shared | 27.71 | 5.00 | 6.27 | 0.63 |
| 996 leaves | chain | copied | 26.21 | 4.50 | 5.76 | 4.47 |
| 996 leaves | CDRA | shared | 29.50 | 8.55 | 7.93 | 0.63 |
| 996 leaves | CDRA | copied | 27.82 | 7.25 | 7.55 | 4.47 |
| 9,984 leaves | chain | shared | 277.08 | 42.15 | 45.39 | 5.07 |
| 9,984 leaves | chain | copied | 271.76 | 47.00 | 51.83 | 59.86 |
| 9,984 leaves | CDRA | shared | 279.33 | 56.07 | 45.92 | 5.07 |
| 9,984 leaves | CDRA | copied | 279.61 | 55.67 | 50.65 | 59.86 |

The 996-leaf clade has 1,334 nodes/1,333 edges and source root 7,379; the
9,984-leaf clade has 13,299 nodes/13,298 edges and root 442,326. Their inventories
cover 33,296 and 479,904 genome entries, respectively. The preparation manifests
retain the exact selection and state-preserving anchor.

Shared genomes cut tracked copying 11.81× on the larger derivative but do not
deliver a comparable elapsed-time reduction. Short copied genomes can be
economical: copied mode uses less owned memory on the smaller clade, while
chain/shared uses less on the larger one. CDRA's rounded planned table/page
capacity can exceed chain's actual requested capacity. These are application
tradeoffs, not evidence for universally replacing chain or requiring shared
genomes on every input. Millisecond-scale differences on these short runs are
not meaningful allocator victory margins.

Owned peak covers all charged owners/workspaces, including live base, working
tree, merger and snapshot; it is not RSS. `index_bytes` reports live persistent
index capacities, including the working live-ID/inverse buffers.
`scratch_owned_peak_bytes` is the existing tagged subset of temporary workspace,
not all temporary process storage: temporary DAG validation set backing/indexes
are still charged to owned memory even where not scratch-tagged. CDRA's virtual
arena reservation is reported separately from retained/owned or resident bytes.

### Full 20B workload

The full run uses seed 1979, 16 accepted moves, emissions/checks at steps 8 and
16, and original-plus-two-variant merging. All 16 proposals happen to be legal
for this seed: 485 ancestor steps, no rejections or budget failures. The final
working tree has 772,590 live nodes and 772,597 allocated node slots, with
772,635 edge slots including tombstones. Its independently validated merged
DAG has **772,948 nodes, 799,262 edges and all 588,825 samples**. This is genuine
alternative topology, not repeated addition of an unchanged input.

Both allocator policies pass fresh source-inventory verification and complete
independent replay of both exported whole-tree variants. All same-seed logs,
variants and final merged protobufs match byte-for-byte across backings. The
full DAG receives exact alternative/clade/genome validation; this does not
claim an independent full-size larch2 merge comparison. All full data remain
in RAM; this is not out-of-core qualification.

Structural/work counters are deterministic across backings: the merger
stores 7,361,043 exact set branches for 40,738,980 logical complete-set
memberships. Final DAG validation constructs 7,392,434 temporary branches,
performs 12,860,523 union visits and skips 32,729,480 equal genome entries via
shared-subtree comparisons. There is still substantial set-building work,
but no node-by-leaf dense matrix or full inherited-parent genome copy.

Live persistent indexes occupy 599,858,536 bytes, including 24,722,592 bytes
of working live-ID/inverse-buffer capacity. Tagged scratch peaks at 65,309,380
bytes; the owned peak additionally includes temporary validation set storage.
The recorded copy counter is 270,779,830 bytes across the complete operation,
not the size of an additional genome per edit. Initial inventory growth can
copy ID buffers; it does not move node/edge records or their borrowed genomes.

The final live-owner backing counters report 1,496,350,104 requested/reserved
bytes for chain; CDRA requests the same backing but reserves 2,157,887,488 bytes
of rounded capacity. These counters accumulate acquisitions within the reported
owners, excluding already-destroyed variant owners, rather than describing the
instantaneous owned peak. CDRA additionally has four simultaneously live 4 GiB
virtual arenas (16 GiB VA, not 16 GiB resident memory). The acquisition uses
an 8 GiB owned budget and a separate 32 GiB address-space cap; neither is a
minimum memory requirement or a measured footprint.

Medians of three complete runs per backing, using shared genomes:

| Backing | Total s | 16 local edits ms | Merge adds s | Final merge snapshot s | Final validation s | Owned peak GiB | RSS GiB |
| --- | --- | --- | --- | --- | --- | --- | --- |
| chain | 36.15 | 6.69 | 12.84 | 8.11 | 4.15 | 2.39 | 2.51 |
| CDRA | 38.31 | 7.03 | 13.98 | 8.47 | 4.30 | 3.01 | 2.45 |

Other chain/CDRA median components are load 2.38/2.50 s, validated working
initialization 0.67/0.68 s, two variant snapshots 5.06/5.27 s, their exact
verification plus semantic checks 2.69/2.84 s, and periodic working-topology
checks 0.156/0.159 s. Phase medians need not sum to the median total.
Process-wall medians including startup/cleanup are 36.34/38.50 s. All input
decoding and merging use one worker here; no parallel reconciliation is claimed.

This bounded full workload has lower elapsed time and owned-budget demand on
chain; CDRA has slightly lower measured RSS. Three shared-host rounds are not
confidence bounds or a universal allocator ranking. These results provide no
reason to replace chain altogether. Copied genomes are controlled on the real
clade derivatives, not asserted to scale identically on the full input.

### Reproduction, retained evidence and next frontier

- [Full 20B](results/campaign4-spr-20b.tsv)
- [996-leaf source clade](results/campaign4-spr-1k.tsv),
  [preparation](results/campaign4-convert-1k.json)
- [9,984-leaf source clade](results/campaign4-spr-10k.tsv),
  [preparation](results/campaign4-convert-10k.json)

Each TSV has adjacent `.manifest.json` and `.runs.jsonl` files. Together they
retain 54 measured observations, 18 warmups, 18 complete SPR prevalidations,
36 exact variant replays, ten fresh inventory checks and four actual-larch2
merge comparisons. Every requested configuration completed; no full workload
was silently substituted with a subset. Source/binary/input/inventory/export
identities and every raw-to-TSV field/order were independently audited. The
exported protobufs and accepted-move logs remain in ignored
`build/workloads/campaign4/proof-{1k,10k,20b}`.

For a fresh full acquisition after preparation, use fresh evidence/output paths:

```sh
python3 tools/benchmark_spr.py \
  --ogi build/ogi-phylo --verifier build/ogi_phylo_verify_native \
  --conversion-manifest results/campaign4-convert-20b.json \
  --full-scale --genomes shared --seeds 1979 --moves 16 \
  --snapshot-every 8 --validate-every 8 --rounds 3 --warmups 1 \
  --evidence-directory build/workloads/campaign4/proof-fresh \
  --output results/campaign4-spr-fresh.tsv \
  build/workloads/campaign4/20b.native.pb
```

The next implementation candidate is planned multiway leaf-set construction,
measured through this full merge/snapshot path: avoid unnecessary successive
union versions, especially at high fanout, while retaining exact overlap and
alternative checks. Whole-graph reconciliation, materialization and validation
dominate, not the local SPR rewiring. Explicit working-ID capacity planning can
also remove the first-edit inventory growth copy. Neither requires a host
tiebreaker campaign or a promise that CDRA wins.

Scored/Fitch/likelihood search, reticulate-DAG SPR, fragment/delta merging,
general reclamation, parallel reconciliation/sharding, broader upstreaming,
appendable dagbin/out-of-core/Bloom caching and production qualification remain
later work. This campaign establishes a correct in-RAM real-data workload that
can drive those decisions; it does not claim those larger goals are solved.

## Fifth campaign: planned multiway construction

Plan `f0d6723`, implementation measured at `05e03d6`, against a newly built
detached `be1249e` baseline in
`/home/ogi-agent/github/ogi-phylo-baseline-campaign5`. Campaign4 datasets,
inventories, proof exports and measurements are preserved. The new paired
acquisition compares implementations on the same host and unchanged inputs,
not just against historical medians.

### What changed and what did not

`leaf_set_workspace` explicitly plans reusable scratch for a multiway Patricia
union. Prefix partitioning reuses intact input roots and interns completed
output branches instead of retaining successive fold versions. Active and
pending frontiers are consumed in their own slices without relocation copies.
The conservative checked bound is 64 root-ID slots per operand, independent
of descendant-member count. Inputs/results stay store-local and immutable;
workspace holds no borrowed owner pointers. Exact overlap, including repeated
equal inputs, is retained. Failures leave published handles/outputs unchanged,
although staged exact branches can survive until store destruction.

Merge and general-DAG validation now gather one operand per distinct clade,
after checking all equal alternatives. Scratch planning uses actual distinct
clades, not alternative-edge count. The verified-tree fast path remains free
of descendant sets. Merger lexical sample ranks, validator runtime-leaf ranks,
canonical partition order, same-universe policy and all scientific/SPR state
semantics remain unchanged. Binary union and the bounded dense oracle remain
available; no descendant member lists or approximate equality were introduced.

SPR initialization additionally plans appended stable-ID slots before filling
its live/inverse inventories. The CLI supplies its accepted-move request;
binary suppression still appends a graft ID. Missing/insufficient hints retain
safe budgeted growth and staged-failure retry. This plans metadata buffers, not
all graph pages or allocation-free edits. New counters distinguish that initial
planning and later inventory growth/copying from ordinary snapshot copies.

Multiway descriptor visits and binary recursion visits are separate work units,
not interchangeable speedup counters. New branches include staged unsuccessful
work. Workspace bytes are maximum reserved frontier payload, excluding separate
operand handles/headers/stack frames; charged owned/scratch peaks include the
actual heap allocations and overlap. Temporary workspace is not a persistent
index. Old baseline metric cells that did not exist remain blank, not zero.

### Verification

| Build/profile | Result |
| --- | --- |
| Current Release, zlib + hosted reference | 18/18 CTest entries pass |
| Frozen baseline Release, same compiler/reference | 17/17 pass |
| Current Debug, reference off | 13/13 pass |
| Current no-zlib Release, reference off | 13/13 pass |
| Current ASan, reference off | 13/13 pass |
| Current fail-fast UBSan, reference off | 13/13 pass |
| Current TSan, reference off | 13/13 pass |

Commands are `cmake --build build[-PROFILE] -j2` (main/baseline used `-j3`)
and `ctest --test-dir build[-PROFILE] --output-on-failure`; main/baseline tests
used `-j2`. Sanitizer suites were sequential with no diagnostics or startup
failures. The default executable still links C/POSIX and optional zlib symbols,
not a hosted C++ runtime; no-zlib links only musl libc. Reference checkouts and
libogi sources remain unchanged.

Independent boolean/flat-set oracles cover exhaustive triples and operand
permutations, random sets, empty/repeated/nonadjacent overlapping operands,
aliasing, extreme ranks and full 63-bit depth, forced collisions, both backing
pools, scratch/input/store lifetimes, overflow/exhaustion, unchanged failure
outputs, old handles and successful retry/cleanup. A fresh 4,096-singleton
construction retains exactly 4,095 branches; shuffled/preinterned results add
none. Reusable prefix blocks add only connecting branches. A dedicated guard
checks that the fresh construction does not copy frontier buffers.

Consumer tests independently compare dense/scalable semantics, canonical
snapshots under add-order/source-ID/clade permutation, unequal alternatives,
overlapping clades and different universes across genome modes/backings and
collision settings. Sixty-four root alternatives sharing two leaf clades need
only 1,024 frontier bytes; the one-clade case needs zero. A separate 64 KiB
validation budget succeeds, guarding against accidental edge-count planning.
SPR planned/unplanned/short-hint owners produce identical seeded full records
and exactly verified owned snapshots, with stable addresses, hint
overflow, budget failure, staged-failure retry and complete cleanup coverage.
The paired harness additionally rejects scientifically valid but byte-different
exports, preserves partial proof/failure evidence, and tests missing old metrics
and the explicit full-scale no-dump policy.

### Isolated construction controls

Both controls merge the identical input twice. Baseline/current graph dumps
match byte-for-byte and pass exact comparison with actual larch2 before timing.
Each backing/implementation has one warmup and three alternating-order measured
fresh processes. The ordinary shared host, GCC17/C++26 Release `-O3 -DNDEBUG`,
warm file cache and native fork/exec/wait4 RSS policy match the earlier campaign.
No other agent builds or benchmark acquisitions overlap these timed runs.

| Control | Backing | Total ms, before → after | Retained branches, before → after | Owned peak MiB, before → after |
| --- | --- | --- | --- | --- |
| 2,048-leaf fanout | chain | 18.96 → 20.28 | 11,264 → 2,047 | 2.97 → 3.49 |
| 2,048-leaf fanout | CDRA | 21.20 → 20.52 | 11,264 → 2,047 | 4.80 → 5.14 |
| 1,000-leaf inherited | chain | 16.50 → 15.90 | 5,052 → 5,052 | 2.51 → 2.51 |
| 1,000-leaf inherited | CDRA | 17.74 → 18.10 | 5,052 → 5,052 | 4.34 → 4.34 |

The high-fanout construction reaches the exact n-1 final-branch bound, but its
conservative 1 MiB frontier workspace costs more than the retained branches it
saves on this small graph. Owned/RSS can therefore increase while persistent
storage decreases. The binary inherited shape has no fold intermediates to
remove and uses only 1,024 frontier bytes. These short timings show no universal
runtime or memory win and do not justify a percentage threshold or allocator
replacement. They are controls for the larger real-data evaluation below.

### Paired real-clade SPR control

The original complete 9,984-sample clade uses the unchanged campaign4 conversion,
seed 1979, 32 accepted moves, two emitted variants at steps 16/32 and periodic
topology checks every 16 moves. Both genome modes/backings run frozen and current
programs: eight configurations, one warmup and three interleaved measured rounds.
Four fresh source-inventory checks cover backing × genome mode, shared between
baseline/current. Every native tree variant receives complete independent
replay, all same-seed logs/exports match byte-for-byte
before/after, and the small merged graph matches actual larch2 exactly.

| Backing | Genomes | Total ms, before → after | Owned peak MiB, before → after | RSS MiB, before → after |
| --- | --- | --- | --- | --- |
| chain | shared | 275.73 → 256.83 | 42.62 → 33.71 | 45.65 → 36.75 |
| chain | copied | 267.88 → 253.77 | 47.47 → 38.56 | 52.29 → 43.46 |
| CDRA | shared | 279.91 → 263.24 | 56.62 → 46.26 | 46.38 → 37.65 |
| CDRA | copied | 275.01 → 259.38 | 56.21 → 45.86 | 51.21 → 42.55 |

Merge-owned branches decrease 98,975→34,992; final validator branches decrease
98,610→34,992. The maximum frontier is 115,712 bytes. Aggregate live index
capacity in shared-genome mode (including working inventories) decreases
9,942,624→8,157,488 bytes. Working inventories decrease
425,568→213,296 bytes and show zero post-initialization growth/copying when
planned. Whole-pipeline tracked copies decrease 5,311,583→5,081,775 shared
and 62,766,719→62,536,911 copied. These are aggregate instrumented copies, not
only inventory payloads or a count of all scalar descriptor assignments.

The retained 996-sample derivative additionally passes paired exact proofs,
actual-larch comparison and one correctness observation per implementation
(16 moves, cadence 8, chain/shared). Those two rows have no warmup and are not
used to make a timing comparison. The larger clade remains an in-RAM control,
not a substitute for the full 588,825-sample acceptance below.

### Full 20B: unchanged outputs and lower retained construction

Two fresh source-inventory checks cover chain/CDRA with shared genomes.
All four full proof configurations (baseline/current × chain/CDRA) pass
complete independent replay of both step-8/16 variants, exact runtime
final-DAG validation, and streaming
byte-for-byte comparison of accepted logs, every variant and the merged native
protobuf. The run remains seed 1979, 16 accepted moves, cadence/checks 8,
original plus two variants, **772,948 nodes/799,262 edges/588,825 samples**.
The full path never produces a graph text dump or substitutes a clade derivative.
It still does not claim an independent full-size larch2 merge comparison.

| Counter | Baseline | Current |
| --- | --- | --- |
| Merge-owned set branches | 7,361,043 | 2,941,636 |
| Final-validator set branches | 7,392,434 | 2,941,636 |
| Logical complete-set memberships | 40,738,980 | 40,738,980 |
| Aggregate live index bytes, including working IDs | 599,858,536 | 486,834,200 |
| Working-ID index bytes | 24,722,592 | 12,361,552 |
| Tracked copy bytes | 270,779,830 | 257,599,718 |

The after-build frontier is 1,401,856 bytes (2,738 operands ×64 root IDs ×8
bytes); it does not scale with 40.7 million logical memberships. It consumes
41,525,179 merge and 24,582,083 validator frontier descriptors; these are **not**
comparable to the old binary recursion-visit unit. No descendant-member lists
are materialized; the explicit set-cursor enumeration counter remains zero.
The successful full planned inventory has zero growths and zero
inventory-copy bytes; unavailable old counters remain blank. The API tests
separately prove safe ordinary growth and failure/retry when planning is absent
or insufficient. Aggregate copy savings also include other changed buffer/
directory growth; they are not all attributed to SPR metadata.

This removes retained construction intermediates without general reclamation,
changed identity or new scoring semantics. Node/edge addresses and fixed source
genomes stay stable, and each exported snapshot remains independently owned.

Medians of three fresh-process paired observations per configuration, after one
warmup each; rounds alternate execution order:

| Backing | Total s, before → after | Merge adds s, before → after | Final validation s, before → after | Owned peak GiB, before → after | RSS GiB, before → after |
| --- | --- | --- | --- | --- | --- |
| chain | 36.51 → 32.50 | 12.89 → 10.37 | 4.21 → 2.28 | 2.39 → 1.84 | 2.51 → 1.96 |
| CDRA | 38.32 → 32.81 | 13.96 → 10.69 | 4.20 → 2.35 | 3.01 → 2.36 | 2.45 → 1.90 |

The 16 local edits decrease 6.97→0.17 ms on chain and 6.55→0.18 ms on CDRA,
but they remain a tiny fraction of the complete workload. Final merge snapshot
time does **not** improve: chain is 8.24→8.53 s and CDRA 8.59→8.58 s. The
two variant snapshots are likewise approximately unchanged (chain 5.19→5.25 s,
CDRA 5.27→5.22 s). The targeted gains are in set construction/validation and
avoided inventory growth, not a general acceleration of every phase.
Process-wall medians including startup/cleanup are 36.71→32.67 s on chain
and 38.51→32.97 s on CDRA. Phase medians need not sum to median total.

Final-live-owner requested backing decreases 1,496,350,104→1,319,566,744 bytes
for both policies. Chain reserves those exact spans; CDRA rounded reservations
decrease 2,157,887,488→1,875,034,112 bytes. Those counters accumulate backing
acquisitions within the reported live owners, excluding destroyed variants;
they are not instantaneous peak footprint. CDRA still has four live 4 GiB
arenas (16 GiB VA, not RSS). The 8 GiB owned/32 GiB address-space limits are
caps, not minimum requirements or measured memory use. Tagged scratch peak is
65,309,380 bytes for both implementations; temporary set-store backing is also
included in owned peak, not necessarily tagged as scratch.

There are no child failures, timeouts or output mismatches in these retained
acquisitions. One initial 996-sample invocation named a nonexistent input and
was rejected in preflight before launching children or creating outputs; the
corrected input came from its retained conversion manifest. Three ordinary
shared-host observations are descriptive evidence,
not confidence bounds. Both allocators benefit, but chain still uses less owned
memory here; this supplies no basis for replacing it universally with CDRA.

### Reproduction and retained evidence

- [High-fanout control](results/campaign5-fanout-2048.tsv)
- [Inherited binary control](results/campaign5-inheritance-1000.tsv)
- [996-sample correctness check](results/campaign5-spr-1k-check.tsv)
- [9,984-sample paired control](results/campaign5-spr-10k.tsv)
- [Full 20B paired acquisition](results/campaign5-spr-20b.tsv)

Each TSV has adjacent `.manifest.json` and `.runs.jsonl` files retaining
configuration/order, raw observations, independent proof commands, exact input/
source/build/compiler/binary identities and resource policies. The unchanged
native conversions and scientific inventories remain under campaign4; fresh
campaign5 proof outputs and accepted-move logs remain in ignored
`build/workloads/campaign5`. Do not overwrite either evidence generation.

Together the five matrices retain 62 observations (including two 996-sample
correctness rows not used for performance claims), 20 warmups, 14 SPR proofs,
28 independent variant replays and seven fresh source-inventory checks.
Four actual-larch2 merge oracle invocations cover the two construction controls
and two bounded SPR inputs; the full-size run intentionally does not invoke it.
Every requested configuration completes. Raw-to-TSV fields/order, all 16 output
signature fields, exact proof artifacts and source/build/binary/input identities
were independently reviewed. No subset is substituted for full acceptance.

To repeat the full paired acquisition after building the frozen baseline and
current program, use fresh output and evidence paths:

```sh
python3 tools/benchmark_spr.py \
  --ogi build/ogi-phylo --verifier build/ogi_phylo_verify_native \
  --baseline ../ogi-phylo-baseline-campaign5/build/ogi-phylo \
  --baseline-source ../ogi-phylo-baseline-campaign5 \
  --conversion-manifest results/campaign4-convert-20b.json \
  --full-scale --genomes shared --seeds 1979 --moves 16 \
  --snapshot-every 8 --validate-every 8 --rounds 3 --warmups 1 \
  --memory-bytes 8589934592 --address-space-bytes 34359738368 \
  --evidence-directory build/workloads/campaign5/proof-fresh \
  --output results/campaign5-spr-fresh.tsv \
  build/workloads/campaign4/20b.native.pb
```

### Recommended next implementation boundary

The next bounded candidate is **planned canonical snapshot keys**, not a host
tiebreaker or allocator replacement. First distinguish node ordering, clade
lookup, and mutation count/write work inside snapshot planning/emission; the
existing aggregate genome-visit counter does not identify which pass dominates.
Use the already established exact lexical sample ranks instead of repeatedly
comparing leaf-name bytes. Evaluate cached exact order only for reused internal
genome/partition keys, including construction, scratch and invalidation costs.
Globally ranking every dictionary could simply add work: leaf-only genomes are
never genome-compared by node ordering, and partitions are compared only when
internal genomes tie.

Require unchanged canonical exports, independent reference/replay checks,
budget/failure/lifetime coverage, single/repeated-snapshot controls and paired
whole-operation measurements. Reducing the conservative 64-level frontier bound
is a useful secondary small-graph refinement, not the principal full-20B memory
target: that frontier is about 1.4 MB here.

Scoring/Fitch/ML, reticulate SPR, fragment/delta merging, reclamation, parallel
reconciliation/sharding, broad upstreaming, dagbin/out-of-core/Bloom caching,
allocator replacement and production qualification remain deferred. This
campaign neither implements nor adds prerequisites for those separate goals.
