# ogi-phylo campaign results

Latest: [persistent sets and cheaper snapshots](#third-campaign-persistent-sets-and-cheaper-snapshots).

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
